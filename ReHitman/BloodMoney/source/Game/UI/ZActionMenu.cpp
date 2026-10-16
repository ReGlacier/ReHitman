#include <BloodMoney/Game/UI/ZActionMenu.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    namespace ActionMenuProperties
    {
        using namespace Glacier;
        static RTP::ZDataProperty<ZGEOMREF> ActiveLines{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZActionMenu, m_rActiveLineObjectsGroup))};
        static RTP::ZDataProperty<float> YPosition{
            .m_Node = {.m_Next = ActiveLines, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZActionMenu, m_fYPos)};
        static RTP::ZDataProperty<float> XPosition{
            .m_Node = {.m_Next = YPosition, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZActionMenu, m_fXPos)};
        static RTP::ZDataProperty<ZGEOMREF> CharacterOutline{
            .m_Node = {.m_Next = XPosition, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZActionMenu, m_rButtonSymbolChar_PcOnlyOutline))};
        static RTP::ZDataProperty<ZGEOMREF> Character{
            .m_Node = {.m_Next = CharacterOutline, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZActionMenu, m_rButtonSymbolChar_PcOnly))};
        static RTP::ZDataProperty<ZGEOMREF> LargeButton{
            .m_Node = {.m_Next = Character, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZActionMenu, m_rBigButtonSymbol_PcOnly))};
        static RTP::ZDataProperty<ZGEOMREF> Button{
            .m_Node = {.m_Next = LargeButton, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZActionMenu, m_rButtonSymbol))};
        static RTP::ZDataProperty<ZGEOMREF> FocusBar{
            .m_Node = {.m_Next = Button, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZActionMenu, m_rFocusBar))};
        static RTP::ZDataProperty<ZGEOMREF> MoreSymbol{
            .m_Node = {.m_Next = FocusBar, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZActionMenu, m_rMoreSymbol))};
    }
    DEFINE_ROUT_CLASS_NAMED(ZActionMenu, ZWINDOW, ActionMenu, 48, 2,
        0x8081AC, ActionMenuProperties::MoreSymbol, Glacier::ZEventBase, nullptr);

    namespace
    {
        ZHitman3& MenuHitman()
        {
            return *static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        }

        Glacier::ZItemContainer* AsContainer(Glacier::ZGEOM* geom)
        {
            return geom && (geom->GetObjectId() & Glacier::ZItemContainer::m_Mask) == Glacier::ZItemContainer::m_Id
                ? static_cast<Glacier::ZItemContainer*>(geom) : nullptr;
        }

        bool CanOperateContainerAction(Glacier::ZAction* action)
        {
            // The native call passes null optional transforms; the existing API expresses them as references.
            Glacier::ZMat3x3 transform{};
            Glacier::ZVector3 position{};
            return MenuHitman().CanOperateObject(action, transform, position, false);
        }

        bool HasSpareTextPair()
        {
            return Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->GetResourceManager()->m_pWinGroupLineObjs->ChildCount() > 1;
        }
    }

    const Glacier::RTP::ZPropertyInfo& ZActionMenu::GetProperties() const { return Info; }

    void ZActionMenu::Init()
    {
        ZActionMenuBase::Init();
        m_pSelectedAction = nullptr;
        m_bSelectionCancelled = false;
        m_bActionMenuThis = true;
    }

    void ZActionMenu::UpdateEntryList()
    {
        // PC slot 52 is 0x4715C0 (RET); GUI explicitly calls ForceUpdateEntryList.
    }

    ZActionMenuBase::sActionEntry ZActionMenu::GetFastFocused()
    {
        if (m_ActionEntrys.Count() <= 1)
        {
            sActionEntry cancel{};
            cancel.m_eActionType = eCancel;
            return cancel;
        }
        m_lCurrentFocused = 0;
        return GetFocused(true);
    }

    bool ZActionMenu::IsSelectedActionAvailable() const
    {
        for (uint32_t index = 0; index < m_ActionEntrys.Count(); ++index)
            if (m_ActionEntrys.Get(index)->pAction == m_pSelectedAction) return true;
        return false;
    }

    bool ZActionMenu::HasContainerAction(Glacier::ZItemContainer* container, Glacier::EActionType type)
    {
        Glacier::ActionArray* actions = nullptr;
        container->SendCommand(m_msgAction_GetActionList, &actions, &MenuHitman());
        if (!actions) return false;
        for (uint32_t index = 0; index < actions->Count(); ++index)
        {
            auto* action = *actions->Get(index);
            if (action->m_eType == type && CanOperateContainerAction(action)) return true;
        }
        return false;
    }

    bool ZActionMenu::IsItemContainerHasPlaceItemAction(Glacier::ZItemContainer* container)
    {
        return HasContainerAction(container, Glacier::AT_PLACEITEM);
    }

    bool ZActionMenu::IsItemContainerHasRetrieveItemAction(Glacier::ZItemContainer* container)
    {
        return HasContainerAction(container, Glacier::AT_RETRIEVEITEM);
    }

    bool ZActionMenu::IsContainerActionAvailable(Glacier::EActionType type)
    {
        auto& hitman = MenuHitman();
        auto* right = AsContainer(hitman.GetRHandItem());
        auto* left = AsContainer(hitman.GetLHandItem());
        bool available = false;
        if (right && right->GetItemTemplate()->GetItemHands() != Glacier::IH_TWOHANDED)
            available = HasContainerAction(right, type);
        if (left && left->GetItemTemplate()->GetItemHands() != Glacier::IH_TWOHANDED && HasContainerAction(left, type))
            available = true;
        return available;
    }

    bool ZActionMenu::IsPlaceActionAvailable() { return IsContainerActionAvailable(Glacier::AT_PLACEITEM); }
    bool ZActionMenu::IsRetrieveActionAvailable() { return IsContainerActionAvailable(Glacier::AT_RETRIEVEITEM); }

    void ZActionMenu::SetCurrentContainerAction(Glacier::EActionType type, EHM3Action actionType)
    {
        auto& hitman = MenuHitman();
        for (auto* container : {AsContainer(hitman.GetRHandItem()), AsContainer(hitman.GetLHandItem())})
        {
            if (!container) continue;
            Glacier::ActionArray* actions = nullptr;
            container->SendCommand(m_msgAction_GetActionList, &actions, &hitman);
            if (!actions) continue;
            for (uint32_t index = 0; index < actions->Count(); ++index)
            {
                auto* action = *actions->Get(index);
                if (action->m_eType != type || !CanOperateContainerAction(action)) continue;
                hitman.m_eCurrentAction = actionType;
                hitman.m_pCurrentZAction = action;
                hitman.m_pCurrentActionObject = action->m_pBaseGeom;
            }
        }
    }

    void ZActionMenu::SetCurrentPlaceAction() { SetCurrentContainerAction(Glacier::AT_PLACEITEM, ePlaceItem); }
    void ZActionMenu::SetCurrentRetrieveAction() { SetCurrentContainerAction(Glacier::AT_RETRIEVEITEM, eRetrieveItem); }

    bool ZActionMenu::IgnoreAction(Glacier::ZAction* action)
    {
        if (!action) return true;
        switch (action->m_eType)
        {
        case Glacier::AT_PICKUP: case Glacier::AT_CLOTHES: case Glacier::AT_OPENDOOR:
        case Glacier::AT_CLOSEDOOR: case Glacier::AT_PEEKHOLE: case Glacier::AT_PICKDOOR:
            return true;
        case Glacier::AT_RETRIEVEITEM:
            if (IsRetrieveActionAvailable()) return false;
            break;
        case Glacier::AT_PLACEITEM:
            if (IsPlaceActionAvailable()) return false;
            break;
        default: break;
        }
        if ((action->m_lActionControl & 7u) != 0) return true;
        auto& hitman = MenuHitman();
        const auto type = hitman.GetActionEnumType(action->m_eType, action, false);
        return type == eNone || type == ePickup || type == eChangeClothes
            || (hitman.m_eCurrentAction == type && hitman.m_pCurrentZAction == action);
    }

    Glacier::ZItem* ZActionMenu::GetFirstPlaceItem(Glacier::ZItemContainer* container)
    {
        const auto* inventory = MenuHitman().m_pInventory;
        if (!inventory) return nullptr;
        Glacier::RefRun run;
        inventory->RunInitNxtRef(&run);
        for (auto reference = inventory->RunNxtRef(&run); run; reference = inventory->RunNxtRef(&run))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(reference);
            if (geom && (geom->GetObjectId() & Glacier::ZItem::m_Mask) == Glacier::ZItem::m_Id && geom != container)
            {
                auto* item = static_cast<Glacier::ZItem*>(geom);
                if (container->CanContainItem(item)) return item;
            }
        }
        return nullptr;
    }

    int ZActionMenu::CountPlaceItems(Glacier::ZGEOM* geom)
    {
        auto* container = AsContainer(geom);
        if (!container || container->IsContainerFull()) return 0;
        const auto* inventory = MenuHitman().m_pInventory;
        if (!inventory) return 0;
        int count = 0;
        Glacier::RefRun run;
        inventory->RunInitNxtRef(&run);
        for (auto reference = inventory->RunNxtRef(&run); run; reference = inventory->RunNxtRef(&run))
        {
            auto* item = Glacier::ZGEOM::RefToPtr(reference);
            if (item && (item->GetObjectId() & Glacier::ZItem::m_Mask) == Glacier::ZItem::m_Id
                && item != container && container->CanContainItem(static_cast<Glacier::ZItem*>(item)))
                ++count;
        }
        return count;
    }

    bool ZActionMenu::IsRetrievableItem(Glacier::ZREF reference)
    {
        auto* geom = Glacier::ZGEOM::RefToPtr(reference);
        if ((geom->GetObjectId() & ZHM3Item::m_Mask) == ZHM3Item::m_Id)
        {
            auto* item = static_cast<ZHM3Item*>(geom);
            return !item->m_bForceUnpickable && item->GetItemTemplate()->GetItemHands() != Glacier::IH_NONE;
        }
        if ((geom->GetObjectId() & ZHM3ItemContainer::m_Mask) == ZHM3ItemContainer::m_Id)
        {
            if (static_cast<ZHM3ItemContainer*>(geom)->m_bForceUnpickable) return false;
        }
        else if ((geom->GetObjectId() & Glacier::ZItem::m_Mask) != Glacier::ZItem::m_Id)
            return true;
        return static_cast<Glacier::ZItem*>(geom)->GetItemTemplate()->GetItemHands() != Glacier::IH_NONE;
    }

    Glacier::ZItem* ZActionMenu::GetFirstRetrieveItem(Glacier::ZItemContainer* container)
    {
        const auto* items = container->GetContainedItems();
        if (!items) return nullptr;
        Glacier::RefRun run;
        items->RunInitNxtRef(&run);
        for (auto reference = items->RunNxtRef(&run); run; reference = items->RunNxtRef(&run))
            if (IsRetrievableItem(reference)) return static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(reference));
        return nullptr;
    }

    int ZActionMenu::CountRetrieveItems(Glacier::ZGEOM* geom)
    {
        auto* container = AsContainer(geom);
        if (!container) return 0;
        const auto* items = container->GetContainedItems();
        if (!items) return 0;
        int count = items->Count();
        Glacier::RefRun run;
        items->RunInitNxtRef(&run);
        for (auto reference = items->RunNxtRef(&run); run; reference = items->RunNxtRef(&run))
            if (!IsRetrievableItem(reference)) --count;
        return count;
    }

    bool ZActionMenu::SetSingleItemEntryText(sActionEntry& entry)
    {
        auto& hitman = MenuHitman();
        auto* resources = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        const char* actionText = resources->GetResourceText("", hitman.GetActionName(entry.m_eActionType, nullptr));
        auto* container = static_cast<Glacier::ZItemContainer*>(entry.pActionObject);
        auto* item = entry.m_eActionType == eRetrieve ? GetFirstRetrieveItem(container) : GetFirstPlaceItem(container);
        if (!item) return false;
        Glacier::zstring key;
        key.format("AllLevels/Items/%s/Shortname", ZHM3ItemTool::GetHM3ItemName(hitman.GetItemType(item)));
        const char* itemText = resources->GetResourceText("", key.c_str());
        Glacier::zstring text;
        text.format("%s %s", actionText, itemText);
        Glacier::zstring uppercase;
        AppendUppercaseText(uppercase, text.c_str());
        entry.m_pText->SetText(uppercase.c_str());
        entry.m_pTextOutline->SetText(uppercase.c_str());
        entry.m_pText->m_bModified = true;
        entry.m_pTextOutline->m_bModified = true;
        entry.pExtra = item;
        return true;
    }

    void ZActionMenu::CheckSetRemainingActions()
    {
        auto& hitman = MenuHitman();
        auto* nearItems = hitman.GetNearItems();
        if (!nearItems) return;
        Glacier::REFTAB candidates(2, 0);
        Glacier::RefRun run;
        nearItems->RunInitNxtRef(&run);
        for (auto reference = nearItems->RunNxtRef(&run); run; reference = nearItems->RunNxtRef(&run))
            candidates.Add(reference);
        candidates.RunInitNxtRef(&run);
        for (auto reference = candidates.RunNxtRef(&run); run; reference = candidates.RunNxtRef(&run))
        {
            auto* object = Glacier::ZGEOM::RefToPtr(reference);
            if (!object || IgnoreObject(object)) candidates.RunDelRef(&run);
        }
        const bool place = IsPlaceActionAvailable();
        if (place)
        {
            for (auto* container : {AsContainer(hitman.GetRHandItem()), AsContainer(hitman.GetLHandItem())})
                if (container && IsItemContainerHasPlaceItemAction(container)) candidates.Add(container->GetRef());
        }
        if (IsRetrieveActionAvailable())
        {
            for (auto* container : {AsContainer(hitman.GetRHandItem()), AsContainer(hitman.GetLHandItem())})
                if (container && IsItemContainerHasRetrieveItemAction(container)) candidates.Add(container->GetRef());
        }
        candidates.RunInitNxtRef(&run);
        for (auto reference = candidates.RunNxtRef(&run); run; reference = candidates.RunNxtRef(&run))
        {
            auto* object = Glacier::ZGEOM::RefToPtr(reference);
            Glacier::ActionArray* actions = nullptr;
            object->SendCommand(m_msgAction_GetActionList, &actions, &hitman);
            if (!actions) continue;
            for (uint32_t actionIndex = 0; actionIndex < actions->Count(); ++actionIndex)
            {
                auto* action = *actions->Get(actionIndex);
                if (IgnoreAction(action)) continue;
                auto type = hitman.GetActionEnumType(action->m_eType, action, true);
                if (type == ePlaceItem || type == eRetrieveItem)
                {
                    const int count = type == ePlaceItem ? CountPlaceItems(action->m_pBaseGeom) : CountRetrieveItems(action->m_pBaseGeom);
                    if (count == 1) type = type == ePlaceItem ? ePlace : eRetrieve;
                    else if (!count) continue;
                }
                bool exists = false;
                for (uint32_t index = 0; index < m_ActionEntrys.Count(); ++index)
                {
                    const auto& entry = *m_ActionEntrys.Get(index);
                    if (entry.m_eActionType == type && entry.pActionObject == action->m_pBaseGeom && entry.pAction == action)
                    {
                        exists = true;
                        break;
                    }
                }
                if (exists || !HasSpareTextPair()) continue;
                sActionEntry entry{};
                entry.m_fPrio = action->m_lPriority > 0 ? static_cast<float>(action->m_lPriority) : 1000.0f;
                entry.m_eActionType = type;
                entry.m_pText = GetLineObject(false);
                entry.m_pTextOutline = GetLineObject(true);
                entry.pAction = action;
                entry.pActionObject = action->m_pBaseGeom;
                if (type == eRetrieve || type == ePlace)
                {
                    if (!SetSingleItemEntryText(entry))
                    {
                        ReleaseEntryText(entry);
                        m_bChanged = true;
                        continue;
                    }
                }
                else
                    SetEntryText(entry, hitman.GetActionName(type, action));
                m_ActionEntrys.Add(&entry, entry.m_fPrio);
                m_bChanged = true;
            }
        }
    }

    void ZActionMenu::ForceUpdateEntryList()
    {
        if (m_ActionEntrys.IsEmpty()) return;
        while (m_ActionEntrys.Count() > 1)
        {
            ReleaseEntryText(*m_ActionEntrys.Get(0));
            m_ActionEntrys.Remove(0);
        }
        auto& hitman = MenuHitman();
        if ((hitman.m_eCurrentAction != eNone && hitman.m_eCurrentAction != ePickup)
            || IsPlaceActionAvailable() || IsRetrieveActionAvailable())
        {
            if (hitman.m_eCurrentAction == eNone || hitman.m_eCurrentAction == ePickup)
            {
                if (IsPlaceActionAvailable()) SetCurrentPlaceAction();
                else SetCurrentRetrieveAction();
            }
            sActionEntry entry{};
            entry.m_eActionType = hitman.m_eCurrentAction;
            entry.m_fPrio = entry.m_eActionType == eHumanShieldRelease ? 200.0f : 1000.0f;
            entry.m_pText = GetLineObject(false);
            entry.m_pTextOutline = GetLineObject(true);
            entry.pAction = hitman.m_pCurrentZAction;
            entry.pActionObject = hitman.m_pCurrentActionObject;
            if (entry.m_eActionType == ePlaceItem && CountPlaceItems(entry.pActionObject) == 1)
            {
                hitman.m_eCurrentAction = ePlace;
                entry.m_eActionType = ePlace;
                entry.m_fPrio = 90.0f;
            }
            else if (entry.m_eActionType == eRetrieveItem && CountRetrieveItems(entry.pActionObject) == 1)
            {
                hitman.m_eCurrentAction = eRetrieve;
                entry.m_eActionType = eRetrieve;
                entry.m_fPrio = 90.0f;
            }
            bool add = true;
            if (entry.m_eActionType == ePlace || entry.m_eActionType == eRetrieve)
            {
                add = SetSingleItemEntryText(entry);
                if (!add) ReleaseEntryText(entry);
            }
            else
                SetEntryText(entry, hitman.GetCurrentActionName());
            if (add) m_ActionEntrys.Add(&entry, entry.m_fPrio);
        }
        if ((hitman.m_CurrentStatusExtended & 0x40000u) == 0 && !hitman.IsKeyholeCamera())
            CheckSetRemainingActions();
        if (m_pSelectedAction)
        {
            if (IsSelectedActionAvailable())
            {
                for (uint32_t index = 1; index < m_ActionEntrys.Count(); ++index)
                {
                    if (m_ActionEntrys.Get(index)->pAction != m_pSelectedAction) continue;
                    const auto entry = *m_ActionEntrys.Get(index);
                    m_ActionEntrys.Remove(index);
                    m_ActionEntrys.Add(&entry, 10000.0f);
                    break;
                }
            }
            else
            {
                m_pSelectedAction = nullptr;
                m_bSelectionCancelled = true;
            }
        }
        m_bChanged = true;
        UpdateAllEntryPos();
    }
}
