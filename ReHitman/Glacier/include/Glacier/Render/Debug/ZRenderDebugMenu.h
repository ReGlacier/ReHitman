#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Debug/ZCurvesMenu.h>
#include <Glacier/ZSTL/ZStackArray.h>


namespace Glacier
{    
    class ZRenderDebugMenu
    {
    public:
        // methods
        ZRenderDebugMenu();
        ~ZRenderDebugMenu();
        void Init();
        void Update();
        void ToggleCameraMode();
        void ToggleDrawMode();
        void CountMenuItems();
        uint32_t CalcMenuSizeX();
        uint32_t CalcMenuSizeY();
        void BeginEdit();
        void EndEdit();
        void EnterMenu(ZMenu* pMenu);
        bool LeaveMenu();

        // members
        uint32_t m_lDrawModeIndex;
        uint32_t m_lCameraModeIndex;
        uint32_t m_lNumberItems;
        bool m_bEditEnabled;
        RE_ADD_PADDING(3);
        uint32_t m_lSelectedMenuItem;
        ZMenu* m_pCurrentMenu;
        ZSafeStackArray<32, ZStoredMenu> m_LastMenu;
    };

    // Xbox_KL1 0x822D2900 - debug menu callback bound through ZDrawDebugText::AddMenu.
    void EnableRenderDebugMenu(const void* pData, bool bFirst);
}