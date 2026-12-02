#include <SI/SI_Item.h>
#include <SI/SI_Common.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/System/ZSysInterface.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>

#include <string.h>


namespace Glacier
{
    bool Item__Attachrhand(ZREF rActor, ZREF rItem)
    {
        auto* pActor = GetValidIKLnkObj(rActor);
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.AttachRHand pItem is NULL");
            return false;
        }

        if (!pActor)
        {
            ZWARN2("item.AttachRHand pActor is NULL");
            return false;
        }

        auto* pOwner = static_cast<ZGROUP*>(pItem->GetItemOwner());
        if (pOwner != pActor->BaseGeom()->ParentGroup() && pOwner != static_cast<ZGEOM*>(pActor))
        {
            ZWARN2("AttachRHand: %s is not the owner of %s", pActor->Name(), pItem->Name());
            return false;
        }

        pItem->Hide(false);
        pItem->MakeActive();
        pActor->ForceRHandItem(pItem, false);

        return true;
    }

    bool Item__Attachlhand(ZREF rActor, ZREF rItem)
    {
        auto* pActor = GetValidIKLnkObj(rActor);
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.AttachLHand pItem is NULL");
            return false;
        }

        if (!pActor)
        {
            ZWARN2("item.AttachLHand pActor is NULL");
            return false;
        }

        auto* pOwner = static_cast<ZGROUP*>(pItem->GetItemOwner());
        if (pOwner != pActor->BaseGeom()->ParentGroup() && pOwner != static_cast<ZGEOM*>(pActor))
        {
            ZWARN2("AttachLHand: %s is not the owner of %s", pActor->Name(), pItem->Name());
            return false;
        }

        pItem->Hide(false);
        pItem->MakeActive();
        pActor->ForceLHandItem(pItem, false);

        return true;
    }

    bool Item__Detachrhand(ZREF rActor, ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.DetachRHand pItem is NULL");
            return false;
        }

        auto* pActor = GetValidIKLnkObj(rActor);
        if (!pActor)
        {
            ZWARN2("item.DetachRHand pActor is NULL");
            return false;
        }

        if (!pActor->GetRHandItem() || pActor->GetRHandItem()->GetRef() != rItem)
        {
            return false;
        }

        auto* pOwner = static_cast<ZGROUP*>(pItem->GetItemOwner());
        if (pOwner != pActor->BaseGeom()->ParentGroup() && pOwner != static_cast<ZGEOM*>(pActor))
        {
            ZWARN2("DetachRHand: %s is not the owner of %s", pActor->Name(), pItem->Name());
            return false;
        }

        pActor->AttachRHandItem(0);

        return true;
    }

    bool Item__Detachlhand(ZREF rActor, ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.DetachLHand pItem is NULL");
            return false;
        }

        auto* pActor = GetValidIKLnkObj(rActor);
        if (!pActor)
        {
            ZWARN2("item.DetachLHand pActor is NULL");
            return false;
        }

        if (!pActor->GetLHandItem() || pActor->GetLHandItem()->GetRef() != rItem)
        {
            ZERROR("Item:DetachLHand Error - The actor %s that you send me does not have anything is hes left hand",
                pActor->BaseGeom()->ParentGroup()->Name());
            return false;
        }

        auto* pOwner = static_cast<ZGROUP*>(pItem->GetItemOwner());
        if (pOwner != pActor->BaseGeom()->ParentGroup() && pOwner != static_cast<ZGEOM*>(pActor))
        {
            ZWARN2("DetachLHand: %s is not the owner of %s", pActor->Name(), pItem->Name());
            return false;
        }

        pActor->AttachLHandItem(0);

        return true;
    }

    void Item__Resetedibleitem(ZREF rItem, v3 position)
    {
        auto* pItem = static_cast<Hitman::ZHM3Item*>(ZGEOM::RefToPtr(rItem));
        if (!pItem)
        {
            return;
        }

        pItem->SetState(eIS_NORMAL, nullptr);
        pItem->EnablePickup(true);
        if (auto* pOwner = geom_cast<ZLNKWHANDS>(pItem->GetItemOwner()))
        {
            if (auto* pRHandItem = pOwner->GetRHandItem(); pRHandItem && pRHandItem->GetRef() == rItem)
            {
                pOwner->AttachRHandItem(0);
            }
            else if (auto* pLHandItem = pOwner->GetLHandItem(); pLHandItem && pLHandItem->GetRef() == rItem)
            {
                pOwner->AttachLHandItem(0);
            }
        }

        pItem->SetItemOwner(0, nullptr, true, true);
        pItem->SetWorldPosition(position);
        pItem->RestoreBites(0);
    }

    ZREF Item__Getlhanditem(ZREF rActor)
    {
        auto* p = GetValidIKLnkObj(rActor);
        if (!p) return 0;

        auto* pItem = p->GetLHandItem();
        return pItem ? pItem->GetRef() : 0;
    }

    ZREF Item__Getrhanditem(ZREF rActor)
    {
        auto* p = GetValidIKLnkObj(rActor);
        if (!p) return 0;

        auto* pItem = p->GetRHandItem();
        return pItem ? pItem->GetRef() : 0;
    }

    void Item__Enablepickup(ZREF rItem, bool bEnabled)
    {
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.EnablePickup pItem is NULL");
            return;
        }

        pItem->EnablePickup(bEnabled);
    }

    bool Item__Setowner(ZREF rOwner, ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.SetOwner pItem is NULL");
            return false;
        }

        // PC ScriptInterfaces[608] is 0x59E2E0; its IDA name is swapped with slot 609.
        auto* previousOwner = pItem->GetItemOwner();
        if (!rOwner && previousOwner)
        {
            ZMat3x3 matrix;
            ZVector3 position;
            pItem->GetRootTM(matrix, position);
            previousOwner->GetOwner(false)->AttachGeom(pItem, true);
            pItem->SetRootTM(matrix, position);
        }

        auto* pOwner = ZGEOM::RefToPtr(rOwner);
        pItem->SetItemOwner(rOwner, pOwner ? pOwner->BaseGeom()->ParentGroup() : nullptr, true, true);
        return true;
    }

    bool Item__Setownerparent(ZREF rParent, ZREF rOwner, ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.SetOwner pItem is NULL");
            return false;
        }

        // PC ScriptInterfaces[609] is 0x59DC20, matching the iOS/PS2 three-argument symbol.
        auto* pOwner = static_cast<ZGROUP*>(ZGEOM::RefToPtr(rOwner));
        pItem->SetItemOwner(rParent, pOwner, true, true);
        return true;
    }

    ZREF Item__Getparent(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.GetParent pItem is NULL");
            return 0;
        }

        auto* pParent = pItem->BaseGeom()->ParentGroup();
        return pParent ? pParent->GetRef() : 0;
    }

    ZREF Item__Getowner(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.GetOwner pItem is NULL");
            return 0;
        }

        auto* pOwner = pItem->GetItemOwner();
        return pOwner ? pOwner->GetRef() : 0;
    }

    void Item__Setitemstate(ZREF rItem, int state)
    {
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.SetItemState pItem is NULL");
            return;
        }

        pItem->SetState(static_cast<ITEMSTATE>(state), nullptr);
    }

    int Item__Getitemstate(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.GetItemState pItem is NULL");
            return 0;
        }

        return pItem->GetState();
    }

    bool Item__Isitemhidden(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.IsItemHidden pItem is NULL");
            return false;
        }

        return (pItem->BaseGeom()->Control() & ZCHIDDEN) != 0;
    }

    bool Item__Isitemactive(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);

        if (!pItem)
        {
            ZWARN2("item.IsItemActive pItem is NULL");
            return false;
        }

        return (pItem->BaseGeom()->Control() & ZCINACTIVE) == 0;
    }

    ZREF Item__Sliprighthanditem(ZREF rActor)
    {
        auto* actor = GetValidIKLnkObj(rActor);
        if (!actor)
            return 0;
        auto* item = actor->GetRHandItem();
        return item && SlipItemFromHand(actor, item, false) ? item->GetRef() : 0;
    }

    ZREF Item__Sliprighthanditemnoevent(ZREF rActor)
    {
        auto* actor = GetValidIKLnkObj(rActor);
        if (!actor)
            return 0;
        auto* item = actor->GetRHandItem();
        return item && SlipItemFromHand(actor, item, true) ? item->GetRef() : 0;
    }

    ZREF Item__Sliplefthanditem(ZREF rActor)
    {
        auto* actor = GetValidIKLnkObj(rActor);
        if (!actor)
            return 0;
        auto* item = actor->GetLHandItem();
        return item && SlipItemFromHand(actor, item, false) ? item->GetRef() : 0;
    }

    ZREF Item__Sliplefthanditemnoevent(ZREF rActor)
    {
        auto* actor = GetValidIKLnkObj(rActor);
        if (!actor)
            return 0;
        auto* item = actor->GetLHandItem();
        return item && SlipItemFromHand(actor, item, true) ? item->GetRef() : 0;
    }

    bool Item__Isitemcontainer(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);
        return pItem && pItem->IsDerivedFrom<ZItemContainer>();
    }

    void Item__Insertitemincontainer(ZREF rItem, ZREF rContainer)
    {
        if (auto* pContainer = geom_cast<ZItemContainer>(GetValidItem(rContainer)))
        {
            pContainer->InsertItem(rItem, false);
        }
    }

    void Item__Removeitemfromcontainer(ZREF rItem, ZREF rContainer)
    {
        if (auto* pContainer = geom_cast<ZItemContainer>(GetValidItem(rContainer)))
        {
            pContainer->RemoveItem(rItem);
        }
    }

    ZREF Item__Putlhitemtopos(ZREF rActor, v3 position)
    {
        auto* pActor = GetValidIKLnkObj(rActor);
        if (!pActor)
            return 0;

        auto* pItem = pActor->GetLHandItem();
        if (!pItem)
            return 0;

        ZMat3x3 matrix;
        ZVector3 actorPosition;
        pActor->GetRootTM(matrix, actorPosition);
        ZVector3 direction(-matrix.data[0], -matrix.data[1], -matrix.data[2]);
        createmat(matrix, direction, nullptr);
        pItem->SetState(eIS_NORMAL, nullptr);
        pActor->AttachLHandItem(0);
        pItem->SetItemOwner(0, pActor->GetOwner(false), true, true);
        pItem->SetRootTM(matrix, position);
        return pItem->GetRef();
    }

    ZREF Item__Putrhitemtopos(ZREF rActor, v3 position)
    {
        auto* pActor = GetValidIKLnkObj(rActor);
        if (!pActor)
            return 0;

        auto* pItem = pActor->GetRHandItem();
        if (!pItem)
            return 0;

        ZMat3x3 matrix;
        ZVector3 actorPosition;
        pActor->GetRootTM(matrix, actorPosition);
        ZVector3 direction(-matrix.data[0], -matrix.data[1], -matrix.data[2]);
        createmat(matrix, direction, nullptr);
        pItem->SetState(eIS_NORMAL, nullptr);
        pActor->AttachRHandItem(0);
        pItem->SetItemOwner(0, pActor->GetOwner(false), true, true);
        pItem->SetRootTM(matrix, position);
        return pItem->GetRef();
    }

    bool Item__Containweapons(ZREF rItem)
    {
        auto* pContainer = geom_cast<ZItemContainer>(GetValidItem(rItem));
        if (!pContainer)
            return false;

        auto* pItems = pContainer->GetContainedItems();
        if (!pItems)
            return false;

        RefRun run;
        pItems->RunInitNxtRef(&run);
        for (auto ref = pItems->RunNxtRef(&run); run; ref = pItems->RunNxtRef(&run))
        {
            if (ref_cast<ZItemWeapon>(ref))
                return true;
        }
        return false;
    }

    bool Item__Containmetallicweapons(ZREF rItem)
    {
        auto* pContainer = geom_cast<ZItemContainer>(GetValidItem(rItem));
        if (!pContainer)
            return false;

        auto* pItems = pContainer->GetContainedItems();
        if (!pItems)
            return false;

        RefRun run;
        pItems->RunInitNxtRef(&run);
        for (auto ref = pItems->RunNxtRef(&run); run; ref = pItems->RunNxtRef(&run))
        {
            auto* pWeapon = ref_cast<ZItemWeapon>(ref);
            if (!pWeapon)
                continue;

            auto* pTemplate = pWeapon->GetWeaponTemplate();
            if (!pTemplate)
                continue;

            switch (static_cast<Hitman::ZHM3ItemTemplateWeapon*>(pTemplate)->GetHM3ItemType())
            {
                case Hitman::EHM3ItemType::eHM3NoType:
                case Hitman::EHM3ItemType::eHM3CC_FiberWire_01:
                case Hitman::EHM3ItemType::eHM3RemoteBomb:
                case Hitman::EHM3ItemType::eHM3RemoteControl:
                case Hitman::EHM3ItemType::eHM3CC_Syringe_Anastetic_01:
                case Hitman::EHM3ItemType::eHM3CC_Syringe_HeartAttack_01:
                case Hitman::EHM3ItemType::eHM3CC_Syringe_Laxative_01:
                case Hitman::EHM3ItemType::eHM3CC_Syringe_Poison_01:
                case Hitman::EHM3ItemType::eHM3CC_Syringe_Antidote_01:
                    break;
                default:
                    return true;
            }
        }
        return false;
    }

    bool Item__Iscontainerisempty(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);
        if (!pItem)
            return false;

        auto* pContainer = geom_cast<ZItemContainer>(pItem);
        if (!pContainer)
            return true;

        auto* pItems = pContainer->GetContainedItems();
        return !pItems || pItems->Count() == 0;
    }

    void Item__Setvisibletonpcs(ZREF rItem, bool bVisible)
    {
        if (auto* pItem = GetValidItem(rItem))
        {
            pItem->SetVisibleToNPCs(bVisible);
        }
    }

    bool Item__Iscontainercontainsitem(ZREF rContainer, ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);
        if (!pItem)
            return false;

        auto* pContainer = geom_cast<ZItemContainer>(GetValidItem(rContainer));
        if (!pContainer || !pItem->IsDerivedFrom<ZItem>())
            return false;

        auto* pItems = pContainer->GetContainedItems();
        if (!pItems)
            return false;

        RefRun run;
        pItems->RunInitNxtRef(&run);
        for (auto ref = pItems->RunNxtRef(&run); run; ref = pItems->RunNxtRef(&run))
        {
            if (ref == rItem)
                return true;
        }
        return false;
    }

    ZREF Item__Getitemincontainer(ZREF rContainer, const char* itemName)
    {
        auto* pContainer = geom_cast<ZItemContainer>(GetValidItem(rContainer));
        if (!pContainer)
            return 0;

        auto* pItems = pContainer->GetContainedItems();
        if (!pItems)
            return 0;

        RefRun run;
        pItems->RunInitNxtRef(&run);
        for (auto ref = pItems->RunNxtRef(&run); run; ref = pItems->RunNxtRef(&run))
        {
            auto* pItem = GetValidItem(ref);
            if (_stricmp(pItem->GetItemTemplate()->Name(), itemName) == 0)
                return ref;
        }
        return 0;
    }

    void Item__Clearfooddrinkinfection(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);
        if (pItem->IsDerivedFrom<Hitman::ZHM3Item>())
        {
            static_cast<Hitman::ZHM3Item*>(pItem)->ClearInfection();
        }
    }

    anim Item__Getanim(ZREF rItem, const char* name)
    {
        auto* pItem = ref_cast<ZItem>(rItem);
        ZASSERT(pItem);
        auto* pLinkObj = geom_cast<ZLNKOBJ>(pItem->GetMain());
        ZASSERT(pLinkObj);
        ZAnimVariationHandle handle;
        handle.iIndex = -1;
        if (pLinkObj->GetAnimVariationHandle(handle, name) <= 0)
            return -1;
        return handle.iIndex;
    }

    int Item__Playanimsegment(ZREF rItem, anim animId, int segment, float start, float end, float blendTime)
    {
        ZLNKOBJ* pGround;
        if (auto* pItem = ref_cast<Hitman::ZHM3Item>(rItem))
        {
            pGround = geom_cast<ZLNKOBJ>(pItem->m_pGround);
        }
        else
        {
            auto* pItemContainer = ref_cast<Hitman::ZHM3ItemContainer>(rItem);
            ZASSERT(pItemContainer);
            pGround = geom_cast<ZLNKOBJ>(pItemContainer->m_pGround);
        }
        ZASSERT(pGround);

        ZAnimVariationHandle handle;
        handle.iIndex = animId;
        auto* pAnimation = pGround->GetAnimHeaderFromVariation(handle,
            static_cast<uint8_t>(pGround->m_iAnimVariationFlags),
            g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        if (Animation::instance->ToIndex(pAnimation) == -1)
            return 0;

        return pGround->PlayAnimSegment(pAnimation, segment, start, end, blendTime);
    }

    bool Item__Useitemactivateanimation(ZREF rItem)
    {
        auto* pWeapon = geom_cast<Hitman::ZHM3ItemWeapon>(GetValidItem(rItem));
        if (!pWeapon)
            return false;

        pWeapon->UseItemActivateAnimation();
        return true;
    }

    void Item__Setforceunpickablebyhm(ZREF rItem, int forceUnpickable)
    {
        auto* pItem = GetValidItem(rItem);
        if (auto* pHM3Item = geom_cast<Hitman::ZHM3Item>(pItem))
        {
            pHM3Item->m_bForceUnpickable = static_cast<char>(forceUnpickable) != 0;
        }
        else if (auto* pContainer = geom_cast<Hitman::ZHM3ItemContainer>(pItem))
        {
            pContainer->m_bForceUnpickable = static_cast<char>(forceUnpickable) != 0;
        }
    }

    bool Item__Getforceunpickablebyhm(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);
        if (auto* pHM3Item = geom_cast<Hitman::ZHM3Item>(pItem))
            return pHM3Item->m_bForceUnpickable;
        if (auto* pContainer = geom_cast<Hitman::ZHM3ItemContainer>(pItem))
            return pContainer->m_bForceUnpickable;
        return false;
    }

    void Item__Hideitem(ZREF rItem)
    {
        if (auto* pItem = GetValidItem(rItem))
        {
            pItem->SetState(IS_HIDE, nullptr);
        }
    }

    void Item__Showitem(ZREF rItem)
    {
        if (auto* pItem = GetValidItem(rItem))
        {
            pItem->SetState(IS_SHOW, nullptr);
            pItem->SetState(eIS_NORMAL, nullptr);
        }
    }

    bool Item__Isitemlarge(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);
        return pItem && pItem->GetItemTemplate()->GetItemSize() == ITEMSIZE_LARGE;
    }

    bool Item__Isitemcigarette(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);
        if (!pItem)
            return false;

        auto* pTemplate = static_cast<Hitman::ZHM3ItemTemplate*>(pItem->GetItemTemplate());
        switch (pTemplate->GetHM3ItemType())
        {
            case Hitman::EHM3ItemType::eHM3ItemCigarette:
            case Hitman::EHM3ItemType::eHM3ItemCigarUnLit:
            case Hitman::EHM3ItemType::eHM3ItemCigar:
            case Hitman::EHM3ItemType::eHM3ItemCigaretteLit:
                return true;
            default:
                return false;
        }
    }

    bool Item__Hastemplate(ZREF rTemplate, ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);
        if (!pItem || !pItem->IsDerivedFrom<ZItem>())
            return false;

        auto* pTemplate = pItem->GetItemTemplate();
        return rTemplate == (pTemplate ? pTemplate->GetRef() : 0);
    }

    bool Item__Isitemontopofelevator(ZREF rItem)
    {
        auto* pItem = GetValidItem(rItem);
        if (!pItem || !pItem->IsDerivedFrom<ZItem>())
            return false;

        auto* pGameData = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        const auto elevatorRef = pGameData->IsItemInElevator(pItem);
        if (!elevatorRef)
            return false;

        auto* pElevator = ZGEOM::RefToPtr(elevatorRef);
        ZASSERT(pElevator->IsDerivedFrom<ZGROUP>());
        ZVector3 elevatorPosition;
        pElevator->GetRootPoint(elevatorPosition);
        ZMat3x3 itemMatrix;
        ZVector3 itemPosition;
        pItem->GetMainItemRootTM(itemMatrix, itemPosition);
        return itemPosition.y - elevatorPosition.y > 150.0f;
    }

    void Item__Setscale(ZREF rItem, float scale)
    {
        if (auto* pItem = static_cast<Hitman::ZHM3Item*>(ZGEOM::RefToPtr(rItem)))
        {
            pItem->m_pGround->GetBoneModifier()->m_fGlobalScale = scale;
        }
    }
}
