#include <BloodMoney/Game/Actions/ZHitmanActionPackUnpackSuitcase.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraPositional.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        const auto ActionCallback = static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(
            &Glacier::ZIKLNKOBJ::CallBackLnkActionBone);

        // PC 0x428BB0: preserve the original axis order when making the case upright.
        void Orthonormalize(Glacier::ZMat3x3& matrix)
        {
            Glacier::vcross(matrix.XAxis(), matrix.ZAxis(), matrix.YAxis());
            Glacier::vnorm(matrix.XAxis());
            Glacier::vcross(matrix.ZAxis(), matrix.YAxis(), matrix.XAxis());
            Glacier::vnorm(matrix.ZAxis());
            Glacier::vcross(matrix.YAxis(), matrix.XAxis(), matrix.ZAxis());
            Glacier::vnorm(matrix.YAxis());
        }
    }

    // PC 0x60AD60. Unwritten fields are populated by the starter / Execute.
    ZHitmanActionPackUnpackSuitcase::ZHitmanActionPackUnpackSuitcase(uint32_t actionId)
        : ZHitmanAction(actionId), m_pPackHitman(m_pHitman), m_iStep(0), m_bRunning(false)
    {
    }

    const char* ZHitmanActionPackUnpackSuitcase::Name() const
    {
        return "ZHitmanActionPackUnpackSuitcase";
    }

    // PC 0x6117B0.
    bool ZHitmanActionPackUnpackSuitcase::Execute()
    {
        m_pPackHitman->DisableControls(false);
        if (m_bPack)
        {
            m_pActionAnim = m_pPackHitman->ActivateAnim(m_pAnimation, 1);
            const float callbacks[] = {12.0f, 122.0f, 135.0f, 139.0f,
                static_cast<float>(m_pAnimation->m_Frames - 1)};
            for (const float frame : callbacks)
                m_pActionAnim->AddCallBack(frame, ActionCallback, 0, 0, 0);
        }
        else
        {
            Glacier::Animation::instance->GetFrameFromMetaValue(m_pAnimation->m_MetaDataOffset, 1, nullptr);
            const float retrieveFrame = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(
                m_pAnimation->m_MetaDataOffset, 5, nullptr));
            const float pickupFrame = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(
                m_pAnimation->m_MetaDataOffset, 0, nullptr));
            const float last = static_cast<float>(m_pAnimation->m_Frames - 1) * (m_bRunning ? 0.85000002f : 1.0f);
            m_pActionAnim = m_pPackHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f, last, 1.0f);
            const float callbacks[] = {retrieveFrame, pickupFrame, last, 30.0f, 172.0f};
            for (const float frame : callbacks)
                m_pActionAnim->AddCallBack(frame, ActionCallback, 0, 0, 0);
        }

        FindCameras();
        auto* camera = m_pPackHitman->m_pCameraControl;
        camera->m_pCameraPositional->m_pGeom = m_pCamera1;
        camera->PushCameraMode(eCameraMode_Positional);
        camera->m_pCameraPositional->m_pLookAtGeom = m_pTarget1;
        ActivateScene();
        if (m_bPack)
            PositionSuitcase();

        auto* ground = m_pSuitcase->m_pGround;
        ground->ActivateAnim(ground->GetAnimHeaderFromHandleName(
            m_bPack ? "/Movement/Pack_Suitcase" : "/Movement/Suitcase"), 1);
        if (m_bPack)
        {
            if (auto* rifleGround = m_pRifle->m_pGround)
            {
                Glacier::ZAnimVariationHandle handle;
                if (rifleGround->GetAnimVariationHandle(handle, "/Movement/Pack_Sniper") > 0)
                {
                    auto* animation = rifleGround->GetAnimHeaderFromVariation(handle,
                        static_cast<uint8_t>(rifleGround->m_iAnimVariationFlags),
                        Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
                    if (animation)
                        rifleGround->ActivateAnimSegment(animation, 1, 0.0f,
                            static_cast<float>(animation->m_Frames - 1), 1.0f);
                    const auto bone = rifleGround->GetBoneNrFromName("w_bone_shell");
                    if (bone)
                        rifleGround->HideBone(static_cast<uint8_t>(bone), true);
                }
            }
            if (auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
            {
                osd->ActionPutItem(m_pRifle);
                osd->SetCrosshairVisible(false);
            }
        }
        else if (!m_pPackHitman->GetLHandItem())
            m_pPackHitman->AttachLHandItem(m_pSuitcase->GetRef());
        return true;
    }

    // PC 0x614C00.
    bool ZHitmanActionPackUnpackSuitcase::CallBack()
    {
        const bool result = m_bPack ? PackStep(m_iStep) : UnpackStep(m_iStep);
        ++m_iStep;
        return result;
    }

    // PC 0x60ADB0.
    bool ZHitmanActionPackUnpackSuitcase::Update()
    {
        if (m_pSuitcase && m_pSuitcase->m_pGround)
            m_pSuitcase->m_pGround->BaseGeom()->SetControl(4096, 0);
        if (m_pRifle && m_pRifle->m_pGround)
            m_pRifle->m_pGround->BaseGeom()->SetControl(4096, 0);
        return true;
    }

    // PC 0x614B60: only the first three steps are forced on termination.
    void ZHitmanActionPackUnpackSuitcase::Terminate()
    {
        if (m_bPack && m_iStep < 4)
        {
            while (m_iStep < 3)
            {
                PackStep(m_iStep);
                ++m_iStep;
            }
        }
        else
        {
            while (m_iStep < 3)
            {
                UnpackStep(m_iStep);
                ++m_iStep;
            }
        }
        m_pPackHitman->EnableControls();
        if (m_bRunning)
            m_pPackHitman->m_CurrentStatusExtended |= 0x800u;
        m_pPackHitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
        m_pScene->MakeInactive();
    }

    // PC 0x60AF10.
    void ZHitmanActionPackUnpackSuitcase::FindCameras()
    {
        ZASSERT(m_pScene);
        m_pCamera1 = m_pScene->FindGeom("Cam01_Start", nullptr);
        m_pCamera2 = m_pScene->FindGeom("Cam02_Start", nullptr);
        m_pCamera3 = m_pScene->FindGeom("Cam03_Start", nullptr);
        m_pTarget1 = m_pScene->FindGeom("Cam01_Target_Start", nullptr);
        m_pTarget2 = m_pScene->FindGeom("Cam02_Target_Start", nullptr);
        m_pTarget3 = m_pScene->FindGeom("Cam03_Target_Start", nullptr);
    }

    // PC 0x60AFA0.
    void ZHitmanActionPackUnpackSuitcase::PositionSuitcase()
    {
        auto* marker = m_pScene->FindGeom("Pos_Suitcase", nullptr);
        ZASSERT(marker);
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        Glacier::mrotaxis(matrix, -90.0f, 0.0f, 0.0f, 1.0f);
        marker->BaseGeom()->GetRootMat(matrix);
        Glacier::ZVector3 position(0.0f);
        marker->GetRootPoint(position);
        position.y -= 1.5f;
        m_pSuitcase->SetRootTM(matrix, position);
        m_pSuitcase->SetState(Glacier::eIS_NORMAL, nullptr);
    }

    // PC 0x60B050.
    void ZHitmanActionPackUnpackSuitcase::ActivateScene()
    {
        if (!m_pScene)
            return;
        Glacier::ZVector3 position(0.0f);
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        auto* marker = m_pScene->FindGeom("Pos_Hitman_Retrieve", nullptr);
        if (!marker)
            marker = m_pScene->FindGeom("Pos_Hitman_Retrieve", nullptr);
        if (marker)
            marker->GetMatPos(matrix, position);
        m_pScene->MakeActive();
        m_pPackHitman->BaseGeom()->GetOwnerRoom();
        position.x = -position.x;
        position.y = -position.y;
        position.z = -position.z;
        Glacier::ZMat3x3 inverse;
        Glacier::tmat(inverse, matrix);
        m_pPackHitman->GetRootMatPos(inverse, position);
        m_pScene->SetRootTM(inverse, position);
        const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "Activate", 0, __FILE__, __LINE__);
        m_pScene->SendCommandRecursive(message, nullptr, nullptr);
    }

    // PC 0x60AE00.
    void ZHitmanActionPackUnpackSuitcase::ReleaseRifle()
    {
        m_pPackHitman->ForceRHandItem(nullptr, true);
        m_pRifle->SetItemOwner(0, m_pPackHitman->GetOwner(false), true, true);
        m_pRifle->MakeDynamic(true);
    }

    // PC 0x60AE40.
    void ZHitmanActionPackUnpackSuitcase::ReleaseSuitcase()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pSuitcase->GetMainItemRootTM(matrix, position);
        m_pPackHitman->AttachLHandItem(0);
        m_pSuitcase->SetItemOwner(0, nullptr, true, true);
        m_pSuitcase->SetRootTM(matrix, position);
        matrix.XAxis() = Glacier::ZVector3(0.0f, 1.0f, 0.0f);
        Glacier::vcross(matrix.ZAxis(), matrix.YAxis(), matrix.XAxis());
        Orthonormalize(matrix);
        position.y -= 1.0f;
        m_pSuitcase->SetRootTM(matrix, position);
    }

    // PC 0x611B30.
    bool ZHitmanActionPackUnpackSuitcase::PackStep(int step)
    {
        auto* camera = m_pPackHitman->m_pCameraControl->m_pCameraPositional;
        switch (step)
        {
        case 0:
            camera->m_pGeom = m_pCamera2;
            camera->m_pLookAtGeom = m_pTarget2;
            return true;
        case 1:
            ReleaseRifle();
            m_pSuitcase->InsertItem(m_pRifle->GetRef(), true);
            m_pRifle->SetState(Glacier::IS_HIDE, nullptr);
            return true;
        case 2:
        {
            m_pSuitcase->SetState(Glacier::eIS_NORMAL, nullptr);
            m_pSuitcase->FreeEvent("QRigidBody");
            m_pSuitcase->SetItemOwner(m_pPackHitman->GetRef(), nullptr, true, true);
            Glacier::ZMat3x3 matrix;
            Glacier::mreset(matrix);
            Glacier::ZVector3 position(0.0f);
            m_pSuitcase->SetMatPos(matrix, position);
            m_pPackHitman->AttachLHandItem(m_pSuitcase->GetRef());
            return true;
        }
        case 3:
            camera->m_pGeom = m_pCamera3;
            camera->m_pLookAtGeom = m_pTarget3;
            return true;
        case 4:
            return false;
        default:
            return true;
        }
    }

    // PC 0x611C90.
    bool ZHitmanActionPackUnpackSuitcase::UnpackStep(int step)
    {
        auto* camera = m_pPackHitman->m_pCameraControl->m_pCameraPositional;
        switch (step)
        {
        case 0:
            ReleaseSuitcase();
            return true;
        case 1:
            camera->m_pGeom = m_pCamera2;
            camera->m_pLookAtGeom = m_pTarget2;
            return true;
        case 2:
        {
            m_pRifle->SetState(Glacier::eIS_NORMAL, nullptr);
            m_pPackHitman->AttachRHandItem(m_pRifle->GetRef());
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->ActionGetItem(m_pRifle);
            if (auto* ground = m_pRifle->m_pGround)
            {
                Glacier::ZAnimVariationHandle handle;
                if (ground->GetAnimVariationHandle(handle, "/Movement/Retrive_Sniper") > 0)
                {
                    auto* animation = ground->GetAnimHeaderFromVariation(handle,
                        static_cast<uint8_t>(ground->m_iAnimVariationFlags),
                        Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
                    if (animation)
                        ground->ActivateAnimSegment(animation, 1, 41.0f,
                            static_cast<float>(animation->m_Frames - 1), 1.0f);
                }
            }
            if (auto* ground = m_pRifle->m_pGround)
            {
                const auto bone = ground->GetBoneNrFromName("w_bone_shell");
                if (bone)
                    ground->HideBone(static_cast<uint8_t>(bone), true);
            }
            return true;
        }
        case 3:
            camera->m_pGeom = m_pCamera3;
            camera->m_pLookAtGeom = m_pTarget3;
            return true;
        default:
            return false;
        }
    }
}
