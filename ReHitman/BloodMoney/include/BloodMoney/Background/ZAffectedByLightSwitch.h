#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Hitman
{
    class ZAffectedByLightSwitch : public Glacier::CBaseEvent<Glacier::ZGROUP>
    {
    public:
        DECLARE_ROUT_CLASS(ZAffectedByLightSwitch, ZGROUP, AffectedByLightSwitch, 0, 0);

        STATIC_CLASS_VAR(ZAffectedByLightSwitch, Glacier::ZMessageResolver, s_msgSetActive);
        STATIC_CLASS_VAR(ZAffectedByLightSwitch, Glacier::ZMessageResolver, s_msgActivate);
        STATIC_CLASS_VAR(ZAffectedByLightSwitch, Glacier::ZMessageResolver, s_msgDeactivate);

        ZAffectedByLightSwitch();
        ~ZAffectedByLightSwitch() override = default;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void PostInit() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        void SetActive(bool active);
        void SetActiveAll(bool active);
        void SetActive(Glacier::ZGEOM* geom, bool active);

        Glacier::REFTAB m_OnGeoms;
        Glacier::REFTAB m_OffGeoms;
        bool m_bActive;
        bool m_bRegisteredWithSwitch;
        RE_ADD_PADDING(2);
    };

    RE_VERIFY_SIZE(ZAffectedByLightSwitch, 0x6C);
    RE_VERIFY_OFFSET(ZAffectedByLightSwitch, m_OnGeoms, 0x30);
    RE_VERIFY_OFFSET(ZAffectedByLightSwitch, m_OffGeoms, 0x4C);
    RE_VERIFY_OFFSET(ZAffectedByLightSwitch, m_bActive, 0x68);
    RE_VERIFY_OFFSET(ZAffectedByLightSwitch, m_bRegisteredWithSwitch, 0x69);
}
