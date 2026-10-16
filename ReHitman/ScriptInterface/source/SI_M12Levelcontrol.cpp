#include <SI/SI_M12Levelcontrol.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM12.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZSTL/StringUtils.h>

namespace Glacier
{
    namespace
    {
        Hitman::ZHM3GameData& M12GameData()
        {
            return *static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        }

        Hitman::ZHM3LevelControlM12* LevelControlM12()
        {
            return static_cast<Hitman::ZHM3LevelControlM12*>(M12GameData().m_LevelControl);
        }
    }

    void M12Levelcontrol__Sionhighnoon()
    {
        if (auto* level = LevelControlM12())
        {
            level->m_bHighNoonActive = true;
            M12GameData().m_pEventCamera->SetPipCamEnabled(false);
            level->m_pMusicController->AddToPlayList(2, 54, 3, 0.0f, 2.0f, 0.0f);
        }
    }

    void M12Levelcontrol__Siafterhighnoon()
    {
        if (auto* level = LevelControlM12())
        {
            level->m_bHighNoonActive = false;
            M12GameData().m_pEventCamera->SetPipCamEnabled(true);
        }
    }

    bool M12Levelcontrol__Sihighnoonactive()
    {
        auto* level = LevelControlM12();
        return level && level->m_bHighNoonActive;
    }

    bool M12Levelcontrol__Sihighnoonsilenced()
    {
        auto* level = LevelControlM12();
        return level && level->m_bHighNoonActive && level->m_bHighNoonSilenced;
    }

    bool M12Levelcontrol__Isweaponremotebomb(ZREF rWeapon)
    {
        if (!LevelControlM12())
            return false;
        auto* weapon = static_cast<ZItemWeapon*>(ZGEOM::RefToPtr(rWeapon));
        // Despite the SI name, PC 0x6C86A0 tests weapon type 8, not HM3 item type 8.
        return weapon && weapon->GetWeaponTemplate()->GetWeaponType() == WT_KNIFE;
    }

    void M12Levelcontrol__Displaybombhint()
    {
        if (LevelControlM12())
        {
            if (auto* osd = M12GameData().m_OSD)
            {
                const auto* text = g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
                    "M12/Info/", "AlbinoDisarmBomb");
                osd->AddInfo(text, true);
            }
        }
    }

    void M12Levelcontrol__Moveobject(ZREF rObject, ZREF rPosition, ZREF rDirection, float fTime, float fBlendTime)
    {
        auto* level = LevelControlM12();
        if (!level || level->m_rMoveObject)
            return;
        const auto* name = ZGEOM::RefToPtr(rObject)->Name();
        if (cstrcmp(name ? name : "<NONAME>", "suitcase"))
            level->m_fXrayYOffset = 4.0f;
        ZVector3 from;
        ZVector3 to;
        ZGEOM::RefToPtr(rPosition)->GetPos(from);
        ZGEOM::RefToPtr(rDirection)->GetPos(to);
        level->m_rMoveObject = rObject;
        level->m_vMoveTo = to;
        level->m_vMoveFrom = from;
        level->m_fMoveTime = fTime;
        level->m_fMoveStartTime = static_cast<float>(
            g_pSysInterface->FrameTime.secs * (1.0 / 1024.0) + fBlendTime);
    }

    void M12Levelcontrol__Disablehitmancontrols(bool bDisabled)
    {
        if (auto* hitman = M12GameData().m_Hitman3)
        {
            if (bDisabled)
                hitman->DisableControls(false);
            else
                hitman->EnableControls();
        }
    }
}
