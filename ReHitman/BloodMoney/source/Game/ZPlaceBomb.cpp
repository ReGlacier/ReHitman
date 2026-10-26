#include <BloodMoney/Game/ZPlaceBomb.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>

namespace Hitman
{
    namespace PlaceBombProperties
    {
        using namespace Glacier;
        static ZEnumEntry ItemTypes[] = {
            {nullptr, PLACEITEMTYPE_BOMB, "PLACEITEMTYPE_BOMB"},
            {&ItemTypes[0], PLACEITEMTYPE_SUITCASE, "PLACEITEMTYPE_SUITCASE"}};
        static ZEnumInfo ItemTypeInfo{&ItemTypes[1], "EPlaceItemType", sizeof(EPlaceItemType)};
        static RTP::ZDataProperty<ZGEOM*> Item{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOM_ptr,
            .m_Offset = reinterpret_cast<ZGEOM**>(CLASS_PROPERTY(ZPlaceBomb, m_pItem))};
        static RTP::ZDataProperty<ZAction*> Action{
            .m_Node = {.m_Next = Item, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZAction_ptr,
            .m_Offset = CLASS_PROPERTY(ZPlaceBomb, m_pAction)};
        static RTP::ZDataProperty<bool> Pickupable{
            .m_Node = {.m_Next = Action, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZPlaceBomb, m_bPickupable)};
        static RTP::ZEnumProperty ItemType{
            .m_Node = {.m_Next = Pickupable, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZPlaceBomb, m_iItemType), .m_Info = &ItemTypeInfo};
        static RTP::ZDataProperty<ZGEOMREF> RigGeom{
            .m_Node = {.m_Next = ItemType, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPlaceBomb, m_rRigGeom))};
        static RTP::ZDataProperty<REFTAB> Affected{
            .m_Node = {.m_Next = RigGeom, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZPlaceBomb, m_AffectedGeoms)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZPlaceBomb, ZGEOM, PlaceBomb, 32, 0,
        0x808C60, PlaceBombProperties::Affected, Glacier::ZEventBase, nullptr);
    STATIC_CLASS_VAR_IMPL(ZPlaceBomb, Glacier::ZMessageResolver, m_msgActivate, 0x9B0010, {"Activate"});
    STATIC_CLASS_VAR_IMPL(ZPlaceBomb, Glacier::ZMessageResolver, m_msgPlaceBomb, 0x9B001C, {"PlaceBomb"});
    STATIC_CLASS_VAR_IMPL(ZPlaceBomb, Glacier::ZMessageResolver, m_msgExplodeBomb, 0x9B0028, {"HM3ExplodeBomb"});

    ZPlaceBomb::ZPlaceBomb()
        : m_AffectedGeoms(5, 0), m_pAction(nullptr), m_pItem(nullptr),
          m_pAnim(nullptr), m_pAnim2(nullptr), m_iCallBackFrame(0)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZPlaceBomb::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x5D6940
        return Info;
    }

    void ZPlaceBomb::Init2()
    {
        // VERIFIED WITH PC AT 0x5D69D0
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        const char* name;
        if (m_iItemType == PLACEITEMTYPE_BOMB)
        {
            if (hitman)
            {
                m_pAnim = hitman->GetAnimHeaderFromHandleName("/Hero_Generic/PutBomb");
                m_pAnim2 = hitman->GetAnimHeaderFromHandleName("/Hero_Generic/Pull_Lever");
            }
            name = "PlaceBomb";
        }
        else if (m_iItemType == PLACEITEMTYPE_SUITCASE)
        {
            if (hitman)
                m_pAnim = hitman->GetAnimHeaderFromHandleName("/Hero_Generic/PutDown_Suitcase");
            name = "PlaceItem";
        }
        else
        {
            return;
        }
        m_iCallBackFrame = 20;
        m_szActionName = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Actions", name);
    }

    void ZPlaceBomb::PostInit()
    {
        if (!m_pAction)
        {
            ZASSERT(m_msgPlaceBomb);
            auto* owner = GetGeom();
            m_pAction = Glacier::ZAction::AddAction(owner, m_szActionName, m_szActionName,
                Glacier::AT_PLACEBOMB, static_cast<Glacier::ZMSGID>(m_msgPlaceBomb), owner->GetRef(), 100, 50);
            ZASSERT(m_pAction);
        }
        m_pAction->Show();
    }

    bool ZPlaceBomb::CanPlace()
    {
        // VERIFIED WITH PC AT 0x5D6840
        if (!m_bPickupable)
            return false;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (m_iItemType == PLACEITEMTYPE_BOMB)
        {
            m_pItem = hitman->GetItemInInventory(static_cast<EHM3ItemType>(8));
            return m_pItem && m_pItem->IsDerivedFrom<ZHM3ItemBomb>();
        }
        if (m_iItemType == PLACEITEMTYPE_SUITCASE)
        {
            m_pItem = hitman->GetLHandItem();
            return m_pItem && m_pItem->IsDerivedFrom<ZHM3ItemContainer>()
                && static_cast<int>(ZHM3ItemTool::GetHM3Type(m_pItem)) == 105;
        }
        return false;
    }

    int ZPlaceBomb::Command(Glacier::ZMSGID command, Glacier::ZDATA)
    {
        if (m_msgPlaceBomb == command)
        {
            ZASSERT(m_pItem);
            ZASSERT(m_pAnim);
            if (m_pItem->IsDerivedFrom<ZHM3ItemBomb>())
                static_cast<ZHM3ItemBomb*>(m_pItem)->SetPlaceBombActionGeom(GetGeom());
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            Glacier::ZVector3 hitmanPosition{}, rigPosition{};
            hitman->GetRootPoint(hitmanPosition);
            Glacier::ZGEOM::RefToPtr(m_rRigGeom)->GetRootPoint(rigPosition);
            const bool mirror = m_pAnim2 && rigPosition.y - hitmanPosition.y > 60.0f;
            hitman->StartActionPlaceBomb(GetGeom(), Glacier::ZGEOM::RefToPtr(m_rRigGeom),
                m_pItem, mirror ? m_pAnim2 : m_pAnim, m_iCallBackFrame, m_bPickupable, mirror);
            Glacier::RefRun run;
            m_AffectedGeoms.RunInitNxtRef(&run);
            for (auto ref = m_AffectedGeoms.RunNxtRef(&run); run; ref = m_AffectedGeoms.RunNxtRef(&run))
            {
                if (auto* geom = Glacier::ZGEOM::RefToPtr(ref))
                {
                    Glacier::ZREF notification[2] = {m_pItem->GetRef(), GetGeom()->GetRef()};
                    geom->SendCommand(0x8B4u, notification, nullptr);
                }
            }
            m_pItem = nullptr;
            m_pAction->Hide();
        }
        else if (m_msgExplodeBomb == command)
        {
            Glacier::RefRun run;
            m_AffectedGeoms.RunInitNxtRef(&run);
            for (auto ref = m_AffectedGeoms.RunNxtRef(&run); run; ref = m_AffectedGeoms.RunNxtRef(&run))
                if (auto* geom = Glacier::ZGEOM::RefToPtr(ref))
                    geom->SendCommand(m_msgActivate, nullptr, nullptr);
        }
        else if (command == Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                     "ShowPlaceBombAction", 0, __FILE__, __LINE__))
        {
            m_pAction->Show();
        }
        return 0;
    }
}
