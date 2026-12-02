#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>

namespace Hitman
{
    class ZHM3NextPrev : public Glacier::ZNavigator
    {
    public:
        ZHM3NextPrev();

        int8_t m_iHint; // +0x98

    protected:
        static int8_t m_iCurrentHint;
        static bool m_bFocusPrev;
        static bool m_bFocusNext;
    };
    RE_VERIFY_SIZE(ZHM3NextPrev, 0x9C);
    RE_VERIFY_OFFSET(ZHM3NextPrev, m_iHint, 0x98);
}
