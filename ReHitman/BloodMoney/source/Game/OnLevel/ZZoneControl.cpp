#include <BloodMoney/Game/OnLevel/ZZoneControl.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZUniAssert.h>

#include <cstring>

namespace Hitman
{
    // PC 0x5BE8A0.
    ZZoneControl::ZZoneControl() : m_eZone(0), m_Rooms(2, 0)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZZoneControl::GetProperties() const
    {
        return Info;
    }

    // PC 0x5BE770. Retain rooms, expand groups, remove unresolved/non-room references.
    void ZZoneControl::Init()
    {
        Glacier::RefRun run;
        m_Rooms.RunInitNxtRef(&run);
        for (auto reference = m_Rooms.RunNxtRef(&run); run; reference = m_Rooms.RunNxtRef(&run))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(reference);
            if (!geom)
            {
                m_Rooms.RunDelRef(&run);
                continue;
            }
            if (geom->IsDerivedFrom<Glacier::ZROOM>())
                continue;

            m_Rooms.RunDelRef(&run);
            if (geom->IsDerivedFrom<Glacier::ZGROUP>())
            {
                auto* child = geom->BaseGeom();
                while (child)
                {
                    auto* childGeom = child->GetGeom();
                    if (childGeom != geom && childGeom->IsDerivedFrom<Glacier::ZROOM>())
                        m_Rooms.Add(childGeom->GetRef());
                    geom->RecurGetNext(&child);
                }
            }
        }
    }

    // PC 0x5C91C0 copies the vptr only, not the bitfield or the owned REFTAB.
    void ZZoneControl::CopyData(const Glacier::ZEventBase* source)
    {
        std::memcpy(static_cast<void*>(this), static_cast<const void*>(source), sizeof(void*));
    }

    // PC 0x4636F0: the legacy scene property is write-only.
    void ZZoneControl::GetSecurityZonePatch(int&)
    {
        ZASSERT(false);
    }

    // PC 0x5BE880, lookup table 0x789880.
    void ZZoneControl::SetSecurityZonePatch(const int& value)
    {
        static constexpr uint32_t zones[] = {0, 1, 2, 4, 8, 16, 32, 64, 128};
        m_eZone.SetBitfield(value ? zones[value] : 0);
    }

    namespace ZoneControlProperties
    {
        using namespace Glacier::RTP;
        static Glacier::ZEnumEntry PatchEntries[] = {
            {nullptr, 0, "eZoneUNDEFINED_PATCH"},
            {&PatchEntries[0], 1, "eZone1_PATCH"},
            {&PatchEntries[1], 2, "eZone2_PATCH"},
            {&PatchEntries[2], 3, "eZone2A_PATCH"},
            {&PatchEntries[3], 4, "eZone2B_PATCH"},
            {&PatchEntries[4], 5, "eZone3_PATCH"},
            {&PatchEntries[5], 6, "eZone3A_PATCH"},
            {&PatchEntries[6], 7, "eZone3B_PATCH"},
            {&PatchEntries[7], 8, "eZoneMegaForbidden_PATCH"}};
        static Glacier::ZEnumInfo PatchInfo{&PatchEntries[8], "ESecurityZone_PATCH", 4};
        static ZDataProperty<Glacier::REFTAB> Rooms{
            {nullptr, nullptr, 1}, &VirtualTables::Data_REFTAB,
            CLASS_PROPERTY(ZZoneControl, m_Rooms)};
        static ZZoneControl& Owner(Glacier::ZSerializableBase& object)
        {
            return *reinterpret_cast<ZZoneControl*>(reinterpret_cast<uint8_t*>(&object) -
                SerializableSubobjectDelta<ZZoneControl>());
        }

        static void LoadPatch(ZVirtualEnumProperty<int>* property, Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            int value;
            stream.ExchangeEnum(property->m_Node.m_Name, &value, 1, *property->m_Info);
            Owner(object).SetSecurityZonePatch(value);
        }

        static void SavePatch(ZVirtualEnumProperty<int>* property, Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            int value{};
            Owner(object).GetSecurityZonePatch(value);
            stream.ExchangeEnum(property->m_Node.m_Name, &value, 1, *property->m_Info);
        }

        static tVirtualTable<ZVirtualEnumProperty<int>> PatchTable{&LoadPatch, &SavePatch};
        // PC 0x817340, with accessor PMFs installed by 0x748750.
        static ZVirtualEnumProperty<int> Patch{
            {Rooms, nullptr, 1}, &PatchTable,
            &ZZoneControl::GetSecurityZonePatch, &ZZoneControl::SetSecurityZonePatch, &PatchInfo};
        static Glacier::ZEnumEntry ZoneEntries[] = {
            {nullptr, 0, "eZoneUNDEFINED"},
            {&ZoneEntries[0], 1, "eZone1"},
            {&ZoneEntries[1], 2, "eZone2"},
            {&ZoneEntries[2], 4, "eZone2A"},
            {&ZoneEntries[3], 8, "eZone2B"},
            {&ZoneEntries[4], 16, "eZone3"},
            {&ZoneEntries[5], 32, "eZone3A"},
            {&ZoneEntries[6], 64, "eZone3B"},
            {&ZoneEntries[7], 128, "eZoneMegaForbidden"}};
        static Glacier::ZEnumInfo ZoneInfo{&ZoneEntries[8], "ESecurityZone", 4};

        // PC 0x6A2AD0 uses the bitfield enum exchanger, not the unsigned integer exchanger.
        static void ExchangeZone(ZDataProperty<Glacier::ZBitfield<ESecurityZone>>* property,
            Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            auto* value = reinterpret_cast<Glacier::ZBitfield<ESecurityZone>*>(
                reinterpret_cast<uint8_t*>(&object) + reinterpret_cast<uintptr_t>(property->m_Offset));
            stream.ExchangeBitfield(stream.GetToken(property->m_Node.m_Name), *value, ZoneInfo);
        }
        static tVirtualTable<ZDataProperty<Glacier::ZBitfield<ESecurityZone>>> ZoneTable{&ExchangeZone, &ExchangeZone};
        static ZDataProperty<Glacier::ZBitfield<ESecurityZone>> Zone{
            {Patch, nullptr, 2}, &ZoneTable, CLASS_PROPERTY(ZZoneControl, m_eZone)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZZoneControl, ZGEOM, ZoneControl, 0, 0,
        0x806C7C, ZoneControlProperties::Zone, Glacier::ZEventBase, nullptr);
}
