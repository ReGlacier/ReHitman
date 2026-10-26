#include <SI/SI_ZHM3Actor.h>
#include <BloodMoney/Background/CMetalDetectorAudioDef.h>
#include <BloodMoney/Background/ZFriskBox.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/CIngameMap.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/OnLevel/ZFurniture.h>
#include <BloodMoney/Background/ZLightSwitch.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3ClothBundle.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Physics/ZRagdollContainer.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Geom/ZTreeGroup.h>
#include <cmath>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZSoundGraph.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Animation/Model.h>

namespace Glacier
{
    namespace
    {
        bool IsFriskExemptWeaponType(Hitman::EHM3ItemType type)
        {
            // PC 0x6A7970 / 0x6A7B80 also exclude type 312, unlike the PS2 list.
            switch (static_cast<int>(type))
            {
            case 0: case 38: case 51: case 53: case 54: case 8: case 9: case 52: case 312:
                return true;
            default:
                return false;
            }
        }

        Hitman::ZHM3ItemContainer* GetDetectableWeaponSuitcase(Hitman::ZHitman3* pHitman)
        {
            if (!pHitman->IsCarryingSuitcase(true))
                return nullptr;
            auto* pSuitcase = static_cast<Hitman::ZHM3ItemContainer*>(pHitman->GetLHandItem());
            if (!pSuitcase->IsDetectable())
                return nullptr;
            auto* pItems = pSuitcase->GetContainedItems();
            if (!pItems || !pItems->Count())
                return nullptr;
            auto* pWeapon = static_cast<Hitman::ZHM3ItemWeapon*>(ZGEOM::RefToPtr(pItems->GetRefNr(0)));
            return pWeapon && pWeapon->IsDetectable() ? pSuitcase : nullptr;
        }

        Animation::Header* ResolveScriptActorAnim(ZLNKOBJ* pActor, anim animId)
        {
            ZAnimVariationHandle handle;
            handle.iIndex = static_cast<int16_t>(animId);
            const float random = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
            return pActor->GetAnimHeaderFromVariation(handle, static_cast<uint8_t>(pActor->m_iAnimVariationFlags), random);
        }
    }
    void Zhm3Actor__Setblinking(ZREF rActor, bool disabled)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_bBlinkingDisabled = !disabled;
    }

    void Zhm3Actor__Initmapicon(ZREF rActor)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->InitMapIcon(false);
    }

    void Zhm3Actor__Forceshowmapicon(ZREF rActor)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->InitMapIcon(true);
    }

    void Zhm3Actor__Die(ZREF rActor)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_HitmanInfo.m_bPreFrameUpdateDie = true;
    }

    void Zhm3Actor__Initializehitpoints(ZREF rActor, int hitPoints)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->InitializeHitpoints(static_cast<float>(hitPoints));
    }

    void Zhm3Actor__Sethitpoints(ZREF rActor, float hitPoints)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->SetHitpoints(hitPoints);
    }

    void Zhm3Actor__Setcharactertype(ZREF rActor, Hitman::eCharacterType characterType)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_eCharacterType = characterType;
    }

    Hitman::eCharacterType Zhm3Actor__Getcharactertype(ZREF rActor, ZREF rDefaultActor)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rDefaultActor));
        return pActor ? pActor->m_eCharacterType : Hitman::eCharacterType_Enemy;
    }

    void Zhm3Actor__Changemapiconandcharactertype(ZREF rActor, Hitman::eCharacterType characterType, bool forceDeadIcon)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return;
        pActor->m_eCharacterType = characterType;
        auto* pMap = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_IngameMap;
        if (pMap)
        {
            if (auto* pIcon = pMap->GetIcon(rActor))
                pIcon->iIconIndex = pActor->IsDead() || forceDeadIcon ? pActor->GetDeadIcon() : pActor->GetNormalIcon();
        }
    }

    void Zhm3Actor__Removefrommap(ZREF rActor)
    {
        auto* pMap = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_IngameMap;
        if (pMap)
        {
            if (auto* pIcon = pMap->GetIcon(rActor))
                pMap->RemoveIcon(pIcon);
        }
    }

    float Zhm3Actor__Gethitpoints(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? pActor->GetHitpoints() : 0.0f;
    }

    float Zhm3Actor__Takedamage(ZREF rActor, float damage)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? pActor->TakeDamage(damage) : 0.0f;
    }

    void Zhm3Actor__Setleavebloodtrail(ZREF rActor, bool enabled)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_Flags.m_bLeaveBloodTrail = enabled;
    }

    void Zhm3Actor__Setvisionrangesandfovs(ZREF rActor, float closeRange, float closeFov, float farRange, float farFov)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            pActor->m_fRelaxedVisionRange = closeRange;
            pActor->m_fRelaxedFOV = closeFov;
            pActor->m_fAlertVisionRange = farRange;
            pActor->m_fAlertFOV = farFov;
            pActor->SetVisionRangeAndFOV(closeRange, closeFov);
        }
    }

    void Zhm3Actor__Setvisionrangeandfov(ZREF rActor, float range, float fov)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->SetVisionRangeAndFOV(range, fov);
    }

    void Zhm3Actor__Setmood(ZREF rActor, uint8_t mood, float intensity)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->SetMood(mood, intensity);
    }

    float Zhm3Actor__Gettension(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? pActor->m_fTension : 0.0f;
    }

    void Zhm3Actor__Settension(ZREF rActor, Hitman::eInterestLevel interestLevel)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            pActor->SetTensionLevel(interestLevel);
            if (auto* pOSD = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD)
                pOSD->SetTension(interestLevel);
        }
    }

    void Zhm3Actor__Increasetension(ZREF rActor, Hitman::eInterestLevel interestLevel, float amount)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            const double tension = static_cast<double>(amount) + pActor->m_fTension;
            pActor->m_fTension = static_cast<float>(tension);
            if (tension > 100.0)
                pActor->m_fTension = 100.0f;
            if (auto* pOSD = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD)
                pOSD->IncreaseTension(interestLevel, amount);
        }
    }

    void Zhm3Actor__Releasetension(ZREF rActor, Hitman::eInterestLevel interestLevel)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            pActor->m_bDecayTension = true;
            if (auto* pOSD = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD)
                pOSD->ReleaseTension(interestLevel);
        }
    }

    uint8_t Zhm3Actor__Getmaxneed(ZREF rActor, float value)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? static_cast<uint8_t>(pActor->GetHighestNeed(value)) : 0;
    }

    void Zhm3Actor__Setneed(ZREF rActor, uint8_t need, float value)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->SetNeedValue(need, value);
    }

    void Zhm3Actor__Setneedtime(ZREF rActor, uint8_t need, float value)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->SetNeedDuration(need, value);
    }

    float Zhm3Actor__Getneed(ZREF rActor, uint8_t need)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? pActor->GetNeedValue(need) : 0.0f;
    }

    void Zhm3Actor__Lockubanim(ZREF rActor, bool locked)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_Flags.m_bLockUbAnim = locked;
    }

    void Zhm3Actor__Enableubholdanims(ZREF rActor)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_bUBHoldAnimsEnabled = true;
    }

    void Zhm3Actor__Disableubholdanims(ZREF rActor)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_bUBHoldAnimsEnabled = false;
    }

    bool Zhm3Actor__Enableubholdanim(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && pActor->m_bUBHoldAnimsEnabled;
    }

    bool Zhm3Actor__Isubanimlocked(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && pActor->m_Flags.m_bLockUbAnim;
    }

    int Zhm3Actor__Setscriptubanim(ZREF rActor, anim animId)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return 0;
        auto* pAnim = ResolveScriptActorAnim(pActor, animId);
        if (!pAnim)
            return 0;
        pActor->SetScriptUBAnim(pAnim, true);
        return 1;
    }

    void Zhm3Actor__Resetscriptubanim(ZREF rActor)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            pActor->m_Flags.m_bLockUbAnim = false;
            pActor->SetScriptUBAnim(nullptr, false);
        }
    }

    int Zhm3Actor__Playscriptubanim(ZREF rActor, anim animId, bool force)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return 0;
        auto* pAnim = ResolveScriptActorAnim(pActor, animId);
        if (!pAnim)
            return 0;
        int result = 0;
        if (pAnim->m_OldControl & 0x10)
        {
            pActor->m_pScriptUBAnimToPlay = pAnim;
            result = g_pSysInterface->m_pEngineData->GetNextAnimId();
            pActor->m_bScriptUBAnimMirrored = force;
            pActor->m_nCurrentScriptUBAnimID = result;
            pActor->m_fScriptUBAnimToPlayPrct = 0.0f;
            pActor->m_fScriptUBAnimPitch = 1.0f;
        }
        pActor->m_bScriptUBAnimLoop = false;
        return result;
    }

    int Zhm3Actor__Playscriptubanimloop(ZREF rActor, anim animId, bool force)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return 0;
        auto* pAnim = ResolveScriptActorAnim(pActor, animId);
        if (!pAnim)
            return 0;
        int result = 0;
        if (pAnim->m_OldControl & 0x10)
        {
            pActor->m_pScriptUBAnimToPlay = pAnim;
            result = g_pSysInterface->m_pEngineData->GetNextAnimId();
            pActor->m_bScriptUBAnimMirrored = force;
            pActor->m_nCurrentScriptUBAnimID = result;
            pActor->m_fScriptUBAnimToPlayPrct = 0.0f;
            pActor->m_fScriptUBAnimPitch = 1.0f;
        }
        pActor->m_bScriptUBAnimLoop = true;
        return result;
    }

    int Zhm3Actor__Stopscriptubanimplay(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor || !pActor->m_nCurrentScriptUBAnimID)
            return 0;
        const int result = pActor->m_nCurrentScriptUBAnimID;
        pActor->m_fScriptUBAnimToPlayPrct = 0.0f;
        const uint32_t soundFlags = ~(static_cast<uint32_t>(pActor->m_pScriptUBAnimToPlay->m_Mask) >> 3);
        pActor->StopAnimSound((soundFlags & 1) != 0, 0, false);
        int animId = pActor->m_nCurrentScriptUBAnimID;
        pActor->SendCommand(2117, &animId, nullptr);
        pActor->m_bScriptUBAnimLoop = false;
        pActor->m_bScriptUBAnimMirrored = false;
        pActor->m_pScriptUBAnimToPlay = nullptr;
        pActor->m_nCurrentScriptUBAnimID = 0;
        pActor->m_fScriptUBAnimPitch = 1.0f;
        return result;
    }

    bool Zhm3Actor__Hasrunningubanim(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor || !pActor->m_Model)
            return false;
        for (const auto& active : pActor->m_Model->m_ActiveAnims)
        {
            const int type = active.mode & 7;
            if ((type == 1 || type == 2 || type == 3) && (active.mode & 0x8000) == 0)
                return true;
        }
        return false;
    }

    void Zhm3Actor__Setweapontemplate(ZREF rActor, ZREF rWeaponTemplate)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            if (pActor->GetWeaponTemplate() != rWeaponTemplate)
            {
                pActor->SetWeaponTemplate(rWeaponTemplate);
                pActor->ClearCreatedWeapon();
                pActor->CreateWeapon();
            }
        }
    }

    ZREF Zhm3Actor__Getweapontemplate(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? pActor->GetWeaponTemplate() : 0;
    }

    void Zhm3Actor__Setweapon(ZREF rActor, ZREF rWeapon)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->SetWeapon(rWeapon);
    }

    void Zhm3Actor__Resetweapon(ZREF rActor)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->ClearCreatedWeapon();
    }

    ZREF Zhm3Actor__Getweapon(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? pActor->GetWeapon() : 0;
    }

    void Zhm3Actor__Setammoinweapon(ZREF rActor, int ammo)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            auto* pWeapon = static_cast<ZItemWeapon*>(ZGEOM::RefToPtr(pActor->GetWeapon()));
            if (pWeapon && pWeapon->GetProjectilesPerMagazine() >= ammo)
                pWeapon->SetProjectilesInMagazine(ammo);
        }
    }

    void Zhm3Actor__Pullweapon(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return;
        if (pActor->CurrentLnkActionId())
        {
            if (pActor->CurrentLnkActionId() == 8)
                return;
            pActor->RemoveCurrentLnkAction();
        }
        if (const ZREF rWeapon = pActor->CreateWeapon())
            pActor->ActivateItem(rWeapon, 8);
    }

    bool Zhm3Actor__Ownsownweapon(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return false;
        auto* pWeapon = ref_cast<ZItem>(pActor->GetWeapon());
        return pWeapon && pWeapon->GetItemOwner() == pActor;
    }

    bool Zhm3Actor__Isweapondrawn(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && pActor->m_rWeapon && ZGEOM::RefToPtr(pActor->m_rWeapon) == pActor->GetRHandItem();
    }

    bool Zhm3Actor__Currentweaponcanbeholstered(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return false;
        auto* pTemplate = static_cast<ZItemTemplateWeapon*>(ZGEOM::RefToPtr(pActor->GetWeaponTemplate()));
        if (!pTemplate)
            return false;
        const auto type = static_cast<uint32_t>(pTemplate->GetWeaponType());
        return type <= 2 || type == 13;
    }

    bool Zhm3Actor__Holsterweapon(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return false;
        if (pActor->CurrentLnkActionId())
        {
            if (pActor->CurrentLnkActionId() == 6)
                return true;
            pActor->RemoveCurrentLnkAction();
        }
        if (!pActor->GetWeapon())
            return true;
        pActor->RemoveAimTarget(0.0f, {});
        if (Zhm3Actor__Currentweaponcanbeholstered(rActor) && !pActor->CurrentLnkActionId())
        {
            pActor->ConcealItem(static_cast<ZREF>(-1), true);
            return true;
        }
        return false;
    }

    bool Zhm3Actor__Isholdingitem(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && (pActor->GetRHandItem() || pActor->GetLHandItem());
    }

    bool Zhm3Actor__Hasfreehand(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && (!pActor->GetRHandItem() || !pActor->GetLHandItem());
    }

    bool Zhm3Actor__Islinkactionrunning(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && pActor->CurrentLnkActionId() != 0;
    }

    void Zhm3Actor__Putiteminrightpocket(ZREF rActor, ZREF rItem)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor || !rItem)
            return;
        if (pActor->CurrentLnkActionId())
        {
            if (pActor->CurrentLnkActionId() == 6)
                return;
            pActor->RemoveCurrentLnkAction();
        }
        pActor->ConcealItem(rItem, true);
    }

    void Zhm3Actor__Putiteminleftpocket(ZREF rActor, ZREF rItem)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor || !rItem)
            return;
        if (pActor->CurrentLnkActionId())
        {
            if (pActor->CurrentLnkActionId() == 5)
                return;
            pActor->RemoveCurrentLnkAction();
        }
        pActor->ConcealItem(rItem, false);
    }

    bool Zhm3Actor__Pullitemfromrightpocket(ZREF rActor, ZREF rItem)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return true;
        if (pActor->CurrentLnkActionId())
        {
            if (pActor->CurrentLnkActionId() == 8)
                return true;
            pActor->RemoveCurrentLnkAction();
        }
        return rItem && pActor->ActivateItem(rItem, 8);
    }

    bool Zhm3Actor__Pullitemfromleftpocket(ZREF rActor, ZREF rItem)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return true;
        if (pActor->CurrentLnkActionId())
        {
            if (pActor->CurrentLnkActionId() == 7)
                return true;
            pActor->RemoveCurrentLnkAction();
        }
        return rItem && pActor->ActivateItem(rItem, 7);
    }

    void Zhm3Actor__Setisholdingshootableiteml(ZREF rActor, bool holding)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_ExtraFlags.m_bIsHoldingShootableItemL = holding;
    }

    void Zhm3Actor__Setisholdingshootableitemr(ZREF rActor, bool holding)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_ExtraFlags.m_bIsHoldingShootableItemR = holding;
    }

    void Zhm3Actor__Makeitemvisible(ZREF rActor, ZREF rItem)
    {
        if (!ref_cast<Hitman::ZHM3Actor>(rActor))
            return;
        auto* pItem = ZGEOM::RefToPtr(rItem);
        if (pItem && (pItem->IsDerivedFrom<Hitman::ZHM3ItemWeapon>()
            || pItem->IsDerivedFrom<Hitman::ZHM3ItemContainer>() || pItem->IsDerivedFrom<Hitman::ZHM3Item>()))
            ZCheckVisible::Instance().UpdateSeeableItem(static_cast<ZItem*>(pItem));
    }

    void Zhm3Actor__Makeiteminvisible(ZREF rActor, ZREF rItem)
    {
        if (!ref_cast<Hitman::ZHM3Actor>(rActor))
            return;
        auto* pItem = ZGEOM::RefToPtr(rItem);
        if (pItem && (pItem->IsDerivedFrom<Hitman::ZHM3ItemWeapon>()
            || pItem->IsDerivedFrom<Hitman::ZHM3ItemContainer>() || pItem->IsDerivedFrom<Hitman::ZHM3Item>()))
            ZCheckVisible::Instance().RemoveSeeableItem(static_cast<ZItem*>(pItem));
    }

    bool Zhm3Actor__Makeactorvisible(ZREF rActor, ZREF rTarget)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rTarget);
        if (!pActor)
            return false;
        ZCheckVisible::Instance().UpdateSeeableActor(pActor);
        return true;
    }

    bool Zhm3Actor__Makeactorinvisible(ZREF rActor, ZREF rTarget)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rTarget);
        if (!pActor)
            return false;
        ZCheckVisible::Instance().RemoveSeeableActor(pActor);
        return true;
    }

    void Zhm3Actor__Removedecal(ZREF rActor, int decalId)
    {
        ZCheckVisible::Instance().RemoveSeeable(static_cast<uint8_t>(decalId));
    }

    int Zhm3Actor__Setvisibletypes(ZREF rActor, int visibleTypes)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? ZCheckVisible::Instance().SetVisibleTypes(pActor, visibleTypes) : 0;
    }

    int Zhm3Actor__Getvisibletypes(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? ZCheckVisible::Instance().GetVisibleTypes(pActor) : 0;
    }

    void Zhm3Actor__Setseerblind(ZREF rActor, bool blind)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            ZCheckVisible::Instance().SetSeerBlind(pActor, blind);
    }

    bool Zhm3Actor__Disablevision(ZREF rActor, ZREF rTarget)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rTarget);
        if (!pActor)
            return false;
        ZCheckVisible::Instance().RemoveSeer(pActor);
        return true;
    }

    bool Zhm3Actor__Enablevision(ZREF rActor, ZREF rTarget)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rTarget);
        if (!pActor)
            return false;
        ZCheckVisible::Instance().AddSeer(pActor, 0xFFFF);
        return true;
    }

    void Zhm3Actor__Disablepickupclothes(ZREF rActor, ZREF rClothes)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rClothes))
            pActor->DisablePickupClothes();
    }

    void Zhm3Actor__Enablepickupclothes(ZREF rActor, ZREF rClothes)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rClothes))
            pActor->EnablePickupClothes();
    }

    int Zhm3Actor__Getvisibleprojectileweapons(ZREF rActor, ZREF* outWeapons, int maxWeapons, ZREF rExcludeWeapon)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return 0;
        ZGEOM* seeables[10];
        const int count = ZCheckVisible::Instance().GetVisibleSeeables(pActor, seeables, 10, 1);
        int result = 0;
        for (int i = 0; i < count; ++i)
        {
            if (result < maxWeapons)
            {
                auto* pWeapon = geom_cast<Hitman::ZHM3ItemWeapon>(seeables[i]);
                if (pWeapon)
                {
                    auto* pTemplate = Hitman::ZHM3ItemTool::GetHM3ItemTemplateWeapon(pWeapon);
                    if (pTemplate->CanFireProjectiles() && pWeapon->GetProjectilesInMagazine() > 1)
                    {
                        const ZREF ref = pWeapon->GetRef();
                        if (ref != rExcludeWeapon)
                            outWeapons[result++] = ref;
                    }
                }
            }
            if (result == maxWeapons)
                break;
        }
        return result;
    }

    bool Zhm3Actor__Isitemedible(ZREF rActor, ZREF rItem)
    {
        auto* pItem = ref_cast<Hitman::ZHM3Item>(rItem);
        return pItem && static_cast<Hitman::ZHM3ItemTemplate*>(pItem->GetItemTemplate())->m_bEdible;
    }

    bool Zhm3Actor__Isitemdrinkable(ZREF rActor, ZREF rItem)
    {
        auto* pItem = ref_cast<Hitman::ZHM3Item>(rItem);
        return pItem && static_cast<Hitman::ZHM3ItemTemplate*>(pItem->GetItemTemplate())->m_bDrinkable;
    }

    int Zhm3Actor__Getitemnumbitestotal(ZREF rActor, ZREF rItem)
    {
        auto* pItem = static_cast<Hitman::ZHM3Item*>(ZGEOM::RefToPtr(rItem));
        if (!pItem)
            return 0;
        auto* pTemplate = static_cast<Hitman::ZHM3ItemTemplate*>(pItem->GetItemTemplate());
        return pTemplate ? pTemplate->m_iNumBites : 0;
    }

    int Zhm3Actor__Getitemnumbites(ZREF rActor, ZREF rItem)
    {
        auto* pItem = static_cast<Hitman::ZHM3Item*>(ZGEOM::RefToPtr(rItem));
        return pItem ? pItem->GetNumBites() : 0;
    }

    int Zhm3Actor__Removeitembite(ZREF rActor, ZREF rItem)
    {
        auto* pItem = static_cast<Hitman::ZHM3Item*>(ZGEOM::RefToPtr(rItem));
        if (!pItem)
            return 0;
        const int removed = pItem->RemoveBite();
        auto* pTemplate = static_cast<Hitman::ZHM3ItemTemplate*>(pItem->GetItemTemplate());
        const int total = pTemplate ? pTemplate->m_iNumBites : 0;
        const int remaining = pTemplate ? total - removed : 0;
        if ((!pTemplate->m_bEdible && !pTemplate->m_bDrinkable) || !total)
            return remaining;
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return remaining;
        if (remaining)
        {
            pActor->AttachRHandItem(0);
            pItem->SetState(static_cast<ITEMSTATE>(remaining == 1 ? 64 : 32), nullptr);
            pActor->AttachRHandItem(rItem);
        }
        else if (pTemplate->m_bEdible)
        {
            pActor->AttachRHandItem(0);
            pItem->SetState(static_cast<ITEMSTATE>(2), nullptr);
            pItem->EnablePickup(false);
        }
        return remaining;
    }

    void Zhm3Actor__Restoreitembites(ZREF rActor, ZREF rItem, int bites)
    {
        if (auto* pItem = static_cast<Hitman::ZHM3Item*>(ZGEOM::RefToPtr(rItem)))
            pItem->RestoreBites(bites);
    }

    int Zhm3Actor__Getiteminfectiontype(ZREF rActor, ZREF rItem)
    {
        auto* pItem = static_cast<Hitman::ZHM3Item*>(ZGEOM::RefToPtr(rItem));
        if (!pItem)
            return 0;
        if (pItem->m_ItemProperties & 1)
            return 13;
        if (pItem->m_ItemProperties & 2)
            return 14;
        if (pItem->m_ItemProperties & 8)
            return 17;
        return 0;
    }

    void Zhm3Actor__Aimweaponatgeom(ZREF rActor, ZREF rTarget, float blendTime)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            ZVector3 offset{0.0f, 0.0f, 0.0f};
            if (rTarget)
                pActor->SetAimTarget(rTarget, offset, blendTime, {}, 4);
            else
                pActor->RemoveAimTarget(0.0f, {});
        }
    }

    void Zhm3Actor__Aimweaponatpos(ZREF rActor, v3 position, float blendTime)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->SetAimTarget(position, blendTime, {});
    }

    void Zhm3Actor__Fireweapon(ZREF rActor, bool fire, float blendTime, bool unknown)
    {
        auto* pHitman = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3;
        if (pHitman && pHitman->IsInCutsequence())
            return;
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (pActor && pActor->GetRHandWeapon())
            pActor->FireWeapon(pActor->GetWeapon(), fire, blendTime, unknown);
    }

    void Zhm3Actor__Playfireweaponsound(ZREF rActor, ZREF rWeapon)
    {
        if (!rWeapon)
            return;
        auto* pGeom = ZGEOM::RefToPtr(rWeapon);
        ZASSERT(pGeom);
        if (pGeom->IsDerivedFrom<Hitman::ZHM3ItemWeapon>())
            static_cast<Hitman::ZHM3ItemWeapon*>(pGeom)->PlayWeaponSound(1, 1);
    }

    void Zhm3Actor__M12_Albinofireweapon(ZREF rActor, bool fire, float blendTime, bool unknown)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (pActor && pActor->GetRHandWeapon())
            pActor->FireWeapon(pActor->GetWeapon(), fire, blendTime, unknown);
    }

    bool Zhm3Actor__Triggerweaponpush(ZREF rActor, ZREF rWeapon)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return false;
        auto* pWeapon = static_cast<ZItem*>(ZGEOM::RefToPtr(rWeapon));
        if (!pWeapon)
            return false;
        auto* pTemplate = Hitman::ZHM3ItemTool::GetHM3ItemTemplateWeapon(pWeapon);
        return pTemplate && pActor->TriggerWeaponPush(pTemplate);
    }

    bool Zhm3Actor__Isaiminposition(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && pActor->m_bAimInPosition;
    }

    bool Zhm3Actor__Isaimingattarget(ZREF rActor, ZREF rTarget, float tolerance, ZREF& rAimedTarget, v3& aimPosition)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && rTarget && pActor->CheckFireLine(rTarget, tolerance, rAimedTarget, aimPosition);
    }

    bool Zhm3Actor__Reloadweapon(ZREF rActor, bool instant)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && pActor->UpdateWeaponMaintenance(instant);
    }

    int Zhm3Actor__Numberofshotsleft(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return 0;
        auto* pWeapon = ref_cast<ZItemWeapon>(pActor->GetWeapon());
        return pWeapon ? pWeapon->GetProjectilesInMagazine() : 0;
    }

    bool Zhm3Actor__Isbodyknownandunchanged(ZREF rActor, ZREF rBody)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return !pActor || pActor->IsStoredBody(rBody);
    }

    void Zhm3Actor__Registerdeadbody(ZREF rActor, ZREF rBody)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->StoreBody(rBody);
    }

    bool Zhm3Actor__Isobjectvisible(ZREF rActor, ZREF rObject)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && rObject && ZCheckVisible::Instance().IsObjectVisibleToSeer(pActor, ZGEOM::RefToPtr(rObject));
    }

    bool Zhm3Actor__Objectisinfront(ZREF rActor, ZREF rObject)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return false;
        ZVector3 position;
        ZGEOM::RefToPtr(rObject)->GetWorldPosition(position);
        pActor->GetLocalPoint(position);
        return position.z <= 0.0f;
    }

    float Zhm3Actor__Chkcolibeforeactor(ZREF rActor, float distance, float radius, v3& position)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return 0.0f;
        ZMat3x3 matrix;
        ZVector3 origin;
        pActor->GetRootTM(matrix, origin);
        ZVector3 forward{matrix.data[0], matrix.data[1], matrix.data[2]};
        COLI coli;
        coli.lp = origin + forward * -distance;
        coli.lp.y += radius;
        coli.ln = ZVector3{0.0f, -(radius + 10.0f), 0.0f};
        if (g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(&coli, GT_StdObjs, 51, -1, true, false))
        {
            position = coli.cp;
            return coli.cp.y - origin.y;
        }
        position = ZVector3{0.0f, 0.0f, -distance};
        pActor->GetRootPoint(position);
        return 0.0f;
    }

    ZREF Zhm3Actor__Isitemininventory(ZREF rActor, const char* itemName)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return 0;
        auto* pInventory = static_cast<Hitman::CInventory*>(pActor->FindEvent("Inventory"));
        return pInventory ? pInventory->IsItemTypeInInventory(itemName) : 0;
    }

    bool Zhm3Actor__Additemtoinventory(ZREF rActor, ZREF rItem)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return false;
        auto* pInventory = static_cast<Hitman::CInventory*>(pActor->FindEvent("Inventory"));
        return pInventory && pInventory->AddItem(rItem) != nullptr;
    }

    bool Zhm3Actor__Removeitemfrominventory(ZREF rActor, ZREF rItem)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return false;
        auto* pInventory = static_cast<Hitman::CInventory*>(pActor->FindEvent("Inventory"));
        if (!pInventory)
            return false;
        pInventory->RemoveItem(rItem);
        bool result = false;
        pInventory->IsItemInInventory(rItem, &result);
        return result;
    }

    void Zhm3Actor__Dumpinventorytoground(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return;
        auto* pInventory = static_cast<Hitman::CInventory*>(pActor->FindEvent("Inventory"));
        if (!pInventory)
            return;
        auto* pItems = pInventory->GetInventoryList();
        ZMat3x3 matrix;
        ZVector3 position;
        pActor->GetRootTM(matrix, position);
        for (int i = 0; i < pItems->Count(); ++i)
        {
            auto* pItem = static_cast<ZItem*>(ZGEOM::RefToPtr(pItems->GetRefNr(i)));
            pItem->SetRootTM(matrix, position);
            auto* pGroup = pActor->m_baseGeom->ParentGroup()->m_baseGeom->ParentGroup();
            pItem->SetItemOwner(0, pGroup, true, true);
            pItem->SetState(static_cast<ITEMSTATE>(4), nullptr);
            pItem->SetState(static_cast<ITEMSTATE>(1), nullptr);
        }
    }

    ZREF Zhm3Actor__Undress(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return 0;
        auto* pSuit = static_cast<Hitman::ZHM3HmAs*>(ZGEOM::RefToPtr(pActor->GetHitmanAs()));
        if (!pSuit)
            return 0;
        auto* pBundle = pSuit->GetClothBundle();
        if (!pBundle)
            return 0;
        const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg("MSG_ChangeNude", 0, __FILE__, __LINE__);
        pActor->SendCommand(pActor, message, nullptr);
        ZMat3x3 matrix;
        ZVector3 position;
        pActor->GetRootTM(matrix, position);
        pBundle->PlaceOnLevel(matrix, position);
        return pBundle->GetRef();
    }

    bool Zhm3Actor__Dress(ZREF rActor, ZREF rClothes)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return false;
        auto* pBundle = static_cast<Hitman::ZHM3ClothBundle*>(ZGEOM::RefToPtr(rClothes));
        if (!pBundle || !pBundle->Active() || !ZGEOM::RefToPtr(pBundle->m_rHitmanAs))
            return false;
        const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg("MSG_ChangeNormalCloth", 0, __FILE__, __LINE__);
        pActor->SendCommand(pActor, message, nullptr);
        pBundle->RetireFromLevel();
        return true;
    }

    void Zhm3Actor__Dialoglisten(ZREF rActor)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->DialogListen(g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) >= 0.5f);
    }

    void Zhm3Actor__Dialogtalk(ZREF rActor)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->DialogTalk(g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) >= 0.5f);
    }

    void Zhm3Actor__Throwknifeatref(ZREF rActor, ZREF rKnife, ZREF rTarget)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->ThrowKnifeAtRef(rKnife, rTarget);
    }

    bool Zhm3Actor__Findsitdowngeom(ZREF rActor, v3& position, v3& direction, int& seatIndex, int flags, ZREF rIgnore)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return false;
        bool barSeat = false;
        const bool result = pActor->FindFurnitureUse(position, direction, barSeat, flags, rIgnore);
        seatIndex = barSeat;
        return result;
    }

    int Zhm3Actor__Sitdown(ZREF rActor, anim animId, bool instant)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? pActor->StartFurnitureAnim(ResolveScriptActorAnim(pActor, animId), instant) : 0;
    }

    int Zhm3Actor__Sitdowninstant(ZREF rActor, anim animId, bool instant)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->FinishFurnitureAnim(ResolveScriptActorAnim(pActor, animId), instant);
        // PC 0x635470 explicitly returns zero after applying the instant pose.
        return 0;
    }

    bool Zhm3Actor__Movechairifapplicable(ZREF rActor, anim animId, bool instant)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && pActor->CanMoveChair(ResolveScriptActorAnim(pActor, animId), instant);
    }

    void Zhm3Actor__Movechair(ZREF rActor, anim animId, bool instant)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->StartActionMoveChair(ResolveScriptActorAnim(pActor, animId), instant);
    }

    void Zhm3Actor__Situp(ZREF rActor)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            if (pActor->m_pChair)
            {
                auto* pFurniture = static_cast<Hitman::ZFurniture*>(pActor->m_pChair->FindEvent("Furniture"));
                ZASSERT(pFurniture);
                pFurniture->RemoveUser(pActor);
                pActor->m_pChair = nullptr;
            }
        }
    }

    bool Zhm3Actor__Findliedowngeom(ZREF rActor, v3& position, v3& direction, bool allowOccupied)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && pActor->FindBedUse(position, direction, allowOccupied);
    }

    int Zhm3Actor__Liedown(ZREF rActor, bool instant)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? pActor->StartSleepAnim(instant) : 0;
    }

    ZREF Zhm3Actor__Findlightswitch(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? pActor->FindNearestLightSwitch() : 0;
    }

    void Zhm3Actor__Togglelightswitch(ZREF rActor, ZREF rLightSwitch, bool on)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        auto* pSwitch = ZGEOM::RefToPtr(rLightSwitch);
        if (pActor && pSwitch)
        {
            const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg(
                on ? "ToggleOn" : "ToggleOff", 0, __FILE__, __LINE__);
            pSwitch->SendCommand(message, nullptr, pActor);
        }
    }

    bool Zhm3Actor__Getlightswitchstate(ZREF rActor, ZREF rLightSwitch)
    {
        if (auto* pGeom = ZGEOM::RefToPtr(rLightSwitch))
        {
            if (auto* pSwitch = static_cast<Hitman::ZLightSwitch*>(pGeom->FindEvent("LightSwitch")))
                return pSwitch->m_bState;
        }
        return true;
    }

    int Zhm3Actor__Getbodyposition(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor ? pActor->m_eBodyPosition : Hitman::eUnknown;
    }

    void Zhm3Actor__Setbodyposition(ZREF rActor, int bodyPosition)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_eBodyPosition = static_cast<Hitman::EActorBodyPosition>(bodyPosition);
    }

    void Zhm3Actor__Setbodypositionunknown(ZREF rActor)
    {
        Zhm3Actor__Setbodyposition(rActor, Hitman::eUnknown);
    }

    void Zhm3Actor__Setbodypositionnormal(ZREF rActor)
    {
        Zhm3Actor__Setbodyposition(rActor, Hitman::eNormal);
    }

    void Zhm3Actor__Sethmescort(ZREF rActor, ZREF rEscort)
    {
        auto* pEscort = ZGEOM::RefToPtr(rEscort);
        if (pEscort->IsDerivedFrom<Hitman::ZHM3Actor>())
            static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3->m_pEscort = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rEscort));
    }

    ZREF Zhm3Actor__Gethmescort(ZREF rActor)
    {
        auto* pEscort = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3->m_pEscort;
        return pEscort ? pEscort->GetRef() : 0;
    }

    void Zhm3Actor__Playsound(ZREF rActor, eAudioEvent audioEvent)
    {
        Zhm3Actor__Generateaudioevent(rActor, audioEvent);
    }

    bool Zhm3Actor__Isweaponallowed(ZREF rActor, ZREF rWeapon)
    {
        auto* pSuit = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3->m_pCurrentSuit;
        if (!pSuit || !pSuit->m_rtWeaponsAllowed.Count())
            return false;
        for (int i = 0; i < pSuit->m_rtWeaponsAllowed.Count(); ++i)
        {
            auto* pGeom = ZGEOM::RefToPtr(pSuit->m_rtWeaponsAllowed.GetRefNr(i));
            if (!pGeom)
                continue;
            const bool weapon = pGeom->IsDerivedFrom<Hitman::ZHM3ItemWeapon>();
            if (!weapon && !pGeom->IsDerivedFrom<Hitman::ZHM3ItemTemplateWeapon>())
                continue;
            auto* pTemplate = weapon ? static_cast<ZItem*>(pGeom)->GetItemTemplate() : pGeom;
            if (!pTemplate)
                return false;
            if (pTemplate->GetRef() == rWeapon)
                return true;
        }
        return false;
    }

    bool Zhm3Actor__Isweaponfoundathitman(ZREF rActor)
    {
        auto* pGame = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        auto* pBox = static_cast<Hitman::ZFriskBox*>(ZGEOM::RefToPtr(pGame->GetGuardsFriskBox(rActor)));
        bool found = false;
        if (pGame->m_LevelControl)
        {
            bool handled = false;
            found = pGame->m_LevelControl->IsWeaponFoundAtHitman(handled);
            if (handled)
                return found;
        }
        auto* pHitman = pGame->m_Hitman3;
        auto* pInventory = pHitman->m_pInventory;
        if (pInventory && pInventory->Count())
        {
            RefRun run;
            pInventory->RunInitNxtRef(&run);
            for (ZREF ref = pInventory->RunNxtRef(&run); run; ref = pInventory->RunNxtRef(&run))
            {
                auto* pWeapon = ref_cast<Hitman::ZHM3ItemWeapon>(ref);
                if (!pWeapon)
                    continue;
                auto* pTemplate = static_cast<Hitman::ZHM3ItemTemplateWeapon*>(pWeapon->GetItemTemplate());
                if (pTemplate && !IsFriskExemptWeaponType(pTemplate->GetHM3ItemType())
                    && !Zhm3Actor__Isweaponallowed(rActor, pTemplate->GetRef())
                    && (!pBox || !pBox->IsIgnoredWeapon(ref)) && pWeapon->IsDetectable())
                    return true;
            }
            if (!found && GetDetectableWeaponSuitcase(pHitman))
                return true;
        }
        return found;
    }

    ZREF Zhm3Actor__Transferhitmanweaponstoactor(ZREF rActor)
    {
        auto* pGame = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        if (pGame->m_LevelControl)
        {
            bool handled = false;
            pGame->m_LevelControl->TransferHitmanWeaponsToActor(rActor, handled);
            if (handled)
                return 0;
        }
        auto* pBox = static_cast<Hitman::ZFriskBox*>(ZGEOM::RefToPtr(pGame->GetGuardsFriskBox(rActor)));
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return 0;
        auto* pHitman = pGame->m_Hitman3;
        if (!pActor->FindEvent("Inventory"))
            pActor->AddEvent("ZGEOM_Inventory");
        REFTAB keep(5, 0);
        const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "MSG_ADDITEMTOINVENTORY", 0, __FILE__, __LINE__);
        auto* pInventory = pHitman->m_pInventory;
        if (pInventory && pInventory->Count())
        {
            RefRun run;
            pInventory->RunInitNxtRef(&run);
            for (ZREF ref = pInventory->RunNxtRef(&run); run; ref = pInventory->RunNxtRef(&run))
            {
                auto* pWeapon = ref_cast<Hitman::ZHM3ItemWeapon>(ref);
                if (!pWeapon)
                    continue;
                auto* pTemplate = static_cast<Hitman::ZHM3ItemTemplateWeapon*>(pWeapon->GetItemTemplate());
                if (!pTemplate)
                    continue;
                if (IsFriskExemptWeaponType(pTemplate->GetHM3ItemType())
                    || Zhm3Actor__Isweaponallowed(rActor, pTemplate->GetRef())
                    || (pBox && pBox->IsIgnoredWeapon(ref)) || !pWeapon->IsDetectable())
                    keep.Add(ref);
                else
                    pActor->SendCommand(message, reinterpret_cast<void*>(static_cast<uintptr_t>(ref)), nullptr);
            }
        }
        pHitman->RemoveWeaponsFromInventory(&keep);
        if (auto* pSuitcase = GetDetectableWeaponSuitcase(pHitman))
        {
            pHitman->StartActionPutDownSuitcase();
            pBox->AddSuitcase(pSuitcase->GetRef());
            return pSuitcase->GetRef();
        }
        pHitman->PlayTransferWeaponAnim();
        return 0;
    }

    bool Zhm3Actor__Isonback(ZREF rActor)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return false;
        ZMat3x3 matrix;
        pActor->GetIKBoneMat(pActor->PelvisBoneIndex(), matrix);
        return matrix.data[7] > 0.0f;
    }

    void Zhm3Actor__Setneardeath(ZREF rActor, bool nearDeath)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_Flags.m_bNearDeath = nearDeath;
    }

    void Zhm3Actor__Dropbloodstain(ZREF rActor)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            if (!pActor->m_Flags.m_bBloodStainDropped && !pActor->CreateBloodPoolAndCheckRetry())
                pActor->m_Flags.m_bBloodStainDropped = true;
        }
    }

    void Zhm3Actor__Activatebloodspurt(ZREF rActor, int bloodSpurt, v3& position)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            if (bloodSpurt)
                pActor->ActivateBloodSpurt(bloodSpurt, position, Hitman::BloodSpurt);
        }
    }

    bool Zhm3Actor__Wantbloodstain(ZREF rActor, bool wantBloodStain)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor && pActor->WantBloodStain(wantBloodStain);
    }

    void Zhm3Actor__Setwantbloodonhit(ZREF rActor, bool wantBloodOnHit)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
            pActor->m_ExtraFlags.m_bWantBloodOnHit = wantBloodOnHit;
    }

    bool Zhm3Actor__Isactor(ZREF rActor, ZREF rTarget)
    {
        return ref_cast<Hitman::ZHM3Actor>(rTarget) != nullptr;
    }

    bool Zhm3Actor__Ishitmandraggingactor(ZREF rActor, ZREF rTarget)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rTarget));
        if (!pActor)
            return false;
        const ZREF rDragPerson = pActor->m_pDragPerson ? pActor->m_pDragPerson->GetRef() : 0;
        return rDragPerson == static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_rPlayer;
    }

    bool Zhm3Actor__Iswearingclothes(ZREF rActor, ZREF rClothes)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rClothes));
        return pActor && pActor->IsWearingClothes();
    }

    ZREF Zhm3Actor__Getoriginalsuit(ZREF rActor, ZREF rClothes)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rClothes));
        return pActor ? pActor->GetHitmanAs() : 0;
    }

    bool Zhm3Actor__Getflankingpos(ZREF rActor, ZREF rTarget, eDirection direction, v3& position)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        return pActor->GetFlankingPos(rTarget, direction, position);
    }

    bool Zhm3Actor__Getbodycheckposdir(ZREF rActor, ZREF rBody, v3& position, v3& direction)
    {
        auto* pBody = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rBody));
        return pBody && pBody->GetBodyCheckPosDir(position, direction);
    }

    void Zhm3Actor__Getposonpath(ZREF rActor, ZREF rPath, float distance, v3& position)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->GetPosOnPath(rPath, distance, position);
    }

    void Zhm3Actor__Blowhitmandisguise(ZREF rActor)
    {
        static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3->OnActorBlowingHitmansCover(rActor);
    }

    void Zhm3Actor__Generateaudioevent(ZREF rActor, eAudioEvent audioEvent)
    {
        if (auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor))
        {
            ZVector3 position{0.0f, 0.0f, 0.0f};
            ZVector3 direction{0.0f, 0.0f, 1.0f};
            pActor->m_baseGeom->ParentGroup()->AddSound3d(direction, position, 0, audioEvent, rActor, 0);
        }
    }

    void Zhm3Actor__Playactorspeech(ZREF rActor, eAudioType audioType, eAudioEvent audioEvent)
    {
        if (!g_pSysInterface->m_pSoundDll)
            return;
        auto* actor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        if (!actor)
            return;
        auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        if (game->m_Hitman3->IsDead() || actor->m_ExtraFlags.m_bInContainer)
            return;
        if (audioEvent != eAudioEvent_NONE)
            Zhm3Actor__Generateaudioevent(rActor, audioEvent);

        // PC 0x6A8150, byte-index table at 0x6A834C (indexed by audioType, not event).
        float actorInterval;
        float globalInterval = 0.0f;
        float repeatInterval = 0.0f;
        switch (audioType)
        {
        case eAudioType_PAIN: case eAudioType_CUTTHROAT:
        case eAudioType_STRANGLE: case eAudioType_PUSHED:
        case eAudioType_MOANING: case eAudioType_SUFFERING:
        case eAudioType_NOTORIETYRECOGNITION: case eAudioType_NOTORIETYATTACK:
            actorInterval = 2.0f;
            break;
        case eAudioType_DIE:
            actorInterval = 0.0f;
            break;
        case eAudioType_IDLE:
            actorInterval = 180.0f;
            globalInterval = 2.0f;
            repeatInterval = 30.0f;
            break;
        case eAudioType_PANIC:
            actorInterval = 15.0f;
            globalInterval = 0.5f;
            repeatInterval = 5.0f;
            break;
        case eAudioType_FRISKSTART: case eAudioType_FRISKWEAPONFOUND:
        case eAudioType_FRISKCONFISCATE: case eAudioType_FRISKOK:
        case eAudioType_TRESPASS3: case eAudioType_TRESPASS2: case eAudioType_TRESPASS1:
        case eAudioType_FRISKHMRUNSTHROUGH: case eAudioType_FRISKHMWITHGUN1:
        case eAudioType_FRISKHMWITHGUN2: case eAudioType_FRISKHMWITHGUN3:
        case eAudioType_FRISKHMWONTSTANDSTILL1: case eAudioType_FRISKHMWONTSTANDSTILL2:
        case eAudioType_FRISKHMWONTSTANDSTILL3: case eAudioType_FRISKHMWITHGUNAGGRESSIVE1:
        case eAudioType_FRISKHMWITHGUNAGGRESSIVE2:
            actorInterval = 5.0f;
            break;
        case eAudioType_CHATTER:
            actorInterval = 120.0f;
            globalInterval = 1.0f;
            repeatInterval = 5.0f;
            break;
        default:
            if (static_cast<unsigned int>(audioType) >= eAudioType_PICKLOCKWARNING1)
                return;
            actorInterval = 30.0f;
            globalInterval = 1.0f;
            repeatInterval = 3.0f;
            break;
        }
        if (!game->m_LevelControl)
            return;
        if (audioType == eAudioType_IDLE)
        {
            auto* soundDll = g_pSysInterface->GetSoundDll();
            auto* listenerRoom = soundDll->GetListenerRoom();
            auto* ownerRoom = actor->BaseGeom()->GetOwnerRoom();
            auto* graph = soundDll->GetGraph();
            const bool audible = !graph || graph->TestRooms(
                listenerRoom->m_lSoundGraphId, ownerRoom->m_lSoundGraphId, false);
            const float distance = actor->GetDistanceToObject(soundDll->GetCameraListener());
            if (!audible || !(distance < 3000.0f))
                return;
        }
        // PC 0x637390 resolves the definition byte before virtual resource/filter dispatch.
        if (g_pSysInterface->m_pSoundDll)
        {
            const int soundIndex = actor->m_SoundDef.GetSoundFromEnumIndex(static_cast<uint8_t>(audioType));
            actor->PlaySpeechResourceWithFilter(soundIndex, 0, actorInterval, globalInterval, repeatInterval);
        }
    }

    int Zhm3Actor__Playresourceasspeech(ZREF rActor, int resourceId)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        return pActor ? pActor->PlaySpeechResource(resourceId, 0) : 0;
    }

    int Zhm3Actor__Playlocaleresourceasspeech(ZREF rActor, const char* resourceName)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        if (!pActor)
            return 0;
        Resource resource;
        g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResource(resourceName, &resource);
        const auto resourceId = resource.GetSoundResourceId();
        return resourceId ? pActor->PlaySpeechResource(resourceId, 0) : 0;
    }

    int Zhm3Actor__Getlocalesoundresource(ZREF rActor, const char* resourceName)
    {
        Resource resource;
        g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResource(resourceName, &resource);
        return resource.GetSoundResourceId();
    }

    int Zhm3Actor__Playrandomlocaleresourceasspeech(ZREF rActor, const char* resourceName)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        if (!pActor)
            return 0;
        auto* pResources = g_pSysInterface->m_pEngineData->m_pLocaleResources;
        Resource resource;
        const int count = pResources->GetNumElements(resourceName);
        if (!count)
            return 0;
        const float random = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        pResources->GetElementResource(resourceName, static_cast<int>(random * count), &resource);
        const auto resourceId = resource.GetSoundResourceId();
        return resourceId ? pActor->PlaySpeechResource(resourceId, 0) : 0;
    }

    bool Zhm3Actor__Isspeechplaying(ZREF rActor)
    {
        auto* pActor = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rActor));
        return pActor && pActor->m_rSpeechSound
            && g_pSysInterface->m_pEngineData->SRefToPtr(pActor->m_rSpeechSound) != nullptr;
    }

    void Zhm3Actor__Stopspeech(ZREF rActor)
    {
        if (auto* pActor = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rActor)))
            pActor->StopSpeech(false);
    }

    void Zhm3Actor__Bite(ZREF rActor, int16_t animVariation, v3 from, v3 to, float blendIn, float blendOut)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
        {
            auto* pAnim = ResolveScriptActorAnim(pActor, static_cast<anim>(animVariation));
            pActor->Bite(Animation::instance->ToIndex(pAnim), from, to, blendIn, blendOut);
        }
    }

    void Zhm3Actor__Punch(ZREF rActor)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->Punch(g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) > 0.5f);
    }

    void Zhm3Actor__Stungunattack(ZREF rActor)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->StunGunAttack();
    }

    void Zhm3Actor__Activaterigidbody(ZREF rActor)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->ActivateRigidBody(nullptr);
    }

    void Zhm3Actor__Userigidbodyonpush(ZREF rActor, bool enabled)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->m_Flags.m_bUseRigidBodyOnPush = enabled;
    }

    void Zhm3Actor__Useubragdoll(ZREF rActor, bool enabled)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->m_Flags.m_bUseUBRagdoll = enabled;
    }

    void Zhm3Actor__Dragbody(ZREF rActor, ZREF rBody)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
        {
            auto* pBody = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rBody));
            if (pBody)
                pBody->DisableDrag(false);
            pActor->DragBody(pBody);
        }
    }

    bool Zhm3Actor__Actorbeingpushed(ZREF rActor)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        return pActor && pActor->IsBeingPushed();
    }

    bool Zhm3Actor__Isactorbeingkilled(ZREF rActor, ZREF rTarget)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rTarget));
        return pActor && pActor->m_Flags.m_bIsBeingKilled;
    }

    void Zhm3Actor__Changeintobodybag(ZREF rActor, ZREF rTarget)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rTarget));
        if (!pActor)
            return;
        auto* pGroup = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_pBodyBagGroup;
        if (pGroup)
        {
            pActor->SetBodyBag();
            pActor->ChangeMesh(pGroup);
        }
    }

    bool Zhm3Actor__Isbodybag(ZREF rActor, ZREF rTarget)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rTarget));
        return pActor && pActor->m_Flags.m_bIsBodyBag;
    }

    bool Zhm3Actor__Maybebodybagged(ZREF rActor, ZREF rTarget)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rTarget));
        return pActor && pActor->m_Flags.m_bMayBeBodyBagged;
    }

    void Zhm3Actor__Setmaybebodybagged(ZREF rActor, bool maybeBodyBagged)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->m_Flags.m_bMayBeBodyBagged = maybeBodyBagged;
    }

    void Zhm3Actor__Setignorehelprequests(ZREF rActor, bool ignoreHelpRequests)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->m_Flags.m_bIgnoreHelpRequest = ignoreHelpRequests;
    }

    void Zhm3Actor__Setissearching(ZREF rActor, bool isSearching)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->m_Flags.m_bIsSearching = isSearching;
    }

    void Zhm3Actor__Disabledrag(ZREF rActor, ZREF rBody)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rBody)))
            pActor->DisableDrag(false);
    }

    int Zhm3Actor__Getnumberofavailableragdolls(ZREF rActor)
    {
        return ZGEOM::RefToPtr(rActor) ? g_pRenderDll->GetRagdollContainer()->NumberOfAvailableRagdolls() : 0;
    }

    void Zhm3Actor__Setactorspecies(ZREF rActor, int actorSpecies)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->SetActorSpecies(actorSpecies);
    }

    void Zhm3Actor__Sendeventtoactorswithinbox(ZREF rActor, ZSC_EVENT event, ZREF rBox)
    {
        auto* pBox = ZGEOM::RefToPtr(rBox);
        ZASSERT(pBox);
        ZMat3x3 matrix;
        ZVector3 position, size;
        pBox->GetRootTM(matrix, position);
        pBox->GetSize(size);
        auto* pActor = ZGEOM::RefToPtr(rActor);
        ZASSERT(pActor);
        ZBaseGeom* geoms[32];
        const auto count = ZCollisionBase::s_pCollisionBase->GetGeomsInBox(
            geoms, geoms + 32, GT_StdObjs, matrix, position, size, 2, false, true, true);
        ZGEOM* actors[32];
        uint32_t actorCount = 0;
        for (uint32_t i = 0; i < count; ++i)
        {
            if (auto* pOther = geom_cast<ZLNKWHANDS>(geoms[i]->GetGeom()))
                actors[actorCount++] = pOther;
        }
        for (uint32_t i = 0; i < actorCount; ++i)
        {
            auto* pOther = actors[i];
            ZASSERT(pOther);
            if (pOther != pActor)
                pOther->SendCommand(event.zmsg, event.pData, nullptr);
        }
    }

    int Zhm3Actor__Playanimwithcamerabone(ZREF rActor, anim animId)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        if (!pActor)
            return 0;
        auto* pAnim = ResolveScriptActorAnim(pActor, animId);
        const int index = Animation::instance->ToIndex(pAnim);
        if (index == -1)
            return 0;
        return pActor->PlayCameraBoneAnim(Animation::instance->FromIndex(index), 1, 0.0f, -1.0f, 1.0f);
    }

    ZREF Zhm3Actor__Findclosestcharactertype(ZREF rActor, int actorType, v3 position, float radius)
    {
        auto* pActor = ZGEOM::RefToPtr(rActor);
        if (!pActor)
            return 0;
        const bool directional = vlen(position) > 0.5f;
        if (directional)
            vnorm(position);
        ZVector3 origin;
        pActor->GetWorldPosition(origin);
        PF4::ZLocation location;
        auto* pEngine = g_pSysInterface->m_pEngineData;
        pEngine->m_pPathfinder4Data->MapLocation(origin, location);
        auto* pTracker = pEngine->m_pEntityTracker;
        const int type = pTracker->ActorType();
        PF4::ZInterface::ZResult results[32];
        const int count = pTracker->GetClosest(location, results, 32, radius, type);
        const uint32_t roles[] = {1, 2, 4, 8, 16, 32};
        ZREF result = 0;
        float closest = radius;
        for (int i = 0; i < count; ++i)
        {
            auto* pNode = results[i].pNode;
            if (pNode->m_Type != type)
                continue;
            auto* pCandidate = pNode->GetOwner<Hitman::ZHM3Actor>();
            if ((actorType & roles[pCandidate->m_eCharacterType]) == 0 || pCandidate == pActor
                || pCandidate->GetActorState() != ZActor::ACTORSTATE_AWAKE
                || !(pCandidate->m_fTension < 60.0f) || pCandidate->m_Flags.m_bIgnoreHelpRequest)
                continue;
            if (directional)
            {
                ZVector3 direction;
                pCandidate->GetWorldPosition(direction);
                direction = direction - origin;
                vnorm(direction);
                if (vdot(direction, position) < 0.0f)
                    results[i].fDistance += radius;
            }
            if (results[i].fDistance < closest)
            {
                result = pCandidate->GetRef();
                closest = results[i].fDistance;
            }
        }
        return result;
    }

    void Zhm3Actor__Disableragdollanddieanim(ZREF rActor)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->m_ExtraFlags.m_bDieWithoutRagdollOneshot = true;
    }

    void Zhm3Actor__Dummy(ZREF rActor)
    {
    }

    void Zhm3Actor__Repairutilbox(ZREF rActor, ZREF rUtilBox)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        auto* pUtilBox = ZGEOM::RefToPtr(rUtilBox);
        ZASSERT(pUtilBox);
        ZASSERT(pActor);
        if (pUtilBox && pActor)
            pActor->StartRepairUtilityBoxAction(pUtilBox->GetRef());
    }

    void Zhm3Actor__Terminatecurrentlnkaction(ZREF rActor)
    {
        if (auto* pActor = static_cast<ZIKLNKOBJ*>(ZGEOM::RefToPtr(rActor)))
            pActor->RemoveCurrentLnkAction();
    }

    int Zhm3Actor__Getsecuritydeviceloopingsound(ZREF rActor, ZREF rSecurityDevice)
    {
        if (!rSecurityDevice)
            return 0;
        auto* item = static_cast<ZItem*>(ZGEOM::RefToPtr(rSecurityDevice));
        auto* pItemTemplate = item->GetItemTemplate();
        ZASSERT(pItemTemplate);
        auto* audio = static_cast<Hitman::CMetalDetectorAudioDef*>(pItemTemplate->FindEvent("MetalDetectorAudioDef"));
        return audio ? audio->m_iScannerLoop : 0;
    }

    int Zhm3Actor__Getsecuritydeviceweaponfoundsound(ZREF rActor, ZREF rSecurityDevice)
    {
        if (!rSecurityDevice)
            return 0;
        auto* item = static_cast<ZItem*>(ZGEOM::RefToPtr(rSecurityDevice));
        auto* pItemTemplate = item->GetItemTemplate();
        ZASSERT(pItemTemplate);
        auto* audio = static_cast<Hitman::CMetalDetectorAudioDef*>(pItemTemplate->FindEvent("MetalDetectorAudioDef"));
        return audio ? audio->m_iWeaponFound : 0;
    }

    void Zhm3Actor__Activateragdollnextframe(ZREF rActor)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->ActivateRagdollNextFrame();
    }

    void Zhm3Actor__Activateragdoll(ZREF rActor)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->ActivateRagdoll(true, true, false);
    }

    void Zhm3Actor__Hitragdoll(ZREF rActor, v3 position, v3 impulse, float force)
    {
        if (auto* pActor = static_cast<ZIKLNKOBJ*>(ZGEOM::RefToPtr(rActor)))
            pActor->HitRagdoll(position, impulse, force);
    }

    bool Zhm3Actor__Ishitmanvisible(ZREF rActor)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        return pActor && pActor->m_Flags.m_bHitmanVisible;
    }

    void Zhm3Actor__Setignoredisguise(ZREF rActor, bool ignoreDisguise)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->m_Flags.m_bIgnoreDisguise = ignoreDisguise;
    }

    bool Zhm3Actor__Isignoredisguise(ZREF rActor)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        return !pActor || pActor->m_Flags.m_bIgnoreDisguise;
    }

    bool Zhm3Actor__Canplayanimpf(ZREF rActor, anim animId, int flags)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        if (!pActor)
            return false;
        auto* pAnim = ResolveScriptActorAnim(pActor, animId);
        if (Animation::instance->ToIndex(pAnim) < 0 || !pAnim)
            return false;
        return pActor->CanPlayAnimSegmentPF(pAnim, 0.0f, static_cast<float>(pAnim->Length()), static_cast<int16_t>(flags) < 0);
    }

    void Zhm3Actor__Setposdiractor(ZREF rActor, v3& position, v3& direction)
    {
        auto* pGroup = ZGEOM::RefToPtr(rActor)->m_baseGeom->ParentGroup();
        if (pGroup)
        {
            ZVector3 up{0.0f, 1.0f, 0.0f};
            ZMat3x3 matrix;
            createmat(matrix, direction, up);
            pGroup->SetRootTM(matrix, position);
        }
    }

    float Zhm3Actor__Calculatestopdistancetoavoidobstacle(ZREF rActor)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        return pActor ? pActor->CalculateStopDistanceToAvoidObstacle() : 0.0f;
    }

    void Zhm3Actor__Setinterruptable(ZREF rActor, bool interruptable)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->m_Flags.m_bIsInInterruptableState = interruptable;
    }

    void Zhm3Actor__Positionlock(ZREF rActor)
    {
        if (auto* pActor = static_cast<ZActor*>(ZGEOM::RefToPtr(rActor)))
            pActor->m_bPositionLock = true;
    }

    void Zhm3Actor__Positionunlock(ZREF rActor)
    {
        if (auto* pActor = static_cast<ZActor*>(ZGEOM::RefToPtr(rActor)))
            pActor->m_bPositionLock = false;
    }

    bool Zhm3Actor__Isanimubanim(ZREF rActor, anim animId)
    {
        auto* pActor = ref_cast<Hitman::ZHM3Actor>(rActor);
        if (!pActor)
            return false;
        auto* pAnim = ResolveScriptActorAnim(pActor, animId);
        return pAnim && (pAnim->m_OldControl & 0x10) != 0;
    }

    float Zhm3Actor__Getangletoactor2(ZREF rActor, ZREF rTarget, ZREF rReference)
    {
        auto* pTarget = ZGEOM::RefToPtr(rTarget);
        auto* pReference = ZGEOM::RefToPtr(rReference);
        return pTarget && pReference ? pTarget->GetAngleToObject(pReference) : 0.0f;
    }

    void Zhm3Actor__Addmouthemitter(ZREF rActor, ZREF rEmitter)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->AddMouthEmitter(rEmitter);
    }

    void Zhm3Actor__Removemouthemitter(ZREF rActor, ZREF rEmitter)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->RemoveMouthEmitter(rEmitter);
    }

    void Zhm3Actor__Onpickupitem(ZREF rActor, ZREF rItem)
    {
        if (!ZGEOM::RefToPtr(rActor))
            return;
        auto* pItem = static_cast<Hitman::ZHM3ItemWeapon*>(ZGEOM::RefToPtr(rItem));
        if (pItem && static_cast<int>(pItem->GetHM3ItemType()) == 8)
        {
            static_cast<Hitman::ZHM3ItemBomb*>(pItem)->m_pPlaceBombActionGeom = nullptr;
            const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg("RemoveTriggerLine", 0, __FILE__, __LINE__);
            pItem->SendCommand(message, nullptr, nullptr);
        }
    }

    bool Zhm3Actor__Isenteringorleavingelevator(ZREF rActor)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        return pActor && pActor->m_sActorElevatorInfo.bMoving
            && (pActor->m_sActorElevatorInfo.eAEState == Hitman::AE_MOVE_INSIDEELEVATOR
                || pActor->m_sActorElevatorInfo.eAEState == Hitman::AE_MOVE_OUTSIDEELEVATOR);
    }

    bool Zhm3Actor__Isinorusingelevator(ZREF rActor)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        return pActor && (pActor->IsInElevator() || pActor->m_sActorElevatorInfo.eAEState != Hitman::AE_NONE);
    }

    bool Zhm3Actor__Isinoutsidelocation(ZREF rActor)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        return pActor && pActor->m_bIsInOutsideLocation;
    }

    ZREF Zhm3Actor__Isinelevator(ZREF rActor)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        // PC 0x6323A0 returns the elevator ref, not a boolean.
        return pActor ? pActor->m_rContainingElevator : 0;
    }

    ZREF Zhm3Actor__Getelevatorhatchgeom(ZREF rActor)
    {
        ZREF rHatch = 0;
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        if (!pActor)
            return 0;
        const ZREF rElevator = pActor->m_rContainingElevator;
        if (!rElevator)
            return 0;
        const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg("GetHatchGeom", 0, __FILE__, __LINE__);
        pActor->SendCommand(rElevator, message, &rHatch);
        return rHatch;
    }

    void Zhm3Actor__Broadcasttoothersinelevator(ZREF rActor, ZREF rElevator, ZSC_EVENT event)
    {
        auto* pActor = ZGEOM::RefToPtr(rActor);
        auto* pElevator = ZGEOM::RefToPtr(rElevator);
        if (!pElevator || !pActor)
            return;
        for (auto* pBase = pElevator->m_baseGeom; pBase; pElevator->RecurGetNext(&pBase))
        {
            if (auto* pOther = geom_cast<Hitman::ZHM3Actor>(pBase->GetGeom()))
            {
                if (pOther != pActor)
                    pOther->SendCommand(event.zmsg, event.pData, nullptr);
            }
        }
    }

    bool Zhm3Actor__Isaccidentkilled(ZREF rActor)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        return pActor && pActor->m_Flags.m_bAccidentKilled;
    }

    bool Zhm3Actor__Ispointinsideelevatorarea(ZREF rActor, v3 position)
    {
        if (!ZGEOM::RefToPtr(rActor))
            return false;
        const ZREF rElevator = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->FindClosestElevator(rActor, 1000.0f);
        if (!rElevator)
            return false;
        auto* pElevator = ZGEOM::RefToPtr(rElevator);
        ZVector3 size, origin;
        ZMat3x3 matrix;
        pElevator->GetSize(size);
        pElevator->GetRootTM(matrix, origin);
        ZVector3 local = position - origin;
        vmtmul(local, local, matrix);
        if (std::fabs(local.x) > size.x)
            return false;
        return std::fabs(local.z) <= size.z;
    }

    void Zhm3Actor__Setsuspectedsuit(ZREF rActor, ZREF rSuit)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
        {
            if (rSuit)
                pActor->m_pSuspectedSuit = static_cast<Hitman::ZHM3HmAs*>(ZGEOM::RefToPtr(rSuit));
        }
    }

    bool Zhm3Actor__Ishitmanhidingbehindnextdoor(ZREF rActor, ZREF& rDoor, v3& position)
    {
        auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        return pActor && pActor->IsHitmanHidingBehindNextDoor(rDoor, position);
    }

    void Zhm3Actor__Idlelookat(ZREF rActor, ZREF rTarget)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->RandomizedLookAt(rTarget);
    }

    void Zhm3Actor__Setdisableragdollforshots(ZREF rActor, bool disable)
    {
        if (auto* pActor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor)))
            pActor->m_ExtraFlags.m_bDisableRagdollForShots = disable;
    }
}
