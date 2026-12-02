#include <BloodMoney/Game/UI/Elements/ZLevelPerformance.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstdio>

namespace Hitman
{
    ZLevelPerformanceViolence::ZLevelPerformanceViolence()
    {
    }

    ZLevelPerformanceNoise::ZLevelPerformanceNoise()
    {
    }

    void ZLevelPerformanceViolence::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZGraphic::readParams(params, elements);
        Glacier::GuiOption::readInt(m_iPos, params, "Pos");
    }

    void ZLevelPerformanceNoise::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZGraphic::readParams(params, elements);
        Glacier::GuiOption::readInt(m_iPos, params, "Pos");
    }

    Glacier::ZGUIElementLink ZLevelPerformanceViolence::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        SLevelStats stats{};
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetCurrentLevelStats(stats);
        int32_t value = 0;
        char* option;
        if (Glacier::ZSysInterface::GetOption("Cheat_Violence", &option))
            std::sscanf(option, "%d", &value);
        else
            value = static_cast<int32_t>(stats.m_lViolence / 10u);
        SetGraphic(m_iPos < value ? "LevelPerformance_IndicatorViolence*" : "LevelPerformance_IndicatorFrame*");
        return ZGraphic::Setup(position, resources, parent);
    }

    Glacier::ZGUIElementLink ZLevelPerformanceNoise::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        SLevelStats stats{};
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetCurrentLevelStats(stats);
        int32_t value = 0;
        char* option;
        if (Glacier::ZSysInterface::GetOption("Cheat_Noise", &option))
            std::sscanf(option, "%d", &value);
        else
            value = static_cast<int32_t>(stats.m_lNoise / 10u);
        SetGraphic(m_iPos < value ? "LevelPerformance_IndicatorBlood*" : "LevelPerformance_IndicatorFrame*");
        return ZGraphic::Setup(position, resources, parent);
    }
}
