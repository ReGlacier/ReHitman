#include <Glacier/Render/Debug/ZDrawDebugTextLayer.h>
#include <Glacier/Render/Debug/ZDrawDebugRender.h>
#include <Glacier/Render/Debug/Globals.h>

#include <Glacier/Debug/console.h>

#include <Glacier/System/ZSysInterface.h>
#include <BuildInfo.h>
#include <Glacier/ZUniMemory.h>

#include <cstdio>
#include <cstring>


namespace Glacier
{
    namespace
    {
        const char* g_pszBuildId = BuildInfo::g_psBuildTag;

        struct SHelpEntry
        {
            uint32_t lColor;
            uint32_t lStartX;
            uint32_t lStartY;
            const char* pText;
        };

        const SHelpEntry HelpDataList[] =
        {
            { 0xFFFFFFFFu, 1,  1,  "Enter       - execute command" },
            { 0xFFFFFFFFu, 1,  2,  "Esc         - hide console" },
            { 0xFFFFFFFFu, 1,  3,  "Up/Down     - scroll history" },
            { 0xFFFFFFFFu, 1,  4,  "Tab         - complete / list commands" },
            { 0xFFFFFFFFu, 1,  5,  "Home/End    - first/last history entry" },
            { 0xFFFFFFFFu, 1,  6,  "Backspace   - delete previous character" },
            { 0xFFFFFFFFu, 1,  7,  "Left/Right  - move cursor" },
            { 0xFFFFFFFFu, 1,  8,  "h           - toggle this help panel" },
        };
    }

    ZDrawDebugTextLayer::ZDrawDebugTextLayer()
    {
        m_pszTextBuffer = nullptr;
        m_lSizeX = 1;
        m_lSizeY = 1;
        m_lMarginX = 0;
        m_lMarginY = 0;
        m_lTextColor = 0xFFFFFFFFu;
        m_bDisplayHelp = false;
    }

    ZDrawDebugTextLayer::~ZDrawDebugTextLayer()
    {
        if (m_pszTextBuffer)
            ZUniMemory::DeleteArray(m_pszTextBuffer, m_lSizeX * m_lSizeY);
    }

    void ZDrawDebugTextLayer::FrameUpdate(float)
    {
        // Do nothing
    }

    ZDrawDebugTextLayer& ZDrawDebugTextLayer::Instance()
    {
        static ZDrawDebugTextLayer layer;
        return layer;
    }

    void ZDrawDebugTextLayer::SetSize(uint32_t x, uint32_t y)
    {
        m_lMarginX = 10;
        m_lMarginY = 2;
        m_lSizeX = x - 20;
        m_lSizeY = y - 4;

        if (m_pszTextBuffer)
            ZUniMemory::DeleteArray(m_pszTextBuffer, m_lSizeX * m_lSizeY);

        m_pszTextBuffer = ZUniMemory::NewArray<char>(m_lSizeX * m_lSizeY);
        std::memset(m_pszTextBuffer, 0, m_lSizeX * m_lSizeY);
    }

    void ZDrawDebugTextLayer::Write(uint32_t lX, uint32_t lY, const char* pszText)
    {
        if (lX >= m_lSizeX || lY >= m_lSizeY)
            return;

        char* pDest = &m_pszTextBuffer[m_lSizeX * lY + lX];
        char* pEnd = pDest + m_lSizeX - lX;

        while (*pszText && pDest < pEnd)
            *pDest++ = *pszText++;

        if (pDest < pEnd)
            *pDest = '\0';
    }

    void ZDrawDebugTextLayer::DrawHelp(ZDrawDebugRender* pRender)
    {
        const float fFontSizeX = pRender->m_fFontSize.x;
        const float fFontSizeY = pRender->m_fFontSize.y;

        float mText[12];
        mreset(mText);

        float sScale[3] = { fFontSizeX, fFontSizeY, 0.0f };

        for (size_t i = 0; i < sizeof(HelpDataList) / sizeof(HelpDataList[0]); ++i)
        {
            const SHelpEntry& entry = HelpDataList[i];
            float vPos[3] = { (float)pRender->m_Viewport.x + entry.lStartX * fFontSizeX,
                              (float)pRender->m_Viewport.y + entry.lStartY * fFontSizeY,
                              0.0f };
            pRender->xDrawText(mText, vPos, sScale, entry.pText,
                static_cast<uint32_t>(std::strlen(entry.pText)), entry.lColor, 0);
        }
    }

    void ZDrawDebugTextLayer::DrawConsole(ZDrawDebugRender* pRender)
    {
        CConsole* pConsole = g_pSysInterface ? g_pSysInterface->GetConsole() : nullptr;
        if (pConsole == nullptr)
            return;

        const float fOffset = pConsole->GetOffset();
        if (fOffset == 0.0f)
            return;

        // cursor stuff
        static float s_fCursorTime = 0.0f;
        static bool s_bShowCursor = true;

        s_fCursorTime += g_pSysInterface->DeltaFrameTime;
        if (s_fCursorTime > 0.5f)
        {
            s_fCursorTime = 0.0f;
            s_bShowCursor = !s_bShowCursor;
        }

        const float fFontSizeX = pRender->m_fFontSize.x;
        const float fFontSizeY = pRender->m_fFontSize.y;
        const float fViewportX = (float)pRender->m_Viewport.x;
        const float fViewportY = (float)pRender->m_Viewport.y;
        const float fViewportW = (float)pRender->m_Viewport.w;
        const float fViewportH = (float)pRender->m_Viewport.h;

        const float fMarginX = fViewportW * 0.075f;
        const float fLeft = fViewportX + fMarginX;
        const float fRight = fViewportX + fViewportW - fMarginX;
        const float fPanelEdge = fViewportY + fViewportH - fOffset * (fViewportH * 0.5f);
        const float fScreenTop = fViewportY + fViewportH;

        const uint32_t lAlpha = static_cast<uint32_t>(fOffset * 204.0f);
        const uint32_t lClampedAlpha = lAlpha > 255 ? 255u : lAlpha;
        pRender->xSetTexture(0u);
        pRender->xSetDrawMode(0x20001);
        pRender->xColor((lClampedAlpha << 24) | 0x202030);
        pRender->xBegin(ZDrawDebugRender::PT_TRIANGLES);
        pRender->xVertex2(fLeft, fPanelEdge);
        pRender->xVertex2(fRight, fScreenTop);
        pRender->xVertex2(fLeft, fScreenTop);
        pRender->xVertex2(fLeft, fPanelEdge);
        pRender->xVertex2(fRight, fPanelEdge);
        pRender->xVertex2(fRight, fScreenTop);
        pRender->xEnd();

        float mText[12];
        mreset(mText);
        const float sScale[3] = { fFontSizeX, fFontSizeY, 0.0f };

        uint32_t lMaxChars = static_cast<uint32_t>((fViewportW / fFontSizeX) * 0.85f);
        if (lMaxChars < 1)
            lMaxChars = 1;

        int lHistoryLine = 0;
        int lVisualLine = 0;
        const char* pRecord = nullptr;
        const char* pSegment = nullptr;
        float fY = fPanelEdge;

        while (fY <= fScreenTop - fFontSizeY)
        {
            if (pSegment == pRecord)
            {
                pRecord = pConsole->GetLine(lHistoryLine--);
                pSegment = pRecord;

                const uint32_t lRecordLength = static_cast<uint32_t>(std::strlen(pRecord));
                if (lRecordLength > lMaxChars)
                    pSegment += ((lRecordLength - 1) / lMaxChars) * lMaxChars;
            }
            else
            {
                pSegment -= lMaxChars;
            }

            const uint32_t lRemaining = static_cast<uint32_t>(std::strlen(pSegment));
            const uint32_t lLength = lRemaining < lMaxChars ? lRemaining : lMaxChars;
            float vPos[3] =
            {
                fLeft - 0.5f + (lVisualLine == 0 ? 0.0f : fFontSizeX),
                fY - 0.5f,
                0.0f,
            };
            pRender->xDrawText(mText, vPos, sScale, pSegment, lLength,
                lVisualLine == 0 ? 0xFFFFFFFFu : 0xFFC0C0C0u, 0);

            if (lVisualLine == 0)
            {
                // blinking cursor
                if (s_bShowCursor)
                {
                    float vCursorPos[3] =
                        {
                            vPos[0] + lLength * fFontSizeX,
                            vPos[1],
                            0.0f,
                        };
                    pRender->xDrawText(mText, vCursorPos, sScale, "_", 1u, 0xFFFFFFFFu, 0);
                }

                // build info
                char szBuildInfo[128];
                std::snprintf(szBuildInfo, sizeof(szBuildInfo), "%s  %s", BuildInfo::g_psBuildTag, BuildInfo::g_psProjectVersion);

                const uint32_t lBuildLen = static_cast<uint32_t>(std::strlen(szBuildInfo));
                float vBuildPos[3] =
                    {
                        fRight - lBuildLen * fFontSizeX,
                        vPos[1],
                        0.0f,
                    };
                pRender->xDrawText(mText, vBuildPos, sScale, szBuildInfo, lBuildLen, 0xFFE9B845u, 0);
            }

            ++lVisualLine;
            fY += fFontSizeY;
        }
    }

    void ZDrawDebugTextLayer::DrawFullScreen(ZDrawDebugRender* pRender)
    {
        if (g_lShowDebugText.m_iValue && g_lShowDebug.m_iValue && m_bDisplayHelp)
            DrawHelp(pRender);

        pRender->xSetDrawMode(0x60001);
        DrawConsole(pRender);
    }
}
