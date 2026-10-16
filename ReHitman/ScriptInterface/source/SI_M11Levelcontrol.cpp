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

        for (int index = 0; index < 3; ++index)
        {
            if (!level->m_pColiCheckItem[index])
            {
                level->m_pColiCheckItem[index] = item;
                level->m_fColiCheckLength[index] = duration;
                level->m_pColiCheckActor[index] = static_cast<Hitman::ZHM3Actor*>(actor);
                return;
            }
        }
    }

    void M11Levelcontrol__Removeitemforcolicheck(ZREF rItem)
    {
        auto* item = static_cast<Hitman::ZHM3Item*>(ZGEOM::RefToPtr(rItem));
        auto* level = LevelControlM11();
        if (!item || !level)
            return;

        for (int index = 0; index < 3; ++index)
        {
            if (level->m_pColiCheckItem[index] == item)
            {
                level->m_pColiCheckItem[index] = nullptr;
                level->m_pColiCheckActor[index] = nullptr;
                level->m_fColiCheckLength[index] = 0.0f;
                return;
            }
        }
    }

    void M11Levelcontrol__Activatecoliforactor(ZREF rActor)
    {
        auto* actor = ZGEOM::RefToPtr(rActor);
        auto* level = LevelControlM11();
        if (level && geom_cast<Hitman::ZHM3Actor>(actor))
        {
            if (actor == level->m_pArranger)
                level->m_bColiCheckArranger = true;
            else if (actor == level->m_pAngel)
                level->m_bColiCheckAngel = true;
        }
    }

    void M11Levelcontrol__Deactivatecoliforactor(ZREF rActor)
    {
        auto* actor = ZGEOM::RefToPtr(rActor);
        auto* level = LevelControlM11();
        if (level && geom_cast<Hitman::ZHM3Actor>(actor))
        {
            if (actor == level->m_pArranger)
                level->m_bColiCheckArranger = false;
            else if (actor == level->m_pAngel)
                level->m_bColiCheckAngel = false;
        }
    }

    void M11Levelcontrol__Setarranger(ZREF rActor)
    {
        auto* actor = ZGEOM::RefToPtr(rActor);
        auto* level = LevelControlM11();
        if (level && geom_cast<Hitman::ZHM3Actor>(actor))
            level->m_pArranger = static_cast<Hitman::ZHM3Actor*>(actor);
    }

    void M11Levelcontrol__Setangel(ZREF rActor)
    {
        auto* actor = ZGEOM::RefToPtr(rActor);
        auto* level = LevelControlM11();
        if (level && geom_cast<Hitman::ZHM3Actor>(actor))
            level->m_pAngel = static_cast<Hitman::ZHM3Actor*>(actor);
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
        if (!LevelControlM11())
            return;
        auto* item = static_cast<ZItem*>(ZGEOM::RefToPtr(rActor));
        bool isKnife = false;
        if (geom_cast<ZItemWeapon>(item))
            isKnife = static_cast<ZItemTemplateWeapon*>(item->GetItemTemplate())->GetWeaponType() == WT_KNIFE;
        auto* itemOwner = item->GetItemOwner();
        const ZREF ownerRef = itemOwner ? itemOwner->GetRef() : 0;
        auto* owner = ZGEOM::RefToPtr(ownerRef);
        if (!isKnife || !geom_cast<Hitman::ZHM3Actor>(owner))
            return;
        auto* thrower = static_cast<Hitman::ZKnifeThrower*>(item->AddEvent("ZGEOM_KnifeThrower"));
        if (!thrower)
            return;
        ZVector3 target{};
        static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3->GetRootPoint(target);
        target.y += 100.0f;
        ZMat3x3 matrix;
        ZVector3 position;
        item->GetMainItemRootTM(matrix.data, position.Get());
        static_cast<Hitman::ZHM3Actor*>(owner)->AttachRHandItem(0);
        item->SetItemOwner(0, owner->GetOwner(false), true, true);
        item->SetState(eIS_NORMAL, nullptr);
        item->SetWorldPosition(position);
        thrower->InitializeThrow(target);
        thrower->m_rOwner = ownerRef;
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
            level->m_bProjectorRunning = bEnabled;
    }

    void M11Levelcontrol__Removefromwaterbox(ZREF rGeom)
    {
        auto* level = LevelControlM11();
        if (level && rGeom)
        {
            auto* waterBox = static_cast<ZWaterBox*>(ZGEOM::RefToPtr(level->m_rWaterBox));
            if (waterBox)
                waterBox->Remove(rGeom);
        }
    }

    float M11Levelcontrol__Karoketimeplayed()
    {
        auto* level = LevelControlM11();
        if (!level || level->m_TimeKaraokeStarted == 0.0f)
            return 0.0f;
        return static_cast<float>(g_pSysInterface->FrameTime.secs * (1.0 / 1024.0) -
            level->m_TimeKaraokeStarted);
    }

    void M11Levelcontrol__Disablecrowdframeupdate(bool bDisabled)
    {
        auto* level = LevelControlM11();
        if (!level)
            return;
        auto* crowd = ZGEOM::RefToPtr(level->m_rCrowdController);
        if (crowd)
        {
            if (bDisabled)
                crowd->DisableClassCall(16);
            else
                crowd->EnableClassCall(16);
        }
    }
}
