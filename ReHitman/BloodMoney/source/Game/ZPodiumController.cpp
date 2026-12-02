#include <BloodMoney/Game/ZPodiumController.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM13.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <bit>

namespace Hitman
{
    namespace
    {
        // PC 0x819252: process-wide, initially one; not reset by Init or LoadSave.
        bool s_bFirstPodiumFade = true;
    }

    ZPodiumController::ZPodiumController()
        : m_fMoveEndTime()
    {
        // PC inlined in ZHM3LevelControlM13's constructor, 0x6CA310.
    }

    void ZPodiumController::Init(ZHM3LevelControlM13* pLevelControl, Glacier::ZREF rPodium, Glacier::ZREF rTrapDoor)
    {
        // PC inlined in PostInit2, 0x6C9798..0x6C97D7.
        m_pLevelControl = pLevelControl;
        m_pPodium = Glacier::ZGEOM::RefToPtr(rPodium);
        m_pTrapDoor = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(rTrapDoor));
        m_bMoving = false;
        m_bTrapDoorClosed = false;
        m_bHitmanOnTable = true;
    }

    void ZPodiumController::PodiumIntoOven(float fStart, float fEnd)
    {
        // PC 0x6C9310: the command payloads are integer conversions, not floats.
        if (m_bMoving)
            return;

        int32_t value = static_cast<int32_t>(static_cast<int64_t>(fStart));
        m_pPodium->SendCommand(2058, &value, nullptr);
        value = static_cast<int32_t>(static_cast<int64_t>(fEnd));
        m_pPodium->SendCommand(2059, &value, nullptr);
        m_pPodium->SendCommand(2152, nullptr, nullptr);
        m_bMoving = true;
        m_fMoveEndTime.secs = std::bit_cast<int32_t>(
            static_cast<uint32_t>(Glacier::g_pSysInterface->FrameTime.secs) + 0x1000u);
        m_pLevelControl->m_bTableMoving = true;

        if (m_bHitmanOnTable)
        {
            auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            auto* pHitman = pGameData->m_Hitman3;
            pHitman->ActivateDeathSequencePostFilter();
            pGameData->m_OSD->DrawOSD(false, false, false);
            m_vCameraTargetPos.Reset();
            pHitman->GetRootPoint(m_vCameraTargetPos);
            m_vCameraFocusPos = m_vCameraTargetPos;
            m_vCameraTargetPos.y += 300.0f;
            m_vCameraTargetPos.x -= 300.0f;

            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            Glacier::ZVector3 focus;
            auto* pCamera = pHitman->m_pCameraControl;
            pCamera->m_pActiveSubCamera->CameraGeom()->GetRootTM(matrix, position);
            Glacier::vaddscalar(focus, position, matrix.data, 200.0f);
            pCamera->SetAndActivatePositionalCamera(position, focus);
        }
    }

    void ZPodiumController::FrameUpdate()
    {
        // PC 0x6C9AC0: signed comparisons of wrapping 1024-Hz ticks.
        if (!m_bMoving)
            return;

        const int32_t trapDoorTime = std::bit_cast<int32_t>(
            static_cast<uint32_t>(m_fMoveEndTime.secs) - 0xA00u);
        if (Glacier::g_pSysInterface->FrameTime.secs > trapDoorTime && !m_bTrapDoorClosed)
        {
            m_bTrapDoorClosed = true;
            m_pTrapDoor->SendCommandRecursive(2152, nullptr, nullptr);
        }

        const int32_t fadeTime = std::bit_cast<int32_t>(
            static_cast<uint32_t>(m_fMoveEndTime.secs) - 0x800u);
        if (Glacier::g_pSysInterface->FrameTime.secs > fadeTime && m_bHitmanOnTable)
        {
            if (s_bFirstPodiumFade)
            {
                m_pLevelControl->SetBlackPostFilter();
                s_bFirstPodiumFade = false;
            }
            else
            {
                Glacier::g_pSysInterface->m_pEngineData->UnloadScene();
                Glacier::g_pSysInterface->m_pEngineData->LoadScene("HitmanBloodmoney");
                auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
                pGameData->m_Hitman3->m_pCameraControl->PopCameraMode(eCameraMode_None);
            }
        }
        else if (m_bHitmanOnTable)
        {
            auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            auto* pCamera = pGameData->m_Hitman3->m_pCameraControl;
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            Glacier::ZVector3 focus;
            pCamera->m_pActiveSubCamera->CameraGeom()->GetRootTM(matrix, position);
            // PC multiplies by the float at 0x763C14, retaining x87 intermediates.
            position.x = static_cast<float>((static_cast<double>(m_vCameraTargetPos.x) - position.x) * 0.02f + position.x);
            position.y = static_cast<float>((static_cast<double>(m_vCameraTargetPos.y) - position.y) * 0.02f + position.y);
            position.z = static_cast<float>((static_cast<double>(m_vCameraTargetPos.z) - position.z) * 0.02f + position.z);
            Glacier::vaddscalar(focus, position, matrix.data, 200.0f);
            focus.x = static_cast<float>((static_cast<double>(m_vCameraFocusPos.x) - focus.x) * 0.02f + focus.x);
            focus.y = static_cast<float>((static_cast<double>(m_vCameraFocusPos.y) - focus.y) * 0.02f + focus.y);
            focus.z = static_cast<float>((static_cast<double>(m_vCameraFocusPos.z) - focus.z) * 0.02f + focus.z);
            pCamera->SetPositionalCameraPositionPos(position);
            pCamera->SetPositionalCameraFocusPos(focus);
        }

        if (Glacier::g_pSysInterface->FrameTime.secs > m_fMoveEndTime.secs)
        {
            m_bMoving = false;
            m_pLevelControl->m_bTableMoving = false;
        }
    }

    void ZPodiumController::LoadSave(Glacier::ISerializerStream& stream)
    {
        // PC 0x6CA3F0: pointers are rebound by PostInit2, not serialized here.
        stream.Exchange("m_bMoving", m_bMoving);
        stream.Exchange("m_fMoveEndTime", m_fMoveEndTime.secs);
        stream.Exchange("m_bTrapDoorClosed", m_bTrapDoorClosed);
        stream.Exchange("m_bHitmanOnTable", m_bHitmanOnTable);
        stream.ExchangeArray("m_vCameraTargetPos", &m_vCameraTargetPos.x, 3);
        stream.ExchangeArray("m_vCameraFocusPos", &m_vCameraFocusPos.x, 3);
    }
}
