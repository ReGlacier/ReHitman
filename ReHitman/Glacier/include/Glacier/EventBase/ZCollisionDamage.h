#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class ZLNKWHANDS;

    class ZCollisionDamage : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZCollisionDamage);

        ZCollisionDamage();

        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void Init2() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;

        bool ApplyDamage(ZLNKWHANDS* target, uint32_t bodyPart);

        ZVector3 m_vLastPosition;
        float m_fDamage;
        float m_fMovementDamageMultiplier;
        bool m_bActive;
    };

    RE_VERIFY_SIZE(ZCollisionDamage, 0x48);
    RE_VERIFY_OFFSET(ZCollisionDamage, m_vLastPosition, 0x30);
    RE_VERIFY_OFFSET(ZCollisionDamage, m_fDamage, 0x3C);
    RE_VERIFY_OFFSET(ZCollisionDamage, m_fMovementDamageMultiplier, 0x40);
    RE_VERIFY_OFFSET(ZCollisionDamage, m_bActive, 0x44);
}
