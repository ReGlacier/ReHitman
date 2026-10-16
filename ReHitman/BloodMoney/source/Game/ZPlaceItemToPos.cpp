#include <BloodMoney/Game/ZPlaceItemToPos.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZSTL/zstring.h>

namespace Hitman
{
    namespace PlaceToPosProperties
    {
        using namespace Glacier;
        static RTP::ZDataProperty<bool> EnablePickup{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZPlaceItemToPos, m_bEnablePickup)};
        static RTP::ZDataProperty<ZAction*> Action{
            .m_Node = {.m_Next = EnablePickup, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZAction_ptr,
            .m_Offset = CLASS_PROPERTY(ZPlaceItemToPos, m_pAction)};
        static RTP::ZDataProperty<ZGEOMREF> ItemTemplate{
            .m_Node = {.m_Next = Action, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPlaceItemToPos, m_rItemTemplate))};
        static RTP::ZDataProperty<ZGEOMREF> Item{
            .m_Node = {.m_Next = ItemTemplate, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPlaceItemToPos, m_rItem))};
        static RTP::ZDataProperty<REFTAB> Affected{
            .m_Node = {.m_Next = Item, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZPlaceItemToPos, m_AffectedGeoms)};
    }
    DEFINE_ROUT_CLASS_NAMED(ZPlaceItemToPos, ZGEOM, PlaceItemToPos, 32, 0,
        0x80DDC0, PlaceToPosProperties::Affected, Glacier::ZEventBase, nullptr);
    Glacier::ZMessageResolver ZPlaceItemToPos::m_msgPlaceItemToPos{"PlaceItemToPos"};

    ZPlaceItemToPos::ZPlaceItemToPos() : m_AffectedGeoms(5, 0), m_pAction(nullptr), m_pItem(nullptr) {}
    const Glacier::RTP::ZPropertyInfo& ZPlaceItemToPos::GetProperties() const { return Info; }
    void ZPlaceItemToPos::Init2()
    {
        m_pItem = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rItem));
        m_pItemTemplate = static_cast<Glacier::ZItemTemplate*>(Glacier::ZGEOM::RefToPtr(m_rItemTemplate));
    }
    void ZPlaceItemToPos::PostInit()
    {
        if (m_pAction) { m_pAction->Show(); return; }
        ZASSERT(m_msgPlaceItemToPos);
        auto* owner = GetGeom();
        m_pAction = Glacier::ZAction::AddAction(owner, "", "", Glacier::AT_PLACEITEMTOPOS,
            static_cast<Glacier::ZMSGID>(m_msgPlaceItemToPos), owner->GetRef(), 100, 50);
        ZASSERT(m_pAction);
        auto* itemTemplate = m_pItem ? m_pItem->GetItemTemplate() : m_pItemTemplate;
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        Glacier::zstring itemText;
        if (itemTemplate)
        {
            Glacier::zstring key;
            const char* name = itemTemplate->BaseGeom()->Name();
            key.format("AllLevels/Items/%s", name ? name : "<NONAME>");
            itemText = locale->GetResourceText(key.c_str(), "Shortname");
        }
        Glacier::zstring actionText(locale->GetResourceText("AllLevels/Actions", "PutToPos"));
        actionText.append(" ", 1);
        actionText.append(itemText.c_str(), itemText.length());
        m_pAction->SetNames(actionText.c_str(), actionText.c_str());
        m_pAction->Show();
    }
    bool ZPlaceItemToPos::CanPlace()
    {
        if (!m_bEnablePickup) return false;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        auto* right = hitman->GetRHandItem();
        auto* left = hitman->GetLHandItem();
        return CanPlace(right, left, hitman->m_pInventory);
    }
    bool ZPlaceItemToPos::CanPlace(Glacier::ZItem* right, Glacier::ZItem* left, Glacier::REFTAB* inventory) const
    {
        if (!m_bEnablePickup) return false;
        if (m_pItem && (m_pItem == right || m_pItem == left)) return true;
        if (m_pItemTemplate && ((right && right->GetItemTemplate() == m_pItemTemplate)
            || (left && left->GetItemTemplate() == m_pItemTemplate))) return true;
        if (inventory)
        {
            Glacier::RefRun run;
            inventory->RunInitNxtRef(&run);
            for (auto ref = inventory->RunNxtRef(&run); run; ref = inventory->RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(ref);
                if (m_pItem && geom == m_pItem) return true;
                if (m_pItemTemplate && static_cast<Glacier::ZItem*>(geom)->GetItemTemplate() == m_pItemTemplate)
                    return true;
            }
        }
        return false;
    }
    void ZPlaceItemToPos::SelectItemFromHands(Glacier::ZItem* right, Glacier::ZItem* left)
    {
        if (m_pItem) return;
        if (m_pItemTemplate)
        {
            if (right && right->GetItemTemplate() == m_pItemTemplate) m_pItem = right;
            if (left && left->GetItemTemplate() == m_pItemTemplate) m_pItem = left;
        }
    }
    int ZPlaceItemToPos::Command(Glacier::ZMSGID command, Glacier::ZDATA)
    {
        ZASSERT(m_msgPlaceItemToPos);
        if (command != static_cast<Glacier::ZMSGID>(m_msgPlaceItemToPos)) return 0;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        auto* right = hitman->GetRHandItem();
        auto* left = hitman->GetLHandItem();
        SelectItemFromHands(right, left);
        ZASSERT(m_pItem);
        if (hitman->StartActionPlaceItemToPos(GetGeom(), m_pItem, m_bEnablePickup))
        {
            Glacier::RefRun run;
            m_AffectedGeoms.RunInitNxtRef(&run);
            for (auto ref = m_AffectedGeoms.RunNxtRef(&run); run; ref = m_AffectedGeoms.RunNxtRef(&run))
            {
                if (auto* target = Glacier::ZGEOM::RefToPtr(ref))
                {
                    // PC payload order is item REF, then owning placement geometry REF.
                    Glacier::ZREF notification[2] = {m_pItem->GetRef(), GetGeom()->GetRef()};
                    target->SendCommand(0x8B4u, notification, nullptr);
                }
            }
        }
        return 0;
    }
    void ZPlaceItemToPos::EditorCommand(Glacier::ZMSGID, Glacier::ZDATA) { ZASSERT(false); }
}
