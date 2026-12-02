#include <BloodMoney/Game/UI/Elements/ZGameList.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Filesystem/SSystemTime.h>
#include <Glacier/Filesystem/ZSysFile.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZGameList::ZGameList() = default;

    ZGameList::~ZGameList() = default;

    void ZGameList::Begin()
    {
        m_pSaveInterface = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements)->m_pSaveInterface;
    }

    int ZGameList::GetNumOfItems()
    {
        return m_pSaveInterface->GetNumOfGameInfo();
    }

    void ZGameList::GetCellText(int iIndex, int iColumn, Glacier::zstring& rText)
    {
        const SGameInfo* pInfo = m_pSaveInterface->GetGameInfo(iIndex);
        if (pInfo->bEmpty)
        {
            if (iColumn == 0)
                rText = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Interface", "SaveLoad/EmptySaveSlot");
            return;
        }

        Glacier::SSystemTime time;
        Glacier::g_pSysFile->FileTimeToSysTime(pInfo->iFileTime, &time);
        char timeText[9];
        timeText[0] = static_cast<char>('0' + time.wHour / 10);
        timeText[1] = static_cast<char>('0' + time.wHour % 10);
        timeText[2] = ':';
        timeText[3] = static_cast<char>('0' + time.wMinute / 10);
        timeText[4] = static_cast<char>('0' + time.wMinute % 10);
        timeText[5] = ':';
        timeText[6] = static_cast<char>('0' + time.wSecond / 10);
        timeText[7] = static_cast<char>('0' + time.wSecond % 10);
        timeText[8] = 0;

        const char* pLevelName = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetCurrentLevelName();
        const char* pLocalizedLevel = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Interface/LevelNames", pLevelName);
        rText.format("%s - %s", pLocalizedLevel, timeText);
    }
}
