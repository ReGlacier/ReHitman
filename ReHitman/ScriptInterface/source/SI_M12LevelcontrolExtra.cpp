#include <SI/SI_M12LevelcontrolExtra.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>

namespace Glacier
{
    void M12Levelcontrol__Hitmanfallforward()
    {
        if (auto* hitman = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3)
        {
            if (auto* animation = hitman->GetAnimHeaderFromHandleName("/_Special/Pushed_By_Bomb"))
                hitman->StartActionPlayAnim(animation, 0);
        }
    }
}
