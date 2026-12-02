#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    Glacier::zstring FormatMenuMoney(const Glacier::zstring& number, bool negative);

    class ZPostMissionTextBlock : public Glacier::ZTextBlock
    {
    public:
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void SetText() override;
        Glacier::zstring m_sID; // +0x80
    };
    RE_VERIFY_SIZE(ZPostMissionTextBlock, 0x8C);
    RE_VERIFY_OFFSET(ZPostMissionTextBlock, m_sID, 0x80);

    class ZMissionBreakDown : public Glacier::ZTextBlock
    {
    public:
        ZMissionBreakDown();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void SetText() override;
        bool m_bObjectiveCompleted; // +0x80
        Glacier::zstring m_sID; // +0x84
    };
    RE_VERIFY_SIZE(ZMissionBreakDown, 0x90);
    RE_VERIFY_OFFSET(ZMissionBreakDown, m_bObjectiveCompleted, 0x80);
    RE_VERIFY_OFFSET(ZMissionBreakDown, m_sID, 0x84);
}
