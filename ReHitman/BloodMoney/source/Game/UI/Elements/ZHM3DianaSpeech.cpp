#include <BloodMoney/Game/UI/Elements/ZHM3DianaSpeech.h>
#include <BloodMoney/Game/UI/Elements/ZTextSlider.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <cstring>

namespace Hitman
{
    void ZHM3DianaSpeech::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) == 127)
            SetText();
    }

    Glacier::ZGUIElementLink ZHM3DianaSpeech::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        auto& briefing = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_BriefingControl;
        briefing.PlaySpeech(true);
        Glacier::zstring text;
        for (int8_t speech = 1; const char* line = briefing.GetBriefingSpeechText(speech); ++speech)
        {
            text.append(line, static_cast<uint32_t>(std::strlen(line)));
            text.append("\n", 1);
        }
        auto* yellow = Glacier::g_pGameData->m_pMenuElements->GetColorSet("Yellow");
        if (m_pTextSlider)
        {
            m_pTextSlider->m_pColorSet = yellow;
            float sliderPosition[]{position[0] + 2.0f, position[1] + 5.0f};
            m_pTextSlider->Setup(sliderPosition, resources, parent);
            m_pTextSlider->SetText(text.c_str());
        }
        return {};
    }

    void ZHM3DianaSpeech::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        if (m_pTextSlider)
            m_pTextSlider->ReleaseResources(resources);
    }
}
