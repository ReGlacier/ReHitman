#include <BloodMoney/Game/UI/ZHM3InventoryMenu.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/PC/ZHM3SaveBase.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <type_traits>
#include <limits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;
    using Type = EHM3ItemType;

    static_assert(sizeof(ZHM3InventoryMenu) == 0x1FF8);
    static_assert(sizeof(ZHM3InventoryMenu::SInventoryEntry) == 0x24);
    static_assert(std::is_base_of_v<ZNavigator, ZHM3InventoryMenu>);

    template <typename Base>
    class InventorySelectionItem : public Base
    {
    public:
        using Base::Base;
        ZItemTemplate* GetItemTemplate() override { return Template; }
        ZItemTemplate* Template = nullptr;
    };

    class ScopedInventoryConfigDefaults
    {
    public:
        ScopedInventoryConfigDefaults() : Previous(CConfiguration::m_bInitConfig)
        {
            CConfiguration::m_bInitConfig = false;
        }
        ~ScopedInventoryConfigDefaults() { CConfiguration::m_bInitConfig = Previous; }
        ScopedInventoryConfigDefaults(const ScopedInventoryConfigDefaults&) = delete;
        ScopedInventoryConfigDefaults& operator=(const ScopedInventoryConfigDefaults&) = delete;

    private:
        bool Previous;
    };

    // ZSavePC borrows the profile before the game constructor returns. Construct
    // a real game on zeroed backing storage, as in the other native UI fixtures.
    class InventorySelectionGame
    {
    public:
        InventorySelectionGame() : Storage{} { znew_placement(&Data); }
        ~InventorySelectionGame()
        {
            auto* menu = static_cast<ZHM3MenuElements*>(Data.m_pMenuElements);
            if (menu)
            {
                // The current factory destructors do not own these allocations.
                if (menu->m_pHM3MenuFactory)
                {
                    auto*& stats = menu->m_pHM3MenuFactory->m_pOnlineLevelStats;
                    ZUniMemory::Delete(static_cast<ZOnlineLevelStats*>(stats));
                    stats = nullptr;
                }
                for (int index = 0; index < menu->m_iNumOfMenuFactories; ++index)
                {
                    auto*& factory = menu->m_apMenuFactory[index];
                    if (factory != menu->m_pStandardFactory && factory != menu->m_pHM3MenuFactory)
                    {
                        ZUniMemory::Delete(static_cast<ZOnlineElements*>(factory));
                        factory = nullptr;
                    }
                }
            }
            Data.~ZHM3GameData();
        }
        union
        {
            uint8_t Storage[sizeof(ZHM3GameData)];
            ZHM3GameData Data;
        };
    };

    class InventorySelectionTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousGame = g_pGameData;
            PreviousKeepSave = ZHM3SaveBase::s_bKeepSave;
            PreviousLoadingSaveGame = ZHM3SaveBase::s_bLoadingSaveGame;
            PreviousNumOfSaves = ZHM3SaveBase::s_iNumOfSaves;
            for (int index = 0; index < 3; ++index)
                PreviousSaveInfo[index] = ZHM3SaveBase::s_aGameInfo[index];
            EngineFixture::SetUp();
            EngineReady = true;
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 32, 32768, 4096, 0x10000);
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                ScopedInventoryConfigDefaults defaults;
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            // ZHM3GameData constructs options, whose ctor reads this configuration.
            SysInterface().m_pConfiguration = Configuration;
            GameOwner = ZUniMemory::New<InventorySelectionGame>();
            Game = &GameOwner->Data;
            Menu = ZUniMemory::New<ZHM3InventoryMenu>();
            for (auto& type : Menu->m_aLastCycleItemTypes) type = Type::eHM3NoType;
        }

        void TearDown() override
        {
            ZUniMemory::Delete(Menu);
            Menu = nullptr;
            for (int index = GeomCount - 1; index >= 0; --index)
            {
                auto* geom = Geoms[index];
                auto* base = geom->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            GeomCount = 0;
            ZUniMemory::Delete(GameOwner);
            GameOwner = nullptr;
            Game = nullptr;
            g_pGameData = PreviousGame;
            ZHM3SaveBase::s_bKeepSave = PreviousKeepSave;
            ZHM3SaveBase::s_bLoadingSaveGame = PreviousLoadingSaveGame;
            ZHM3SaveBase::s_iNumOfSaves = PreviousNumOfSaves;
            for (int index = 0; index < 3; ++index)
                ZHM3SaveBase::s_aGameInfo[index] = PreviousSaveInfo[index];
            // Options borrow the configuration and must be destroyed before it.
            if (EngineReady) SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            Configuration = nullptr;
            EngineFixture::TearDown();
            EngineReady = false;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
        }

        template <typename T>
        T* Make(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
            }
            Geoms[GeomCount++] = geom;
            return geom;
        }

        ZItem* MakeTool(Type type)
        {
            const char* name = ZHM3ItemTool::GetHM3ItemName(type);
            auto* itemTemplate = Make<ZHM3ItemTemplate>(name);
            auto* item = Make<InventorySelectionItem<ZHM3Item>>(name);
            item->Template = itemTemplate;
            return item;
        }

        ZItem* MakeWeapon(Type type)
        {
            const char* name = ZHM3ItemTool::GetHM3ItemName(type);
            auto* itemTemplate = Make<ZHM3ItemTemplateWeapon>(name);
            auto* item = Make<InventorySelectionItem<ZHM3ItemWeapon>>(name);
            item->Template = itemTemplate;
            return item;
        }

        bool EngineReady = false;
        InventorySelectionGame* GameOwner = nullptr;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        bool PreviousKeepSave = false;
        bool PreviousLoadingSaveGame = false;
        int PreviousNumOfSaves = 0;
        SGameInfo PreviousSaveInfo[3]{};
        ZHM3InventoryMenu* Menu = nullptr;
        ZHM3GameData* Game = nullptr;
        ZGameData* PreviousGame = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        ZGEOM* Geoms[32]{};
        int GeomCount = 0;
    };
}

TEST(ZHM3InventoryMenu, CycleClassificationMatchesEveryNativeItemId)
{
    for (int type = 0; type <= 320; ++type)
    {
        int expected = 7;
        if ((type >= 10 && type <= 20) || type == 2 || type == 3 || type == 186) expected = 1;
        if ((type >= 32 && type <= 36) || type == 5) expected = 2;
        if ((type >= 21 && type <= 27) || type == 6 || type == 7) expected = 3;
        if ((type >= 28 && type <= 31) || type == 4) expected = 4;
        if ((type >= 37 && type <= 60) || type == 187 || type == 188 ||
            (type >= 199 && type <= 202) || type == 235 || type == 285 ||
            (type >= 312 && type <= 319)) expected = 0;
        if (type == 266 || type == 281 || type == 282) expected = 5;
        if (type == 300) expected = 6;
        EXPECT_EQ(ZHM3InventoryMenu::GetCycleCategory(static_cast<Type>(type)), expected) << type;
    }
    EXPECT_EQ(ZHM3InventoryMenu::GetCycleCategory(static_cast<Type>(-1)), 7);
    EXPECT_EQ(ZHM3InventoryMenu::GetCycleCategory(static_cast<Type>(321)), 7);
}

TEST_F(InventorySelectionTest, NamedStateDefaultsMatchNativeConstructorStores)
{
    EXPECT_FALSE(Menu->m_bCloseRequested);
    EXPECT_EQ(Menu->GetLastItemType(), Type::eHM3CC_FiberWire_01);
    EXPECT_EQ(Menu->m_InventoryEntries.Count(), 0u);
    EXPECT_FLOAT_EQ(Menu->m_fWeaponPriority, 1000.0f);
    EXPECT_FLOAT_EQ(Menu->m_fToolPriority, 0.0f);
}

TEST_F(InventorySelectionTest, MissingAndEmptyInventoryClearScratchCount)
{
    Menu->m_nCycleItems = 12;
    EXPECT_EQ(Menu->GetNextItemInCategory(1, nullptr), Type::eHM3NoType);
    EXPECT_EQ(Menu->m_nCycleItems, 0);
    REFTAB inventory(4, 0);
    EXPECT_EQ(Menu->GetNextItemInCategory(1, &inventory), Type::eHM3NoType);
}

TEST_F(InventorySelectionTest, CategoryCollectionSkipsNullReferencesTemplatesAndOtherCategories)
{
    REFTAB inventory(4, 0);
    inventory.Add(0);
    inventory.Add(Make<ZHM3ItemTemplate>("CC_FiberWire_01")->GetRef());
    inventory.Add(MakeTool(Type::eHM3ItemCoin)->GetRef());
    EXPECT_EQ(Menu->GetNextItemInCategory(1, &inventory), Type::eHM3NoType);
    EXPECT_EQ(Menu->m_nCycleItems, 0);
}

TEST_F(InventorySelectionTest, CategorySelectionStartsAtFirstAdvancesAndWraps)
{
    auto* first = MakeWeapon(Type::eHM3Gun_Browning_01);
    auto* second = MakeWeapon(Type::eHM3Gun_DesertEagle_01);
    REFTAB inventory(4, 0);
    inventory.Add(first->GetRef());
    inventory.Add(second->GetRef());
    EXPECT_EQ(Menu->GetNextItemInCategory(1, &inventory), Type::eHM3Gun_Browning_01);
    EXPECT_EQ(Menu->m_nCycleItems, 2);
    Menu->m_aLastCycleItemTypes[1] = Type::eHM3Gun_Browning_01;
    EXPECT_EQ(Menu->GetNextItemInCategory(1, &inventory), Type::eHM3Gun_DesertEagle_01);
    Menu->m_aLastCycleItemTypes[1] = Type::eHM3Gun_DesertEagle_01;
    EXPECT_EQ(Menu->GetNextItemInCategory(1, &inventory), Type::eHM3Gun_Browning_01);
}

TEST_F(InventorySelectionTest, CategorySelectionPreservesDuplicatesAndDoesNotWriteHistory)
{
    auto* first = MakeWeapon(Type::eHM3Gun_Browning_01);
    auto* duplicate = MakeWeapon(Type::eHM3Gun_Browning_01);
    auto* third = MakeWeapon(Type::eHM3Gun_DesertEagle_01);
    REFTAB inventory(4, 0);
    inventory.Add(first->GetRef());
    inventory.Add(duplicate->GetRef());
    inventory.Add(third->GetRef());
    Menu->m_aLastCycleItemTypes[1] = Type::eHM3Gun_Browning_01;
    EXPECT_EQ(Menu->GetNextItemInCategory(1, &inventory), Type::eHM3Gun_Browning_01);
    EXPECT_EQ(Menu->m_nCycleItems, 3);
    EXPECT_EQ(Menu->m_aLastCycleItemTypes[1], Type::eHM3Gun_Browning_01);
}

TEST_F(InventorySelectionTest, CollectingAnotherCategoryReplacesScratchList)
{
    REFTAB inventory(4, 0);
    inventory.Add(MakeWeapon(Type::eHM3Gun_Browning_01)->GetRef());
    inventory.Add(MakeTool(Type::eHM3ItemCoin)->GetRef());
    EXPECT_EQ(Menu->GetNextItemInCategory(1, &inventory), Type::eHM3Gun_Browning_01);
    EXPECT_EQ(Menu->GetNextItemInCategory(6, &inventory), Type::eHM3ItemCoin);
    EXPECT_EQ(Menu->m_nCycleItems, 1);
    EXPECT_EQ(Menu->m_aCycleItemTypes[0], Type::eHM3ItemCoin);
}

TEST_F(InventorySelectionTest, AutomaticToolPriorityIncreasesAndSortsDescending)
{
    auto* first = MakeTool(Type::eHM3ItemCoin);
    auto* second = MakeTool(Type::eHM3Binoculars);
    Menu->AddInventoryItem(first, -1.0f);
    Menu->AddInventoryItem(second, -1.0f);
    ASSERT_EQ(Menu->m_InventoryEntries.Count(), 2u);
    EXPECT_EQ(Menu->m_InventoryEntries.Get(0)->m_pItem, second);
    EXPECT_EQ(Menu->m_InventoryEntries.Get(1)->m_pItem, first);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.GetSortValue(0), 1.0f);
    EXPECT_FLOAT_EQ(Menu->m_fToolPriority, 2.0f);
    EXPECT_FLOAT_EQ(Menu->m_fWeaponPriority, 1000.0f);
}

TEST_F(InventorySelectionTest, AutomaticWeaponPriorityDecreasesAndKeepsFirstWeaponFirst)
{
    auto* first = MakeWeapon(Type::eHM3Gun_Browning_01);
    auto* second = MakeWeapon(Type::eHM3Gun_DesertEagle_01);
    Menu->AddInventoryItem(first, -1.0f);
    Menu->AddInventoryItem(second, -1.0f);
    ASSERT_EQ(Menu->m_InventoryEntries.Count(), 2u);
    EXPECT_EQ(Menu->m_InventoryEntries.Get(0)->m_pItem, first);
    EXPECT_EQ(Menu->m_InventoryEntries.Get(1)->m_pItem, second);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.GetSortValue(0), 1000.0f);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.GetSortValue(1), 999.0f);
    EXPECT_FLOAT_EQ(Menu->m_fWeaponPriority, 998.0f);
    EXPECT_FLOAT_EQ(Menu->m_fToolPriority, 0.0f);
}

TEST_F(InventorySelectionTest, ExplicitPriorityPreservesCountersAndEqualKeysAreStable)
{
    auto* first = MakeTool(Type::eHM3ItemCoin);
    auto* second = MakeWeapon(Type::eHM3Gun_Browning_01);
    Menu->AddInventoryItem(first, 5.0f);
    Menu->AddInventoryItem(second, 5.0f);
    ASSERT_EQ(Menu->m_InventoryEntries.Count(), 2u);
    EXPECT_EQ(Menu->m_InventoryEntries.Get(0)->m_pItem, first);
    EXPECT_EQ(Menu->m_InventoryEntries.Get(1)->m_pItem, second);
    EXPECT_FLOAT_EQ(Menu->m_fWeaponPriority, 1000.0f);
    EXPECT_FLOAT_EQ(Menu->m_fToolPriority, 0.0f);
}

TEST_F(InventorySelectionTest, BinocularEntryUsesFourButOtherEquipmentUsesZero)
{
    Menu->AddInventoryItem(MakeTool(Type::eHM3Binoculars), 10.0f);
    Menu->AddInventoryItem(MakeTool(Type::eHM3EquipBinocularsNV01), 5.0f);
    ASSERT_EQ(Menu->m_InventoryEntries.Count(), 2u);
    EXPECT_EQ(Menu->m_InventoryEntries.Get(0)->m_iEntryType, 4);
    EXPECT_EQ(Menu->m_InventoryEntries.Get(0)->m_eItemType, Type::eHM3Binoculars);
    EXPECT_EQ(Menu->m_InventoryEntries.Get(1)->m_iEntryType, 0);
}

TEST_F(InventorySelectionTest, PriorityBelowSentinelAlsoUsesAutomaticCounter)
{
    Menu->m_fToolPriority = 12.0f;
    Menu->AddInventoryItem(MakeTool(Type::eHM3ItemCoin), -2.0f);
    ASSERT_EQ(Menu->m_InventoryEntries.Count(), 1u);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.GetSortValue(0), 12.0f);
    EXPECT_FLOAT_EQ(Menu->m_fToolPriority, 13.0f);
}

TEST_F(InventorySelectionTest, UnorderedPriorityUsesNativeAutomaticBranches)
{
    const float priority = std::numeric_limits<float>::quiet_NaN();
    Menu->AddInventoryItem(MakeTool(Type::eHM3ItemCoin), priority);
    Menu->AddInventoryItem(MakeWeapon(Type::eHM3Gun_Browning_01), priority);
    ASSERT_EQ(Menu->m_InventoryEntries.Count(), 2u);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.GetSortValue(0), 1000.0f);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.GetSortValue(1), 0.0f);
    EXPECT_FLOAT_EQ(Menu->m_fToolPriority, 1.0f);
    EXPECT_FLOAT_EQ(Menu->m_fWeaponPriority, 999.0f);
}

TEST_F(InventorySelectionTest, UnsupportedItemDoesNotChangeEntriesOrPriorities)
{
    Menu->AddInventoryItem(Make<ZItem>("plain item"), -1.0f);
    EXPECT_EQ(Menu->m_InventoryEntries.Count(), 0u);
    EXPECT_FLOAT_EQ(Menu->m_fWeaponPriority, 1000.0f);
    EXPECT_FLOAT_EQ(Menu->m_fToolPriority, 0.0f);
}
