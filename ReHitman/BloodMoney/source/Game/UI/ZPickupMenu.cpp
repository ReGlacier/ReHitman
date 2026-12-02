#include <BloodMoney/Game/UI/ZPickupMenu.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>

namespace Hitman
{
    namespace PickupMenuProperties
    {
        using namespace Glacier;
        static RTP::ZDataProperty<ZGEOMREF> ActiveLines{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPickupMenu, m_rActiveLineObjectsGroup))};
        static RTP::ZDataProperty<float> YPosition{
            .m_Node = {.m_Next = ActiveLines, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZPickupMenu, m_fYPos)};
        static RTP::ZDataProperty<float> XPosition{
            .m_Node = {.m_Next = YPosition, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZPickupMenu, m_fXPos)};
        static RTP::ZDataProperty<ZGEOMREF> CharacterOutline{
            .m_Node = {.m_Next = XPosition, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPickupMenu, m_rButtonSymbolChar_PcOnlyOutline))};
        static RTP::ZDataProperty<ZGEOMREF> Character{
            .m_Node = {.m_Next = CharacterOutline, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPickupMenu, m_rButtonSymbolChar_PcOnly))};
        static RTP::ZDataProperty<ZGEOMREF> LargeButton{
            .m_Node = {.m_Next = Character, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPickupMenu, m_rBigButtonSymbol_PcOnly))};
        static RTP::ZDataProperty<ZGEOMREF> Button{
            .m_Node = {.m_Next = LargeButton, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPickupMenu, m_rButtonSymbol))};
        static RTP::ZDataProperty<ZGEOMREF> FocusBar{
            .m_Node = {.m_Next = Button, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPickupMenu, m_rFocusBar))};
        static RTP::ZDataProperty<ZGEOMREF> MoreSymbol{
            .m_Node = {.m_Next = FocusBar, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPickupMenu, m_rMoreSymbol))};
    }

    DEFINE_ROUT_CLASS_NAMED(ZPickupMenu, ZWINDOW, PickupMenu, 48, 2,
        0x8081B8, PickupMenuProperties::MoreSymbol, Glacier::ZEventBase, nullptr);

    const Glacier::RTP::ZPropertyInfo& ZPickupMenu::GetProperties() const { return Info; }

    void ZPickupMenu::Init()
    {
        ZActionMenuBase::Init();
        m_bActionMenuThis = false;
    }

    bool ZPickupMenu::IgnoreAction(Glacier::ZAction* action)
    {
        if (!action || (m_LastRetrievedEntry.pAction && m_LastRetrievedEntry.pAction == action))
            return true;
        switch (action->m_eType)
        {
        case Glacier::AT_OPENDOOR: case Glacier::AT_CLOSEDOOR:
        case Glacier::AT_PEEKHOLE: case Glacier::AT_PICKDOOR:
            return true;
        default: break;
        }
        if ((action->m_lActionControl & 7u) != 0)
            return true;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        const auto type = hitman->GetActionEnumType(action->m_eType, action, false);
        return type != ePickup && type != eChangeClothes;
    }

    void ZPickupMenu::UpdateEntryList()
    {
        if (m_ActionEntrys.IsEmpty()) return;
        while (m_ActionEntrys.Count() > 1)
        {
            ReleaseEntryText(*m_ActionEntrys.Get(0));
            m_ActionEntrys.Remove(0);
        }
        auto cancel = *m_ActionEntrys.Get(0);
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (hitman->HasPickupOrClothesAction())
            CheckSetRemainingActions();
        else if (m_ActionEntrys.Count() > 1)
        {
            ReleaseEntryText(cancel);
            m_ActionEntrys.Remove(0);
        }
        m_bChanged = true;
    }

    Glacier::zstring ZPickupMenu::GetPickupName(Glacier::ZAction* action, Glacier::ZGEOM* object)
    {
        Glacier::zstring uppercase;
        if (action->m_eType == Glacier::AT_CLOTHES)
        {
            const Glacier::zstring name(action->m_szActionName.c_str());
            AppendUppercaseText(uppercase, name.c_str());
            return uppercase;
        }
        Glacier::ZGEOM* item = nullptr;
        if ((object->GetObjectId() & Glacier::ZActor::m_Mask) == Glacier::ZActor::m_Id)
        {
            auto* actionItem = Glacier::ZGEOM::RefToPtr(action->UserData);
            if (actionItem && (actionItem->GetObjectId() & Glacier::ZItem::m_Mask) == Glacier::ZItem::m_Id)
                item = actionItem;
        }
        if (!item && (object->GetObjectId() & Glacier::ZItem::m_Mask) == Glacier::ZItem::m_Id)
            item = object;
        if (item)
        {
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            Glacier::zstring key;
            key.format("AllLevels/Items/%s/Shortname", ZHM3ItemTool::GetHM3ItemName(hitman->GetItemType(item)));
            ZASSERT(key.length() < 0xFFu);
            const char* text = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", key.c_str());
            AppendUppercaseText(uppercase, text);
        }
        return uppercase;
    }

    void ZPickupMenu::CheckSetRemainingActions()
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        auto* nearItems = hitman->GetNearItems();
        if (!nearItems) return;
        Glacier::RefRun run;
        nearItems->RunInitNxtRef(&run);
        for (auto reference = nearItems->RunNxtRef(&run); run; reference = nearItems->RunNxtRef(&run))
        {
            auto* object = Glacier::ZGEOM::RefToPtr(reference);
            if (!object)
            {
                nearItems->RunDelRef(&run);
                continue;
            }
            if (IgnoreObject(object)) continue;
            Glacier::ActionArray* actions = nullptr;
            object->SendCommand(m_msgAction_GetActionList, &actions, hitman);
            if (!actions) continue;
            const auto actionCount = actions->Count();
            for (uint32_t actionIndex = 0; actionIndex < actionCount; ++actionIndex)
            {
                auto* action = *actions->Get(actionIndex);
                if (IgnoreAction(action)) continue;
                const auto type = hitman->GetActionEnumType(action->m_eType, action, true);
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
                if (exists) continue;
                auto* resources = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->GetResourceManager();
                if (resources->m_pWinGroupLineObjs->ChildCount() <= 1) continue;
                const auto text = GetPickupName(action, object);
                sActionEntry entry{};
                entry.m_eActionType = type;
                entry.m_fPrio = 100.0f;
                auto* actionObject = action->m_pBaseGeom;
                if (actionObject && (actionObject->GetObjectId() & Glacier::ZItem::m_Mask) == Glacier::ZItem::m_Id)
                {
                    auto* item = static_cast<Glacier::ZItem*>(actionObject);
                    if (hitman->GetRHandWeapon()
                        && ZHM3ItemTool::GetHM3Type(item) == ZHM3ItemTool::GetHM3Type(hitman->GetRHandItem()))
                        entry.m_fPrio = 200.0f;
                    else if ((item->GetObjectId() & Glacier::ZItemWeapon::m_Mask) == Glacier::ZItemWeapon::m_Id)
                        entry.m_fPrio = 150.0f;
                }
                entry.m_pText = GetLineObject(false);
                entry.m_pTextOutline = GetLineObject(true);
                entry.pAction = action;
                entry.pActionObject = action->m_pBaseGeom;
                if (!text.empty())
                {
                    entry.m_pText->SetText(text.c_str());
                    entry.m_pTextOutline->SetText(text.c_str());
                    entry.m_pText->m_bModified = true;
                    entry.m_pTextOutline->m_bModified = true;
                    m_ActionEntrys.Add(&entry, entry.m_fPrio);
                    m_bChanged = true;
                }
            }
        }
    }
}
