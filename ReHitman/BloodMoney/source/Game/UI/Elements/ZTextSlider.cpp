#include <BloodMoney/Game/UI/Elements/ZTextSlider.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/Font/ZTTFONT.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>


namespace Hitman
{
    namespace
    {
        uint32_t NextCharacter(const char*& text)
        {
            const uint8_t first = static_cast<uint8_t>(*text++);
            if (first < 0x80)
                return first;
            uint32_t character = first & ((first & 0xE0) == 0xC0 ? 0x1F : (first & 0xF0) == 0xE0 ? 0x0F : 7);
            const int count = (first & 0xE0) == 0xC0 ? 1 : (first & 0xF0) == 0xE0 ? 2 : 3;
            for (int i = 0; i < count && *text; ++i)
                character = (character << 6) | (static_cast<uint8_t>(*text++) & 0x3F);
            return character;
        }
    }

    ZTextSlider::ZTextSlider()
        : m_iLineCount(13), m_iVisibleLineCount(0), m_iTextLineCount(0), m_iFirstLine(0),
          m_iLineSpace(-5000), m_bReceiveAllInput(true), m_fWidth(400.0f), m_pFont(nullptr),
          m_apLines{}, m_pszText(nullptr)
    {
    }

    void ZTextSlider::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        IGUIElement::readParams(params, elements);
        Glacier::GuiOption::readString(m_sText, "Text", params);
        Glacier::GuiOption::readInt2(m_fWidth, params, "Width");
        Glacier::GuiOption::readInt(m_iLineCount, params, "LineCount");
        Glacier::GuiOption::readInt(m_iLineSpace, params, "LineSpace");
        Glacier::GuiOption::readBool(&m_bReceiveAllInput, params, "ReceiveAllInput", false);
    }

    Glacier::ZGUIElementLink ZTextSlider::Setup(float* position, Glacier::ZResourceManager* resources,
        Glacier::ZWINGROUP* parent)
    {
        auto* system = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        if (m_bReceiveAllInput)
            system->AddRecieveAllInput(this);
        m_pFont = resources->m_pFonts[m_eFontType];
        auto* window = system->GetTopWindow();
        if (auto* subwindow = window->GetTopSubWindow())
            window = reinterpret_cast<Glacier::IWindowInterface*>(subwindow);
        const int32_t spacing = m_iLineSpace == -5000 ? window->m_iLineSpace + m_pFont->GetMaxHeight() : m_iLineSpace;
        Glacier::ZVector2 linePosition{position[0], position[1]};
        if (m_eAlignment == Glacier::ECENTER)
            linePosition.x -= m_fWidth * 0.5f;
        for (auto*& line : m_apLines)
        {
            line = resources->GetTextGroup(linePosition, m_pColorSet, parent, 1, m_eFontType, true, Glacier::ELEFT);
            linePosition.y += spacing;
            SetLineWidth(line, static_cast<int32_t>(m_fWidth));
        }
        SetText(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface", m_sText.c_str()));
        return {m_fWidth, linePosition.y - position[1]};
    }

    void ZTextSlider::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->RemoveRecieveAllInput(this);
        for (auto*& line : m_apLines)
        {
            resources->ReleaseTextGroup(line);
            line = nullptr;
        }
    }

    void ZTextSlider::SetText(const char* text)
    {
        m_iTextLineCount = 0;
        WrapText(text);
        m_pszText = m_sWrappedText.c_str();
        m_iVisibleLineCount = m_iTextLineCount < m_iLineCount ? m_iTextLineCount : m_iLineCount;
        UpdateText();
    }

    Glacier::zstring ZTextSlider::GetLine(int32_t index) const
    {
        const char* line = m_pszText;
        if (!line || index < 0)
            return {};
        while (index > 0)
        {
            while (*line && *line != '\n')
                ++line;
            if (!*line)
                return {};
            ++line;
            --index;
        }
        const char* end = line;
        while (*end && *end != '\n')
            ++end;
        return {line, static_cast<uint32_t>(end - line)};
    }

    void ZTextSlider::UpdateText()
    {
        for (int32_t i = 0; i < m_iVisibleLineCount; ++i)
        {
            const auto line = GetLine(m_iFirstLine + i);
            m_apLines[i]->SetText(line.c_str());
        }
    }

    bool ZTextSlider::ScrollDown(bool page)
    {
        m_iFirstLine += page ? m_iVisibleLineCount : 1;
        const int32_t lastLine = m_iTextLineCount - m_iVisibleLineCount;
        const bool atEnd = m_iFirstLine >= lastLine;
        if (atEnd && !page)
            m_iFirstLine = lastLine;
        UpdateText();
        return atEnd;
    }

    bool ZTextSlider::ScrollUp(bool page)
    {
        m_iFirstLine -= page ? m_iVisibleLineCount : 1;
        const bool atStart = m_iFirstLine <= 0;
        if (atStart)
            m_iFirstLine = 0;
        UpdateText();
        return atStart;
    }

    void ZTextSlider::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) == 124)
            ScrollUp(false);
        else if (static_cast<int>(event) == 123)
            ScrollDown(false);
    }

    void ZTextSlider::WrapText(const char* text)
    {
        if (!text || static_cast<int32_t>(m_fWidth) == 0)
            return;
        m_sWrappedText.clear();
        int32_t windowsRef = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rWindows", &windowsRef);
        const auto* windows = static_cast<Glacier::ZWINDOWS*>(Glacier::ZGEOM::RefToPtr(windowsRef));
        const int32_t width = static_cast<int32_t>(static_cast<int32_t>(m_fWidth) * (windows ? windows->m_fBgScale : 1.0f));
        m_iTextLineCount = 1;
        if (width < 0)
            return;
        const char* line = text;
        while (*line)
        {
            const char* cursor = line;
            const char* end = line;
            int32_t characters = 0;
            int32_t remaining = width;
            while (remaining >= 0)
            {
                end = cursor;
                if (!*cursor)
                    break;
                ++characters;
                const uint32_t character = NextCharacter(cursor);
                if (character == '\n' || character == '\r')
                {
                    ++m_iTextLineCount;
                    end = cursor;
                    break;
                }
                remaining -= m_pFont->GetCharInfo(character)->vAdvance[0];
            }
            const char* measure = line;
            int32_t measuredWidth = 0;
            for (int32_t i = 0; i < characters && *measure; ++i)
                measuredWidth += m_pFont->GetCharInfo(NextCharacter(measure))->vAdvance[0];
            bool hardBreak = false;
            if (measuredWidth > width)
            {
                ++m_iTextLineCount;
                const char* previous = cursor;
                do { --previous; } while (previous > line && (static_cast<uint8_t>(*previous) & 0xC0) == 0x80);
                int32_t searched = 0;
                bool separatorFound = false;
                while (searched < characters - 1)
                {
                    do { --previous; } while (previous > line && (static_cast<uint8_t>(*previous) & 0xC0) == 0x80);
                    const char* next = previous;
                    const uint32_t character = NextCharacter(next);
                    if (!character || character == '\n' || character == '\t' || character == ' ')
                    {
                        separatorFound = true;
                        break;
                    }
                    if (++searched > 25)
                        break;
                }
                if (separatorFound)
                    end = previous;
                else
                    hardBreak = true;
            }
            m_sWrappedText.append(line, static_cast<uint32_t>(end - line));
            const char character = *end;
            if (character == '\n')
                ++m_iTextLineCount;
            if (character == '\n' || character == '\r' || character == '\t' || character == ' ')
            {
                m_sWrappedText.append("\n", 1);
                line = end + 1;
                if (*line == '\n')
                    ++line;
            }
            else
            {
                if (character && hardBreak)
                    m_sWrappedText.append("\n", 1);
                // Valid PC menu widths always fit at least one glyph.
                ZASSERT(end != line || !character);
                if (end == line)
                    return;
                line = end;
            }
        }
    }
}
