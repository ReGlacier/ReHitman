#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <BloodMoney/Engine/ZHM3CameraClassBase.h>
#include <BloodMoney/Engine/ZHM3CameraBinocular.h>
#include <BloodMoney/Engine/ZHM3CameraBullet.h>
#include <BloodMoney/Engine/ZHM3CameraConsole.h>
#include <BloodMoney/Engine/ZHM3CameraDialog.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Engine/ZHM3CameraObservation.h>
#include <BloodMoney/Engine/ZHM3CameraPositional.h>
#include <BloodMoney/Engine/ZHM3CameraScope.h>
#include <BloodMoney/Engine/ZHM3Camera1stPerson.h>
#include <BloodMoney/Engine/ZHM3OverlayCameraClass.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>

#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Input/ZInterface.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>

#include <cmath>


namespace Hitman
{
    namespace
    {
        constexpr float cFovExitTimeScale = 0.0009765625f; // 1/1024, timer ticks

    }

    ZHM3Camera::ZHM3Camera()
    {
        m_CameraFovStack.m_aSortValues[0] = 0.0f;
        m_CameraCuts.m_nCount = 0;
        m_pActiveSubCamera = nullptr;
        m_pCameraScope = nullptr;
        m_pCamera1stPerson = nullptr;
        m_pCameraObservation = nullptr;
        m_pCameraConsole = nullptr;
        m_pCameraBullet = nullptr;
        m_pCameraPositional = nullptr;
        m_pCameraDialog = nullptr;
        m_pCameraBinocular = nullptr;
        m_bIsActive = false;
        m_bOverlayDisabled = false;
        m_dwSnapFlags = 0;
        m_pszTag = nullptr;
        m_pModeExitDispatcher = nullptr;
        m_MsgCameraModeExit = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg("CameraModeExit", 0, __FILE__, __LINE__);
        m_pAlwaysDrawGeom = nullptr;
        m_eActiveMode = eCameraMode_None;
        m_aModeStack[0] = 0;
        m_aModeStack[1] = 0;
        m_aModeStack[2] = 0;
        m_aModeStack[3] = 0;
        m_CameraFovStack.m_nCount = 0;
        m_eActiveMode = eCameraMode_Console;
        m_vPos.Reset();
        m_mMat = Glacier::Matrix3x3{};
        m_eCameraMode = 0;
        m_fAngleYaw = 0.0f;
        m_fAnglePitch = 0.0f;
        m_fAngleRoll = 0.0f;
        m_vPoseOffset.Reset();
        m_vCurrentLookAtPoint.Reset();
        m_fExitTimer = -1.0f;
    }

    bool ZHM3Camera::IsActive()
    {
        return m_bIsActive;
    }

    void ZHM3Camera::Init()
    {
        // PC 0x5DF050.
        ZBaseCamera::Init();

        Glacier::CCom* pSceneCom = Glacier::g_pSysInterface->m_pEngineData->GetSceneCom();
        ZASSERT(m_pBaseGeom != nullptr);
        pSceneCom->SetVal("ScopeCamera", m_pBaseGeom->GetRef(), static_cast<Glacier::CCOMType>(16));

        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData->m_Hitman3)
        {
            pGameData->m_Hitman3->m_pCameraControl = this;
        }

        if (m_pSecondaryCamera)
        {
            m_pSecondaryCamera->DeactivateCam();
        }

        if (pGameData->m_pMainCamera
            && (Glacier::ZCAMERA::m_Mask & pGameData->m_pMainCamera->GetObjectId()) == Glacier::ZCAMERA::m_Id)
        {
            pGameData->m_pMainCamera->m_pCameraControl = this;
        }
    }

    void ZHM3Camera::Init2()
    {
        // PC 0x5E01B0.
        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData->m_Hitman3)
        {
            CreateSubCameras();
        }
    }

    void ZHM3Camera::CreateSubCameras()
    {
        // PC 0x5DF600: ZSysMem::allocate + per-camera constructors, hm3camera.cpp lines 186..201.
        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!pGameData->m_Hitman3)
        {
            return;
        }

        m_pCameraScope = ZUniMemory::New<ZHM3CameraScope>(this);
        m_pCamera1stPerson = ZUniMemory::New<ZHM3Camera1stPerson>(this);
        m_pCameraObservation = ZUniMemory::New<ZHM3CameraObservation>(this);
        m_pCameraConsole = ZUniMemory::New<ZHM3CameraConsole>(this);
        m_pCameraBullet = ZUniMemory::New<ZHM3CameraBullet>(this);
        m_pCameraPositional = ZUniMemory::New<ZHM3CameraPositional>(this);
        m_pCameraBinocular = ZUniMemory::New<ZHM3CameraBinocular>(this);
        m_pCameraDialog = ZUniMemory::New<ZHM3CameraDialog>(this);
    }

    void ZHM3Camera::PostInit2()
    {
        // PC 0x5E0D10.
        if (m_eActiveMode != eCameraMode_None)
        {
            ActivateCurrentCameraMode();

            if (m_eActiveMode == eCameraMode_Scope
                || m_eActiveMode == eCameraMode_Dialog
                || m_eActiveMode == eCameraMode_Binocular)
            {
                ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
                if (pGameData->m_pEventCamera)
                {
                    pGameData->m_pEventCamera->ShowEventCamera();
                }
            }
        }
        else
        {
            if (m_pActiveSubCamera)
            {
                m_pActiveSubCamera->Deactivate();
            }

            m_pActiveSubCamera = m_pCameraConsole;
            if (m_pCameraConsole)
            {
                m_bIsActive = true;
                m_pCameraConsole->Activate();
                m_pCameraConsole->Update();

                Glacier::ZMat3x3 mMat;
                Glacier::ZVector3 vPos;
                m_pCameraConsole->UpdateCameraPosition(mMat, vPos);

                ZASSERT(m_pBaseGeom != nullptr);
                m_pBaseGeom->SetMatPos(mMat, vPos);
            }
        }
    }

    void ZHM3Camera::FrameUpdate()
    {
        // PC 0x5DF0F0.
        ZBaseCamera::FrameUpdate();

        if (m_fExitTimer > -1.0f
            && Glacier::g_pSysInterface->FrameTime.secs > static_cast<int>((m_fExitTimer + 0.5f) * 1024.0f))
        {
            m_fExitTimer = -1.0f;
            ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (pGameData->m_Gui)
            {
                pGameData->m_Gui->m_bCameraModeTransition = false;
            }
        }

        if (m_bIsActive && m_pActiveSubCamera)
        {
            m_pActiveSubCamera->Update();
        }
    }

    void ZHM3Camera::End()
    {
        // PC 0x5DF870: destroy the eight sub-cameras through their RTP::cBase subobject.
        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!pGameData->m_Hitman3)
        {
            return;
        }

        ZHM3CameraBase* apSubCameras[] = {
            m_pCameraScope,
            m_pCamera1stPerson,
            m_pCameraObservation,
            m_pCameraConsole,
            m_pCameraBullet,
            m_pCameraPositional,
            m_pCameraDialog,
            m_pCameraBinocular,
        };

        for (ZHM3CameraBase* pSubCamera : apSubCameras)
        {
            if (pSubCamera)
            {
                ZUniMemory::Delete(pSubCamera);
            }
        }

        m_pCameraScope = nullptr;
        m_pCamera1stPerson = nullptr;
        m_pCameraObservation = nullptr;
        m_pCameraConsole = nullptr;
        m_pCameraBullet = nullptr;
        m_pCameraPositional = nullptr;
        m_pCameraDialog = nullptr;
        m_pCameraBinocular = nullptr;
    }

    bool ZHM3Camera::Is1stPerson()
    {
        // PC 0x580400: shared return-true override (HM3 handles first person through modes).
        return true;
    }

    void ZHM3Camera::ActivateCamera(int)
    {
        // PC 0x5DED60.
        ZBaseCamera::ActivateCamera();
        m_bIsActive = true;

        if (m_pActiveSubCamera)
        {
            m_pActiveSubCamera->Activate();
        }

    }

    void ZHM3Camera::DeactivateCamera()
    {
        // PC 0x5DED80.
        ZBaseCamera::DeactivateCamera();
        m_bIsActive = false;

        if (m_pActiveSubCamera)
        {
            m_pActiveSubCamera->Deactivate();
        }
    }

    Glacier::ZGEOM* ZHM3Camera::FollowGeom()
    {
        // PC 0x5DF2D0: the follow geom, falling back to the hitman geom.
        Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(m_rFollowGeom);
        if (!pGeom)
        {
            ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            return static_cast<Glacier::ZGEOM*>(pGameData->m_Hitman3);
        }

        return pGeom;
    }

    void ZHM3Camera::GetFollowGeomRootPoint(Glacier::Vector3& vOut, bool)
    {
        // PC 0x5DF2F0 calls native slot 199 (GetFocalPoint), not GetRootPoint.
        // For linked actors this includes head height before the camera offsets.
        auto* pGeom = static_cast<Glacier::ZIKLNKOBJ*>(FollowGeom());
        pGeom->GetFocalPoint(vOut);
    }

    void ZHM3Camera::GetCameraFocalPoint(Glacier::Vector3& vFocalPoint)
    {
        // PC 0x5DEE00: focal point of the active sub-camera.
        if (m_pActiveSubCamera)
        {
            m_pActiveSubCamera->GetCameraFocalPoint(vFocalPoint, false);
        }
    }

    void ZHM3Camera::SetObservationMatPos(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos)
    {
        // PC 0x5DEEB0: store the observation camera pose.
        if (m_pCameraObservation)
        {
            m_pCameraObservation->m_mMat = mMat;
            m_pCameraObservation->m_vPos = vPos;
        }
    }

    int ZHM3Camera::SetupDialogCamera(Glacier::ZREF listenerRef, Glacier::ZREF speakerRef)
    {
        m_pCameraDialog->m_rSpeaker = speakerRef;
        m_pCameraDialog->m_rListener = listenerRef;
        m_pCameraDialog->CalculateCameraPlacement();
        m_pCameraDialog->m_fBlend1 = 0.0f;
        m_pCameraDialog->m_fBlend2 = 0.0f;
        m_pCameraDialog->m_fBlend3 = 0.0f;
        m_pCameraDialog->m_fBlend4 = 0.0f;
        return 0;
    }

    void ZHM3Camera::SwapDialogCameraActors()
    {
        m_pCameraDialog->SwapActors(true);
    }

    void ZHM3Camera::PushFOV(float fFov)
    {
        // PC 0x5DFE00: save the camera geom FOV and apply the new one.
        ZASSERT(m_pBaseGeom != nullptr);
        Glacier::ZCAMERA* pCamera = static_cast<Glacier::ZCAMERA*>(m_pBaseGeom);

        ZASSERT(m_CameraFovStack.m_nCount < 5);
        m_CameraFovStack.m_aValues[m_CameraFovStack.m_nCount] = pCamera->GetFOV();
        ++m_CameraFovStack.m_nCount;

        pCamera->SetFOV(fFov);
    }

    void ZHM3Camera::PopFOV()
    {
        // PC 0x5DFE70.
        ZASSERT(m_pBaseGeom != nullptr);
        Glacier::ZCAMERA* pCamera = static_cast<Glacier::ZCAMERA*>(m_pBaseGeom);
        ZASSERT(m_CameraFovStack.m_nCount > 0);

        --m_CameraFovStack.m_nCount;
        pCamera->SetFOV(m_CameraFovStack.m_aValues[m_CameraFovStack.m_nCount]);
    }

    void ZHM3Camera::SetCameraMode(ECameraMode eMode)
    {
        // PC 0x5E0F30.
        DeactivateCurrentCameraMode();
        m_eActiveMode = eMode;
        ActivateCurrentCameraMode();
    }

    void ZHM3Camera::PushCameraMode(ECameraMode eMode)
    {
        // PC 0x5E0DC0: LIFO push of the current mode, then activate the new one.
        DeactivateCurrentCameraMode();

        m_aModeStack[3] = m_aModeStack[2];
        m_aModeStack[2] = m_aModeStack[1];
        m_aModeStack[1] = m_aModeStack[0];
        m_aModeStack[0] = m_eActiveMode;
        m_eActiveMode = eMode;

        ActivateCurrentCameraMode();
    }

    void ZHM3Camera::PopCameraMode(ECameraMode eMode)
    {
        // PC 0x5E0E20.
        if (eMode != eCameraMode_None && eMode != m_eActiveMode)
        {
            return;
        }

        DeactivateCurrentCameraMode();

        m_eActiveMode = static_cast<ECameraMode>(m_aModeStack[0]);
        m_aModeStack[0] = m_aModeStack[1];
        m_aModeStack[1] = m_aModeStack[2];
        m_aModeStack[2] = m_aModeStack[3];
        m_aModeStack[3] = 0;

        ActivateCurrentCameraMode();

        // Reposition the camera geom for the restored mode.
        Glacier::ZMat3x3 mMat;
        Glacier::ZVector3 vPos;
        mMat.Reset();
        vPos.Reset();

        // PC 0x5E0E20 reads +0xC4/+0xC5, not the sequence id at +0xC8.
        if (m_bIsActive && m_pActiveSubCamera)
        {
            if (m_bOverlayDisabled)
            {
                ZASSERT(m_pBaseGeom != nullptr);
                m_pBaseGeom->GetRootTM(mMat, vPos);
            }
            else
            {
                m_pActiveSubCamera->UpdateCameraPosition(mMat, vPos);
                HandleRemoveActorsFromCameraView(vPos);
            }
        }

        ZASSERT(m_pBaseGeom != nullptr);
        m_pBaseGeom->SetRootTM(mMat, vPos);
    }

    void ZHM3Camera::ActivateCurrentCameraMode()
    {
        // PC 0x5E0260.
        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData->m_OSD)
        {
            pGameData->m_OSD->m_bForceHideCrosshair = false;
        }

        switch (m_eActiveMode)
        {
            case eCameraMode_1stPerson:
            {
                pGameData->m_Hitman3->OnFirstPersonModeEnter();

                if (m_pActiveSubCamera)
                {
                    m_pActiveSubCamera->Deactivate();
                }

                m_pActiveSubCamera = m_pCamera1stPerson;
                if (m_pCamera1stPerson)
                {
                    m_bIsActive = true;
                    m_pCamera1stPerson->Activate();
                    m_pCamera1stPerson->Update();

                    Glacier::ZMat3x3 mMat;
                    Glacier::ZVector3 vPos;
                    m_pCamera1stPerson->UpdateCameraPosition(mMat, vPos);

                    ZASSERT(m_pBaseGeom != nullptr);
                    m_pBaseGeom->SetRootTM(mMat, vPos);
                }
                break;
            }
            case eCameraMode_Scope:
            {
                if (pGameData->m_Hitman3)
                {
                    pGameData->m_Hitman3->m_bCameraToggleAllowed = false;
                    ZASSERT(m_pCameraScope != nullptr);
                    m_pCameraScope->InitSwayFromWeapon();
                    pGameData->m_Hitman3->OnFirstPersonModeEnter();
                }

                m_fExitTimer = -1.0f;
                if (pGameData->m_Gui)
                {
                    pGameData->m_Gui->m_bCameraModeTransition = true;
                }
                if (pGameData->m_OSD)
                {
                    pGameData->m_OSD->m_bForceHideCrosshair = true;
                }
                ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Sniper);

                if (m_pActiveSubCamera)
                {
                    m_pActiveSubCamera->Deactivate();
                }

                m_pActiveSubCamera = m_pCameraScope;
                if (m_pCameraScope)
                {
                    m_bIsActive = true;
                    m_pCameraScope->Activate();
                    m_pCameraScope->Update();

                    Glacier::ZMat3x3 mMat;
                    Glacier::ZVector3 vPos;
                    m_pCameraScope->UpdateCameraPosition(mMat, vPos);

                    ZASSERT(m_pBaseGeom != nullptr);
                    m_pBaseGeom->SetRootTM(mMat, vPos);
                }

                if (pGameData->m_pEventCamera)
                {
                    pGameData->m_pEventCamera->HideEventCamera();
                }
                break;
            }
            case eCameraMode_Keyhole:
            {
                ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Keyhole);

                if (m_pActiveSubCamera)
                {
                    m_pActiveSubCamera->Deactivate();
                }

                m_pActiveSubCamera = m_pCameraObservation;
                if (m_pCameraObservation)
                {
                    m_bIsActive = true;
                    m_pCameraObservation->Activate();
                    m_pCameraObservation->Update();

                    Glacier::ZMat3x3 mMat;
                    Glacier::ZVector3 vPos;
                    m_pCameraObservation->UpdateCameraPosition(mMat, vPos);

                    ZASSERT(m_pBaseGeom != nullptr);
                    m_pBaseGeom->SetRootTM(mMat, vPos);
                }
                break;
            }
            case eCameraMode_HideCloset:
            {
                ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Closet);

                if (m_pActiveSubCamera)
                {
                    m_pActiveSubCamera->Deactivate();
                }

                m_pActiveSubCamera = m_pCameraObservation;
                if (m_pCameraObservation)
                {
                    m_bIsActive = true;
                    m_pCameraObservation->Activate();
                    m_pCameraObservation->Update();

                    Glacier::ZMat3x3 mMat;
                    Glacier::ZVector3 vPos;
                    m_pCameraObservation->UpdateCameraPosition(mMat, vPos);

                    ZASSERT(m_pBaseGeom != nullptr);
                    m_pBaseGeom->SetRootTM(mMat, vPos);
                }
                break;
            }
            case eCameraMode_Dialog:
            {
                // PC: letterbox the camera geom window (SetWinPos {0, bar, 1, 1 - 2*bar}), then
                // run the dialog camera.
                ZASSERT(m_pBaseGeom != nullptr);
                Glacier::ZCAMERA* pCamera = static_cast<Glacier::ZCAMERA*>(m_pBaseGeom);

                const float fBar = 0.122f; // widescreen value (PC: 0.122 always, see 0x5E0260)
                const float aWinPos[4] = { 0.0f, fBar, 1.0f, 1.0f - (fBar + fBar) };
                pCamera->SetWinPos(aWinPos);

                if (m_pActiveSubCamera)
                {
                    m_pActiveSubCamera->Deactivate();
                }

                m_pActiveSubCamera = m_pCameraDialog;
                if (m_pCameraDialog)
                {
                    m_bIsActive = true;
                    m_pCameraDialog->Activate();
                    m_pCameraDialog->Update();

                    Glacier::ZMat3x3 mMat;
                    Glacier::ZVector3 vPos;
                    m_pCameraDialog->UpdateCameraPosition(mMat, vPos);

                    ZASSERT(m_pBaseGeom != nullptr);
                    m_pBaseGeom->SetRootTM(mMat, vPos);
                }

                if (pGameData->m_pEventCamera)
                {
                    pGameData->m_pEventCamera->HideEventCamera();
                }
                break;
            }
            case eCameraMode_Binocular:
            {
                if (pGameData->m_Hitman3)
                {
                    pGameData->m_Hitman3->m_bCameraToggleAllowed = false;
                    pGameData->m_Hitman3->OnFirstPersonModeEnter();
                }

                m_fExitTimer = -1.0f;
                if (pGameData->m_Gui)
                {
                    pGameData->m_Gui->m_bCameraModeTransition = true;
                    pGameData->m_Gui->Disable(false);
                }

                ActivateOverlay(ZHM3OverlayCameraClass::eOverlay_Binocular);

                if (m_pActiveSubCamera)
                {
                    m_pActiveSubCamera->Deactivate();
                }

                m_pActiveSubCamera = m_pCameraBinocular;
                if (m_pCameraBinocular)
                {
                    m_bIsActive = true;
                    m_pCameraBinocular->Activate();
                    m_pCameraBinocular->Update();

                    Glacier::ZMat3x3 mMat;
                    Glacier::ZVector3 vPos;
                    m_pCameraBinocular->UpdateCameraPosition(mMat, vPos);

                    ZASSERT(m_pBaseGeom != nullptr);
                    m_pBaseGeom->SetRootTM(mMat, vPos);
                }

                if (pGameData->m_pEventCamera)
                {
                    pGameData->m_pEventCamera->HideEventCamera();
                }
                break;
            }
            default:
            {
                // PC 0x5DF170: generic path - deactivate the current sub-camera, switch to the
                // mode's camera (1=Console, 6=Bullet, 7=Positional), activate/update/plant.
                if (m_pActiveSubCamera)
                {
                    m_pActiveSubCamera->Deactivate();
                }

                switch (m_eActiveMode)
                {
                    case eCameraMode_Console:
                        m_pActiveSubCamera = m_pCameraConsole;
                        break;
                    case eCameraMode_Bullet:
                        m_pActiveSubCamera = m_pCameraBullet;
                        break;
                    case eCameraMode_Positional:
                        m_pActiveSubCamera = m_pCameraPositional;
                        break;
                    default:
                        m_pActiveSubCamera = nullptr;
                        break;
                }

                if (m_pActiveSubCamera)
                {
                    m_bIsActive = true;
                    m_pActiveSubCamera->Activate();
                    m_pActiveSubCamera->Update();

                    Glacier::ZMat3x3 mMat;
                    Glacier::ZVector3 vPos;
                    m_pActiveSubCamera->UpdateCameraPosition(mMat, vPos);

                    ZASSERT(m_pBaseGeom != nullptr);
                    m_pBaseGeom->SetRootTM(mMat, vPos);
                }
                break;
            }
        }
    }

    void ZHM3Camera::DeactivateCurrentCameraMode()
    {
        // PC 0x5DFA80.
        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);

        switch (m_eActiveMode)
        {
            case eCameraMode_1stPerson:
                pGameData->m_Hitman3->OnFirstPersonModeLeave();
                break;
            case eCameraMode_Scope:
                DeactivateOverlay();
                if (pGameData->m_Hitman3)
                {
                    pGameData->m_Hitman3->m_bCameraToggleAllowed = true;
                    pGameData->m_Hitman3->OnFirstPersonModeLeave();
                }
                m_fExitTimer = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * cFovExitTimeScale;
                if (pGameData->m_pEventCamera)
                {
                    pGameData->m_pEventCamera->ShowEventCamera();
                }
                break;
            case eCameraMode_Keyhole:
                DeactivateOverlay();
                pGameData->m_Hitman3->OnKeyholeLeave();
                break;
            case eCameraMode_HideCloset:
                DeactivateOverlay();
                pGameData->m_Hitman3->OnHideClosetLeave();
                break;
            case eCameraMode_Positional:
                if (m_pAlwaysDrawGeom)
                {
                    RemoveAlwaysDrawGeom();
                }
                m_pszTag = nullptr;
                break;
            case eCameraMode_Dialog:
                if (pGameData->m_OSD)
                {
                    pGameData->m_OSD->ClearSubtitle();
                }
                if (pGameData->m_pEventCamera)
                {
                    pGameData->m_pEventCamera->ShowEventCamera();
                }
                break;
            case eCameraMode_Binocular:
                DeactivateOverlay();
                if (pGameData->m_Hitman3)
                {
                    pGameData->m_Hitman3->m_bCameraToggleAllowed = true;
                    pGameData->m_Hitman3->OnFirstPersonModeLeave();
                }
                m_fExitTimer = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * cFovExitTimeScale;
                if (pGameData->m_pEventCamera)
                {
                    pGameData->m_pEventCamera->ShowEventCamera();
                }
                if (pGameData->m_Gui)
                {
                    pGameData->m_Gui->Enable();
                }
                break;
            default:
                break;
        }

        // Save the active sub-camera state (PC hm3camera.cpp "m_OldCameraData").
        ZASSERT(m_pBaseGeom != nullptr);
        m_pBaseGeom->GetRootTM(m_mMat, m_vPos);
        m_eCameraMode = static_cast<int>(m_eActiveMode);

        if (m_pActiveSubCamera)
        {
            m_fAngleYaw = m_pActiveSubCamera->m_fAngleYaw;
            m_fAnglePitch = m_pActiveSubCamera->m_fAnglePitch;
            m_fAngleRoll = m_pActiveSubCamera->m_fAngleRoll;
            m_vPoseOffset = m_pActiveSubCamera->m_vPoseOffset;
        }

        ApplyCameraTransform();

        if (m_pModeExitDispatcher)
        {
            m_pModeExitDispatcher->SendCommand(
                m_MsgCameraModeExit,
                reinterpret_cast<void*>(static_cast<uintptr_t>(m_eActiveMode)),
                nullptr);
        }
    }

    void ZHM3Camera::HandleRemoveActorsFromCameraView(Glacier::Vector3& vPos)
    {
        // PC 0x5DF940.
        Glacier::ZBaseGeom* apVisibleBones[128];
        const Glacier::uint nVisibleBones = Glacier::IDraw::Instance()->GetVisibleBoneObjects(apVisibleBones, 128);

        for (Glacier::uint i = 0; i < nVisibleBones; ++i)
        {
            Glacier::ZBaseGeom* pBaseGeom = apVisibleBones[i];
            if (!pBaseGeom || !pBaseGeom->IsDerivedFromStdObj(ZHM3Actor::m_Id))
            {
                continue;
            }

            Glacier::ZGEOM* pGeom = pBaseGeom->GetGeom();
            if (!pGeom || (ZHM3Actor::m_Mask & pGeom->GetObjectId()) != ZHM3Actor::m_Id)
            {
                continue;
            }

            ZHM3Actor* pActor = static_cast<ZHM3Actor*>(pGeom);
            Glacier::ZVector3 vActorPos;
            pActor->GetRootPoint(vActorPos);

            const float fDeltaX = vActorPos.x - vPos.x;
            const float fDeltaZ = vActorPos.z - vPos.z;
            pActor->m_bHidePrimFromCamera = vActorPos.y <= vPos.y
                && vActorPos.y + 200.0f >= vPos.y
                && std::sqrt(fDeltaX * fDeltaX + fDeltaZ * fDeltaZ) < 30.0f;
        }
    }

    void ZHM3Camera::RemoveAlwaysDrawGeom()
    {
        // PC 0x5DF440: drop the always-drawn geom registered by the positional camera.
        ZASSERT(m_pBaseGeom != nullptr);
        static_cast<Glacier::ZCAMERA*>(m_pBaseGeom)->RemoveAlwaysDrawGeom(m_pAlwaysDrawGeom);
        m_pAlwaysDrawGeom = nullptr;
    }

    void ZHM3Camera::SetPositionalCameraFocusPos(Glacier::Vector3& vFocusPos)
    {
        // PC 0x5DF470.
        if (m_pCameraPositional)
        {
            m_pCameraPositional->m_vFocusPos = vFocusPos;
        }
    }

    void ZHM3Camera::SetPositionalCameraPositionPos(Glacier::Vector3& vPositionPos)
    {
        // PC 0x5DF4A0.
        if (m_pCameraPositional)
        {
            m_pCameraPositional->m_vPositionPos = vPositionPos;
        }
    }

    void ZHM3Camera::SetAndActivatePositionalCamera(Glacier::Vector3& vPositionPos, Glacier::Vector3& vFocusPos)
    {
        // PC 0x5E0F70.
        SetPositionalCameraPositionPos(vPositionPos);
        SetPositionalCameraFocusPos(vFocusPos);
        PushCameraMode(eCameraMode_Positional);
    }

    void ZHM3Camera::SetAndActivatePositionalCameraFollowCameraBone(Glacier::ZLNKOBJ* pGeom, Glacier::Animation::ActiveAnimation* pAnim)
    {
        // PC 0x5E0FD0.
        ZASSERT(m_pCameraPositional != nullptr);

        if (pGeom && (Glacier::ZLNKOBJ::m_Mask & pGeom->GetObjectId()) == Glacier::ZLNKOBJ::m_Id)
        {
            m_dwSnapFlags = 0;

            m_CameraCuts.m_nCount = 0;

            ZASSERT(pAnim != nullptr && pAnim->header != nullptr);
            Glacier::Animation::Manager* pManager = Glacier::g_pSysInterface->m_pEngineData->m_AnimationManager;
            const Glacier::uint nMetaKeys = pManager->GetMetaKeyDataLength(pAnim->header->m_MetaDataOffset);
            Glacier::Animation::ZMetaKey* pMetaKeys = pManager->GetMetaKeyData(pAnim->header->m_MetaDataOffset);
            for (Glacier::uint i = 0; i < nMetaKeys; ++i)
            {
                const Glacier::uint nMode = pMetaKeys[i].lValue;
                if (nMode < eCameraMode_Positional || nMode > eCameraMode_Dialog)
                {
                    continue;
                }

                const int nCount = m_CameraCuts.m_nCount;
                ZASSERT(nCount < 5);
                int nInsert = 0;
                while (nInsert < nCount && m_CameraCuts.m_aFrames[nInsert] >= static_cast<float>(pMetaKeys[i].lFrame))
                {
                    ++nInsert;
                }
                for (int j = nCount; j > nInsert; --j)
                {
                    m_CameraCuts.m_aModes[j] = m_CameraCuts.m_aModes[j - 1];
                    m_CameraCuts.m_aFrames[j] = m_CameraCuts.m_aFrames[j - 1];
                }
                m_CameraCuts.m_aModes[nInsert] = static_cast<int>(nMode);
                m_CameraCuts.m_aFrames[nInsert] = static_cast<float>(pMetaKeys[i].lFrame);
                ++m_CameraCuts.m_nCount;
            }

            m_pCameraPositional->m_pGeom = pGeom;
            PushCameraMode(eCameraMode_Positional);
            m_pCameraPositional->m_nNodeIndex = 57;
            m_pCameraPositional->m_pModeAnimation = pAnim;
            m_pCameraPositional->m_pCameraCuts = &m_CameraCuts;
            m_dwSnapFlags = static_cast<Glacier::uint>(pAnim->sequenceId);
            m_pAlwaysDrawGeom = pGeom->BaseGeom();

            ZASSERT(m_pBaseGeom != nullptr);
            static_cast<Glacier::ZCAMERA*>(m_pBaseGeom)->AddAlwaysDrawGeom(m_pAlwaysDrawGeom);
            return;
        }

        m_pCameraPositional->m_pGeom = pGeom;
        PushCameraMode(eCameraMode_Positional);
    }

    void ZHM3Camera::ActivateOverlay(int eOverlay)
    {
        // PC 0x5DEDA0.
        ZASSERT(m_pOverlayCamera != nullptr);
        m_pOverlayCamera->ActivateCam();
        m_pOverlayCamera->MakeActive();
        m_pOverlayCamera->ActivateOverlay(static_cast<ZHM3OverlayCameraClass::EOverlayType>(eOverlay), nullptr);
    }

    void ZHM3Camera::DeactivateOverlay()
    {
        // PC 0x5DEDE0.
        ZASSERT(m_pOverlayCamera != nullptr);
        m_pOverlayCamera->DeactivateCam();
        m_pOverlayCamera->DeactivateOverlay(nullptr);
    }

    void ZHM3Camera::ApplyCameraTransform()
    {
        // PC 0x5DF320.
        Glacier::COLI coli;
        // PC casts from the outgoing camera, not from the followed actor.
        coli.lp.Reset();
        m_pBaseGeom->GetRootPoint(coli.lp);
        coli.ln = {0.0f, 0.0f, 10000.0f};
        m_pBaseGeom->GetRootVect(coli.ln);

        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        ZASSERT(pGameData->m_Hitman3 != nullptr);
        Glacier::ZBaseGeom* pHitmanBaseGeom = pGameData->m_Hitman3->BaseGeom();
        ZASSERT(pHitmanBaseGeom != nullptr);
        const Glacier::uint lControl = pHitmanBaseGeom->m_lControl & 0xFFu;
        pHitmanBaseGeom->SetControl(0, lControl);

        const bool bHit = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &coli, Glacier::GT_StdObjs, 255, -1, true, true);
        pHitmanBaseGeom->SetControl(lControl, 0);

        m_vCurrentLookAtPoint = bHit ? coli.cp : coli.lp + coli.ln;
    }

    void ZHM3Camera::AlignToLookAtPoint(const Glacier::Vector3& vLookAtPoint)
    {
        // PC 0x5E4670 calls 0x5EF6B0 on Hitman, not on the camera geom.
        auto* pHitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        ZASSERT(pHitman != nullptr);

        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        pHitman->GetRootTM(matrix, position);

        Glacier::ZVector3 direction;
        Glacier::vsub(direction, vLookAtPoint, position);
        direction.y = 0.0f;
        direction.x = -direction.x;
        direction.z = -direction.z;
        Glacier::vnorm(direction);
        Glacier::createmat(matrix, direction, nullptr);
        // PC 0x428BB0, followed by native slot 170 (SetRootTMParent).
        Glacier::vcross(matrix.data, matrix.data + 6, matrix.data + 3);
        Glacier::vnorm(matrix.data);
        Glacier::vcross(matrix.data + 6, matrix.data + 3, matrix.data);
        Glacier::vnorm(matrix.data + 6);
        Glacier::vcross(matrix.data + 3, matrix.data, matrix.data + 6);
        pHitman->SetRootTMParent(matrix.data, position.Get());
    }

    void ZHM3Camera::RejectCameraReferenceRead(Glacier::ZGEOMREF&)
    {
        // PC 0x4636F0: these scene references are write-only properties.
        ZASSERT(false);
    }

    void ZHM3Camera::SetOverlayCameraProperty(const Glacier::ZGEOMREF& reference)
    {
        // PC 0x5DEFE0 requires a valid overlay camera.
        Glacier::ZGEOM* geom = Glacier::ZGEOM::RefToPtr(reference.GetRef());
        ZASSERT(geom && geom->IsDerivedFrom<ZHM3OverlayCameraClass>());
        m_pOverlayCamera = geom && geom->IsDerivedFrom<ZHM3OverlayCameraClass>()
            ? static_cast<ZHM3OverlayCameraClass*>(geom) : nullptr;
    }

    void ZHM3Camera::SetScopeCameraClassGeomProperty(const Glacier::ZGEOMREF& reference)
    {
        // PC 0x6A1310 accepts only ZHM3CameraClassBase-derived geometry (or null).
        Glacier::ZGEOM* geom = Glacier::ZGEOM::RefToPtr(reference.GetRef());
        m_pSecondaryCamera = geom && geom->IsDerivedFrom<ZHM3CameraClassBase>()
            ? static_cast<ZHM3CameraClassBase*>(geom) : nullptr;
    }

    namespace cProperties
    {
        static Glacier::RTP::ZVirtualProperty<Glacier::ZGEOMREF> ScopeCameraClassGeom{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &ZHM3Camera::RejectCameraReferenceRead,
            .m_Set = &ZHM3Camera::SetScopeCameraClassGeomProperty};

        static Glacier::RTP::ZVirtualProperty<Glacier::ZGEOMREF> OverlayCamera{
            .m_Node = {.m_Next = ScopeCameraClassGeom, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &ZHM3Camera::RejectCameraReferenceRead,
            .m_Set = &ZHM3Camera::SetOverlayCameraProperty};

        // PC BLOB 0x80FCC4..0x80FD3C. Runtime-only nodes precede the two scene references.
        static Glacier::RTP::ZDataProperty<float> ExitTimer{
            .m_Node = {.m_Next = OverlayCamera, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3Camera, m_fExitTimer)};

        static Glacier::RTP::ZDataProperty<Glacier::ZBaseGeom*> AlwaysDrawGeom{
            .m_Node = {.m_Next = &ExitTimer.m_Node, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = reinterpret_cast<Glacier::RTP::tVirtualTable<Glacier::RTP::ZDataProperty<Glacier::ZBaseGeom*>>*>(
                &Glacier::RTP::VirtualTables::Data_ZBaseGeom_ptr_2),
            .m_Offset = CLASS_PROPERTY(ZHM3Camera, m_pAlwaysDrawGeom)};

        static Glacier::RTP::ZDataProperty<Glacier::ZMsg> CameraModeExit{
            .m_Node = {.m_Next = &AlwaysDrawGeom.m_Node, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<Glacier::ZMsg*>(CLASS_PROPERTY(ZHM3Camera, m_MsgCameraModeExit))};

        static Glacier::RTP::ZDataProperty<Glacier::ZRTString> Tag{
            .m_Node = {.m_Next = &CameraModeExit.m_Node, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZRTString,
            .m_Offset = reinterpret_cast<Glacier::ZRTString*>(CLASS_PROPERTY(ZHM3Camera, m_pszTag))};

        static Glacier::RTP::ZDataProperty<Glacier::uint> SnapFlags{
            .m_Node = {.m_Next = &Tag.m_Node, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZHM3Camera, m_dwSnapFlags)};

        static Glacier::RTP::ZDataProperty<bool> OverlayDisabled{
            .m_Node = {.m_Next = &SnapFlags.m_Node, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3Camera, m_bOverlayDisabled)};

        static Glacier::RTP::ZDataProperty<bool> Active{
            .m_Node = {.m_Next = &OverlayDisabled.m_Node, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3Camera, m_bIsActive)};
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3Camera::GetProperties() const
    {
        return Info;
    }

    void ZHM3Camera::LoadSave(Glacier::ISerializerStream& stream, bool)
    {
        // PC 0x5E08A0.

        ZASSERT(m_pCameraScope != nullptr);
        ZASSERT(m_pCamera1stPerson != nullptr);
        ZASSERT(m_pCameraConsole != nullptr);
        ZASSERT(m_pCameraObservation != nullptr);
        ZASSERT(m_pCameraBullet != nullptr);
        ZASSERT(m_pCameraPositional != nullptr);
        ZASSERT(m_pCameraDialog != nullptr);
        ZASSERT(m_pCameraBinocular != nullptr);

        ZHM3CameraBase* apSubCameras[] = {
            m_pCameraScope,
            m_pCamera1stPerson,
            m_pCameraConsole,
            m_pCameraObservation,
            m_pCameraBullet,
            m_pCameraPositional,
            m_pCameraDialog,
            m_pCameraBinocular,
        };

        const char* apszTokens[] = {
            "m_pCameraScope",
            "m_pCamera1stPerson",
            "m_pCameraConsole",
            "m_pCameraObservation",
            "m_pCameraBullet",
            "m_pCameraPositional",
            "m_pCameraDialog",
            "m_pCameraBinocular",
        };

        for (int i = 0; i < 8; ++i)
        {
            stream.ExchangeHeader(stream.GetToken(apszTokens[i]), Glacier::ISerializerStream::PT_Object);
            stream.ExchangeData(static_cast<Glacier::ZSerializable*>(static_cast<Glacier::RTP::cBase*>(apSubCameras[i])));
            stream.ExchangeFooter(Glacier::ISerializerStream::PT_Object);
        }

        stream.ExchangeArray("m_OldCameraData.m_vPos", m_vPos, 3);
        stream.ExchangeArray("m_OldCameraData.m_mMat", m_mMat.data, 9);

        int eCameraMode = m_eCameraMode;
        stream.Exchange("m_OldCameraData.m_eCameraMode", eCameraMode); // PC: PT_Int32 bit-enum
        m_eCameraMode = eCameraMode;

        stream.Exchange("m_OldCameraData.m_fAngleYaw", m_fAngleYaw);
        stream.Exchange("m_OldCameraData.m_fAnglePitch", m_fAnglePitch);
        stream.Exchange("m_OldCameraData.m_fAngleRoll", m_fAngleRoll);
        stream.ExchangeArray("m_OldCameraData.m_vPoseOffset", m_vPoseOffset, 3);
        stream.ExchangeArray("m_OldCameraData.m_vCurrentLookAtPoint", m_vCurrentLookAtPoint, 3);
        // PC exchanges the mode stack together with the FOV stack-size dword (5 uints).
        Glacier::uint aCameraModeStack[5] = {
            static_cast<Glacier::uint>(m_aModeStack[0]),
            static_cast<Glacier::uint>(m_aModeStack[1]),
            static_cast<Glacier::uint>(m_aModeStack[2]),
            static_cast<Glacier::uint>(m_aModeStack[3]),
            m_CameraFovStack.m_nCount,
        };
        stream.ExchangeArray("m_eCameraModeStack", aCameraModeStack, 5);
        for (int i = 0; i < 4; ++i)
        {
            m_aModeStack[i] = static_cast<int>(aCameraModeStack[i]);
        }
        m_CameraFovStack.m_nCount = aCameraModeStack[4];
    }
}

namespace Hitman
{
    // PC Info bypasses ZBaseCamera's separate property chain.
    DEFINE_ROUT_CLASS_NAMED(
        ZHM3Camera,
        ZCAMERA,
        HM3Camera,
        304,
        1001,
        0x0080FD50,
        &cProperties::Active.m_Node,
        Glacier::ZEventBase,
        nullptr
    );
}
