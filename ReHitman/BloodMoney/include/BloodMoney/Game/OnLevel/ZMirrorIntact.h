#pragma once

#include <Glacier/EventBase/CCheckInside.h>

namespace Hitman
{
    class ZMirrorIntact : public Glacier::CCheckInside
    {
    public:
        DECLARE_ROUT_CLASS(ZMirrorIntact);

        ZMirrorIntact();
        ~ZMirrorIntact() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;
        void SendInsideMessage(Glacier::ZMSGID message) override;

        bool HasShotActivate();

        Glacier::ZREF m_rMirror;
        bool m_bBroken;
        bool m_bHasShotActivate;
        RE_ADD_PADDING(2);
    };
    RE_VERIFY_SIZE(ZMirrorIntact, 0x54);
    RE_VERIFY_OFFSET(ZMirrorIntact, m_rMirror, 0x4C);
    RE_VERIFY_OFFSET(ZMirrorIntact, m_bBroken, 0x50);
    RE_VERIFY_OFFSET(ZMirrorIntact, m_bHasShotActivate, 0x51);
}
