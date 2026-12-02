#pragma once

#include <Glacier/GUI/XMLInterface/Windows/ZStandardWindow.h>

namespace Hitman
{
    class ZBriefingStandalone : public Glacier::ZStandardWindow
    {
    public:
        explicit ZBriefingStandalone(Glacier::ZMenuElements* elements);
        void OpenWindow(Glacier::ZResourceManager* resources, bool reset,
            Glacier::ZWINGROUP* parent, bool focus) override;
        void CloseWindow(Glacier::ZResourceManager* resources, bool reset) override;
        bool PopSubWindow() override;

        bool m_bBriefingStarted; // +0x15C
    };
    RE_VERIFY_OFFSET(ZBriefingStandalone, m_bBriefingStarted, 0x15C);
    RE_VERIFY_SIZE(ZBriefingStandalone, 0x160);
}
