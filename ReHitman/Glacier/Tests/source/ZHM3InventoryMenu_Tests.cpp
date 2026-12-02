#include <BloodMoney/Game/UI/ZHM3InventoryMenu.h>
#include <BloodMoney/Game/UI/ZGUITool.h>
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
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Prim/EPrimType.h>
#include <Glacier/Render/Prim/SPrimDrawSetup.h>
#include <Glacier/Render/Prim/SPrimHeaderStrip.h>
#include <Glacier/Render/Prim/SPrimObjectHeader.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <type_traits>
#include <limits>
#include <initializer_list>
#include <stdexcept>

namespace
{
    using namespace Glacier;
    using namespace Hitman;
    using Type = EHM3ItemType;
    constexpr float CircleAngle = 6.2831855f;
    constexpr float QuarterCircleAngle = CircleAngle / 4.0f;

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
            if (Game) Game->SetAudioOSDInterface(nullptr);
            ZUniMemory::Delete(WindowAudio);
            WindowAudio = nullptr;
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

        void PrepareWindowEntries(uint32_t count = 4)
        {
            // Native turns borrow the OSD sound owner even with no sound DLL.
            if (!WindowAudio)
            {
                WindowAudio = ZUniMemory::New<ZSDOwner>();
                Game->SetAudioOSDInterface(WindowAudio);
            }
            // Exercise window state without Setup's renderer/resource dependencies.
            Menu->m_pItemViewCamera = nullptr;
            Menu->m_pItemViewGroup = nullptr;
            Menu->m_bInventoryActive = true;
            Menu->m_bSpinning = false;
            Menu->m_iPendingTurns = 0;
            Menu->m_lFocusedInventoryEntry = 0;
            Menu->m_lRotatingInventoryEntry = 0;
            Menu->m_fOpenTime = 0.0f;
            Menu->m_fSpinTime = 1.0f;
            Menu->m_fItemRotationTime = 0.0f;
            Menu->m_fCircleRadius = 100.0f;
            SysInterface().m_fActualTime.secs = 1024;
            SysInterface().m_lResolution[1] = 448;
            Menu->m_InventoryEntries.Clear();
            for (uint32_t index = 0; index < count; ++index)
            {
                ZHM3InventoryMenu::SInventoryEntry entry{};
                entry.m_eItemType = Type::eHM3ItemCoin;
                entry.m_fAngle = CircleAngle * index / count;
                entry.m_fTargetAngle = entry.m_fAngle;
                Menu->m_InventoryEntries.Add(&entry, 0.0f);
            }
        }

        bool EngineReady = false;
        InventorySelectionGame* GameOwner = nullptr;
        CConfiguration* Configuration = nullptr;
        ZSDOwner* WindowAudio = nullptr;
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

    class InventoryInfoTextGroup final : public ZWINGROUP
    {
    public:
        using ZWINGROUP::ZWINGROUP;

        void SetText(const char* text) override
        {
            Text = text;
            ++TextCalls;
        }

        void SetPos(const ZVector3& position) override
        {
            BaseGeom()->m_vPos = position;
            ++PositionCalls;
        }

        zstring Text;
        int TextCalls = 0;
        int PositionCalls = 0;
    };

    using InventoryLocaleBytes = stlp::vector<uint8_t>;

    struct InventoryLocaleEntry
    {
        const char* Name;
        uint8_t Flags;
        InventoryLocaleBytes Payload;
    };

    InventoryLocaleBytes InventoryLocaleString(const char* text)
    {
        InventoryLocaleBytes bytes;
        while (*text) bytes.push_back(static_cast<uint8_t>(*text++));
        bytes.push_back(0);
        return bytes;
    }

    // Native packed locale tables: sorted entries, relative offsets, then
    // name/flags/payload records. This exercises real HasResource/text lookup.
    InventoryLocaleBytes InventoryLocaleTable(std::initializer_list<InventoryLocaleEntry> entries)
    {
        const auto headerSize = 4 * entries.size() - 3;
        InventoryLocaleBytes bytes(headerSize, uint8_t{0});
        bytes[0] = static_cast<uint8_t>(entries.size());
        size_t index = 0;
        for (const auto& entry : entries)
        {
            if (index)
            {
                const auto offset = static_cast<uint32_t>(bytes.size() - headerSize);
                for (uint32_t byte = 0; byte < 4; ++byte)
                    bytes[4 * index - 3 + byte] = static_cast<uint8_t>(offset >> (8 * byte));
            }
            const auto name = InventoryLocaleString(entry.Name);
            bytes.insert(bytes.end(), name.begin(), name.end());
            bytes.push_back(entry.Flags);
            bytes.insert(bytes.end(), entry.Payload.begin(), entry.Payload.end());
            ++index;
        }
        return bytes;
    }

    InventoryLocaleBytes InventoryItemLocale(const char* name, const char* description)
    {
        return InventoryLocaleTable({
            {"Description", 1, InventoryLocaleString(description)},
            {"Longname", 1, InventoryLocaleString(name)},
            {"Shortname", 1, InventoryLocaleString(name)},
            {"Type", 1, InventoryLocaleString("Tool")},
        });
    }

    class InventoryClickTest : public InventorySelectionTest
    {
    protected:
        void SetUp() override
        {
            InventorySelectionTest::SetUp();
            PrepareWindowEntries(0);
            Menu->AddInventoryItem(MakeTool(Type::eHM3ItemCoin), 3.0f);
            Menu->AddInventoryItem(MakeTool(Type::eHM3CC_FiberWire_01), 2.0f);
            Menu->AddInventoryItem(MakeTool(Type::eHM3Adrenaline), 1.0f);
            Menu->m_vInfoOrigin[0] = 10.0f;
            Menu->m_vInfoOrigin[1] = 20.0f;
            for (int row = 0; row < 9; ++row)
            {
                Values[row] = Make<InventoryInfoTextGroup>("inventory value");
                Menu->m_apInfoValues[row] = Values[row];
                if (row >= 2)
                    Menu->m_apInfoLabels[row - 2] = Make<InventoryInfoTextGroup>("inventory label");
            }
            Description = Make<InventoryInfoTextGroup>("inventory description");
            Menu->m_pDescription = Description;
            Locale = EngineData().m_pLocaleResources;
            PreviousLocaleBuffer = Locale->m_pBuffer;
            LocaleBytes = InventoryLocaleTable({
                {"AllLevels", 0, InventoryLocaleTable({
                    {"Items", 0, InventoryLocaleTable({
                        {"CC_FiberWire_01", 0, InventoryItemLocale("Fiber wire", "Quiet takedown")},
                        {"Equip_Adrenaline_01", 0, InventoryItemLocale("Adrenaline", "Temporary boost")},
                        {"Item_Coin_01", 0, InventoryItemLocale("Coin", "Distract a guard")},
                    })},
                })},
            });
            Locale->m_pBuffer = &LocaleBytes[0];
            Menu->UpdateItemInfo();
        }

        void TearDown() override
        {
            if (Locale) Locale->m_pBuffer = PreviousLocaleBuffer;
            InventorySelectionTest::TearDown();
        }

        void ExpectVisibleInfo(const char* name, const char* description)
        {
            ASSERT_EQ(Menu->m_InventoryEntries.Count(), 3u);
            EXPECT_STREQ(Values[0]->Text.c_str(), name);
            EXPECT_STREQ(Values[1]->Text.c_str(), "Tool");
            EXPECT_STREQ(Description->Text.c_str(), description);
            EXPECT_FLOAT_EQ(Description->BaseGeom()->m_vPos.x, 86.0f);
            EXPECT_FLOAT_EQ(Description->BaseGeom()->m_vPos.y, 56.0f);
            for (int row = 2; row < 9; ++row)
            {
                SCOPED_TRACE(row);
                EXPECT_STREQ(Values[row]->Text.c_str(), "");
                EXPECT_STREQ(static_cast<InventoryInfoTextGroup*>(Menu->m_apInfoLabels[row - 2])->Text.c_str(), "");
            }
        }

        InventoryInfoTextGroup* Values[9]{};
        InventoryInfoTextGroup* Description = nullptr;

    private:
        ResourceCollection* Locale = nullptr;
        uint8_t* PreviousLocaleBuffer = nullptr;
        InventoryLocaleBytes LocaleBytes;
    };

    class BriefingPreviewGroup final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void AttachGeom(ZGEOM* geom, bool calcMinMax) override
        {
            Attached = geom;
            CalcMinMax = calcMinMax;
        }
        ZGEOM* Attached = nullptr;
        bool CalcMinMax = false;
    };

    class BriefingPreviewCamera final : public ZCAMERA
    {
    public:
        using ZCAMERA::ZCAMERA;
        void ActivateCam() override { Active = true; }
        void DeactivateCam() override { Active = false; }
        float GetFOV() override { return 90.0f; }
        bool Active = false;
    };

    class BriefingPreviewRender final : public ZRender
    {
    public:
        BriefingPreviewRender() : ZRender(0, nullptr) {}
        void Flip() override { ADD_FAILURE() << "No preview GPU rendering expected"; }
        void DrawMouse(int) override { ADD_FAILURE() << "No mouse rendering expected"; }
        float PixelAspectXY() override { return 1.0f; }
    };

    class InventoryBoundsItem final : public InventorySelectionItem<ZHM3Item>
    {
    public:
        using Base = InventorySelectionItem<ZHM3Item>;
        using Base::Base;
        ZItemTemplate* GetItemTemplate() override
        {
            ++TemplateLookups;
            return Template;
        }
        int TemplateLookups = 0;
    };

    class InventoryBoundsPrimControl final : public ZPrimControlWintel
    {
    public:
        InventoryBoundsPrimControl() : ZPrimControlWintel(false) {}

        const void* GetPrimData(uint32_t handle) const override
        {
            if (QueryCount < 4) Queries[QueryCount] = handle;
            ++QueryCount;
            // The base fetch is table-only. Adapt just the tagged initial fetch;
            // GetCenSize must still resolve the draw setup through ZPrimHandle itself.
            if (handle && handle == TaggedHandle) return TaggedData;
            return ZPrimControlWintel::GetPrimData(handle);
        }

        mutable uint32_t QueryCount = 0;
        mutable uint32_t Queries[4]{};
        uint32_t TaggedHandle = 0;
        const void* TaggedData = nullptr;
    };

    class InventoryBoundsTest : public InventorySelectionTest
    {
    protected:
        void SetUp() override
        {
            PreviousRender = g_pRenderDll;
            for (uint32_t index = 0; index < 4; ++index)
                PreviousHandles[index] = g_apPrimHandleToPointerTable[index + 1];
            InventorySelectionTest::SetUp();
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Primitives = ZUniMemory::New<InventoryBoundsPrimControl>();
            Render->m_pPrimControl = Primitives;
            g_pRenderDll = Render;

            Object.lType = PTOBJECTHEADER;
            Object.vMin = ZVector3(-2.0f, 2.0f, 4.0f);
            Object.vMax = ZVector3(6.0f, 8.0f, 10.0f);
            Strip.vMin = Object.vMin;
            Strip.vMax = Object.vMax;
            AlternateStrip.vMin = ZVector3(10.0f, 20.0f, 30.0f);
            AlternateStrip.vMax = ZVector3(14.0f, 28.0f, 42.0f);
            DrawSetup.lType = PTSTRIP;
            DrawSetup.lTempHeader = 2;
            g_apPrimHandleToPointerTable[1] = &Object;
            g_apPrimHandleToPointerTable[2] = &Strip;
            g_apPrimHandleToPointerTable[3] = &DrawSetup;
            g_apPrimHandleToPointerTable[4] = &AlternateStrip;
            // Only an installed buffer is needed; the DLL does not own these structs.
            Render->m_pPrimBuffer = reinterpret_cast<char*>(&Object);
        }

        void TearDown() override
        {
            for (int index = 0; index < GeomCount; ++index)
            {
                // These are borrowed primitives and transform-only parent links,
                // not owned primitive allocations or attached group-list entries.
                Geoms[index]->BaseGeom()->m_lPrim = 0;
                Geoms[index]->BaseGeom()->SetParent(nullptr);
            }
            if (Render) Render->m_pPrimBuffer = nullptr;
            ZUniMemory::Delete(Render);
            Render = nullptr;
            Primitives = nullptr;
            g_pRenderDll = PreviousRender;
            for (uint32_t index = 0; index < 4; ++index)
                g_apPrimHandleToPointerTable[index + 1] = PreviousHandles[index];
            InventorySelectionTest::TearDown();
        }

        static void ExpectVector(const ZVector3& actual, const ZVector3& expected)
        {
            for (uint32_t axis = 0; axis < 3; ++axis)
            {
                SCOPED_TRACE(axis);
                EXPECT_FLOAT_EQ(actual[axis], expected[axis]);
            }
        }

        SPrimObjectHeader Object{};
        SPrimDrawSetup DrawSetup{};
        SPrimHeaderStrip Strip{};
        SPrimHeaderStrip AlternateStrip{};
        InventoryBoundsPrimControl* Primitives = nullptr;

    private:
        ZRenderBaseDll* Render = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        void* PreviousHandles[4]{};
    };
}

TEST(ZWeaponUpgradeUtils, UpgradeTypeToNameMatchesAll47NativeNames)
{
    // PC 0x818400, including case used in inventory localization resource keys.
    static constexpr const char* expected[] = {
        "Dummy", "AmmoACP", "AmmoArmorPiercing", "Ammo127mm", "AmmoMagnum",
        "AmmoFlechetteSlugs", "AmmoGaugesSlugs", "AmmoLowVelocity", "Magazine",
        "Silencer1", "Silencer2", "LaserSight", "DualAction", "DualActionAuto",
        "DoubleCapMag", "FullAuto", "ReloadBoost", "BeltFeeding", "BiPod",
        "ScopeType1", "ScopeType2", "ScopeType3", "NightVision", "Lightweight",
        "DefaultAmmo", "DefaultNoScope", "DefaultBarrel", "DefaultMagazine",
        "RailMount", "CarbonBarrel", "Buttstock", "Suitcase", "DefaultButtStock",
        "DefaultGrip", "DefaultHandguard", "DefaultHandle", "DefaultSight",
        "BoltAction", "RedDotSight", "ShortBarrel", "PistolGrip", "HandGuard",
        "RapidFire", "LongSlide", "ClipX2", "ClipX3", "ClipX4"
    };
    static_assert(sizeof(expected) / sizeof(expected[0]) == 47);
    EXPECT_EQ(UT_NumUpgradeTypes, 47);
    for (int index = 0; index < 47; ++index)
    {
        EXPECT_STREQ(ZWeaponUpgradeUtils::UpgradeTypeToName(static_cast<EUpgradeType>(index)), expected[index])
            << "native upgrade index " << index;
    }
}

TEST_F(InventoryClickTest, WindowClickWheelUpAndLeftTurnRightAndRefreshVisibleInfoAfterDebounce)
{
    IGUIElement* element = Menu;
    for (auto event : {eZW_MWHEELUP, eZW_LEFT})
    {
        SCOPED_TRACE(event);
        Menu->m_lFocusedInventoryEntry = 0;
        Menu->m_iPendingTurns = 0;
        Menu->m_fOpenTime = 1.0f;
        Menu->UpdateItemInfo();
        ExpectVisibleInfo("Coin", "Distract a guard");
        const int textCalls = Values[0]->TextCalls;
        const int positionCalls = Values[1]->PositionCalls;
        const int descriptionCalls = Description->TextCalls;
        SysInterface().m_fActualTime.secs = 1126;
        element->Click(event, 0, nullptr);
        EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 0u);
        EXPECT_EQ(Menu->m_iPendingTurns, 0);
        EXPECT_EQ(Values[0]->TextCalls, textCalls);
        EXPECT_EQ(Values[1]->PositionCalls, positionCalls);
        EXPECT_EQ(Description->TextCalls, descriptionCalls);
        ExpectVisibleInfo("Coin", "Distract a guard");

        SysInterface().m_fActualTime.secs = 1127;
        element->Click(event, 0, nullptr);
        EXPECT_FLOAT_EQ(Menu->m_fOpenTime, 0.0f);
        EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 2u);
        EXPECT_EQ(Menu->m_iPendingTurns, 1);
        EXPECT_GT(Values[0]->TextCalls, textCalls);
        EXPECT_GT(Values[1]->PositionCalls, positionCalls);
        EXPECT_GT(Description->TextCalls, descriptionCalls);
        ExpectVisibleInfo("Adrenaline", "Temporary boost");

        element->Click(event, 0, nullptr);
        EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 1u);
        EXPECT_EQ(Menu->m_iPendingTurns, 2);
        EXPECT_FALSE(Menu->m_bSpinning);
        ExpectVisibleInfo("Fiber wire", "Quiet takedown");
    }
}

TEST_F(InventoryClickTest, WindowClickWheelDownAndRightTurnLeftAndRefreshVisibleInfoAfterDebounce)
{
    ZNavigator* navigator = Menu;
    for (auto event : {eZW_MWHEELDOWN, eZW_RIGHT})
    {
        SCOPED_TRACE(event);
        Menu->m_lFocusedInventoryEntry = 0;
        Menu->m_iPendingTurns = 0;
        Menu->m_fOpenTime = 1.0f;
        Menu->UpdateItemInfo();
        ExpectVisibleInfo("Coin", "Distract a guard");
        const int textCalls = Values[0]->TextCalls;
        const int positionCalls = Values[1]->PositionCalls;
        const int descriptionCalls = Description->TextCalls;
        SysInterface().m_fActualTime.secs = 1127;
        navigator->Click(event, 0, nullptr);
        EXPECT_FLOAT_EQ(Menu->m_fOpenTime, 0.0f);
        EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 1u);
        EXPECT_EQ(Menu->m_iPendingTurns, -1);
        EXPECT_GT(Values[0]->TextCalls, textCalls);
        EXPECT_GT(Values[1]->PositionCalls, positionCalls);
        EXPECT_GT(Description->TextCalls, descriptionCalls);
        ExpectVisibleInfo("Fiber wire", "Quiet takedown");

        navigator->Click(event, 0, nullptr);
        EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 2u);
        EXPECT_EQ(Menu->m_iPendingTurns, -2);
        ExpectVisibleInfo("Adrenaline", "Temporary boost");
        navigator->Click(event, 0, nullptr);
        EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 0u);
        EXPECT_EQ(Menu->m_iPendingTurns, -3);
        EXPECT_FALSE(Menu->m_bSpinning);
        ExpectVisibleInfo("Coin", "Distract a guard");
    }
}

TEST_F(InventoryClickTest, WindowClickRejectedOppositeWheelStillRefreshesCurrentItemInfo)
{
    Menu->TurnLeft();
    ASSERT_EQ(Menu->m_lFocusedInventoryEntry, 1u);
    ASSERT_EQ(Menu->m_iPendingTurns, -1);
    // Focus has changed but the displayed text has deliberately not been refreshed.
    ExpectVisibleInfo("Coin", "Distract a guard");
    Menu->m_fOpenTime = 1.0f;
    SysInterface().m_fActualTime.secs = 1127;
    IGUIElement* element = Menu;
    element->Click(eZW_MWHEELUP, 0, nullptr);
    EXPECT_FLOAT_EQ(Menu->m_fOpenTime, 0.0f);
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 1u);
    EXPECT_EQ(Menu->m_iPendingTurns, -1);
    ExpectVisibleInfo("Fiber wire", "Quiet takedown");
}

TEST_F(InventoryBoundsTest, GetCenSizeObjectHeaderUsesMinThenMaxAndHalfExtents)
{
    auto* geom = Make<ZSTDOBJ>("object bounds");
    geom->BaseGeom()->m_lPrim = 1;
    ZVector3 center(-1.0f, -2.0f, -3.0f), size(-4.0f, -5.0f, -6.0f);
    ZGUITool::GetCenSize(geom, center, size);
    ExpectVector(center, ZVector3(2.0f, 5.0f, 7.0f));
    ExpectVector(size, ZVector3(4.0f, 3.0f, 3.0f));
    ASSERT_EQ(Primitives->QueryCount, 1u);
    EXPECT_EQ(Primitives->Queries[0], 1u);
}

TEST_F(InventoryBoundsTest, GetCenSizeAllStripKindsFollowTempHeaderTableHandle)
{
    auto* geom = Make<ZSTDOBJ>("strip bounds");
    geom->BaseGeom()->m_lPrim = 3;
    for (auto kind : {PTSTRIP, PTSTRIPBONES, PTDOT3STRIP})
    {
        SCOPED_TRACE(kind);
        DrawSetup.lType = kind;
        for (uint32_t header : {2u, 4u})
        {
            SCOPED_TRACE(header);
            DrawSetup.lTempHeader = header;
            Primitives->QueryCount = 0;
            ZVector3 center(-1.0f, -2.0f, -3.0f), size(-4.0f, -5.0f, -6.0f);
            ZGUITool::GetCenSize(geom, center, size);
            ExpectVector(center, header == 2 ? ZVector3(2.0f, 5.0f, 7.0f) : ZVector3(12.0f, 24.0f, 36.0f));
            ExpectVector(size, header == 2 ? ZVector3(4.0f, 3.0f, 3.0f) : ZVector3(2.0f, 4.0f, 6.0f));
            ASSERT_EQ(Primitives->QueryCount, 2u);
            EXPECT_EQ(Primitives->Queries[0], 3u);
            EXPECT_EQ(Primitives->Queries[1], header);
        }
    }
}

TEST_F(InventoryBoundsTest, GetCenSizeAllStripKindsResolveTaggedDrawSetupPointer)
{
    const auto pointer = reinterpret_cast<uintptr_t>(&DrawSetup);
    if (pointer > 0x7FFFFFFFu)
        GTEST_SKIP() << "Native tagged handles require a pointer below 2 GiB";
    const auto handle = static_cast<uint32_t>(pointer) | 0x80000000u;
    Primitives->TaggedHandle = handle;
    Primitives->TaggedData = &DrawSetup;
    auto* geom = Make<ZSTDOBJ>("tagged strip bounds");
    geom->BaseGeom()->m_lPrim = handle;
    for (auto kind : {PTSTRIP, PTSTRIPBONES, PTDOT3STRIP})
    {
        SCOPED_TRACE(kind);
        DrawSetup.lType = kind;
        Primitives->QueryCount = 0;
        ZVector3 center(-1.0f, -2.0f, -3.0f), size(-4.0f, -5.0f, -6.0f);
        ZGUITool::GetCenSize(geom, center, size);
        ExpectVector(center, ZVector3(2.0f, 5.0f, 7.0f));
        ExpectVector(size, ZVector3(4.0f, 3.0f, 3.0f));
        ASSERT_EQ(Primitives->QueryCount, 2u);
        EXPECT_EQ(Primitives->Queries[0], handle);
        EXPECT_EQ(Primitives->Queries[1], 2u);
    }
}

TEST_F(InventoryBoundsTest, GetCenSizeItemUsesTemplateBoundsAndTransformNotInstance)
{
    auto* itemTemplate = Make<ZHM3ItemTemplate>("ItemCoin");
    auto* item = Make<InventoryBoundsItem>("ItemCoin");
    item->Template = itemTemplate;
    itemTemplate->BaseGeom()->m_lPrim = 1;
    // Glacier stores the Z, Y, X basis vectors, not conventional X, Y, Z rows.
    const float halfTurn[9] = {0, 0, 1, 0, -1, 0, -1, 0, 0};
    itemTemplate->BaseGeom()->m_mMat = ZMat3x3(halfTurn);
    itemTemplate->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);

    SPrimObjectHeader instance{};
    instance.lType = PTOBJECTHEADER;
    instance.vMin = ZVector3(100.0f, 200.0f, 300.0f);
    instance.vMax = ZVector3(120.0f, 240.0f, 360.0f);
    g_apPrimHandleToPointerTable[4] = &instance;
    item->BaseGeom()->m_lPrim = 4;
    item->BaseGeom()->m_vPos = ZVector3(1000.0f, 2000.0f, 3000.0f);
    ZVector3 center, size;
    ZGUITool::GetCenSize(item, center, size);
    ExpectVector(center, ZVector3(8.0f, 15.0f, 37.0f));
    ExpectVector(size, ZVector3(-4.0f, -3.0f, 3.0f));
    EXPECT_EQ(item->TemplateLookups, 2);
    ASSERT_EQ(Primitives->QueryCount, 1u);
    EXPECT_EQ(Primitives->Queries[0], 1u);
}

TEST_F(InventoryBoundsTest, GetCenSizeNullItemTemplateFallsBackToInstance)
{
    auto* item = Make<InventoryBoundsItem>("ItemCoin");
    ASSERT_EQ(item->Template, nullptr);
    item->BaseGeom()->m_lPrim = 1;
    item->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
    ZVector3 center, size;
    ZGUITool::GetCenSize(item, center, size);
    ExpectVector(center, ZVector3(12.0f, 25.0f, 37.0f));
    ExpectVector(size, ZVector3(4.0f, 3.0f, 3.0f));
    EXPECT_EQ(item->TemplateLookups, 1);
    ASSERT_EQ(Primitives->QueryCount, 1u);
    EXPECT_EQ(Primitives->Queries[0], 1u);
}

TEST_F(InventoryBoundsTest, GetCenSizeRootChainPreservesSignedExtentAndTranslatesOnlyCenter)
{
    auto* root = Make<ZGROUP>("bounds root");
    auto* parent = Make<ZGROUP>("bounds parent");
    auto* geom = Make<ZSTDOBJ>("transformed bounds");
    root->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
    // Rz(180) in Glacier's Z/Y/X basis-vector storage order.
    const float halfTurn[9] = {0, 0, 1, 0, -1, 0, -1, 0, 0};
    parent->BaseGeom()->m_mMat = ZMat3x3(halfTurn);
    parent->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
    parent->BaseGeom()->SetParent(root->BaseGeom());
    geom->BaseGeom()->m_vPos = ZVector3(1.0f, 2.0f, 3.0f);
    geom->BaseGeom()->SetParent(parent->BaseGeom());
    geom->BaseGeom()->m_lPrim = 1;
    ZVector3 center, size;
    ZGUITool::GetCenSize(geom, center, size);
    ExpectVector(center, ZVector3(107.0f, 213.0f, 340.0f));
    ExpectVector(size, ZVector3(-4.0f, -3.0f, 3.0f));
}

TEST_F(InventoryBoundsTest, GetCenSizeNullInitialPrimitiveLeavesBothOutputsUnchanged)
{
    auto* geom = Make<ZSTDOBJ>("missing bounds");
    geom->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
    g_apPrimHandleToPointerTable[4] = nullptr;
    for (uint32_t handle : {0u, 4u})
    {
        SCOPED_TRACE(handle);
        geom->BaseGeom()->m_lPrim = handle;
        Primitives->QueryCount = 0;
        ZVector3 center(-11.0f, -22.0f, -33.0f), size(44.0f, 55.0f, 66.0f);
        ZGUITool::GetCenSize(geom, center, size);
        ExpectVector(center, ZVector3(-11.0f, -22.0f, -33.0f));
        ExpectVector(size, ZVector3(44.0f, 55.0f, 66.0f));
        ASSERT_EQ(Primitives->QueryCount, 1u);
        EXPECT_EQ(Primitives->Queries[0], handle);
    }
}

TEST_F(InventoryBoundsTest, GetCenSizeUnsupportedPrimitiveAssertsWithoutInventingBounds)
{
    auto* geom = Make<ZSTDOBJ>("unsupported bounds");
    geom->BaseGeom()->m_lPrim = 1;
    Object.lType = PTMESH;
    ZVector3 center(-11.0f, -22.0f, -33.0f), size(44.0f, 55.0f, 66.0f);
    EXPECT_THROW(ZGUITool::GetCenSize(geom, center, size), std::runtime_error);
    ExpectVector(center, ZVector3(-11.0f, -22.0f, -33.0f));
    ExpectVector(size, ZVector3(44.0f, 55.0f, 66.0f));
}

TEST_F(InventoryBoundsTest, BriefingPreviewAttachmentCopiesLocalMatrixOverPreviousStorage)
{
    auto* cameraParent = Make<BriefingPreviewGroup>("Menu3DCam");
    auto* pool = Make<BriefingPreviewGroup>("preview pool");
    auto* camera = Make<BriefingPreviewCamera>("Menu3DCam01");
    auto* model = Make<ZSTDOBJ>("preview model");
    camera->BaseGeom()->SetParent(cameraParent->BaseGeom());
    model->BaseGeom()->SetParent(pool->BaseGeom());
    mrotaxis(pool->BaseGeom()->m_mMat.Get(), 90.0f, 0.0f, 0.0f, 1.0f);
    mrotaxis(model->BaseGeom()->m_mMat.Get(), 30.0f, 1.0f, 0.0f, 0.0f);
    const ZMat3x3 local = model->Mat();
    ZMenu3DCam preview;
    preview.m_pCamera = camera;
    // Native GetMat overwrites all nine floats; GetRootMat would transform these zeros.
    preview.m_DefaultMat = ZMat3x3(0, 0, 0, 0, 0, 0, 0, 0, 0);
    preview.AttachGeomToCamParent(model);
    EXPECT_EQ(preview.m_pGeom, model);
    EXPECT_EQ(cameraParent->Attached, model);
    EXPECT_TRUE(cameraParent->CalcMinMax);
    EXPECT_TRUE(camera->Active);
    EXPECT_EQ(preview.m_DefaultMat, local);
    preview.ForceRotation(0.0f);
    EXPECT_EQ(model->Mat(), local);
    preview.DetachGeom(pool);
    EXPECT_EQ(pool->Attached, model);
    EXPECT_TRUE(pool->CalcMinMax);
    EXPECT_FALSE(camera->Active);
    EXPECT_EQ(preview.m_pGeom, nullptr);
    EXPECT_EQ(model->Mat(), local);
}

TEST_F(InventoryBoundsTest, BriefingPreviewFrustumFitUsesLocalCameraBasisNotParentTransform)
{
    BriefingPreviewRender render;
    auto* parent = Make<ZGROUP>("Menu3DCam");
    auto* camera = Make<BriefingPreviewCamera>("Menu3DCam01");
    mrotaxis(parent->BaseGeom()->m_mMat.Get(), 90.0f, 0.0f, 1.0f, 0.0f);
    camera->BaseGeom()->SetParent(parent->BaseGeom());
    camera->BaseGeom()->m_mMat.Reset();
    // Actual M01 premission camera position; the native fit is in this local space.
    camera->BaseGeom()->m_vPos = ZVector3(0.0f, 0.0f, -70.0f);
    for (bool rotate : {false, true})
    {
        SCOPED_TRACE(rotate);
        ZVector3 position(111.0f, 222.0f, 333.0f);
        ZGUITool::FitInFrustum(position, {10.0f, 5.0f, 2.0f}, camera,
            {259.0f, 108.0f}, 1.6f, rotate);
        const float distance = (259.0f / 108.0f * 5.0f + (rotate ? 10.0f : 2.0f)) * 1.6f;
        EXPECT_NEAR(position.x, 0.0f, 0.0001f);
        EXPECT_NEAR(position.y, 0.0f, 0.0001f);
        EXPECT_NEAR(position.z, -70.0f + distance, 0.0001f);
    }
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
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 0u);
    EXPECT_FALSE(Menu->m_bSpinning);
    EXPECT_FALSE(Menu->m_bInventoryActive);
    EXPECT_EQ(Menu->m_iPendingTurns, 0);
    EXPECT_FLOAT_EQ(Menu->m_fItemRotationTime, 0.0f);
    EXPECT_EQ(Menu->m_lRotatingInventoryEntry, 0u);
    EXPECT_TRUE(Menu->m_bInitItemView);
}

TEST_F(InventorySelectionTest, NativeConstructorRegistersInventoryListMessage)
{
    const auto message = EngineData().RegisterZMsg("MSG_GETINVENTORYLISTPTR", 0, __FILE__, __LINE__);
    EXPECT_EQ(Menu->m_msgGetInventoryListPtr, message);
    EXPECT_STREQ(EngineData().GetZMsgName(Menu->m_msgGetInventoryListPtr), "msg_getinventorylistptr");
}

TEST_F(InventorySelectionTest, WindowTurnLeftWrapsAndQueuesButRejectsRightTurns)
{
    PrepareWindowEntries();
    Menu->m_lFocusedInventoryEntry = 3;
    Menu->TurnLeft();
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 0u);
    EXPECT_EQ(Menu->m_iPendingTurns, -1);
    Menu->TurnLeft(2);
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 2u);
    EXPECT_EQ(Menu->m_iPendingTurns, -2);
    Menu->TurnRight();
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 2u);
    EXPECT_EQ(Menu->m_iPendingTurns, -2);
    EXPECT_FALSE(Menu->m_bSpinning);
}

TEST_F(InventorySelectionTest, WindowTurnRightWrapsAndQueuesButRejectsLeftTurns)
{
    PrepareWindowEntries();
    Menu->TurnRight();
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 3u);
    EXPECT_EQ(Menu->m_iPendingTurns, 1);
    Menu->TurnRight(2);
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 1u);
    EXPECT_EQ(Menu->m_iPendingTurns, 2);
    Menu->TurnLeft();
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 1u);
    EXPECT_EQ(Menu->m_iPendingTurns, 2);
    EXPECT_FALSE(Menu->m_bSpinning);
}

TEST_F(InventorySelectionTest, WindowTurnsIgnoreInactiveAndEmptyInventory)
{
    PrepareWindowEntries();
    Menu->m_lFocusedInventoryEntry = 2;
    Menu->m_bInventoryActive = false;
    Menu->TurnLeft();
    Menu->TurnRight();
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 2u);
    EXPECT_EQ(Menu->m_iPendingTurns, 0);

    Menu->m_InventoryEntries.Clear();
    Menu->m_bInventoryActive = true;
    Menu->TurnLeft();
    Menu->TurnRight();
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 2u);
    EXPECT_EQ(Menu->m_iPendingTurns, 0);
    EXPECT_FALSE(Menu->m_bSpinning);
}

TEST_F(InventorySelectionTest, WindowSingleEntryTurnsQueueWithoutChangingFocus)
{
    PrepareWindowEntries(1);
    Menu->TurnLeft();
    Menu->TurnLeft();
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 0u);
    EXPECT_EQ(Menu->m_iPendingTurns, -2);
    Menu->m_iPendingTurns = 0;
    Menu->TurnRight();
    Menu->TurnRight();
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 0u);
    EXPECT_EQ(Menu->m_iPendingTurns, 2);
}

TEST_F(InventorySelectionTest, WindowUpdateDispatchesThroughGuiElementAndHonorsActiveState)
{
    PrepareWindowEntries();
    IGUIElement* element = Menu;
    Menu->m_bInventoryActive = false;
    Menu->m_iPendingTurns = 1;
    Menu->m_fItemRotationTime = 2.0f;
    SysInterface().m_fActualTime.secs = 4096;
    element->Update(true);
    EXPECT_FALSE(Menu->m_bSpinning);
    EXPECT_EQ(Menu->m_iPendingTurns, 1);
    EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 1.0f);
    EXPECT_FLOAT_EQ(Menu->m_fItemRotationTime, 2.0f);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_fTargetAngle, 0.0f);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_fAngle, 0.0f);

    Menu->m_bInventoryActive = true;
    element->Update(false);
    EXPECT_TRUE(Menu->m_bSpinning);
    EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 4.0f);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_fTargetAngle, QuarterCircleAngle);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_fAngle, 0.0f);
    EXPECT_NEAR(Menu->m_InventoryEntries.Get(0)->m_vViewPosition[0], 60.0f, 0.0001f);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_vViewPosition[1], 0.0f);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_vViewPosition[2], -200.0f);

    SysInterface().m_fActualTime.secs = 4608;
    element->Update(true);
    EXPECT_NEAR(Menu->m_InventoryEntries.Get(0)->m_fAngle, 0.4f, 0.000001f);
    EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 4.0f);
    EXPECT_EQ(Menu->m_iPendingTurns, 1);
    EXPECT_TRUE(Menu->m_bSpinning);
}

TEST_F(InventorySelectionTest, WindowClickInactiveDoesNotExpireDebounceOrTurn)
{
    PrepareWindowEntries();
    ZNavigator* navigator = Menu;
    Menu->m_bInventoryActive = false;
    Menu->m_fOpenTime = 1.0f;
    Menu->m_lFocusedInventoryEntry = 2;
    SysInterface().m_fActualTime.secs = 4096;
    for (int event : {0x7D, 0x8B, 0x7E, 0x8C})
    {
        SCOPED_TRACE(event);
        navigator->Click(static_cast<eZWUserEvents>(event), 0, nullptr);
        EXPECT_FLOAT_EQ(Menu->m_fOpenTime, 1.0f);
        EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 2u);
        EXPECT_EQ(Menu->m_iPendingTurns, 0);
        EXPECT_FALSE(Menu->m_bSpinning);
    }
}

TEST_F(InventorySelectionTest, WindowClickDebouncesAllTurnEventsThroughBoundaryTick)
{
    PrepareWindowEntries();
    IGUIElement* element = Menu;
    Menu->m_fOpenTime = 1.0f;
    Menu->m_lFocusedInventoryEntry = 2;
    // Native expiry uses int((open + 0.1) * 1024) < actual ticks.
    for (int tick : {1024, 1125, 1126})
    {
        SCOPED_TRACE(tick);
        SysInterface().m_fActualTime.secs = tick;
        for (int event : {0x7D, 0x8B, 0x7E, 0x8C})
        {
            SCOPED_TRACE(event);
            element->Click(static_cast<eZWUserEvents>(event), 0, nullptr);
            EXPECT_FLOAT_EQ(Menu->m_fOpenTime, 1.0f);
            EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 2u);
            EXPECT_EQ(Menu->m_iPendingTurns, 0);
            EXPECT_FALSE(Menu->m_bSpinning);
        }
    }
}

TEST_F(InventorySelectionTest, WindowClickDispatchExpiresDebounceWithEmptyEntries)
{
    PrepareWindowEntries(0);
    ZNavigator* navigator = Menu;
    SysInterface().m_fActualTime.secs = 1127;
    for (int event : {0x7D, 0x8B, 0x7E, 0x8C})
    {
        SCOPED_TRACE(event);
        Menu->m_fOpenTime = 1.0f;
        // Empty entries make UpdateItemInfo safe without text groups or a renderer.
        navigator->Click(static_cast<eZWUserEvents>(event), 0, nullptr);
        EXPECT_FLOAT_EQ(Menu->m_fOpenTime, 0.0f);
        EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 0u);
        EXPECT_EQ(Menu->m_iPendingTurns, 0);
        EXPECT_FALSE(Menu->m_bSpinning);
        EXPECT_FALSE(Menu->m_bCloseRequested);
    }
}

TEST_F(InventorySelectionTest, WindowClickIgnoresUnrecognizedEventsAfterDebounce)
{
    PrepareWindowEntries();
    IGUIElement* element = Menu;
    Menu->m_fOpenTime = 1.0f;
    Menu->m_lFocusedInventoryEntry = 2;
    SysInterface().m_fActualTime.secs = 1127;
    element->Click(static_cast<eZWUserEvents>(0x7F), 0, nullptr);
    EXPECT_FLOAT_EQ(Menu->m_fOpenTime, 0.0f);
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 2u);
    EXPECT_EQ(Menu->m_iPendingTurns, 0);
    EXPECT_FALSE(Menu->m_bSpinning);
}

TEST_F(InventorySelectionTest, WindowSpinWithoutTurnsOnlyRefreshesNonContinuationClock)
{
    for (uint32_t count : {0u, 4u})
    {
        SCOPED_TRACE(count);
        PrepareWindowEntries(count);
        SysInterface().m_fActualTime.secs = 3072;
        Menu->SpinCircle(true);
        EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 1.0f);
        EXPECT_FALSE(Menu->m_bSpinning);
        Menu->SpinCircle(false);
        EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 3.0f);
        EXPECT_FALSE(Menu->m_bSpinning);
        EXPECT_EQ(Menu->m_iPendingTurns, 0);
        if (count)
        {
            EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_fAngle, 0.0f);
            EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_fTargetAngle, 0.0f);
        }
    }
}

TEST_F(InventorySelectionTest, WindowSpinWrapsAnglesInBothDirectionsWithoutWrappingExactBoundary)
{
    for (int sign : {-1, 1})
    {
        SCOPED_TRACE(sign);
        PrepareWindowEntries();
        Menu->m_iPendingTurns = sign;
        Menu->m_InventoryEntries.Get(0)->m_fAngle = sign * 6.0f;
        Menu->m_InventoryEntries.Get(1)->m_fAngle = sign * (CircleAngle - QuarterCircleAngle);
        SysInterface().m_fActualTime.secs = 2048;
        Menu->SpinCircle(false);
        EXPECT_TRUE(Menu->m_bSpinning);
        EXPECT_EQ(Menu->m_iPendingTurns, sign);
        EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 2.0f);
        EXPECT_NEAR(Menu->m_InventoryEntries.Get(0)->m_fAngle,
            sign * (6.0f - CircleAngle), 0.000001f);
        EXPECT_NEAR(Menu->m_InventoryEntries.Get(0)->m_fTargetAngle,
            sign * (6.0f + QuarterCircleAngle - CircleAngle), 0.000001f);
        EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(1)->m_fAngle,
            sign * (CircleAngle - QuarterCircleAngle));
        EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(1)->m_fTargetAngle, sign * CircleAngle);
    }
}

TEST_F(InventorySelectionTest, WindowSpinContinuationKeepsClockAndActiveSpinCannotRestart)
{
    PrepareWindowEntries();
    Menu->m_iPendingTurns = 2;
    SysInterface().m_fActualTime.secs = 2048;
    Menu->SpinCircle(true);
    EXPECT_TRUE(Menu->m_bSpinning);
    EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 1.0f);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_fTargetAngle, QuarterCircleAngle);

    SysInterface().m_fActualTime.secs = 3072;
    Menu->SpinCircle(false);
    Menu->SpinCircle(true);
    EXPECT_TRUE(Menu->m_bSpinning);
    EXPECT_EQ(Menu->m_iPendingTurns, 2);
    EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 1.0f);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_fAngle, 0.0f);
    EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_fTargetAngle, QuarterCircleAngle);
}

TEST_F(InventorySelectionTest, WindowTurnsDuringSpinQueueWithoutRetargetingCurrentStep)
{
    for (int sign : {-1, 1})
    {
        SCOPED_TRACE(sign);
        PrepareWindowEntries();
        if (sign < 0) Menu->TurnLeft();
        else Menu->TurnRight();
        Menu->SpinCircle(false);
        const float target = Menu->m_InventoryEntries.Get(0)->m_fTargetAngle;
        if (sign < 0)
        {
            Menu->TurnLeft();
            Menu->TurnRight();
        }
        else
        {
            Menu->TurnRight();
            Menu->TurnLeft();
        }
        EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 2u);
        EXPECT_EQ(Menu->m_iPendingTurns, sign * 2);
        EXPECT_TRUE(Menu->m_bSpinning);
        EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_fTargetAngle, target);
        EXPECT_FLOAT_EQ(Menu->m_InventoryEntries.Get(0)->m_fAngle, 0.0f);
        EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 1.0f);
    }
}

TEST_F(InventorySelectionTest, WindowItemViewAdvancesBothDirectionsUsingEngineTicks)
{
    for (int sign : {-1, 1})
    {
        SCOPED_TRACE(sign);
        PrepareWindowEntries();
        Menu->m_iPendingTurns = sign;
        Menu->SpinCircle(false);
        SysInterface().m_fActualTime.secs = 1536;
        Menu->UpdateItemView();
        for (uint32_t index = 0; index < 4; ++index)
        {
            SCOPED_TRACE(index);
            EXPECT_NEAR(Menu->m_InventoryEntries.Get(index)->m_fAngle,
                QuarterCircleAngle * index + sign * 0.4f, 0.000001f);
        }
        EXPECT_TRUE(Menu->m_bSpinning);
        EXPECT_EQ(Menu->m_iPendingTurns, sign);
        EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 1.0f);
        EXPECT_FLOAT_EQ(Menu->m_fItemRotationTime, 0.0f);
    }
}

TEST_F(InventorySelectionTest, WindowItemViewCompletesOneQueuedTurnPerUpdateAndContinuesOriginalClock)
{
    for (int sign : {-1, 1})
    {
        SCOPED_TRACE(sign);
        PrepareWindowEntries();
        Menu->m_lFocusedInventoryEntry = 2;
        Menu->m_iPendingTurns = sign * 2;
        Menu->SpinCircle(false);
        float firstTargets[4];
        for (uint32_t index = 0; index < 4; ++index)
            firstTargets[index] = Menu->m_InventoryEntries.Get(index)->m_fTargetAngle;

        // Three seconds is enough to cross a target, but only one turn is consumed.
        SysInterface().m_fActualTime.secs = 4096;
        Menu->UpdateItemView();
        EXPECT_EQ(Menu->m_iPendingTurns, sign);
        EXPECT_TRUE(Menu->m_bSpinning);
        EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 1.0f);
        EXPECT_FLOAT_EQ(Menu->m_fItemRotationTime, 4.0f);
        for (uint32_t index = 0; index < 4; ++index)
        {
            SCOPED_TRACE(index);
            const auto& entry = *Menu->m_InventoryEntries.Get(index);
            // The next positive step wraps the final entry back through zero.
            const float wrap = sign > 0 && index == 3 ? CircleAngle : 0.0f;
            EXPECT_NEAR(entry.m_fAngle, firstTargets[index] - wrap, 0.000001f);
            EXPECT_NEAR(entry.m_fTargetAngle,
                firstTargets[index] + sign * QuarterCircleAngle - wrap, 0.000001f);
        }

        // Continuation retains the original clock, so another update at the same tick completes it.
        Menu->UpdateItemView();
        EXPECT_EQ(Menu->m_iPendingTurns, 0);
        EXPECT_FALSE(Menu->m_bSpinning);
        EXPECT_FLOAT_EQ(Menu->m_fSpinTime, 1.0f);
        EXPECT_FLOAT_EQ(Menu->m_fItemRotationTime, 4.0f);
        EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 2u);
        for (uint32_t index = 0; index < 4; ++index)
        {
            SCOPED_TRACE(index);
            const auto& entry = *Menu->m_InventoryEntries.Get(index);
            EXPECT_FLOAT_EQ(entry.m_fAngle, entry.m_fTargetAngle);
        }
    }
}

TEST_F(InventorySelectionTest, WindowItemViewSnapPositionsEveryEntryWithoutPreviewGeoms)
{
    PrepareWindowEntries();
    Menu->m_iPendingTurns = 1;
    Menu->m_bSpinning = true;
    for (uint32_t index = 0; index < 4; ++index)
    {
        auto& entry = *Menu->m_InventoryEntries.Get(index);
        entry.m_fAngle = entry.m_fTargetAngle - 0.25f;
    }
    SysInterface().m_fActualTime.secs = 2048;
    Menu->UpdateItemView();
    EXPECT_EQ(Menu->m_iPendingTurns, 0);
    EXPECT_FALSE(Menu->m_bSpinning);
    EXPECT_FLOAT_EQ(Menu->m_fItemRotationTime, 2.0f);
    const float expectedX[4] = {60.0f, 0.0f, -60.0f, 0.0f};
    const float expectedZ[4] = {-200.0f, 0.0f, -200.0f, -400.0f};
    for (uint32_t index = 0; index < 4; ++index)
    {
        SCOPED_TRACE(index);
        const auto& entry = *Menu->m_InventoryEntries.Get(index);
        EXPECT_EQ(entry.m_pViewItem, nullptr);
        EXPECT_FLOAT_EQ(entry.m_fAngle, entry.m_fTargetAngle);
        EXPECT_NEAR(entry.m_vViewPosition[0], expectedX[index], 0.0001f);
        EXPECT_FLOAT_EQ(entry.m_vViewPosition[1], 0.0f);
        EXPECT_NEAR(entry.m_vViewPosition[2], expectedZ[index], 0.0001f);
    }
}

TEST_F(InventorySelectionTest, WindowItemViewIdleNullPreviewOnlyRefreshesRotationClock)
{
    PrepareWindowEntries();
    Menu->m_lFocusedInventoryEntry = 1;
    Menu->m_lRotatingInventoryEntry = 3;
    Menu->m_fItemRotationTime = 1.0f;
    for (auto& value : Menu->m_mItemView) value = 7.0f;
    SysInterface().m_fActualTime.secs = 3072;
    Menu->UpdateItemView();
    EXPECT_FLOAT_EQ(Menu->m_fItemRotationTime, 3.0f);
    EXPECT_EQ(Menu->m_lRotatingInventoryEntry, 3u);
    EXPECT_EQ(Menu->m_lFocusedInventoryEntry, 1u);
    EXPECT_EQ(Menu->m_iPendingTurns, 0);
    EXPECT_FALSE(Menu->m_bSpinning);
    for (const auto value : Menu->m_mItemView) EXPECT_FLOAT_EQ(value, 7.0f);
    for (uint32_t index = 0; index < 4; ++index)
    {
        SCOPED_TRACE(index);
        const auto& entry = *Menu->m_InventoryEntries.Get(index);
        EXPECT_FLOAT_EQ(entry.m_fAngle, QuarterCircleAngle * index);
        EXPECT_FLOAT_EQ(entry.m_fTargetAngle, entry.m_fAngle);
        for (const auto value : entry.m_vViewPosition) EXPECT_FLOAT_EQ(value, 0.0f);
    }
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
