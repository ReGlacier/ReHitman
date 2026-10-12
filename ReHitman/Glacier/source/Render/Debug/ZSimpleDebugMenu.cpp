#include <Glacier/Render/Debug/ZSimpleDebugMenu.h>
#include <Glacier/Render/Debug/ZDrawDebugText.h>
#include <Glacier/Render/Debug/Globals.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>


namespace Glacier
{
    namespace
    {
        bool MoveDoWait(bool bRepeat)
        {
            static TIMETYPE fWaitTime {};

            if (!bRepeat)
            {
                fWaitTime = g_pSysInterface->ActualFrameTime();
                return false;
            }

            auto dt = fWaitTime - g_pSysInterface->ActualFrameTime();
            return static_cast<float>(dt) < 0.0f;
        }
    }

    ZSimpleDebugMenu::ZSimpleDebugMenu()
    {
        // Do nothing
    }

    void ZSimpleDebugMenu::CountMenuItems()
    {
        uint32_t lItemsNr = 0;

        if (m_pCurrentMenu)
        {
            while (m_pCurrentMenu->pItems[lItemsNr].pText)
            {
                ++lItemsNr;
            }
        }

        m_iNumberItems = lItemsNr;
    }

    // PS2 0x46BEA4: longest item text, no off-by-one (the local version used to
    // read past item 0 and called strlen on the terminator).
    uint32_t ZSimpleDebugMenu::CalcMenuSizeX() const
    {
        uint32_t lWidth = 0;

        if (m_pCurrentMenu)
        {
            for (uint32_t i = 0; m_pCurrentMenu->pItems[i].pText; ++i)
            {
                lWidth = std::max<uint32_t>(lWidth, strlen(m_pCurrentMenu->pItems[i].pText));
            }
        }

        return lWidth;
    }

    uint32_t ZSimpleDebugMenu::CalcMenuSizeY() const
    {
        return m_iNumberItems;
    }

    bool ZSimpleDebugMenu::KeyRepeatWait(bool bRepeat)
    {
        return MoveDoWait(bRepeat);
    }

    void ZSimpleDebugMenu::Init()
    {
        // Do nothing
    }

    // PS2 0x46B838. Left/Right and Up/Down are independent checks (not an
    // else-if chain), taps pass `false` and holds pass `true` to the move
    // callbacks, and the hold variants cover the missing DDTLeftHold.
    void ZSimpleDebugMenu::Update()
    {
        if (!m_bEditEnabled)
            return;

        if (DebugMenu::a_DDTExit.Digital() && LeaveMenu())
        {
            EndEdit();
        }
        else
        {
            if (DebugMenu::a_DDTLeft.Digital())
            {
                if (m_pCurrentMenu->pMoveLeftCallback)
                    m_pCurrentMenu->pMoveLeftCallback(this, false);
            }
            else if (DebugMenu::a_DDTLeftHold.Digital() && m_pCurrentMenu->pMoveLeftCallback)
            {
                m_pCurrentMenu->pMoveLeftCallback(this, true);
            }

            if (DebugMenu::a_DDTRight.Digital())
            {
                if (m_pCurrentMenu->pMoveRightCallback)
                    m_pCurrentMenu->pMoveRightCallback(this, false);
            }
            else if (DebugMenu::a_DDTRightHold.Digital() && m_pCurrentMenu->pMoveRightCallback)
            {
                m_pCurrentMenu->pMoveRightCallback(this, true);
            }

            if (DebugMenu::a_DDTUp.Digital())
            {
                --m_lSelectedMenuItem;
                ZASSERT(m_iNumberItems);
                m_lSelectedMenuItem %= m_iNumberItems;
            }

            if (DebugMenu::a_DDTDown.Digital())
            {
                ++m_lSelectedMenuItem;
                ZASSERT(m_iNumberItems);
                m_lSelectedMenuItem %= m_iNumberItems;
            }

            if (DebugMenu::a_DDTSelect.Digital())
            {
                if (m_pCurrentMenu->pItems[m_lSelectedMenuItem].pCallback)
                {
                    m_pCurrentMenu->pItems[m_lSelectedMenuItem].pCallback(this);
                }
            }

            Draw();
        }
    }

    void ZSimpleDebugMenu::BeginEdit()
    {
        g_pDrawDebugText->Lock();
        g_pEngineData->FreezeScene(true);
        m_bEditEnabled = true;
        m_lSelectedMenuItem = 0;
        CountMenuItems();
    }

    void ZSimpleDebugMenu::EndEdit()
    {
        g_pDrawDebugText->Unlock();
        g_pEngineData->FreezeScene(false);
        m_bEditEnabled = false;
    }

    bool ZSimpleDebugMenu::LeaveMenu()
    {
        if (m_pCurrentMenu->pLeaveMenuCallback)
        {
            m_pCurrentMenu->pLeaveMenuCallback(this);
        }

        if (m_LastMenu.Count())
        {
            auto res = m_LastMenu.Pop();
            m_pCurrentMenu = res.m_pMenu;
            m_lSelectedMenuItem = res.m_lSelectedMenuItem;
            CountMenuItems();

            return false;
        }

        return true;
    }

    void ZSimpleDebugMenu::EnterMenu(ZSimpleMenu* pMenu)
    {
        if (m_pCurrentMenu)
        {
            ZStoredSimpleMenu sMenu;
            sMenu.m_pMenu = m_pCurrentMenu;
            sMenu.m_lSelectedMenuItem = m_lSelectedMenuItem;
            m_LastMenu.Push(sMenu);
        }

        m_pCurrentMenu = pMenu;
        m_lSelectedMenuItem = 0;
        CountMenuItems();

        if (m_pCurrentMenu->pEnterMenuCallback)
        {
            m_pCurrentMenu->pEnterMenuCallback(this);
        }
    }

    void ZSimpleDebugMenu::DrawAlways()
    {
        // Do nothing
    }

    void ZSimpleDebugMenu::Draw()
    {
        auto* pFrame = g_pDrawDebugText->AddFrame();

        ZDebugFrame sFrame { pFrame };
        const auto lWidth = CalcMenuSizeX();
        const auto lHeight = CalcMenuSizeY();

        sFrame.SetSizeText(lWidth, lHeight);
        sFrame.Fill(0x80802020u);
        sFrame.DrawFocus();

        for (int i = 0; i < m_iNumberItems; ++i)
        {
            if (m_lSelectedMenuItem == i)
            {
                sFrame.PlotInvers(0, i, m_pCurrentMenu->pItems[i].pText);
            }
            else
            {
                sFrame.Plot(0, i, m_pCurrentMenu->pItems[i].pText);
            }
        }
    }
}
