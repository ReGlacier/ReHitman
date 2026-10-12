#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZInterface.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    void ZGui::Disable(bool bKeepSecondaryActionMenu)
    {
        // PC 0x671560.
        m_bDisabled = true;

        ZOSD* pOSD = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD;
        pOSD->m_pPickupMenu->Enable();
        if (!bKeepSecondaryActionMenu)
        {
            pOSD->m_pActionMenu->Enable();
        }
        pOSD->m_pDropDisplay->Enable();
    }

    void ZGui::Enable()
    {
        // PC 0x671580.
        m_bDisabled = false;
        Glacier::SysInput::instance->SetActiveController(0);
        m_fEnableTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625f;

        ZOSD* pOSD = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD;
        pOSD->m_pPickupMenu->Disable();
        pOSD->m_pActionMenu->Disable();
        pOSD->m_pDropDisplay->Disable();
    }
}
