#include <BloodMoney/Game/UI/Elements/ZHM3InfoList.h>
#include <BloodMoney/Game/UI/ZActionMenuFade.h>
#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>

namespace Hitman
{
    namespace
    {
        int8_t GetTextLineCount(Glacier::ZWINGROUP* group)
        {
            // PC 0x55E630 reads the first immediate ZLINEOBJ's signed line count.
            if (group)
            {
                for (auto* child = group->m_pGroupFirst; child; child = child->Next())
                {
                    auto* geom = child->GetGeom();
                    if (geom->IsDerivedFrom<Glacier::ZLINEOBJ>())
                        return static_cast<Glacier::ZLINEOBJ*>(geom)->m_iNumberOfLines;
                }
            }
            return 0;
        }
    }

    ZHM3InfoList::ZHM3InfoList() : m_apInfoText{}, m_bShortList(false)
    {
    }

    void ZHM3InfoList::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZOpenWindow::readParams(params, elements);
        Glacier::GuiOption::readBool(&m_bShortList, params, "ShortList", false);
    }

    void ZHM3InfoList::SetText()
    {
        if (m_bShortList)
            ZNavigator::SetText();
    }

    void ZHM3InfoList::Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system)
    {
        if (m_bShortList)
        {
            ZOpenWindow::Click(event, value, system);
            return;
        }
        if (static_cast<int>(event) == 127 || static_cast<int>(event) == m_iActivateButton)
            Glacier::ZEngineDataBase::GetGlobalCom()->SetVal("bNoButtonSound", true);
        if (m_bShortList)
            ZOpenWindow::Click(event, value, system);
    }

    Glacier::ZGUIElementLink ZHM3InfoList::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        const auto link = ZNavigator::Setup(position, resources, parent);
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* info = game.m_OSD->GetInfoDisplay();
        const SInfoHistory history = info->m_InfoHistory;
        info->ShowExclamationMark(false, 10.0f, false);
        info->ShowTickoffMark(false, 10.0f);
        const float x = m_bShortList ? 10.0f : 70.0f;
        const float y = m_bShortList ? -46.0f : -55.0f;
        int8_t row = 0;
        uint8_t index = 0;
        while (row < (m_bShortList && history.Count() ? 4 : 13) && index != history.Count())
        {
            const Glacier::ZVector2 textPosition{position[0] + x, position[1] + (row * 18.0f + y)};
            const SInfoRecord record = *history.Get(index);
            const char* color = record.m_eType == ZInfoDisplay::INFO ? "Info"
                : record.m_eType == ZInfoDisplay::HINT ? "Hint" : "Warning";
            auto* text = resources->GetTextGroup(textPosition, game.m_pMenuElements->GetColorSet(color),
                parent, 128, Glacier::FT_MENU, true, static_cast<Glacier::EAlignment>(1));
            m_apInfoText[index] = text;
            text->SetLineSpacing(-8);
            SetLineWidth(text, 260);
            Glacier::zstring uppercase;
            ZActionMenuFade::AppendUppercaseText(uppercase, record.m_pText);
            text->SetText(uppercase.c_str());
            const int8_t lines = GetTextLineCount(text);
            if (lines > 1 && lines < 5)
            {
                if (m_bShortList && row > 4 - lines)
                    text->SetText("");
                row += lines - 1;
            }
            ++index;
            ++row;
        }
        return link;
    }

    void ZHM3InfoList::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        for (auto*& text : m_apInfoText)
        {
            resources->ReleaseTextGroup(text);
            text = nullptr;
        }
        ZNavigator::ReleaseResources(resources);
    }
}
