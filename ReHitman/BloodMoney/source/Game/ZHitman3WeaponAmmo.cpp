#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    Glacier::ZREF ZHitman3::AttachRHandItem(Glacier::ZREF item)
    {
        if (auto* weapon = Glacier::geom_cast<ZHM3ItemWeapon>(Glacier::ZGEOM::RefToPtr(item)))
            UpdateWeaponInfo(&m_RHandWeaponInfo, weapon);
        const auto result = Glacier::ZLNKWHANDS::AttachRHandItem(item);
        if (IsFirstPersonCamera() && item) InvalidateAttachedItems();
        return result;
    }
    Glacier::ZREF ZHitman3::AttachLHandItem(Glacier::ZREF item)
    {
        if (auto* weapon = Glacier::geom_cast<ZHM3ItemWeapon>(Glacier::ZGEOM::RefToPtr(item)))
            UpdateWeaponInfo(&m_LHandWeaponInfo, weapon);
        const auto result = Glacier::ZLNKWHANDS::AttachLHandItem(item);
        if (IsFirstPersonCamera()) InvalidateAttachedItems();
        return result;
    }

    int32_t ZHM3Inventory::GetWeaponAmmoCount(Glacier::ZItemWeapon* weapon)
    {
        if (!weapon) return 0;
        auto* itemTemplate=Glacier::geom_cast<ZHM3ItemTemplateWeapon>(weapon->GetItemTemplate());
        if (!itemTemplate) return 0;
        auto* ammoTemplate=itemTemplate->GetAmmoTemplate(0);
        if (!ammoTemplate) return 0;
        const auto type=static_cast<ZHM3ItemTemplateAmmo*>(ammoTemplate)->GetHM3ItemType();
        auto* ammo=static_cast<Glacier::ZItemAmmo*>(GetItemInInventory(type));
        return ammo ? ammo->GetNrProjectiles() : 0;
    }
    int32_t ZHitman3::GetAmmoFor(Glacier::ZItemWeapon* item)
    {
        if (Glacier::g_pSysInterface->m_pEngineData->m_bInfAmmo) return 999;
        ZASSERT(item && item->IsDerivedFrom<ZHM3ItemWeapon>());
        ZASSERT(item->GetItemTemplate() && item->GetItemTemplate()->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        auto* itemTemplate=static_cast<ZHM3ItemTemplateWeapon*>(item->GetItemTemplate());
        ZASSERT(itemTemplate && itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        if (itemTemplate && !itemTemplate->CanHaveMagazines() && !itemTemplate->CanFireProjectiles()) return 999;
        auto* ammo=GetInventoryAmmoFor(static_cast<ZHM3ItemWeapon*>(item));
        return ammo && ammo->IsDerivedFrom<ZHM3ItemAmmo>() ? ammo->GetNrProjectiles() : 0;
    }
    void ZHitman3::SetAmmoFor(Glacier::ZItemWeapon* item,int amount)
    {
        if (amount<0) amount=0;
        ZASSERT(item && item->IsDerivedFrom<ZHM3ItemWeapon>());
        if (auto* ammo=GetInventoryAmmoFor(static_cast<ZHM3ItemWeapon*>(item))) ammo->SetNrProjectiles(amount);
    }
    Glacier::Animation::Header* ZHM3WeaponsControl::GetCurrentReloadAnimation()
    {
        if (m_pHitman->GetLHandItem()
            && static_cast<int>(m_pHitman->GetLHandItem()->GetItemTemplate()->GetItemSize())==1
            && m_RHandWeaponInfo.m_pAnimReloadOneHand && !m_pHitman->CheckActionQueueForId(9))
        {
            m_pHitman->m_bOneHandReloading=true;
            return m_RHandWeaponInfo.m_pAnimReloadOneHand;
        }
        m_pHitman->m_bOneHandReloading=false;
        return m_RHandWeaponInfo.m_pAnimReloadWeapon;
    }
    void ZHitman3::Reload(Glacier::ZItem* item)
    {
        auto* level=static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
        if (level) level->OnHitmanReloadWeapon(item);
        if (m_CurrentStatus&0x800) DragBody(nullptr);
        ZASSERT(item && item->IsDerivedFrom<Glacier::ZItemWeapon>());
        auto* weapon=static_cast<Glacier::ZItemWeapon*>(item);
        if (!GetAmmoFor(weapon)) return;
        if (IsDualWeaponInBothHands())
        {
            AddAction(13,item->GetRef());
            AddAction(12,GetLHandWeapon()->GetRef());
            m_bReloadIng=true;
            return;
        }
        if (item==GetRHandItem())
        {
            if (GetLHandItem())
            {
                if (static_cast<int>(item->GetItemTemplate()->GetItemHands())==2)
                {
                    if (static_cast<int>(GetLHandItem()->GetItemTemplate()->GetItemSize())==1)
                        SlipLeftHandItem(false);
                    else
                    {
                        if (CheckActionQueueForId(5)) return;
                        AddAction(5,GetLHandItem()->GetRef());
                    }
                }
                else if (static_cast<int>(GetLHandItem()->GetItemTemplate()->GetItemSize())!=0)
                {
                    if (IsCarryingSuitcase(false) || IsCarryingCrate() || GetLHandWeapon())
                    {
                        if (IsCarryingCrate() || GetLHandWeapon()) m_DontAnimateAttachers=1;
                    }
                    else
                    {
                        if (CheckActionQueueForId(9)) return;
                        AddAction(9,GetLHandItem()->GetRef());
                    }
                }
                else
                {
                    if (CheckActionQueueForId(5)) return;
                    AddAction(5,GetLHandItem()->GetRef());
                }
            }
            if (CurrentLnkActionId()==13) return;
            if (IsInScopeMode())
            {
                m_bFakeScopeMode=true;
                m_pCameraControl->SetCameraMode(eCameraMode_1stPerson);
                m_bCameraToggleAllowed=false;
            }
            if (auto* custom=Glacier::geom_cast<ZHM3ItemWeaponCustom>(item))
            {
                ++custom->m_nNumOfReloads;
                UpdateWeaponInfo(&m_RHandWeaponInfo,custom);
            }
            AddAction(13,item->GetRef());
            m_bReloadIng=true;
        }
        else if (item==GetLHandItem() && CurrentLnkActionId()!=12)
        {
            AddAction(12,item->GetRef());
            m_bReloadIng=true;
        }
    }
}
