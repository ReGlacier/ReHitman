#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/Materials/ZTypedef.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/ZArray.h>
#include <Glacier/ZSTL/REFTAB32.h>

namespace Glacier
{
    class ZGROUP;
    struct COLI;
    struct SHitInfo;
    struct SExplosionInfo;
    struct SRigidBodyVelocity;
}

namespace Hitman
{
    class ZRigidBodyPool;

    class ZShatter : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZShatter);

        STATIC_CLASS_VAR(ZShatter, Glacier::ZMessageResolver, m_msgProjectileHit);
        STATIC_CLASS_VAR(ZShatter, Glacier::ZMessageResolver, m_msgCanPenetrate);
        STATIC_CLASS_VAR(ZShatter, Glacier::ZMessageResolver, m_msgCollision);
        STATIC_CLASS_VAR(ZShatter, Glacier::ZMessageResolver, m_msgExplodeBomb);
        STATIC_CLASS_VAR(ZShatter, Glacier::ZMessageResolver, m_msgActivate);
        STATIC_CLASS_VAR(ZShatter, Glacier::ZMessageResolver, m_msgSetMaterial);
        STATIC_CLASS_VAR(ZShatter, Glacier::ZMessageResolver, m_msgSetVelocity);
        STATIC_CLASS_VAR(ZShatter, Glacier::ZMessageResolver, m_msgFreeze);
        STATIC_CLASS_VAR(ZShatter, Glacier::ZMessageResolver, m_msgThaw);
        STATIC_CLASS_VAR(ZShatter, Glacier::ZMessageResolver, m_msgRemove);
        STATIC_CLASS_VAR(ZShatter, Glacier::TAudioPropertyID, m_SoundMaterial);
        STATIC_CLASS_VAR(ZShatter, ZRigidBodyPool*, m_pShardPool);
        STATIC_CLASS_VAR(ZShatter, uint32_t, m_lTotalShards);
        STATIC_CLASS_VAR(ZShatter, uint32_t, m_lMaxShards);
        STATIC_CLASS_VAR(ZShatter, uint32_t, m_lShatterCount);

        enum EFlags : uint8_t
        {
            Frozen = 1,
            ProjectileHit = 2,
            AlignPivot = 4,
            Vital = 8
        };

        ZShatter();
        ~ZShatter() override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void CopyData(const Glacier::ZEventBase* source) override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void End() override;

        void GetRemovals(Glacier::REFTAB32& refs);
        void SetRemovals(const Glacier::REFTAB32& refs);
        void GetRemains(Glacier::REFTAB32& refs);
        void SetRemains(const Glacier::REFTAB32& refs);
        void GetAlignPivot(bool& value);
        void SetAlignPivot(const bool& value);
        void GetProjectileHit(bool& value);
        void SetProjectileHit(const bool& value);
        void GetFrozen(bool& value);
        void SetFrozen(const bool& value);
        void GetVital(bool& value);
        void SetVital(const bool& value);

        uint32_t InitializeShards();
        void UpdateRoomList(bool remove);
        bool PrepareShards(Glacier::ZGROUP*& shards, uint32_t count, Glacier::ZArray<Glacier::ZGEOM*>& leftovers);
        void Shatter(Glacier::ZGROUP* shards, Glacier::SRigidBodyVelocity* velocity,
                     Glacier::SExplosionInfo* explosion, float randomness, Glacier::ZArray<Glacier::ZGEOM*>* leftovers);
        void Activate();
        void HandleProjectileHit(Glacier::SHitInfo* hit);
        void HandleCollision(Glacier::COLI* collision);
        void HandleExplodeBomb(Glacier::SExplosionInfo* explosion);

        uint8_t m_Flags;
        RE_ADD_PADDING(3);
        uint32_t m_lShardCount;
        Glacier::ZREF* m_pRemovals; // Count word followed by references.
        Glacier::ZREF* m_pRemains; // Count word followed by references.
        Glacier::ZREF m_rShards;
        Glacier::ZAUDIOREF m_rShatterSound;
        Glacier::ZAUDIOREF m_rCollisionSoundMapping;
        uint32_t m_rShardMaterial;
        float m_fCollisionThreshold;
    };
    RE_VERIFY_SIZE(ZShatter, 0x54);
    RE_VERIFY_OFFSET(ZShatter, m_Flags, 0x30);
    RE_VERIFY_OFFSET(ZShatter, m_lShardCount, 0x34);
    RE_VERIFY_OFFSET(ZShatter, m_pRemovals, 0x38);
    RE_VERIFY_OFFSET(ZShatter, m_pRemains, 0x3C);
    RE_VERIFY_OFFSET(ZShatter, m_rShards, 0x40);
    RE_VERIFY_OFFSET(ZShatter, m_rShatterSound, 0x44);
    RE_VERIFY_OFFSET(ZShatter, m_rCollisionSoundMapping, 0x48);
    RE_VERIFY_OFFSET(ZShatter, m_rShardMaterial, 0x4C);
    RE_VERIFY_OFFSET(ZShatter, m_fCollisionThreshold, 0x50);
}
