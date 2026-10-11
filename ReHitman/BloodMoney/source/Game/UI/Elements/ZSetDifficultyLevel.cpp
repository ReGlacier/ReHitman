#include <BloodMoney/Game/UI/Elements/ZSetDifficultyLevel.h>
#include <BloodMoney/Game/UI/Elements/ZLoadSaveStateMachine.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>

namespace Hitman
{
    ZSetDifficultyLevel::ZSetDifficultyLevel()
        : m_iDifficultyLevel(0)
    {
    }

    void ZSetDifficultyLevel::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        ZOpenWindow::readParams(ppParams, pElems);

        if (Glacier::GuiOption::readInt(m_iDifficultyLevel, ppParams, "DifficultyLevel"))
            ZASSERT(static_cast<uint32_t>(m_iDifficultyLevel) < EDifficulty::eMAX_VALUE);

        Glacier::GuiOption::readString(m_sDifficultyInfoWindow, "DifficultyInfoWindow", ppParams);
    }

    void ZSetDifficultyLevel::Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI)
    {
        if (eEvent != Glacier::eZW_SELECT)
            return;

        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        pGameData->m_LevelLinking.SetDifficulty(m_iDifficultyLevel);

        if (pGameData->m_LevelLinking.IsCompleted(0))
        {
            ZOpenWindow::Click(eEvent, iSubId, pGUI);
            return;
        }

        pGameData->m_LevelLinking.SetCurrentLevel("M00");
        LoadNextScene("NextScene");
    }

    const char* ZSetDifficultyLevel::GetWindow()
    {
        return m_sDifficultyInfoWindow.c_str();
    }
}
