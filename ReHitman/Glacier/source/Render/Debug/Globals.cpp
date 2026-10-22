#include <Glacier/Render/Debug/Globals.h>
#include <Glacier/Render/Debug/ZDrawDebugText.h>


namespace Glacier
{
#pragma region " --- DEBUG GLOBALS --- "
    ZDrawDebugText* g_pDrawDebugText = nullptr;
    namespace
    {
        ZDrawDebugText g_DrawDebugText;
    }
    ZDrawDebugTimer* g_pDrawDebugTimer = nullptr;
    ZDrawDebugConCmd* g_pDrawDebugConCmd = nullptr;
    ZRenderDebugMenu g_RenderDebugMenu {};
    bool g_bInfoDisplayEnabled = false;
    bool g_bConCmdDisplayEnabled = false;

    // Xbox_KL1 0x8301AE28 - plain uint driven by the Show command and the "show_timer" option.
    uint32_t g_lTimerDisplayEnabled = 0;

    // Xbox_KL1 g_lShowFrameRate / g_lShowDebug (ZDebugInt, registered as console variables).
    ZDebugInt g_lShowFrameRate { "show_framerate", "Shows the frame rate graph", 1, 0, 1, 1, "Render/" };
    ZDebugInt g_lShowDebug { "show_debug", "Toggles 'all' the show_debug* vars", 1, -1000000, 1000000, 1, nullptr };
    ZDebugInt g_lShowDebugText { "show_debug_text", "Toggle drawing of the debug text layer", 1, 0, 1, 1, "Render/" };

    // Debug-text menu action handles (PS2 zdrawdebugtext.cpp / zdrawdebug.cpp).
    namespace DebugMenu
    {
        Action::ZHandle a_DDTEnableMenu { "DDTEnableMenu" };
        Action::ZHandle a_DDTConsoleCommandMenu { "DDTConsoleCommandMenu" };
        Action::ZHandle a_DDTExit { "DDTExit" };
        Action::ZHandle a_DDTUp { "DDTUp" };
        Action::ZHandle a_DDTDown { "DDTDown" };
        Action::ZHandle a_DDTUpHold { "DDTUpHold" };
        Action::ZHandle a_DDTDownHold { "DDTDownHold" };
        Action::ZHandle a_DDTLeft { "DDTLeft" };
        Action::ZHandle a_DDTRight { "DDTRight" };
        Action::ZHandle a_DDTLeftHold { "DDTLeftHold" };
        Action::ZHandle a_DDTRightHold { "DDTRightHold" };
        Action::ZHandle a_DDTSelect { "DDTSelect" };
        Action::ZHandle a_DDTHideMenu { "DDTHideMenu" };
    }

    namespace
    {
        // Debug-text menu binds, ported from the PS2 build (the PC exe ships no
        // DrawDebugText binds) and remapped to the keyboard: F2 opens the menu
        // selector, arrows navigate (tap = single step, hold = repeat),
        // Enter selects, Esc exits.
        Action::ZStaticBinds s_DebugMenuBinds(
            "DebugAlways={DrawDebugText={"
            "DDTEnableMenu= tap(kb,f2);"
            "DDTConsoleCommandMenu= tap(kb,f3);"
            "DDTUp= tap(kb,up);DDTDown= tap(kb,down);DDTLeft= tap(kb,left);DDTRight= tap(kb,right);"
            "DDTUpHold= hold(kb,up);DDTDownHold= hold(kb,down);DDTLeftHold= hold(kb,left);DDTRightHold= hold(kb,right);"
            "DDTSelect= release(kb,return);DDTExit= release(kb,escape);DDTHideMenu= hold(kb,x);"
            "};};");
    }
#pragma endregion
}
