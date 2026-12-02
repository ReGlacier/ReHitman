#pragma once

#include <BloodMoney/Background/ZAffectedByLightSwitch.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Hitman
{
    class ZLightFlicker : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZLightFlicker, ZGEOM, LightFlicker, 0, 0);

        ZLightFlicker();
        ~ZLightFlicker() override = default;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;

        void SetActive(bool active);
        void SetActive(Glacier::ZGEOM* geom, bool active);
        void Toggle();
        void PlaySound();

        Glacier::ZAUDIOREF m_rSound;
        Glacier::REFTAB m_OnGeoms;
        Glacier::REFTAB m_OffGeoms;
        float m_fOnTime;
        float m_fOffTime;
        uint8_t m_iFlickerTime;
        RE_ADD_PADDING(3);
        ZAffectedByLightSwitch* m_pAffectedByLightSwitch;
        bool m_bState;
        RE_ADD_PADDING(3);
        float m_fDelay;
        float m_fTimeCounter;
    };

    RE_VERIFY_SIZE(ZLightFlicker, 0x88);
    RE_VERIFY_OFFSET(ZLightFlicker, m_rSound, 0x30);
    RE_VERIFY_OFFSET(ZLightFlicker, m_OnGeoms, 0x34);
    RE_VERIFY_OFFSET(ZLightFlicker, m_OffGeoms, 0x50);
    RE_VERIFY_OFFSET(ZLightFlicker, m_fOnTime, 0x6C);
    RE_VERIFY_OFFSET(ZLightFlicker, m_fOffTime, 0x70);
    RE_VERIFY_OFFSET(ZLightFlicker, m_iFlickerTime, 0x74);
    RE_VERIFY_OFFSET(ZLightFlicker, m_pAffectedByLightSwitch, 0x78);
    RE_VERIFY_OFFSET(ZLightFlicker, m_bState, 0x7C);
    RE_VERIFY_OFFSET(ZLightFlicker, m_fDelay, 0x80);
    RE_VERIFY_OFFSET(ZLightFlicker, m_fTimeCounter, 0x84);
}
