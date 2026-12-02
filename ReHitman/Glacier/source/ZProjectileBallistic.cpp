#include <Glacier/ZProjectileBallistic.h>

#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniMemory.h>

namespace Glacier
{
    namespace BallisticProperties
    {
        // PC 0x807754: deactivation flag.
        static RTP::ZDataProperty<bool> Deactivate{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZProjectileBallistic, m_bDeactivate)};

        // PC 0x807768: activation timer.
        static RTP::ZDataProperty<float> Timer{
            .m_Node = {.m_Next = Deactivate, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZProjectileBallistic, m_fTimer)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZProjectileBallistic, ZGEOM, ProjectileBallistic, 48, 0, 0x0080777C,
        BallisticProperties::Timer, ZProjectileBase, nullptr);

    // PC 0x540F00.
    ZProjectileBallistic::ZProjectileBallistic()
        : ZProjectileBase()
        , m_LastHitColi()
        , m_fTimer(0.0f)
        , m_bDeactivate(false)
        , m_fActivationTime(0.0f)
        , m_fLastHitTime(0.0f)
        , m_vColiNormal{}
        , m_pParticle(nullptr)
    {
        std::memset(&m_LastHitColi, 0, sizeof(m_LastHitColi));
        m_pParticle = ZUniMemory::Allocate(44);
    }

    // PC 0x53EE80: release the particle record, then chain to ZProjectileBase.
    ZProjectileBallistic::~ZProjectileBallistic()
    {
        ZUniMemory::Free(m_pParticle);
        m_pParticle = nullptr;
    }

    // vtbl slot 12  PC 0x53EEB0
    const RTP::ZPropertyInfo& ZProjectileBallistic::GetProperties() const
    {
        return Info;
    }
}
