#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Render/Debug/ZSimpleDebugMenu.h>
#include <cstdint>


namespace Glacier
{
    /**
     * @brief Rain rendering setup debug menu (PS2 zoldviewps2.cpp).
     *
     * Registered as "RainSetup" from ZRenderViewBase::Init -- the PC analog of
     * the PS2 registration site ZOldViewPS2::Init (0x43AF20), which passed the
     * view as the callback data. The PC view has no rain fields, so the menu
     * tunes the standalone SRainSetupData block instead (PS2 kept the values
     * inside the view object).
     */
    class ZRainSetupMenu : public ZSimpleDebugMenu
    {
    public:
        // types
        struct SRainSetupData
        {
            // members
            float m_fValues[12]; // PS2: view +0x100..+0x12C (see GetValue)
            bool m_bViewAlpha;   // PS2: view +0x8D80
        };

        // constants
        static constexpr int32_t VALUE_COUNT = 12;

        // vtbl
        void BeginEdit() override;
        void EndEdit() override;

        // methods
        ZRainSetupMenu();
        float* GetValue(int32_t lIndex);
        void ToggleView();
        void SetValues();
        void MoveLeft(bool bRepeat);
        void MoveRight(bool bRepeat);

        // members
        void* m_pRainSetup; // +0x118 (rain-setup data block; PS2: the owning ZOldViewPS2 view)
    };
    RE_VERIFY_SIZE(ZRainSetupMenu, 0x11C);

    // Menu-table callbacks (PS2 zoldviewps2.cpp free functions).
    void ToggleViewAlpha(ZSimpleDebugMenu* pMenu);
    void RainMoveLeft(ZSimpleDebugMenu* pMenu, bool bRepeat);
    void RainMoveRight(ZSimpleDebugMenu* pMenu, bool bRepeat);
    void EnableRainSetupMenu(const void* pData, bool bActive);

    extern ZRainSetupMenu g_RainSetupMenu;

    // PC stand-in storage tuned by the menu; on PS2 the values live inside the
    // owning view, which has no PC equivalent yet.
    // TODO: Finish me after the PC rain params home is reversed.
    extern ZRainSetupMenu::SRainSetupData g_RainSetupData;
}
