#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMovementBase.h>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_pCameraControl, 0xB50);
    RE_VERIFY_OFFSET(ZHitman3, m_ttLastUpdateActionControl, 0xF9C);
    RE_VERIFY_OFFSET(ZHitman3, m_pHumanShieldTarget, 0x1050);

    bool ZHitman3::IsIngameMenusAllowed()
    {
        if (!IsDoingLinkActions())
            return true;
        switch (GetActiveMovement()->GetType())
        {
        case 10:
        case 11:
        case 17:
        case 18:
            return true;
        default:
            return false;
        }
    }

    bool ZHitman3::IsWeaponSelectionBlocked() const
    {
        return m_pCameraControl->m_eActiveMode == eCameraMode_Binocular;
    }

    bool ZHitman3::IsInventoryItemUseBlocked()
    {
        switch (GetActiveMovement()->GetType())
        {
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
        case 17:
        case 18:
        case 23:
            return true;
        default:
            return false;
        }
    }

    bool ZHitman3::IsDropThrowItemAllowed(Glacier::ZItem* item) const
    {
        switch (const_cast<ZHitman3*>(this)->GetActiveMovementType())
        {
        case 9:
        case 10:
        case 11:
        case 12:
        case 13:
        case 14:
        case 15:
        case 17:
        case 18:
        case 19:
        case 20:
        case 21:
        case 22:
        case 23:
            return false;
        default:
            break;
        }
        if (m_pCameraControl)
        {
            if (m_bFakeScopeMode)
                return false;
            const int stackedMode = m_pCameraControl->m_aModeStack[0];
            if (stackedMode == eCameraMode_Scope || stackedMode == eCameraMode_Binocular)
                return false;
        }
        if (m_pHumanShieldTarget)
            return false;
        return !item || CanDropItem(item);
    }

    void ZHitman3::UpdateActionControl()
    {
        const auto frameTime = Glacier::g_pSysInterface->FrameTime;
        if (m_ttLastUpdateActionControl.secs < frameTime.secs)
        {
            m_ttLastUpdateActionControl = frameTime;
            ZHM3ActionControl::Update(GetNearestActionObject());
        }
    }

    void ZHitman3::UseItem(Glacier::ZItem* item)
    {
        ControlUseOneAlone(item ? item->GetRef() : 0);
    }
}
