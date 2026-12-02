#pragma once

#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Render/Debug/Fwd.h>
#include <Glacier/Render/Debug/ZRenderDebugMenu.h>
#include <Glacier/Debug/ZDebugInt.h>
#include <cstdint>


namespace Glacier
{
#pragma region " --- DEBUG GLOBALS --- "
    extern ZDrawDebugText* g_pDrawDebugText;
    extern ZDrawDebugTimer* g_pDrawDebugTimer;
    extern ZDrawDebugConCmd* g_pDrawDebugConCmd;
    extern ZRenderDebugMenu g_RenderDebugMenu;
    extern bool g_bInfoDisplayEnabled;
    extern bool g_bConCmdDisplayEnabled;

    // Debug-text menu action handles (PS2 zdrawdebugtext.cpp / zdrawdebug.cpp).
    // Shared by ZSimpleDebugMenu, ZRenderDebugMenu and the ZDrawDebugText selector.
    namespace DebugMenu
    {
        extern Action::ZHandle a_DDTEnableMenu;
        extern Action::ZHandle a_DDTConsoleCommandMenu;
        extern Action::ZHandle a_DDTExit;
        extern Action::ZHandle a_DDTUp;
        extern Action::ZHandle a_DDTDown;
        extern Action::ZHandle a_DDTUpHold;
        extern Action::ZHandle a_DDTDownHold;
        extern Action::ZHandle a_DDTLeft;
        extern Action::ZHandle a_DDTRight;
        extern Action::ZHandle a_DDTLeftHold;
        extern Action::ZHandle a_DDTRightHold;
        extern Action::ZHandle a_DDTSelect;
        extern Action::ZHandle a_DDTHideMenu;
    }

    // Show/timer debug variables (Xbox_KL1 zdrawdebugtimer.cpp / zdrawdebugtext.cpp).
    extern uint32_t g_lTimerDisplayEnabled;
    extern ZDebugInt g_lShowFrameRate;
    extern ZDebugInt g_lShowDebug;
    extern ZDebugInt g_lShowDebugText;
#pragma endregion
}
