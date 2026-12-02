#pragma once
#include <Glacier/RTP/Base.h>
#include <Glacier/ReGlacier.h>

namespace Hitman
{
    // PC 0x7960C0. Load/Save are the real RTP::cBase methods at slots 7/8.
    struct CEaseInOut : Glacier::RTP::cBase
    {
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        static Glacier::RTP::ZPropertyInfo Info;
        float m_fValueOn;
        float m_fValueOff;
        float m_fDiff;
        float m_fValue;
        bool m_bActive;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(CEaseInOut, 0x18);
    RE_VERIFY_OFFSET(CEaseInOut, m_fValueOn, 0x04);
    RE_VERIFY_OFFSET(CEaseInOut, m_fValue, 0x10);
    RE_VERIFY_OFFSET(CEaseInOut, m_bActive, 0x14);
}
