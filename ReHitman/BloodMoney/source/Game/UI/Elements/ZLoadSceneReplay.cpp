#include <BloodMoney/Game/UI/Elements/ZLoadSceneReplay.h>
#include <BloodMoney/Game/UI/Elements/ZLoadSceneUncomplete.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>

namespace Hitman
{
    void ZLoadSceneReplay::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZLoadScene::readParams(params, elements);
        Glacier::GuiOption::readString(m_sReplayScene, "ReplayScene", params);
    }

    void ZLoadSceneReplay::Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system)
    {
        auto& linking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (static_cast<int>(event) == m_iActivateButton && !m_sReplayScene.empty() &&
            linking.m_sProfile.m_aDifficulties[linking.m_sProfile.m_iDifficulty].m_bMissionPreviouslyCompleted)
        {
            linking.ClearSuitcase();
            m_sScene = m_sReplayScene;
        }
        ZLoadScene::Click(event, value, system);
    }

    void ZLoadSceneUncomplete::Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system)
    {
        if (static_cast<int>(event) == m_iActivateButton)
        {
            auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            auto& linking = game.m_LevelLinking;
            const auto& difficulty = linking.m_sProfile.m_aDifficulties[linking.m_sProfile.m_iDifficulty];
            if (!difficulty.m_bMissionPreviouslyCompleted)
            {
                linking.UnCompleteLevel(static_cast<int8_t>(difficulty.m_iLastCompletedLevel));
                SLevelStats stats{};
                linking.GetCurrentLevelStats(stats);
                linking.IncMoney(static_cast<int32_t>(0u - stats.m_lMoney));
            }
            static_cast<ZHM3MenuElements*>(game.m_pMenuElements)->m_pSaveInterface->KeepSave();
        }
        ZLoadScene::Click(event, value, system);
    }
}
