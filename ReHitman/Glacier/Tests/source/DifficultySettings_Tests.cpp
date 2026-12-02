#include <BloodMoney/Game/ZHM3DifficultySettings.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlHideout.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Filesystem/ZSysFileWintel.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/System/CConfiguration.h>
#include <Tests/EngineFixture.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>
#include <clocale>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <string>
#include <type_traits>

using namespace Hitman;

namespace
{
    const struct FloatSetting
    {
        const char* Tag;
        float SDifficultySettings::* Field;
        float Default;
    } s_FloatSettings[] = {
        {"StandDownTime", &SDifficultySettings::fstanddowntime, 20.0f},
        {"FollowTrailTime", &SDifficultySettings::ffollowtrailtime, 0.0f},
        {"HuntTargetTrackTime", &SDifficultySettings::fhunttargettracktime, 5.0f},
        {"SeeThroughDisguiseDistance", &SDifficultySettings::fseethroughdisguisedistance, 0.5f},
        {"SeeThroughDisguiseSpeed", &SDifficultySettings::fseethroughdisguisespeed, 0.5f},
        {"ForgetDisguiseSpeed", &SDifficultySettings::fforgetdisguisespeed, 2.0f},
        {"RunSuspiciousRange", &SDifficultySettings::frunsuspiciousrange, 0.0f},
        {"AccuracyModifier", &SDifficultySettings::faccuracymodifier, 1.0f},
        {"BurstLength", &SDifficultySettings::fburstlength, 0.4f},
        {"ROFMultiplier", &SDifficultySettings::frofmultiplier, 1.0f},
        {"AimSpeed", &SDifficultySettings::faimspeed, 0.2f},
        {"DrawSpeedMultiplier", &SDifficultySettings::fdrawspeedmultiplier, 0.2f},
        {"ShotHearingRange", &SDifficultySettings::fshothearingrange, 20.0f},
        {"ScreamHearingRange", &SDifficultySettings::fscreamhearingrange, 7.0f},
        {"CheckFootstepsBehindRange", &SDifficultySettings::fcheckfootstepsbehindrange, 2.0f},
        {"ActorRelaxedVisionRange", &SDifficultySettings::factorrelaxedvisionrange, 3000.0f},
        {"ActorRelaxedFOV", &SDifficultySettings::factorrelaxedfov, 60.0f},
        {"ActorAlertVisionRange", &SDifficultySettings::factoralertvisionrange, 5000.0f},
        {"ActorAlertFOV", &SDifficultySettings::factoralertfov, 120.0f},
        {"FallingDamageMultiplier", &SDifficultySettings::ffallingdamagemultiplier, 1.0f},
        {"UseCoverPercentage", &SDifficultySettings::fusecoverpercentage, 0.75f},
        {"BleedToDeathTime", &SDifficultySettings::fbleedtodeathtime, 10.0f},
        {"CivilianAttackHMPercentage", &SDifficultySettings::fciviliansattackhmpercentage, 0.1f},
        {"CivilianHideTime", &SDifficultySettings::fcivilianhidetime, 5.0f},
        {"LockPickTimeMultiplier", &SDifficultySettings::flockpicktimemultiplier, 1.0f},
        {"FriskIntrusionDecayTime", &SDifficultySettings::ffriskintrusiondecaytime, 1.0f},
        {"SmallWeaponVisibleMultiplierCivilian", &SDifficultySettings::fsmallweaponvisiblemultiplierciv, 1.0f},
        {"SmallWeaponVisibleMultiplierGuard", &SDifficultySettings::fsmallweaponvisiblemultipliergrd, 1.0f},
        {"MoneyMultiplier", &SDifficultySettings::fmoneymultiplier, 1.0f},
        {"MaxMoneyMultiplier", &SDifficultySettings::fmaxmoneymultiplier, 2.0f},
    };

    void ExpectDefaults(const SDifficultySettings& settings)
    {
        for (const auto& field : s_FloatSettings)
        {
            SCOPED_TRACE(field.Tag);
            EXPECT_FLOAT_EQ(settings.*field.Field, field.Default);
        }
        EXPECT_EQ(settings.ihitmanhitpoints, 60);
        EXPECT_EQ(settings.iguardhitpoints, 50);
        EXPECT_EQ(settings.icivilianhitpoints, 50);
        EXPECT_EQ(settings.itargethitpoints, 50);
        EXPECT_FALSE(settings.bautoaim);
        EXPECT_FALSE(settings.bheadshotsagainsthitman);
        EXPECT_FLOAT_EQ(settings.fcleanupprice, 0.0f);
        EXPECT_FLOAT_EQ(settings.finnocentbribeprice, 0.0f);
        EXPECT_FLOAT_EQ(settings.fpolicebribeprice, 0.0f);
        EXPECT_FLOAT_EQ(settings.fnewidentityprice, 0.0f);
        EXPECT_FLOAT_EQ(settings.fweaponupgradeprice, 0.0f);
        EXPECT_FLOAT_EQ(settings.fweaponretrieveprice, 0.0f);
    }

    // Only these two virtual filesystem operations are used by the XML loader.
    // No test reads a real DifficultySettings.xml or touches the host filesystem.
    class DifficultyXMLFiles : public Glacier::ZSysFileWintel
    {
    public:
        const char* Source = nullptr;
        int SizeCalls = 0;
        int LoadCalls = 0;
        bool ShortRead = false;
        bool FailedRead = false;

        int GetSize(const char* pszName, bool bNoBig) override
        {
            // GameData also reloads money settings; this fixture supplies only difficulty XML.
            if (std::strcmp(pszName, "Money.xml") == 0)
            {
                EXPECT_FALSE(bNoBig);
                return -1;
            }
            ++SizeCalls;
            EXPECT_STREQ(pszName, "DifficultySettings.xml");
            EXPECT_FALSE(bNoBig);
            return Source ? static_cast<int>(std::strlen(Source)) : -1;
        }

        int Load(const char* pszName, void* pData, int iSize, int iOffset, bool bNoBig) override
        {
            ++LoadCalls;
            EXPECT_STREQ(pszName, "DifficultySettings.xml");
            EXPECT_FALSE(bNoBig);
            EXPECT_EQ(iOffset, 0);
            EXPECT_NE(Source, nullptr);
            if (!Source || FailedRead)
                return -1;
            EXPECT_EQ(iSize, static_cast<int>(std::strlen(Source)));
            const int iRead = ShortRead ? iSize - 1 : iSize;
            std::memcpy(pData, Source, iRead);
            return iRead;
        }
    };

    class DifficultySettingsTest : public testing::Test
    {
    protected:
        void SetUp() override
        {
            m_pPreviousFiles = Glacier::g_pSysFile;
            m_Locale = std::setlocale(LC_NUMERIC, nullptr);
            m_pFiles = ZUniMemory::New<DifficultyXMLFiles>();
        }

        void TearDown() override
        {
            ZUniMemory::Delete(m_pFiles);
            Glacier::g_pSysFile = m_pPreviousFiles;
            std::setlocale(LC_NUMERIC, m_Locale.c_str());
        }

        DifficultyXMLFiles* m_pFiles = nullptr;

    private:
        Glacier::ZSysFile* m_pPreviousFiles = nullptr;
        std::string m_Locale;
    };

    // Follow BriefingWindow_Tests' typed-union setup: the menu/save constructors
    // see a valid zero-backed profile, and unfinished weapon-table pointers stay
    // null. Poison only the regression slot, using the declared member offset.
    class DifficultyGame
    {
    public:
        DifficultyGame() : Storage{}
        {
            uint8_t poison[sizeof(ZDifficultySettings*)];
            std::memset(poison, 0xCD, sizeof(poison));
            auto* slot = Storage + offsetof(ZHM3GameData, m_pDifficultySettings);
            std::memcpy(slot, poison, sizeof(poison));
            znew_placement(&Game);
            DifficultySlotInitialized = std::memcmp(slot, poison, sizeof(poison)) != 0;
            // A regressed constructor should fail assertions, not delete poison in teardown.
            if (!DifficultySlotInitialized)
                Game.m_pDifficultySettings = nullptr;
        }

        ~DifficultyGame()
        {
            auto* menus = static_cast<ZHM3MenuElements*>(Game.m_pMenuElements);
            if (menus)
            {
                if (menus->m_pHM3MenuFactory)
                {
                    auto*& stats = menus->m_pHM3MenuFactory->m_pOnlineLevelStats;
                    ZUniMemory::Delete(static_cast<ZOnlineLevelStats*>(stats));
                    stats = nullptr;
                }
                for (int i = 0; i < menus->m_iNumOfMenuFactories; ++i)
                {
                    auto*& factory = menus->m_apMenuFactory[i];
                    if (factory != menus->m_pStandardFactory && factory != menus->m_pHM3MenuFactory)
                    {
                        ZUniMemory::Delete(static_cast<ZOnlineElements*>(factory));
                        factory = nullptr;
                    }
                }
            }
            Game.~ZHM3GameData();
        }

        union { uint8_t Storage[sizeof(ZHM3GameData)]; ZHM3GameData Game; };
        bool DifficultySlotInitialized = false;
    };

    class DifficultyAudioProbe final : public Glacier::ZDllSoundWintel
    {
    public:
        ~DifficultyAudioProbe() override
        {
            // Init2 retains and modifies its static table. Restore the first
            // registered (default-settings) table after testing other ranks.
            if (Events)
                std::memcpy(Events, Baseline, sizeof(Baseline));
        }

        void RegisterAudioEvents(Glacier::SAudioEvent* pEvents, Glacier::SAudioEventNoiseLevel* pNoiseLevels) override
        {
            if (Registrations == 0)
                std::memcpy(Baseline, pEvents, sizeof(Baseline));
            ++Registrations;
            Events = pEvents;
            NoiseLevels = pNoiseLevels;
        }

        Glacier::SAudioEvent* Events = nullptr;
        Glacier::SAudioEventNoiseLevel* NoiseLevels = nullptr;
        int Registrations = 0;

    private:
        Glacier::SAudioEvent Baseline[22]{};
    };

    class DifficultyInput final : public Glacier::ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(Glacier::SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    // These tests' filesystem accepts only difficulty XML, not the menu XML now
    // loaded by the restored base OnLevelChangeBegin hook.
    class DifficultyOnlyLevelChange
    {
    public:
        explicit DifficultyOnlyLevelChange(Glacier::ZGameData& game)
            : Game(game), Menus(game.m_pMenuElements), PreviousInput(Glacier::SysInput::instance)
        {
            Game.m_pMenuElements = nullptr;
            Glacier::SysInput::instance = &Input;
        }
        ~DifficultyOnlyLevelChange()
        {
            Game.m_pMenuElements = Menus;
            Glacier::SysInput::instance = PreviousInput;
        }

    private:
        Glacier::ZGameData& Game;
        Glacier::ZMenuElements* Menus;
        Glacier::SysInput::ZInterface* PreviousInput;
        DifficultyInput Input;
    };

    class DifficultyGameDataTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            m_pPreviousGame = Glacier::g_pGameData;
            m_pPreviousFiles = Glacier::g_pSysFile;
            m_Locale = std::setlocale(LC_NUMERIC, nullptr);
            m_pPreviousBuffer = Glacier::ZGeomBuffer::m_Instance;
            m_pPreviousEvents = Glacier::ZEventBuffer::m_Instance;
            m_pPreviousLists = Glacier::ZGeomEventList::m_pGeomEventListBuffers;
            m_PreviousDeleteType = Glacier::ZGeomBuffer::m_lDeleteGeomType;
            m_pszPreviousName = Glacier::g_pGeomName;
            m_pPreviousBase = Glacier::g_pBaseGeom;
            m_FrameReady = Glacier::g_hFrameReady;
            m_EngineReady = Glacier::g_hSoundEngineReady;
            m_Processed = Glacier::g_hCmdFrameProcessed;
            Glacier::g_hFrameReady = Glacier::g_hSoundEngineReady = Glacier::g_hCmdFrameProcessed = nullptr;

            EngineFixture::SetUp();
            Glacier::g_pSysInterface = &SysInterface();
            SysInterface().m_pSoundDll = nullptr;
            const bool init = Glacier::CConfiguration::m_bInitConfig;
            Glacier::CConfiguration::m_bInitConfig = false;
            m_pConfiguration = ZUniMemory::New<Glacier::CConfiguration>();
            Glacier::CConfiguration::m_bInitConfig = init;
            SysInterface().m_pConfiguration = m_pConfiguration;
            m_pFiles = ZUniMemory::New<DifficultyXMLFiles>();
            m_pOwner = ZUniMemory::New<DifficultyGame>();
            ASSERT_TRUE(m_pOwner->DifficultySlotInitialized);
            ASSERT_NE(Game().m_pDifficultySettings, nullptr);
            Game().m_LevelLinking.m_sProfile = {};
        }

        void TearDown() override
        {
            if (m_pEvent)
            {
                // Direct Init2 calls leave STATUS_New; Delete would skip End.
                m_pEvent->End();
                m_pEvent->m_pBaseGeom = nullptr;
                m_pEvent->Delete();
                Game().m_LevelControl = nullptr;
            }
            if (m_pGeom)
            {
                auto* base = m_pGeom->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lPrim = 0;
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(m_pGeom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            SysInterface().m_pSoundDll = nullptr;
            ZUniMemory::Delete(m_pSound);
            ZUniMemory::Delete(m_pOwner);
            Glacier::g_pGameData = m_pPreviousGame;
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(m_pConfiguration);
            ZUniMemory::Delete(m_pFiles);
            EngineFixture::TearDown();
            Glacier::g_pSysFile = m_pPreviousFiles;
            std::setlocale(LC_NUMERIC, m_Locale.c_str());
            Glacier::ZGeomBuffer::m_Instance = m_pPreviousBuffer;
            Glacier::ZEventBuffer::m_Instance = m_pPreviousEvents;
            Glacier::ZGeomEventList::m_pGeomEventListBuffers = m_pPreviousLists;
            Glacier::ZGeomBuffer::m_lDeleteGeomType = m_PreviousDeleteType;
            Glacier::g_pGeomName = m_pszPreviousName;
            Glacier::g_pBaseGeom = m_pPreviousBase;
            if (Glacier::g_hFrameReady) CloseHandle(Glacier::g_hFrameReady);
            if (Glacier::g_hSoundEngineReady) CloseHandle(Glacier::g_hSoundEngineReady);
            if (Glacier::g_hCmdFrameProcessed) CloseHandle(Glacier::g_hCmdFrameProcessed);
            Glacier::g_hFrameReady = m_FrameReady;
            Glacier::g_hSoundEngineReady = m_EngineReady;
            Glacier::g_hCmdFrameProcessed = m_Processed;
        }

        ZHM3GameData& Game() { return m_pOwner->Game; }

        ZHM3LevelControlHideout* CreateAudioLevelControl(int poison = -1)
        {
            EngineData().m_pGeomBuffer = ZUniMemory::New<Glacier::ZGeomBuffer>(
                sizeof(Glacier::ZBaseGeom) * 8, 16384, 1024, 8192);
            Glacier::ZEventBase* poisonedStorage = nullptr;
            if (poison >= 0)
            {
                auto& buffer = Glacier::ZEventBuffer::Instance();
                poisonedStorage = buffer.AllocEventRam(sizeof(ZHM3LevelControlHideout));
                if (!poisonedStorage)
                    return nullptr;
                // Keep ZEventBase's allocation-size header intact for FreeEventRam.
                // Poison the arena itself, not ZUniMemory's zero-backed fallback.
                std::memset(reinterpret_cast<uint8_t*>(poisonedStorage) + sizeof(Glacier::ZEventBase),
                    poison, sizeof(ZHM3LevelControlHideout) - sizeof(Glacier::ZEventBase));
                buffer.FreeEventRam(poisonedStorage);
            }
            m_pEvent = Glacier::ZBaseConRout::GetFactory().Create("LevelControlHideout");
            if (poisonedStorage)
            {
                EXPECT_EQ(static_cast<Glacier::ZEventBase*>(m_pEvent), poisonedStorage);
                if (static_cast<Glacier::ZEventBase*>(m_pEvent) != poisonedStorage)
                    return nullptr;
            }
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            m_pGeom = ZUniMemory::New<Glacier::ZSTDOBJ>("DifficultyAudioHost", base);
            if (m_pEvent)
                m_pEvent->m_pBaseGeom = m_pGeom;
            m_pSound = ZUniMemory::New<DifficultyAudioProbe>();
            SysInterface().m_pSoundDll = m_pSound;
            return dynamic_cast<ZHM3LevelControlHideout*>(m_pEvent);
        }

        DifficultyGame* m_pOwner = nullptr;
        DifficultyXMLFiles* m_pFiles = nullptr;
        DifficultyAudioProbe* m_pSound = nullptr;
        Glacier::ZBaseConRout* m_pEvent = nullptr;
        Glacier::ZSTDOBJ* m_pGeom = nullptr;

    private:
        Glacier::CConfiguration* m_pConfiguration = nullptr;
        Glacier::ZGameData* m_pPreviousGame = nullptr;
        Glacier::ZSysFile* m_pPreviousFiles = nullptr;
        std::string m_Locale;
        Glacier::ZGeomBuffer* m_pPreviousBuffer = nullptr;
        Glacier::ZEventBuffer* m_pPreviousEvents = nullptr;
        Glacier::ZGeomEventListBuffers* m_pPreviousLists = nullptr;
        uint32_t m_PreviousDeleteType = 0;
        const char* m_pszPreviousName = nullptr;
        Glacier::ZBaseGeom* m_pPreviousBase = nullptr;
        HANDLE m_FrameReady = nullptr, m_EngineReady = nullptr, m_Processed = nullptr;
    };

    class DifficultyHideoutPostFilterTest : public DifficultyGameDataTest,
        public testing::WithParamInterface<int>
    {
    protected:
        void AssertInventoryPostFilterIdle(const ZHM3LevelControlHideout& level)
        {
            ASSERT_EQ(level.m_pPFCollection, nullptr);
            ASSERT_EQ(level.m_pPF, nullptr);
            ASSERT_EQ(level.m_pPFSet, nullptr);
            ASSERT_EQ(level.m_fPFBlend, 0.0f);
            ASSERT_EQ(level.m_PFFadeDir, 0);
        }
    };
}

TEST(DifficultySettings, ConstructorInitializesAllFourRanksWithoutLoading)
{
    static_assert(std::is_same_v<ZHM3DifficultySettings, ZDifficultySettings>);
    static_assert(!std::is_polymorphic_v<ZDifficultySettings>);
    static_assert(sizeof(ZDifficultySettings) == 0x294);
    static_assert(sizeof(SDifficultySettings) == 0xA4);
    static_assert(sizeof(ZDifficultySettingsXMLReader) == 0x1B0);
    ZDifficultySettings settings;
    EXPECT_FALSE(settings.m_bSettingsLoaded);
    for (const auto& rank : settings.aSettings)
        ExpectDefaults(rank);
}

TEST(DifficultySettings, SetDefaultValuesResetsAllRanksWithoutChangingLoadedFlag)
{
    ZDifficultySettings settings;
    for (auto& rank : settings.aSettings)
    {
        rank.fstanddowntime = -1.0f;
        rank.ihitmanhitpoints = -1;
        rank.bautoaim = true;
        rank.fweaponretrieveprice = -1.0f;
    }
    settings.m_bSettingsLoaded = true;
    settings.SetDefaultValues();
    EXPECT_TRUE(settings.m_bSettingsLoaded);
    for (const auto& rank : settings.aSettings)
        ExpectDefaults(rank);
}

TEST_F(DifficultySettingsTest, ExplicitLoadReadsEveryPcFloatTagAtTheCorrectRankStride)
{
    const char* ranks[] = {"Rookie", "Normal", "Expert", "Professional"};
    std::string xml = "<DifficultySettings>";
    int iField = 0;
    for (const auto& field : s_FloatSettings)
    {
        xml += std::string("<") + field.Tag;
        for (int iRank = 0; iRank < 4; ++iRank)
            xml += std::string(" ") + ranks[iRank] + "=\"" + std::to_string(100.25f + 4 * iField + iRank) + "\"";
        xml += "/>";
        ++iField;
    }
    xml += "</DifficultySettings>";
    m_pFiles->Source = xml.c_str();
    ZDifficultySettings settings;
    EXPECT_EQ(m_pFiles->SizeCalls, 0);
    ASSERT_TRUE(settings.LoadDifficultySettings());
    for (int iRank = 0; iRank < 4; ++iRank)
    {
        const auto rank = settings.GetDifficultySettings(iRank);
        iField = 0;
        for (const auto& field : s_FloatSettings)
        {
            SCOPED_TRACE(field.Tag);
            EXPECT_FLOAT_EQ(rank.*field.Field, 100.25f + 4 * iField + iRank);
            ++iField;
        }
        EXPECT_EQ(rank.ihitmanhitpoints, 60);
        EXPECT_FALSE(rank.bautoaim);
    }
    EXPECT_TRUE(settings.m_bSettingsLoaded);
    EXPECT_EQ(m_pFiles->SizeCalls, 1);
    EXPECT_EQ(m_pFiles->LoadCalls, 1);
}

TEST_F(DifficultySettingsTest, ReadsAllIntegerAndBooleanTagsForAllRanks)
{
    m_pFiles->Source =
        "<DifficultySettings>"
        "<HitmanHitpoints Rookie=\"101\" Normal=\"102\" Expert=\"103\" Professional=\"104\"/>"
        "<GuardHitpoints Rookie=\"201\" Normal=\"202\" Expert=\"203\" Professional=\"204\"/>"
        "<CivilianHitpoints Rookie=\"301\" Normal=\"302\" Expert=\"303\" Professional=\"304\"/>"
        "<TargetHitpoints Rookie=\"401\" Normal=\"402\" Expert=\"403\" Professional=\"404\"/>"
        "<AutoAim Rookie=\"true\" Normal=\"false\" Expert=\"True\" Professional=\"1\"/>"
        "<HeadshotsAgainstHitman Rookie=\"false\" Normal=\"true\" Expert=\"true\" Professional=\"TRUE\"/>"
        "</DifficultySettings>";
    ZDifficultySettings settings;
    for (auto& rank : settings.aSettings)
    {
        rank.bautoaim = true;
        rank.bheadshotsagainsthitman = true;
    }
    ASSERT_TRUE(settings.LoadDifficultySettings());
    for (int iRank = 0; iRank < 4; ++iRank)
    {
        const auto rank = settings.GetDifficultySettings(iRank);
        EXPECT_EQ(rank.ihitmanhitpoints, 101 + iRank);
        EXPECT_EQ(rank.iguardhitpoints, 201 + iRank);
        EXPECT_EQ(rank.icivilianhitpoints, 301 + iRank);
        EXPECT_EQ(rank.itargethitpoints, 401 + iRank);
        EXPECT_EQ(rank.bautoaim, iRank == 0);
        EXPECT_EQ(rank.bheadshotsagainsthitman, iRank == 1 || iRank == 2);
    }
}

TEST_F(DifficultySettingsTest, PartialAttributesPreserveDefaultsAndUsePcConversions)
{
    m_pFiles->Source =
        "<DifficultySettings>"
        "<StandDownTime Rookie=\"-2.5\" Expert=\"nonnumeric\"/>"
        "<HitmanHitpoints Normal=\"42.9\" Professional=\"nonnumeric\"/>"
        "<AutoAim Expert=\"true\"/>"
        "<MoneyMultiplier Professional=\"1.25\"/>"
        "</DifficultySettings>";
    ZDifficultySettings settings;
    ASSERT_TRUE(settings.LoadDifficultySettings());
    EXPECT_FLOAT_EQ(settings.aSettings[0].fstanddowntime, -2.5f);
    EXPECT_FLOAT_EQ(settings.aSettings[1].fstanddowntime, 20.0f);
    EXPECT_FLOAT_EQ(settings.aSettings[2].fstanddowntime, 0.0f);
    EXPECT_FLOAT_EQ(settings.aSettings[3].fstanddowntime, 20.0f);
    EXPECT_EQ(settings.aSettings[0].ihitmanhitpoints, 60);
    EXPECT_EQ(settings.aSettings[1].ihitmanhitpoints, 42);
    EXPECT_EQ(settings.aSettings[2].ihitmanhitpoints, 60);
    EXPECT_EQ(settings.aSettings[3].ihitmanhitpoints, 0);
    EXPECT_TRUE(settings.aSettings[2].bautoaim);
    EXPECT_FLOAT_EQ(settings.aSettings[3].fmoneymultiplier, 1.25f);
}

TEST_F(DifficultySettingsTest, IgnoresUnknownTagsPriceTagsAndIncorrectCase)
{
    m_pFiles->Source =
        "<DifficultySettings>"
        "<Unknown Rookie=\"999\"/><standdowntime Rookie=\"999\"/>"
        "<StandDownTime rookie=\"999\"/><CleanupPrice Rookie=\"999\"/>"
        "<InnocentBribePrice Rookie=\"999\"/><PoliceBribePrice Rookie=\"999\"/>"
        "<NewIdentityPrice Rookie=\"999\"/><WeaponUpgradePrice Rookie=\"999\"/>"
        "<WeaponRetrievePrice Rookie=\"999\"/>"
        "</DifficultySettings>";
    ZDifficultySettings settings;
    ASSERT_TRUE(settings.LoadDifficultySettings());
    for (const auto& rank : settings.aSettings)
        ExpectDefaults(rank);
}

TEST_F(DifficultySettingsTest, GetterDoesNotLoadOrChangeLoadedFlag)
{
    m_pFiles->Source = "<DifficultySettings><StandDownTime Rookie=\"999\"/></DifficultySettings>";
    ZDifficultySettings settings;
    for (int iRank = 0; iRank < 4; ++iRank)
        ExpectDefaults(settings.GetDifficultySettings(iRank));
    EXPECT_FALSE(settings.m_bSettingsLoaded);
    EXPECT_EQ(m_pFiles->SizeCalls, 0);
    EXPECT_EQ(m_pFiles->LoadCalls, 0);

    settings.m_bSettingsLoaded = true;
    for (int iRank = 0; iRank < 4; ++iRank)
        ExpectDefaults(settings.GetDifficultySettings(iRank));
    EXPECT_TRUE(settings.m_bSettingsLoaded);
    EXPECT_EQ(m_pFiles->SizeCalls, 0);
    EXPECT_EQ(m_pFiles->LoadCalls, 0);
}

TEST_F(DifficultySettingsTest, GetterReturnsACopyAndDoesNotReload)
{
    m_pFiles->Source = "<DifficultySettings><StandDownTime Normal=\"77.5\"/></DifficultySettings>";
    ZDifficultySettings settings;
    ASSERT_TRUE(settings.LoadDifficultySettings());
    auto result = settings.GetDifficultySettings(1);
    EXPECT_FLOAT_EQ(result.fstanddowntime, 77.5f);
    result.fstanddowntime = -1.0f;
    m_pFiles->Source = "<DifficultySettings><StandDownTime Normal=\"99\"/></DifficultySettings>";
    EXPECT_FLOAT_EQ(settings.GetDifficultySettings(1).fstanddowntime, 77.5f);
    EXPECT_EQ(m_pFiles->SizeCalls, 1);
    EXPECT_EQ(m_pFiles->LoadCalls, 1);
    ASSERT_TRUE(settings.LoadDifficultySettings());
    EXPECT_FLOAT_EQ(settings.GetDifficultySettings(1).fstanddowntime, 99.0f);
    EXPECT_EQ(m_pFiles->LoadCalls, 2);
}

TEST_F(DifficultySettingsTest, ExplicitReloadOnlyOverwritesPresentAttributes)
{
    m_pFiles->Source = "<DifficultySettings><StandDownTime Normal=\"77\"/></DifficultySettings>";
    ZDifficultySettings settings;
    ASSERT_TRUE(settings.LoadDifficultySettings());
    m_pFiles->Source = "<DifficultySettings><HitmanHitpoints Expert=\"123\"/></DifficultySettings>";
    ASSERT_TRUE(settings.LoadDifficultySettings());
    EXPECT_FLOAT_EQ(settings.aSettings[1].fstanddowntime, 77.0f);
    EXPECT_EQ(settings.aSettings[2].ihitmanhitpoints, 123);
}

TEST_F(DifficultySettingsTest, MissingFileCompletesExplicitAttemptAndKeepsDefaults)
{
    ZDifficultySettings settings;
    EXPECT_FALSE(settings.LoadDifficultySettings());
    for (int i = 0; i < 4; ++i)
        ExpectDefaults(settings.GetDifficultySettings(i));
    EXPECT_TRUE(settings.m_bSettingsLoaded);
    EXPECT_EQ(m_pFiles->SizeCalls, 1);
    EXPECT_EQ(m_pFiles->LoadCalls, 0);

    EXPECT_FALSE(settings.LoadDifficultySettings());
    EXPECT_TRUE(settings.m_bSettingsLoaded);
    EXPECT_EQ(m_pFiles->SizeCalls, 2);
    EXPECT_EQ(m_pFiles->LoadCalls, 0);
}

TEST_F(DifficultySettingsTest, EmptyFileDoesNotParseOrRead)
{
    m_pFiles->Source = "";
    ZDifficultySettings settings;
    EXPECT_FALSE(settings.LoadDifficultySettings());
    EXPECT_TRUE(settings.m_bSettingsLoaded);
    EXPECT_EQ(m_pFiles->LoadCalls, 0);
    for (const auto& rank : settings.aSettings)
        ExpectDefaults(rank);
}

TEST_F(DifficultySettingsTest, ShortAndFailedReadsDoNotParseUninitializedBytes)
{
    m_pFiles->Source = "<DifficultySettings><StandDownTime Rookie=\"999\"/></DifficultySettings>";
    ZDifficultySettings settings;
    m_pFiles->ShortRead = true;
    EXPECT_FALSE(settings.LoadDifficultySettings());
    EXPECT_TRUE(settings.m_bSettingsLoaded);
    for (const auto& rank : settings.aSettings)
        ExpectDefaults(rank);
    m_pFiles->ShortRead = false;
    m_pFiles->FailedRead = true;
    EXPECT_FALSE(settings.LoadDifficultySettings());
    for (const auto& rank : settings.aSettings)
        ExpectDefaults(rank);
}

TEST_F(DifficultySettingsTest, ParserErrorsPropagateWithoutCompletingTheLoad)
{
    m_pFiles->Source = "<DifficultySettings broken>";
    ZDifficultySettings settings;
    EXPECT_THROW(settings.LoadDifficultySettings(), std::runtime_error);
    EXPECT_FALSE(settings.m_bSettingsLoaded);
    m_pFiles->Source = "<DifficultySettings><StandDownTime Rookie=\"30\"/></DifficultySettings>";
    ExpectDefaults(settings.GetDifficultySettings(0));
    EXPECT_FALSE(settings.m_bSettingsLoaded);
    EXPECT_EQ(m_pFiles->SizeCalls, 1);
    EXPECT_EQ(m_pFiles->LoadCalls, 1);
    ASSERT_TRUE(settings.LoadDifficultySettings());
    EXPECT_FLOAT_EQ(settings.GetDifficultySettings(0).fstanddowntime, 30.0f);
    EXPECT_EQ(m_pFiles->LoadCalls, 2);
}

TEST_F(DifficultySettingsTest, InvalidRankIsRejectedWithoutFileAccess)
{
    ZDifficultySettings settings;
    EXPECT_THROW(settings.GetDifficultySettings(-1), std::runtime_error);
    EXPECT_THROW(settings.GetDifficultySettings(4), std::runtime_error);
    EXPECT_EQ(m_pFiles->SizeCalls, 0);
    EXPECT_EQ(m_pFiles->LoadCalls, 0);
    EXPECT_FALSE(settings.m_bSettingsLoaded);
}

TEST(DifficultySettings, ReaderUsesExistingSimpleXmlParserDirectly)
{
    ZDifficultySettings settings;
    ZDifficultySettingsXMLReader reader(settings.aSettings);
    char xml[] = "<DifficultySettings><StandDownTime Professional=\"88\"/></DifficultySettings>";
    ASSERT_EQ(reader.XML_Parse(xml, sizeof(xml) - 1, 1), 1);
    EXPECT_FLOAT_EQ(settings.aSettings[3].fstanddowntime, 88.0f);
    EXPECT_FLOAT_EQ(settings.aSettings[0].fstanddowntime, 20.0f);
    EXPECT_FALSE(settings.m_bSettingsLoaded);
}

TEST_F(DifficultyGameDataTest, RealConstructorReplacesPoisonedDifficultyPointerWithoutFileAccess)
{
    EXPECT_TRUE(m_pOwner->DifficultySlotInitialized);
    EXPECT_EQ(Glacier::g_pGameData, &Game());
    ASSERT_NE(Game().m_pMenuElements, nullptr);
    ASSERT_NE(Game().m_pDifficultySettings, nullptr);
    EXPECT_FALSE(Game().m_pDifficultySettings->m_bSettingsLoaded);
    for (int iRank = 0; iRank < 4; ++iRank)
    {
        SCOPED_TRACE(iRank);
        ExpectDefaults(Game().m_pDifficultySettings->aSettings[iRank]);
        Game().m_LevelLinking.m_sProfile.m_iDifficulty = iRank;
        ExpectDefaults(Game().GetDifficultySettings());
    }
    EXPECT_FALSE(Game().m_pDifficultySettings->m_bSettingsLoaded);
    EXPECT_EQ(m_pFiles->SizeCalls, 0);
    EXPECT_EQ(m_pFiles->LoadCalls, 0);
}

TEST_F(DifficultyGameDataTest, VirtualLevelChangeLoadsAndReloadsExistingSettings)
{
    DifficultyOnlyLevelChange lifecycle(Game());
    m_pFiles->Source =
        "<DifficultySettings>"
        "<StandDownTime Rookie=\"11\" Normal=\"22\" Expert=\"33\" Professional=\"44\"/>"
        "</DifficultySettings>";
    auto* settings = Game().m_pDifficultySettings;
    Game().m_LevelLinking.m_sProfile.m_iDifficulty = 2;
    Glacier::ZGameData& runtime = Game();
    runtime.OnLevelChangeBegin();
    EXPECT_EQ(Game().m_pDifficultySettings, settings);
    EXPECT_TRUE(settings->m_bSettingsLoaded);
    EXPECT_FLOAT_EQ(Game().GetDifficultySettings().fstanddowntime, 33.0f);
    EXPECT_EQ(m_pFiles->SizeCalls, 1);
    EXPECT_EQ(m_pFiles->LoadCalls, 1);

    m_pFiles->Source = "<DifficultySettings><StandDownTime Expert=\"88.25\"/></DifficultySettings>";
    runtime.OnLevelChangeBegin();
    EXPECT_EQ(Game().m_pDifficultySettings, settings);
    EXPECT_TRUE(settings->m_bSettingsLoaded);
    EXPECT_FLOAT_EQ(Game().GetDifficultySettings().fstanddowntime, 88.25f);
    EXPECT_FLOAT_EQ(settings->aSettings[0].fstanddowntime, 11.0f);
    EXPECT_FLOAT_EQ(settings->aSettings[1].fstanddowntime, 22.0f);
    EXPECT_FLOAT_EQ(settings->aSettings[3].fstanddowntime, 44.0f);
    EXPECT_EQ(m_pFiles->SizeCalls, 2);
    EXPECT_EQ(m_pFiles->LoadCalls, 2);
}

TEST_F(DifficultyGameDataTest, GameAccessorUsesCurrentProfileRankAndReturnsIndependentCopy)
{
    DifficultyOnlyLevelChange lifecycle(Game());
    m_pFiles->Source =
        "<DifficultySettings>"
        "<StandDownTime Rookie=\"11\" Normal=\"22\" Expert=\"33\" Professional=\"44\"/>"
        "<HitmanHitpoints Rookie=\"101\" Normal=\"102\" Expert=\"103\" Professional=\"104\"/>"
        "<AutoAim Rookie=\"true\" Normal=\"false\" Expert=\"true\" Professional=\"false\"/>"
        "</DifficultySettings>";
    Glacier::ZGameData& runtime = Game();
    runtime.OnLevelChangeBegin();
    for (int iRank = 0; iRank < 4; ++iRank)
    {
        SCOPED_TRACE(iRank);
        Game().m_LevelLinking.m_sProfile.m_iDifficulty = iRank;
        EXPECT_EQ(Game().GetDifficulty(), static_cast<EDifficulty>(iRank));
        auto selected = Game().GetDifficultySettings();
        EXPECT_FLOAT_EQ(selected.fstanddowntime, 11.0f * (iRank + 1));
        EXPECT_EQ(selected.ihitmanhitpoints, 101 + iRank);
        EXPECT_EQ(selected.bautoaim, iRank % 2 == 0);
        selected.fstanddowntime = -100.0f;
        selected.ihitmanhitpoints = -100;
        selected.bautoaim = !selected.bautoaim;
        selected.fcleanupprice = -100.0f;
        const auto again = Game().GetDifficultySettings();
        EXPECT_FLOAT_EQ(again.fstanddowntime, 11.0f * (iRank + 1));
        EXPECT_EQ(again.ihitmanhitpoints, 101 + iRank);
        EXPECT_EQ(again.bautoaim, iRank % 2 == 0);
        EXPECT_FLOAT_EQ(again.fcleanupprice, 0.0f);
        const auto& stored = Game().m_pDifficultySettings->aSettings[iRank];
        EXPECT_FLOAT_EQ(stored.fstanddowntime, again.fstanddowntime);
        EXPECT_EQ(stored.ihitmanhitpoints, again.ihitmanhitpoints);
        EXPECT_EQ(stored.bautoaim, again.bautoaim);
        EXPECT_FLOAT_EQ(stored.fcleanupprice, 0.0f);
    }
    EXPECT_EQ(m_pFiles->SizeCalls, 1);
    EXPECT_EQ(m_pFiles->LoadCalls, 1);
}

// These defaults are a safety adaptation, not initialization performed by the
// native PC constructor. Hideout intentionally skips the base PostInit2 setup.
TEST_P(DifficultyHideoutPostFilterTest, FactoryConstructorInitializesPostFilterOnPoisonedArena)
{
    auto* level = CreateAudioLevelControl(GetParam());
    ASSERT_NE(level, nullptr);
    EXPECT_EQ(Game().m_LevelControl, level);
    EXPECT_EQ(level->m_pPFCollection, nullptr);
    EXPECT_EQ(level->m_pPF, nullptr);
    EXPECT_EQ(level->m_pPFSet, nullptr);
    EXPECT_EQ(level->m_fPFBlend, 0.0f);
    EXPECT_EQ(level->m_PFFadeDir, 0);
}

TEST_P(DifficultyHideoutPostFilterTest, HideoutPostInit2AndRepeatedIdleUpdatesNeedNoPostFilterServices)
{
    auto* level = CreateAudioLevelControl(GetParam());
    ASSERT_NE(level, nullptr);
    // Fail on an old constructor before an update can dereference poisoned RAM.
    ASSERT_NO_FATAL_FAILURE(AssertInventoryPostFilterIdle(*level));
    ASSERT_EQ(Game().m_OSD, nullptr);
    ASSERT_EQ(Game().m_pEventCamera, nullptr);
    ASSERT_EQ(Game().m_Hitman3, nullptr);

    Glacier::ZEventBase& runtime = *level;
    const auto status = runtime.m_Status;
    runtime.PostInit2();
    ASSERT_NO_FATAL_FAILURE(AssertInventoryPostFilterIdle(*level));
    EXPECT_EQ(runtime.m_Status, status);

    // Cross both fade endpoints several times without OSD, PF bindings or
    // mission services: idle must neither fade nor enter MissionCompleted2.
    const float deltas[] = {0.125f, 0.5f, 2.0f, 0.25f, 4.0f};
    for (float delta : deltas)
    {
        SCOPED_TRACE(delta);
        SysInterface().DeltaFrameTime = delta;
        level->UpdateInventoryPostFilter();
        ASSERT_NO_FATAL_FAILURE(AssertInventoryPostFilterIdle(*level));
        EXPECT_EQ(Game().m_OSD, nullptr);
        EXPECT_EQ(Game().m_pEventCamera, nullptr);
        EXPECT_EQ(Game().m_LevelControl, level);
        EXPECT_EQ(runtime.m_Status, status);
    }
    EXPECT_EQ(m_pSound->Registrations, 0);
    EXPECT_EQ(m_pFiles->SizeCalls, 0);
    EXPECT_EQ(m_pFiles->LoadCalls, 0);
}

TEST_P(DifficultyHideoutPostFilterTest, ExplicitPostFilterFadeSurvivesHideoutPostInit2AndUpdates)
{
    auto* level = CreateAudioLevelControl(GetParam());
    ASSERT_NE(level, nullptr);
    ASSERT_NO_FATAL_FAILURE(AssertInventoryPostFilterIdle(*level));

    // A real event with no camera target exercises the actual blend setter
    // without renderer resources. Its stack lifetime releases its event REF.
    Glacier::ZPostFilterSetEvent filter;
    filter.SetfPriorityBlend(0.875f);
    level->m_pPFSet = &filter;
    level->m_fPFBlend = 0.875f;
    level->m_PFFadeDir = 1;
    Glacier::ZEventBase& runtime = *level;
    runtime.PostInit2();
    ASSERT_EQ(level->m_pPFSet, &filter);
    ASSERT_FLOAT_EQ(level->m_fPFBlend, 0.875f);
    ASSERT_EQ(level->m_PFFadeDir, 1);

    // Stay above zero: completing this fade legitimately requires an OSD.
    SysInterface().DeltaFrameTime = 0.125f;
    const float blends[] = {0.75f, 0.625f, 0.5f};
    for (float blend : blends)
    {
        SCOPED_TRACE(blend);
        level->UpdateInventoryPostFilter();
        EXPECT_EQ(level->m_pPFCollection, nullptr);
        EXPECT_EQ(level->m_pPF, nullptr);
        EXPECT_EQ(level->m_pPFSet, &filter);
        EXPECT_FLOAT_EQ(level->m_fPFBlend, blend);
        EXPECT_EQ(level->m_PFFadeDir, 1);
        EXPECT_FLOAT_EQ(filter.m_PostFilterInfo.m_fValue, blend);
        EXPECT_FLOAT_EQ(filter.m_PostFilterInfo.m_fBuf1Blend, 1.0f);
        EXPECT_FLOAT_EQ(filter.m_PostFilterInfo.m_fBuf2Blend, 1.0f);
        EXPECT_FLOAT_EQ(filter.m_PostFilterInfo.m_fLastBlend, 1.0f);
        EXPECT_FLOAT_EQ(filter.m_PostFilterInfo.m_fFinishBlend, 1.0f);
        EXPECT_FLOAT_EQ(filter.m_PostFilterInfo.m_fDepthBlend, 1.0f);
        EXPECT_FLOAT_EQ(filter.m_PostFilterInfo.m_fColorOffsetsBlend, 1.0f);
        EXPECT_FLOAT_EQ(filter.m_PostFilterInfo.m_fNoiseBlend, 1.0f);
        EXPECT_FLOAT_EQ(filter.m_PostFilterInfo.m_fBloomBlend, 1.0f);
    }
    level->m_pPFSet = nullptr;
    filter.End();
}

INSTANTIATE_TEST_SUITE_P(PoisonedArena, DifficultyHideoutPostFilterTest,
    testing::Values(0xA5, 0x45));

TEST_F(DifficultyGameDataTest, FactoryLevelControlInit2RegistersDefaultThenLoadedRankAudioRanges)
{
    DifficultyOnlyLevelChange lifecycle(Game());
    auto* level = CreateAudioLevelControl();
    ASSERT_NE(level, nullptr);
    EXPECT_EQ(Game().m_LevelControl, level);
    Glacier::ZEventBase& runtime = *level;
    EXPECT_STREQ(runtime.EventName(), "LevelControlHideout");

    // The live-crash path is valid even before the first explicit level load.
    runtime.Init2();
    ASSERT_NE(m_pSound->Events, nullptr);
    ASSERT_NE(m_pSound->NoiseLevels, nullptr);
    auto* events = m_pSound->Events;
    auto* noise = m_pSound->NoiseLevels;
    EXPECT_EQ(m_pSound->Registrations, 1);
    EXPECT_STREQ(events[1].m_pszEventName, "Shot");
    EXPECT_STREQ(events[4].m_pszEventName, "Pain");
    EXPECT_STREQ(events[5].m_pszEventName, "Die");
    EXPECT_STREQ(events[8].m_pszEventName, "FootStep");
    EXPECT_FLOAT_EQ(events[1].fAudiableDistance, 20.0f);
    EXPECT_FLOAT_EQ(events[4].fAudiableDistance, 7.0f);
    EXPECT_FLOAT_EQ(events[5].fAudiableDistance, 7.0f);
    EXPECT_FLOAT_EQ(events[8].fAudiableDistance, 2.0f);
    const float noiseMultipliers[] = {2.0f, 1.5f, 1.0f, 0.61f, 0.2f, 0.0f};
    for (int i = 0; i < 6; ++i)
    {
        EXPECT_EQ(noise[i].lNoiseLevel, i);
        EXPECT_FLOAT_EQ(noise[i].fMultiplier, noiseMultipliers[i]);
    }
    EXPECT_TRUE(level->m_rHitmanChangeClothesSubscribers.Exists(m_pGeom->GetRef()));
    EXPECT_EQ(level->m_rHitmanChangeClothesSubscribers.Count(), 1u);
    EXPECT_FALSE(Game().m_pDifficultySettings->m_bSettingsLoaded);
    EXPECT_EQ(m_pFiles->SizeCalls, 0);
    EXPECT_EQ(m_pFiles->LoadCalls, 0);

    m_pFiles->Source =
        "<DifficultySettings>"
        "<ShotHearingRange Rookie=\"11\" Normal=\"22\" Expert=\"33\" Professional=\"44\"/>"
        "<ScreamHearingRange Rookie=\"1.25\" Normal=\"2.5\" Expert=\"3.75\" Professional=\"5\"/>"
        "<CheckFootstepsBehindRange Rookie=\"0.25\" Normal=\"0.5\" Expert=\"0.75\" Professional=\"1\"/>"
        "</DifficultySettings>";
    Glacier::ZGameData& gameRuntime = Game();
    gameRuntime.OnLevelChangeBegin();
    for (int iRank = 0; iRank < 4; ++iRank)
    {
        SCOPED_TRACE(iRank);
        Game().m_LevelLinking.m_sProfile.m_iDifficulty = iRank;
        runtime.Init2();
        EXPECT_EQ(m_pSound->Events, events);
        EXPECT_EQ(m_pSound->NoiseLevels, noise);
        EXPECT_FLOAT_EQ(events[1].fAudiableDistance, 11.0f * (iRank + 1));
        EXPECT_FLOAT_EQ(events[4].fAudiableDistance, 1.25f * (iRank + 1));
        EXPECT_FLOAT_EQ(events[5].fAudiableDistance, 1.25f * (iRank + 1));
        EXPECT_FLOAT_EQ(events[8].fAudiableDistance, 0.25f * (iRank + 1));
    }
    EXPECT_EQ(m_pFiles->SizeCalls, 1);
    EXPECT_EQ(m_pFiles->LoadCalls, 1);

    m_pFiles->Source = "<DifficultySettings><ShotHearingRange Professional=\"99\"/></DifficultySettings>";
    gameRuntime.OnLevelChangeBegin();
    runtime.Init2();
    EXPECT_FLOAT_EQ(events[1].fAudiableDistance, 99.0f);
    EXPECT_FLOAT_EQ(events[4].fAudiableDistance, 5.0f);
    EXPECT_FLOAT_EQ(events[5].fAudiableDistance, 5.0f);
    EXPECT_FLOAT_EQ(events[8].fAudiableDistance, 1.0f);
    EXPECT_EQ(m_pSound->Registrations, 6);
    EXPECT_EQ(level->m_rHitmanChangeClothesSubscribers.Count(), 1u);
    EXPECT_EQ(m_pFiles->SizeCalls, 2);
    EXPECT_EQ(m_pFiles->LoadCalls, 2);
}
