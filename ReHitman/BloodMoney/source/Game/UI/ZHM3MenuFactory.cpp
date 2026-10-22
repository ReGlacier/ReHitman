#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZHM3InventoryMenu.h>
#include <BloodMoney/Game/UI/ZBriefingStandalone.h>
#include <BloodMoney/Game/UI/Elements/ZReplayBriefing.h>
#include <BloodMoney/Game/UI/Elements/ZHM3BriefingDetail.h>
#include <BloodMoney/Game/UI/Elements/ZHM3BriefingDetailButton.h>
#include <BloodMoney/Game/UI/Elements/ZTextSlider.h>
#include <BloodMoney/Game/UI/Elements/ZBackgroundCameraClear.h>
#include <BloodMoney/Game/UI/Elements/ZCloseWindowOptions.h>
#include <BloodMoney/Game/UI/Elements/ZGeneralTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZHeader.h>
#include <BloodMoney/Game/UI/Elements/ZButtonConfigurationList.h>
#include <BloodMoney/Game/UI/Elements/ZLoadGameList.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/Elements/ZCreateProfile.h>
#include <BloodMoney/Game/UI/Elements/ZEnterProfileName.h>
#include <BloodMoney/Game/UI/Elements/ZEnumerateProfiles.h>
#include <BloodMoney/Game/UI/Elements/ZHM3OpenHint.h>
#include <BloodMoney/Game/UI/Elements/ZHM3Objectives.h>
#include <BloodMoney/Game/UI/Elements/ZHM3ObjectivesBrief.h>
#include <BloodMoney/Game/UI/Elements/ZHM3ToggleOption.h>
#include <BloodMoney/Game/UI/Elements/ZHM3TrainingInfo.h>
#include <BloodMoney/Game/UI/Elements/ZHM3TrainingNext.h>
#include <BloodMoney/Game/UI/Elements/ZHM3TrainingPrev.h>
#include <BloodMoney/Game/UI/Elements/ZLimitSaves.h>
#include <BloodMoney/Game/UI/Elements/ZLevelList.h>
#include <BloodMoney/Game/UI/Elements/ZLoadProfile.h>
#include <BloodMoney/Game/UI/Elements/ZLoadScene.h>
#include <BloodMoney/Game/UI/Elements/ZQuitLevel.h>
#include <BloodMoney/Game/UI/Elements/ZStartMission.h>
#include <BloodMoney/Game/UI/Elements/ZNewProfileCheck.h>
#include <BloodMoney/Game/UI/Elements/ZProfileList.h>
#include <BloodMoney/Game/UI/Elements/ZProfileTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZSaveCheck.h>
#include <BloodMoney/Game/UI/Elements/ZSaveGameCountTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZSaveGameList.h>
#include <BloodMoney/Game/UI/Elements/ZSaveGameSizeTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZSaveGameTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZSaveLoadDisable.h>
#include <BloodMoney/Game/UI/Elements/ZSaveProfile.h>
#include <BloodMoney/Game/UI/Elements/ZSignOutProfile.h>
#include <BloodMoney/Game/UI/Elements/ZSetDifficultyLevel.h>
#include <BloodMoney/Game/UI/Elements/ZTextCredits.h>
#include <BloodMoney/Game/UI/Elements/ZFadeGraphic.h>

#include <Glacier/ZUniMemory.h>
#include <cstring>

namespace Hitman
{
    ZHM3MenuFactory::ZHM3MenuFactory()
        : m_pProfileList(ZUniMemory::New<ZProfileList>())
        , m_pLoadGameList(ZUniMemory::New<ZLoadGameList>())
        , m_pSaveGameList(ZUniMemory::New<ZSaveGameList>())
        , m_pButtonConfigurationList(ZUniMemory::New<ZButtonConfigurationList>())
        , m_pOnlineLevelStats(ZUniMemory::New<ZOnlineLevelStats>())
        , m_pLevelList(ZUniMemory::New<ZLevelList>())
    {
    }

    ZHM3MenuFactory::~ZHM3MenuFactory()
    {
        ZUniMemory::Delete(m_pProfileList);
        ZUniMemory::Delete(m_pLoadGameList);
        ZUniMemory::Delete(m_pSaveGameList);
        ZUniMemory::Delete(m_pButtonConfigurationList);
        ZUniMemory::Delete(m_pLevelList);
    }

    Glacier::ZListDataInterface* ZHM3MenuFactory::GetListDataInterface(const char* pszName)
    {
        if (std::strcmp(pszName, "ZOnlineLevelStats") == 0)
            return m_pOnlineLevelStats;
        if (std::strcmp(pszName, "ProfileList") == 0)
            return m_pProfileList;
        if (std::strcmp(pszName, "LoadGameList") == 0)
            return m_pLoadGameList;
        if (std::strcmp(pszName, "SaveGameList") == 0)
            return m_pSaveGameList;
        if (std::strcmp(pszName, "ButtonConfigurationList") == 0)
            return m_pButtonConfigurationList;
        if (std::strcmp(pszName, "LevelList") == 0)
            return m_pLevelList;
        return nullptr;
    }

    Glacier::ITableDataInterface* ZHM3MenuFactory::GetTableDataInterface(const char*)
    {
        return nullptr;
    }

    Glacier::IWindowInterface* ZHM3MenuFactory::WindowFactory(const char* pszName, Glacier::ZMenuElements* pMenuElements)
    {
        if (std::strcmp(pszName, "BriefingStandalone") == 0)
            return ZUniMemory::New<ZBriefingStandalone>(pMenuElements);
        return nullptr;
    }

    Glacier::IGUIElement* ZHM3MenuFactory::GUIElementFactory(const char* pszName)
    {
        if (std::strcmp(pszName, "Inventory") == 0)
            return ZUniMemory::New<ZHM3InventoryMenu>();
        if (std::strcmp(pszName, "ReplayBriefing") == 0)
            return ZUniMemory::New<ZReplayBriefing>();
        if (std::strcmp(pszName, "BriefingDetailButton") == 0)
            return ZUniMemory::New<ZHM3BriefingDetailButton>();
        if (std::strcmp(pszName, "BriefingDetail") == 0)
            return ZUniMemory::New<ZHM3BriefingDetail>();
        if (std::strcmp(pszName, "TextSlider") == 0)
            return ZUniMemory::New<ZTextSlider>();

        if (std::strcmp(pszName, "Header") == 0)
            return ZUniMemory::New<ZHeader>();

        // PC 0x692AA8: the real XML type used by MissionFailedReason.
        if (std::strcmp(pszName, "GeneralTextBlock") == 0)
            return ZUniMemory::New<ZGeneralTextBlock>();
        if (std::strcmp(pszName, "BackgroundCameraClear") == 0)
            return ZUniMemory::New<ZBackgroundCameraClear>();
        if (std::strcmp(pszName, "CloseWindowOptions") == 0)
            return ZUniMemory::New<ZCloseWindowOptions>();
        if (std::strcmp(pszName, "CreateProfile") == 0)
            return ZUniMemory::New<ZCreateProfile>();
        if (std::strcmp(pszName, "EnterProfileName") == 0)
            return ZUniMemory::New<ZEnterProfileName>();
        if (std::strcmp(pszName, "EnumerateProfiles") == 0)
            return ZUniMemory::New<ZEnumerateProfiles>();
        if (std::strcmp(pszName, "LoadProfile") == 0)
            return ZUniMemory::New<ZLoadProfile>();
        if (std::strcmp(pszName, "LoadScene") == 0)
            return ZUniMemory::New<ZLoadScene>();
        if (std::strcmp(pszName, "QuitLevel") == 0)
            return ZUniMemory::New<ZQuitLevel>();
        if (std::strcmp(pszName, "StartMission") == 0)
            return ZUniMemory::New<ZStartMission>();
        if (std::strcmp(pszName, "NewProfileCheck") == 0)
            return ZUniMemory::New<ZNewProfileCheck>();
        if (std::strcmp(pszName, "ProfileTextBlock") == 0)
            return ZUniMemory::New<ZProfileTextBlock>();
        if (std::strcmp(pszName, "MaxProfileTextBlock") == 0)
            return ZUniMemory::New<ZMaxProfileTextBlock>();
        if (std::strcmp(pszName, "OpenHint") == 0)
            return ZUniMemory::New<ZHM3OpenHint>();
        if (std::strcmp(pszName, "Objectives") == 0)
            return ZUniMemory::New<ZHM3Objectives>();
        if (std::strcmp(pszName, "ObjectivesBrief") == 0)
            return ZUniMemory::New<ZHM3ObjectivesBrief>();
        if (std::strcmp(pszName, "TrainingInfo") == 0)
            return ZUniMemory::New<ZHM3TrainingInfo>();
        if (std::strcmp(pszName, "TrainingNext") == 0)
            return ZUniMemory::New<ZHM3TrainingNext>();
        if (std::strcmp(pszName, "TrainingPrev") == 0)
            return ZUniMemory::New<ZHM3TrainingPrev>();
        if (std::strcmp(pszName, "HM3ToggleOption") == 0)
            return ZUniMemory::New<ZHM3ToggleOption>();
        if (std::strcmp(pszName, "SaveGameSizeTextBlock") == 0)
            return ZUniMemory::New<ZSaveGameSizeTextBlock>();
        if (std::strcmp(pszName, "SaveProfile") == 0)
            return ZUniMemory::New<ZSaveProfile>();
        if (std::strcmp(pszName, "SignOutProfile") == 0)
            return ZUniMemory::New<ZSignOutProfile>();
        if (std::strcmp(pszName, "SaveGameTextBlock") == 0)
            return ZUniMemory::New<ZSaveGameTextBlock>();
        if (std::strcmp(pszName, "SaveLoadDisable") == 0)
            return ZUniMemory::New<ZSaveLoadDisable>();
        if (std::strcmp(pszName, "SaveCheck") == 0)
            return ZUniMemory::New<ZSaveCheck>();
        if (std::strcmp(pszName, "LimitSaves") == 0)
            return ZUniMemory::New<ZLimitSaves>();
        if (std::strcmp(pszName, "SaveGameCountTextBlock") == 0)
            return ZUniMemory::New<ZSaveGameCountTextBlock>();
        if (std::strcmp(pszName, "SetDifficultyLevel") == 0)
            return ZUniMemory::New<ZSetDifficultyLevel>();
        if (std::strcmp(pszName, "TextCredits") == 0)
            return ZUniMemory::New<ZTextCredits>();
        if (std::strcmp(pszName, "FadeGraphic") == 0)
            return ZUniMemory::New<ZFadeGraphic>();

        return nullptr;
    }
}
