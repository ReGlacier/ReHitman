#include <BloodMoney/Game/ZHM3HmAs.h>

#include <BloodMoney/Game/ZHM3ClothBundle.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <Glacier/Data/ZGameData.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace HmAsDetail
    {
        void GetHitmanWorldPosition(Glacier::ZVector3& position);
    }

    ZHM3HmAs::ZHM3HmAs(const char* name, Glacier::ZBaseGeom* baseGeom)
        : Glacier::ZGROUP(name, baseGeom)
        , m_rClothBundleGroup(0)
        , m_FootwearMaterial(0)
        , m_rtWeaponsAllowed(2, 0)
        , m_AllowedZones(0)
        , m_rtItemContainerAllowed(2, 0)
    {
        // PC 0x5D0980 leaves quality, disguise group and ladder permission to RTP.
    }

    ZHM3HmAs::~ZHM3HmAs() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3HmAs::GetProperties() const { return Info; }
    uint32_t ZHM3HmAs::GetObjectId() const { return m_Id; }
    void ZHM3HmAs::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    Glacier::ZGEOMCLASSINFO* ZHM3HmAs::GetOldClassInfo() const { return m_OldClassInfo; }

    // PC 0x5D08E0, slot 82.
    void ZHM3HmAs::ClassInit()
    {
        Hide(true);
        MakeInactive();
    }

    // PC 0x5D0940, slot 147: a ZGROUP overload, NOT the slot-104 ZGEOM override.
    void ZHM3HmAs::CopyData(const Glacier::ZGROUP* source)
    {
        if (source->IsDerivedFrom<ZHM3HmAs>())
            m_rClothBundleGroup = static_cast<const ZHM3HmAs*>(source)->m_rClothBundleGroup;
        Glacier::ZGROUP::CopyData(source);
    }

    bool ZHM3HmAs::IsZoneAllowed(ESecurityZone zoneKind)
    {
        const auto mask = static_cast<uint32_t>(zoneKind);
        return mask == (mask & m_AllowedZones.GetBitfield());
    }

    // PC 0x5D0A70: reuse an unclaimed bundle, otherwise the farthest from Hitman.
    ZHM3ClothBundle* ZHM3HmAs::GetClothBundle()
    {
        if (!m_rClothBundleGroup)
            return nullptr;

        auto* group = Glacier::ZGEOM::RefToPtr(m_rClothBundleGroup);
        ZASSERT(group && group->IsDerivedFrom<Glacier::ZGROUP>());
        auto* child = static_cast<Glacier::ZGROUP*>(group)->FirstChild();
        ZHM3ClothBundle* farthest = nullptr;
        float farthestDistance = 0.0f;
        while (child)
        {
            // PC checks ZSTDOBJ, not a stronger cloth-bundle RTTI check.
            ZASSERT(child->IsDerivedFrom<Glacier::ZSTDOBJ>());
            auto* bundle = static_cast<ZHM3ClothBundle*>(child->GetGeom());
            if (!bundle->m_rHitmanAs)
            {
                bundle->m_rHitmanAs = GetRef();
                return bundle;
            }

            Glacier::ZVector3 bundlePosition, hitmanPosition;
            bundle->GetWorldPosition(bundlePosition);
            HmAsDetail::GetHitmanWorldPosition(hitmanPosition);
            const double distance = Glacier::vdist(bundlePosition, hitmanPosition);
            if (distance > farthestDistance)
            {
                farthestDistance = static_cast<float>(distance);
                farthest = bundle;
            }
            child = child->Next();
        }
        if (farthest)
            farthest->m_rHitmanAs = GetRef();
        return farthest;
    }

    namespace hmAsProperties
    {
        // PC property names are null; all nine records have filter 1.
        static Glacier::ZEnumEntry DressEntries[] = {
            {nullptr, eQualityBad, "eQualityBad"},
            {&DressEntries[0], eQualityGood, "eQualityGood"},
            {&DressEntries[1], eQualitySuper, "eQualitySuper"},
            {&DressEntries[2], eQualityPerfect, "eQualityPerfect"},
            {&DressEntries[3], eQualityHitman, "eQualityHitman"}};
        static Glacier::ZEnumInfo DressInfo{&DressEntries[4], "EDressQuality", 4};

        static Glacier::RTP::ZDataProperty<Glacier::ZRTString> ExtraOption{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZRTString,
            .m_Offset = CLASS_PROPERTY(ZHM3HmAs, ExtraOptionName)};
        static Glacier::RTP::ZDataProperty<unsigned char> Ladders{
            .m_Node = {.m_Next = ExtraOption, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uchar,
            .m_Offset = reinterpret_cast<unsigned char*>(CLASS_PROPERTY(ZHM3HmAs, m_bMayUseLadders))};
        static Glacier::RTP::ZDataProperty<int> Disguise{
            .m_Node = {.m_Next = Ladders, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3HmAs, m_iDisguiseGroup)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> Containers{
            .m_Node = {.m_Next = Disguise, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZHM3HmAs, m_rtItemContainerAllowed)};
        static Glacier::ZEnumEntry ZoneEntries[] = {
            {nullptr, eZoneUNDEFINED, "eZoneUNDEFINED"},
            {&ZoneEntries[0], eZone1, "eZone1"},
            {&ZoneEntries[1], eZone2, "eZone2"},
            {&ZoneEntries[2], eZone2A, "eZone2A"},
            {&ZoneEntries[3], eZone2B, "eZone2B"},
            {&ZoneEntries[4], eZone3, "eZone3"},
            {&ZoneEntries[5], eZone3A, "eZone3A"},
            {&ZoneEntries[6], eZone3B, "eZone3B"},
            {&ZoneEntries[7], eZoneMegaForbidden, "eZoneMegaForbidden"}};
        static Glacier::ZEnumInfo ZoneInfo{&ZoneEntries[8], "ESecurityZone", 4};
        static void ExchangeZones(Glacier::RTP::ZDataProperty<Glacier::ZBitfield<ESecurityZone>>* property,
            Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            auto& owner = static_cast<ZHM3HmAs&>(object);
            stream.ExchangeBitfield(stream.GetToken(property->m_Node.m_Name), owner.m_AllowedZones, ZoneInfo);
        }
        // PC 0x6A2AD0 uses PT_Bitfield (0xD), not the generic uint32 exchanger.
        static Glacier::RTP::tVirtualTable<Glacier::RTP::ZDataProperty<Glacier::ZBitfield<ESecurityZone>>>
            ZoneTable{ExchangeZones, ExchangeZones};
        static Glacier::RTP::ZDataProperty<Glacier::ZBitfield<ESecurityZone>> Zones{
            .m_Node = {.m_Next = Containers, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &ZoneTable,
            .m_Offset = CLASS_PROPERTY(ZHM3HmAs, m_AllowedZones)};
        static Glacier::RTP::ZEnumProperty Quality{
            .m_Node = {.m_Next = Zones, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZHM3HmAs, m_eDressQuality), .m_Info = &DressInfo};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> Weapons{
            .m_Node = {.m_Next = Quality, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZHM3HmAs, m_rtWeaponsAllowed)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> Footwear{
            .m_Node = {.m_Next = Weapons, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = CLASS_PROPERTY(ZHM3HmAs, m_FootwearMaterial)};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> ClothGroup{
            .m_Node = {.m_Next = Footwear, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3HmAs, m_rClothBundleGroup))};
    }

    DECLARE_GEOM_CLASS_IMPL(ZHM3HmAs, Glacier::ZGROUP, 0x9AF650, "ZHM3HmAs", 0x78B728,
        hmAsProperties::ClothGroup, 0x807478, 0x9AF600, 0x9AF604);
}
