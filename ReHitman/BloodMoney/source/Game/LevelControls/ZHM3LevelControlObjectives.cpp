#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>

namespace Hitman
{
    void ZHM3LevelControl::CompleteObjective(int objective, bool show)
    {
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_BriefingControl.CompleteObjective(objective, show);
    }
    void ZHM3LevelControl::UnCompleteObjective(int objective)
    {
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_BriefingControl.UnCompleteObjective(objective);
    }
    void ZHM3LevelControl::HideObjective(int objective)
    {
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_BriefingControl.HideObjective(objective);
    }
    void ZHM3LevelControl::UnHideObjective(int objective)
    {
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_BriefingControl.UnHideObjective(objective);
    }
    void ZHM3LevelControl::OnHitmanUseSyringe(EHM3ItemType type)
    {
        int* count;
        switch (type)
        {
        case EHM3ItemType::eHM3CC_Syringe_Anastetic_01: count = &m_iSyringeUsed_Anastetic; break;
        case EHM3ItemType::eHM3CC_Syringe_HeartAttack_01: count = &m_iSyringeUsed_HeartAttack; break;
        case EHM3ItemType::eHM3CC_Syringe_Poison_01: count = &m_iSyringeUsed_Poison; break;
        default: return;
        }
        if (*count > 0) --*count;
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        gameData->m_OSD->GetWeaponDisplay()->UpdateWeaponBullets(GetSyringeUsed(type), 0);
    }
}
