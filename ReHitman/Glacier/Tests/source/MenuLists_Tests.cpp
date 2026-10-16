#include <Tests/EngineFixture.h>

#include <BloodMoney/Game/UI/Elements/ZButtonConfigurationList.h>
#include <BloodMoney/Game/UI/Elements/ZLoadGameList.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/Elements/ZSaveGameList.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZHM3Options.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/PC/ZSavePC.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Audio/IAudioUserOptions.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Com/CCOMFormat.h>
#include <Glacier/Com/CCOMTypeCast.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/Frame/ZCUSTOMFRAME.h>
#include <Glacier/GUI/ZSlider.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGUIList.h>
#include <Glacier/GUI/XMLInterface/Elements/ZOption.h>
#include <Glacier/GUI/ZWINOBJ.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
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
            GameData().m_pMoneySystem = &m_Money;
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

        Hitman::ZMoneySystem m_Money{};

    private:
        ZeroInitializedGameData* m_Data{};
        Glacier::CConfiguration* m_Configuration{};
        Glacier::ZGameData* m_PreviousGameData{};
        bool m_PreviousLoading{};
        bool m_PreviousKeepSave{};
        int m_PreviousNumOfSaves{};
        Hitman::SGameInfo m_PreviousGameInfo[3];
    };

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
    Hitman::ZLevelLinking linking;
    std::strcpy(linking.m_sProfile.m_szName, "Previous profile");
    linking.m_sProfile.m_iDifficulty = 3;
    linking.WriteGlobals();
    linking.Initialize();
    EXPECT_FALSE(linking.IsProfileValid());
    EXPECT_EQ(linking.m_sProfile.m_iDifficulty, 0);
    EXPECT_EQ(linking.GetCurrentLevelNum(), -1);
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
    m_Money.m_sPrices.iInnocentDamageControl = 11;
    m_Money.m_sPrices.iPoliceDamageControl = 13;
    m_Money.m_sPrices.iRetrieveWeapons = 17;
    m_Money.m_sPrices.iReplacementSuit = 19;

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
    m_Money.m_sPrices.iReplacementSuit = 12345;
    ExpectCell(list, 3, 0, "SUIT RETRIEVAL NOT NECESSARY");
    ExpectCell(list, 3, 1, "0");
}

TEST_F(MenuListRegressionTest, OnlineClampsCivilianAndPoliceCountsAsUnsigned)
{
    Hitman::ZOnlineLevelStats list;
    struct Case { uint32_t input; int expected; };
    const Case cases[] = {{0, 0}, {19, 19}, {20, 20}, {21, 20}, {0x80000000u, 20}, {0xFFFFFFFFu, 20}};
    m_Money.m_sPrices.iInnocentDamageControl = 2;
    m_Money.m_sPrices.iPoliceDamageControl = 3;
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
    m_Money.m_sPrices.iInnocentDamageControl = 0x40000001;
    m_Money.m_sPrices.iPoliceDamageControl = 0x08000000;
    m_Money.m_sPrices.iRetrieveWeapons = 2;
    ExpectCell(list, 0, 1, "20");
    ExpectCell(list, 1, 1, "-1610612736");
    ExpectCell(list, 2, 0, "-1 CUSTOM WEAPONS");
    ExpectCell(list, 2, 1, "-2");

    Stats().m_iCustomWeapons = 0x80000000u;
    ExpectCell(list, 2, 1, "0");
    Stats().m_iCustomWeapons = 27;
    m_Money.m_sPrices.iRetrieveWeapons = -3;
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
    m_Money.m_sPrices.iInnocentDamageControl = 10;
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
