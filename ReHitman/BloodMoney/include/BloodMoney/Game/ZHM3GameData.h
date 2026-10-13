#pragma once

#include <Glacier/ReGlacier.h>

#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/SDifficultySettings.h>
#include <BloodMoney/Game/ZHM3BriefingControl.h>
#include <BloodMoney/Game/ZClothTracker.h>
#include <BloodMoney/Game/UI/ZOSD.h>

#include <Glacier/Data/ZGameData.h>
#include <Glacier/Data/ZGameStats.h>
#include <Glacier/ZSTL/ZArray.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZStaticVector.h>
#include <Glacier/ZSTL/STLport.h>
#include <Glacier/ZSTL/zstring.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/EventBase/ZBaseConRout.h>
#include <BloodMoney/Game/Items/EUpgradeType.h>


namespace Glacier
{
    class ZWINDOW;
    class ZPlayer;

}

namespace Hitman
{
    class ZHM3CameraEventCameraClass;
    class ZHM3DialogControl;
    class ZHM3MenuElements;
    class ZHitman3;
    class ZGui;
    class CIngameMap;
    class ZHM3WeaponUpgradeControl;
    class ZHM3CameraClass;
    class ZBoidSystem;

    class ZHM3GameStats : public Glacier::ZGameStats
    {
    public:
        int m_iShotsHit;  // +0xC
        int m_iShotCount; // +0x10
    };

    RE_VERIFY_OFFSET(ZHM3GameStats, m_iShotsHit, 0xC);
    RE_VERIFY_OFFSET(ZHM3GameStats, m_iShotCount, 0x10);

    enum EBriefingDetailType : int {
        eBriefingTypeNoType = 0,
        eBriefingTypeTarget = 1,
        eBriefingTypeRetrieve = 2,
        eBriefingTypeEscape = 3,
        eBriefingTypeDispose = 4,
        eBriefingTypeProtect = 5,
        eBriefingTypeOptional = 6
    };

    // Only PC-confirmed statistics are named; the remaining snapshot bytes stay opaque.
    struct SLevelStats
    {
        uint8_t m_aOpaque00[0x50];
        uint32_t m_iPolicemenCleanedUp; // +0x50
        uint8_t m_aOpaque54[0x04];
        uint32_t m_iCiviliansCleanedUp; // +0x58
        uint8_t m_aOpaque5C[0x48];
        uint32_t m_iSuitRetrieval; // +0xA4, a 32-bit nonzero test, not a bool
        uint8_t m_aOpaqueA8[0x4C];
        uint32_t m_iCustomWeapons; // +0xF4
        uint8_t m_aOpaqueF8[0x14];
    };

    RE_VERIFY_SIZE(SLevelStats, 0x10C);
    RE_VERIFY_OFFSET(SLevelStats, m_iPolicemenCleanedUp, 0x50);
    RE_VERIFY_OFFSET(SLevelStats, m_iCiviliansCleanedUp, 0x58);
    RE_VERIFY_OFFSET(SLevelStats, m_iSuitRetrieval, 0xA4);
    RE_VERIFY_OFFSET(SLevelStats, m_iCustomWeapons, 0xF4);

    struct SLevelLinkingDifficulty
    {
        uint8_t m_aOpaque00[0x15E4];
        SLevelStats m_sStats; // +0x15E4
    };

    RE_VERIFY_SIZE(SLevelLinkingDifficulty, 0x16F0);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_sStats, 0x15E4);

    struct SLevelLinkingBinding
    {
        int iDevice;
        int iControl;
    };

    RE_VERIFY_SIZE(SLevelLinkingBinding, 0x08);
    RE_VERIFY_OFFSET(SLevelLinkingBinding, iDevice, 0x00);
    RE_VERIFY_OFFSET(SLevelLinkingBinding, iControl, 0x04);

    struct SLevelLinkingProfile
    {
        char m_szName[0x40];
        SLevelLinkingDifficulty m_aDifficulties[4]; // +0x0040
        uint8_t m_aOpaque5C00[0x04];
        int m_iDifficulty; // +0x5C04
        uint8_t m_aOpaque5C08[0x84];
        SLevelLinkingBinding m_aBindings[32]; // +0x5C8C
        // Preserve the options payload and trailing profile bytes without interpreting them.
        uint8_t m_aOpaque5D8C[0x10C];
    };

    RE_VERIFY_SIZE(SLevelLinkingProfile, 0x5E98);
    RE_VERIFY_OFFSET(SLevelLinkingProfile, m_szName, 0x0000);
    RE_VERIFY_OFFSET(SLevelLinkingProfile, m_aDifficulties, 0x0040);
    RE_VERIFY_OFFSET(SLevelLinkingProfile, m_aOpaque5C00, 0x5C00);
    RE_VERIFY_OFFSET(SLevelLinkingProfile, m_iDifficulty, 0x5C04);
    RE_VERIFY_OFFSET(SLevelLinkingProfile, m_aBindings, 0x5C8C);
    RE_VERIFY_OFFSET(SLevelLinkingProfile, m_aOpaque5D8C, 0x5D8C);

    class ZLevelLinking
    {
    public:
        void Initialize();
        void Init(int iDifficulty, const char* pszProfileName, bool bResetProfile);
        void SetDifficulty(int iDifficulty);
        void WriteGlobals();
        uint32_t GetHitmanMoney() const;
        uint32_t GetHitmanTotalMoney() const;
        int GetAvailableItem(int itemType, struct sSuitcaseItem& item) const;
        bool AddAvailableItem(struct sSuitcaseItem item, bool updateAvailable);
        void IncMoney(int amount);
        bool IsProfileValid() const;
        bool IsCompleted(int levelIndex) const;
        int LevelNameToNum(const char* pszLevelName) const;
        static const char* LevelNumToName(int levelIndex);
        int GetCurrentLevelNum() const;
        const char* GetCurrentLevelName() const;
        int SetCurrentLevel(const char* pszLevelName);
        const char* PreparePreviousScene();
        Glacier::zstring GetNextSceneName();
        void ClearSuitcase();
        bool GetNextSceneHideout(bool bResetProfileState);
        void GetCurrentLevelStats(SLevelStats& stats) const;
        void GetControlBinding(int iIndex, int& iDevice, int& iControl) const;
        void SetControlBinding(int iIndex, int iDevice, int iControl, bool bSave);
        void ResetControlBindings(bool bResetToDefault);

        EBriefingDetailType m_eBriefingDetailType; //0x0000
        void* m_pCom; //0x0004
        union
        {
            uint8_t m_Profile[24216]; // +0x0008, retained for existing profile serialization
            SLevelLinkingProfile m_sProfile; // +0x0008
        };
    }; //Size: 0x5EA0

    RE_VERIFY_SIZE(ZLevelLinking, 0x5EA0);
    RE_VERIFY_OFFSET(ZLevelLinking, m_eBriefingDetailType, 0x00);
    RE_VERIFY_OFFSET(ZLevelLinking, m_pCom, 0x04);
    RE_VERIFY_OFFSET(ZLevelLinking, m_Profile, 0x08);
    RE_VERIFY_OFFSET(ZLevelLinking, m_sProfile, 0x08);

    enum EDifficulty : uint32_t {
        eeROOKIE = 0,
        eNORMAL = 1,
        eEXPERT = 2,
        ePROFESSIONAL = 3,

        eMAX_VALUE = 4
    };

    class ZDifficultySettings
    {
    public:
        SDifficultySettings aSettings[EDifficulty::eMAX_VALUE];
    };

    struct sPricesStruct {
        int iObjectivePrices[13][6];
        int iTierPrices[5];
        int iTierUpgradePrice[5];
        int iExtraBriefing;
        int iAdditionalInfo;
        int iPlaceClothbundle;
        int iPlaceHandgun;
        int iPlaceSilencedHandgun;
        int iPlaceSMG;
        int iPlaceExtraSyringes;
        int iDisablingAlarms;
        int iGuardsNotFrisking;
        int iRetrieveWeapons;
        int iReplacementSuit;
        int iInnocentDamageControl;
        int iPoliceDamageControl;
        int iRetrieveVideotapes;
        int iBribeInnocent;
        int iBribePolice;
        int iNewIdentity;
    };

    // Size: 0x1A4 (420 bytes)
    struct ZMoneySystem {
        int GetCurrentTier() const;
        uint32_t UpgradePrice(int tier) const;

        sPricesStruct m_sPrices;
    };

    struct sNotorietyModifiers {
        int iCaughtOnTapeDisguised;
        int iCaughtOnTapeNotDisguised;
        int iWitness1;
        int iWitness2;
        int iWitness3;
        int iWitness4;
        int iWitnessx;
        int iMaxWitnessesNormal;
        int iMaxWitnessesExpert;
        int iMaxWitnessesProfessional;
        int iBribeInnocent;
        int iBribePolice;
        int iNewIdentity;
    };

    struct ZNotorietySystem
    {
        sNotorietyModifiers m_sNotorietyModifiers;
    };

    static_assert(sizeof(ZNotorietySystem) == 52, "Bad size of ZNotorietySystem");

    struct ZRatingSystem
    {
        // There are nothing, all stored in static vars
    };

    enum EFriskOp : int
    {
        eeFriskOp_Attack = 0,
        eFriskOp_DefendAreaNormal = 1,
        eFriskOp_DefendAreaAggressive = 2,
        eFriskOp_TakeWeapons = 3
    };

    struct ZBloodTrail : public Glacier::ZSTDOBJ
    {
        int m_iTrailIndex;
        int m_iElementNr;
        bool m_bIsRegistered;
    };

    class ZTrailControl {
    public:
        virtual ~ZTrailControl();

        struct ZBloodTrail* m_pTrails[5][5];
        bool m_bActiveElements[5][5];
        int m_bDecalIndex[5][5];
        bool m_bActiveTrails[5];
        short m_NumElements;
        int m_currentTrail;
        int m_currentElement;
        int m_currentReadTrail;
        int m_currentReadElement;
    };

    static_assert(sizeof(ZTrailControl) == 0x100, "Bad size of ZTrailControl");

    struct ZWeaponUpgradeUtils {
        Glacier::REFTAB* m_pUpgradeList;
        uint32_t m_ALIGN4;
        unsigned long long m_lAvailableUpgradesMask;
        int m_lLastUpgrade;
        int m_lCurrentUpgrade;
        EHM3ItemType m_eCurrentSelectedItem;
        EUpgradeType m_eCurrentUpgrade;
    };

    static_assert(sizeof(ZWeaponUpgradeUtils) == 0x20, "Bad size of ZWeaponUpgradeUtils");

    class ZHM3GameData final : public Glacier::ZGameData
    {
    public:
        // vtbl

        // methods
        ZHM3GameData();
        ~ZHM3GameData();
        Glacier::TEnumID GetAmmoEnumId(const char* psName) override;
        // PC 0x69DFD0 thunk + 0x43B610 body: fills m_aExcluded[2].
        void InitExcludedAnimNames(uint32_t* pHandles) override;
        // PC 0x69E8E0: the m_aExcluded block IS the ZAnimExclude object.
        Glacier::ZAnimExclude* GetAnimExclude() override;
        // PC 0x69DBC0.
        void InitWeaponHandles(uint32_t* pHandles) override;
        ZHM3LevelControl* GetLevelControl() const;
        // PC 0x69D880.
        EDifficulty GetDifficulty();
        // PC 0x69D9E0. Returns the REF of the elevator nearest to rID (Y ignored), or 0.
        Glacier::ZREF FindClosestElevator(Glacier::ZREF rID, float fMaxDist);

        // members
        ZHitman3* m_Hitman3; //0x0A40
        Glacier::ZREF m_rPlayer; //0x0A44
        ZHM3LevelControl* m_LevelControl; //0x0A48
        ZOSD* m_OSD; //0x0A4C
        ZGui* m_Gui; //0x0A50
        CIngameMap* m_IngameMap; //0x0A54
        ZLevelLinking m_LevelLinking;
        ZHM3BriefingControl m_BriefingControl;
        Glacier::ZWINDOW* m_pZWindow;
        ZHM3WeaponUpgradeControl* m_pWeaponUgradeControl; //0x6970
        ZHM3CameraEventCameraClass* m_pEventCamera; //0x6974
        ZHM3CameraClass* m_pMainCamera; //0x6978
        int m_pActorMoveSets;
        ZDifficultySettings* m_pDifficultySettings;
        ZMoneySystem* m_pMoneySystem;
        ZNotorietySystem* m_pNororietySystem;
        ZRatingSystem* m_pRatingSystem;
        uint32_t m_rActorCommunication;
        uint32_t m_rFightController;
        uint32_t m_rCoverList;
        ZClothTracker* m_pClothTracker; //0x699C Created on demand by ZHitman3::OnActorBlowingHitmansCover
        uint32_t m_rActorFriskingHM;
        EFriskOp m_eFriskOperation; //0x69A0
        ZHM3DialogControl* m_DialogControl; //0x69A8
        Glacier::REFTAB m_Elevators;
        ZWeaponUpgradeUtils* m_pWeaponUpgradeUtils;
        Glacier::REFTAB m_FriskGuards;
        Glacier::REFTAB m_ItemTemplates;
        float m_fTension;
        float m_fTensionDelta;
        Glacier::ZGROUP* m_pBodyBagGroup;
        unsigned int* m_pTotalWeaponPrims;
        int m_lTotalWeaponPrimsCount;
        unsigned int* m_pUsedWeaponPrims;
        int m_lUsedWeaponPrimsCount;
        unsigned int* m_pBigWeaponPrims;
        int m_lBigWeaponPrimsCount;
        ZTrailControl* m_pTrailControl;
        int m_iPFBodyBagBoxTypeId;
        Glacier::REFTAB m_WantedPosts;
        bool m_bLoadError;
        bool m_bLoadErrorM00;
        bool m_bForceBriefingM00;
        bool m_pad6A4F;

        // Exclude-anim name sets. PC: four STLport trees ({header ptr, size,
        // compare} = 12 bytes each, 28-byte nodes); InitExcludedAnimNames fills
        // index 2 (PC 0x43B610 via the 0x69DFD0 vtable thunk).
        stlp::set<Glacier::zstring> m_aExcluded[4]; // 0x6A50

        uint8_t  m_bAnimContainerFlag;    // 0x6A80
        char     m_pad6A81;               // 0x6A81
        char     m_pad6A82;               // 0x6A82
        char     m_pad6A83;               // 0x6A83
        uint32_t m_alwaysZeroed;          // 0x6A84
    }; // Total size is 0x6A88 (27272)

    RE_VERIFY_SIZE(ZHM3GameData, 0x6A88);
    RE_VERIFY_OFFSET(ZHM3GameData, m_Hitman3, 0x0A40);
    RE_VERIFY_OFFSET(ZHM3GameData, m_Gui, 0x0A50);
    RE_VERIFY_OFFSET(ZHM3GameData, m_rActorCommunication, 0x6990);
    RE_VERIFY_OFFSET(ZHM3GameData, m_pClothTracker, 0x699C);
    RE_VERIFY_OFFSET(ZHM3GameData, m_DialogControl, 0x69A8);
    RE_VERIFY_OFFSET(ZHM3GameData, m_pWeaponUpgradeUtils, 0x69C8);
    RE_VERIFY_OFFSET(ZHM3GameData, m_aExcluded, 0x6A50);
}
