#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>

namespace Hitman
{
    class ZVCR : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZVCR, ZGEOM, VCR, 32, 0);
        STATIC_CLASS_VAR(ZVCR, Glacier::ZMessageResolver, m_StealTapeMessage);

        ZVCR();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void PostInit2() override;
        int Command(Glacier::ZMSGID message, Glacier::ZDATA data) override;

        static void SetTapeStolen(bool value);
        static bool TapeWasStolen();

        Glacier::ZAction* m_pAction;
    };
    RE_VERIFY_SIZE(ZVCR, 0x34);
    RE_VERIFY_OFFSET(ZVCR, m_pAction, 0x30);
}
