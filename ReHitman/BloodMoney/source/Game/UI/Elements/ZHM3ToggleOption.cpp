#include <BloodMoney/Game/UI/Elements/ZHM3ToggleOption.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZHM3ToggleOption::ZHM3ToggleOption()
        : m_bSettingUp(false), m_fOptionOffset(0.0f)
    {
        m_LabelLines.clear();
        m_ValueLines.clear();
    }

    void ZHM3ToggleOption::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZToggle::readParams(params, elements);
        Glacier::GuiOption::readInt2(m_fOptionOffset, params, "OptionOffset");
    }

    Glacier::ZGUIElementLink ZHM3ToggleOption::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_bSettingUp = true;
        const auto link = ZToggle::Setup(position, resources, parent);
        m_bSettingUp = false;
        m_LabelLines.clear();
        for (auto* child = m_pZButton->FirstChild(); child; child = child->Next())
        {
            auto* line = Glacier::geom_cast<Glacier::ZLINEOBJ>(child->GetGeom());
            if (line && m_LabelLines.size() < 8)
                m_LabelLines.push_back(line);
        }
        m_ValueLines.clear();
        resources->AddAdditionalLineObjs(&m_ValueLines, {m_fOptionOffset, 0.0f},
            m_pColorSet, m_pZButton, static_cast<Glacier::EAlignment>(1), 41, Glacier::FT_MENU, true);
        OptionChanged();
        return link;
    }

    void ZHM3ToggleOption::OptionChanged()
    {
        if (m_bSettingUp)
            return;
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        const char* label = locale->GetResourceText("AllLevels/Interface", m_sText.c_str());
        for (uint32_t i = 0; i < m_LabelLines.size(); ++i)
            m_LabelLines[i]->SetText(label);
        const int32_t value = GetOptionValue();
        ZASSERT(value >= 0 && value < m_iNumOfTextAdded);
        const char* text = locale->GetResourceText("AllLevels/Interface", m_asTextValues[value].c_str());
        for (uint32_t i = 0; i < m_ValueLines.size(); ++i)
            m_ValueLines[i]->SetText(text);
    }
}
