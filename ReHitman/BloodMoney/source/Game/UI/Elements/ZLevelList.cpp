#include <BloodMoney/Game/UI/Elements/ZLevelList.h>

#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZLevelList::ZLevelList()
        : m_iNumOfItems(0)
    {
    }

    ZLevelList::~ZLevelList() = default;

    void ZLevelList::GetCellText(int iIndex, int iColumn, Glacier::zstring& rText)
    {
        (void)iColumn;

        const char* pszLevelName = iIndex
            ? ZLevelLinking::LevelNumToName(iIndex - 1)
            : "Hideout";
        rText = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface/LevelNames", pszLevelName);
    }

    void ZLevelList::Activate(int iIndex)
    {
        Glacier::ZEngineDataBase::GetGlobalCom()->SetVal("bOpenLevelList", true);

        auto& levelLinking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (iIndex == 0)
        {
            levelLinking.GetNextSceneHideout(true);
            Glacier::g_pEngineData->LoadScene("HideOut/HideOut_Main");
            return;
        }

        const char* pszLevelName = ZLevelLinking::LevelNumToName(iIndex - 1);
        ZASSERT(pszLevelName);
        levelLinking.SetCurrentLevel(pszLevelName);
        levelLinking.GetNextSceneHideout(true);
        const Glacier::zstring scene = levelLinking.GetNextSceneName();
        Glacier::g_pEngineData->LoadScene(scene.c_str());
    }

    void ZLevelList::Begin()
    {
        const auto& levelLinking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        m_iNumOfItems = 0;
        while (m_iNumOfItems < 13 && levelLinking.IsCompleted(m_iNumOfItems))
            ++m_iNumOfItems;

        if (m_iNumOfItems < 13)
            ++m_iNumOfItems;

        ++m_iNumOfItems;
    }

    int ZLevelList::GetNumOfItems()
    {
        return m_iNumOfItems;
    }
}
