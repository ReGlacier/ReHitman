#include <SI/SI_M11Levelcontrol.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZKnifeThrower.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM11.h>
#include <Glacier/Physics/Fysix/ZWaterBox.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace
    {
        Hitman::ZHM3LevelControlM11* LevelControlM11()
        {
            return static_cast<Hitman::ZHM3LevelControlM11*>(
                static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_LevelControl);
        }
    }

    void M11Levelcontrol__Additemforcolicheck(ZREF rItem, ZREF rActor, float duration)
    {
        auto* item = static_cast<Hitman::ZHM3Item*>(ZGEOM::RefToPtr(rItem));
        auto* actor = ZGEOM::RefToPtr(rActor);
        auto* level = LevelControlM11();
        if (!item || !level || !geom_cast<Hitman::ZHM3Actor>(actor) || duration == 0.0f)
            return;

        level->AddItemForColiCheck(item, static_cast<Hitman::ZHM3Actor*>(actor), duration);
    }

    void M11Levelcontrol__Removeitemforcolicheck(ZREF rItem)
    {
        auto* item = static_cast<Hitman::ZHM3Item*>(ZGEOM::RefToPtr(rItem));
        auto* level = LevelControlM11();
        if (!item || !level)
            return;

        level->RemoveItemForColiCheck(item);
    }

    void M11Levelcontrol__Activatecoliforactor(ZREF rActor)
    {
        auto* actor = ZGEOM::RefToPtr(rActor);
        auto* level = LevelControlM11();
        if (level && geom_cast<Hitman::ZHM3Actor>(actor))
        {
            level->ActivateColiForActor(static_cast<Hitman::ZHM3Actor*>(actor));
        }
    }

    void M11Levelcontrol__Deactivatecoliforactor(ZREF rActor)
    {
        auto* actor = ZGEOM::RefToPtr(rActor);
        auto* level = LevelControlM11();
        if (level && geom_cast<Hitman::ZHM3Actor>(actor))
        {
            level->DeActivateColiForActor(static_cast<Hitman::ZHM3Actor*>(actor));
        }
    }

    void M11Levelcontrol__Setarranger(ZREF rActor)
    {
        auto* actor = ZGEOM::RefToPtr(rActor);
        auto* level = LevelControlM11();
        if (level && geom_cast<Hitman::ZHM3Actor>(actor))
            level->SetArranger(static_cast<Hitman::ZHM3Actor*>(actor));
    }

    void M11Levelcontrol__Setangel(ZREF rActor)
    {
        auto* actor = ZGEOM::RefToPtr(rActor);
        auto* level = LevelControlM11();
        if (level && geom_cast<Hitman::ZHM3Actor>(actor))
            level->SetAngel(static_cast<Hitman::ZHM3Actor*>(actor));
    }

    void M11Levelcontrol__Usecomputer(ZREF rComputer, bool bEnabled)
    {
        auto* computer = ZGEOM::RefToPtr(rComputer);
        auto* hitman = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3;
        if (hitman && computer)
            hitman->StartActionUseComputer(computer, bEnabled);
    }

    void M11Levelcontrol__Throwknife(ZREF rActor)
    {
        if (auto* level = LevelControlM11())
            level->ThrowKnife(rActor);
    }

    void M11Levelcontrol__Operateprojector(ZREF rGeom)
    {
        auto* geom = ZGEOM::RefToPtr(rGeom);
        auto* hitman = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3;
        if (hitman && geom)
            hitman->StartActionUseSwitch(geom, static_cast<Hitman::EHM3Action>(43), false);
    }

    void M11Levelcontrol__Startprojector(bool bEnabled)
    {
        auto* level = LevelControlM11();
        if (level && static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3)
            level->StartProjector(bEnabled);
    }

    void M11Levelcontrol__Removefromwaterbox(ZREF rGeom)
    {
        auto* level = LevelControlM11();
        if (level && rGeom)
            level->RemoveFromWaterBox(rGeom);
    }

    float M11Levelcontrol__Karoketimeplayed()
    {
        auto* level = LevelControlM11();
        return level ? level->KarokeTimePlayed() : 0.0f;
    }

    void M11Levelcontrol__Disablecrowdframeupdate(bool bDisabled)
    {
        auto* level = LevelControlM11();
        if (!level)
            return;
        level->DisableCrowdFrameupdate(bDisabled);
    }
}
