#include <Tests/EngineFixture.h>

#include <BloodMoney/Game/UI/Elements/ZButtonConfigurationList.h>
#include <BloodMoney/Game/UI/Elements/ZLoadGameList.h>
#include <BloodMoney/Game/UI/Elements/ZLoadProfile.h>
#include <BloodMoney/Game/UI/Elements/ZMissionActions.h>
#include <BloodMoney/Game/UI/Elements/ZQuitLevel.h>
#include <BloodMoney/Game/UI/Elements/ZHeader.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/Elements/ZSaveGameList.h>
#include <BloodMoney/Game/UI/Elements/ZWeaponSelector.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZHM3Options.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZItemUpgrades.h>
#include <BloodMoney/PC/ZSavePC.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Audio/IAudioUserOptions.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Com/CCOMFormat.h>
#include <Glacier/Com/CCOMTypeCast.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Data/ZScene.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Filesystem/ZSysFileWintel.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/Frame/ZCUSTOMFRAME.h>
#include <Glacier/GUI/ZSlider.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUIList.h>
#include <Glacier/GUI/XMLInterface/Elements/ZOption.h>
#include <Glacier/GUI/XMLInterface/Elements/ZCloseWindow.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUIGroup.h>
#include <Glacier/GUI/XMLInterface/Windows/ZStandardWindow.h>
#include <Glacier/GUI/ZWINOBJ.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>

#include <clocale>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <type_traits>

namespace Glacier
{
    extern CCOMTypeCast CCOMTypeTable[18];
}

namespace
{
    using GetCheckedSignature = bool (Glacier::ZListDataInterface::*)(int);
    static_assert(std::is_same_v<decltype(&Glacier::ZListDataInterface::GetChecked), GetCheckedSignature>,
        "PC GetChecked takes only the row index");

    template <typename T>
    class ScopedValue
    {
    public:
        ScopedValue(T& value, T replacement)
            : m_Value(value), m_Previous(value)
        {
            m_Value = replacement;
        }

        ~ScopedValue()
        {
            m_Value = m_Previous;
        }

    private:
        T& m_Value;
        T m_Previous;
    };

    // Some weapon-table pointers are still uninitialized by the game constructor.
    // Zero the backing storage using the project's placement mechanism.
    class ZeroInitializedGameData
    {
    public:
        ZeroInitializedGameData() : m_aStorage{}
        {
            znew_placement(&m_GameData);
        }

        ~ZeroInitializedGameData()
        {
            auto* menu = static_cast<Hitman::ZHM3MenuElements*>(m_GameData.m_pMenuElements);
            if (menu)
            {
                // These constructor-created objects are not released by the current
                // menu/factory destructors. Null the slots to remain safe if they are.
                if (menu->m_pHM3MenuFactory)
                {
                    auto*& online = menu->m_pHM3MenuFactory->m_pOnlineLevelStats;
                    ZUniMemory::Delete(static_cast<Hitman::ZOnlineLevelStats*>(online));
                    online = nullptr;
                }
                for (int i = 0; i < menu->m_iNumOfMenuFactories; ++i)
                {
                    auto*& factory = menu->m_apMenuFactory[i];
                    if (factory != menu->m_pStandardFactory && factory != menu->m_pHM3MenuFactory)
                    {
                        ZUniMemory::Delete(static_cast<Hitman::ZOnlineElements*>(factory));
                        factory = nullptr;
                    }
                }
            }
            m_GameData.~ZHM3GameData();
        }

        union
        {
            uint8_t m_aStorage[sizeof(Hitman::ZHM3GameData)];
            Hitman::ZHM3GameData m_GameData;
        };
    };

    class PoisonInitializedLevelLinking
    {
    public:
        PoisonInitializedLevelLinking()
        {
            std::memset(m_aStorage, 0xCD, sizeof(m_aStorage));
            znew_placement(&m_Linking);
        }

        ~PoisonInitializedLevelLinking() { m_Linking.~ZLevelLinking(); }

        union
        {
            uint8_t m_aStorage[sizeof(Hitman::ZLevelLinking)];
            Hitman::ZLevelLinking m_Linking;
        };
    };

    class LevelLinkingRegressionTest : public testing::Test
    {
    protected:
        LevelLinkingRegressionTest()
            : m_Com(m_Buffer, sizeof(m_Buffer)), m_Global(Glacier::g_pGlobalCOM, &m_Com)
        {
        }

        uint8_t m_Buffer[0x8000]{};
        Glacier::CGlobalCom m_Com;
        ScopedValue<Glacier::CGlobalCom*> m_Global;
        ScopedValue<bool> m_StartupSeed{Hitman::g_bAddDefaultWeapons, false};
    };

    class SaveInfoDouble : public Hitman::ZSavePC
    {
    public:
        int GetNumOfGameInfo() override { return m_iCount; }
        const Hitman::SGameInfo* GetGameInfo(int iIndex) override
        {
            m_iRequestedIndex = iIndex;
            return &m_Info;
        }
        void SetSaveGameSlot(int iSlot) override
        {
            ++m_iSlotWrites;
            m_iWrittenSlot = iSlot;
        }

        Hitman::SGameInfo m_Info;
        int m_iCount{3};
        int m_iRequestedIndex{-1};
        int m_iSlotWrites{};
        int m_iWrittenSlot{-1};
    };

    class MenuListRegressionTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            m_PreviousGameData = Glacier::g_pGameData;
            m_PreviousLoading = Hitman::ZHM3SaveBase::s_bLoadingSaveGame;
            m_PreviousKeepSave = Hitman::ZHM3SaveBase::s_bKeepSave;
            m_PreviousNumOfSaves = Hitman::ZHM3SaveBase::s_iNumOfSaves;
            for (int i = 0; i < 3; ++i)
                m_PreviousGameInfo[i] = Hitman::ZHM3SaveBase::s_aGameInfo[i];

            // EngineFixture owns the system interface and its engine-data member;
            // g_pEngineData is a macro dereferencing that interface, not a global.
            Tests::EngineFixture::SetUp();
            // ZHM3GameData constructs menu options, which require a configuration.
            // Keep its process-wide defaults intact; this empty instance needs no I/O.
            {
                ScopedValue<bool> defaults(Glacier::CConfiguration::m_bInitConfig, false);
                m_Configuration = ZUniMemory::New<Glacier::CConfiguration>();
            }
            SysInterface().m_pConfiguration = m_Configuration;
            m_Data = ZUniMemory::New<ZeroInitializedGameData>();
            GameData().m_LevelLinking.m_sProfile = {};

            for (auto& binding : GameData().m_LevelLinking.m_sProfile.m_aBindings)
            {
                binding.iDevice = -1;
                binding.iControl = -1;
            }
        }

        void TearDown() override
        {
            ZUniMemory::Delete(m_Data);
            m_Data = nullptr;
            Glacier::g_pGameData = m_PreviousGameData;
            Hitman::ZHM3SaveBase::s_bLoadingSaveGame = m_PreviousLoading;
            Hitman::ZHM3SaveBase::s_bKeepSave = m_PreviousKeepSave;
            Hitman::ZHM3SaveBase::s_iNumOfSaves = m_PreviousNumOfSaves;
            for (int i = 0; i < 3; ++i)
                Hitman::ZHM3SaveBase::s_aGameInfo[i] = m_PreviousGameInfo[i];
            // Options die with game data before their borrowed configuration does.
            if (m_Configuration)
            {
                SysInterface().m_pConfiguration = nullptr;
                ZUniMemory::Delete(m_Configuration);
                m_Configuration = nullptr;
            }
            Tests::EngineFixture::TearDown();
        }

        Hitman::ZHM3GameData& GameData() { return m_Data->m_GameData; }
        Hitman::ZMoneySystem& Money() { return *GameData().m_pMoneySystem; }
        Hitman::SLevelStats& Stats(int iDifficulty = 0)
        {
            return GameData().m_LevelLinking.m_sProfile.m_aDifficulties[iDifficulty].m_sStats;
        }
        void ExpectCell(Hitman::ZOnlineLevelStats& list, int row, int column, const char* expected)
        {
            SCOPED_TRACE(testing::Message() << "row=" << row << ", column=" << column);
            Glacier::zstring text("previous cell");
            list.GetCellText(row, column, text);
            EXPECT_STREQ(text.c_str(), expected);
        }


    private:
        ScopedValue<bool> m_StartupSeed{Hitman::g_bAddDefaultWeapons, false};
        ZeroInitializedGameData* m_Data{};
        Glacier::CConfiguration* m_Configuration{};
        Glacier::ZGameData* m_PreviousGameData{};
        bool m_PreviousLoading{};
        bool m_PreviousKeepSave{};
        int m_PreviousNumOfSaves{};
        Hitman::SGameInfo m_PreviousGameInfo[3];
    };

    class MoneyXMLFiles : public Glacier::ZSysFileWintel
    {
    public:
        int GetSize(const char* name, bool noBig) override
        {
            EXPECT_FALSE(noBig);
            if (std::strcmp(name, "DifficultySettings.xml") == 0)
            {
                ++DifficultySizeCalls;
                EXPECT_EQ(MoneySizeCalls, 0);
                return -1;
            }
            EXPECT_STREQ(name, "Money.xml");
            ++MoneySizeCalls;
            return Source ? static_cast<int>(std::strlen(Source)) : -1;
        }

        int Load(const char* name, void* data, int size, int offset, bool noBig) override
        {
            EXPECT_STREQ(name, "Money.xml");
            EXPECT_FALSE(noBig);
            EXPECT_EQ(offset, 0);
            ++MoneyLoadCalls;
            EXPECT_NE(Source, nullptr);
            if (!Source)
                return -1;
            EXPECT_EQ(size, static_cast<int>(std::strlen(Source)));
            std::memcpy(data, Source, size);
            return size;
        }

        const char* Source{};
        int MoneySizeCalls{};
        int MoneyLoadCalls{};
        int DifficultySizeCalls{};
    };

    class MoneySystemRegressionTest : public MenuListRegressionTest
    {
    protected:
        void SetUp() override
        {
            MenuListRegressionTest::SetUp();
            m_PreviousFiles = Glacier::g_pSysFile;
            m_Files = ZUniMemory::New<MoneyXMLFiles>();
            Glacier::g_pSysFile = m_Files;
            ASSERT_NE(GameData().m_pMoneySystem, nullptr);
        }

        void TearDown() override
        {
            ZUniMemory::Delete(m_Files);
            Glacier::g_pSysFile = m_PreviousFiles;
            MenuListRegressionTest::TearDown();
        }

        MoneyXMLFiles* m_Files{};

    private:
        Glacier::ZSysFile* m_PreviousFiles{};
    };

    class MoneyLevelChangeInput final : public Glacier::ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(Glacier::SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
        void ResetTables(bool clearKeys) override
        {
            EXPECT_TRUE(clearKeys);
            ++ResetCalls;
        }
        int ResetCalls{};
    };

    const struct MoneyPriceField
    {
        const char* Tag;
        int Hitman::sPricesStruct::* Field;
    } s_MoneyPriceFields[]{
        {"ExtraBriefing", &Hitman::sPricesStruct::iExtraBriefing},
        {"AdditionalInfo", &Hitman::sPricesStruct::iAdditionalInfo},
        {"PlaceClothbundle", &Hitman::sPricesStruct::iPlaceClothbundle},
        {"PlaceHandgun", &Hitman::sPricesStruct::iPlaceHandgun},
        {"PlaceSilencedHandgun", &Hitman::sPricesStruct::iPlaceSilencedHandgun},
        {"PlaceSMG", &Hitman::sPricesStruct::iPlaceSMG},
        {"PlaceExtraSyringes", &Hitman::sPricesStruct::iPlaceExtraSyringes},
        {"DisablingAlarms", &Hitman::sPricesStruct::iDisablingAlarms},
        {"GuardsNotFrisking", &Hitman::sPricesStruct::iGuardsNotFrisking},
        {"RetrieveWeapons", &Hitman::sPricesStruct::iRetrieveWeapons},
        {"ReplacementSuit", &Hitman::sPricesStruct::iReplacementSuit},
        {"InnocentDamageControl", &Hitman::sPricesStruct::iInnocentDamageControl},
        {"PoliceDamageControl", &Hitman::sPricesStruct::iPoliceDamageControl},
        {"RetrieveVideotapes", &Hitman::sPricesStruct::iRetrieveVideotapes},
        {"BribeInnocent", &Hitman::sPricesStruct::iBribeInnocent},
        {"BribePolice", &Hitman::sPricesStruct::iBribePolice},
        {"NewIdentity", &Hitman::sPricesStruct::iNewIdentity}
    };

    void ExpectMoneyPricesZero(const Hitman::sPricesStruct& prices)
    {
        for (const auto& level : prices.iObjectivePrices)
            for (int reward : level)
                EXPECT_EQ(reward, 0);
        for (int price : prices.iTierPrices)
            EXPECT_EQ(price, 0);
        for (int price : prices.iTierUpgradePrice)
            EXPECT_EQ(price, 0);
        for (const auto& field : s_MoneyPriceFields)
        {
            SCOPED_TRACE(field.Tag);
            EXPECT_EQ(prices.*field.Field, 0);
        }
    }

    class RecordingActionManager : public Glacier::ZActionManager
    {
    public:
        const char* GetSystemKeyName(const char*, bool firstKey) override
        {
            ++m_iSystemNameCalls;
            m_bAllFirstKey = m_bAllFirstKey && firstKey;
            return "";
        }
        const char* GetKeyName(const char*) override
        {
            ++m_iFallbackCalls;
            return m_pszKeyName;
        }
        void RevertToDefault() override { ++m_iResetCalls; }

        const char* m_pszKeyName{"fallback key"};
        int m_iSystemNameCalls{};
        int m_iFallbackCalls{};
        int m_iResetCalls{};
        bool m_bAllFirstKey{true};
    };

    static_assert(sizeof(Hitman::ZQuitLevel) == 0xA4);
    static_assert(sizeof(Hitman::ZQuitLevel) == sizeof(Hitman::ZLoadScene));
    static_assert(!std::has_virtual_destructor_v<Hitman::ZQuitLevel>);
    static_assert(sizeof(Hitman::ZHeader) == 0x80);
    static_assert(sizeof(Hitman::ZHeader) == sizeof(Glacier::ZTextBlock));
    static_assert(!std::has_virtual_destructor_v<Hitman::ZHeader>);

    template <typename T>
    class MenuElementOwner
    {
    public:
        explicit MenuElementOwner(T* element) : Element(element) {}
        ~MenuElementOwner() { ZUniMemory::Delete(Element); }
        MenuElementOwner(const MenuElementOwner&) = delete;
        MenuElementOwner& operator=(const MenuElementOwner&) = delete;
        T* const Element;
    };

    class HeaderLocale : public Glacier::ResourceCollection
    {
    public:
        const char* GetResourceText(const char* base, const char* key) override
        {
            Base = base;
            Key = key;
            ++Lookups;
            return "Localized {header}";
        }
        Glacier::zstring Base;
        Glacier::zstring Key;
        int Lookups{};
    };

    class HeaderText : public Glacier::ZWINGROUP
    {
    public:
        HeaderText() : ZWINGROUP("HeaderText", znew_placement(Glacier::ZGeomBuffer::Instance().AllocBaseGeom()))
        {
            m_pGroupFirst = m_pGroupLast = nullptr;
            m_NrAttachGeom = 0;
        }
        ~HeaderText() override { BaseGeom()->m_pExtraGeom = nullptr; }
        void SetText(const char* text) override { Text = text; ++Writes; }
        Glacier::zstring Text;
        int Writes{};
    };

    class MenuHeaderTest : public MenuListRegressionTest
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = Glacier::ZGeomBuffer::m_Instance;
            PreviousEvents = Glacier::ZEventBuffer::m_Instance;
            PreviousLists = Glacier::ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = Glacier::ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = Glacier::g_pGeomName;
            PreviousBase = Glacier::g_pBaseGeom;
            MenuListRegressionTest::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<Glacier::ZGeomBuffer>(
                sizeof(Glacier::ZBaseGeom) * 4, 4096, 512, 4096);
        }
        void TearDown() override
        {
            MenuListRegressionTest::TearDown();
            Glacier::ZGeomBuffer::m_Instance = PreviousBuffer;
            Glacier::ZEventBuffer::m_Instance = PreviousEvents;
            Glacier::ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            Glacier::ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            Glacier::g_pGeomName = PreviousName;
            Glacier::g_pBaseGeom = PreviousBase;
        }
        Glacier::ZGeomBuffer* PreviousBuffer{};
        Glacier::ZEventBuffer* PreviousEvents{};
        Glacier::ZGeomEventListBuffers* PreviousLists{};
        uint32_t PreviousDeleteType{};
        const char* PreviousName{};
        Glacier::ZBaseGeom* PreviousBase{};
    };

    class QuitFocusTarget : public Glacier::IGUIElement
    {
    public:
        bool SetFocus(bool) override { ++FocusCalls; return true; }
        int FocusCalls{};
    };

    class MenuControlListTest : public MenuListRegressionTest
    {
    protected:
        void SetUp() override
        {
            MenuListRegressionTest::SetUp();
            m_PreviousAction = Glacier::Action::instance;
            m_PreviousSequence = Glacier::ZActionManager::m_iSeq;
            // The recording double needs no mappings. The base constructor would
            // otherwise parse static camera bindings requiring real input devices.
            {
                ScopedValue<Glacier::Action::ZStaticBinds*> bindings(
                    Glacier::Action::ZStaticBinds::pFirst, nullptr);
                m_Action = ZUniMemory::New<RecordingActionManager>();
            }
            Glacier::Action::instance = m_Action;
        }
        void TearDown() override
        {
            ZUniMemory::Delete(m_Action);
            m_Action = nullptr;
            Glacier::Action::instance = m_PreviousAction;
            Glacier::ZActionManager::m_iSeq = m_PreviousSequence;
            MenuListRegressionTest::TearDown();
        }

        void InitializeSnapshot(Hitman::ZButtonConfigurationList& list)
        {
            for (auto& binding : list.m_aBindings)
            {
                binding.iDevice = -1;
                binding.iControl = -1;
            }
            list.m_iActivatedItem = 7;
            list.m_bSnapshotValid = true;
            list.FocusChanged(11);
        }
        void ExpectClosedState(Hitman::ZButtonConfigurationList& list)
        {
            EXPECT_FALSE(list.m_bCancel);
            EXPECT_FALSE(list.m_bResetToDefault);
            EXPECT_FALSE(list.m_bSnapshotValid);
            EXPECT_FALSE(list.m_bSkipClose);
            EXPECT_EQ(list.GetFocus(), 0);
            EXPECT_EQ(list.m_iActivatedItem, 7);
        }

        RecordingActionManager* m_Action{};

    private:
        Glacier::ZActionManager* m_PreviousAction{};
        int32_t m_PreviousSequence{};
    };

    class ProfileLocale : public Glacier::ResourceCollection
    {
    public:
        const char* GetResourceText(const char* base, const char* key) override
        {
            EXPECT_STREQ(base, "AllLevels/Interface");
            return key;
        }
    };

    class ProfileReadFiles : public Glacier::ZSysFileWintel
    {
    public:
        void* Open(const char* path) override
        {
            ++OpenCalls;
            EXPECT_NE(std::strstr(path, "\\23456\\Profile.pro"), nullptr);
            return this;
        }
        int ReadFrom(void* file, void* data, int size) override
        {
            EXPECT_EQ(file, this);
            EXPECT_EQ(size, sizeof(Source));
            if (size != sizeof(Source)) return 0;
            std::memcpy(data, Source, sizeof(Source));
            return sizeof(Source);
        }
        void Close(void* file) override { EXPECT_EQ(file, this); ++CloseCalls; }
        void* Create(const char*) override { ADD_FAILURE() << "Profile load must not write saved data"; return nullptr; }
        bool WriteTo(void*, void*, int) override { ADD_FAILURE() << "Profile load must not write saved data"; return false; }
        uint8_t Source[24208]{};
        int OpenCalls = 0;
        int CloseCalls = 0;
    };

    // Complete resolves even a null monitor through ZGeomBuffer::Instance().
    // Keep its geometry/event pools alive until the XML system and events die,
    // then restore the process-wide pools for other tests in the same process.
    class ScopedProfileCompletionPools
    {
    public:
        ScopedProfileCompletionPools() = default;

    private:
        ScopedValue<Glacier::ZGeomBuffer*> m_PreviousGeometry{Glacier::ZGeomBuffer::m_Instance, nullptr};
        ScopedValue<Glacier::ZEventBuffer*> m_PreviousEvents{Glacier::ZEventBuffer::m_Instance, nullptr};
        ScopedValue<Glacier::ZGeomEventListBuffers*> m_PreviousLists{Glacier::ZGeomEventList::m_pGeomEventListBuffers, nullptr};
        ScopedValue<uint32_t> m_PreviousDeleteType{Glacier::ZGeomBuffer::m_lDeleteGeomType,
            Glacier::ZGeomBuffer::m_lDeleteGeomType};
        Glacier::ZGeomBuffer m_Buffer{sizeof(Glacier::ZBaseGeom) * 4, 4096, 512, 4096};
    };

    class ProfileLoadCompletion : public Hitman::ZLoadProfile
    {
    public:
        using ZLoadProfile::Complete;
    };

    class ProfileSettingsSave : public SaveInfoDouble
    {
    public:
        void LoadSettings() override
        {
            EXPECT_EQ(Action->m_iResetCalls, 1);
            auto* mapping = Action->GetMapping("InventoryMenuOpen");
            EXPECT_EQ(mapping->m_iDeviceId, 2);
            EXPECT_EQ(mapping->m_iControlId, 3);
            m_pLevelLinking->m_sProfile.m_aBindings[20] = {4, 5};
            ++SettingsCalls;
        }
        RecordingActionManager* Action = nullptr;
        int SettingsCalls = 0;
    };

    // Use explicit instantiation rather than changing private to public: MSVC
    // decorates private member functions differently. No production API change.
    struct WeaponListAccess
    {
        using Member = void (Hitman::ZWeaponSelector::*)();
        friend Member GetBuildListMember(WeaponListAccess);
    };
    template <WeaponListAccess::Member Member>
    struct WeaponListMember
    {
        friend WeaponListAccess::Member GetBuildListMember(WeaponListAccess) { return Member; }
    };
    template struct WeaponListMember<&Hitman::ZWeaponSelector::BuildList>;

    class RosterProfileReadFiles : public ProfileReadFiles
    {
    public:
        void* Open(const char* path) override
        {
            // Exercise real ZSavePC::LoadSettings without consulting the host.
            if (std::strstr(path, "\\23456\\Settings.dat"))
            {
                ++SettingsOpenCalls;
                return nullptr;
            }
            return ProfileReadFiles::Open(path);
        }
        int SettingsOpenCalls{};
    };

    class SavedRosterMenuTest : public MenuControlListTest, public testing::WithParamInterface<int>
    {
    protected:
        template <typename T>
        static void Store(uint8_t* bytes, int offset, T value)
        {
            std::memcpy(bytes + offset, &value, sizeof(value));
        }

        static void ExpectBriefingList(Hitman::ZWeaponSelector& selector)
        {
            (selector.*GetBuildListMember(WeaponListAccess{}))();
            // Standard equipment (including fiberwire/coins) is implicit, not a
            // selectable briefing row. Type 12 keeps the non-custom section live.
            const int kinds[] = {0, 2, 2, 2, 2, 2, 1, 2};
            const int types[] = {0, 2, 7, 5, 6, 4, 0, 12};
            ASSERT_EQ(selector.m_iEntryCount, 8);
            for (int row = 0; row < 8; ++row)
            {
                SCOPED_TRACE(row);
                EXPECT_EQ(selector.m_aEntries[row].m_iKind, kinds[row]);
                EXPECT_EQ(static_cast<int>(selector.m_aEntries[row].m_eItemType), types[row]);
            }
        }

        void CheckSavedRoster(bool missingDefaults)
        {
            const int active = GetParam();
            SCOPED_TRACE(testing::Message() << "difficulty=" << active << ", missingDefaults=" << missingDefaults);
            ScopedProfileCompletionPools pools;
            uint8_t storage[0x8000]{};
            Glacier::CGlobalCom com(storage, sizeof(storage));
            ScopedValue<Glacier::CGlobalCom*> global(Glacier::g_pGlobalCOM, &com);
            ScopedValue<Glacier::ZSysFile*> previousFiles(Glacier::g_pSysFile, Glacier::g_pSysFile);
            RosterProfileReadFiles files;
            ProfileLocale locale;
            ScopedValue<Glacier::ResourceCollection*> resources(EngineData().m_pLocaleResources, &locale);

            // Literal native file offsets, never sizeof/offsetof a typed profile
            // or AddDefaultAvailableWeapons: a bad overlay must fail this fixture.
            std::memcpy(files.Source, "23456", 6);
            Store<int32_t>(files.Source, 0x5C04, active);
            for (int binding = 0; binding < 32; ++binding)
            {
                Store<int32_t>(files.Source, 0x5C8C + binding * 8, -1);
                Store<int32_t>(files.Source, 0x5C90 + binding * 8, -1);
            }
            const int types[] = {2, 7, 5, 6, 4, 265, 266, 1, 174, 9, 267, 8, 38, 61, 51, 54, 300, 12};
            for (int difficulty = 0; difficulty < 4; ++difficulty)
            {
                const int stride = difficulty * 0x16F0;
                Store<int32_t>(files.Source, stride + 0x64, difficulty + 1);
                Store<uint32_t>(files.Source, stride + 0x6C, 2); // selected count
                Store<uint32_t>(files.Source, stride + 0x74, 12345 + difficulty);
                int count = 0;
                for (int type : types)
                {
                    if (missingDefaults && difficulty == active && (type == 38 || type == 300))
                        continue;
                    const int record = stride + 0xE20 + count * 0x20;
                    Store<int32_t>(files.Source, record, type);
                    Store<int32_t>(files.Source, record + 4, 40 + difficulty * 100 + count);
                    const uint64_t mask = 0x1234567800000600ull
                        | (type == 265 ? 1ull : type == 267 ? 32ull : type == 174 ? 1160ull : 0ull);
                    Store<uint64_t>(files.Source, record + 8, mask);
                    Store<uint64_t>(files.Source, record + 0x10, 0xABCDEF0100004321ull + difficulty * 100 + count);
                    files.Source[record + 0x18] = type == 2 || type == 12;
                    std::memset(files.Source + record + 0x19, 0xA0 + difficulty, 7);
                    ++count;
                }
                Store<int32_t>(files.Source, stride + 0x70, count);
            }

            auto& linking = GameData().m_LevelLinking;
            std::strcpy(linking.m_sProfile.m_szName, "23456");
            auto* save = static_cast<Hitman::ZSavePC*>(
                static_cast<Hitman::ZHM3MenuElements*>(GameData().m_pMenuElements)->m_pSaveInterface);
            ASSERT_NE(save, nullptr);
            ASSERT_EQ(save->LoadProfile(true), 0);
            EXPECT_EQ(files.OpenCalls, 0);
            ASSERT_EQ(save->LoadProfile(false), 0);
            EXPECT_EQ(files.OpenCalls, 1);
            EXPECT_EQ(files.CloseCalls, 1);
            ASSERT_EQ(std::memcmp(linking.m_Profile, files.Source, sizeof(files.Source)), 0);
            EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);

            {
                Glacier::ZXMLGUISystem xml;
                xml.InitBaseConRout(&Glacier::ZXMLGUISystem::ZXMLGUISystem_Producer.m_Data);
                xml.m_bInsideUpdate = true;
                xml.m_iNumOfWindows = 0;
                xml.m_iNumOfTRCWindows = 0;
                ScopedValue<Glacier::ZXMLGUISystem*> gui(GameData().m_pMenuElements->m_pXMLGUISystem, &xml);
                EngineData().GetSceneCom()->SetVal("rLoadProfileMonitor", 0);
                ProfileLoadCompletion load;
                load.m_pSaveInterface = save;
                load.m_sWindow = "LoadedProfileWindow";
                load.Complete();
                EXPECT_EQ(m_Action->m_iResetCalls, 1);
                EXPECT_EQ(files.SettingsOpenCalls, 1);
                EXPECT_TRUE(xml.m_OpenWindowParams.bOpenWindow);
                EXPECT_STREQ(xml.m_OpenWindowParams.sWindow.c_str(), "LoadedProfileWindow");
            }
            ASSERT_EQ(std::memcmp(linking.m_Profile, files.Source, sizeof(files.Source)), 0);
            uint8_t published[24208]{};
            char* output = reinterpret_cast<char*>(published);
            ASSERT_EQ(com.GetVal("dataProfile", &output), sizeof(published));
            ASSERT_EQ(std::memcmp(published, files.Source, sizeof(published)), 0);

            // Recreate the owning game data as a scene transition does. The new
            // linking must restore COM; neither it nor the selector gets a copy
            // of the typed fixture or a manually injected roster.
            ScopedValue<Glacier::ZGameData*> previousGame(Glacier::g_pGameData, Glacier::g_pGameData);
            ZeroInitializedGameData scene;
            auto& restored = scene.m_GameData.m_LevelLinking;
            ASSERT_EQ(Glacier::g_pGameData, &scene.m_GameData);
            ASSERT_EQ(std::memcmp(restored.m_Profile, files.Source, sizeof(files.Source)), 0);
            ASSERT_EQ(restored.m_sProfile.m_iDifficulty, active);
            ASSERT_EQ(restored.GetCurrentLevelNum(), active + 1);
            EXPECT_TRUE(restored.IsProfileValid());
            EXPECT_EQ(restored.GetHitmanMoney(), 12345u + active);
            Hitman::ZWeaponSelector selector;
            ExpectBriefingList(selector);
            EXPECT_EQ(std::memcmp(restored.m_Profile, files.Source, sizeof(files.Source)), 0);

            Hitman::sSuitcaseItem item{};
            for (int type : {38, 300})
            {
                EXPECT_EQ(restored.GetAvailableItem(type, item) >= 0, !missingDefaults);
                EXPECT_FALSE(restored.GetSuitcaseItem(static_cast<Hitman::EHM3ItemType>(type), item));
            }
            Hitman::ZHM3GameData::GiveDefaultWeapons();

            // Only native default selections/count and the custom-weapon stats
            // may change. Exact raw comparison retains ammo, both 64-bit masks,
            // padding, roster order/count and every inactive difficulty.
            uint8_t expected[24208];
            std::memcpy(expected, files.Source, sizeof(expected));
            const int stride = active * 0x16F0;
            int count = 0;
            for (int type : types)
            {
                if (missingDefaults && (type == 38 || type == 300))
                    continue;
                const bool selected = type == 2 || type == 12 || type == 38 || type == 266 || type == 300
                    || type == 51 || type == 54 || type == 8 || type == 9 || type == 265 || type == 267 || type == 174;
                expected[stride + 0xE20 + count * 0x20 + 0x18] = selected;
                SCOPED_TRACE(type);
                ASSERT_EQ(restored.GetAvailableItem(type, item), count);
                EXPECT_EQ(item.m_eItemType, type);
                EXPECT_EQ(item.m_lNumAmmo, 40 + active * 100 + count);
                EXPECT_EQ(item.m_lUpgradeMask, 0x1234567800000600ull
                    | (type == 265 ? 1ull : type == 267 ? 32ull : type == 174 ? 1160ull : 0ull));
                EXPECT_EQ(item.m_lUpgradesAvailable, 0xABCDEF0100004321ull + active * 100 + count);
                EXPECT_EQ(item.m_bInSuitcase, selected);
                ++count;
            }
            Store<uint32_t>(expected, stride + 0x6C, missingDefaults ? 10 : 12);
            // Selected type 2 has mask 0x600. Native failed custom lookups retain
            // that last successful mask, so all five customization stats are 1.
            for (int stat : {0xFC, 0xF8, 0x108, 0x104})
                Store<uint32_t>(expected, stride + 0x80 + (active + 1) * 0x10C + stat, 1);
            EXPECT_EQ(std::memcmp(restored.m_Profile, expected, sizeof(expected)), 0);
            EXPECT_EQ(restored.GetNumAvailableItems(), missingDefaults ? 16 : 18);
            for (int type : {38, 300})
            {
                SCOPED_TRACE(type);
                EXPECT_EQ(restored.GetAvailableItem(type, item) >= 0, !missingDefaults);
                EXPECT_EQ(restored.GetSuitcaseItem(static_cast<Hitman::EHM3ItemType>(type), item), !missingDefaults);
            }
            ExpectBriefingList(selector);
            Hitman::ZHM3GameData::GiveDefaultWeapons();
            EXPECT_EQ(std::memcmp(restored.m_Profile, expected, sizeof(expected)), 0);
            EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);
            EXPECT_EQ(files.OpenCalls, 1);
            EXPECT_EQ(files.CloseCalls, 1);
            EXPECT_EQ(files.SettingsOpenCalls, 1);
        }
    };

    class MenuListValueTest : public testing::Test {};

    class UncheckedTextListData : public Glacier::ZListDataInterface
    {
    public:
        void GetCellText(int row, int column, Glacier::zstring& text) override
        {
            m_iRow = row;
            m_iColumn = column;
            text = "unchecked row";
        }
        void Begin() override {}
        int GetNumOfItems() override { return 2; }

        int m_iRow{-1};
        int m_iColumn{-1};
    };

    class MenuListGUIListTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            m_PreviousGeomBuffer = Glacier::ZGeomBuffer::m_Instance;
            m_PreviousDeleteType = Glacier::ZGeomBuffer::m_lDeleteGeomType;
            Tests::EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<Glacier::ZGeomBuffer>(
                sizeof(Glacier::ZBaseGeom) * 6, 4096, 512, 4096);
        }

        void TearDown() override
        {
            // Synthetic lists do not own their children; MakeGeom tracks each allocation.
            for (auto* geom : m_Geoms)
            {
                if (!geom)
                    continue;
                geom->BaseGeom()->SetParent(nullptr);
                geom->BaseGeom()->SetPrev(nullptr);
                geom->BaseGeom()->SetNext(nullptr);
                if (geom->IsDerivedFrom<Glacier::ZGROUP>())
                {
                    auto* group = static_cast<Glacier::ZGROUP*>(geom);
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
            }
            for (auto* geom : m_Geoms)
            {
                if (!geom)
                    continue;
                auto* base = geom->BaseGeom();
                // Extra objects use ZUniMemory; only the base slots belong to the pool.
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            Tests::EngineFixture::TearDown();
            Glacier::ZGeomBuffer::m_Instance = m_PreviousGeomBuffer;
            Glacier::ZGeomBuffer::m_lDeleteGeomType = m_PreviousDeleteType;
        }

        template <typename T>
        T* MakeGeom()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("menu-list-checked-order", base);
            if constexpr (std::is_base_of_v<Glacier::ZGROUP, T>)
            {
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
            }
            m_Geoms[m_iNumGeoms++] = geom;
            return geom;
        }

    private:
        Glacier::ZGEOM* m_Geoms[6]{};
        int m_iNumGeoms{};
        Glacier::ZGeomBuffer* m_PreviousGeomBuffer{};
        uint32_t m_PreviousDeleteType{};
    };

    class LogicalSliderFrame : public Glacier::ZCUSTOMFRAME
    {
    public:
        LogicalSliderFrame(const char* name, Glacier::ZBaseGeom* base)
            : ZCUSTOMFRAME(name, base)
        {
            m_aWidths[0] = 3;
            m_aWidths[1] = 0;
            m_aWidths[2] = 5;
            m_aHeights[0] = 2;
            m_aHeights[1] = 0;
            m_aHeights[2] = 4;
            m_lWidth = 72;
            m_lHeight = 10;
        }

        // Keep real SetOuterSize/GetOuterSize without requiring a render DLL.
        void CreateGeometry() override {}
    };

    class MenuListSliderTest : public MenuListGUIListTest
    {
    protected:
        Glacier::ZSlider* MakeSlider()
        {
            auto* slider = MakeGeom<Glacier::ZSlider>();
            slider->m_dwMin = 0;
            slider->m_dwMax = 100;
            slider->m_dwSteps = 101;
            slider->m_dwButtonWidth = 12;
            slider->m_fStepSize = -1.0f;
            slider->m_fSlideSize = 200.0f;
            return slider;
        }

        void LinkChildren(Glacier::ZSlider* slider, Glacier::ZGROUP* group,
            Glacier::ZWINOBJ* frame)
        {
            // Engine lists put groups first and non-groups last, linked through pool indices.
            slider->m_pGroupFirst = group->BaseGeom();
            slider->m_pGroupLast = frame->BaseGeom();
            slider->m_NrAttachGeom = 2;
            group->BaseGeom()->SetParent(slider->BaseGeom());
            group->BaseGeom()->SetNext(frame->BaseGeom());
            frame->BaseGeom()->SetParent(slider->BaseGeom());
            frame->BaseGeom()->SetPrev(group->BaseGeom());
        }
    };
}

TEST_F(MenuListRegressionTest, GameConstructorOwnsZeroedMoneyAndWeaponUpgradeUtils)
{
    ASSERT_NE(GameData().m_pMoneySystem, nullptr);
    EXPECT_NE(GameData().m_pWeaponUpgradeUtils, nullptr);
    ExpectMoneyPricesZero(Money().m_sPrices);
}

TEST_F(MenuListRegressionTest, MoneyConstructorClearsPoisonedStorage)
{
    class PoisonInitializedMoney
    {
    public:
        PoisonInitializedMoney()
        {
            std::memset(storage, 0xCD, sizeof(storage));
            znew_placement(&money);
        }
        ~PoisonInitializedMoney() { money.~ZMoneySystem(); }
        union
        {
            uint8_t storage[sizeof(Hitman::ZMoneySystem)];
            Hitman::ZMoneySystem money;
        };
    } owned;
    ExpectMoneyPricesZero(owned.money.m_sPrices);
}

TEST_F(MoneySystemRegressionTest, MoneyXMLLoadsEveryPriceTierAndObjective)
{
    Glacier::zstring xml("<Money>");
    for (int level = 0; level < 13; ++level)
    {
        Glacier::zstring fragment;
        fragment.format("<Level name=\"%s\">", Hitman::ZLevelLinking::LevelNumToName(level));
        xml.append(fragment.c_str(), fragment.length());
        for (int objective = 1; objective <= 6; ++objective)
        {
            fragment.format("<Objective number=\"%d\" reward=\"%d\"/>",
                objective, 1000 + level * 10 + objective);
            xml.append(fragment.c_str(), fragment.length());
        }
        xml.append("</Level>", 8);
    }
    for (int tier = 1; tier <= 5; ++tier)
    {
        Glacier::zstring fragment;
        fragment.format("<Tier number=\"%d\" value=\"%d\"><UpgradePrice value=\"%d\"/></Tier>",
            tier, tier * 100, tier * 7);
        xml.append(fragment.c_str(), fragment.length());
    }
    int price = 201;
    for (const auto& field : s_MoneyPriceFields)
    {
        Glacier::zstring fragment;
        fragment.format("<%s value=\"%d\"/>", field.Tag, price++);
        xml.append(fragment.c_str(), fragment.length());
    }
    xml.append("</Money>", 8);
    m_Files->Source = xml.c_str();

    ASSERT_TRUE(Money().LoadSettings());
    EXPECT_EQ(m_Files->MoneySizeCalls, 1);
    EXPECT_EQ(m_Files->MoneyLoadCalls, 1);
    const auto& prices = Money().m_sPrices;
    for (int level = 0; level < 13; ++level)
        for (int objective = 0; objective < 6; ++objective)
            EXPECT_EQ(prices.iObjectivePrices[level][objective], 1001 + level * 10 + objective);
    for (int tier = 0; tier < 5; ++tier)
    {
        EXPECT_EQ(prices.iTierPrices[tier], (tier + 1) * 100);
        EXPECT_EQ(prices.iTierUpgradePrice[tier], (tier + 1) * 7);
    }
    price = 201;
    for (const auto& field : s_MoneyPriceFields)
    {
        SCOPED_TRACE(field.Tag);
        EXPECT_EQ(prices.*field.Field, price++);
    }
}

TEST_F(MoneySystemRegressionTest, MoneyXMLPartialReloadPreservesOmittedFields)
{
    m_Files->Source =
        "<Money><Level name=\"M02\"><Objective number=\"6\" reward=\"600\"/></Level>"
        "<Tier number=\"1\" value=\"100\"><UpgradePrice value=\"10\"/></Tier>"
        "<Tier number=\"2\" value=\"200\"><UpgradePrice value=\"20\"/></Tier>"
        "<ExtraBriefing value=\"31\"/><NewIdentity value=\"99\"/></Money>";
    ASSERT_TRUE(Money().LoadSettings());
    m_Files->Source =
        "<Money><Level name=\"M02\"><Objective number=\"1\" reward=\"101\"/></Level>"
        "<Tier number=\"2\" value=\"250\"/><ExtraBriefing value=\"41\"/></Money>";
    ASSERT_TRUE(Money().LoadSettings());
    const auto& prices = Money().m_sPrices;
    EXPECT_EQ(prices.iObjectivePrices[6][0], 101);
    EXPECT_EQ(prices.iObjectivePrices[6][5], 600);
    EXPECT_EQ(prices.iTierPrices[0], 100);
    EXPECT_EQ(prices.iTierPrices[1], 250);
    EXPECT_EQ(prices.iTierUpgradePrice[0], 10);
    EXPECT_EQ(prices.iTierUpgradePrice[1], 20);
    EXPECT_EQ(prices.iExtraBriefing, 41);
    EXPECT_EQ(prices.iNewIdentity, 99);
    EXPECT_EQ(m_Files->MoneyLoadCalls, 2);
}

TEST_F(MoneySystemRegressionTest, MoneyXMLMissingAndEmptyFilesDoNotClearPrices)
{
    EXPECT_FALSE(Money().LoadSettings());
    ExpectMoneyPricesZero(Money().m_sPrices);
    m_Files->Source = "";
    EXPECT_FALSE(Money().LoadSettings());
    ExpectMoneyPricesZero(Money().m_sPrices);
    EXPECT_EQ(m_Files->MoneyLoadCalls, 0);

    m_Files->Source = "<Money><NewIdentity value=\"73\"/></Money>";
    ASSERT_TRUE(Money().LoadSettings());
    const auto saved = Money().m_sPrices;
    m_Files->Source = nullptr;
    EXPECT_FALSE(Money().LoadSettings());
    m_Files->Source = "";
    EXPECT_FALSE(Money().LoadSettings());
    EXPECT_EQ(std::memcmp(&saved, &Money().m_sPrices, sizeof(saved)), 0);
    m_Files->Source = "<Money/>";
    EXPECT_TRUE(Money().LoadSettings());
    EXPECT_EQ(std::memcmp(&saved, &Money().m_sPrices, sizeof(saved)), 0);
    EXPECT_EQ(m_Files->MoneySizeCalls, 6);
    EXPECT_EQ(m_Files->MoneyLoadCalls, 2);
}

TEST_F(MoneySystemRegressionTest, MoneyXMLMissingAttributesAndUnknownNamesFollowNativeRules)
{
    auto& prices = Money().m_sPrices;
    prices.iExtraBriefing = 91;
    prices.iAdditionalInfo = 92;
    prices.iNewIdentity = 93;
    prices.iTierPrices[0] = 94;
    prices.iTierUpgradePrice[0] = 95;
    for (int& reward : prices.iObjectivePrices[0])
        reward = 96;
    m_Files->Source =
        "<Money><Level name=\"m00\">"
        "<Objective number=\"1\"/><Objective number=\"2\" reward=\"nonnumeric\"/>"
        "<Objective number=\"3\" reward=\"-17\"/>"
        "<Objective reward=\"999\"/><Objective number=\"0\" reward=\"999\"/>"
        "<Objective number=\"7\" reward=\"999\"/><Objective number=\"-1\" reward=\"999\"/>"
        "</Level><Level name=\"not-a-level\"><Objective number=\"4\" reward=\"999\"/></Level>"
        "<Level><Objective number=\"5\" reward=\"999\"/></Level>"
        "<Tier number=\"1\"><UpgradePrice/></Tier>"
        "<Tier number=\"0\" value=\"999\"><UpgradePrice value=\"999\"/></Tier>"
        "<Tier number=\"6\" value=\"999\"><UpgradePrice value=\"999\"/></Tier>"
        "<Tier value=\"999\"><UpgradePrice value=\"999\"/></Tier>"
        "<ExtraBriefing/><AdditionalInfo value=\"nonnumeric\"/>"
        "<newidentity value=\"999\"/>"
        "<Unknown value=\"999\"/></Money>";
    ASSERT_TRUE(Money().LoadSettings());
    EXPECT_EQ(prices.iObjectivePrices[0][0], 0);
    EXPECT_EQ(prices.iObjectivePrices[0][1], 0);
    EXPECT_EQ(prices.iObjectivePrices[0][2], -17);
    for (int objective = 3; objective < 6; ++objective)
        EXPECT_EQ(prices.iObjectivePrices[0][objective], 96);
    EXPECT_EQ(prices.iTierPrices[0], 0);
    EXPECT_EQ(prices.iTierUpgradePrice[0], 0);
    for (int tier = 1; tier < 5; ++tier)
    {
        EXPECT_EQ(prices.iTierPrices[tier], 0);
        EXPECT_EQ(prices.iTierUpgradePrice[tier], 0);
    }
    EXPECT_EQ(prices.iExtraBriefing, 0);
    EXPECT_EQ(prices.iAdditionalInfo, 0);
    EXPECT_EQ(prices.iNewIdentity, 93);
    m_Files->Source = "<Money><NewIdentity Value=\"999\"/></Money>";
    ASSERT_TRUE(Money().LoadSettings());
    EXPECT_EQ(prices.iNewIdentity, 0);
}

TEST_F(MoneySystemRegressionTest, MoneyXMLPricesTruncateFloatingPointButRewardsUseAtoi)
{
    class ScopedNumericLocale
    {
    public:
        ScopedNumericLocale() : m_Previous(std::setlocale(LC_NUMERIC, nullptr))
        {
            std::setlocale(LC_NUMERIC, "C");
        }
        ~ScopedNumericLocale() { std::setlocale(LC_NUMERIC, m_Previous.c_str()); }
    private:
        Glacier::zstring m_Previous;
    } locale;
    m_Files->Source =
        "<Money><Level name=\"M01\"><Objective number=\"2tail\" reward=\"1e3\"/></Level>"
        "<Tier number=\"3tail\" value=\"123.875\"><UpgradePrice value=\"-17.875\"/></Tier>"
        "<ExtraBriefing value=\"1e3\"/><NewIdentity value=\"4294967297\"/></Money>";
    ASSERT_TRUE(Money().LoadSettings());
    EXPECT_EQ(Money().m_sPrices.iObjectivePrices[1][1], 1);
    EXPECT_EQ(Money().m_sPrices.iTierPrices[2], 123);
    EXPECT_EQ(Money().m_sPrices.iTierUpgradePrice[2], -17);
    EXPECT_EQ(Money().m_sPrices.iExtraBriefing, 1000);
    EXPECT_EQ(Money().m_sPrices.iNewIdentity, 1);
}

TEST_F(MoneySystemRegressionTest, MoneyXMLClosingTagsRetainCurrentLevelAndTier)
{
    m_Files->Source =
        "<Money><Level name=\"M13\"/><Objective number=\"6\" reward=\"123\"/>"
        "<Tier number=\"5\" value=\"500\"/><UpgradePrice value=\"55\"/></Money>";
    ASSERT_TRUE(Money().LoadSettings());
    EXPECT_EQ(Money().m_sPrices.iObjectivePrices[12][5], 123);
    EXPECT_EQ(Money().m_sPrices.iTierPrices[4], 500);
    EXPECT_EQ(Money().m_sPrices.iTierUpgradePrice[4], 55);
}

TEST_F(MoneySystemRegressionTest, LevelChangeLoadsConstructorOwnedMoneyWithoutMenuXML)
{
    // Keep the real virtual lifecycle, but exclude unrelated menu XML/resources.
    ScopedValue<Glacier::ZMenuElements*> menus(GameData().m_pMenuElements, nullptr);
    MoneyLevelChangeInput input;
    ScopedValue<Glacier::SysInput::ZInterface*> previousInput(Glacier::SysInput::instance, &input);
    auto* ownedMoney = GameData().m_pMoneySystem;
    auto* ownedUpgrades = GameData().m_pWeaponUpgradeUtils;
    m_Files->Source = "<Money><RetrieveWeapons value=\"71\"/></Money>";
    Glacier::ZGameData& runtime = GameData();
    runtime.OnLevelChangeBegin();
    EXPECT_EQ(GameData().m_pMoneySystem, ownedMoney);
    EXPECT_EQ(GameData().m_pWeaponUpgradeUtils, ownedUpgrades);
    EXPECT_EQ(Money().m_sPrices.iRetrieveWeapons, 71);
    EXPECT_EQ(m_Files->DifficultySizeCalls, 1);
    EXPECT_EQ(m_Files->MoneySizeCalls, 1);
    EXPECT_EQ(m_Files->MoneyLoadCalls, 1);
    EXPECT_EQ(input.ResetCalls, 1);
}

TEST_F(MoneySystemRegressionTest, CurrentTierWithConstructorZeroedThresholdsIsNativeMaximum)
{
    EXPECT_EQ(GameData().m_LevelLinking.GetHitmanTotalMoney(), 0u);
    EXPECT_EQ(Money().GetCurrentTier(), 4);
}

TEST_F(MoneySystemRegressionTest, CurrentTierUsesEarnedTotalAndNativeThresholdBoundaries)
{
    m_Files->Source =
        "<Money><Tier number=\"1\" value=\"9999\"/><Tier number=\"2\" value=\"100\"/>"
        "<Tier number=\"3\" value=\"200\"/><Tier number=\"4\" value=\"300\"/>"
        "<Tier number=\"5\" value=\"400\"/></Money>";
    ASSERT_TRUE(Money().LoadSettings());
    auto& profile = GameData().m_LevelLinking.m_sProfile;
    profile.m_iDifficulty = 2;
    auto& difficulty = profile.m_aDifficulties[2];
    difficulty.m_iMoney = 1000000;
    Stats(2).m_lMoney = 1000000;
    profile.m_aDifficulties[0].m_aLevelStats[0].m_lMoney = 1000000;
    struct Case { uint32_t Earned; int Tier; };
    const Case cases[]{
        {0, 0}, {99, 0}, {100, 1}, {101, 1}, {199, 1}, {200, 2}, {201, 2},
        {299, 2}, {300, 3}, {301, 3}, {399, 3}, {400, 4}, {401, 4}, {0xFFFFFFFFu, 4}
    };
    for (const auto& value : cases)
    {
        SCOPED_TRACE(value.Earned);
        difficulty.m_aLevelStats[0].m_lMoney = value.Earned / 2;
        difficulty.m_aLevelStats[12].m_lMoney = value.Earned - value.Earned / 2;
        EXPECT_EQ(GameData().m_LevelLinking.GetHitmanTotalMoney(), value.Earned);
        EXPECT_EQ(Money().GetCurrentTier(), value.Tier);
    }
    difficulty.m_aLevelStats[0].m_lMoney = 0xFFFFFFFFu;
    difficulty.m_aLevelStats[12].m_lMoney = 101;
    EXPECT_EQ(GameData().m_LevelLinking.GetHitmanTotalMoney(), 100u);
    EXPECT_EQ(Money().GetCurrentTier(), 1);
}

TEST_F(MenuListRegressionTest, ItemUpgradesUsePCDefinitionsAndPurchaseTheMatchingRosterItem)
{
    // PC constructor 0x67E9C0; exercise its data through the real provider API.
    struct Definition
    {
        int Type;
        int Bit;
        int Tier;
        const char* Name;
        const char* SmallIcon;
        const char* DisabledIcon;
        const char* EnabledIcon;
    };
    const Definition definitions[]{
        {265, 0, 0, "Painkillers", "MedicineSmall", "MedicineDisabled*", "MedicineEnabled*"},
        {266, 1, 0, "ImprovedBinocularOptics", "EquipmentSmall", "EquipmentDisabled*", "EquipmentEnabled*"},
        {1, 2, 0, "ImprovedLockPick", "KeySmall", "KeyDisabled*", "KeyEnabled*"},
        {174, 3, 1, "KevlarVest", "EquipmentSmall", "EquipmentDisabled*", "EquipmentEnabled*"},
        {9, 4, 1, "EnhancedBombRemote", "EquipmentSmall", "EquipmentDisabled*", "EquipmentEnabled*"},
        {267, 5, 2, "Adrenaline", "MedicineSmall", "MedicineDisabled*", "MedicineEnabled*"},
        {174, 7, 2, "FlakVest", "EquipmentSmall", "EquipmentDisabled*", "EquipmentEnabled*"},
        {8, 6, 2, "ExtraBomb", "EquipmentSmall", "EquipmentDisabled*", "EquipmentEnabled*"},
        {1, 8, 3, "CrattSchultzLockPick", "KeySmall", "KeyDisabled*", "KeyEnabled*"},
        {61, 9, 3, "FoilPaddedSafeSuitcase", "EquipmentSmall", "EquipmentDisabled*", "EquipmentEnabled*"},
        {174, 10, 4, "FlexibleFlakVest", "EquipmentSmall", "EquipmentDisabled*", "EquipmentEnabled*"},
    };
    auto& linking = GameData().m_LevelLinking;
    linking.AddDefaultAvailableWeapons();
    Hitman::sSuitcaseItem item{};
    ASSERT_EQ(linking.GetAvailableItem(3, item), -1);
    ASSERT_GE(linking.GetAvailableItem(1, item), 0);
    for (int tier = 0; tier < 5; ++tier)
        Money().m_sPrices.iTierUpgradePrice[tier] = (tier + 1) * 100;
    ASSERT_EQ(Money().GetCurrentTier(), 4);
    Hitman::ZItemUpgrades upgrades;
    ASSERT_EQ(upgrades.GetSize(), 11);
    auto& difficulty = linking.m_sProfile.m_aDifficulties[0];
    for (int index = 0; index < upgrades.GetSize(); ++index)
    {
        const auto& expected = definitions[index];
        SCOPED_TRACE(expected.Name);
        for (int i = 0; i < difficulty.m_iNumAvailableItems; ++i)
        {
            difficulty.m_aAvailableItems[i].m_lUpgradeMask = 0;
            difficulty.m_aAvailableItems[i].m_lUpgradesAvailable = 0;
        }
        difficulty.m_iMoney = 100000;
        EXPECT_EQ(upgrades.GetTier(index), expected.Tier);
        EXPECT_STREQ(upgrades.GetName(index).c_str(), expected.Name);
        EXPECT_STREQ(upgrades.GetSmallIcon(index).c_str(), expected.SmallIcon);
        EXPECT_EQ(upgrades.GetState(index), 0);
        EXPECT_STREQ(upgrades.GetIconName(index).c_str(), expected.DisabledIcon);
        upgrades.Select(index);
        ASSERT_GE(linking.GetAvailableItem(expected.Type, item), 0);
        const uint64_t mask = uint64_t(1) << expected.Bit;
        EXPECT_EQ(item.m_lUpgradeMask, mask);
        EXPECT_EQ(item.m_lUpgradesAvailable, mask);
        EXPECT_EQ(linking.GetHitmanMoney(), 100000u - (expected.Tier + 1) * 100u);
        EXPECT_EQ(upgrades.GetState(index), 2);
        EXPECT_STREQ(upgrades.GetIconName(index).c_str(), expected.EnabledIcon);
        const auto money = linking.GetHitmanMoney();
        upgrades.Select(index);
        EXPECT_EQ(linking.GetHitmanMoney(), money);
        for (int i = 0; i < difficulty.m_iNumAvailableItems; ++i)
            if (difficulty.m_aAvailableItems[i].m_eItemType != expected.Type)
            {
                EXPECT_EQ(difficulty.m_aAvailableItems[i].m_lUpgradeMask, 0u);
                EXPECT_EQ(difficulty.m_aAvailableItems[i].m_lUpgradesAvailable, 0u);
            }
    }
}

TEST_F(MenuListRegressionTest, ItemUpgradeExclusionsUseSharedLockpickAndVestRecords)
{
    auto& linking = GameData().m_LevelLinking;
    linking.AddDefaultAvailableWeapons();
    Hitman::ZItemUpgrades upgrades;
    struct Exclusion { int Type; uint64_t Available; int Index; int State; };
    const Exclusion cases[]{
        {1, uint64_t(1) << 2, 2, 2},
        {1, uint64_t(1) << 2, 8, 0},
        {1, uint64_t(1) << 8, 2, 1},
        {1, uint64_t(1) << 8, 8, 2},
        {174, uint64_t(1) << 3, 3, 2},
        {174, uint64_t(1) << 7, 3, 1},
        {174, uint64_t(1) << 10, 3, 1},
        {174, (uint64_t(1) << 3) | (uint64_t(1) << 7), 3, 1},
        {174, uint64_t(1) << 7, 6, 2},
        {174, uint64_t(1) << 10, 6, 1},
        {174, uint64_t(1) << 10, 10, 2},
    };
    for (const auto& value : cases)
    {
        SCOPED_TRACE(testing::Message() << "index=" << value.Index << ", mask=" << value.Available);
        Hitman::sSuitcaseItem item{};
        ASSERT_GE(linking.GetAvailableItem(value.Type, item), 0);
        item.m_lUpgradeMask = 0; // State reads availability, not equipped bits.
        item.m_lUpgradesAvailable = value.Available;
        ASSERT_TRUE(linking.AddAvailableItem(item, true));
        EXPECT_EQ(upgrades.GetState(value.Index), value.State);
    }
}

TEST_F(MenuListRegressionTest, ItemUpgradeCardsWrapEveryFocusAndRespectPCTiers)
{
    GameData().m_LevelLinking.AddDefaultAvailableWeapons();
    Hitman::ZItemUpgrades upgrades;
    // SetupGraphics(0x67FDD0) requests six raw indices from focus-2, or
    // focus-3 for a left move (including a subsequent nonmoving refresh).
    for (int focus = 0; focus < upgrades.GetSize(); ++focus)
        for (int start : {focus - 2, focus - 3})
            for (int card = 0; card < 6; ++card)
            {
                const int index = start + card;
                const int wrapped = (index + upgrades.GetSize()) % upgrades.GetSize();
                SCOPED_TRACE(testing::Message() << "focus=" << focus << ", index=" << index);
                EXPECT_EQ(upgrades.GetTier(index), upgrades.GetTier(wrapped));
                EXPECT_EQ(upgrades.GetState(index), 0);
                EXPECT_STREQ(upgrades.GetIconName(index).c_str(), upgrades.GetIconName(wrapped).c_str());
            }
    for (int tier = 1; tier < 5; ++tier)
        Money().m_sPrices.iTierPrices[tier] = 1000;
    ASSERT_EQ(Money().GetCurrentTier(), 0);
    for (int index = 0; index < 3; ++index)
        EXPECT_EQ(upgrades.GetState(index), 0);
    for (int index = 3; index < upgrades.GetSize(); ++index)
    {
        SCOPED_TRACE(index);
        EXPECT_EQ(upgrades.GetState(index), 4);
    }
    EXPECT_STREQ(upgrades.GetIconName(2).c_str(), "KeyDisabled*");
    EXPECT_STREQ(upgrades.GetIconName(5).c_str(), "MedicineUnattainable*");
}

TEST_F(MenuListRegressionTest, HeaderFactoryCreatesConcreteTextBlockWithAuthoredParams)
{
    auto* menu = static_cast<Hitman::ZHM3MenuElements*>(GameData().m_pMenuElements);
    ASSERT_EQ(menu->m_pHM3MenuFactory->GUIElementFactory("header"), nullptr);
    MenuElementOwner<Hitman::ZHeader> owned(static_cast<Hitman::ZHeader*>(
        menu->m_pHM3MenuFactory->GUIElementFactory("Header")));
    auto* header = owned.Element;
    ASSERT_NE(header, nullptr);
    const char* params[]{"Font", "Header", "X", "25", "Y", "18", nullptr};
    header->readParams(params, menu);
    EXPECT_TRUE(header->m_sText.empty());
    EXPECT_EQ(header->m_eFontType, Glacier::FT_HEADER);
    EXPECT_FLOAT_EQ(header->m_v2Pos.x, 25.0f);
    EXPECT_FLOAT_EQ(header->m_v2Pos.y, 18.0f);
    EXPECT_EQ(header->m_iWidth, 400);
    EXPECT_EQ(header->m_iLineSpace, 0);
    EXPECT_EQ(header->m_pWinGroupText, nullptr);

    // The XML <Header> group tag is a separate factory path, not a type alias.
    MenuElementOwner<Glacier::ZGUIGroup> group(static_cast<Glacier::ZGUIGroup*>(menu->CreateMisc("Header")));
    ASSERT_NE(group.Element, nullptr);
    EXPECT_EQ(group.Element->GetGroup().size(), 0u);
}

TEST_F(MenuHeaderTest, GraphicTierSetupUsesConstructorOwnedMoneyThroughRealResourceManager)
{
    class GraphicResources final : public HeaderText
    {
    public:
        Glacier::ZGEOM* FindGeom(const char* name, Glacier::ZBaseGeom*) override
        {
            RequestedName = name;
            ++Lookups;
            return Graphic;
        }
        void AttachGeom(Glacier::ZGEOM* geom, bool calcMinMax) override
        {
            EXPECT_EQ(geom, Graphic);
            EXPECT_TRUE(calcMinMax);
            ++Attachments;
            // Stack-owned empty graphics need no hierarchy or rendering resources.
        }
        HeaderText* Graphic{};
        Glacier::zstring RequestedName;
        int Lookups{};
        int Attachments{};
    } resources;
    HeaderText graphic;
    resources.Graphic = &graphic;
    Glacier::ZResourceManager manager{};
    manager.m_pWinGroupGraphic = &resources;
    ASSERT_NE(GameData().m_pMoneySystem, nullptr);
    auto* ownedMoney = GameData().m_pMoneySystem;
    Hitman::ZGraphicTier element;
    const char* params[]{"Tier1", "TierGraphic1", "Tier2", "TierGraphic2",
        "Tier3", "TierGraphic3", "Tier4", "TierGraphic4", "Tier5", "TierGraphic5", nullptr};
    element.readParams(params, GameData().m_pMenuElements);
    float position[]{12.0f, 34.0f};

    // Native zero thresholds select tier five even before Money.xml is loaded.
    const auto initial = element.Setup(position, &manager, &resources);
    EXPECT_STREQ(resources.RequestedName.c_str(), "TierGraphic5");
    EXPECT_STREQ(element.m_sGraphic.c_str(), "TierGraphic5");
    EXPECT_EQ(element.m_pGraphicGroup, &graphic);
    EXPECT_FLOAT_EQ(initial.m_fSizeX, 0.0f);
    EXPECT_FLOAT_EQ(initial.m_fSizeY, 0.0f);
    element.ReleaseResources(&manager);
    EXPECT_EQ(element.m_pGraphicGroup, nullptr);

    for (int tier = 0; tier < 5; ++tier)
        Money().m_sPrices.iTierPrices[tier] = tier * 100;
    auto& difficulty = GameData().m_LevelLinking.m_sProfile.m_aDifficulties[0];
    difficulty.m_iMoney = 0; // Available cash is not the tier's earned-total input.
    difficulty.m_aLevelStats[0].m_lMoney = 200;
    element.Setup(position, &manager, &resources);
    EXPECT_STREQ(resources.RequestedName.c_str(), "TierGraphic3");
    EXPECT_STREQ(element.m_sGraphic.c_str(), "TierGraphic3");
    EXPECT_EQ(element.m_pGraphicGroup, &graphic);
    EXPECT_EQ(GameData().m_pMoneySystem, ownedMoney);
    EXPECT_EQ(resources.Lookups, 2);
    EXPECT_EQ(resources.Attachments, 3);
    element.ReleaseResources(&manager);
    EXPECT_EQ(element.m_pGraphicGroup, nullptr);
    EXPECT_EQ(resources.Attachments, 4);
}

TEST_F(MenuHeaderTest, HeaderUsesCurrentTopQuitWindowNameOnEveryTextRefresh)
{
    auto* menu = static_cast<Hitman::ZHM3MenuElements*>(GameData().m_pMenuElements);
    MenuElementOwner<Hitman::ZHeader> owned(static_cast<Hitman::ZHeader*>(
        menu->m_pHM3MenuFactory->GUIElementFactory("Header")));
    ASSERT_NE(owned.Element, nullptr);
    HeaderLocale locale;
    ScopedValue<Glacier::ResourceCollection*> previousLocale(EngineData().m_pLocaleResources, &locale);
    Glacier::ZXMLGUISystem gui;
    gui.InitBaseConRout(&Glacier::ZXMLGUISystem::ZXMLGUISystem_Producer.m_Data);
    ScopedValue<Glacier::ZXMLGUISystem*> previousGUI(menu->m_pXMLGUISystem, &gui);
    Glacier::ZStandardWindow ingame(menu);
    Glacier::ZStandardWindow quit(menu);
    ingame.SetName("IngameMenu");
    gui.m_apWindowStack[0] = &ingame;
    gui.m_apWindowStack[1] = &quit;
    gui.m_iNumOfWindows = 2;
    HeaderText text;
    owned.Element->m_pWinGroupText = &text;
    Glacier::ZTextBlock* header = owned.Element;
    for (const char* name : {"QuitGameConfirmationDialog", "QuitGameDialog"})
    {
        quit.SetName(name);
        header->SetText();
        EXPECT_STREQ(locale.Base.c_str(), "AllLevels/Interface/Headers");
        EXPECT_STREQ(locale.Key.c_str(), name);
        // Header writes locale output directly, unlike ZTextBlock's brace removal.
        EXPECT_STREQ(text.Text.c_str(), "Localized {header}");
    }
    EXPECT_EQ(locale.Lookups, 2);
    EXPECT_EQ(text.Writes, 2);
    owned.Element->m_pWinGroupText = nullptr;
}

TEST_F(MenuHeaderTest, HeaderExplicitTextUsesInterfaceLocaleWithoutAnyTopWindow)
{
    HeaderLocale locale;
    ScopedValue<Glacier::ResourceCollection*> previousLocale(EngineData().m_pLocaleResources, &locale);
    ScopedValue<Glacier::ZXMLGUISystem*> previousGUI(GameData().m_pMenuElements->m_pXMLGUISystem, nullptr);
    HeaderText text;
    Hitman::ZHeader header;
    header.m_pWinGroupText = &text;
    const char* params[]{"Text", "Headers/SaveGameMenu", nullptr};
    header.readParams(params, GameData().m_pMenuElements);
    header.SetText();
    EXPECT_STREQ(locale.Base.c_str(), "AllLevels/Interface");
    EXPECT_STREQ(locale.Key.c_str(), "Headers/SaveGameMenu");
    // Native ZHeader does not implement the base text block's '%' literal escape.
    header.m_sText = "%Explicit";
    header.SetText();
    EXPECT_STREQ(locale.Key.c_str(), "%Explicit");
    EXPECT_STREQ(text.Text.c_str(), "Localized {header}");
    EXPECT_EQ(locale.Lookups, 2);
    EXPECT_EQ(text.Writes, 2);
    header.m_pWinGroupText = nullptr;
}

TEST_F(MenuListRegressionTest, QuitLevelFactoryRestoresAuthoredYesNoNavigationRow)
{
    auto* menu = static_cast<Hitman::ZHM3MenuElements*>(GameData().m_pMenuElements);
    auto* factory = menu->m_pHM3MenuFactory;
    ASSERT_EQ(factory->GUIElementFactory("quitlevel"), nullptr);
    MenuElementOwner<Hitman::ZQuitLevel> owned(static_cast<Hitman::ZQuitLevel*>(factory->GUIElementFactory("QuitLevel")));
    auto* yes = owned.Element;
    ASSERT_NE(yes, nullptr);
    Glacier::ZCloseWindow no;
    Glacier::ZGUIGroup row;
    Glacier::ZStandardWindow window(menu);

    // menu/ingame.xml:505-506; the first control also anchors the row at X=25.
    const char* yesParams[]{"Text", "Buttons/Yes", "Scene", "HitmanBloodMoney",
        "TakeFocus", "False", "X", "25", nullptr};
    const char* noParams[]{"Text", "Buttons/No", nullptr};
    const char* rowParams[]{"Navigation", "Horizontal", nullptr};
    yes->readParams(yesParams, menu);
    no.readParams(noParams, menu);
    row.readParams(rowParams, menu);
    row.addElement("GuiElement", yes);
    row.addElement("GuiElement", &no);
    window.addElement("Navigation", &row);

    EXPECT_TRUE(yes->Use());
    EXPECT_STREQ(yes->m_sScene.c_str(), "HitmanBloodMoney");
    EXPECT_STREQ(yes->m_sText.c_str(), "Buttons/Yes");
    EXPECT_FALSE(yes->m_bTakeFocus);
    EXPECT_FLOAT_EQ(yes->m_v2Pos.x, 25.0f);
    ASSERT_EQ(window.m_vecGUIElementExtraInfo.size(), 2u);
    EXPECT_EQ(window.m_vecGUIElementExtraInfo[0].m_pGUIElement, yes);
    EXPECT_EQ(window.m_vecGUIElementExtraInfo[1].m_pGUIElement, &no);
    EXPECT_EQ(window.m_vecGUIElementExtraInfo[0].GetNavigation(), Glacier::EHORIZONTAL);
    EXPECT_EQ(window.m_vecGUIElementExtraInfo[0].GetNavigationId(),
        window.m_vecGUIElementExtraInfo[1].GetNavigationId());
}

TEST_F(MenuListRegressionTest, QuitLevelIgnoresNonActivationWithoutClearingSuitcase)
{
    auto& difficulty = GameData().m_LevelLinking.m_sProfile.m_aDifficulties[0];
    difficulty.m_iNumAvailableItems = 1;
    difficulty.m_aAvailableItems[0].m_bInSuitcase = true;
    Hitman::ZQuitLevel quit;
    EXPECT_FALSE(quit.Use());
    // Make incorrect base navigator dispatch observable, not just suitcase clearing.
    auto* menu = GameData().m_pMenuElements;
    QuitFocusTarget target;
    target.SetName("QuitNonActivationFocusTarget");
    ScopedValue<int32_t> previousCount(menu->m_iNumOfGUIBaseType, menu->m_iNumOfGUIBaseType);
    menu->AddGUIBase(&target, Glacier::ZMenuElements::EGUI_ELEMENT);
    quit.m_sMoveFocus = target.GetName();
    quit.m_iMoveButton = quit.m_iActivateButton + 1;
    const auto event = static_cast<Glacier::eZWUserEvents>(quit.m_iMoveButton);
    quit.Click(event, 0, nullptr);
    EXPECT_TRUE(difficulty.m_aAvailableItems[0].m_bInSuitcase);
    EXPECT_EQ(target.FocusCalls, 0);
    quit.Glacier::ZNavigator::Click(event, 0, nullptr);
    EXPECT_EQ(target.FocusCalls, 1); // Negative control: the probe is reachable.
}

TEST_F(MenuListRegressionTest, QuitLevelActivationClearsSelectionsAndDelegatesSceneTransition)
{
    // Stack events still allocate a REF; keep the pool alive through GUI destruction.
    ScopedValue<Glacier::ZEventBuffer*> previousEvents(Glacier::ZEventBuffer::m_Instance, nullptr);
    Glacier::ZEventBuffer events{512};
    auto& difficulty = GameData().m_LevelLinking.m_sProfile.m_aDifficulties[0];
    difficulty.m_iNumAvailableItems = 1;
    difficulty.m_lReserved2C = 1;
    difficulty.m_aAvailableItems[0].m_eItemType = 2;
    difficulty.m_aAvailableItems[0].m_bInSuitcase = true;
    Glacier::ZXMLGUISystem gui;
    gui.InitBaseConRout(&Glacier::ZXMLGUISystem::ZXMLGUISystem_Producer.m_Data);
    gui.m_bInsideUpdate = true;
    gui.m_bUnpauseGame = true;
    ScopedValue<Glacier::ZXMLGUISystem*> previousGUI(GameData().m_pMenuElements->m_pXMLGUISystem, &gui);
    Hitman::ZQuitLevel quit;
    const char* params[]{"Scene", "HitmanBloodMoney", nullptr};
    quit.readParams(params, GameData().m_pMenuElements);
    ASSERT_NE(EngineData().m_pScene, nullptr);
    EngineData().m_pScene->m_Changing = false;
    EngineData().m_pScene->m_SceneName[0] = '\0';
    quit.Click(static_cast<Glacier::eZWUserEvents>(quit.m_iActivateButton), 0, &gui);
    EXPECT_FALSE(difficulty.m_aAvailableItems[0].m_bInSuitcase);
    EXPECT_EQ(difficulty.m_lReserved2C, 0u);
    EXPECT_EQ(difficulty.m_iNumAvailableItems, 1);
    EXPECT_EQ(difficulty.m_aAvailableItems[0].m_eItemType, 2);
    EXPECT_TRUE(gui.m_CloseWindowParams.bCloseWindow);
    EXPECT_TRUE(gui.m_CloseWindowParams.bCloseAll);
    EXPECT_FALSE(gui.m_bUnpauseGame);
    EXPECT_TRUE(EngineData().m_pScene->m_Changing);
    EXPECT_STREQ(EngineData().m_pScene->m_SceneName, "HitmanBloodMoney");
}

TEST_F(LevelLinkingRegressionTest, ConstructorInitializesPoisonedStorageWithoutProfile)
{
    PoisonInitializedLevelLinking data;
    auto& linking = data.m_Linking;
    EXPECT_EQ(linking.m_eBriefingDetailType, Hitman::eBriefingTypeNoType);
    EXPECT_EQ(linking.m_pCom, &m_Com);
    EXPECT_FALSE(linking.IsProfileValid());
    EXPECT_FALSE(linking.IsCompleted(0));
    EXPECT_EQ(linking.m_sProfile.m_iDifficulty, 0);
    for (int difficulty = 0; difficulty < 4; ++difficulty)
    {
        linking.m_sProfile.m_iDifficulty = difficulty;
        EXPECT_EQ(linking.GetCurrentLevelNum(), -1);
        EXPECT_EQ(linking.GetHitmanMoney(), 75000u);
        EXPECT_EQ(linking.GetNumAvailableItems(), 0);
        for (int level = 1; level < 13; ++level)
            EXPECT_FALSE(linking.IsCompleted(level));
    }
    for (const auto& binding : linking.m_sProfile.m_aBindings)
    {
        EXPECT_EQ(binding.iDevice, -1);
        EXPECT_EQ(binding.iControl, -1);
    }
    EXPECT_FALSE(m_Com.Exists("dataProfile", 0));
}

TEST_F(LevelLinkingRegressionTest, RecreatingLinkingRestoresPublishedProfileBytes)
{
    uint8_t expected[24208];
    {
        PoisonInitializedLevelLinking data;
        auto& linking = data.m_Linking;
        std::strcpy(linking.m_sProfile.m_szName, "Reload regression");
        linking.m_sProfile.m_iDifficulty = 3;
        linking.m_sProfile.m_bProfileFlag5C08 = true;
        auto& difficulty = linking.m_sProfile.m_aDifficulties[3];
        difficulty.m_iCurrentLevel = 7;
        difficulty.m_iMoney = 12345;
        difficulty.m_lCompletedLevels = 0xFE;
        difficulty.m_iNumAvailableItems = 1;
        std::memset(difficulty.m_aAvailableItems, 0x5A, sizeof(difficulty.m_aAvailableItems));
        std::memset(linking.m_sProfile.m_aOpaque5D8C, 0xA5, sizeof(linking.m_sProfile.m_aOpaque5D8C));
        linking.WriteGlobals();
        std::memcpy(expected, linking.m_Profile, sizeof(expected));

        char published[sizeof(expected)];
        char* output = published;
        ASSERT_EQ(m_Com.GetVal("dataProfile", &output), sizeof(expected));
        EXPECT_EQ(std::memcmp(expected, published, sizeof(expected)), 0);
    }

    for (int reload = 0; reload < 3; ++reload)
    {
        PoisonInitializedLevelLinking data;
        const auto& linking = data.m_Linking;
        EXPECT_EQ(std::memcmp(expected, linking.m_Profile, sizeof(expected)), 0);
        EXPECT_EQ(linking.m_sProfile.m_iDifficulty, 3);
        EXPECT_EQ(linking.GetCurrentLevelNum(), 7);
        EXPECT_EQ(linking.GetHitmanMoney(), 12345u);
        EXPECT_EQ(linking.GetNumAvailableItems(), 1);
        EXPECT_TRUE(linking.IsProfileValid());
    }
}

TEST_F(LevelLinkingRegressionTest, ExplicitResetDoesNotRestorePreviousProfile)
{
    ScopedValue<int32_t> sequence(Glacier::ZActionManager::m_iSeq, Glacier::ZActionManager::m_iSeq);
    ScopedValue<Glacier::Action::ZStaticBinds*> bindings(Glacier::Action::ZStaticBinds::pFirst, nullptr);
    RecordingActionManager action;
    ScopedValue<Glacier::ZActionManager*> activeAction(Glacier::Action::instance, &action);
    Hitman::ZLevelLinking linking;
    std::strcpy(linking.m_sProfile.m_szName, "Previous profile");
    linking.m_sProfile.m_iDifficulty = 3;
    linking.m_sProfile.m_bProfileFlag5C08 = true;
    linking.m_sProfile.m_bNextSceneHideout = true;
    linking.m_sProfile.m_aDifficulties[3].m_iNumAvailableItems = 1;
    linking.m_sProfile.m_aDifficulties[3].m_aAvailableItems[0].m_eItemType = 999;
    linking.WriteGlobals();
    {
        ScopedValue<bool> startup(Hitman::g_bAddDefaultWeapons, true);
        linking.ResetProfile();
        EXPECT_TRUE(Hitman::g_bAddDefaultWeapons);
    }
    EXPECT_FALSE(linking.IsProfileValid());
    EXPECT_EQ(linking.m_sProfile.m_iDifficulty, 1);
    EXPECT_EQ(linking.GetCurrentLevelNum(), 0);
    EXPECT_FALSE(linking.m_sProfile.m_bProfileFlag5C08);
    EXPECT_FALSE(linking.m_sProfile.m_bNextSceneHideout);
    EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);
    EXPECT_EQ(action.m_iResetCalls, 32);
    for (const auto& difficulty : linking.m_sProfile.m_aDifficulties)
    {
        EXPECT_EQ(difficulty.m_iNumAvailableItems, 17);
        EXPECT_EQ(difficulty.m_iLastCompletedLevel, 0);
        EXPECT_EQ(difficulty.m_iCurrentLevel, 0);
        EXPECT_EQ(difficulty.m_lUnlockedLevels, 2u);
        EXPECT_EQ(difficulty.m_lSceneType, 9u);
        EXPECT_EQ(difficulty.m_iMoney, 75000u);
        EXPECT_EQ(difficulty.m_iNumRecordedLevels, 0u);
        EXPECT_EQ(difficulty.m_aAvailableItems[0].m_eItemType, 2);
    }
    for (const auto& binding : linking.m_sProfile.m_aBindings)
    {
        EXPECT_EQ(binding.iDevice, -1);
        EXPECT_EQ(binding.iControl, -1);
    }
    Hitman::ZLevelLinking restored;
    EXPECT_EQ(std::memcmp(linking.m_Profile, restored.m_Profile, 24208), 0);
}

TEST_F(LevelLinkingRegressionTest, DefaultAvailabilitySeedsExactPCRecordsAcrossAllDifficulties)
{
    Hitman::ZLevelLinking linking;
    linking.m_sProfile.m_iDifficulty = 3;
    linking.AddDefaultAvailableWeapons();
    EXPECT_EQ(linking.m_sProfile.m_iDifficulty, 3);
    EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);
    const int types[] = {2, 7, 5, 6, 4, 265, 266, 1, 174, 9, 267, 8, 38, 61, 51, 54, 300};
    const int ammo[] = {36, 10, 10, 10, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10};
    for (const auto& difficulty : linking.m_sProfile.m_aDifficulties)
    {
        ASSERT_EQ(difficulty.m_iNumAvailableItems, 17);
        EXPECT_EQ(difficulty.m_iNumRecordedLevels, 0u);
        for (int i = 0; i < 17; ++i)
        {
            SCOPED_TRACE(i);
            const auto& item = difficulty.m_aAvailableItems[i];
            EXPECT_EQ(item.m_eItemType, types[i]);
            EXPECT_EQ(item.m_lNumAmmo, ammo[i]);
            EXPECT_EQ(item.m_lUpgradeMask, 0u);
            EXPECT_EQ(item.m_lUpgradesAvailable, 0u);
            EXPECT_FALSE(item.m_bInSuitcase);
        }
    }
    Hitman::ZLevelLinking restored;
    EXPECT_EQ(std::memcmp(linking.m_Profile, restored.m_Profile, 24208), 0);
}

TEST_F(LevelLinkingRegressionTest, StartupSeedsAfterRestorationAndConsumesGateOnlyOnce)
{
    Hitman::ZLevelLinking previous;
    std::strcpy(previous.m_sProfile.m_szName, "Restored first");
    previous.m_sProfile.m_iDifficulty = 2;
    auto& difficulty = previous.m_sProfile.m_aDifficulties[2];
    difficulty.m_iCurrentLevel = 7;
    difficulty.m_iNumAvailableItems = 1;
    difficulty.m_aAvailableItems[0] = {};
    difficulty.m_aAvailableItems[0].m_eItemType = 999;
    previous.WriteGlobals();

    ScopedValue<bool> startup(Hitman::g_bAddDefaultWeapons, true);
    Hitman::ZLevelLinking first;
    EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);
    EXPECT_STREQ(first.m_sProfile.m_szName, "Restored first");
    EXPECT_EQ(first.m_sProfile.m_iDifficulty, 2);
    EXPECT_EQ(first.GetCurrentLevelNum(), 7);
    EXPECT_EQ(first.GetNumAvailableItems(), 18);
    EXPECT_EQ(first.m_sProfile.m_aDifficulties[2].m_aAvailableItems[0].m_eItemType, 999);
    EXPECT_EQ(first.m_sProfile.m_aDifficulties[2].m_aAvailableItems[1].m_eItemType, 2);

    m_Com.RemoveVal("dataProfile", 0);
    Hitman::ZLevelLinking second;
    for (const auto& empty : second.m_sProfile.m_aDifficulties)
        EXPECT_EQ(empty.m_iNumAvailableItems, 0);
    EXPECT_FALSE(m_Com.Exists("dataProfile", 0));
}

TEST_F(LevelLinkingRegressionTest, FirstStartupWithoutProfileSeedsAndPublishesAvailability)
{
    ScopedValue<bool> startup(Hitman::g_bAddDefaultWeapons, true);
    PoisonInitializedLevelLinking data;
    const auto& linking = data.m_Linking;
    EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);
    EXPECT_FALSE(linking.IsProfileValid());
    EXPECT_EQ(linking.m_sProfile.m_iDifficulty, 0);
    EXPECT_EQ(linking.m_iSuitcaseIterator, 0);
    for (const auto& difficulty : linking.m_sProfile.m_aDifficulties)
        EXPECT_EQ(difficulty.m_iNumAvailableItems, 17);
    EXPECT_EQ(m_Com.GetDataLen("dataProfile"), 24208);
}

TEST_F(LevelLinkingRegressionTest, DefaultSeedUsesExistingAdmissionWithoutSelectingOrRemappingItems)
{
    Hitman::ZLevelLinking linking;
    auto& difficulty = linking.m_sProfile.m_aDifficulties[0];
    difficulty.m_iNumAvailableItems = 2;
    difficulty.m_iNumRecordedLevels = 1;
    difficulty.m_lReserved2C = 1; // PC suitcase count: raw profile +0x6C.
    auto& custom = difficulty.m_aAvailableItems[0];
    custom = {};
    custom.m_eItemType = 2;
    custom.m_lNumAmmo = 99;
    custom.m_lUpgradeMask = 0x1000;
    custom.m_lUpgradesAvailable = 0x1234;
    custom.m_bInSuitcase = true;
    auto& other = difficulty.m_aAvailableItems[1];
    other = {};
    other.m_eItemType = 999;
    other.m_lNumAmmo = 123;
    linking.AddDefaultAvailableWeapons();
    EXPECT_EQ(difficulty.m_iNumAvailableItems, 18);
    EXPECT_EQ(custom.m_eItemType, 2); // Not the StartMission dual-pickup conversion to 3.
    EXPECT_EQ(custom.m_lNumAmmo, 36);
    EXPECT_EQ(custom.m_lUpgradeMask, 0u);
    EXPECT_EQ(custom.m_lUpgradesAvailable, 0u);
    EXPECT_TRUE(custom.m_bInSuitcase); // Native replacement does not write this byte.
    EXPECT_EQ(difficulty.m_lReserved2C, 0u); // But it does decrement the suitcase count.
    EXPECT_EQ(difficulty.m_iNumRecordedLevels, 1u); // Adjacent +0x28 is unchanged.
    EXPECT_EQ(other.m_eItemType, 999);
    EXPECT_EQ(other.m_lNumAmmo, 123);
}

TEST_F(LevelLinkingRegressionTest, DefaultSeedPreservesFullRosterEvenForMatchingTypes)
{
    Hitman::ZLevelLinking linking;
    linking.m_sProfile.m_iDifficulty = 3;
    for (auto& difficulty : linking.m_sProfile.m_aDifficulties)
    {
        difficulty.m_iNumAvailableItems = 64;
        for (int i = 0; i < 64; ++i)
        {
            difficulty.m_aAvailableItems[i] = {};
            difficulty.m_aAvailableItems[i].m_eItemType = i + 1;
            difficulty.m_aAvailableItems[i].m_lNumAmmo = 99;
        }
    }
    uint8_t expected[24208];
    std::memcpy(expected, linking.m_Profile, sizeof(expected));
    linking.AddDefaultAvailableWeapons();
    EXPECT_EQ(std::memcmp(expected, linking.m_Profile, sizeof(expected)), 0);
}

TEST_F(LevelLinkingRegressionTest, AvailableReplacementRetainsPCLowWordOnlyMaskSentinel)
{
    Hitman::ZLevelLinking linking;
    Hitman::sSuitcaseItem item{};
    item.m_eItemType = 2;
    item.m_lUpgradeMask = 0x12345678ABCDEF00ull;
    ASSERT_TRUE(linking.AddAvailableItem(item, true));
    item.m_lUpgradeMask = 0x00000000FFFFFFFFull;
    ASSERT_TRUE(linking.AddAvailableItem(item, true));
    Hitman::sSuitcaseItem result{};
    ASSERT_EQ(linking.GetAvailableItem(2, result), 0);
    EXPECT_EQ(result.m_lUpgradeMask, 0x12345678ABCDEF00ull);
    item.m_lUpgradeMask = 0xFFFFFFFFFFFFFFFFull;
    ASSERT_TRUE(linking.AddAvailableItem(item, true));
    ASSERT_EQ(linking.GetAvailableItem(2, result), 0);
    EXPECT_EQ(result.m_lUpgradeMask, 0xFFFFFFFFFFFFFFFFull);
}

TEST_F(MenuControlListTest, InitResetSeedsAllDifficultiesThenAppliesRequestedProfile)
{
    uint8_t storage[0x8000]{};
    Glacier::CGlobalCom com(storage, sizeof(storage));
    ScopedValue<Glacier::CGlobalCom*> global(Glacier::g_pGlobalCOM, &com);
    auto& linking = GameData().m_LevelLinking;
    linking.m_sProfile.m_iDifficulty = 2;
    linking.m_sProfile.m_aDifficulties[2].m_iNumAvailableItems = 1;
    linking.m_sProfile.m_aDifficulties[2].m_aAvailableItems[0].m_eItemType = 999;
    linking.WriteGlobals();
    linking.Init(3, "Seeded reset", true);
    EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);
    EXPECT_EQ(m_Action->m_iResetCalls, 32);
    EXPECT_EQ(linking.m_sProfile.m_iDifficulty, 3);
    EXPECT_STREQ(linking.m_sProfile.m_szName, "Seeded reset");
    for (const auto& difficulty : linking.m_sProfile.m_aDifficulties)
    {
        EXPECT_EQ(difficulty.m_iNumAvailableItems, 17);
        EXPECT_EQ(difficulty.m_aAvailableItems[0].m_eItemType, 2);
    }
    Hitman::ZLevelLinking restored;
    EXPECT_EQ(std::memcmp(linking.m_Profile, restored.m_Profile, 24208), 0);
}

TEST_F(MenuControlListTest, LoadingLegacyEmptyProfileOverwritesStartupSeedWithoutRepair)
{
    uint8_t storage[0x8000]{};
    Glacier::CGlobalCom com(storage, sizeof(storage));
    ScopedValue<Glacier::CGlobalCom*> global(Glacier::g_pGlobalCOM, &com);
    ScopedValue<Glacier::ZSysFile*> previousFiles(Glacier::g_pSysFile, Glacier::g_pSysFile);
    ProfileReadFiles files;
    ProfileLocale locale;
    ScopedValue<Glacier::ResourceCollection*> resources(EngineData().m_pLocaleResources, &locale);
    auto& linking = GameData().m_LevelLinking;
    {
        ScopedValue<bool> startup(Hitman::g_bAddDefaultWeapons, true);
        linking.Initialize();
        EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);
    }
    ASSERT_EQ(linking.GetNumAvailableItems(), 17);
    std::strcpy(linking.m_sProfile.m_szName, "23456");
    Hitman::SLevelLinkingProfile legacy{};
    std::strcpy(legacy.m_szName, "23456");
    legacy.m_aDifficulties[0].m_iCurrentLevel = 1;
    for (auto& binding : legacy.m_aBindings)
        binding = {-1, -1};
    std::memcpy(files.Source, &legacy, sizeof(files.Source));
    auto* save = static_cast<Hitman::ZSavePC*>(
        static_cast<Hitman::ZHM3MenuElements*>(GameData().m_pMenuElements)->m_pSaveInterface);
    ASSERT_EQ(save->LoadProfile(true), 0);
    EXPECT_EQ(files.OpenCalls, 0);
    ASSERT_EQ(save->LoadProfile(false), 0);
    EXPECT_EQ(files.OpenCalls, 1);
    EXPECT_EQ(files.CloseCalls, 1);
    EXPECT_EQ(std::memcmp(linking.m_Profile, files.Source, sizeof(files.Source)), 0);
    EXPECT_EQ(linking.GetCurrentLevelNum(), 1);
    EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);
    for (const auto& difficulty : linking.m_sProfile.m_aDifficulties)
        EXPECT_EQ(difficulty.m_iNumAvailableItems, 0);
    linking.WriteGlobals();
    Hitman::ZLevelLinking reloaded;
    EXPECT_EQ(std::memcmp(reloaded.m_Profile, files.Source, sizeof(files.Source)), 0);
}

TEST_F(MenuControlListTest, LoadingSeededProfileDoesNotRequireRearmingStartupGate)
{
    uint8_t storage[0x8000]{};
    Glacier::CGlobalCom com(storage, sizeof(storage));
    ScopedValue<Glacier::CGlobalCom*> global(Glacier::g_pGlobalCOM, &com);
    ScopedValue<Glacier::ZSysFile*> previousFiles(Glacier::g_pSysFile, Glacier::g_pSysFile);
    ProfileReadFiles files;
    ProfileLocale locale;
    ScopedValue<Glacier::ResourceCollection*> resources(EngineData().m_pLocaleResources, &locale);
    auto& linking = GameData().m_LevelLinking;
    linking.Init(0, "23456", true);
    std::memcpy(files.Source, linking.m_Profile, sizeof(files.Source));
    for (auto& difficulty : linking.m_sProfile.m_aDifficulties)
    {
        difficulty.m_iNumAvailableItems = 0;
        std::memset(difficulty.m_aAvailableItems, 0, sizeof(difficulty.m_aAvailableItems));
    }
    EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);
    auto* save = static_cast<Hitman::ZSavePC*>(
        static_cast<Hitman::ZHM3MenuElements*>(GameData().m_pMenuElements)->m_pSaveInterface);
    ASSERT_EQ(save->LoadProfile(false), 0);
    for (const auto& difficulty : linking.m_sProfile.m_aDifficulties)
        EXPECT_EQ(difficulty.m_iNumAvailableItems, 17);
    EXPECT_EQ(std::memcmp(linking.m_Profile, files.Source, sizeof(files.Source)), 0);
    EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);
}

TEST_P(SavedRosterMenuTest, NativeLoadCompletionAndSceneReconstructionRetainSavedRoster)
{
    CheckSavedRoster(false);
}

TEST_P(SavedRosterMenuTest, MissingSavedDefaultsAreNotInventedAfterSceneReconstruction)
{
    CheckSavedRoster(true);
}

INSTANTIATE_TEST_SUITE_P(ActiveDifficulty, SavedRosterMenuTest, testing::Values(0, 2));

TEST_F(MenuControlListTest, ProfileLoadCompletionRebindsBeforeAndAfterSettingsWithoutSeeding)
{
    ScopedProfileCompletionPools pools;
    uint8_t storage[0x8000]{};
    Glacier::CGlobalCom com(storage, sizeof(storage));
    ScopedValue<Glacier::CGlobalCom*> global(Glacier::g_pGlobalCOM, &com);
    auto& linking = GameData().m_LevelLinking;
    std::strcpy(linking.m_sProfile.m_szName, "23456");
    linking.m_sProfile.m_aBindings[20] = {2, 3};
    const char* names[] = {"InventoryMenuOpen", "InventoryMenuClose", "Holster"};
    for (const auto* name : names)
    {
        auto* mapping = ZUniMemory::New<Glacier::ZActionMapTree>();
        mapping->SetName(name);
        mapping->m_eType = Glacier::ZActionMapTree::eHOLDDOWN;
        m_Action->m_kRoot.AddChild(mapping);
    }
    Glacier::ZXMLGUISystem xml;
    xml.InitBaseConRout(&Glacier::ZXMLGUISystem::ZXMLGUISystem_Producer.m_Data);
    xml.m_bInsideUpdate = true;
    xml.m_iNumOfWindows = 0;
    xml.m_iNumOfTRCWindows = 0;
    auto* menu = GameData().m_pMenuElements;
    ScopedValue<Glacier::ZXMLGUISystem*> gui(menu->m_pXMLGUISystem, &xml);
    EngineData().GetSceneCom()->SetVal("rLoadProfileMonitor", 0);
    ProfileSettingsSave save;
    save.Action = m_Action;
    ProfileLoadCompletion load;
    load.m_pSaveInterface = &save;
    load.m_sWindow = "LoadedProfileWindow";
    load.Complete();
    EXPECT_EQ(save.SettingsCalls, 1);
    EXPECT_EQ(m_Action->m_iResetCalls, 1);
    for (const auto* name : names)
    {
        auto* mapping = m_Action->GetMapping(name);
        EXPECT_EQ(mapping->m_iDeviceId, 4);
        EXPECT_EQ(mapping->m_iControlId, 5);
    }
    EXPECT_TRUE(xml.m_OpenWindowParams.bOpenWindow);
    EXPECT_STREQ(xml.m_OpenWindowParams.sWindow.c_str(), "LoadedProfileWindow");
    for (const auto& difficulty : linking.m_sProfile.m_aDifficulties)
        EXPECT_EQ(difficulty.m_iNumAvailableItems, 0);
    EXPECT_FALSE(Hitman::g_bAddDefaultWeapons);
    Hitman::ZLevelLinking reloaded;
    EXPECT_EQ(reloaded.GetNumAvailableItems(), 0);
    EXPECT_EQ(reloaded.m_sProfile.m_aBindings[20].iControl, 5);
}

TEST_F(MenuListGUIListTest, NonTemplateRefreshUsesPCCheckedVectorOrder)
{
    UncheckedTextListData data;
    Glacier::ZGUIList list;
    auto* button = MakeGeom<Glacier::ZBUTTON>();
    // These group links normally come from pool/RTP initialization.
    button->m_pGroupFirst = button->m_pGroupLast = nullptr;
    auto* atC0 = MakeGeom<Glacier::ZWINOBJ>();
    auto* at324 = MakeGeom<Glacier::ZWINOBJ>();
    atC0->MakeInactive();
    at324->MakeActive();

    list.m_pDataInterface = &data;
    list.m_bUseTemplate = false;
    list.m_iNumOfButtonsUsed = 1;
    list.m_paButtons[0] = button;
    list.m_VecCheckedWinObjs[0].push_back(atC0); // PC +0xC0: first SetChecked argument
    list.m_VecUncheckedWinObjs[0].push_back(at324); // PC +0x324: second argument
    ASSERT_FALSE(data.GetChecked(1));

    // Public scroll-button handling invokes the actual private text-refresh path.
    list.Click(Glacier::eZW_SELECT, 3334, nullptr);

    EXPECT_EQ(list.m_iIdTop, 1);
    EXPECT_EQ(data.m_iRow, 1);
    EXPECT_EQ(data.m_iColumn, 0);
    EXPECT_EQ(atC0->BaseGeom()->Control() & Glacier::ZCINACTIVE, 0u);
    EXPECT_NE(at324->BaseGeom()->Control() & Glacier::ZCINACTIVE, 0u);
}

TEST_F(MenuListSliderTest, ClassInitDiscoversNonGroupBackgroundMaskNotEnumOrdinal)
{
    auto* parent = MakeGeom<Glacier::ZWINGROUP>();
    auto* slider = MakeSlider();
    auto* childGroup = MakeGeom<Glacier::ZWINGROUP>();
    auto* ordinalFrame = MakeGeom<LogicalSliderFrame>();
    auto* background = MakeGeom<LogicalSliderFrame>();
    slider->BaseGeom()->SetParent(parent->BaseGeom());
    LinkChildren(slider, childGroup, ordinalFrame);
    ordinalFrame->m_dwType = static_cast<uint8_t>(Glacier::ZWINOBJ::TYPE_Background);
    background->m_dwType = 0x80;
    ordinalFrame->BaseGeom()->SetNext(background->BaseGeom());
    background->BaseGeom()->SetPrev(ordinalFrame->BaseGeom());
    background->BaseGeom()->SetParent(slider->BaseGeom());
    slider->m_pGroupLast = background->BaseGeom();
    slider->m_NrAttachGeom = 3;

    ASSERT_TRUE(Glacier::ForGroupsCheck(slider->m_pGroupFirst));
    ASSERT_TRUE(Glacier::ForNotGroupsCheck(slider->m_pGroupLast));
    ASSERT_EQ(ordinalFrame->BaseGeom()->GetPrev(), childGroup->BaseGeom());
    slider->ClassInit();

    EXPECT_EQ(slider->m_rBackGround, background->GetRef());
    EXPECT_EQ(slider->m_rButton, 0u);
    EXPECT_EQ(slider->m_rOwner, parent->GetRef());
    int32_t width = 0;
    int32_t height = 0;
    background->GetOuterSize(width, height);
    EXPECT_EQ(width, 200);
    EXPECT_EQ(height, 16);
    ordinalFrame->GetOuterSize(width, height);
    EXPECT_EQ(width, 80);
    EXPECT_EQ(height, 16);
}

TEST_F(MenuListSliderTest, MaximumValueKeepsThumbInsideTrackAndPreservesYAndHeight)
{
    auto* slider = MakeSlider();
    auto* button = MakeGeom<Glacier::ZBUTTON>();
    auto* background = MakeGeom<LogicalSliderFrame>();
    LinkChildren(slider, button, background);
    slider->m_rButton = button->GetRef();
    slider->m_rBackGround = background->GetRef();
    button->BaseGeom()->m_vPos = Glacier::ZVector3{0.0f, 5.0f, 7.0f};
    slider->SetSliderSize(200.0f);

    ASSERT_TRUE(slider->SetValue(100, false));

    Glacier::ZVector3 position{};
    button->GetPos(position);
    int32_t width = 0;
    int32_t height = 0;
    background->GetOuterSize(width, height);
    EXPECT_EQ(slider->GetValue(), 100);
    EXPECT_FLOAT_EQ(slider->GetSliderPos(), 1.0f);
    EXPECT_FLOAT_EQ(position.x, 188.0f);
    EXPECT_FLOAT_EQ(position.x + slider->m_dwButtonWidth, static_cast<float>(width));
    EXPECT_FLOAT_EQ(position.y, 5.0f);
    EXPECT_FLOAT_EQ(position.z, 7.0f);
    EXPECT_EQ(width, 200);
    EXPECT_EQ(height, 16);

    ASSERT_TRUE(slider->SetValue(0, false));
    button->GetPos(position);
    EXPECT_FLOAT_EQ(position.x, 0.0f);
    EXPECT_FLOAT_EQ(position.y, 5.0f);
    EXPECT_FLOAT_EQ(position.z, 7.0f);
}

TEST_F(MenuListSliderTest, ResizeRecomputesStepsAndResetsValueLikePC)
{
    auto* slider = MakeSlider();
    auto* button = MakeGeom<Glacier::ZBUTTON>();
    auto* background = MakeGeom<LogicalSliderFrame>();
    LinkChildren(slider, button, background);
    slider->m_rButton = button->GetRef();
    slider->m_rBackGround = background->GetRef();
    button->BaseGeom()->m_vPos = Glacier::ZVector3{0.0f, 5.0f, 7.0f};
    ASSERT_TRUE(slider->SetValue(100, false));
    slider->m_dwSteps = 5;
    slider->m_fStepSize = -1.0f;

    slider->SetSliderSize(160.0f);

    EXPECT_EQ(slider->m_dwSteps, 5);
    EXPECT_FLOAT_EQ(slider->m_fStepSize, 0.25f);
    EXPECT_EQ(slider->GetValue(), 0);
    EXPECT_FLOAT_EQ(slider->GetSliderPos(), 0.0f);
    EXPECT_FLOAT_EQ(slider->GetSliderSize(), 160.0f);
    EXPECT_EQ(slider->m_dwButtonWidth, 12);
    Glacier::ZVector3 position{};
    button->GetPos(position);
    EXPECT_FLOAT_EQ(position.x, 0.0f);
    EXPECT_FLOAT_EQ(position.y, 5.0f);
    EXPECT_FLOAT_EQ(position.z, 7.0f);
    int32_t width = 0;
    int32_t height = 0;
    background->GetOuterSize(width, height);
    EXPECT_EQ(width, 160);
    EXPECT_EQ(height, 16);

    ASSERT_TRUE(slider->SetValue(100, false));
    button->GetPos(position);
    EXPECT_FLOAT_EQ(position.x, 148.0f);
    EXPECT_FLOAT_EQ(position.x + slider->m_dwButtonWidth, static_cast<float>(width));
}

TEST_F(MenuListRegressionTest, OnlineFormatsAllFourRowsAndBothColumns)
{
    Hitman::ZOnlineLevelStats list;
    Stats().m_iCiviliansCleanedUp = 2;
    Stats().m_iPolicemenCleanedUp = 3;
    Stats().m_iCustomWeapons = 4;
    Stats().m_iSuitRetrieval = 0x100;
    Money().m_sPrices.iInnocentDamageControl = 11;
    Money().m_sPrices.iPoliceDamageControl = 13;
    Money().m_sPrices.iRetrieveWeapons = 17;
    Money().m_sPrices.iReplacementSuit = 19;

    const char* labels[4] = {"2 CIVILIANS CLEANED UP", "3 POLICEMEN CLEANED UP", "4 CUSTOM WEAPONS", "SUIT RETRIEVAL"};
    const char* costs[4] = {"22", "39", "68", "19"};
    list.Begin();
    for (int row = 0; row < 4; ++row)
    {
        ExpectCell(list, row, 0, labels[row]);
        ExpectCell(list, row, 1, costs[row]);
    }
    EXPECT_EQ(list.GetNumOfItems(), 4);
}

TEST_F(MenuListRegressionTest, OnlineSuitNotRequiredUsesLiteralZero)
{
    Hitman::ZOnlineLevelStats list;
    Stats().m_iSuitRetrieval = 0;
    Money().m_sPrices.iReplacementSuit = 12345;
    ExpectCell(list, 3, 0, "SUIT RETRIEVAL NOT NECESSARY");
    ExpectCell(list, 3, 1, "0");
}

TEST_F(MenuListRegressionTest, OnlineClampsCivilianAndPoliceCountsAsUnsigned)
{
    Hitman::ZOnlineLevelStats list;
    struct Case { uint32_t input; int expected; };
    const Case cases[] = {{0, 0}, {19, 19}, {20, 20}, {21, 20}, {0x80000000u, 20}, {0xFFFFFFFFu, 20}};
    Money().m_sPrices.iInnocentDamageControl = 2;
    Money().m_sPrices.iPoliceDamageControl = 3;
    for (const auto& value : cases)
    {
        SCOPED_TRACE(value.input);
        Stats().m_iCiviliansCleanedUp = value.input;
        Stats().m_iPolicemenCleanedUp = value.input;
        Glacier::zstring expected;
        expected.format("%d CIVILIANS CLEANED UP", value.expected);
        ExpectCell(list, 0, 0, expected.c_str());
        expected.format("%d POLICEMEN CLEANED UP", value.expected);
        ExpectCell(list, 1, 0, expected.c_str());
        expected.format("%d", value.expected * 2);
        ExpectCell(list, 0, 1, expected.c_str());
        expected.format("%d", value.expected * 3);
        ExpectCell(list, 1, 1, expected.c_str());
    }
}

TEST_F(MenuListRegressionTest, OnlineCostsWrapAt32BitsAndCustomWeaponsAreNotClamped)
{
    Hitman::ZOnlineLevelStats list;
    Stats().m_iCiviliansCleanedUp = 20;
    Stats().m_iPolicemenCleanedUp = 20;
    Stats().m_iCustomWeapons = 0xFFFFFFFFu;
    Money().m_sPrices.iInnocentDamageControl = 0x40000001;
    Money().m_sPrices.iPoliceDamageControl = 0x08000000;
    Money().m_sPrices.iRetrieveWeapons = 2;
    ExpectCell(list, 0, 1, "20");
    ExpectCell(list, 1, 1, "-1610612736");
    ExpectCell(list, 2, 0, "-1 CUSTOM WEAPONS");
    ExpectCell(list, 2, 1, "-2");

    Stats().m_iCustomWeapons = 0x80000000u;
    ExpectCell(list, 2, 1, "0");
    Stats().m_iCustomWeapons = 27;
    Money().m_sPrices.iRetrieveWeapons = -3;
    ExpectCell(list, 2, 0, "27 CUSTOM WEAPONS");
    ExpectCell(list, 2, 1, "-81");
}

TEST_F(MenuListRegressionTest, OnlineInvalidCellsLeaveTextAndStorageUntouched)
{
    Hitman::ZOnlineLevelStats list;
    const int invalidRows[] = {-1, 4, std::numeric_limits<int>::max()};
    const int invalidColumns[] = {-1, 2, std::numeric_limits<int>::max()};
    Glacier::zstring text("keep this cell");
    const char* originalData = text.c_str();
    const uint32_t originalLength = text.m_iLength;
    const uint32_t originalCapacity = text.m_iCapacity;
    for (int row : invalidRows)
        for (int column = 0; column < 2; ++column)
            list.GetCellText(row, column, text);
    for (int row = 0; row < 4; ++row)
        for (int column : invalidColumns)
            list.GetCellText(row, column, text);
    EXPECT_STREQ(text.c_str(), "keep this cell");
    EXPECT_EQ(text.c_str(), originalData);
    EXPECT_EQ(text.m_iLength, originalLength);
    EXPECT_EQ(text.m_iCapacity, originalCapacity);
}

TEST_F(MenuListRegressionTest, OnlineReadsSelectedDifficultyOnEveryCall)
{
    Hitman::ZOnlineLevelStats list;
    Money().m_sPrices.iInnocentDamageControl = 10;
    for (int difficulty = 0; difficulty < 4; ++difficulty)
        Stats(difficulty).m_iCiviliansCleanedUp = difficulty + 1;
    list.Begin();
    for (int difficulty = 3; difficulty >= 0; --difficulty)
    {
        GameData().m_LevelLinking.m_sProfile.m_iDifficulty = difficulty;
        Glacier::zstring expected;
        expected.format("%d CIVILIANS CLEANED UP", difficulty + 1);
        ExpectCell(list, 0, 0, expected.c_str());
        expected.format("%d", (difficulty + 1) * 10);
        ExpectCell(list, 0, 1, expected.c_str());
    }
}

TEST_F(MenuListRegressionTest, TypedStatsAccessorCopiesEntireSnapshotForEveryDifficulty)
{
    auto& linking = GameData().m_LevelLinking;
    for (int difficulty = 0; difficulty < 4; ++difficulty)
    {
        auto& stats = Stats(difficulty);
        std::memset(&stats, 0x31 + difficulty, sizeof(stats));
        stats.m_iCiviliansCleanedUp = difficulty + 10;
        stats.m_iPolicemenCleanedUp = difficulty + 20;
        stats.m_iSuitRetrieval = 0x100u << difficulty;
        stats.m_iCustomWeapons = difficulty + 30;
    }
    for (int difficulty = 0; difficulty < 4; ++difficulty)
    {
        SCOPED_TRACE(difficulty);
        linking.m_sProfile.m_iDifficulty = difficulty;
        struct Output { uint32_t before; Hitman::SLevelStats stats; uint32_t after; } output{};
        output.before = 0x12345678u;
        output.after = 0x87654321u;
        linking.GetCurrentLevelStats(output.stats);
        EXPECT_EQ(std::memcmp(&output.stats, &Stats(difficulty), sizeof(output.stats)), 0);
        EXPECT_EQ(output.before, 0x12345678u);
        EXPECT_EQ(output.after, 0x87654321u);
        EXPECT_EQ(linking.m_sProfile.m_iDifficulty, difficulty);
        output.stats.m_iCustomWeapons = 999;
        EXPECT_EQ(Stats(difficulty).m_iCustomWeapons, static_cast<uint32_t>(difficulty + 30));
    }
}

TEST_F(MenuListRegressionTest, TypedBindingAccessorReadsAll32SignedPairsWithoutMutation)
{
    auto& linking = GameData().m_LevelLinking;
    linking.m_sProfile.m_iDifficulty = 3;
    for (int i = 0; i < 32; ++i)
    {
        linking.m_sProfile.m_aBindings[i].iDevice = i - 16;
        linking.m_sProfile.m_aBindings[i].iControl = -1 - i;
    }
    const Hitman::SLevelLinkingProfile original = linking.m_sProfile;
    for (int i = 0; i < 32; ++i)
    {
        SCOPED_TRACE(i);
        int device = 999;
        int control = 999;
        linking.GetControlBinding(i, device, control);
        EXPECT_EQ(device, i - 16);
        EXPECT_EQ(control, -1 - i);
    }
    EXPECT_EQ(std::memcmp(&original, &linking.m_sProfile, sizeof(original)), 0);
}

TEST_F(MenuListRegressionTest, LoadAndSaveBeginAcquireInterfaceAndCountsStayLive)
{
    SaveInfoDouble save;
    auto& menu = *static_cast<Hitman::ZHM3MenuElements*>(GameData().m_pMenuElements);
    ScopedValue<Hitman::IHM3SaveInterface*> savedInterface(menu.m_pSaveInterface, &save);
    Hitman::ZLoadGameList loadList;
    Hitman::ZSaveGameList saveList;
    loadList.Begin();
    saveList.Begin();
    EXPECT_EQ(loadList.m_pSaveInterface, &save);
    EXPECT_EQ(saveList.m_pSaveInterface, &save);
    for (int count : {0, 1, 3})
    {
        save.m_iCount = count;
        EXPECT_EQ(loadList.GetNumOfItems(), count);
        EXPECT_EQ(saveList.GetNumOfItems(), count);
    }
    EXPECT_EQ(loadList.GetMaxNumOfButtons(), 9);
    EXPECT_EQ(saveList.GetMaxNumOfButtons(), 9);
    EXPECT_EQ(loadList.GetFocus(), 0);
    EXPECT_EQ(saveList.GetSelectedItem(), -1);
}

TEST_F(MenuListRegressionTest, LoadEmptySlotDoesNotSelectSlotOrOpenWindow)
{
    SaveInfoDouble save;
    save.m_Info.bEmpty = true;
    save.m_Info.iSaveSlot = 23;
    Hitman::ZLoadGameList list;
    list.m_pSaveInterface = &save;
    ASSERT_EQ(GameData().m_pMenuElements->m_pXMLGUISystem, nullptr);
    list.Activate(2);
    EXPECT_EQ(save.m_iRequestedIndex, 2);
    EXPECT_EQ(save.m_iSlotWrites, 0);
    EXPECT_EQ(save.m_iWrittenSlot, -1);
}

TEST_F(MenuListRegressionTest, EmptySaveSlotNonTextColumnsLeaveOutputUntouched)
{
    SaveInfoDouble save;
    save.m_Info.bEmpty = true;
    Hitman::ZSaveGameList list;
    list.m_pSaveInterface = &save;
    Glacier::zstring text("keep empty slot details");
    for (int column : {-1, 1, 2})
    {
        list.GetCellText(2, column, text);
        EXPECT_STREQ(text.c_str(), "keep empty slot details");
    }
    EXPECT_EQ(save.m_iRequestedIndex, 2);
}

TEST_F(MenuListValueTest, SaveWindowSplitsFirstColonAndKeepsNamesWithoutSeparator)
{
    Hitman::ZSaveGameList list;
    Glacier::zstring argument("empty:occupied:detail");
    list.SetWindow(argument);
    argument = "changed argument";
    EXPECT_STREQ(list.m_sEmptyWindow.c_str(), "empty");
    EXPECT_STREQ(list.m_sOccupiedWindow.c_str(), "occupied:detail");
    list.SetWindow(Glacier::zstring("without separator"));
    EXPECT_STREQ(list.m_sEmptyWindow.c_str(), "empty");
    EXPECT_STREQ(list.m_sOccupiedWindow.c_str(), "occupied:detail");
    list.SetWindow(Glacier::zstring(""));
    EXPECT_STREQ(list.m_sEmptyWindow.c_str(), "empty");
    EXPECT_STREQ(list.m_sOccupiedWindow.c_str(), "occupied:detail");
}

TEST_F(MenuListValueTest, SaveWindowAcceptsEmptyComponentsAndReplacesPreviousNames)
{
    Hitman::ZSaveGameList list;
    list.SetWindow(Glacier::zstring(":occupied"));
    EXPECT_STREQ(list.m_sEmptyWindow.c_str(), "");
    EXPECT_STREQ(list.m_sOccupiedWindow.c_str(), "occupied");
    list.SetWindow(Glacier::zstring("empty:"));
    EXPECT_STREQ(list.m_sEmptyWindow.c_str(), "empty");
    EXPECT_STREQ(list.m_sOccupiedWindow.c_str(), "");
    list.SetWindow(Glacier::zstring(":"));
    EXPECT_TRUE(list.m_sEmptyWindow.empty());
    EXPECT_TRUE(list.m_sOccupiedWindow.empty());
}

TEST_F(MenuListValueTest, LoadWindowCopiesEntireArgumentIncludingColon)
{
    Hitman::ZLoadGameList list;
    Glacier::zstring argument("load:confirmation");
    list.SetWindow(argument);
    argument = "changed argument";
    EXPECT_STREQ(list.m_sWindow.c_str(), "load:confirmation");
    list.SetWindow(Glacier::zstring(""));
    EXPECT_TRUE(list.m_sWindow.empty());
}

TEST_F(MenuListValueTest, FixedCountsFocusAndCheckedDefaultsMatchPC)
{
    Hitman::ZOnlineLevelStats online;
    Hitman::ZButtonConfigurationList controls;
    EXPECT_EQ(online.GetNumOfItems(), 4);
    EXPECT_EQ(online.GetMaxNumOfButtons(), 4);
    EXPECT_EQ(controls.GetNumOfItems(), 32);
    EXPECT_EQ(controls.GetMaxNumOfButtons(), 15);
    EXPECT_EQ(controls.GetFocus(), 0);
    EXPECT_FALSE(controls.m_bSnapshotValid);
    EXPECT_FALSE(controls.m_bSkipClose);
    EXPECT_FALSE(controls.m_bResetToDefault);
    EXPECT_FALSE(controls.m_bCancel);
    controls.FocusChanged(31);
    EXPECT_EQ(controls.GetFocus(), 31);
    EXPECT_FALSE(online.GetChecked(0));
    EXPECT_FALSE(controls.GetChecked(31));
}

TEST_F(MenuListValueTest, ControlSkipCloseClearsOnlySkipFlagWithoutEngineAccess)
{
    ScopedValue<Glacier::ZGameData*> gameData(Glacier::g_pGameData, nullptr);
    ScopedValue<Glacier::ZActionManager*> action(Glacier::Action::instance, nullptr);
    Hitman::ZButtonConfigurationList list;
    list.m_bSnapshotValid = true;
    list.m_bSkipClose = true;
    list.m_bResetToDefault = true;
    list.Cancel();
    list.FocusChanged(9);
    list.m_iActivatedItem = 17;
    list.m_aBindings[0] = {4, 5};
    list.Close();
    EXPECT_FALSE(list.m_bSkipClose);
    EXPECT_TRUE(list.m_bSnapshotValid);
    EXPECT_TRUE(list.m_bResetToDefault);
    EXPECT_TRUE(list.m_bCancel);
    EXPECT_EQ(list.GetFocus(), 9);
    EXPECT_EQ(list.m_iActivatedItem, 17);
    EXPECT_EQ(list.m_aBindings[0].iDevice, 4);
    EXPECT_EQ(list.m_aBindings[0].iControl, 5);
}

TEST_F(MenuListValueTest, ControlNonzeroColumnsUseCachedNamesWithoutEngineAccess)
{
    ScopedValue<Glacier::ZSysInterface*> sysInterface(Glacier::g_pSysInterface, nullptr);
    Hitman::ZButtonConfigurationList list;
    list.m_asKeyNames[31] = "cached select key";
    Glacier::zstring text;
    for (int column : {-1, 1, 2})
    {
        list.GetCellText(31, column, text);
        EXPECT_STREQ(text.c_str(), "cached select key");
    }
    Glacier::zstring window("capture key");
    list.SetWindow(window);
    window.clear();
    EXPECT_STREQ(list.m_sWindow.c_str(), "capture key");
}

TEST_F(MenuControlListTest, BeginSnapshotsOnlyOnceButRefreshesAllKeyNames)
{
    Hitman::ZButtonConfigurationList list;
    for (int i = 0; i < 32; ++i)
    {
        auto& binding = GameData().m_LevelLinking.m_sProfile.m_aBindings[i];
        binding.iDevice = i - 1;
        binding.iControl = 100 + i;
    }
    list.Begin();
    EXPECT_TRUE(list.m_bSnapshotValid);
    for (int i = 0; i < 32; ++i)
    {
        EXPECT_EQ(list.m_aBindings[i].iDevice, i - 1);
        EXPECT_EQ(list.m_aBindings[i].iControl, 100 + i);
        EXPECT_STREQ(list.m_asKeyNames[i].c_str(), "fallback key");
        GameData().m_LevelLinking.m_sProfile.m_aBindings[i] = {-1, -1};
    }
    m_Action->m_pszKeyName = "refreshed key";
    list.Begin();
    for (int i = 0; i < 32; ++i)
    {
        EXPECT_EQ(list.m_aBindings[i].iDevice, i - 1);
        EXPECT_EQ(list.m_aBindings[i].iControl, 100 + i);
        EXPECT_STREQ(list.m_asKeyNames[i].c_str(), "refreshed key");
    }
    EXPECT_EQ(m_Action->m_iSystemNameCalls, 64);
    EXPECT_EQ(m_Action->m_iFallbackCalls, 64);
    EXPECT_TRUE(m_Action->m_bAllFirstKey);
}

TEST_F(MenuControlListTest, CloseWithUnsetBindingsResetsSessionButKeepsActivatedRow)
{
    Hitman::ZButtonConfigurationList list;
    InitializeSnapshot(list);
    list.Close();
    ExpectClosedState(list);
    EXPECT_EQ(m_Action->m_iResetCalls, 0);
    for (const auto& binding : list.m_aBindings)
    {
        EXPECT_EQ(binding.iDevice, -1);
        EXPECT_EQ(binding.iControl, -1);
    }
}

TEST_F(MenuControlListTest, DefaultResetClearsAllProfileBindingsAndSessionState)
{
    Hitman::ZButtonConfigurationList list;
    InitializeSnapshot(list);
    list.m_bResetToDefault = true;
    auto& profile = GameData().m_LevelLinking.m_sProfile;
    profile.m_aOpaque5D8C[0] = 0x5A;
    for (int i = 0; i < 32; ++i)
        profile.m_aBindings[i] = {i, 100 + i};
    list.Close();
    ExpectClosedState(list);
    EXPECT_EQ(m_Action->m_iResetCalls, 1);
    for (const auto& binding : profile.m_aBindings)
    {
        EXPECT_EQ(binding.iDevice, -1);
        EXPECT_EQ(binding.iControl, -1);
    }
    EXPECT_EQ(profile.m_aOpaque5D8C[0], 0x5A);
}

namespace
{
    struct PackedAudioOptionsBank
    {
        uint32_t m_TableOffset{offsetof(PackedAudioOptionsBank, m_Info)};
        Glacier::SSoundGroup m_Groups[3]{};
        uint32_t m_Children[2]{};
        uint32_t m_Info[53]{};
        uint32_t m_Entries[3]{};
        char m_Names[32]{"Master\0SFX_User\0SFX"};

        PackedAudioOptionsBank()
        {
            static_assert(offsetof(Glacier::SSoundGroup, m_Values) == 0x24);
            static_assert(offsetof(Glacier::SSoundGroup, m_CalculatedValues) == 0x30);
            static_assert(offsetof(Glacier::SSoundGroup, m_NameOffset) == 0x3C);
            static_assert(offsetof(Glacier::SSoundGroup, m_MasterOffset) == 0x40);
            static_assert(offsetof(Glacier::SSoundGroup, m_bExposeToUser) == 0x46);
            static_assert(offsetof(Glacier::SSoundGroup, m_bUseMasterPitch) == 0x4A);
            m_Info[26] = 3; // PC type-23 count: info + 4 * (type + 3).
            m_Info[51] = offsetof(PackedAudioOptionsBank, m_Entries);
            const uint32_t nameOffsets[] = {0, 7, 16};
            for (uint32_t i = 0; i < 3; ++i)
            {
                m_Entries[i] = offsetof(PackedAudioOptionsBank, m_Groups) + i * sizeof(Glacier::SSoundGroup);
                m_Groups[i].m_NameOffset = offsetof(PackedAudioOptionsBank, m_Names) + nameOffsets[i];
                m_Groups[i].m_Values.m_fVolumeAttenuation = 1.0f;
                m_Groups[i].m_Values.m_lMaxChannels = 100;
                m_Groups[i].m_CalculatedValues = m_Groups[i].m_Values;
                if (i)
                    m_Groups[i].m_MasterOffset = m_Entries[i - 1];
                if (i < 2)
                {
                    m_Groups[i].m_Childs.m_lEntryOffset = offsetof(PackedAudioOptionsBank, m_Children) + i * sizeof(uint32_t);
                    m_Groups[i].m_Childs.m_lEntryCount = 1;
                }
            }
            m_Children[0] = m_Entries[1];
            m_Children[1] = m_Entries[2];
            m_Groups[1].m_bExposeToUser = true;
        }
    };
}

TEST_F(MenuListRegressionTest, AudioDefaultsAndOptionBindingConvertPercentToGroupGain)
{
    PackedAudioOptionsBank bank;
    Glacier::ZDllSoundWintel soundDll;
    soundDll.m_pPackedData = reinterpret_cast<char*>(&bank);
    soundDll.m_lPackedDataSize = sizeof(bank);
    ScopedValue<Glacier::ZDllBase*> soundBinding(SysInterface().m_pSoundDll, &soundDll);
    auto* options = static_cast<Hitman::ZHM3MenuElements*>(GameData().m_pMenuElements)->m_pHM3Options;
    options->m_pConfiguration->RemoveOption("Audio_Volume_Sfx");
    options->ReadGamerDefaults();
    EXPECT_EQ(options->GetOptionValue("Audio_Volume_Sfx", 0), 100);
    auto& groups = options->m_pAudioUserOptions->GetGroupVolumeParameters();
    EXPECT_EQ(groups.FindGroup("SFX_User"), &bank.m_Groups[1]);
    EXPECT_EQ(groups.FindGroup("SFX"), nullptr);
    EXPECT_EQ(groups.FindGroup("Movie"), nullptr);
    EXPECT_FLOAT_EQ(bank.m_Groups[1].m_CalculatedValues.m_fVolumeAttenuation, 1.0f);
    Glacier::ZOption option;
    option.m_sOption = Glacier::zstring("Audio_Volume_Sfx");
    EXPECT_EQ(option.m_pOptionInterface, options);
    for (const int value : {0, 50, 100})
    {
        option.SetOptionValue(value);
        EXPECT_EQ(option.GetOptionValue(), value);
        EXPECT_FLOAT_EQ(bank.m_Groups[1].m_Values.m_fVolumeAttenuation, value * 0.01f);
        EXPECT_FLOAT_EQ(bank.m_Groups[2].m_CalculatedValues.m_fVolumeAttenuation, value * 0.01f);
    }
}

TEST_F(MenuListRegressionTest, AudioGroupPitchInheritanceUsesMasterPitchFlagNotFade)
{
    PackedAudioOptionsBank bank;
    Glacier::ZDllSoundWintel soundDll;
    soundDll.m_pPackedData = reinterpret_cast<char*>(&bank);
    soundDll.m_lPackedDataSize = sizeof(bank);
    ScopedValue<Glacier::ZDllBase*> soundBinding(SysInterface().m_pSoundDll, &soundDll);
    Glacier::IAudioUserOptions options;
    bank.m_Groups[0].m_Values.m_fVolumeAttenuation = 0.5f;
    bank.m_Groups[0].m_Values.m_fPitch = 100.0f;
    bank.m_Groups[1].m_Values.m_fPitch = 200.0f;
    bank.m_Groups[2].m_Values.m_fPitch = 300.0f;
    bank.m_Groups[2].m_bUseMasterPitch = true;
    options.SetGroupVolume("SFX_User", 0.5f);
    EXPECT_FLOAT_EQ(bank.m_Groups[2].m_CalculatedValues.m_fVolumeAttenuation, 0.25f);
    EXPECT_FLOAT_EQ(bank.m_Groups[2].m_CalculatedValues.m_fPitch, 600.0f);
    bank.m_Groups[2].m_bUseMasterPitch = false;
    bank.m_Groups[2].m_bUseFade = true;
    options.SetGroupVolume("SFX_User", 0.5f);
    EXPECT_FLOAT_EQ(bank.m_Groups[2].m_CalculatedValues.m_fPitch, 300.0f);
}

TEST_F(MenuControlListTest, CancelTakesPriorityOverDefaultReset)
{
    Hitman::ZButtonConfigurationList list;
    InitializeSnapshot(list);
    list.m_bResetToDefault = true;
    list.Cancel();
    for (int i = 0; i < 32; ++i)
        GameData().m_LevelLinking.m_sProfile.m_aBindings[i] = {42 + i, -1};
    list.Close();
    ExpectClosedState(list);
    EXPECT_EQ(m_Action->m_iResetCalls, 1);
    for (int i = 0; i < 32; ++i)
    {
        EXPECT_EQ(GameData().m_LevelLinking.m_sProfile.m_aBindings[i].iDevice, 42 + i);
        EXPECT_EQ(GameData().m_LevelLinking.m_sProfile.m_aBindings[i].iControl, -1);
    }
}

#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUISlider.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ZMessageResolver.h>

namespace
{
    class MenuAudioSliderRoutingTest : public MenuListRegressionTest
    {
    protected:
        void SetUp() override
        {
            m_PreviousGeomBuffer = Glacier::ZGeomBuffer::m_Instance;
            m_PreviousEventBuffer = Glacier::ZEventBuffer::m_Instance;
            m_PreviousDeleteType = Glacier::ZGeomBuffer::m_lDeleteGeomType;
            MenuListRegressionTest::SetUp();
            // Fresh configurations fall back to process-wide options, and volume
            // setters publish there too. Isolate both INI import and slider writes.
            for (auto& option : m_SavedOptions)
            {
                char* value = nullptr;
                option.m_bPresent = Glacier::ZSysInterface::GetOption(option.m_pszName, &value);
                if (option.m_bPresent)
                    option.m_Value = Glacier::zstring(value);
                SysInterface().RemoveOption(option.m_pszName);
            }
            // Scene loading normally resolves these before event dispatch. Command
            // checks CreateViews even when handling a window notification (0x8000).
            Glacier::ZMessageResolver::ResolveAll();
            EngineData().m_pGeomBuffer = ZUniMemory::New<Glacier::ZGeomBuffer>(
                sizeof(Glacier::ZBaseGeom) * 6, 4096, 512, 4096);

            m_Windows = MakeGeom<Glacier::ZWINDOWS>();
            m_Windows->m_pControlInFocus = nullptr;
            m_Windows->m_bFadeEnabled = false;
            auto* owner = MakeGeom<Glacier::ZWINDOW>();
            owner->m_pSystem = m_Windows;
            m_Slider = MakeGeom<Glacier::ZSlider>();
            m_Slider->m_pSystem = m_Windows;
            m_Slider->m_rOwner = owner->GetRef();
            m_Slider->m_dwControlState = 1;
            m_Slider->m_fSlideSize = 200.0f;
            m_Slider->m_dwButtonWidth = 12;
            m_Slider->m_rButton = MakeGeom<Glacier::ZBUTTON>()->GetRef();
            m_Slider->SetRange(0, 100);

            m_GUI = static_cast<Glacier::ZXMLGUISystem*>(
                Glacier::ZBaseConRout::GetFactory().Create("ZXMLGUISystem"));
            ASSERT_NE(m_GUI, nullptr);
            // Skip camera/XML initialization, not event dispatch: attach the real
            // factory event and use ActivateMenu's exact slider subscription.
            m_GUI->m_Status = Glacier::ZEventBase::STATUS_OK;
            owner->AttachEvent(*m_GUI);
            m_Windows->AddSubscriber(Glacier::ZWN_SLIDERCHANGE, 0, owner, 10.0f, false);
            auto* menu = GameData().m_pMenuElements;
            menu->m_pXMLGUISystem = m_GUI;
            m_Element = ZUniMemory::New<Glacier::ZGUISlider>();
            m_Element->m_pSlider = m_Slider;
            m_PreviousElementCount = menu->m_iNumOfGUIBaseType;
            m_Element->m_iIndex = menu->AddGUIBase(m_Element, Glacier::ZMenuElements::EGUI_ELEMENT);
            m_Slider->SetControlId(m_Element->m_iIndex);
        }

        void TearDown() override
        {
            GameData().m_pMenuElements->m_iNumOfGUIBaseType = m_PreviousElementCount;
            GameData().m_pMenuElements->m_pXMLGUISystem = nullptr;
            ZUniMemory::Delete(m_Element);
            if (m_GUI)
                m_GUI->Delete();
            for (auto* geom : m_Geoms)
            {
                if (!geom)
                    continue;
                auto* base = geom->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            for (const auto& option : m_SavedOptions)
            {
                if (option.m_bPresent)
                    SysInterface().SetOption(option.m_pszName, option.m_Value.c_str());
                else
                    SysInterface().RemoveOption(option.m_pszName);
            }
            // Engine teardown calls FreeMsgValues, clearing the global resolvers
            // before the next fixture creates its own message registry.
            MenuListRegressionTest::TearDown();
            Glacier::ZGeomBuffer::m_Instance = m_PreviousGeomBuffer;
            Glacier::ZEventBuffer::m_Instance = m_PreviousEventBuffer;
            Glacier::ZGeomBuffer::m_lDeleteGeomType = m_PreviousDeleteType;
        }

        template <typename T>
        T* MakeGeom()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("audio-slider-routing", base);
            geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
            geom->m_NrAttachGeom = 0;
            m_Geoms[m_iNumGeoms++] = geom;
            return geom;
        }

        Hitman::ZHM3Options* Options()
        {
            return static_cast<Hitman::ZHM3MenuElements*>(GameData().m_pMenuElements)->m_pHM3Options;
        }

        void BindOption(const char* option)
        {
            const char* attributes[]{"Name", "Volume", "Option", option,
                "LowerBound", "0", "UpperBound", "100", "Step", "1", nullptr};
            m_Element->readParams(attributes, GameData().m_pMenuElements);
            EXPECT_EQ(m_Element->m_pOptionInterface, Options());
        }

        Glacier::ZWINDOWS* m_Windows{};
        Glacier::ZSlider* m_Slider{};
        Glacier::ZXMLGUISystem* m_GUI{};
        Glacier::ZGUISlider* m_Element{};

    private:
        struct SavedOption
        {
            const char* m_pszName;
            Glacier::zstring m_Value;
            bool m_bPresent{};
        };

        // COM tests replace the PC reference entry with a string cast. ZWINDOWS
        // needs the real reference cast when publishing rWindows to the scene COM.
        ScopedValue<Glacier::CCOMTypeCast> m_ReferenceTypeCast{
            Glacier::CCOMTypeTable[4],
            {('r' << 24) | (' ' << 16) | (' ' << 8) | ' ', 1,
                Glacier::CCOM_TYPE_REF, 4, Glacier::CCOM_FORMAT_int32}
        };
        SavedOption m_SavedOptions[6]{
            {"Audio_Volume_Sfx"},
            {"Audio_Volume_Dialog"},
            {"Audio_Volume_Music"},
            {"Audio_Volume_Ambience"},
            {"Audio_Volume_Movie"},
            {"ReadMainIni"}
        };
        Glacier::ZGEOM* m_Geoms[4]{};
        int m_iNumGeoms{};
        int32_t m_PreviousElementCount{};
        Glacier::ZGeomBuffer* m_PreviousGeomBuffer{};
        Glacier::ZEventBuffer* m_PreviousEventBuffer{};
        uint32_t m_PreviousDeleteType{};
    };
}

TEST_F(MenuAudioSliderRoutingTest, UserInputRoutesThroughXMLBindingToAllFiveAudioGroups)
{
    PackedAudioOptionsBank bank;
    Glacier::ZDllSoundWintel soundDll;
    soundDll.m_pPackedData = reinterpret_cast<char*>(&bank);
    soundDll.m_lPackedDataSize = sizeof(bank);
    ScopedValue<Glacier::ZDllBase*> soundBinding(SysInterface().m_pSoundDll, &soundDll);
    Options()->ReadGamerDefaults();
    // Reuse the exposed group's address; FindGroup resolves its name on every call.
    bank.m_Groups[2].m_NameOffset = offsetof(PackedAudioOptionsBank, m_Names) + 24;
    std::strcpy(bank.m_Names + 24, "Leaf");
    const char* optionNames[]{"Audio_Volume_Sfx", "Audio_Volume_Dialog", "Audio_Volume_Music",
        "Audio_Volume_Ambience", "Audio_Volume_Movie"};
    const char* groupNames[]{"SFX_User", "Dialog_User", "Music_User", "Ambient_User", "Movie"};
    for (int i = 0; i < 5; ++i)
    {
        SCOPED_TRACE(optionNames[i]);
        std::strcpy(bank.m_Names + 7, groupNames[i]);
        BindOption(optionNames[i]);
        ASSERT_TRUE(m_Element->m_bSyncOption);
        for (const int value : {0, 50, 100})
        {
            ASSERT_TRUE(m_Slider->SetValue(value ? value - 1 : 1, false));
            // No direct option setter or direct OnSliderChange call: real input
            // runs Update -> NotifyChange -> subscribers -> attached GUI event.
            ASSERT_TRUE(m_Slider->OnKeyPress(value ? 126 : 125));
            EXPECT_EQ(m_Slider->GetValue(), value);
            EXPECT_EQ(m_Element->GetOptionValue(), value);
            EXPECT_FLOAT_EQ(Options()->m_pConfiguration->GetGenericFloat(optionNames[i], -1.0f),
                static_cast<float>(value));
            EXPECT_FLOAT_EQ(bank.m_Groups[1].m_Values.m_fVolumeAttenuation, value * 0.01f);
            EXPECT_FLOAT_EQ(bank.m_Groups[2].m_CalculatedValues.m_fVolumeAttenuation, value * 0.01f);
        }
    }
}

TEST_F(MenuAudioSliderRoutingTest, SyncSuppressionIsTransientAndInvalidateKeepsPCNotificationOrder)
{
    PackedAudioOptionsBank bank;
    Glacier::ZDllSoundWintel soundDll;
    soundDll.m_pPackedData = reinterpret_cast<char*>(&bank);
    soundDll.m_lPackedDataSize = sizeof(bank);
    ScopedValue<Glacier::ZDllBase*> soundBinding(SysInterface().m_pSoundDll, &soundDll);
    Options()->ReadGamerDefaults();
    BindOption("Audio_Volume_Sfx");
    Options()->m_pConfiguration->SetGenericOptionValue<float>("Audio_Volume_Sfx", 50.0f);
    ASSERT_TRUE(m_Slider->SetValue(50, false));
    m_Element->m_bSyncOption = false;
    ASSERT_TRUE(m_Slider->OnKeyPress(126));
    EXPECT_EQ(m_Slider->GetValue(), 51);
    EXPECT_EQ(m_Element->GetOptionValue(), 50);
    EXPECT_FLOAT_EQ(bank.m_Groups[1].m_Values.m_fVolumeAttenuation, 1.0f);

    m_Element->m_bSyncOption = true;
    ASSERT_TRUE(m_Slider->OnKeyPress(126));
    EXPECT_EQ(m_Element->GetOptionValue(), 52);
    EXPECT_FLOAT_EQ(bank.m_Groups[2].m_CalculatedValues.m_fVolumeAttenuation, 0.52f);

    Options()->m_pConfiguration->SetGenericOptionValue<float>("Audio_Volume_Sfx", 25.0f);
    // PC 0x562020 notifies before suppressing the text-only SetValue call.
    m_Element->Invalidate();
    EXPECT_EQ(m_Slider->GetValue(), 25);
    EXPECT_FLOAT_EQ(bank.m_Groups[2].m_CalculatedValues.m_fVolumeAttenuation, 0.25f);
    EXPECT_TRUE(m_Element->m_bSyncOption);
    ASSERT_TRUE(m_Slider->OnKeyPress(126));
    EXPECT_EQ(m_Element->GetOptionValue(), 26);
    EXPECT_FLOAT_EQ(bank.m_Groups[2].m_CalculatedValues.m_fVolumeAttenuation, 0.26f);

    ASSERT_TRUE(m_Slider->SetValue(17, false));
    m_Slider->m_bTracking = true;
    EXPECT_FALSE(m_Slider->OnStateChanged(m_Slider->m_rButton, 1));
    EXPECT_FALSE(m_Slider->m_bTracking);
    EXPECT_EQ(m_Element->GetOptionValue(), 17);
    EXPECT_FLOAT_EQ(bank.m_Groups[2].m_CalculatedValues.m_fVolumeAttenuation, 0.17f);
}

TEST_F(MenuAudioSliderRoutingTest, UserChangesApplyImmediatelyAndCancelRestoresAudioBackup)
{
    PackedAudioOptionsBank bank;
    Glacier::ZDllSoundWintel soundDll;
    soundDll.m_pPackedData = reinterpret_cast<char*>(&bank);
    soundDll.m_lPackedDataSize = sizeof(bank);
    ScopedValue<Glacier::ZDllBase*> soundBinding(SysInterface().m_pSoundDll, &soundDll);
    Options()->ReadGamerDefaults();
    BindOption("Audio_Volume_Sfx");
    m_GUI->m_bWindowPush = true;
    m_Element->ZOption::Setup(nullptr, nullptr, nullptr);
    EXPECT_EQ(m_Element->m_iBackup, 100);
    ASSERT_TRUE(m_Slider->SetValue(1, false));
    ASSERT_TRUE(m_Slider->OnKeyPress(125));
    EXPECT_EQ(m_Element->GetOptionValue(), 0);
    EXPECT_FLOAT_EQ(bank.m_Groups[2].m_CalculatedValues.m_fVolumeAttenuation, 0.0f);

    m_Element->Cancel();
    EXPECT_EQ(m_Element->GetOptionValue(), 100);
    EXPECT_FLOAT_EQ(bank.m_Groups[2].m_CalculatedValues.m_fVolumeAttenuation, 1.0f);
    EXPECT_TRUE(Options()->m_bFeedback);
}
