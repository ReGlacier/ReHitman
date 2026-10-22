#include <BloodMoney/Game/OnLevel/ZSecurityZone.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Geom/ZCubeGrid.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    // PC 0x5BB870 initializes only the zone after constructing ZEventBase.
    ZSecurityZone::ZSecurityZone() : m_eZone(0) {}

    const Glacier::RTP::ZPropertyInfo& ZSecurityZone::GetProperties() const { return Info; }

    // PC 0x5BB4C0.
    void ZSecurityZone::Init()
    {
        m_bHitmanInside = false;
        m_msgActivate = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
        m_msgDeactivate = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg("Deactivate", 0, __FILE__, __LINE__);
    }

    // PC 0x5BB540: these are independent tests, not an else-if.
    int ZSecurityZone::Command(Glacier::ZMSGID message, Glacier::ZDATA)
    {
        if (message == m_msgActivate)
            ActivateFrameUpdate(false);
        if (message == m_msgDeactivate)
        {
            FrameUpdate();
            DeactivateFrameUpdate();
        }
        return 0;
    }

    // PC 0x5BB580; custom-zone enter/leave effects are 0x5EC350 / 0x5EC370.
    void ZSecurityZone::FrameUpdate()
    {
        ZASSERT(m_pBaseGeom);
        if (m_pBaseGeom->IsDerivedFrom<Glacier::ZROOM>())
            return;
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (!hitman)
            return;
        bool inside;
        Glacier::ZVector3 position;
        hitman->GetRootPoint(position);
        if (m_pBaseGeom->IsDerivedFrom<Glacier::ZCubeGrid>())
        {
            m_pBaseGeom->GetLocalPoint(position);
            inside = static_cast<Glacier::ZCubeGrid*>(m_pBaseGeom)->IsLocalPointInside(position.Get());
        }
        else
        {
            const auto worldPosition = position;
            m_pBaseGeom->GetLocalPoint(position);
            if (m_pBaseGeom->IsDerivedFrom<Glacier::ZBoxPrimitive>())
                inside = m_pBaseGeom->CheckPointInside(position, -10.0f);
            else
            {
                Glacier::ZVector3 size;
                Glacier::ZVector3 center;
                Glacier::ZMat3x3 matrix;
                m_pBaseGeom->GetSize(size);
                m_pBaseGeom->GetCen(center);
                m_pBaseGeom->GetMatrix(matrix.data);
                m_pBaseGeom->GetRootPoint(center);
                position = worldPosition - center;
                Glacier::vmtmul(position.Get(), matrix.data);
                inside = -size.x <= position.x && position.x <= size.x
                    && -size.y <= position.y && position.y <= size.y
                    && -size.z <= position.z && position.z <= size.z;
            }
        }
        if (inside)
        {
            if (static_cast<int32_t>(m_eZone.GetBitfield()) > static_cast<int32_t>(hitman->m_eCustomZone))
            {
                hitman->m_eCustomZone = static_cast<ESecurityZone>(m_eZone.GetBitfield());
                hitman->m_bRequestZoneValidate = true;
            }
            m_bHitmanInside = true;
        }
        else if (m_bHitmanInside)
        {
            if (m_bClearOnExit)
            {
                hitman->m_eCustomZone = eZoneUNDEFINED;
                hitman->m_bRequestZoneValidate = true;
            }
            m_bHitmanInside = false;
        }
    }

    // PC 0x5C91C0 copies only the vptr, not event state or zone properties.
    void ZSecurityZone::CopyData(const Glacier::ZEventBase* source)
    {
        std::memcpy(static_cast<void*>(this), static_cast<const void*>(source), sizeof(void*));
    }

    void ZSecurityZone::GetSecurityZonePatch(int&) { ZASSERT(false); }

    // PC 0x5BB510: the obsolete scene enum stores an ordinal, not the bitmask.
    void ZSecurityZone::SetSecurityZonePatch(const int& value)
    {
        m_eZone.SetBitfield(value ? uint32_t{1} << (value - 1) : 0);
    }

    namespace SecurityZoneProperties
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
        static void LoadPatch(ZVirtualEnumProperty<int>*, Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            int value;
            stream.ExchangeEnum(nullptr, &value, 1, PatchInfo);
            static_cast<ZSecurityZone&>(object).SetSecurityZonePatch(value);
        }
        static void SavePatch(ZVirtualEnumProperty<int>*, Glacier::ISerializerStream& stream,
            Glacier::ZSerializableBase& object)
        {
            int value;
            static_cast<ZSecurityZone&>(object).GetSecurityZonePatch(value);
            stream.ExchangeEnum(nullptr, &value, 1, PatchInfo);
        }
        static tVirtualTable<ZVirtualEnumProperty<int>> PatchTable{&LoadPatch, &SavePatch};
        static ZVirtualEnumProperty<int> Patch{
            {nullptr, nullptr, 1}, &PatchTable,
            &ZSecurityZone::GetSecurityZonePatch, &ZSecurityZone::SetSecurityZonePatch, &PatchInfo};
        static ZDataProperty<bool> ClearOnExit{
            {Patch, nullptr, 3}, &VirtualTables::Data_bool, CLASS_PROPERTY(ZSecurityZone, m_bClearOnExit)};
        static Glacier::ZEnumEntry ZoneEntries[] = {
            {nullptr, 0, "eZoneUNDEFINED"}, {&ZoneEntries[0], 1, "eZone1"},
            {&ZoneEntries[1], 2, "eZone2"}, {&ZoneEntries[2], 4, "eZone2A"},
            {&ZoneEntries[3], 8, "eZone2B"}, {&ZoneEntries[4], 16, "eZone3"},
            {&ZoneEntries[5], 32, "eZone3A"}, {&ZoneEntries[6], 64, "eZone3B"},
            {&ZoneEntries[7], 128, "eZoneMegaForbidden"}};
        static Glacier::ZEnumInfo ZoneInfo{&ZoneEntries[8], "ESecurityZone", 4};
        static void ExchangeZone(ZDataProperty<Glacier::ZBitfield<ESecurityZone>>*,
            Glacier::ISerializerStream& stream, Glacier::ZSerializableBase& object)
        {
            stream.ExchangeBitfield(stream.GetToken(static_cast<const char*>(nullptr)),
                static_cast<ZSecurityZone&>(object).m_eZone, ZoneInfo);
        }
        static tVirtualTable<ZDataProperty<Glacier::ZBitfield<ESecurityZone>>> ZoneTable{&ExchangeZone, &ExchangeZone};
        static ZDataProperty<Glacier::ZBitfield<ESecurityZone>> Zone{
            {ClearOnExit, nullptr, 2}, &ZoneTable, CLASS_PROPERTY(ZSecurityZone, m_eZone)};
        static ZDataProperty<bool> Inside{
            {Zone, nullptr, 2}, &VirtualTables::Data_bool, CLASS_PROPERTY(ZSecurityZone, m_bHitmanInside)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZSecurityZone, ZGEOM, SecurityZone, 48, 0,
        0x80DD50, SecurityZoneProperties::Inside, Glacier::ZEventBase, nullptr);
}
