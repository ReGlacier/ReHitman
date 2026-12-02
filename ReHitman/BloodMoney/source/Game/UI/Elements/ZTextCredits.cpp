#include <BloodMoney/Game/UI/Elements/ZTextCredits.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/GUI/Font/SGlyph.h>
#include <Glacier/GUI/Font/ZTTFONT.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
    uint32_t GetNextUTF8Character(const char*& pText)
    {
        const uint8_t first = static_cast<uint8_t>(*pText++);
        if (first < 0x80)
            return first;
        if ((first & 0xE0) == 0xC0)
            return ((first & 0x1F) << 6) | (static_cast<uint8_t>(*pText++) & 0x3F);
        if ((first & 0xF0) == 0xE0)
        {
            uint32_t result = (first & 0x0F) << 12;
            result |= (static_cast<uint8_t>(*pText++) & 0x3F) << 6;
            return result | (static_cast<uint8_t>(*pText++) & 0x3F);
        }
        if ((first & 0xF8) == 0xF0)
        {
            uint32_t result = (first & 0x07) << 18;
            result |= (static_cast<uint8_t>(*pText++) & 0x3F) << 12;
            result |= (static_cast<uint8_t>(*pText++) & 0x3F) << 6;
            return result | (static_cast<uint8_t>(*pText++) & 0x3F);
        }
        return first;
    }

    Glacier::ZSoundObject* GetSceneSound(const char* pszName, Glacier::ZGEOM** ppGeom = nullptr)
    {
        int32_t iSoundRef = 0;
        Glacier::g_pEngineData->GetSceneCom()->GetVal(pszName, &iSoundRef);
        Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(iSoundRef));
        if (ppGeom)
            *ppGeom = pGeom;
        return pGeom ? static_cast<Glacier::ZSNDOBJ*>(pGeom)->GetSoundObject() : nullptr;
    }
}

namespace Hitman
{
    ZTextCredits::ZTextCredits()
        : m_fScrollPosition(0.0f)
        , m_iLineDistance(1)
        , m_fBaseX(0.0f)
        , m_fBaseY(0.0f)
        , m_bScrollDown(false)
        , m_fInitialFade(0.0f)
        , m_iTextLineCount(0)
        , m_bCreditsEndSent(false)
        , m_bEndCreditsM13(false)
        , m_bStartCreditsM13(false)
        , m_bFrontEndCredits(false)
        , m_pCreditsEndTarget(nullptr)
        , m_rCreditsEndTarget(0)
        , m_iConfiguredLineCount(MAX_VISIBLE_LINES)
        , m_iWrappedLineCount(0)
        , m_iCurrentLine(0)
        , m_iConfiguredLineSpace(-5000)
        , m_bReceiveAllInput(true)
        , m_fWidth(400.0f)
        , m_pFont(nullptr)
        , m_pszLocalizedText(nullptr)
        , m_fEndFadeTime(0.0f)
    {
        m_eAlignment = Glacier::ECENTER;
        std::fill_n(m_apszTextLines, MAX_TEXT_LINES, nullptr);
        std::fill_n(m_aiTextLineLengths, MAX_TEXT_LINES, 0);
        std::fill_n(m_apTextGroups, MAX_VISIBLE_LINES, nullptr);
    }

    void ZTextCredits::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        IGUIElement::readParams(ppParams, pElems);
        Glacier::GuiOption::readString(m_sText, "Text", ppParams);
        Glacier::GuiOption::readInt2(m_fWidth, ppParams, "Width");
        Glacier::GuiOption::readInt(m_iConfiguredLineCount, ppParams, "LineCount");
        Glacier::GuiOption::readInt(m_iConfiguredLineSpace, ppParams, "LineSpace");
        Glacier::GuiOption::readBool(&m_bReceiveAllInput, ppParams, "ReceiveAllInput", false);
        Glacier::GuiOption::readBool(&m_bEndCreditsM13, ppParams, "EndCreditsM13", false);
        Glacier::GuiOption::readBool(&m_bStartCreditsM13, ppParams, "StartCreditsM13", false);
        Glacier::GuiOption::readBool(&m_bFrontEndCredits, ppParams, "FrontEndCredits", false);
    }

    void ZTextCredits::Click(Glacier::eZWUserEvents eEvent, int, Glacier::ZXMLGUISystem*)
    {
        if (eEvent == Glacier::eZW_UP || eEvent == Glacier::eZW_DOWN)
            m_bScrollDown = eEvent == Glacier::eZW_DOWN;
    }

    Glacier::ZGUIElementLink ZTextCredits::Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager,
        Glacier::ZWINGROUP* pGroup)
    {
        if (Glacier::ZSoundObject* pTitleMusic = GetSceneSound("TitleMusic"))
        {
            pTitleMusic->SetAutoDelete(false);
            pTitleMusic->SetFadeOut(3.0f, 0.0f, 0.0f);

            const float fPausedTime = static_cast<float>(Glacier::g_pSysInterface->m_fRealTime.secs
                - static_cast<int32_t>(pTitleMusic->m_fLatency * Glacier::TIMETYPE::kTicksPerSecond)
                - pTitleMusic->m_fCreateTime.secs) * Glacier::TIMETYPE::kInvTPS + 3.0f;
            Glacier::g_pEngineData->GetSceneCom()->SetVal("TitleMusic_PausedTime", fPausedTime);
        }

        Glacier::ZGEOM* pCreditsMusicGeom = nullptr;
        if (Glacier::ZSoundObject* pCreditsMusic = GetSceneSound("CreditsMusic", &pCreditsMusicGeom))
        {
            pCreditsMusicGeom->MakeActive();
            pCreditsMusic->SetActive(false);
            pCreditsMusic->SetVolumeAttenuation(0.0f);
            pCreditsMusic->SetFadeIn(1.0f, 2.0f, 1.0f);
        }

        Glacier::ZXMLGUISystem* pGUI = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        if (pGUI->m_bWindowPush)
        {
            m_fScrollPosition = -1.0f;
            m_fInitialFade = 0.0f;
        }

        if (m_bReceiveAllInput)
            pGUI->AddRecieveAllInput(this);

        m_pFont = pResourceManager->m_pFonts[m_eFontType];
        Glacier::IWindowInterface* pTopWindow = pGUI->GetTopWindow();
        m_iLineDistance = m_iConfiguredLineSpace;
        if (m_iLineDistance == -5000 && pTopWindow)
            m_iLineDistance = pTopWindow->m_iLineSpace + m_pFont->GetMaxHeight();

        m_fBaseX = pfPos[0];
        m_fBaseY = pfPos[1];
        Glacier::ZVector2 vTextPos { pfPos[0] - m_fWidth * 0.5f, pfPos[1] };
        for (int32_t i = 0; i < MAX_VISIBLE_LINES; ++i)
        {
            m_apTextGroups[i] = pResourceManager->GetTextGroup(
                vTextPos, m_pColorSet, pGroup, 1, m_eFontType, true, Glacier::ELEFT);
            vTextPos.y += static_cast<float>(m_iLineDistance);
            SetLineWidth(m_apTextGroups[i], static_cast<int32_t>(m_fWidth));
        }

        m_pszLocalizedText = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface", m_sText.c_str());
        WrapText(m_pszLocalizedText);
        BuildLineTable();
        m_fEndFadeTime = 0.0f;

        return Glacier::ZGUIElementLink(m_fWidth, vTextPos.y - pfPos[1]);
    }

    void ZTextCredits::ReleaseResources(Glacier::ZResourceManager* pResourceManager)
    {
        Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->RemoveRecieveAllInput(this);

        for (Glacier::ZWINGROUP*& pTextGroup : m_apTextGroups)
        {
            pResourceManager->ReleaseTextGroup(pTextGroup);
            pTextGroup = nullptr;
        }

        if (Glacier::ZSoundObject* pCreditsMusic = GetSceneSound("CreditsMusic"))
        {
            pCreditsMusic->SetAutoDelete(false);
            pCreditsMusic->SetFadeOut(3.0f, 0.0f, 0.0f);
        }

        Glacier::ZGEOM* pTitleMusicGeom = nullptr;
        if (Glacier::ZSoundObject* pTitleMusic = GetSceneSound("TitleMusic", &pTitleMusicGeom))
        {
            float fPausedTime = 0.0f;
            Glacier::g_pEngineData->GetSceneCom()->GetVal("TitleMusic_PausedTime", &fPausedTime);
            pTitleMusicGeom->MakeActive();
            pTitleMusic->SetVolumeAttenuation(0.0f);
            const Glacier::SWave* pWave = pTitleMusic->GetWave();
            pTitleMusic->SetDelay(pWave && pWave->m_fDuration > 0.0f
                ? std::fmod(fPausedTime, pWave->m_fDuration)
                : 0.0f);
            pTitleMusic->SetTimeLeft(pTitleMusic->GetTimeLeft() - fPausedTime);
            pTitleMusic->SetActive(false);
            pTitleMusic->SetFadeIn(3.0f, 0.0f, 1.0f);
        }
    }

    void ZTextCredits::Update(bool)
    {
        if (!m_iLineDistance || !m_iTextLineCount)
            return;

        const float fDelta = Glacier::g_pSysInterface->m_fActualTimeDelta
            / Glacier::g_pSysInterface->GetTimeMultiplier();
        m_fScrollPosition += fDelta;
        if (m_fScrollPosition < 0.0f && !m_bScrollDown)
        {
            m_fScrollPosition = -1.0f;
            m_bScrollDown = true;
        }

        const float fVisibleScroll = std::max(m_fScrollPosition, 0.0f);
        m_fInitialFade = std::min(m_fInitialFade + fDelta * 0.5f, 1.0f);

        const float fLinePosition = fVisibleScroll * 2.0f;
        const int32_t iFirstLine = static_cast<int32_t>(fLinePosition);
        const float fFraction = fLinePosition - static_cast<float>(iFirstLine);

        if (m_bStartCreditsM13 && !m_bCreditsEndSent && m_pCreditsEndTarget
            && static_cast<float>(m_iTextLineCount) - static_cast<float>(m_iConfiguredLineCount) * 4.75f
                < static_cast<float>(iFirstLine))
        {
            m_bCreditsEndSent = true;
            const Glacier::ZMSGID msgCreditsEnd = Glacier::g_pEngineData->RegisterZMsg(
                "CreditsEnd", 0, __FILE__, __LINE__);
            m_pCreditsEndTarget->SendCommand(m_rCreditsEndTarget, msgCreditsEnd, nullptr);
        }

        const int32_t iVisibleLines = std::min(m_iConfiguredLineCount, MAX_VISIBLE_LINES);
        for (int32_t i = 0; i < iVisibleLines; ++i)
        {
            const int32_t iLine = iFirstLine + i;
            Glacier::ZWINGROUP* pTextGroup = m_apTextGroups[i];
            if (iLine > m_iTextLineCount || iLine >= m_iTextLineCount)
            {
                pTextGroup->SetText(".");
            }
            else
            {
                const char* pszLine = m_apszTextLines[iLine % m_iTextLineCount];
                int32_t iLength = m_aiTextLineLengths[iLine % m_iTextLineCount];
                float fLineAlpha = 1.0f;
                if (i == 0)
                    fLineAlpha = 1.0f - fFraction;
                else if (i == iVisibleLines - 1)
                    fLineAlpha = fFraction;

                const bool bHeader = iLength > 0 && pszLine[0] == '*';
                if (bHeader)
                {
                    ++pszLine;
                    --iLength;
                }

                Glacier::zstring sLine(pszLine, static_cast<uint32_t>(iLength));
                pTextGroup->SetText(sLine.empty() ? "." : sLine.c_str());
                const int32_t iBrightness = bHeader ? 176 : 246;
                const uint32_t iColor = static_cast<uint32_t>(iBrightness * fLineAlpha * m_fInitialFade) * 0x10101u;
                pTextGroup->SetAlpha(static_cast<int32_t>(iColor));
            }

            Glacier::ZVector3 vSize;
            pTextGroup->GetSize(vSize);
            const Glacier::ZVector3 vPos {
                m_fBaseX - vSize.x,
                m_fBaseY + (static_cast<float>(i) - fFraction) * static_cast<float>(m_iLineDistance),
                0.0f
            };
            pTextGroup->SetPos(vPos);
        }

        if ((m_bEndCreditsM13 || m_bFrontEndCredits)
            && iFirstLine > m_iTextLineCount + 1 && m_fEndFadeTime >= 0.0f)
        {
            Glacier::ZXMLGUISystem* pGUI = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
            Glacier::ZWINGROUP* pParent = pGUI->GetCurrentWindowParent();
            if (pParent)
            {
                if (m_fEndFadeTime == 0.0f)
                    SetAnimateAlphaRecur(pParent, false);
                const float fFade = std::max(0.0f, 1.0f - m_fEndFadeTime * 0.5f);
                FadeRecur(pParent, static_cast<uint8_t>(fFade * 255.0f));
            }

            if (m_fEndFadeTime <= 2.0f)
            {
                m_fEndFadeTime += Glacier::g_pSysInterface->m_fActualTimeDelta;
            }
            else
            {
                if (m_bEndCreditsM13)
                    static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl->MissionCompleted();
                if (m_bFrontEndCredits)
                    CloseWindow(false);
                m_fEndFadeTime = -1.0f;
            }
        }
    }

    void ZTextCredits::BuildLineTable()
    {
        m_iTextLineCount = 0;
        const char* pszLine = m_sWrappedText.c_str();
        while (*pszLine && m_iTextLineCount < MAX_TEXT_LINES)
        {
            const char* pszEnd = pszLine;
            while (*pszEnd && *pszEnd != '\n')
                ++pszEnd;

            m_apszTextLines[m_iTextLineCount] = pszLine;
            m_aiTextLineLengths[m_iTextLineCount] = static_cast<int32_t>(pszEnd - pszLine);
            ++m_iTextLineCount;
            pszLine = *pszEnd == '\n' ? pszEnd + 1 : pszEnd;
        }
    }

    void ZTextCredits::WrapText(const char* pszText)
    {
        m_sWrappedText.clear();
        m_iWrappedLineCount = 0;
        if (!pszText || !m_pFont || m_fWidth <= 0.0f)
            return;

        int32_t iWindowsRef = 0;
        Glacier::g_pEngineData->GetSceneCom()->GetVal("rWindows", &iWindowsRef);
        const auto* pWindows = static_cast<Glacier::ZWINDOWS*>(
            Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(iWindowsRef)));
        const int32_t iWidth = static_cast<int32_t>(m_fWidth * (pWindows ? pWindows->m_fBgScale : 1.0f));

        const char* pszLine = pszText;
        m_iWrappedLineCount = 1;
        while (*pszLine)
        {
            const char* pszCursor = pszLine;
            const char* pszLastSeparator = nullptr;
            int32_t iCharsSinceSeparator = 0;
            int32_t iRemaining = iWidth;
            bool bLineFinished = false;

            while (*pszCursor)
            {
                const char* pszCharStart = pszCursor;
                const uint32_t iCharacter = GetNextUTF8Character(pszCursor);
                if (iCharacter == '\n' || iCharacter == '\r')
                {
                    m_sWrappedText.append(pszLine, static_cast<uint32_t>(pszCharStart - pszLine));
                    m_sWrappedText.append("\n", 1);
                    ++m_iWrappedLineCount;
                    pszLine = pszCursor;
                    if (iCharacter == '\r' && *pszLine == '\n')
                        ++pszLine;
                    bLineFinished = true;
                    break;
                }

                const Glacier::SGlyph* pGlyph = m_pFont->GetCharInfo(iCharacter);
                const int32_t iCharacterWidth = pGlyph ? pGlyph->vAdvance[0] : 0;
                if (iRemaining - iCharacterWidth < 0)
                {
                    const bool bBreakAtSeparator = pszLastSeparator && iCharsSinceSeparator <= 25;
                    const char* pszLineEnd = bBreakAtSeparator ? pszLastSeparator : pszCharStart;
                    const char* pszNextLine = bBreakAtSeparator ? pszLastSeparator + 1 : pszCharStart;
                    if (pszLineEnd == pszLine)
                    {
                        pszLineEnd = pszCursor;
                        pszNextLine = pszCursor;
                    }

                    m_sWrappedText.append(pszLine, static_cast<uint32_t>(pszLineEnd - pszLine));
                    m_sWrappedText.append("\n", 1);
                    ++m_iWrappedLineCount;
                    pszLine = pszNextLine;
                    bLineFinished = true;
                    break;
                }

                iRemaining -= iCharacterWidth;
                if (iCharacter == ' ' || iCharacter == '\t')
                {
                    pszLastSeparator = pszCharStart;
                    iCharsSinceSeparator = 0;
                }
                else
                {
                    ++iCharsSinceSeparator;
                }
            }

            if (bLineFinished)
                continue;

            m_sWrappedText.append(pszLine, static_cast<uint32_t>(std::strlen(pszLine)));
            break;
        }

        m_iConfiguredLineCount = std::min(m_iConfiguredLineCount, m_iWrappedLineCount);
    }
}
