#pragma once

#include <Glacier/GUI/XMLInterface/Windows/ZStandardWindow.h>
#include <cstdint>

namespace Hitman
{
    class ZWindowOnlineMissionDebrief : public Glacier::ZStandardWindow
    {
    public:
        explicit ZWindowOnlineMissionDebrief(Glacier::ZMenuElements* elements);

        // The PC allocation includes the natural alignment gap after the 0x15C base.
        uint64_t m_i64RatingLevelRating; // +0x160
        uint64_t m_i64RatingFrenzyKiller; // +0x168
        uint64_t m_i64RatingBloodMoney; // +0x170
    };
    RE_VERIFY_SIZE(ZWindowOnlineMissionDebrief, 0x178);
    RE_VERIFY_OFFSET(ZWindowOnlineMissionDebrief, m_i64RatingLevelRating, 0x160);
    RE_VERIFY_OFFSET(ZWindowOnlineMissionDebrief, m_i64RatingFrenzyKiller, 0x168);
    RE_VERIFY_OFFSET(ZWindowOnlineMissionDebrief, m_i64RatingBloodMoney, 0x170);
}
