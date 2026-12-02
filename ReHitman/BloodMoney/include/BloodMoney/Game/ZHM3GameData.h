#pragma once

#include <Glacier/ReGlacier.h>

#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3DifficultySettings.h>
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
#include <BloodMoney/Game/ZItemUpgradeSelector.h>


namespace Glacier
{
    class ZWINDOW;
    class ZPlayer;

}

namespace Hitman
{
    class ZHM3ActorMovesets;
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

    // Named counters are PC writes into the 0x9B3B38/0x10C snapshot.
    // Keep the profile-facing names as aliases, not independent counter copies.
    struct SLevelStats
    {
        union
        {
            uint8_t m_aOpaque00[0x20];
            struct
            {
                uint32_t m_lRatingScore;
                uint32_t m_eNoiseRating;
                uint32_t m_eViolenceRating;
                uint32_t m_eSpecialRating;
                uint32_t m_lNoise;
                uint32_t m_lViolence;
                uint32_t m_lCurrentLevel;
                uint32_t m_lShotsFired;
            };
        };
        int32_t m_iShotsHit; // +0x20
        int32_t m_iShotsMissed; // +0x24
        int32_t m_iHeadShots; // +0x28
        int32_t m_iCleanKills; // +0x2C
        int32_t m_iCleanTargetKills; // +0x30
        int32_t m_iAccidentKills; // +0x34
        union
        {
            uint8_t m_aOpaque38[0x08];
            struct { uint32_t m_lAlarms; uint32_t m_lWitnesses; };
        };
        int32_t m_iGuardsKilled; // +0x40
        union { uint8_t m_aOpaque44[0x04]; uint32_t m_lEnemiesSedated; };
        int32_t m_iGuardsHarmed; // +0x48
        union { uint8_t m_aOpaque4C[0x04]; uint32_t m_lEnemiesPushedToDeath; };
        union { uint32_t m_iPolicemenCleanedUp; int32_t m_iPolicemenKilled; }; // +0x50
        int32_t m_iPolicemenHarmed; // +0x54
        union { uint32_t m_iCiviliansCleanedUp; int32_t m_iCiviliansKilled; }; // +0x58
        int32_t m_iCiviliansHarmed; // +0x5C
        int32_t m_iVIPsKilled; // +0x60
        int32_t m_iVIPsHarmed; // +0x64
        union { uint8_t m_aOpaque68[0x04]; uint32_t m_lTargetsSniped; };
        int32_t m_iTargetsKilled; // +0x6C
        int32_t m_iTargetsHarmed; // +0x70
        union
        {
            uint8_t m_aOpaque74[0x18];
            struct
            {
                uint32_t m_lFiberwireKills;
                uint32_t m_lCloseCombatKills;
                EHM3ItemType m_ePreferredWeapon;
                uint32_t m_lPreferredWeaponKills;
                uint32_t m_lNoisyShots;
                uint32_t m_lNumSaves;
            };
        };
        union { int32_t m_iNonTargetsDiscovered; uint32_t m_lBodiesHidden; }; // +0x8C
        union
        {
            uint8_t m_aOpaque90[0x14];
            struct
            {
                uint32_t m_lDisguisesUsed;
                uint32_t m_lImpersonations;
                uint32_t m_lAgencyPickups;
                uint32_t m_lTime;
                uint32_t m_lMoney;
            };
        };
        uint32_t m_iSuitRetrieval; // +0xA4, a 32-bit nonzero test, not a bool
        union
        {
            uint8_t m_aOpaqueA8[0x44];
            struct
            {
                EHM3ItemType m_aTargetKilledWith[6]; // +0xA8
                uint32_t m_lStatisticC0;
                uint32_t m_lFriskFailed;
                uint32_t m_lGhostFailed;
                uint32_t m_lStatisticCC;
                uint32_t m_lBodiesFound;
                uint32_t m_lTargetBodiesFound;
                uint32_t m_lSedatedBodiesFound; // +0xD8, PC 0x6A90FF -> 0x9B3C10
                uint32_t m_lCoverBlown; // +0xDC, PC 0x5BE343 -> 0x9B3C14
                uint32_t m_lBloodTrailsFound; // +0xE0, PC 0x6A911F -> 0x9B3C18
                uint32_t m_lNotoriety;
                uint32_t m_lTotalNotoriety;
            };
        };
        union { uint32_t m_iTapeStolen; uint32_t m_lCaughtOnTape; }; // +0xEC
        union { uint8_t m_aOpaqueF0[0x04]; uint32_t m_lNotorietyReduction; };
        uint32_t m_iCustomWeapons; // +0xF4
        uint8_t m_aOpaqueF8[0x14];
    };

    RE_VERIFY_SIZE(SLevelStats, 0x10C);
    RE_VERIFY_OFFSET(SLevelStats, m_iPolicemenCleanedUp, 0x50);
    RE_VERIFY_OFFSET(SLevelStats, m_iCiviliansCleanedUp, 0x58);
    RE_VERIFY_OFFSET(SLevelStats, m_iSuitRetrieval, 0xA4);
    RE_VERIFY_OFFSET(SLevelStats, m_lSedatedBodiesFound, 0xD8);
    RE_VERIFY_OFFSET(SLevelStats, m_lCoverBlown, 0xDC);
    RE_VERIFY_OFFSET(SLevelStats, m_lBloodTrailsFound, 0xE0);
    RE_VERIFY_OFFSET(SLevelStats, m_lNotoriety, 0xE4);
    RE_VERIFY_OFFSET(SLevelStats, m_iCustomWeapons, 0xF4);

    struct SLevelLinkingDifficulty
    {
        union
        {
            uint8_t m_aOpaque00[0x20];
            struct
            {
                uint8_t m_aReserved00[8];
                uint32_t m_lCompletedLevels; // +0x08
                uint32_t m_lUnlockedLevels; // +0x0C
                int8_t m_aiPurchasedHints[13]; // +0x10, highest purchased hint per level
                uint8_t m_aReserved1D[3];
            };
        };
        int m_iLastCompletedLevel; // +0x20, PC 0x6B0890
        int m_iCurrentLevel; // +0x24, PC 0x6B0520
        union
        {
            uint8_t m_aOpaque28[0x08];
            struct { uint32_t m_iNumRecordedLevels; uint32_t m_lReserved2C; };
        };
        int m_iNumAvailableItems; // +0x30, PC 0x6B0260
        union
        {
            uint8_t m_aOpaque34[0xDAC];
            struct
            {
                uint32_t m_iMoney; // +0x34
                uint32_t m_iNotoriety; // +0x38
                union { uint32_t m_lReserved3C; uint32_t m_lSceneType; };
                SLevelStats m_aLevelStats[13]; // +0x40, PC 0x6B1420 / 0x6B14C0
                uint32_t m_lReservedDDC;
            };
        };
        sSuitcaseItem m_aAvailableItems[64]; // +0xDE0, PC 0x6B0260
        union
        {
            uint8_t m_aOpaque15E0[0x04];
            struct { bool m_bMissionPreviouslyCompleted; uint8_t m_aReserved15E1[3]; };
        };
        SLevelStats m_sStats; // +0x15E4
    };

    RE_VERIFY_SIZE(SLevelLinkingDifficulty, 0x16F0);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_iLastCompletedLevel, 0x20);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_iCurrentLevel, 0x24);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_aiPurchasedHints, 0x10);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_iNumAvailableItems, 0x30);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_aAvailableItems, 0xDE0);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_sStats, 0x15E4);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_lCompletedLevels, 0x08);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_iMoney, 0x34);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_iNotoriety, 0x38);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_aLevelStats, 0x40);
    RE_VERIFY_OFFSET(SLevelLinkingDifficulty, m_bMissionPreviouslyCompleted, 0x15E0);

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
        union
        {
            uint8_t m_aOpaque5C08[0x84];
            struct
            {
                bool m_bProfileFlag5C08;
                bool m_bNextSceneHideout;
                uint8_t m_aReserved5C0A[0x82];
            };
        };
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

    extern bool g_bAddDefaultWeapons; // PC 0x8183FC, process-wide startup seed gate

    class ZLevelLinking
    {
    public:
        ZLevelLinking();
        void Initialize(); // PC 0x6B1AC0, startup restoration
        void ResetProfile(); // PC 0x6B1980, no COM restoration
        void AddDefaultAvailableWeapons(); // PC 0x6B15A0
        void ReadGlobals();
        void Init(int iDifficulty, const char* pszProfileName, bool bResetProfile);
        void SetDifficulty(int iDifficulty);
        void WriteGlobals();
        uint32_t GetHitmanMoney() const;
        uint32_t GetHitmanTotalMoney() const;
        int GetAvailableItem(int itemType, struct sSuitcaseItem& item) const;
        bool GetSuitcaseItem(EHM3ItemType type, sSuitcaseItem& item) const; // PC 0x6B01B0
        bool PutItemInSuitcase(EHM3ItemType type); // PC 0x6B0F10
        bool RemoveItemFromSuitcase(EHM3ItemType type); // PC 0x6B0FA0
        bool GetFirstSuitcaseItem(sSuitcaseItem& item, bool reset = true, bool includeAvailable = false) const;
        bool GetNextSuitcaseItem(sSuitcaseItem& item, bool includeAvailable = false) const;
        bool GetAvailableItemByIndex(int index, sSuitcaseItem& item) const;
        int GetNumAvailableItems() const;
        int RemoveAvailableItem(EHM3ItemType type); // PC 0x6B0360
        bool IsGameInProgress() const;
        const char* GetNextLevelName(bool setCurrentLevel);
        bool AddAvailableItem(struct sSuitcaseItem item, bool updateAvailable);
        void IncMoney(int amount);
        bool IsHintPurchased(int8_t hint) const; // PC 0x6AFE80
        void PurchaseHint(int8_t hint); // PC 0x6AFE40
        bool IsProfileValid() const;
        bool IsCompleted(int levelIndex) const;
        void UnCompleteLevel(int8_t level); // PC 0x6AFFA0
        int GetSaveLimit() const; // PC 0x6B0680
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
        bool GetLevelStats(int level, SLevelStats& stats) const;
        bool GetLevelStats(const char* level, SLevelStats& stats) const;
        void RecordLevelStats(const SLevelStats& stats);
        void SetCurrentLevelStats(const SLevelStats& stats);
        bool IsLevelPreviouslyCompleted(int level) const;
        void IncNotoriety(int amount);
        uint32_t GetNotoriety() const;
        void FinishCurrentLevel();
        void SaveProfile();
        void GetControlBinding(int iIndex, int& iDevice, int& iControl) const;
        void SetControlBinding(int iIndex, int iDevice, int iControl, bool bSave);
        void ResetControlBindings(bool bResetToDefault);
        void ApplyControlBindings(); // PC 0x6B13E0, no revert or roster mutation

        EBriefingDetailType m_eBriefingDetailType; //0x0000
        void* m_pCom; //0x0004
        union
        {
            uint8_t m_Profile[24216]; // +0x0008, retained for existing profile serialization
            SLevelLinkingProfile m_sProfile; // +0x0008
            struct
            {
                uint8_t m_aSerializedProfile[24208];
                mutable int32_t m_iSuitcaseIterator; // +0x5E98, outside dataProfile
            };
        };
    }; //Size: 0x5EA0

    RE_VERIFY_SIZE(ZLevelLinking, 0x5EA0);
    RE_VERIFY_OFFSET(ZLevelLinking, m_eBriefingDetailType, 0x00);
    RE_VERIFY_OFFSET(ZLevelLinking, m_pCom, 0x04);
    RE_VERIFY_OFFSET(ZLevelLinking, m_Profile, 0x08);
    RE_VERIFY_OFFSET(ZLevelLinking, m_sProfile, 0x08);
    RE_VERIFY_OFFSET(ZLevelLinking, m_iSuitcaseIterator, 0x5E98);

    enum EDifficulty : uint32_t {
        eeROOKIE = 0,
        eNORMAL = 1,
        eEXPERT = 2,
        ePROFESSIONAL = 3,

        eMAX_VALUE = 4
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
        ZMoneySystem();
        bool LoadSettings();
        int GetCurrentTier() const;
        uint32_t UpgradePrice(int tier) const;
        int32_t GetDamageControlCost(const SLevelStats& stats) const;
        int32_t GetCustomWeaponsRetrievalCost(const SLevelStats& stats) const;
        int32_t GetSuitRetrievalCost(const SLevelStats& stats) const;
        int32_t GetTotalExpenses(const SLevelStats& stats) const;

        sPricesStruct m_sPrices;
    };
    RE_VERIFY_SIZE(ZMoneySystem, 0x1A4);
    RE_VERIFY_OFFSET(ZMoneySystem, m_sPrices, 0x00);
    RE_VERIFY_OFFSET(sPricesStruct, iTierPrices, 0x138);
    RE_VERIFY_OFFSET(sPricesStruct, iTierUpgradePrice, 0x14C);
    RE_VERIFY_OFFSET(sPricesStruct, iExtraBriefing, 0x160);
    RE_VERIFY_OFFSET(sPricesStruct, iNewIdentity, 0x1A0);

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
        static const char* GetRatingName(uint32_t violence, uint32_t noise, uint32_t special);
        static int32_t GetRatingBonus(uint32_t violence, uint32_t noise, uint32_t special);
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
        DECLARE_GEOM_CLASS(ZBloodTrail, 0x200456u);

        ZBloodTrail(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZBloodTrail() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void ClassInit2() override;
        void PostClassInit2() override;
        void CopyData(const Glacier::ZGEOM* source) override;

        int m_iTrailIndex;
        int m_iElementNr;
        bool m_bIsRegistered;
    };

    RE_VERIFY_SIZE(ZBloodTrail, 0x1C);
    RE_VERIFY_OFFSET(ZBloodTrail, m_iTrailIndex, 0x10);
    RE_VERIFY_OFFSET(ZBloodTrail, m_iElementNr, 0x14);
    RE_VERIFY_OFFSET(ZBloodTrail, m_bIsRegistered, 0x18);

    class ZTrailControl {
    public:
        ZTrailControl();
        virtual ~ZTrailControl();

        void RegisterItem(ZBloodTrail* trail);
        int GetElementByPointer(ZBloodTrail* trail);
        int GetTrailByPointer(ZBloodTrail* trail);
        ZBloodTrail* GetNextElementInTrail();
        void NextTrail();
        bool NextElement();
        void DeactivateElement(int trail, int element);
        void DeactivateTrail(ZBloodTrail* trail);
        void DeactivateTrail(int trail);

        struct ZBloodTrail* m_pTrails[5][5];
        bool m_bActiveElements[5][5];
        int m_bDecalIndex[5][5];
        bool m_bActiveTrails[5];
        uint8_t m_ElementCount; // PC +0xED, formerly compiler padding; m_NumElements stays at +0xEE.
        short m_NumElements;
        int m_currentTrail;
        int m_currentElement;
        int m_currentReadTrail;
        int m_currentReadElement;
    };

    static_assert(sizeof(ZTrailControl) == 0x100, "Bad size of ZTrailControl");
    RE_VERIFY_OFFSET(ZTrailControl, m_pTrails, 0x04);
    RE_VERIFY_OFFSET(ZTrailControl, m_bActiveElements, 0x68);
    RE_VERIFY_OFFSET(ZTrailControl, m_bDecalIndex, 0x84);
    RE_VERIFY_OFFSET(ZTrailControl, m_bActiveTrails, 0xE8);
    RE_VERIFY_OFFSET(ZTrailControl, m_ElementCount, 0xED);
    RE_VERIFY_OFFSET(ZTrailControl, m_NumElements, 0xEE);
    RE_VERIFY_OFFSET(ZTrailControl, m_currentTrail, 0xF0);
    RE_VERIFY_OFFSET(ZTrailControl, m_currentElement, 0xF4);
    RE_VERIFY_OFFSET(ZTrailControl, m_currentReadTrail, 0xF8);
    RE_VERIFY_OFFSET(ZTrailControl, m_currentReadElement, 0xFC);

    class ZHM3WeaponUpgrade;

    struct ZWeaponUpgradeUtils {
        ZWeaponUpgradeUtils();
        ~ZWeaponUpgradeUtils();
        bool GetNextEnabledUpgrade(EHM3ItemType itemType, EUpgradeType& upgrade, bool first);
        static const char* UpgradeTypeToName(EUpgradeType upgrade); // PC 0x6B21C0
        static int ItemTypeToWeaponType(EHM3ItemType itemType);
        static int GetUpgradeCategory(EUpgradeType upgrade);
        ZHM3WeaponUpgrade* GetUpgrade(EUpgradeType upgrade) const;
        ZHM3WeaponUpgrade* GetAbsUpgrade(EHM3ItemType itemType, int index) const;
        void Clear(EHM3ItemType itemType);
        void SetAvailableUpgrades(EHM3ItemType itemType);
        static bool IsBought(EHM3ItemType itemType, EUpgradeType upgrade);
        static bool IsEnabled(EHM3ItemType itemType, EUpgradeType upgrade);
        int GetUpgradeState(EUpgradeType upgrade) const;
        void PurchaseUpgrade(EHM3ItemType itemType, EUpgradeType upgrade);
        void EnableUpgrade(EHM3ItemType itemType, EUpgradeType upgrade);
        void DisableUpgrade(EHM3ItemType itemType, EUpgradeType upgrade);
        int32_t GetTotalUpgradeCostRecur(EUpgradeType upgrade, uint64_t& visited) const;
        bool IsAffordable(EUpgradeType upgrade) const;
        void Buy(EUpgradeType upgrade);
        void CreateCostString(Glacier::zstring& text, EUpgradeType upgrade) const;
        void GetNotBoughtDependentUpgrades(EUpgradeType upgrade, Glacier::ZStaticVector<EUpgradeType, 16>& result) const;
        void GetNotBoughtDependentUpgradesRecur(EUpgradeType upgrade, Glacier::ZStaticVector<EUpgradeType, 16>& result, uint64_t& visited) const;

        Glacier::REFTAB* m_pUpgradeList;
        uint32_t m_ALIGN4;
        unsigned long long m_lAvailableUpgradesMask;
        int m_lLastUpgrade;
        int m_lCurrentUpgrade;
        EHM3ItemType m_eCurrentSelectedItem;
        EUpgradeType m_eCurrentUpgrade;
    };

    static_assert(sizeof(ZWeaponUpgradeUtils) == 0x20, "Bad size of ZWeaponUpgradeUtils");

    // PC m_FriskGuards is REFTAB(16, 1): one key and one ZREF payload word.
    struct SFriskGuard
    {
        Glacier::ZREF m_rActor;
        Glacier::ZREF m_rFriskBox;
    };
    RE_VERIFY_SIZE(SFriskGuard, 0x8);
    RE_VERIFY_OFFSET(SFriskGuard, m_rActor, 0x0);
    RE_VERIFY_OFFSET(SFriskGuard, m_rFriskBox, 0x4);

    class ZHM3GameData final : public Glacier::ZGameData
    {
    public:
        // vtbl
        void Init() override;
        void PreFrameUpdate() override;
        void OnLevelChangeBegin() override;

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
        static void GiveDefaultWeapons(); // PC 0x69DD00
        void GetSuitcaseWeaponPrims(int& count, uint32_t* hashes) const override; // PC 0x69E510
        void GetAllPrims(Glacier::ZGROUP* group, int& count, uint32_t* hashes) const; // PC 0x69E380
        ZHM3LevelControl* GetLevelControl() const;
        // PC 0x69D880.
        EDifficulty GetDifficulty();
        SDifficultySettings GetDifficultySettings(); // PC 0x69D930
        // PC 0x69D9E0. Returns the REF of the elevator nearest to rID (Y ignored), or 0.
        Glacier::ZREF FindClosestElevator(Glacier::ZREF rID, float fMaxDist);
        const SFriskGuard* FindFriskGuard(Glacier::ZREF actor) const;
        Glacier::ZREF GetGuardsFriskBox(Glacier::ZREF actor) const; // PC 0x69DB80
        void GetClosestPoster(Glacier::ZREF reference, Glacier::ZREF& poster,
            Glacier::ZVector3& position); // PC 0x69E280
        Glacier::ZREF IsItemInElevator(Glacier::ZItem* item);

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
        ZHM3ActorMovesets* m_pActorMoveSets; // 0x697C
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
    RE_VERIFY_OFFSET(ZHM3GameData, m_LevelLinking, 0x0A58);
    RE_VERIFY_OFFSET(ZHM3GameData, m_Gui, 0x0A50);
    RE_VERIFY_OFFSET(ZHM3GameData, m_pActorMoveSets, 0x697C);
        RE_VERIFY_OFFSET(ZHM3GameData, m_rActorCommunication, 0x6990);
    RE_VERIFY_OFFSET(ZHM3GameData, m_pClothTracker, 0x699C);
    RE_VERIFY_OFFSET(ZHM3GameData, m_DialogControl, 0x69A8);
    RE_VERIFY_OFFSET(ZHM3GameData, m_pWeaponUpgradeUtils, 0x69C8);
    RE_VERIFY_OFFSET(ZHM3GameData, m_Elevators, 0x69AC);
    RE_VERIFY_OFFSET(ZHM3GameData, m_aExcluded, 0x6A50);
}
