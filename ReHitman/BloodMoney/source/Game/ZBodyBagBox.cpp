#include <BloodMoney/Game/ZBodyBagBox.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    // PC 0x5DAA10. ZMetaNode supplies the original null links and invalid location IDs.
    ZBodyBagBox::ZBodyBagBox(const char* name, Glacier::ZBaseGeom* baseGeom)
        : Glacier::ZSTDOBJ(name, baseGeom)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZBodyBagBox::GetProperties() const { return Info; }
    uint32_t ZBodyBagBox::GetObjectId() const { return m_Id; }
    void ZBodyBagBox::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    Glacier::ZGEOMCLASSINFO* ZBodyBagBox::GetOldClassInfo() const { return m_OldClassInfo; }

    // PC 0x5DAAB0, reached through the slot-83 thunk at 0x5DAB90.
    void ZBodyBagBox::ClassInit2()
    {
        auto* pathfinder = Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
        m_MetaNode.m_Type = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_iPFBodyBagBoxTypeId;
        m_MetaNode.m_Data = this;
        Glacier::ZVector3 position{};
        GetRootPoint(position);
        Glacier::PF4::ZLocation location;
        pathfinder->MapLocation(position, location);
        pathfinder->AddNode(&m_MetaNode, location);
    }

    namespace BodyBagBoxProperties
    {
        static Glacier::RTP::ZDataProperty<int> Capacity{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZBodyBagBox, m_iCapacity)};
    }

    STATIC_CLASS_VAR_IMPL(ZBodyBagBox, const char*, FactoryName, 0x78CAB4, "ZBodyBagBox");
    STATIC_CLASS_VAR_IMPL(ZBodyBagBox, Glacier::RTP::ZPropertyInfo, Info, 0x812E9C,
        (Glacier::RTP::ZPropertyInfo{BodyBagBoxProperties::Capacity, &Glacier::ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZBodyBagBox, 0x9B0400, 0x9B0404);
    REGISTER_GLACIER_GEOM_CLASS(ZBodyBagBox, ZSTDOBJ, ZBodyBagBox::m_TypeId, 0x9B0458);
}
