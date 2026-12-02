#include <BloodMoney/Game/ZShatter.h>
#include <BloodMoney/Game/ZRoomShatterList.h>
#include <BloodMoney/Game/Physics/CRigidBody.h>
#include <BloodMoney/Game/Physics/ZRigidBodyPoolManager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>

namespace Hitman
{
    namespace ShatterProperties
    {
        static Glacier::RTP::ZVirtualProperty<bool> Vital{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZShatter::GetVital, .m_Set = &ZShatter::SetVital};
        static Glacier::RTP::ZVirtualProperty<bool> Frozen{
            .m_Node = {.m_Next = Vital, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZShatter::GetFrozen, .m_Set = &ZShatter::SetFrozen};
        static Glacier::RTP::ZVirtualProperty<bool> ProjectileHit{
            .m_Node = {.m_Next = Frozen, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZShatter::GetProjectileHit, .m_Set = &ZShatter::SetProjectileHit};
        static Glacier::RTP::ZDataProperty<float> CollisionThreshold{
            .m_Node = {.m_Next = ProjectileHit, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZShatter, m_fCollisionThreshold)};
        // PC 0x808110 -> 0x80670C: material is numeric, unlike the shard-group REF.
        static Glacier::RTP::ZDataProperty<uint32_t> ShardMaterial{
            .m_Node = {.m_Next = CollisionThreshold, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZShatter, m_rShardMaterial)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> CollisionSoundMapping{
            .m_Node = {.m_Next = ShardMaterial, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = CLASS_PROPERTY(ZShatter, m_rCollisionSoundMapping)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> ShatterSound{
            .m_Node = {.m_Next = CollisionSoundMapping, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = CLASS_PROPERTY(ZShatter, m_rShatterSound)};
        static Glacier::RTP::ZVirtualProperty<bool> AlignPivot{
            .m_Node = {.m_Next = ShatterSound, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZShatter::GetAlignPivot, .m_Set = &ZShatter::SetAlignPivot};
        static Glacier::RTP::ZVirtualProperty<Glacier::REFTAB32> Remains{
            .m_Node = {.m_Next = AlignPivot, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_REFTAB32,
            .m_Get = &ZShatter::GetRemains, .m_Set = &ZShatter::SetRemains};
        static Glacier::RTP::ZVirtualProperty<Glacier::REFTAB32> Removals{
            .m_Node = {.m_Next = Remains, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_REFTAB32,
            .m_Get = &ZShatter::GetRemovals, .m_Set = &ZShatter::SetRemovals};
        // PC 0x80814C uses serializable-relative offset 0x3C: object field +0x40.
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Shards{
            .m_Node = {.m_Next = Removals, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZShatter, m_rShards))};
        static Glacier::RTP::ZDataProperty<uint8_t> Flags{
            .m_Node = {.m_Next = Shards, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uchar,
            .m_Offset = CLASS_PROPERTY(ZShatter, m_Flags)};
    }
    DEFINE_ROUT_CLASS_NAMED(ZShatter, ZGEOM, Shatter, 32, 0, 0x00808174,
        ShatterProperties::Flags, Glacier::ZEventBase, nullptr);

    STATIC_CLASS_VAR_IMPL(ZShatter, Glacier::ZMessageResolver, m_msgProjectileHit, 0x009A3710, {"ProjectileHit"});
    STATIC_CLASS_VAR_IMPL(ZShatter, Glacier::ZMessageResolver, m_msgCanPenetrate, 0x009A371C, {"CanPenetrate"});
    STATIC_CLASS_VAR_IMPL(ZShatter, Glacier::ZMessageResolver, m_msgCollision, 0x009A3728, {"Collision"});
    STATIC_CLASS_VAR_IMPL(ZShatter, Glacier::ZMessageResolver, m_msgExplodeBomb, 0x009A3734, {"ExplodeBomb"});
    STATIC_CLASS_VAR_IMPL(ZShatter, Glacier::ZMessageResolver, m_msgActivate, 0x009A3740, {"Activate"});
    STATIC_CLASS_VAR_IMPL(ZShatter, Glacier::ZMessageResolver, m_msgSetMaterial, 0x009A374C, {"SetMaterial"});
    STATIC_CLASS_VAR_IMPL(ZShatter, Glacier::ZMessageResolver, m_msgSetVelocity, 0x009A3758, {"SetVelocity"});
    STATIC_CLASS_VAR_IMPL(ZShatter, Glacier::ZMessageResolver, m_msgFreeze, 0x009A3764, {"Freeze"});
    STATIC_CLASS_VAR_IMPL(ZShatter, Glacier::ZMessageResolver, m_msgThaw, 0x009A3770, {"Thaw"});
    STATIC_CLASS_VAR_IMPL(ZShatter, Glacier::ZMessageResolver, m_msgRemove, 0x009A377C, {"Remove"});
    STATIC_CLASS_VAR_IMPL(ZShatter, Glacier::TAudioPropertyID, m_SoundMaterial, 0x009A3788, {});
    STATIC_CLASS_VAR_IMPL(ZShatter, ZRigidBodyPool*, m_pShardPool, 0x009A359C, nullptr);
    STATIC_CLASS_VAR_IMPL(ZShatter, uint32_t, m_lTotalShards, 0x009A3590, 0u);
    STATIC_CLASS_VAR_IMPL(ZShatter, uint32_t, m_lMaxShards, 0x009A3594, 0u);
    STATIC_CLASS_VAR_IMPL(ZShatter, uint32_t, m_lShatterCount, 0x009A3598, 0u);

    ZShatter::ZShatter()
        : m_Flags(0), m_lShardCount(0), m_pRemovals(nullptr), m_pRemains(nullptr),
          m_rShards(0), m_rShatterSound(0), m_rCollisionSoundMapping(0),
          m_rShardMaterial(0), m_fCollisionThreshold(0.0f)
    {
        auto& materials = Glacier::BS_Runtime::ZMaterialDescriptionDB::Instance();
        ZASSERT(materials.m_ByteStream);
        m_SoundMaterial = materials.GetPropertyId("SoundMaterial");
        if (!m_pShardPool)
        {
            ZASSERT(ZRigidBodyPoolManager::Exists());
            m_pShardPool = ZRigidBodyPoolManager::Instance().Add("ShardPool");
        }
    }
    ZShatter::~ZShatter()
    {
        ZUniMemory::Free(m_pRemovals);
        ZUniMemory::Free(m_pRemains);
    }
    const Glacier::RTP::ZPropertyInfo& ZShatter::GetProperties() const { return Info; }

    namespace
    {
        void SetReferenceList(Glacier::ZREF*& destination, const Glacier::REFTAB32& refs)
        {
            const uint32_t count = static_cast<uint32_t>(refs.Count());
            Glacier::ZREF* packed = nullptr;
            if (count)
            {
                packed = static_cast<Glacier::ZREF*>(ZUniMemory::Allocate((count + 1) * sizeof(Glacier::ZREF)));
                packed[0] = count;
                for (uint32_t i = 0; i < count; ++i)
                    packed[i + 1] = refs[static_cast<int>(i)];
            }
            ZUniMemory::Free(destination);
            destination = packed;
        }
        void SetFlag(uint8_t& flags, uint8_t bit, bool value)
        {
            if (value) flags |= bit;
            else flags &= static_cast<uint8_t>(~bit);
        }
    }
    // PC uses the same explicit unsupported-export assertion for all six getters.
    void ZShatter::GetRemovals(Glacier::REFTAB32&) { ZASSERT(false); }
    void ZShatter::GetRemains(Glacier::REFTAB32&) { ZASSERT(false); }
    void ZShatter::GetAlignPivot(bool&) { ZASSERT(false); }
    void ZShatter::GetProjectileHit(bool&) { ZASSERT(false); }
    void ZShatter::GetFrozen(bool&) { ZASSERT(false); }
    void ZShatter::GetVital(bool&) { ZASSERT(false); }
    void ZShatter::SetRemovals(const Glacier::REFTAB32& refs) { SetReferenceList(m_pRemovals, refs); }
    void ZShatter::SetRemains(const Glacier::REFTAB32& refs) { SetReferenceList(m_pRemains, refs); }
    void ZShatter::SetAlignPivot(const bool& value) { SetFlag(m_Flags, AlignPivot, value); }
    void ZShatter::SetProjectileHit(const bool& value) { SetFlag(m_Flags, ProjectileHit, value); }
    void ZShatter::SetFrozen(const bool& value) { SetFlag(m_Flags, Frozen, value); }
    void ZShatter::SetVital(const bool& value) { SetFlag(m_Flags, Vital, value); }

    bool ZShatter::PostLoad(Glacier::ISerializerStream& stream)
    {
        const bool result = Glacier::ZBaseConRout::PostLoad(stream);
        auto* shards = Glacier::ref_cast<Glacier::ZGROUP>(m_rShards);
        if (shards && shards != GetGeom())
            shards->MakeInactive();
        return result;
    }
    void ZShatter::CopyData(const Glacier::ZEventBase* source)
    {
        const auto* shatter = static_cast<const ZShatter*>(source);
        m_rShards = shatter->m_rShards;
        m_rShatterSound = shatter->m_rShatterSound;
        m_rCollisionSoundMapping = shatter->m_rCollisionSoundMapping;
        m_fCollisionThreshold = shatter->m_fCollisionThreshold;
        m_Flags = shatter->m_Flags;
    }
    uint32_t ZShatter::InitializeShards()
    {
        auto* shards = Glacier::ref_cast<Glacier::ZGROUP>(m_rShards);
        if (!shards)
        {
            Remove();
            return 0;
        }
        if (shards != GetGeom())
            shards->Hide(true);
        uint32_t count = 0;
        for (auto* child = shards->FirstChild(); child; child = child->Next())
            if (!child->GetGeom()->FindEvent(CRigidBody::Name))
                ++count;
        if (m_pRemains)
            for (uint32_t i = 1; i <= m_pRemains[0]; ++i)
            {
                auto* remains = Glacier::ref_cast<Glacier::ZGEOM>(m_pRemains[i]);
                ZASSERT(remains);
                remains->MakeInactive();
            }
        if (m_fCollisionThreshold <= 0.0f)
            m_fCollisionThreshold = 0.0f;
        UpdateRoomList(false);
        return count;
    }
    void ZShatter::Init()
    {
        m_lShardCount = InitializeShards();
        if (m_lShardCount > m_lMaxShards)
            m_lMaxShards = m_lShardCount;
        m_lTotalShards += m_lShardCount;
        if (m_lShardCount)
            ++m_lShatterCount;
    }
    void ZShatter::Init2()
    {
        if (m_pShardPool && m_pShardPool->Count() == 0 && m_lShatterCount != 0)
        {
            uint32_t count = (8u * m_lTotalShards) / m_lShatterCount;
            if (count > m_lTotalShards) count = m_lTotalShards;
            if (count < m_lMaxShards) count = m_lMaxShards;
            m_pShardPool->Create(count);
        }
    }
    void ZShatter::UpdateRoomList(bool remove)
    {
        auto* room = GetGeom()->BaseGeom()->ParentGroup();
        while (room && !room->IsDerivedFrom<Glacier::ZROOM>())
            room = room->BaseGeom()->ParentGroup();
        if (!room || room == Glacier::g_pSysInterface->m_pEngineData->m_pRoot)
            return;
        auto* event = room->FindEvent("RoomShatterList");
        if (!event && !remove)
            event = room->AddEvent("ZROOM_RoomShatterList");
        if (!event)
            return;
        auto& list = static_cast<ZRoomShatterList*>(event)->m_List;
        if (remove) list.Remove(GetGeom()->GetRef());
        else list.AddUnique(GetGeom()->GetRef());
    }
    void ZShatter::End()
    {
        m_lTotalShards -= m_lShardCount;
        if (m_lShardCount)
            --m_lShatterCount;
        UpdateRoomList(true);
        if (m_lTotalShards == 0 && m_pShardPool)
            m_pShardPool->CleanUp();
    }
    int ZShatter::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        ZASSERT(m_msgProjectileHit.m_MessageID != 0);
        if (command == m_msgProjectileHit)
        {
            HandleProjectileHit(static_cast<Glacier::SHitInfo*>(data));
            return 0;
        }
        ZASSERT(m_msgCanPenetrate.m_MessageID != 0);
        if (command == m_msgCanPenetrate)
        {
            // PC CanPenetrate reply byte; the surrounding payload is untouched.
            static_cast<uint8_t*>(data)[8] = 1;
            return 0;
        }
        ZASSERT(m_msgCollision.m_MessageID != 0);
        if (command == m_msgCollision)
        {
            HandleCollision(static_cast<Glacier::COLI*>(data));
            return 0;
        }
        ZASSERT(m_msgExplodeBomb.m_MessageID != 0);
        if (command == m_msgExplodeBomb)
        {
            HandleExplodeBomb(static_cast<Glacier::SExplosionInfo*>(data));
            return 0;
        }
        ZASSERT(m_msgActivate.m_MessageID != 0);
        if (command == m_msgActivate)
        {
            Activate();
            return 0;
        }
        ZASSERT(m_msgFreeze.m_MessageID != 0);
        if (command == m_msgFreeze)
        {
            m_Flags |= Frozen;
            return 0;
        }
        ZASSERT(m_msgThaw.m_MessageID != 0);
        if (command == m_msgThaw)
            m_Flags &= static_cast<uint8_t>(~Frozen);
        return 0;
    }
}
