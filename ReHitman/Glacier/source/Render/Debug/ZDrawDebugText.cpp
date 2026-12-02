#include <Glacier/Render/Debug/ZDrawDebugRender.h>
#include <Glacier/Render/Debug/ZDrawDebugText.h>
#include <Glacier/Render/Debug/ZDrawDebugTimer.h>
#include <Glacier/Render/Debug/ZDrawDebugTextLayer.h>
#include <Glacier/Render/Debug/ZLocationMenu.h>
#include <Glacier/Render/Debug/Globals.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>

#include <cstring>


namespace Glacier
{
    ZDrawDebugText::ZMenu::ZMenu()
    {
        m_pName = nullptr;
        m_CallBack = nullptr;
        m_pData = nullptr;
        m_pMenu = nullptr;
    }

    ZDrawDebugText::ZMenu::ZMenu(const ZMenu& copy)
    {
        m_pName = copy.m_pName;
        m_CallBack = copy.m_CallBack;
        m_pData = copy.m_pData;
        m_pMenu = copy.m_pMenu;
    }

    ZDrawDebugText::ZMenu& ZDrawDebugText::ZMenu::operator=(const ZDrawDebugText::ZMenu& rhs)
    {
        m_pName = rhs.m_pName;
        m_CallBack = rhs.m_CallBack;
        m_pData = rhs.m_pData;
        m_pMenu = rhs.m_pMenu;
        return *this;
    }

    ZDrawDebugText::ZDrawDebugText()
        : ZDebugFrame(nullptr)
        , m_Menus()
        , m_bInitialized(false)
        , m_bSelectorMenu(false)
        , m_bLocked(false)
        , m_lSelectedIndex(0)
        , m_pActiveMenu(nullptr)
        , m_pRender(nullptr)
    {
        m_Menus.Clear();
        g_pDrawDebugText = this;
    }

    void ZDrawDebugText::Update(ZDrawDebugRender* pRender)
    {
        if (g_pDrawDebugText != this)
            return;

        m_pRender = pRender;
        if (!m_pRender)
            return;

        m_pRender->Begin(nullptr, nullptr);
        m_pRender->xReset();
        Update();
        m_pRender->End();
        m_pRender = nullptr;
    }

    void ZDrawDebugText::TextPlot(uint32_t x, uint32_t y, const char* pText, uint32_t dwTextColor)
    {
        DrawText(x, y, pText, dwTextColor);
    }

    void ZDrawDebugText::TextPlotInvers(uint32_t x, uint32_t y, const char* pText, uint32_t dwTextColor, uint32_t dwBgColor)
    {
        const auto lLen = strlen(pText);

        DrawRect(x, y, 9 * lLen, 15, dwBgColor);
        DrawText(x, y, pText, dwTextColor);
    }

    void ZDrawDebugText::AddMenu(const char* pName, void(*CallBack)(const void*, bool), const void* pData)
    {
        for (int i = 0; i < m_Menus.Count(); ++i)
        {
            auto* ptr = m_Menus.Get(i);

            if (!strcasecmp(ptr->m_pName, pName))
            {
                ptr->m_pMenu = nullptr;
                ptr->m_CallBack = CallBack;
                ptr->m_pData = pData;
                return;
            }
        }

        ZDrawDebugText::ZMenu sNewMenu {};
        sNewMenu.m_CallBack = CallBack;
        sNewMenu.m_pName = pName;
        sNewMenu.m_pData = pData;
        sNewMenu.m_pMenu = nullptr;
        m_Menus.Add(&sNewMenu);
    }

    void ZDrawDebugText::AddMenu(const char* pName, ZSimpleDebugMenu* pSimpleMenu)
    {
        for (int i = 0; i < m_Menus.Count(); ++i)
        {
            auto* ptr = m_Menus.Get(i);

            if (!strcasecmp(ptr->m_pName, pName))
            {
                ptr->m_pMenu = pSimpleMenu;
                ptr->m_CallBack = nullptr;
                ptr->m_pData = nullptr;
                return;
            }
        }

        ZDrawDebugText::ZMenu sNewMenu {};
        sNewMenu.m_pName = pName;
        sNewMenu.m_pMenu = pSimpleMenu;
        m_Menus.Add(&sNewMenu);
    }

    void ZDrawDebugText::Init()
    {
        if (m_bInitialized)
            return;

        m_bInitialized = true;
        m_pActiveMenu = nullptr;
        m_bSelectorMenu = false;
        m_bLocked = false;

        ZDrawDebugRegion::Set(0, 0, g_pSysInterface->m_lResolution[0], g_pSysInterface->m_lResolution[1]);
        g_RenderDebugMenu.Init();

        // PS2 0x468830: the location menu registers its "Location" entry here.
        // The console-command menu init follows on PS2; that menu stays
        // unported, the g_pDrawDebugConCmd pointer remains null.
        if (g_pLocationMenu)
            g_pLocationMenu->Init();
    }

    void ZDrawDebugText::End()
    {
        // Do nothing
    }

    // PS2 0x469158. Drives the menu selector (DDTEnableMenu) and the active
    // menu lifecycle. The console-command menu leg (g_pDrawDebugConCmd) is not
    // ported — the pointer stays null on PC and the calls are guarded.
    void ZDrawDebugText::Update()
    {
        DrawInfo();

        // Sound Info menu item: draw the 3D sound sources into the world pass.
        if (g_pEngineData && g_pEngineData->m_bSoundDisplay && m_pRender)
        {
            if (auto* pSoundDll = static_cast<ZDllSound*>(g_pSysInterface->GetSoundDll()))
                pSoundDll->DrawSources(m_pRender);
        }

        ZDrawDebugTextLayer::Instance().DrawFullScreen(m_pRender);

        for (int i = 0; i < m_Menus.Count(); ++i)
        {
            if (auto* pMenu = m_Menus.Get(i); pMenu && pMenu->m_pMenu)
            {
                pMenu->m_pMenu->DrawAlways();
            }
        }

        if (g_pDrawDebugTimer)
            g_pDrawDebugTimer->DrawAlways();

        if (m_pActiveMenu)
        {
            if (m_pActiveMenu->m_CallBack)
                m_pActiveMenu->m_CallBack(m_pActiveMenu->m_pData, false);

            if (m_pActiveMenu->m_pMenu)
                m_pActiveMenu->m_pMenu->Update();

            if (!m_bLocked)
                m_pActiveMenu = nullptr;
        }
        else if (!m_bLocked)
        {
            if (DebugMenu::a_DDTConsoleCommandMenu.Digital())
                g_bConCmdDisplayEnabled = !g_bConCmdDisplayEnabled;

            if (DebugMenu::a_DDTEnableMenu.Digital())
            {
                m_bSelectorMenu = !m_bSelectorMenu;

                if (g_pEngineData)
                    g_pEngineData->FreezeScene(m_bSelectorMenu);

                if (m_bSelectorMenu)
                    m_lSelectedIndex = 0;
            }

            if (m_bSelectorMenu)
            {
                if (DebugMenu::a_DDTExit.Digital())
                {
                    m_bSelectorMenu = false;

                    if (g_pEngineData)
                        g_pEngineData->FreezeScene(false);
                }
                else if (DebugMenu::a_DDTSelect.Digital())
                {
                    ZMenu* pMenu = m_Menus.Get(m_lSelectedIndex);

                    m_bSelectorMenu = false;

                    if (g_pEngineData)
                        g_pEngineData->FreezeScene(false);

                    if (pMenu)
                    {
                        if (pMenu->m_CallBack)
                        {
                            pMenu->m_CallBack(pMenu->m_pData, true);
                            m_pActiveMenu = pMenu;
                        }

                        if (pMenu->m_pMenu)
                        {
                            pMenu->m_pMenu->BeginEdit();
                            m_pActiveMenu = pMenu;
                        }
                    }
                }
                else
                {
                    ZDebugFrame* pFrame = AddFrame();
                    ZDebugFrame frame { pFrame };

                    frame.SetSizeText(16, m_Menus.Count());
                    frame.Fill(0x80802020u);
                    frame.DrawFocus();

                    char szName[16];
                    for (int j = 0; j < m_Menus.Count(); ++j)
                    {
                        std::memset(szName, ' ', sizeof(szName) - 1);
                        szName[sizeof(szName) - 1] = '\0';

                        if (const ZMenu* pMenu = m_Menus.Get(j); pMenu && pMenu->m_pName)
                            std::strncpy(szName, pMenu->m_pName, sizeof(szName) - 1);

                        if (m_lSelectedIndex == j)
                            frame.PlotInvers(0, j, "%s", szName);
                        else
                            frame.Plot(0, j, "%s", szName);
                    }

                    const int lCount = m_Menus.Count();
                    if (lCount)
                    {
                        if (DebugMenu::a_DDTDown.Digital())
                            m_lSelectedIndex = (m_lSelectedIndex + 1) % lCount;

                        if (DebugMenu::a_DDTUp.Digital())
                            m_lSelectedIndex = (m_lSelectedIndex + lCount - 1) % lCount;
                    }
                }
            }
        }
    }

    void ZDrawDebugText::Lock()
    {
        m_bLocked = true;
    }

    void ZDrawDebugText::Unlock()
    {
        m_bLocked = false;
    }

    // The ported DDT binds share the arrow keys with the freecam (MoveX/MoveY);
    // while the selector or a menu editor is up, the menu UI owns the input.
    // The originals never overlapped: the PS2 debug build shipped the DDT
    // keyboard binds without a freecam, the PC original the freecam without
    // DDT binds.
    bool ZDrawDebugText::IsMenuActive() const
    {
        return m_bSelectorMenu || m_bLocked;
    }

    void ZDrawDebugText::DrawInfo()
    {
        if (!g_bInfoDisplayEnabled)
            return;

        // Xbox_KL1 0x822D1760: the info panel is drawn into a CHILD frame —
        // SetPosSizeText/Fill/DrawFocus on the root region would mutate it with
        // an accumulating offset every frame (the menu flies off-screen).
        ZDebugFrame* pFrame = AddFrame();
        ZDebugFrame sFrame { pFrame };

        sFrame.SetPosSizeText(10, 4, 42, 8);
        sFrame.Fill(0x80202080u);
        sFrame.DrawFocus();

        ZRender* pRender = g_pSysInterface->WindowFirst;

        if (!pRender || !g_pSysInterface)
            return;

        sFrame.Plot(0, 0, "FPS: %d  Frame: %.2f ms", pRender->m_FPS,
            g_pSysInterface->DeltaFrameTime * 1000.0f);
        sFrame.Plot(0, 1, "Triangles: %u  Primitives: %u", pRender->m_lTriangleCount,
            pRender->m_lPrimitiveCount);
        sFrame.Plot(0, 2, "Textures: %u  Bones: %u", pRender->m_lTextureCount,
            pRender->m_lBoneCount);
        sFrame.Plot(0, 3, "Sprites: %u  SubPrims: %u", pRender->m_lSpriteCount,
            pRender->m_lSubPrimitiveCount);
        sFrame.Plot(0, 4, "Tex memory: %u  Draw mode: %u", pRender->m_lTextureSize,
            g_RenderDebugMenu.m_lDrawModeIndex);
        sFrame.Plot(0, 5, "Camera mode: %u  Timer: %u", g_RenderDebugMenu.m_lCameraModeIndex,
            g_pDrawDebugTimer ? g_pDrawDebugTimer->m_lTimerType : TIMER_NONE);
    }

    // Xbox_KL1 0x822D0AB0: glyph cells are 9x14 (matching the 9/15 text grid used
    // by SetSizeText/Plot), y is flipped into the world space, and the full
    // xDrawText overload is used with the per-char scale — NOT the 6x8 overload.
    // The -13 is the glyph pixel height (8x13 font in a 9x14 cell): the quad is
    // drawn UPWARD from the baseline so the text lands inside the 15px row plate.
    void ZDrawDebugText::DrawText(uint32_t x, uint32_t y, const char* pszText, uint32_t lColor)
    {
        ZASSERT(m_pRender);

        float mText[12];
        mreset(mText);

        const int lPosY = static_cast<int>(m_pRender->Viewport().h) - static_cast<int>(y) - 13;
        const ZVector3 position { static_cast<float>(x) - 0.5f, static_cast<float>(lPosY) - 0.5f, 0.0f };
        const float sScale[3] = { 9.0f, 14.0f, 0.0f };

        m_pRender->xDrawText(mText, position.Get(), sScale, pszText, strlen(pszText), lColor, 0);
    }

    // Xbox_KL1 0x822CF2B8: y is flipped (y' = h - lPosY) and the rect spans
    // [y' - lSizeY, y'] in world space, matching the flipped DrawText.
    void ZDrawDebugText::DrawRect(uint32_t lPosX, int lPosY, int lSizeX, int lSizeY, uint32_t lColor)
    {
        ZASSERT(m_pRender);

        const int lY = static_cast<int>(m_pRender->Viewport().h) - lPosY;

        m_pRender->xSetTexture(0u);
        m_pRender->xSetDrawMode(0x60001u);
        m_pRender->xColor(lColor);
        m_pRender->xBegin(ZDrawDebugRender::PRIMTYPE::PT_TRIANGLES);
        m_pRender->xVertex2(static_cast<float>(lPosX), static_cast<float>(lY));
        m_pRender->xVertex2(static_cast<float>(lPosX + lSizeX), static_cast<float>(lY - lSizeY));
        m_pRender->xVertex2(static_cast<float>(lPosX + lSizeX), static_cast<float>(lY));
        m_pRender->xVertex2(static_cast<float>(lPosX), static_cast<float>(lY));
        m_pRender->xVertex2(static_cast<float>(lPosX), static_cast<float>(lY - lSizeY));
        m_pRender->xVertex2(static_cast<float>(lPosX + lSizeX), static_cast<float>(lY - lSizeY));
        m_pRender->xEnd();
    }

    void ZDrawDebugText::DrawLine(float fStartX, float fStartY, float fEndX, float fEndY, uint32_t lColor)
    {
        ZASSERT(m_pRender);

        m_pRender->xSetTexture(0u);
        m_pRender->xSetDrawMode(0x60001u);
        m_pRender->xColor(lColor);
        m_pRender->xBegin(ZDrawDebugRender::PRIMTYPE::PT_LINES);
        m_pRender->xVertex2(fStartX, fStartY);
        m_pRender->xVertex2(fEndX, fEndY);
        m_pRender->xEnd();
    }
}
