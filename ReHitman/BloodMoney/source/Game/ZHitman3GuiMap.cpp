#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatus, 0x3D8);
    RE_VERIFY_OFFSET(ZHitman3, m_rDragTarget, 0x3D4);
    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatusExtended, 0xB64);
    RE_VERIFY_OFFSET(ZHitman3, m_fMapClosedTime, 0xF88);
    RE_VERIFY_OFFSET(ZHitman3, m_ForceFlags, 0x1048);
    RE_VERIFY_OFFSET(ZHitman3::SForceFlags, m_bForceCrouch, 0);
    RE_VERIFY_OFFSET(ZHitman3::SForceFlags, m_bDragPosForced, 1);
    RE_VERIFY_OFFSET(ZHitman3, m_vForceDragpos, 0x142C);
    RE_VERIFY_OFFSET(ZHM3Actor, m_iDragBone, 0x920);
    RE_VERIFY_OFFSET(Glacier::ZActor, m_Mask2, 0x8DC);
    RE_VERIFY_OFFSET(ZHM3GameData, m_pEventCamera, 0x6974);

    void ZHitman3::OnMapOpened()
    {
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pEventCamera->HideEventCamera();
        if (m_CurrentStatusExtended & 0x800u)
            m_ForceFlags.m_bForceCrouch = true;
        if (m_CurrentStatus & 0x800u)
        {
            m_ForceFlags.m_bDragPosForced = true;
            auto* actor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rDragTarget));
            // PC MOVZX preserves the unsigned byte, including the 0xFF sentinel.
            GetIKBonePos(static_cast<uint8_t>(actor->m_iDragBone), m_vForceDragpos);
            GetRootPoint(m_vForceDragpos);
            actor->m_Mask2 |= 0x08000000u;
        }
    }

    void ZHitman3::OnMapClosed()
    {
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pEventCamera->ShowEventCamera();
        const uint32_t status = m_CurrentStatus;
        m_ForceFlags.m_bForceCrouch = false;
        m_fMapClosedTime = static_cast<float>(
            static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625);
        if (status & 0x800u)
        {
            auto* actor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rDragTarget));
            actor->m_Mask2 &= ~0x08000000u;
        }
    }
}
