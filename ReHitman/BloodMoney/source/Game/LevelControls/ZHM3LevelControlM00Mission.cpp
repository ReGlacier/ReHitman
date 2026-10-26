#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM00.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        const char* Name(Glacier::ZGEOM* geom)
        {
            auto* name = geom->m_baseGeom->m_Name;
            return name ? name : "<NONAME>";
        }

    }

    // PC 0x6181B0 with skip-syringe/fiber-wire=true. The inventory helper
    // already has a local layout, but this particular method is not exposed.
    bool ZHM3LevelControlM00::HasFirearm(ZHitman3* hitman)
    {
        ZASSERT(CInventory::m_msgGetInventoryListPtr.m_MessageID);
        hitman->SendCommand(CInventory::m_msgGetInventoryListPtr, &hitman->m_pInventory, nullptr);
        if (!hitman->m_pInventory)
            return false;
        Glacier::RefRun run;
        hitman->m_pInventory->RunInitNxtRef(&run);
        auto ref = hitman->m_pInventory->RunNxtRef(&run);
        while (run)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (geom && geom->IsDerivedFrom<ZHM3ItemWeapon>()
                && !static_cast<ZHM3ItemWeapon*>(geom)->IsSyringeOrFiberWire())
                return true;
            ref = hitman->m_pInventory->RunNxtRef(&run);
        }
        return false;
    }

    namespace
    {
        // PC 0x6B3D40: add reserve ammo, creating and hiding an ammo item if needed.
        void AddAmmo(Glacier::ZItem* item, int amount)
        {
            auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                "MSG_ADDITEMTOINVENTORY", 0, __FILE__, __LINE__);
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            if (!item || !item->IsDerivedFrom<Glacier::ZItemWeapon>())
                return;
            auto* ammoTemplate = static_cast<Glacier::ZItemWeapon*>(item)->GetAmmoTemplate();
            if (!ammoTemplate)
                return;
            if (auto* ammo = hitman->GetInventoryAmmo(ammoTemplate))
                ammo->AddNrProjectiles(amount);
            else
            {
                auto* created = static_cast<Glacier::ZItemAmmo*>(ammoTemplate->CreateItem(
                    item, Glacier::ZItemTemplate::kItemGroupId, false, false));
                created->AddNrProjectiles(amount);
                hitman->SendCommand(message, reinterpret_cast<void*>(static_cast<uintptr_t>(created->GetRef())), nullptr);
                created->Hide(true);
            }
        }
    }

    // PC 0x6B5760. No base callback: M00 has its own item-specific tutorial path.
    void ZHM3LevelControlM00::HitmanPickupItem(Glacier::ZItem* item)
    {
        if (Glacier::cstrcmp(Name(item), "KnifeThrowing_TestRoom"))
            ShowTutorialHint("18_ThrowObject", true);
        else if (Glacier::cstrcmp(Name(item), "Shotgun"))
        {
            if (_p->m_bAddExtraAmmoToShotgun)
            {
                _p->m_bAddExtraAmmoToShotgun = false;
                AddAmmo(item, 20);
            }
            ShowTutorialHint("09_CrouchDoor", true);
        }
        else if (Glacier::cstrcmp(Name(item), "PissingGangstersWeapon"))
        {
            if (_p->m_bAddExtraAmmoToTmp)
            {
                _p->m_bAddExtraAmmoToTmp = false;
                AddAmmo(item, 30);
            }
        }
        else if (Glacier::cstrcmp(Name(item), "SecretPowerUpGun"))
        {
            if (_p->m_bAddExtraAmmoToSecretTmp)
            {
                _p->m_bAddExtraAmmoToSecretTmp = false;
                AddAmmo(item, 666);
            }
        }
        else if (Glacier::cstrcmp(Name(item), "Item_Syringe_Poison"))
            ShowTutorialHint("H55_WalkUpstairs", false);
        else if (Glacier::cstrcmp(Name(item), "Container_SniperCase"))
        {
            ShowTutorialHint("33_AssembleSniper", true);
            ShowTutorialHint("H46_UnpackSniperRifle", false);
            const int music = !m_pMusicController->m_bPlaying || m_pMusicController->m_Music[28].m_lTimesPlayed ? 14 : 28;
            m_pMusicController->AddToPlayList(2, music, 0, 0.0f, 2.0f, 0.0f);
        }
        else if (Glacier::cstrcmp(Name(item), "BaseballBat")
            || Glacier::cstrcmp(Name(item), "FireExtinguisher")
            || Glacier::cstrcmp(Name(item), "UltraSecretHammer"))
            ShowTutorialHint("42_ItemsKill", true);
        else if (Glacier::cstrcmp(Name(item), "Item_BombRemote"))
            _p->m_bBombRemotePickedup = true;
        else if (Glacier::cstrcmp(Name(item), "Item_Bomb"))
            _p->m_bBombPickedup = true;
        else if (Glacier::cstrcmp(Name(item), "Keycard"))
        {
            m_bChemistKeycardPickedUp = true;
            if (m_bChemistClothesOn)
                ShowTutorialHint("H11_EnterAtrium", false);
        }
        if (_p->m_bBombPickedup && _p->m_bBombRemotePickedup)
        {
            ShowTutorialHint("H58_CheckMap", false);
            ShowTutorialHint("49_CheckMap", true);
        }
    }

    // PC 0x6B5AD0.
    void ZHM3LevelControlM00::CharacterKilled(Glacier::ZREF actorRef)
    {
        ZHM3LevelControl::CharacterKilled(actorRef);
        const char* name = Name(Glacier::ZGEOM::RefToPtr(actorRef)->m_baseGeom->ParentGroup());
        if (Glacier::cstrcmp(name, "Tester01") || Glacier::cstrcmp(name, "Tester02"))
        {
            bool& down = Glacier::cstrcmp(name, "Tester01") ? m_bCokeGuard1Down : m_bCokeGuard2Down;
            if (!down)
            {
                down = true;
                ++_p->m_iTestersKilled;
            }
            if (_p->m_iTestersKilled >= 2)
            {
                auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                    "M00_ChemistEnterRoomCountDown", 0, __FILE__, __LINE__);
                m_pBaseGeom->SendCommand(m_rChemist, message, nullptr);
                ShowTutorialHint("15_DragBody", true);
                ShowTutorialHint("H09_HideTheBodies", false);
            }
        }
        else if (Glacier::cstrcmp(name, "RooftopSniper_01")
            || Glacier::cstrcmp(name, "RooftopSniper_02") || Glacier::cstrcmp(name, "OutsidePatrol"))
        {
            if (++_p->m_iGuadsForSnipingKilled >= 3)
                ShowTutorialHint("H30_GetOutside", false);
        }
        else if (Glacier::cstrcmp(name, "PsychoBob"))
        {
            _p->m_bPsychoBobDead = true;
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            _p->m_bShowHolsterGunHint = !HasFirearm(hitman);
            if (!_p->m_bPsychoBobHasGun || HasFirearm(hitman))
            {
                ShowTutorialHint("12_Climb", true);
                ShowTutorialHint("H07_Climb", false);
            }
            else
            {
                ShowTutorialHint("07_Pickup", true);
                ShowTutorialHint("H13_PickUpPistol", false);
            }
        }
        else if (Glacier::cstrcmp(name, "Chemist_01"))
        {
            ShowTutorialHint("H52_Take_Chemist_Keycard", false);
            ShowTutorialHint("19_ChangeClothes", true);
            auto* suit = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_pCurrentSuit;
            if (Glacier::cstrcmp(Name(suit), "Chemist_01"))
                m_pMusicController->AddToPlayList(2, 11, 0, 0.0f, 2.0f, 0.0f);
            _p->s_Music_M00_ChemistDead = true;
        }
        else if (Glacier::cstrcmp(name, "MrSwingKing_01"))
        {
            m_bSwingKingDead = true;
            ShowTutorialHint("H36_KillSwingKing", false);
            ShowTutorialHint("H35_EnterOffice", false);
            ShowTutorialHint("H51_Kill_Swing_King", false);
            if (_p->m_bTargetStillAliveHintShow)
                ShowTutorialHint("H41_Escape", false);
            else
            {
                ShowTutorialHint("H37_ClimbOutWindow", false);
                ShowTutorialHint("43_ClimbWindow", true);
            }
            m_pMusicController->AddToPlayList(2, 53, 0, 0.0f, 2.0f, 0.0f);
        }
        else if (Glacier::cstrcmp(name, "Scoop"))
            m_bScoopDead = true;
        else if (Glacier::cstrcmp(name, "GangsterInElevator"))
            ShowTutorialHint("H57_JumpDown", false);
        else if (Glacier::cstrcmp(name, "Secretary_01"))
        {
            ShowTutorialHint("H50_HideInCloset2", false);
            ShowTutorialHint("H34_PoisonBottle", false);
            ShowTutorialHint("H35_EnterOffice", false);
        }
    }
}
