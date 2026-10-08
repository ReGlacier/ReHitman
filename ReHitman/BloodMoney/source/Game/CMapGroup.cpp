#include <BloodMoney/Game/CMapGroup.h>

#include <BloodMoney/Game/CIngameMap.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace cMapGroupProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> MapGroup{
            .m_Node = {.m_Next = nullptr, .m_Name = "MapGroup", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = CLASS_PROPERTY(CMapGroup, m_rMapGroup)};
        static Glacier::RTP::ZDataProperty<Glacier::ZRTString> Name{
            .m_Node = {.m_Next = MapGroup, .m_Name = "Name", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(CMapGroup, m_sName)};
    }

    const Glacier::RTP::ZPropertyInfo& CMapGroup::GetProperties() const
    {
        return Info;
    }

    void CMapGroup::Init2()
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        ZASSERT(m_pBaseGeom);
        gameData->m_IngameMap->AddMapGroup(
            m_pBaseGeom->GetRef(),
            m_sName.c_str(),
            m_rMapGroup.GetRef());
        m_pBaseGeom->Hide(true);
    }

    void CMapGroup::End()
    {
        m_sName = nullptr;
    }

    DEFINE_ROUT_CLASS(CMapGroup, ZGROUP, MapGroup, 0, 0, 0x00810548,
        cMapGroupProperties::Name, Glacier::ZEventBase);
}
