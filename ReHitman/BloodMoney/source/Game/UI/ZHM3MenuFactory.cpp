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
#include <BloodMoney/Game/UI/Elements/ZBuildID.h>
#include <BloodMoney/Game/UI/Elements/ZGuiVoiceIndicator.h>
#include <BloodMoney/Game/UI/Elements/ZHM3DetailUpDown.h>
#include <BloodMoney/Game/UI/Elements/ZHM3DianaSpeech.h>
#include <BloodMoney/Game/UI/Elements/ZHM3HintButton.h>
#include <BloodMoney/Game/UI/Elements/ZHM3HintDetail.h>
#include <BloodMoney/Game/UI/Elements/ZLoadSceneReplay.h>
#include <BloodMoney/Game/UI/Elements/ZLoadSceneUncomplete.h>
#include <BloodMoney/Game/UI/Elements/ZMissingSpaceGameSizeTextBlock.h>
#include <BloodMoney/Game/UI/Elements/ZNavigatorGeneric.h>
#include <BloodMoney/Game/UI/Elements/ZProfileName.h>
#include <BloodMoney/Game/UI/Elements/ZSaveDeviceActions.h>
#include <BloodMoney/Game/UI/Elements/ZTextSliderGeneric.h>
#include <BloodMoney/Game/UI/Elements/ZLevelPerformance.h>
#include <BloodMoney/Game/UI/Elements/ZSaveLoadActions.h>
#include <BloodMoney/Game/UI/Elements/ZMissionActions.h>
#include <BloodMoney/Game/UI/Elements/ZBribeElements.h>
#include <BloodMoney/Game/UI/Elements/ZPostMissionElements.h>
#include <BloodMoney/Game/UI/Elements/ZHM3AdditionalControls.h>
#include <BloodMoney/Game/UI/Elements/ZWeaponUpgradeMenuActions.h>
#include <BloodMoney/Game/UI/Elements/ZShowVar.h>
#include <BloodMoney/Game/UI/Elements/ZUpgradeInfo.h>
#include <BloodMoney/Game/UI/Elements/ZWeaponDetails.h>
#include <BloodMoney/Game/UI/Elements/ZWeaponSelector.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineFriendsControls.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineStatisticsControls.h>
#include <BloodMoney/Game/UI/Elements/ZHM3InfoList.h>
#include <BloodMoney/Game/UI/Elements/ZWindowOnlineMissionDebrief.h>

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
        if (std::strcmp(pszName, "WindowOnlineMissionDebrief") == 0)
            return ZUniMemory::New<ZWindowOnlineMissionDebrief>(pMenuElements);
        if (std::strcmp(pszName, "BriefingStandalone") == 0)
            return ZUniMemory::New<ZBriefingStandalone>(pMenuElements);
        if (std::strcmp(pszName, "OnlineWindowFriends1000") == 0)
            return ZUniMemory::New<ZOnlineWindowFriends1000>(pMenuElements);
        if (std::strcmp(pszName, "OnlineWindowFriendsOperationInProgress") == 0)
            return ZUniMemory::New<ZOnlineWindowFriendsOperationInProgress>(pMenuElements);
        return nullptr;
    }

    Glacier::IGUIElement* ZHM3MenuFactory::GUIElementFactory(const char* pszName)
    {
        if (std::strcmp(pszName, "InfoList") == 0)
            return ZUniMemory::New<ZHM3InfoList>();
        if (std::strcmp(pszName, "ZTextBlockGeneric") == 0)
            return ZUniMemory::New<ZTextBlockGeneric>();
        if (std::strcmp(pszName, "ZDownLoadStatsErrorString") == 0)
            return ZUniMemory::New<ZDownLoadStatsErrorString>();
        if (std::strcmp(pszName, "OnlineWindow712.Overwrite") == 0)
            return ZUniMemory::New<ZOnlineWindow712Overwrite>();
        if (std::strcmp(pszName, "ZToggleStats") == 0)
            return ZUniMemory::New<ZToggleStats>();
        if (std::strcmp(pszName, "OnlineFriends1010.header") == 0)
            return ZUniMemory::New<ZOnlineFriends1010Header>();
        if (std::strcmp(pszName, "OnlineFriends1011.header") == 0)
            return ZUniMemory::New<ZOnlineFriends1011Header>();
        if (std::strcmp(pszName, "OnlineFriends1030.header") == 0)
            return ZUniMemory::New<ZOnlineFriends1030Header>();
        if (std::strcmp(pszName, "OnlineFriends1021.header") == 0)
            return ZUniMemory::New<ZOnlineFriends1021Header>();
        if (std::strcmp(pszName, "OnlineFriends1010.reply") == 0)
            return ZUniMemory::New<ZOnlineFriends1010Reply>();
        if (std::strcmp(pszName, "OnlineFriends1030.reply") == 0)
            return ZUniMemory::New<ZOnlineFriends1030Reply>();
        if (std::strcmp(pszName, "OnlineFriends1021.reply") == 0)
            return ZUniMemory::New<ZOnlineFriends1021Reply>();
        if (std::strcmp(pszName, "BootCheck") == 0)
            return ZUniMemory::New<ZBootCheck>();
        if (std::strcmp(pszName, "WeaponDetails") == 0)
            return ZUniMemory::New<ZWeaponDetails>();
        if (std::strcmp(pszName, "WeaponSelector") == 0)
            return ZUniMemory::New<ZWeaponSelector>();
        if (std::strcmp(pszName, "SelectedWeapons") == 0)
            return ZUniMemory::New<ZSelectedWeapons>();
        if (std::strcmp(pszName, "UpgradeInfo") == 0)
            return ZUniMemory::New<ZUpgradeInfo>();
        if (std::strcmp(pszName, "ShowVar") == 0)
            return ZUniMemory::New<ZShowVar>();
        if (std::strcmp(pszName, "Stat.ValueString") == 0)
            return ZUniMemory::New<ZMenuStatValueString>();
        if (std::strcmp(pszName, "WeaponUpgradeSelector") == 0)
            return ZUniMemory::New<ZWeaponUpgradeSelector>();
        if (std::strcmp(pszName, "ItemUpgradeSelector") == 0)
            return ZUniMemory::New<ZItemUpgradeSelector>();
        if (std::strcmp(pszName, "OpenUpgradeScreen") == 0)
            return ZUniMemory::New<ZOpenUpgradeScreen>();
        if (std::strcmp(pszName, "BuyUpgrade") == 0)
            return ZUniMemory::New<ZBuyUpgrade>();
        if (std::strcmp(pszName, "ResetWeaponDetails") == 0)
            return ZUniMemory::New<ZResetWeaponDetails>();
        if (std::strcmp(pszName, "NewButton") == 0)
            return ZUniMemory::New<ZNewButton>();
        if (std::strcmp(pszName, "ZContinueToNextMission") == 0)
            return ZUniMemory::New<ZContinueToNextMission>();
        if (std::strcmp(pszName, "LimitSaveGameTextBlock") == 0)
            return ZUniMemory::New<ZLimitSaveGameTextBlock>();
        if (std::strcmp(pszName, "EnterProfileNameConsole") == 0)
            return ZUniMemory::New<ZEnterProfileNameConsole>();
        if (std::strcmp(pszName, "ListBox") == 0)
            return ZUniMemory::New<ZListBox>();
        if (std::strcmp(pszName, "ZGuiNoterietyIndicator") == 0)
            return ZUniMemory::New<ZGuiNoterietyIndicator>();
        if (std::strcmp(pszName, "ZGuiToggleBribesCivi") == 0)
            return ZUniMemory::New<ZGuiToggleBribesCivi>();
        if (std::strcmp(pszName, "ZGuiToggleBribesPolice") == 0)
            return ZUniMemory::New<ZGuiToggleBribesPolice>();
        if (std::strcmp(pszName, "ZGuiToggleBribesIdentity") == 0)
            return ZUniMemory::New<ZGuiToggleBribesIdentity>();
        if (std::strcmp(pszName, "ZBribesNavigator") == 0)
            return ZUniMemory::New<ZBribesNavigator>();
        if (std::strcmp(pszName, "ZPostMissionTextBlock") == 0)
            return ZUniMemory::New<ZPostMissionTextBlock>();
        if (std::strcmp(pszName, "ZMissionBreakDown") == 0)
            return ZUniMemory::New<ZMissionBreakDown>();
        if (std::strcmp(pszName, "SaveGame") == 0)
            return ZUniMemory::New<ZGUISaveGame>();
        if (std::strcmp(pszName, "LoadGame") == 0)
            return ZUniMemory::New<ZGUILoadGame>();
        if (std::strcmp(pszName, "DeleteProfile") == 0)
            return ZUniMemory::New<ZDeleteProfile>();
        if (std::strcmp(pszName, "FormatMC") == 0)
            return ZUniMemory::New<ZFormatMC>();
        if (std::strcmp(pszName, "LoadGameCheck") == 0)
            return ZUniMemory::New<ZLoadGameCheck>();
        if (std::strcmp(pszName, "OnMCChange") == 0)
            return ZUniMemory::New<ZOnMCChange>();
        if (std::strcmp(pszName, "MissionCompleted") == 0)
            return ZUniMemory::New<ZMissionCompleted>();
        if (std::strcmp(pszName, "CompleteMission") == 0)
            return ZUniMemory::New<ZCompleteMission>();
        if (std::strcmp(pszName, "EnterGame") == 0)
            return ZUniMemory::New<ZEnterGame>();
        if (std::strcmp(pszName, "GraphicTier") == 0)
            return ZUniMemory::New<ZGraphicTier>();
        if (std::strcmp(pszName, "PressStart") == 0)
            return ZUniMemory::New<ZPressStart>();
        if (std::strcmp(pszName, "SelectController") == 0)
            return ZUniMemory::New<ZSelectController>();
        if (std::strcmp(pszName, "DefaultButton") == 0)
            return ZUniMemory::New<ZDefaultButton>();
        if (std::strcmp(pszName, "ResetActiveController") == 0)
            return ZUniMemory::New<ZResetActiveController>();
        if (std::strcmp(pszName, "DemoStartTraining") == 0)
            return ZUniMemory::New<ZDemoStartTraining>();
        if (std::strcmp(pszName, "LevelCompletedBeforeLoadNextScene") == 0)
            return ZUniMemory::New<ZLevelCompletedBeforeLoadNextScene>();
        if (std::strcmp(pszName, "CheckForNonConcealableWeapons") == 0)
            return ZUniMemory::New<ZCheckForNonConcealableWeapons>();
        if (std::strcmp(pszName, "ResetRenderDefault") == 0)
            return ZUniMemory::New<ZResetRenderDefault>();
        if (std::strcmp(pszName, "ZNavigatorGeneric") == 0)
            return ZUniMemory::New<ZNavigatorGeneric>();
        if (std::strcmp(pszName, "ZGuiVoiceIndicator") == 0)
            return ZUniMemory::New<ZGuiVoiceIndicator>();
        if (std::strcmp(pszName, "ZLevelPerformanceViolence") == 0)
            return ZUniMemory::New<ZLevelPerformanceViolence>();
        if (std::strcmp(pszName, "ZLevelPerformanceNoise") == 0)
            return ZUniMemory::New<ZLevelPerformanceNoise>();
        if (std::strcmp(pszName, "ProfileName") == 0)
            return ZUniMemory::New<ZProfileName>();
        if (std::strcmp(pszName, "DetailDown") == 0)
            return ZUniMemory::New<ZHM3DetailDown>();
        if (std::strcmp(pszName, "DetailUp") == 0)
            return ZUniMemory::New<ZHM3DetailUp>();
        if (std::strcmp(pszName, "HintButton") == 0)
            return ZUniMemory::New<ZHM3HintButton>();
        if (std::strcmp(pszName, "HintDetail") == 0)
            return ZUniMemory::New<ZHM3HintDetail>();
        if (std::strcmp(pszName, "DianaSpeech") == 0)
            return ZUniMemory::New<ZHM3DianaSpeech>();
        if (std::strcmp(pszName, "ZTextSliderGeneric") == 0)
            return ZUniMemory::New<ZTextSliderGeneric>();
        if (std::strcmp(pszName, "BuildID") == 0)
            return ZUniMemory::New<ZBuildID>();
        if (std::strcmp(pszName, "MissingSpaceGameSizeTextBlock") == 0)
            return ZUniMemory::New<ZMissingSpaceGameSizeTextBlock>();
        if (std::strcmp(pszName, "ResetMCChange") == 0)
            return ZUniMemory::New<ZResetMCChange>();
        if (std::strcmp(pszName, "ForceDeviceCheck") == 0)
            return ZUniMemory::New<ZForceDeviceCheck>();
        if (std::strcmp(pszName, "LoadSceneReplay") == 0)
            return ZUniMemory::New<ZLoadSceneReplay>();
        if (std::strcmp(pszName, "LoadSceneUncomplete") == 0)
            return ZUniMemory::New<ZLoadSceneUncomplete>();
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
