#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/GUI/ZWINDOW.h>
#include <Glacier/GUI/CWinEvent.h>

namespace Hitman
{
    class CMenuWindow : public Glacier::CWinEvent<Glacier::ZWINDOW>
    {
    public:
        void Init() override;
        void FrameUpdate() override;
        bool OnKeyDown(uint32_t key) override;
        bool OnWindowOpen(uint32_t window, bool push) override;
        bool OnWindowClose(uint32_t window, bool pop) override;

        void SetVisibility(float visibility, Glacier::ZGROUP* group = nullptr);

        // data
        Glacier::ZREF m_rFadeDown;
        float m_fOtherVis;
        float m_fVisibility;
        float m_fPushTime;
        bool m_bDeactivateFrmupdWhenFaded;
    };
    RE_VERIFY_SIZE(CMenuWindow, 0x44);
    RE_VERIFY_OFFSET(CMenuWindow, m_rFadeDown, 0x30);
    RE_VERIFY_OFFSET(CMenuWindow, m_fOtherVis, 0x34);
    RE_VERIFY_OFFSET(CMenuWindow, m_fVisibility, 0x38);
    RE_VERIFY_OFFSET(CMenuWindow, m_fPushTime, 0x3C);
    RE_VERIFY_OFFSET(CMenuWindow, m_bDeactivateFrmupdWhenFaded, 0x40);
}
