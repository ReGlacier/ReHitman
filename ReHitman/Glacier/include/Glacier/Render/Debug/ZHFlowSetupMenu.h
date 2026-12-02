#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Render/Debug/ZSimpleDebugMenu.h>
#include <cstdint>


namespace Glacier
{
    /**
     * @brief Crowd (ZHFlow) debug-draw toggles menu (PS2
     * hitman3/background/humanflow.cpp).
     *
     * Registered as "Crowd" by ZHFlow::ClassInit2 (PS2 0x48FD58, first crowd
     * instance only). The toggles are plain bytes consumed by the ZHFlow draw
     * paths (not reversed yet).
     */
    class ZHFlowSetupMenu : public ZSimpleDebugMenu
    {
    public:
        // constants
        static constexpr uint32_t SETTING_COUNT = 10;

        // vtbl
        void BeginEdit() override;
        void EndEdit() override;

        // methods
        ZHFlowSetupMenu();
        uint8_t* GetValue(uint32_t lIndex);
        void SetValues();
        void MoveLeft(bool bRepeat);
        void MoveRight(bool bRepeat);
    };
    RE_VERIFY_SIZE(ZHFlowSetupMenu, 0x118);

    // Menu-table callbacks (PS2 humanflow.cpp free functions).
    void HFlowMoveLeft(ZSimpleDebugMenu* pMenu, bool bRepeat);
    void HFlowMoveRight(ZSimpleDebugMenu* pMenu, bool bRepeat);
    void EnableHFlowSetupMenu(const void* pData, bool bActive);

    extern ZHFlowSetupMenu g_HFlowSetupMenu;

    // Crowd debug settings (PS2 g_ZHFlowDisplaySettings 0x937850, 12-byte
    // symbol with only the first 10 slots menu-toggled), consumed by the
    // ZHFlow draw code.
    // TODO: Finish me after ZHFlow reversed.
    extern uint8_t g_ZHFlowDisplaySettings[ZHFlowSetupMenu::SETTING_COUNT];
}
