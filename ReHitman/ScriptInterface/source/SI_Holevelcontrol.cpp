#include <SI/SI_Holevelcontrol.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlHideout.h>
#include <Glacier/ZSTL/zstring.h>

namespace Glacier
{
    bool Holevelcontrol__Hideoutcheckitem(ZREF rItem)
    {
        auto* level = static_cast<Hitman::ZHM3LevelControlHideout*>(
            static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_LevelControl);
        return level && level->CheckItem(rItem);
    }

    void Holevelcontrol__Checkcustomweaponstate(ZREF rWeapon)
    {
        auto* level = static_cast<Hitman::ZHM3LevelControlHideout*>(
            static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_LevelControl);
        if (level)
            level->CheckCustomWeaponState(rWeapon);
    }

    void Holevelcontrol__Showhappysubtitle(const char* text, float seconds)
    {
        zstring message;
        message.format("%s %.2f seconds", text, seconds);
        static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD->AddHint(
            message.c_str(), false, false, 6, true, nullptr);
    }
}
