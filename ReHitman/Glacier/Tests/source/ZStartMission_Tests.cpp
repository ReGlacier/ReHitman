#include <BloodMoney/Game/UI/Elements/ZStartMission.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/PC/ZHM3SaveBase.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/Com/ComValueInfo.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/System/CConfiguration.h>
#include <Tests/EngineFixture.h>
#include <cstring>
#include <stdexcept>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZStartMission) == 0xA4);
    static_assert(sizeof(ZHM3GameData) == 0x6A88);
    static_assert(sizeof(ZLevelLinking) == 0x5EA0);
    static_assert(offsetof(ZHM3GameData, m_LevelLinking) + offsetof(ZLevelLinking, m_iSuitcaseIterator) == 0x68F0);
    static_assert(std::is_same_v<decltype(&ZHM3GameData::GetSuitcaseWeaponPrims),
        void (ZHM3GameData::*)(int&, uint32_t*) const>);
    static_assert(sizeof(ZStartMission) == sizeof(ZLoadScene));
    static_assert(std::is_base_of_v<ZLoadScene, ZStartMission>);
    static_assert(!std::has_virtual_destructor_v<ZStartMission>);
    static_assert(!std::is_abstract_v<ZStartMission>);
    static_assert(std::is_same_v<decltype(&ZStartMission::readParams), decltype(&ZLoadScene::readParams)>);
    static_assert(std::is_same_v<decltype(&ZStartMission::Use), decltype(&ZLoadScene::Use)>);
    static_assert(std::is_same_v<decltype(&ZStartMission::Setup), decltype(&ZNavigator::Setup)>);
    static_assert(std::is_same_v<decltype(&ZStartMission::ReleaseResources), decltype(&ZNavigator::ReleaseResources)>);
    static_assert(std::is_same_v<decltype(&ZStartMission::SetFocus), decltype(&ZNavigator::SetFocus)>);
    static_assert(std::is_same_v<decltype(&ZStartMission::SetText), decltype(&ZNavigator::SetText)>);
    static_assert(std::is_same_v<decltype(&ZStartMission::ForceSetText), decltype(&ZNavigator::ForceSetText)>);

    class StartMissionMenus final : public ZMenuElements
    {
    public:
        void ReadXML() override {}
    };

    class StartMissionFocus final : public IGUIElement
    {
    public:
        bool SetFocus(bool focus) override { Focus = focus; ++Calls; return true; }
        bool Focus = false;
        int Calls = 0;
    };

    // These tests use the real game/save/menu objects. Zeroed backing storage is
    // required by the same constructor ordering used in MenuLists_Tests.cpp.
    class StartMissionGame
    {
    public:
        StartMissionGame() : Storage{} { znew_placement(&Game); }
        ~StartMissionGame()
        {
            auto* menus = static_cast<ZHM3MenuElements*>(Game.m_pMenuElements);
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
            Game.~ZHM3GameData();
        }
        union
        {
            uint8_t Storage[sizeof(ZHM3GameData)];
            ZHM3GameData Game;
        };
    };

    class StartMissionScanGroup final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void RecurGetNext(ZBaseGeom** current) override
        {
            if (*current == BaseGeom())
            {
                *current = NodeCount ? Nodes[0] : nullptr;
                return;
            }
            for (int i = 0; i < NodeCount; ++i)
            {
                if (*current == Nodes[i])
                {
                    *current = i + 1 < NodeCount ? Nodes[i + 1] : nullptr;
                    return;
                }
            }
            ADD_FAILURE() << "Unexpected geometry traversal node";
            *current = nullptr;
        }
        ZBaseGeom* Nodes[4]{};
        int NodeCount = 0;
    };

    class StartMissionWeapon final : public ZItemTemplateWeapon
    {
    public:
        using ZItemTemplateWeapon::ZItemTemplateWeapon;
        void RecurGetNext(ZBaseGeom** current) override { *current = nullptr; }
        ZItemTemplateAmmo* GetAmmoTemplate(int index) override
        {
            EXPECT_EQ(index, 0);
            ++AmmoQueries;
            return Ammo;
        }
        ZItemTemplateAmmo* Ammo = nullptr;
        int AmmoQueries = 0;
    };

    class StartMissionAmmo final : public ZItemTemplateAmmo
    {
    public:
        using ZItemTemplateAmmo::ZItemTemplateAmmo;
        void RecurGetNext(ZBaseGeom** current) override { *current = nullptr; }
    };

    class StartMissionEngine final : public ZEngineDataBase
    {
    public:
        StartMissionEngine() : ZEngineDataBase("") {}
        const char* GetSceneName() override { return SceneName; }
        const char* SceneName = "MissionFixture/PreMission";
        void UnloadScene() override
        {
            EXPECT_EQ(Loads, 0);
            EXPECT_TRUE(g_pGlobalCOM->Exists("WeaponHashes", 0));
            EXPECT_TRUE(g_pGlobalCOM->Exists("WeaponHashesCount", 0));
            ++Unloads;
        }
        void LoadScene(const char* scene) override
        {
            EXPECT_EQ(Unloads, 1);
            LoadedScene = scene;
            ++Loads;
        }
        int Unloads = 0;
        int Loads = 0;
        zstring LoadedScene;
    };

    class StartMissionTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousGeomBuffer = ZGeomBuffer::m_Instance;
            PreviousEventBuffer = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousKeepSave = ZHM3SaveBase::s_bKeepSave;
            PreviousLoadingSave = ZHM3SaveBase::s_bLoadingSaveGame;
            PreviousSaveCount = ZHM3SaveBase::s_iNumOfSaves;
            for (int i = 0; i < 3; ++i)
                PreviousSaveInfo[i] = ZHM3SaveBase::s_aGameInfo[i];
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            if (const char* tag = g_GlobalCom.GetVal("BuildTag"))
            {
                HadBuildTag = true;
                PreviousBuildTag = tag;
            }
            g_GlobalCom.SetVal("BuildTag", "Retail", CCOM_TYPE_STRING);
            Engine = ZUniMemory::New<StartMissionEngine>();
            SysInterface().m_pEngineData = Engine;
            Engine->m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 16384, 4096, 4096);
            const bool initConfig = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = initConfig;
            SysInterface().m_pConfiguration = Configuration;
            SysInterface().m_pSoundDll = nullptr;
            Owner = ZUniMemory::New<StartMissionGame>();
            Game = &Owner->Game;
            Game->m_LevelLinking.m_sProfile = {};
            // PC GiveDefaultWeapons returns immediately for level 12 outside Hideout.
            Difficulty().m_iCurrentLevel = 12;
            Menus = static_cast<ZHM3MenuElements*>(Game->m_pMenuElements);
            Xml = ZUniMemory::New<ZXMLGUISystem>();
            Xml->InitBaseConRout(&ZXMLGUISystem::ZXMLGUISystem_Producer.m_Data);
            Xml->m_bInsideUpdate = true;
            Xml->m_bUnpauseGame = true;
            Xml->m_CloseWindowParams = {};
            Menus->m_pXMLGUISystem = Xml;
            Game->m_pSoundDef_Effects = nullptr;
            Save = static_cast<ZHM3SaveBase*>(Menus->m_pSaveInterface);
            Save->m_bLoadedSaveGame = false;
            Global = ZUniMemory::New<CGlobalCom>(GlobalStorage, sizeof(GlobalStorage));
            g_pGlobalCOM = Global;
            Element.m_sScene = "MissionFixture/Scene";
        }

        void TearDown() override
        {
            if (Menus)
                Menus->m_pXMLGUISystem = nullptr;
            ZUniMemory::Delete(Xml);
            while (GeomCount)
            {
                auto* geom = Geoms[--GeomCount];
                auto* base = geom->BaseGeom();
                base->m_pParent = nullptr;
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Owner);
            g_pGameData = PreviousGame;
            ZUniMemory::Delete(Configuration);
            SysInterface().m_pConfiguration = nullptr;
            g_pGlobalCOM = &g_GlobalCom;
            ZUniMemory::Delete(Global);
            SysInterface().m_pEngineData = &EngineData();
            ZUniMemory::Delete(Engine);
            ZGeomBuffer::m_Instance = PreviousGeomBuffer;
            ZEventBuffer::m_Instance = PreviousEventBuffer;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            ZHM3SaveBase::s_bKeepSave = PreviousKeepSave;
            ZHM3SaveBase::s_bLoadingSaveGame = PreviousLoadingSave;
            ZHM3SaveBase::s_iNumOfSaves = PreviousSaveCount;
            for (int i = 0; i < 3; ++i)
                ZHM3SaveBase::s_aGameInfo[i] = PreviousSaveInfo[i];
            if (HadBuildTag)
                g_GlobalCom.SetVal("BuildTag", PreviousBuildTag.c_str(), CCOM_TYPE_STRING);
            else
                g_GlobalCom.RemoveVal("BuildTag", 0);
            EngineFixture::TearDown();
        }

        SLevelLinkingDifficulty& Difficulty()
        {
            auto& profile = Game->m_LevelLinking.m_sProfile;
            return profile.m_aDifficulties[profile.m_iDifficulty];
        }
        void Activate()
        {
            Element.Click(static_cast<eZWUserEvents>(Element.m_iActivateButton), 19, Xml);
        }
        template <typename T>
        T* MakeGeom(const char* name, ZGROUP* parent = nullptr)
        {
            auto* base = znew_placement(Engine->m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            geom->m_pGroupFirst = nullptr;
            geom->m_pGroupLast = nullptr;
            geom->m_NrAttachGeom = 0;
            base->m_pParent = parent ? parent->BaseGeom() : nullptr;
            Geoms[GeomCount++] = geom;
            return geom;
        }
        sSuitcaseItem& AddAvailable(int type, uint64_t mask = 0, bool inSuitcase = false)
        {
            auto& item = Difficulty().m_aAvailableItems[Difficulty().m_iNumAvailableItems++];
            item = {};
            item.m_eItemType = type;
            item.m_lUpgradeMask = mask;
            item.m_bInSuitcase = inSuitcase;
            SetSuitcaseCount(SuitcaseCount() + static_cast<int>(inSuitcase));
            return item;
        }
        int SuitcaseCount()
        {
            int count;
            std::memcpy(&count, Game->m_LevelLinking.m_Profile
                + Game->m_LevelLinking.m_sProfile.m_iDifficulty * 0x16F0 + 0x6C, sizeof(count));
            return count;
        }
        void SetSuitcaseCount(int count)
        {
            std::memcpy(Game->m_LevelLinking.m_Profile
                + Game->m_LevelLinking.m_sProfile.m_iDifficulty * 0x16F0 + 0x6C, &count, sizeof(count));
        }
        uint32_t CustomFlag(unsigned int offset)
        {
            uint32_t flag;
            std::memcpy(&flag, reinterpret_cast<const uint8_t*>(
                &Difficulty().m_aLevelStats[Difficulty().m_iCurrentLevel]) + offset, sizeof(flag));
            return flag;
        }
        void PutHardballer(uint64_t mask, bool inSuitcase = true)
        {
            Difficulty().m_iNumAvailableItems = 1;
            auto& item = Difficulty().m_aAvailableItems[0];
            item = {};
            item.m_eItemType = 2;
            item.m_lNumAmmo = 91;
            item.m_lUpgradeMask = mask;
            item.m_lUpgradesAvailable = 0x123456789ABCDEF0ull;
            item.m_bInSuitcase = inSuitcase;
            SetSuitcaseCount(static_cast<int>(inSuitcase));
        }

        bool HadBuildTag = false;
        zstring PreviousBuildTag;
        ZGEOM* Geoms[8]{};
        int GeomCount = 0;
        ZStartMission Element;
        ZGameData* PreviousGame = nullptr;
        ZGeomBuffer* PreviousGeomBuffer = nullptr;
        ZEventBuffer* PreviousEventBuffer = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        bool PreviousKeepSave = false;
        bool PreviousLoadingSave = false;
        int PreviousSaveCount = 0;
        SGameInfo PreviousSaveInfo[3];
        StartMissionEngine* Engine = nullptr;
        CConfiguration* Configuration = nullptr;
        StartMissionGame* Owner = nullptr;
        ZHM3GameData* Game = nullptr;
        ZHM3MenuElements* Menus = nullptr;
        ZXMLGUISystem* Xml = nullptr;
        ZHM3SaveBase* Save = nullptr;
        uint8_t GlobalStorage[0x10000]{};
        CGlobalCom* Global = nullptr;
    };
}

TEST(ZStartMissionLayout, AddsNoFieldsOrVirtualDestructor)
{
    ZStartMission element;
    EXPECT_EQ(sizeof(element), 0xA4u);
    EXPECT_EQ(offsetof(ZStartMission, m_iActivateButton), 0x6Cu);
    EXPECT_EQ(offsetof(ZStartMission, m_sScene), 0x98u);
    EXPECT_TRUE(element.m_sScene.empty());
    EXPECT_EQ(element.m_iActivateButton, 127);
    EXPECT_EQ(element.m_iMoveButton, -1);
    EXPECT_EQ(element.m_pButton, nullptr);
}

TEST(ZStartMissionLayout, PreservesEveryInheritedSlotExceptClick)
{
    ZStartMission derived;
    ZLoadScene base;
    const auto* derivedTable = *reinterpret_cast<const uintptr_t* const*>(&derived);
    const auto* baseTable = *reinterpret_cast<const uintptr_t* const*>(&base);
    for (int slot = 0; slot < 16; ++slot)
    {
        SCOPED_TRACE(slot);
        if (slot == 3)
            EXPECT_NE(derivedTable[slot], baseTable[slot]);
        else
            EXPECT_EQ(derivedTable[slot], baseTable[slot]);
    }
}

TEST(ZStartMissionLayout, UseTestsSceneEmptinessOnly)
{
    ZStartMission element;
    EXPECT_FALSE(element.Use());
    element.m_sScene = "NotAnInstalledMission";
    element.m_bDisable = true;
    EXPECT_TRUE(element.Use());
    element.m_sScene.clear();
    EXPECT_FALSE(element.Use());
}

TEST(ZStartMissionLayout, ReadsInheritedSceneAndNavigatorAttributes)
{
    ZStartMission element;
    StartMissionMenus menus;
    const char* attributes[] = {"Scene", "M05/M05_main", "Text", "Start",
        "Disable", "True", "ReceiveAllInput", "True", "Name", "MissionStart", nullptr};
    element.readParams(attributes, &menus);
    EXPECT_STREQ(element.m_sScene.c_str(), "M05/M05_main");
    EXPECT_STREQ(element.m_sText.c_str(), "Start");
    EXPECT_STREQ(element.GetName(), "MissionStart");
    EXPECT_TRUE(element.m_bDisable);
    EXPECT_TRUE(element.m_bReceiveAllInput);
}

TEST(ZStartMissionLayout, MissingSceneAttributePreservesExistingScene)
{
    ZStartMission element;
    StartMissionMenus menus;
    element.m_sScene = "M04/M04_main";
    const char* attributes[] = {nullptr};
    element.readParams(attributes, &menus);
    EXPECT_STREQ(element.m_sScene.c_str(), "M04/M04_main");
}

TEST_F(StartMissionTest, NonActivationDoesNotPrepareOrLoadMission)
{
    ZHM3SaveBase::s_bKeepSave = true;
    Element.Click(static_cast<eZWUserEvents>(1), 73, nullptr);
    EXPECT_TRUE(ZHM3SaveBase::s_bKeepSave);
    EXPECT_FALSE(Global->Exists("WeaponHashes", 0));
    EXPECT_FALSE(Global->Exists("WeaponHashesCount", 0));
    EXPECT_EQ(Engine->Unloads, 0);
    EXPECT_EQ(Engine->Loads, 0);
}

TEST_F(StartMissionTest, NonActivationStillDelegatesNavigatorFocusMovement)
{
    StartMissionFocus target;
    target.SetName("NextControl");
    const int previousCount = Menus->m_iNumOfGUIBaseType;
    Menus->m_aGUIBaseType[previousCount] = {&target, ZMenuElements::EGUI_ELEMENT};
    ++Menus->m_iNumOfGUIBaseType;
    Element.m_iMoveButton = 11;
    Element.m_sMoveFocus = "NextControl";
    Element.Click(static_cast<eZWUserEvents>(11), 0, nullptr);
    Menus->m_iNumOfGUIBaseType = previousCount;
    EXPECT_EQ(target.Calls, 1);
    EXPECT_TRUE(target.Focus);
    EXPECT_EQ(Engine->Loads, 0);
}

TEST_F(StartMissionTest, RenewsLoadedSaveBeforeLoading)
{
    Save->m_bLoadedSaveGame = true;
    ZHM3SaveBase::s_bKeepSave = false;
    Activate();
    EXPECT_TRUE(ZHM3SaveBase::s_bKeepSave);
    EXPECT_EQ(Engine->Unloads, 1);
    EXPECT_EQ(Engine->Loads, 1);
    EXPECT_STREQ(Engine->LoadedScene.c_str(), "MissionFixture/Scene");
    EXPECT_FALSE(Xml->m_bUnpauseGame);
    EXPECT_TRUE(Xml->m_CloseWindowParams.bCloseWindow);
    EXPECT_TRUE(Xml->m_CloseWindowParams.bCloseAll);
}

TEST_F(StartMissionTest, XmlFactoryCreatesStartMissionWithoutAddingFields)
{
    auto* element = Menus->m_pHM3MenuFactory->GUIElementFactory("StartMission");
    auto* start = dynamic_cast<ZStartMission*>(element);
    ASSERT_NE(start, nullptr);
    EXPECT_EQ(sizeof(*start), sizeof(ZLoadScene));
    EXPECT_FALSE(start->Use());
    ZUniMemory::Delete(start);
}

TEST_F(StartMissionTest, ClearsKeepSaveWhenCurrentSaveWasNotLoaded)
{
    ZHM3SaveBase::s_bKeepSave = true;
    Activate();
    EXPECT_FALSE(ZHM3SaveBase::s_bKeepSave);
}

TEST_F(StartMissionTest, PublishesEmptyWeaponHashesWithNativeComTypes)
{
    Activate();
    int count = -1;
    Global->GetVal("WeaponHashesCount", &count);
    EXPECT_EQ(count, 0);
    const auto* hashes = Global->GetpVal("WeaponHashes", 0);
    const auto* countValue = Global->GetpVal("WeaponHashesCount", 0);
    ASSERT_NE(hashes, nullptr);
    ASSERT_NE(countValue, nullptr);
    EXPECT_EQ(hashes->lType->eComType, CCOM_TYPE_CHAR);
    EXPECT_EQ(countValue->lType->eComType, CCOM_TYPE_INT32);
    // Zero explicit bytes select the native CHAR type's four-byte default size.
    EXPECT_EQ(Global->GetDataLen("WeaponHashes"), 4);
}

TEST_F(StartMissionTest, ConvertsDualHardballerAndPreservesBothUpgradeMasks)
{
    PutHardballer(0xFEDCBA9800001000ull);
    const auto source = Difficulty().m_aAvailableItems[0];
    Activate();
    sSuitcaseItem original;
    EXPECT_FALSE(Game->m_LevelLinking.GetSuitcaseItem(EHM3ItemType::eHM3CustomHardballer, original));
    sSuitcaseItem pickup;
    ASSERT_TRUE(Game->m_LevelLinking.GetSuitcaseItem(EHM3ItemType::eHM3CustomHardballerPickup, pickup));
    EXPECT_EQ(pickup.m_eItemType, 3);
    EXPECT_EQ(pickup.m_lNumAmmo, 36);
    EXPECT_EQ(pickup.m_lUpgradeMask, source.m_lUpgradeMask);
    EXPECT_EQ(pickup.m_lUpgradesAvailable, source.m_lUpgradesAvailable);
    EXPECT_TRUE(pickup.m_bInSuitcase);
}

TEST_F(StartMissionTest, DoesNotConvertHardballerWithoutLowWordDualBit)
{
    PutHardballer(0x0000100000000000ull);
    Activate();
    sSuitcaseItem original;
    EXPECT_TRUE(Game->m_LevelLinking.GetSuitcaseItem(EHM3ItemType::eHM3CustomHardballer, original));
    EXPECT_EQ(original.m_lNumAmmo, 91);
    sSuitcaseItem pickup;
    EXPECT_FALSE(Game->m_LevelLinking.GetSuitcaseItem(EHM3ItemType::eHM3CustomHardballerPickup, pickup));
}

TEST_F(StartMissionTest, DoesNotConvertAvailableHardballerOutsideSuitcase)
{
    PutHardballer(0x1000, false);
    Activate();
    sSuitcaseItem pickup;
    EXPECT_FALSE(Game->m_LevelLinking.GetSuitcaseItem(EHM3ItemType::eHM3CustomHardballerPickup, pickup));
    EXPECT_EQ(Difficulty().m_iNumAvailableItems, 1);
}

TEST_F(StartMissionTest, HonorsConfiguredActivationEvent)
{
    Element.m_iActivateButton = 42;
    Element.Click(static_cast<eZWUserEvents>(127), 0, nullptr);
    EXPECT_EQ(Engine->Loads, 0);
    Activate();
    EXPECT_EQ(Engine->Loads, 1);
}

TEST_F(StartMissionTest, DisabledFlagDoesNotAddANativeClickGuard)
{
    Element.m_bDisable = true;
    Activate();
    EXPECT_EQ(Engine->Loads, 1);
}

TEST_F(StartMissionTest, SuitcaseSelectionIsIdempotentAndPreservesAvailableRecord)
{
    auto& item = AddAvailable(2, 0x123456789ABCDEF0ull);
    item.m_lNumAmmo = 91;
    item.m_lUpgradesAvailable = 0xFEDCBA9876543210ull;
    EXPECT_TRUE(Game->m_LevelLinking.PutItemInSuitcase(EHM3ItemType::eHM3CustomHardballer));
    EXPECT_TRUE(Game->m_LevelLinking.PutItemInSuitcase(EHM3ItemType::eHM3CustomHardballer));
    EXPECT_EQ(SuitcaseCount(), 1);
    EXPECT_TRUE(item.m_bInSuitcase);
    EXPECT_EQ(item.m_lNumAmmo, 91);
    EXPECT_EQ(item.m_lUpgradeMask, 0x123456789ABCDEF0ull);
    EXPECT_EQ(item.m_lUpgradesAvailable, 0xFEDCBA9876543210ull);
    EXPECT_EQ(Global->GetDataLen("dataProfile"), 24208);
    EXPECT_EQ(Game->m_LevelLinking.m_pCom, Global);
}

TEST_F(StartMissionTest, SuitcaseRemovalIsIdempotentAndKeepsAvailableEntry)
{
    auto& item = AddAvailable(2, 0xFEDCBA9876543210ull, true);
    EXPECT_TRUE(Game->m_LevelLinking.RemoveItemFromSuitcase(EHM3ItemType::eHM3CustomHardballer));
    EXPECT_TRUE(Game->m_LevelLinking.RemoveItemFromSuitcase(EHM3ItemType::eHM3CustomHardballer));
    EXPECT_FALSE(item.m_bInSuitcase);
    EXPECT_EQ(SuitcaseCount(), 0);
    EXPECT_EQ(Difficulty().m_iNumAvailableItems, 1);
    EXPECT_EQ(item.m_lUpgradeMask, 0xFEDCBA9876543210ull);
}

TEST_F(StartMissionTest, MissingSuitcaseMutationDoesNotPublishProfile)
{
    EXPECT_FALSE(Game->m_LevelLinking.PutItemInSuitcase(EHM3ItemType::eHM3CustomHardballer));
    EXPECT_FALSE(Game->m_LevelLinking.RemoveItemFromSuitcase(EHM3ItemType::eHM3CustomHardballer));
    EXPECT_FALSE(Global->Exists("dataProfile", 0));
    EXPECT_EQ(SuitcaseCount(), 0);
}

TEST_F(StartMissionTest, SuitcaseMutationSelectsCurrentDifficultyAndFirstMatchingType)
{
    AddAvailable(2, 0, true);
    Game->m_LevelLinking.m_sProfile.m_iDifficulty = 3;
    AddAvailable(2);
    AddAvailable(2, 0, true);
    EXPECT_TRUE(Game->m_LevelLinking.RemoveItemFromSuitcase(EHM3ItemType::eHM3CustomHardballer));
    EXPECT_FALSE(Difficulty().m_aAvailableItems[0].m_bInSuitcase);
    EXPECT_TRUE(Difficulty().m_aAvailableItems[1].m_bInSuitcase);
    EXPECT_EQ(SuitcaseCount(), 1);
    EXPECT_TRUE(Game->m_LevelLinking.m_sProfile.m_aDifficulties[0].m_aAvailableItems[0].m_bInSuitcase);
}

TEST_F(StartMissionTest, SuitcaseIteratorFiltersRestartsAndSharesItsNativeCursor)
{
    AddAvailable(38);
    AddAvailable(266, 0, true);
    AddAvailable(300);
    AddAvailable(51, 0, true);
    auto& linking = Game->m_LevelLinking;
    sSuitcaseItem item{};
    EXPECT_EQ(offsetof(ZLevelLinking, m_iSuitcaseIterator), 0x5E98u);
    ASSERT_TRUE(linking.GetFirstSuitcaseItem(item));
    EXPECT_EQ(item.m_eItemType, 266);
    EXPECT_EQ(linking.m_iSuitcaseIterator, 2);
    ASSERT_TRUE(linking.GetNextSuitcaseItem(item));
    EXPECT_EQ(item.m_eItemType, 51);
    EXPECT_EQ(linking.m_iSuitcaseIterator, 4);
    EXPECT_FALSE(linking.GetNextSuitcaseItem(item));
    EXPECT_EQ(item.m_eItemType, 51);
    ASSERT_TRUE(linking.GetFirstSuitcaseItem(item, true, true));
    EXPECT_EQ(item.m_eItemType, 38);
    ASSERT_TRUE(linking.GetNextSuitcaseItem(item, true));
    EXPECT_EQ(item.m_eItemType, 266);
}

TEST_F(StartMissionTest, ExhaustedFilteredScanDoesNotCommitItsLocalCursorOrTouchOutput)
{
    AddAvailable(38);
    AddAvailable(266);
    auto& linking = Game->m_LevelLinking;
    linking.m_iSuitcaseIterator = 1;
    sSuitcaseItem item{};
    item.m_eItemType = 12345;
    EXPECT_FALSE(linking.GetNextSuitcaseItem(item));
    EXPECT_EQ(linking.m_iSuitcaseIterator, 1);
    EXPECT_EQ(item.m_eItemType, 12345);
    linking.WriteGlobals();
    EXPECT_EQ(Global->GetDataLen("dataProfile"), 24208);
    EXPECT_EQ(sizeof(linking), 0x5EA0u);
}

TEST_F(StartMissionTest, DefaultWeaponsAtTrainingSelectOnlyFirstThreeUnconditionalTypes)
{
    Difficulty().m_iCurrentLevel = 0;
    const int types[] = {38, 266, 300, 51, 54, 8, 9};
    for (int type : types)
        AddAvailable(type);
    ZHM3GameData::GiveDefaultWeapons();
    for (int i = 0; i < 7; ++i)
        EXPECT_EQ(Difficulty().m_aAvailableItems[i].m_bInSuitcase, i < 3);
    EXPECT_EQ(SuitcaseCount(), 3);
}

TEST_F(StartMissionTest, DefaultWeaponsInHideoutSelectAllSevenEvenAtTraining)
{
    Difficulty().m_iCurrentLevel = 0;
    Engine->SceneName = "Levels/hIdEoUt/Hideout_Main";
    const int types[] = {38, 266, 300, 51, 54, 8, 9};
    for (int type : types)
        AddAvailable(type);
    ZHM3GameData::GiveDefaultWeapons();
    for (int i = 0; i < 7; ++i)
        EXPECT_TRUE(Difficulty().m_aAvailableItems[i].m_bInSuitcase);
    EXPECT_EQ(SuitcaseCount(), 7);
}

TEST_F(StartMissionTest, DefaultWeaponsAtFinalLevelOutsideHideoutHaveNoSideEffects)
{
    AddAvailable(38);
    ZHM3GameData::GiveDefaultWeapons();
    EXPECT_FALSE(Difficulty().m_aAvailableItems[0].m_bInSuitcase);
    EXPECT_FALSE(Global->Exists("dataProfile", 0));
}

TEST_F(StartMissionTest, DefaultOptionalEquipmentUsesFullNativeUpgradeMasks)
{
    Difficulty().m_iCurrentLevel = 1;
    AddAvailable(265, 0x100000000ull);
    AddAvailable(267, 32);
    AddAvailable(174, 8);
    ZHM3GameData::GiveDefaultWeapons();
    EXPECT_FALSE(Difficulty().m_aAvailableItems[0].m_bInSuitcase);
    EXPECT_TRUE(Difficulty().m_aAvailableItems[1].m_bInSuitcase);
    EXPECT_TRUE(Difficulty().m_aAvailableItems[2].m_bInSuitcase);
    EXPECT_EQ(SuitcaseCount(), 2);
}

TEST_F(StartMissionTest, DemoTrainingAddsUpgradeBitToBothMasksWithoutReplacingOtherBits)
{
    Difficulty().m_iCurrentLevel = 0;
    auto& item = AddAvailable(266, 0x1234567800000001ull);
    item.m_lUpgradesAvailable = 0xABCDEF0100000004ull;
    g_GlobalCom.SetVal("BuildTag", "dEmO", CCOM_TYPE_STRING);
    ZHM3GameData::GiveDefaultWeapons();
    EXPECT_EQ(item.m_lUpgradeMask, 0x1234567800000003ull);
    EXPECT_EQ(item.m_lUpgradesAvailable, 0xABCDEF0100000006ull);
    EXPECT_TRUE(item.m_bInSuitcase);
    EXPECT_EQ(Difficulty().m_iNumAvailableItems, 1);
}

TEST_F(StartMissionTest, MissingCustomWeaponsRetainNativePreviousMaskForStats)
{
    Difficulty().m_iCurrentLevel = 1;
    AddAvailable(2, 0x200, true);
    AddAvailable(5, 0, true);
    AddAvailable(6, 0x400, true);
    ZHM3GameData::GiveDefaultWeapons();
    EXPECT_EQ(CustomFlag(0xFC), 1u);
    EXPECT_EQ(CustomFlag(0xF8), 1u);
    EXPECT_EQ(CustomFlag(0x108), 0u);
    EXPECT_EQ(CustomFlag(0x104), 1u);
}

TEST_F(StartMissionTest, CustomShotgunOverwritesSameNativeStatWordAsAssaultRifle)
{
    Difficulty().m_iCurrentLevel = 1;
    AddAvailable(6, 0x200, true);
    AddAvailable(7, 0, true);
    ZHM3GameData::GiveDefaultWeapons();
    EXPECT_EQ(CustomFlag(0x104), 0u);
    EXPECT_EQ(CustomFlag(0xF8), 0u);
    EXPECT_EQ(CustomFlag(0xFC), 0u);
}

TEST_F(StartMissionTest, MissingWeaponsGroupResetsOutputCountAndExhaustsSuitcaseCursor)
{
    AddAvailable(2, 0, true);
    Game->m_LevelLinking.m_iSuitcaseIterator = 17;
    int count = 81;
    uint32_t hashes[4] = {1, 2, 3, 4};
    const ZGameData& gameInterface = *Game;
    gameInterface.GetSuitcaseWeaponPrims(count, hashes);
    EXPECT_EQ(count, 0);
    EXPECT_EQ(hashes[0], 1u);
    EXPECT_EQ(hashes[3], 4u);
    EXPECT_EQ(Game->m_LevelLinking.m_iSuitcaseIterator, 1);
}

TEST_F(StartMissionTest, PrimitiveHashesNormalizeSlashesTrimPrefixAndPreserveCase)
{
    auto* weapon = MakeGeom<StartMissionWeapon>("prefix/WeApOnS.ZiP/Pistol");
    weapon->BaseGeom()->m_lPrim = 123;
    int count = 0;
    uint32_t hashes[4] = {0, 0, 0xDEADBEEF, 0xCAFEBABE};
    Game->GetAllPrims(weapon, count, hashes);
    EXPECT_EQ(count, 2);
    EXPECT_EQ(hashes[0], 0x767D6731u);
    EXPECT_EQ(hashes[1], 0xDAE7A723u);
    EXPECT_EQ(hashes[2], 0xDEADBEEFu);
    EXPECT_EQ(hashes[3], 0xCAFEBABEu);
}

TEST_F(StartMissionTest, PrimitiveCollectionIgnoresZeroPrimitivesWithoutChangingOutput)
{
    auto* group = MakeGeom<StartMissionWeapon>("no_resource_archive_required_for_zero_prim");
    int count = 2;
    uint32_t hashes[4] = {1, 2, 3, 4};
    Game->GetAllPrims(group, count, hashes);
    EXPECT_EQ(count, 2);
    EXPECT_EQ(hashes[2], 3u);
}

TEST_F(StartMissionTest, SuitcaseCollectorIncludesMatchingWeaponAndAmmoTemplate)
{
    struct IdentityGuard
    {
        IdentityGuard() : Id(ZItemTemplateWeapon::m_Id), Mask(ZItemTemplateWeapon::m_Mask)
        {
            ZItemTemplateWeapon::m_Id = 0x7FFC0001u;
            ZItemTemplateWeapon::m_Mask = 0xFFFFFFFFu;
        }
        ~IdentityGuard() { ZItemTemplateWeapon::m_Id = Id; ZItemTemplateWeapon::m_Mask = Mask; }
        uint32_t Id;
        uint32_t Mask;
    } identity;
    auto* root = MakeGeom<StartMissionScanGroup>("weapons.zip");
    auto* weapon = MakeGeom<StartMissionWeapon>("Custom_Pistol", root);
    auto* ammo = MakeGeom<StartMissionAmmo>("Ammo", root);
    weapon->BaseGeom()->m_lPrim = 123;
    ammo->BaseGeom()->m_lPrim = 124;
    weapon->Ammo = ammo;
    root->Nodes[0] = weapon->BaseGeom();
    root->NodeCount = 1;
    Engine->GetSceneCom()->SetVal("WeaponsGroup", root->GetRef(), CCOM_TYPE_REF);
    AddAvailable(2, 0, true);
    AddAvailable(4, 0, true);
    int count = 99;
    uint32_t hashes[6] = {0, 0, 0, 0, 0xDEADBEEF, 0xCAFEBABE};
    Game->GetSuitcaseWeaponPrims(count, hashes);
    EXPECT_EQ(count, 4);
    EXPECT_EQ(hashes[0], 0x3A494B09u);
    EXPECT_EQ(hashes[1], 0x9AB2FDC9u);
    EXPECT_EQ(hashes[2], 0x0F0F6D23u);
    EXPECT_EQ(hashes[3], 0x7792E1CEu);
    EXPECT_EQ(hashes[4], 0xDEADBEEFu);
    EXPECT_EQ(weapon->AmmoQueries, 1);
    EXPECT_EQ(Game->m_LevelLinking.m_iSuitcaseIterator, 2);

    Activate();
    int publishedCount = -1;
    Global->GetVal("WeaponHashesCount", &publishedCount);
    EXPECT_EQ(publishedCount, 4);
    ASSERT_EQ(Global->GetDataLen("WeaponHashes"), 16);
    uint32_t published[4]{};
    Global->GetVal(reinterpret_cast<char*>(published), "WeaponHashes", 0);
    EXPECT_EQ(std::memcmp(published, hashes, sizeof(published)), 0);

    Difficulty().m_aAvailableItems[0].m_bInSuitcase = false;
    count = 99;
    Game->GetSuitcaseWeaponPrims(count, hashes);
    EXPECT_EQ(count, 0);
    EXPECT_EQ(weapon->AmmoQueries, 2);
}

TEST_F(StartMissionTest, PrimitiveOutsideWeaponsArchiveRetainsNativeOutOfRangeFailure)
{
    auto* weapon = MakeGeom<StartMissionWeapon>("OtherArchive/Pistol");
    weapon->BaseGeom()->m_lPrim = 123;
    int count = 0;
    uint32_t hashes[2] = {123, 456};
    EXPECT_THROW(Game->GetAllPrims(weapon, count, hashes), std::out_of_range);
    EXPECT_EQ(count, 0);
    EXPECT_EQ(hashes[0], 123u);
}

TEST_F(StartMissionTest, NoCurrentLevelStillSelectsDefaultsButDoesNotWriteLevelStats)
{
    Difficulty().m_iCurrentLevel = -1;
    std::memset(Difficulty().m_aLevelStats, 0xA5, sizeof(Difficulty().m_aLevelStats));
    const auto before = Difficulty().m_aLevelStats[0];
    AddAvailable(38);
    ZHM3GameData::GiveDefaultWeapons();
    EXPECT_TRUE(Difficulty().m_aAvailableItems[0].m_bInSuitcase);
    EXPECT_EQ(std::memcmp(&before, &Difficulty().m_aLevelStats[0], sizeof(before)), 0);
}

TEST_F(StartMissionTest, DemoOutsideTrainingDoesNotApplyTrainingUpgrade)
{
    Difficulty().m_iCurrentLevel = 1;
    auto& item = AddAvailable(266, 1);
    item.m_lUpgradesAvailable = 4;
    g_GlobalCom.SetVal("BuildTag", "Demo", CCOM_TYPE_STRING);
    ZHM3GameData::GiveDefaultWeapons();
    EXPECT_EQ(item.m_lUpgradeMask, 1u);
    EXPECT_EQ(item.m_lUpgradesAvailable, 4u);
}
