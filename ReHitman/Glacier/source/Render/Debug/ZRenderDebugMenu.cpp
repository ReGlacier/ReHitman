#include <Glacier/Render/Debug/ZRenderDebugMenu.h>
#include <Glacier/Render/Debug/Globals.h>
#include <Glacier/Render/Debug/ZDrawDebugText.h>
#include <Glacier/Render/Debug/ZDebugFrame.h>
#include <Glacier/Render/Debug/ZDrawDebugTimer.h>
#include <Glacier/Camera/ZBaseCamera.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/Render/ZDirect3DDevice.h>
#include <Glacier/Render/ZRenderX86.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>

#include <cstring>


namespace Glacier
{
    namespace
    {
        extern ZMenu RenderDebugMenu;
        extern ZMenuItem RenderDebugItems[9];
        constexpr const char* pTimerMode[6] {
            "Timers None", "Timers Normal", "Timers Events", "Timers Geoms", "Timers Single", "Timers Online",
        };
        constexpr const char* pPauseMode[2] { "Pause Off", "Pause On" };
        constexpr const char* pConCmd[2] { "ConCmd Off", "ConCmd On" };
        constexpr const char* pMipCoverage[2] { "Disp Mip Off", "Disp Mip On" };
        constexpr const char* pSInfoMode[2] { "Sound Info Off", "Sound Info On" };
        constexpr const char* pInfoMode[2] { "Info Off", "Info On" };
        constexpr const char* pCameraMode[2] { "Fixed Camera", "Free Camera" };
        constexpr const char* pDrawMode[4] { "Normal", "Texture", "Light", "Wire" };

        // Pause state toggled from the menu; EndEdit restores it after unfreezing
        // (PS2 g_bPauseEnabled).
        bool g_bPauseEnabled = false;

        void UpdateRenderMenuText()
        {
            RenderDebugItems[0].pText = pCameraMode[g_RenderDebugMenu.m_lCameraModeIndex % 2];
            RenderDebugItems[1].pText = pDrawMode[g_RenderDebugMenu.m_lDrawModeIndex % 4];
            RenderDebugItems[2].pText = pMipCoverage[g_dwMipFilter != 0];
            RenderDebugItems[3].pText = pInfoMode[g_bInfoDisplayEnabled];
            RenderDebugItems[4].pText = pSInfoMode[g_pEngineData && g_pEngineData->m_bSoundDisplay];
            RenderDebugItems[5].pText = pPauseMode[g_bPauseEnabled];
            RenderDebugItems[6].pText = pTimerMode[g_lTimerDisplayEnabled % 6];
            RenderDebugItems[7].pText = pConCmd[g_bConCmdDisplayEnabled];
        }
    }

    ZRenderDebugMenu::ZRenderDebugMenu()
        : m_lDrawModeIndex(0)
        , m_lCameraModeIndex(0)
        , m_lNumberItems(0)
        , m_bEditEnabled(false)
        , m_lSelectedMenuItem(0)
        , m_pCurrentMenu(nullptr)
        , m_LastMenu()
    {
    }

    ZRenderDebugMenu::~ZRenderDebugMenu() = default;

    // PS2 0x46819C: registers the menu in the debug text selector. The local
    // version also refreshes the item texts (the PS2 keeps them in static data).
    void ZRenderDebugMenu::Init()
    {
        m_lDrawModeIndex = 0;
        m_lCameraModeIndex = 0;
        m_lSelectedMenuItem = 0;
        m_pCurrentMenu = &RenderDebugMenu;
        UpdateRenderMenuText();
        CountMenuItems();

        if (g_pDrawDebugText)
            g_pDrawDebugText->AddMenu("Debug", EnableRenderDebugMenu, this);
    }

    // PS2 0x468210.
    void ZRenderDebugMenu::Update()
    {
        if (!m_bEditEnabled || !m_pCurrentMenu)
            return;

        // PS2 refreshes the item texts every frame inside the Toggle* callbacks;
        // refreshing here covers all of them in one place.
        UpdateRenderMenuText();

        // Hold-to-repeat: after 17 frames of a held Up/Down, step once every
        // third tick. The PS2 reads the high dword of the actual-time double
        // (g_pSysInterface+0x24) as the tick source.
        static uint32_t iHoldFrames = 0;

        if (DebugMenu::a_DDTUpHold.Digital() || DebugMenu::a_DDTDownHold.Digital())
            ++iHoldFrames;
        else
            iHoldFrames = 0;

        bool bRepeat = false;
        if (iHoldFrames >= 0x11)
        {
            uint32_t lTick = 0;
            std::memcpy(&lTick, reinterpret_cast<const char*>(&g_pSysInterface->m_fActualTime_) + sizeof(uint32_t), sizeof(lTick));
            bRepeat = (lTick % 3u) == 0;
        }

        if (DebugMenu::a_DDTExit.Digital() && LeaveMenu())
        {
            EndEdit();
        }
        else
        {
            if (DebugMenu::a_DDTLeft.Digital())
            {
                if (m_pCurrentMenu->pMoveLeftCallback)
                    m_pCurrentMenu->pMoveLeftCallback(reinterpret_cast<ZCurvesMenu*>(this), false);
            }
            else if (DebugMenu::a_DDTLeftHold.Digital() && m_pCurrentMenu->pMoveLeftCallback)
            {
                m_pCurrentMenu->pMoveLeftCallback(reinterpret_cast<ZCurvesMenu*>(this), true);
            }

            if (DebugMenu::a_DDTRight.Digital())
            {
                if (m_pCurrentMenu->pMoveRightCallback)
                    m_pCurrentMenu->pMoveRightCallback(reinterpret_cast<ZCurvesMenu*>(this), false);
            }
            else if (DebugMenu::a_DDTRightHold.Digital() && m_pCurrentMenu->pMoveRightCallback)
            {
                m_pCurrentMenu->pMoveRightCallback(reinterpret_cast<ZCurvesMenu*>(this), true);
            }

            if (DebugMenu::a_DDTUp.Digital() || (DebugMenu::a_DDTUpHold.Digital() && bRepeat))
            {
                --m_lSelectedMenuItem;
                ZASSERT(m_lNumberItems);
                m_lSelectedMenuItem %= m_lNumberItems;
            }

            if (DebugMenu::a_DDTDown.Digital() || (DebugMenu::a_DDTDownHold.Digital() && bRepeat))
            {
                ++m_lSelectedMenuItem;
                ZASSERT(m_lNumberItems);
                m_lSelectedMenuItem %= m_lNumberItems;
            }

            if (DebugMenu::a_DDTSelect.Digital())
            {
                if (m_pCurrentMenu->m_pItems[m_lSelectedMenuItem].pCallback)
                {
                    m_pCurrentMenu->m_pItems[m_lSelectedMenuItem].pCallback(this);
                }
            }

            // Draw
            ZDebugFrame* pFrame = g_pDrawDebugText->AddFrame();
            ZDebugFrame frame { pFrame };
            frame.SetSizeText(CalcMenuSizeX(), CalcMenuSizeY());
            frame.Fill(0x80802020u);
            frame.DrawFocus();

            for (uint32_t i = 0; i < m_lNumberItems; ++i)
            {
                if (m_lSelectedMenuItem == i)
                    frame.PlotInvers(0, i, m_pCurrentMenu->m_pItems[i].pText);
                else
                    frame.Plot(0, i, m_pCurrentMenu->m_pItems[i].pText);
            }
        }
    }

    // Xbox_KL1 0x822D04C0. Toggles between the fixed and the free camera and
    // applies the mode to the main camera's BaseCamera/HM3Camera event. The
    // retail PC build has no debug menu, so the camera side uses the PC
    // ZBaseCamera::SetFreeCam() API (0x592650).
    void ZRenderDebugMenu::ToggleCameraMode()
    {
        m_lCameraModeIndex = 1 - m_lCameraModeIndex;
        RenderDebugItems[0].pText = pCameraMode[m_lCameraModeIndex];

        ZPlayer* pPlayer = g_pGameData ? g_pGameData->GetPlayer(0) : nullptr;

        ZCAMERA* pCamera = nullptr;
        if (pPlayer)
        {
            pCamera = pPlayer->GetCamera();
        }
        else if (IView* pView = IDraw::Instance()->GetViewByIndex(0))
        {
            pCamera = pView->GetCamera(0);
        }

        if (!pCamera)
        {
            return;
        }

        ZEventBase* pEvent = pCamera->FindEvent("BaseCamera");
        if (!pEvent)
        {
            pEvent = pCamera->FindEvent("HM3Camera");
        }

        if (!pEvent)
        {
            return;
        }

        auto* pBaseCamera = static_cast<ZBaseCamera*>(pEvent);
        if (m_lCameraModeIndex)
        {
            if (pPlayer)
            {
                pPlayer->DisableControls();
            }

            pBaseCamera->SetFreeCam(true);
        }
        else
        {
            if (pPlayer)
            {
                pPlayer->EnableControls();
            }

            pBaseCamera->SetFreeCam(false);
        }
    }

    // Xbox_KL1 0x822CEE88. The 2-bit mode is applied as the camera DrawConForbid
    // bits, which the render entries already consume per frame:
    //   bit0 -> textures disabled (draw mask loses the texture bit),
    //   bit1 -> lights culled (GetVisibleVolumesIncludingBackdrop receives false),
    //   both -> m_lDrawMask == 0 -> D3DRS_FILLMODE == WIREFRAME.
    void ZRenderDebugMenu::ToggleDrawMode()
    {
        if (++m_lDrawModeIndex == 4)
            m_lDrawModeIndex = 0;

        static constexpr uint32_t lConForbid[4] = { 0u, 2u, 1u, 3u };

        for (auto* pRender = g_pSysInterface->WindowFirst; pRender; pRender = pRender->Nxt)
        {
            static_cast<ZRenderX86*>(pRender)->m_lDrawConForbidRender = lConForbid[m_lDrawModeIndex];
        }
    }

    void ZRenderDebugMenu::CountMenuItems()
    {
        m_lNumberItems = 0;
        while (m_pCurrentMenu && m_pCurrentMenu->m_pItems[m_lNumberItems].pText)
            ++m_lNumberItems;
    }

    // PS2 0x467F64/0x467E90: same shape as the ZSimpleDebugMenu versions.
    uint32_t ZRenderDebugMenu::CalcMenuSizeX()
    {
        uint32_t lWidth = 0;

        if (m_pCurrentMenu)
        {
            for (uint32_t i = 0; m_pCurrentMenu->m_pItems[i].pText; ++i)
            {
                lWidth = std::max<uint32_t>(lWidth, strlen(m_pCurrentMenu->m_pItems[i].pText));
            }
        }

        return lWidth;
    }

    uint32_t ZRenderDebugMenu::CalcMenuSizeY()
    {
        return m_lNumberItems;
    }

    // PS2 0x468074.
    void ZRenderDebugMenu::BeginEdit()
    {
        if (g_pDrawDebugText)
            g_pDrawDebugText->Lock();

        if (g_pEngineData)
            g_pEngineData->FreezeScene(true);

        m_bEditEnabled = true;
        m_pCurrentMenu = &RenderDebugMenu;
        m_lSelectedMenuItem = 0;
        CountMenuItems();
    }

    // PS2 0x468110: unfreeze and restore the pre-menu pause state.
    void ZRenderDebugMenu::EndEdit()
    {
        if (g_pDrawDebugText)
            g_pDrawDebugText->Unlock();

        if (g_pEngineData)
        {
            g_pEngineData->FreezeScene(false);
            g_pEngineData->PauseScene(g_bPauseEnabled);
        }

        m_bEditEnabled = false;
    }

    void ZRenderDebugMenu::EnterMenu(ZMenu* pMenu)
    {
        if (m_pCurrentMenu)
        {
            ZStoredMenu sMenu;
            sMenu.m_pMenu = m_pCurrentMenu;
            sMenu.m_lSelectedMenuItem = m_lSelectedMenuItem;
            m_LastMenu.Push(sMenu);
        }

        m_pCurrentMenu = pMenu;
        m_lSelectedMenuItem = 0;
        CountMenuItems();
    }

    // PS2 0x467F64.
    bool ZRenderDebugMenu::LeaveMenu()
    {
        if (m_pCurrentMenu && m_pCurrentMenu->pLeaveMenuCallback)
        {
            m_pCurrentMenu->pLeaveMenuCallback(reinterpret_cast<ZCurvesMenu*>(this));
        }

        if (Action::instance)
            Action::instance->RevertToDefault();

        if (m_LastMenu.Count())
        {
            ZStoredMenu sMenu = m_LastMenu.Pop();
            m_pCurrentMenu = sMenu.m_pMenu;
            m_lSelectedMenuItem = sMenu.m_lSelectedMenuItem;
            CountMenuItems();

            return false;
        }

        return true;
    }

    namespace
    {
        void ToggleCameraMode(void* ptr) { reinterpret_cast<ZRenderDebugMenu*>(ptr)->ToggleCameraMode(); }
        void ToggleDrawMode(void* ptr) { reinterpret_cast<ZRenderDebugMenu*>(ptr)->ToggleDrawMode(); }

        void ToggleMipCoverageMode(void* ptr)
        {
            (void)ptr;
            g_dwMipFilter = g_dwMipFilter ? 0u : 2u;

            // Apply to all samplers immediately (the texture pipeline only reads
            // g_dwMipFilter on state changes, not per frame).
            if (g_pd3dDevice)
            {
                for (DWORD i = 0; i < 8; ++i)
                    g_pd3dDevice->SetSamplerState(i, D3DSAMP_MIPFILTER,
                        g_dwMipFilter ? D3DTEXF_LINEAR : D3DTEXF_NONE);
            }
        }

        void ToggleInfoMode(void* ptr)
        {
            (void)ptr;
            g_bInfoDisplayEnabled = !g_bInfoDisplayEnabled;
        }

        void ToggleSInfoMode(void* ptr)
        {
            (void)ptr;
            if (g_pEngineData)
                g_pEngineData->m_bSoundDisplay = !g_pEngineData->m_bSoundDisplay;
        }

        void TogglePauseMode(void* ptr)
        {
            (void)ptr;
            g_bPauseEnabled = !g_bPauseEnabled;

            if (g_pEngineData)
                g_pEngineData->PauseScene(g_bPauseEnabled);
        }

        void ToggleTimerMode(void* ptr)
        {
            (void)ptr;
            ++g_lTimerDisplayEnabled;
            if (g_lTimerDisplayEnabled == 6)
                g_lTimerDisplayEnabled = 0;
            RenderDebugItems[6].pText = pTimerMode[g_lTimerDisplayEnabled];
        }

        void ToggleConCmdMode(void* ptr)
        {
            (void)ptr;
            g_bConCmdDisplayEnabled = !g_bConCmdDisplayEnabled;
        }

        ZMenuItem RenderDebugItems[9] {
            {
                .pText = nullptr,
                .pCallback = ToggleCameraMode,
            }, {
                .pText = nullptr,
                .pCallback = ToggleDrawMode,
            },
            {
                .pText = nullptr,
                .pCallback = ToggleMipCoverageMode,
            },
            {
                .pText = nullptr,
                .pCallback = ToggleInfoMode
            },
            {
                .pText = nullptr,
                .pCallback = ToggleSInfoMode
            },
            {
                .pText = nullptr,
                .pCallback = TogglePauseMode
            },
            {
                .pText = nullptr,
                .pCallback = ToggleTimerMode
            },
            {
                .pText = nullptr,
                .pCallback = ToggleConCmdMode
            },
            {
            }
        };

        ZMenu RenderDebugMenu
        {
            .pEnterMenuCallback = nullptr,
            .pLeaveMenuCallback = nullptr,
            .pMoveLeftCallback = nullptr,
            .pMoveRightCallback = nullptr,
            .m_pItems = RenderDebugItems,
            .m_lLastSelectedMenuItem = 0
        };
    }
    // ZRenderDebugMenu

    // PS2 0x467A4C.
    void EnableRenderDebugMenu(const void* pData, bool bFirst)
    {
        (void)pData;

        if (bFirst)
            g_RenderDebugMenu.BeginEdit();
        else
            g_RenderDebugMenu.Update();
    }
}
