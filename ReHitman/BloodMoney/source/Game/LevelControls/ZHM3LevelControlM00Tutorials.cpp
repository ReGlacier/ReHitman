#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM00.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZSTL/zstring.h>
#include <Glacier/ZUniAssert.h>
#include <cstdio>
#include <cstring>

namespace Hitman
{
    namespace
    {
        const char* ParentName(Glacier::ZGEOM* geom)
        {
            auto* name = geom->m_baseGeom->ParentGroup()->m_baseGeom->m_Name;
            return name ? name : "<NONAME>";
        }

        // PC 0x6B3440: prefer the PC-specific localized resource when present.
        void TutorialText(Glacier::zstring& text, const char* id)
        {
            char key[256];
            std::sprintf(key, "M00/Tutorials/%s", id);
            auto* resources = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
            const char* localized = resources->GetResourceText(key);
            std::strcat(key, "_PC");
            if (resources->HasResource(key))
                localized = resources->GetResourceText(key);
            Glacier::g_pGameData->InsertIconsInText(text, localized, true);
        }
    }

    // PC 0x6B48C0: record even when no OSD exists; suppress duplicate IDs forever.
    void ZHM3LevelControlM00::ShowTutorialHint(const char* id, bool tutorial, bool suppressNotification)
    {
        if (m_TutorialsHintsShown.Find(&id))
            return;
        auto* copy = static_cast<char*>(ZUniMemory::Allocate(static_cast<int>(std::strlen(id) + 1)));
        std::strcpy(copy, id);
        const char* key = copy;
        m_TutorialsHintsShown.Put(&key, 1, true);
        Glacier::zstring text;
        auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD;
        if (tutorial)
        {
            if (osd)
            {
                TutorialText(text, id);
                osd->AddHint(text.c_str(), true, false, 6, !suppressNotification, id);
            }
        }
        else if (osd)
        {
            text.format("M00/Tutorials/%s", id);
            osd->AddHint(text.c_str(), false, false, 6, !suppressNotification, nullptr);
        }
    }

    // PC 0x6B4A10: unlike ShowTutorialHint, localize before testing the OSD pointer.
    void ZHM3LevelControlM00::ShowTutorialSplash(const char* id, bool addToQueue, bool playSound, int osdElement)
    {
        if (m_TutorialsHintsShown.Find(&id))
            return;
        auto* copy = static_cast<char*>(ZUniMemory::Allocate(static_cast<int>(std::strlen(id) + 1)));
        std::strcpy(copy, id);
        const char* key = copy;
        m_TutorialsHintsShown.Put(&key, 1, true);
        Glacier::zstring text;
        TutorialText(text, id);
        if (auto* osd = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
            osd->AddHint(text.c_str(), addToQueue, playSound, osdElement, true, id);
    }

    void ZHM3LevelControlM00::HitmanDropDeadBody(unsigned int actorRef, int reason)
    {
        // VERIFIED WITH PC AT 0x6B38C0
        if (reason != 4)
        {
            const char* name = ParentName(Glacier::ZGEOM::RefToPtr(actorRef));
            if (Glacier::cstrcmp(name, "Tester01") || Glacier::cstrcmp(name, "Tester02"))
                ++_p->m_iTestersHidden;
        }
    }

    bool ZHM3LevelControlM00::CanHitmanFiberWireTarget(ZHM3Actor* actor)
    {
        // VERIFIED WITH PC AT 0x6B3D00
        return !actor || !Glacier::cstrcmp(ParentName(actor), "Lawyer");
    }

    void ZHM3LevelControlM00::OnHitmanTakeHumanShield(ZHM3Actor* actor)
    {
        // VERIFIED WITH PC AT 0x6B4BE0
        if (Glacier::cstrcmp(ParentName(actor), "Pissing"))
        {
            ShowTutorialHint("30_ReleaseHumanShield", true);
            ShowTutorialHint("H27_ClearTheRoom", false);
        }
    }

    void ZHM3LevelControlM00::OnHitmanUnpackSniper()
    {
        // VERIFIED WITH PC AT 0x6B4C40
        ShowTutorialHint("34_Snipe", true);
        ShowTutorialHint("H29_Snipe", false);
    }

    void ZHM3LevelControlM00::OnHitmanCloseInventory()
    {
        // VERIFIED WITH PC AT 0x6B4CC0
        if (_p->m_bAtGate)
        {
            ShowTutorialHint("H03_EnterTheShop", false);
            _p->m_bAtGate = false;
        }
    }

    void ZHM3LevelControlM00::OnHitmanPlacedBomb()
    {
        // VERIFIED WITH PC AT 0x6B4C90
        ShowTutorialHint("H40_BlowBomb", false);
        ShowTutorialHint("48_BombController", true);
    }

    void ZHM3LevelControlM00::OnHitmanUseSyringeOnItem(ZHM3Item*)
    {
        // VERIFIED WITH PC AT 0x6B4C70
        ShowTutorialHint("H50_HideInCloset2", false);
    }

    void ZHM3LevelControlM00::OnHitmanPlaceItemToContainer(Glacier::ZItemContainer* container, Glacier::ZItem*)
    {
        // PC 0x6B4B60: the callback is made for an HM3 container, not a generic ZItem.
        if (static_cast<ZHM3ItemContainer*>(container)->GetHM3ItemType() == static_cast<EHM3ItemType>(264)
            && !container->GetItemOwner())
            ShowTutorialHint("H18_PickupCrate", false);
    }

    void ZHM3LevelControlM00::OnHitmanRetrieveItemFromContainer(Glacier::ZItemContainer* container, Glacier::ZItem*)
    {
        // PC 0x6B4BA0.
        if (static_cast<ZHM3ItemContainer*>(container)->GetHM3ItemType() == static_cast<EHM3ItemType>(264)
            && m_bShowDropCrateTip)
            ShowTutorialHint("H21_GoToTopOfElevator", false);
    }

    void ZHM3LevelControlM00::OnHitmanPutWeaponRightHandItem(Glacier::ZItem* item)
    {
        // VERIFIED WITH PC AT 0x6B4B10
        if (item && ZHM3ItemTool::GetHM3Type(item) == static_cast<EHM3ItemType>(12)
            && _p->m_bShowHolsterGunHint)
        {
            ShowTutorialHint("12_Climb", true);
            ShowTutorialHint("H07_Climb", false);
        }
    }

    // PC 0x6B6160 is shared by slots 93/94 (pickup weapon and pickup item).
    void ZHM3LevelControlM00::UpdateHolsterHint()
    {
        if (_p->m_bShowHolsterGunHint)
        {
            ShowTutorialHint("53_HolsterWeapon", true);
            ShowTutorialHint("H14_HolsterThePistol", false);
        }
        else if (_p->m_bPsychoBobDead)
        {
            ShowTutorialHint("12_Climb", true);
            ShowTutorialHint("H07_Climb", false);
        }
    }

    void ZHM3LevelControlM00::OnHitmanPickupItem(Glacier::ZItem*)
    {
        // VERIFIED WITH PC AT 0x6B6160
        UpdateHolsterHint();
    }

    void ZHM3LevelControlM00::OnHitmanPickupWeapon(Glacier::ZItem*)
    {
        // VERIFIED WITH PC AT 0x6B6160
        UpdateHolsterHint();
    }


    void ZHM3LevelControlM00::OnHitmanDisarmNPC(ZHM3Actor* actor)
    {
        // VERIFIED WITH PC AT 0x6B60A0
        UpdateHolsterHint();
        if (actor && Glacier::cstrcmp(ParentName(actor), "PsychoBob"))
            _p->m_bPsychoBobHasGun = false;
    }

    void ZHM3LevelControlM00::DisguiseUsed(Glacier::ZREF disguise)
    {
        // PC 0x6B5EC0; TimesPlayed(11), 0x6CB0F0, reads this exact counter.
        ZHM3LevelControl::DisguiseUsed(disguise);
        auto* name = Glacier::ZGEOM::RefToPtr(disguise)->m_baseGeom->m_Name;
        if (Glacier::cstrcmp(name ? name : "<NONAME>", "HMAS_Chemist_01"))
        {
            m_bChemistClothesOn = true;
            if (m_bChemistKeycardPickedUp)
                ShowTutorialHint("H11_EnterAtrium", false);
            if (_p->s_Music_M00_ChemistDead && !m_pMusicController->m_Music[11].m_lTimesPlayed)
                m_pMusicController->AddToPlayList(2, 11, 0, 0.0f, 2.0f, 0.0f);
        }
    }

    // PC 0x6B5A70; retain the project assertion before routing the scene command.
    void ZHM3LevelControlM00::OnHitmanHideInCloset(Glacier::ZGEOM*)
    {
        if (_p->m_iTestersHidden == 100)
        {
            ShowTutorialHint("H10_TakeOutTheChemist", false);
            ZASSERT(m_pBaseGeom);
            auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg("M00_EnterRoom", 0, __FILE__, __LINE__);
            m_pBaseGeom->SendCommand(m_rChemist, message, nullptr);
        }
    }
}
