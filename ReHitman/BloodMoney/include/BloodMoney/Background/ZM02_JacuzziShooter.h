#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3Actor;

    class ZM02_JacuzziShooter : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZM02_JacuzziShooter);
        ZM02_JacuzziShooter();
        ~ZM02_JacuzziShooter() override;
        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        void CopyData(const Glacier::ZEventBase* source) override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void FrameUpdate() override;

        void PerformJacuzziShot();
        void CheckKillActor(ZHM3Actor* actor, const Glacier::ZVector3& position);

        // PC 0x9B01A8: shared across all instances, not an instance flag.
        STATIC_CLASS_VAR(ZM02_JacuzziShooter, bool, m_bRigidBodyPending);

        float m_fTimeRemaining;
        Glacier::REFTAB m_rtActorsToRagdoll;
        Glacier::REFTAB m_rtWaterGeoms;
        Glacier::ZREF m_rEffectGroup;
        Glacier::ZREF m_rBox;
        bool m_bWaterBoxRemoved;
    };
    RE_VERIFY_SIZE(ZM02_JacuzziShooter, 0x78);
    RE_VERIFY_OFFSET(ZM02_JacuzziShooter, m_fTimeRemaining, 0x30);
    RE_VERIFY_OFFSET(ZM02_JacuzziShooter, m_rtActorsToRagdoll, 0x34);
    RE_VERIFY_OFFSET(ZM02_JacuzziShooter, m_rtWaterGeoms, 0x50);
    RE_VERIFY_OFFSET(ZM02_JacuzziShooter, m_rEffectGroup, 0x6C);
    RE_VERIFY_OFFSET(ZM02_JacuzziShooter, m_rBox, 0x70);
    RE_VERIFY_OFFSET(ZM02_JacuzziShooter, m_bWaterBoxRemoved, 0x74);
}
