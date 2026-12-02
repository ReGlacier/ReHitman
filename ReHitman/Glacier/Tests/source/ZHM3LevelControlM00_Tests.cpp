#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM00.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace
{
    using namespace Glacier;
    using Hitman::ZHM3LevelControl;
    using Hitman::ZHM3LevelControlM00;

    static_assert(sizeof(ZHM3LevelControlM00) == 0x6B8);
    static_assert(sizeof(Hitman::M00Data) == 0x38);

    // Match M13's real, zero-backed game-data fixture and menu ownership cleanup.
    struct M00Game
    {
        M00Game() : Bytes{} { znew_placement(&Game); }
        ~M00Game()
        {
            auto* menus = static_cast<Hitman::ZHM3MenuElements*>(Game.m_pMenuElements);
            auto*& stats = menus->m_pHM3MenuFactory->m_pOnlineLevelStats;
            ZUniMemory::Delete(static_cast<Hitman::ZOnlineLevelStats*>(stats));
            stats = nullptr;
            for (int i = 0; i < menus->m_iNumOfMenuFactories; ++i)
            {
                auto*& factory = menus->m_apMenuFactory[i];
                if (factory != menus->m_pStandardFactory && factory != menus->m_pHM3MenuFactory)
                {
                    ZUniMemory::Delete(static_cast<Hitman::ZOnlineElements*>(factory));
                    factory = nullptr;
                }
            }
            Game.~ZHM3GameData();
        }
        union { unsigned char Bytes[sizeof(Hitman::ZHM3GameData)]; Hitman::ZHM3GameData Game; };
    };

    struct M00Storage
    {
        M00Storage() : Bytes{}
        {
            znew_placement(&Level);
            Level.InitBaseConRout(&ZHM3LevelControlM00::ZHM3LevelControlM00_Producer.m_Data);
        }
        ~M00Storage()
        {
            Level.End();
            // PC intentionally leaves these allocations alive; only the fixture owns cleanup.
            uint32_t index = 0;
            while (auto* entry = Level.m_TutorialsHintsShown.Next(&index))
                ZUniMemory::Free(const_cast<char*>(entry->m_Key));
            ZUniMemory::Delete(Level._StoredData);
            Level._StoredData = nullptr;
            Level.~ZHM3LevelControlM00();
        }
        union { unsigned char Bytes[sizeof(ZHM3LevelControlM00)]; ZHM3LevelControlM00 Level; };
    };

    class ZHM3LevelControlM00Test : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousInstance = ZHM3LevelControlM00::m_pInstance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            FrameReady = g_hFrameReady;
            SoundReady = g_hSoundEngineReady;
            Processed = g_hCmdFrameProcessed;
            g_hFrameReady = g_hSoundEngineReady = g_hCmdFrameProcessed = nullptr;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().m_pSoundDll = nullptr;
            const bool init = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = init;
            SysInterface().m_pConfiguration = Configuration;
            Events = ZUniMemory::New<ZEventBuffer>(4096);
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            Owner = ZUniMemory::New<M00Game>();
            // Hint callbacks must work without OSD, locale resources, scene or Hitman.
            Owner->Game.m_OSD = nullptr;
            Control = ZUniMemory::New<M00Storage>();
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Control);
            ZHM3LevelControlM00::m_pInstance = PreviousInstance;
            Owner->Game.m_LevelControl = nullptr;
            ZUniMemory::Delete(Owner);
            g_pGameData = PreviousGame;
            ZUniMemory::Delete(Events);
            ZEventBuffer::m_Instance = PreviousEvents;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            if (g_hFrameReady) CloseHandle(g_hFrameReady);
            if (g_hSoundEngineReady) CloseHandle(g_hSoundEngineReady);
            if (g_hCmdFrameProcessed) CloseHandle(g_hCmdFrameProcessed);
            g_hFrameReady = FrameReady;
            g_hSoundEngineReady = SoundReady;
            g_hCmdFrameProcessed = Processed;
        }
        void ExpectHint(const char* id)
        {
            const auto* entry = Control->Level.m_TutorialsHintsShown.Find(&id);
            ASSERT_NE(entry, nullptr) << id;
            EXPECT_STREQ(entry->m_Key, id);
            EXPECT_EQ(entry->m_Value, 1);
        }
        M00Storage* Control = nullptr;
        M00Game* Owner = nullptr;
        ZEventBuffer* Events = nullptr;
        CConfiguration* Configuration = nullptr;
        ZGameData* PreviousGame = nullptr;
        ZHM3LevelControlM00* PreviousInstance = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDirectRef = 0;
        bool PreviousLock = false;
        HANDLE FrameReady = nullptr, SoundReady = nullptr, Processed = nullptr;
    };
}

TEST(ZHM3LevelControlM00Metadata, RegistersBothFactoryAliasesWithPcSizeAndRouting)
{
    const auto* qualified = ZBaseConRout::GetFactory().Find("ZBoxPrimitive_LevelControlM00");
    const auto* shortName = ZBaseConRout::GetFactory().Find("LevelControlM00");
    ASSERT_NE(qualified, nullptr);
    ASSERT_NE(shortName, nullptr);
    for (const auto* producer : {qualified, shortName})
    {
        EXPECT_EQ(producer->Size(), 0x6B8u);
        EXPECT_EQ(producer->RoutCases(), 0x130u);
        EXPECT_EQ(producer->m_lPrio, 1);
        EXPECT_STREQ(producer->RoutName(), "LevelControlM00");
    }
}

TEST(ZHM3LevelControlM00Metadata, InfoPreservesAll29PropertyTypesOffsetsFiltersAndOrder)
{
    const auto& info = ZHM3LevelControlM00::Properties();
    EXPECT_EQ(&info, &ZHM3LevelControlM00::Info);
    EXPECT_EQ(info.Super, &ZHM3LevelControl::Info);
    EXPECT_EQ(info.Name, nullptr);

    using namespace RTP::VirtualTables;
    struct Property { uintptr_t Offset; unsigned Filter; const void* Type; };
    // Complete-object PC offsets; descriptors exclude the serializable subobject delta.
    const Property expected[]{
        {0x5F8, 2, &Data_bool},
        {0x5FC, 1, &Data_REFTAB}, {0x618, 1, &Data_REFTAB}, {0x634, 1, &Data_REFTAB},
        {0x650, 1, &Data_ZGEOMREF}, {0x654, 1, &Data_ZGEOMREF},
        {0x664, 2, &Data_bool}, {0x665, 2, &Data_bool},
        {0x668, 2, &Data_float}, {0x66C, 2, &Data_float},
        {0x670, 2, &Data_float}, {0x674, 2, &Data_float},
        {0x678, 1, &Data_ZGEOMREF}, {0x67C, 1, &Data_ZGEOMREF},
        {0x680, 1, &Data_ZGEOMREF}, {0x688, 1, &Data_ZGEOMREF}, {0x68C, 1, &Data_ZGEOMREF},
        {0x31C, 1, &Data_REFTAB32}, {0x038, 1, &Data_ZSDOwner},
        {0x3C8, 1, &Data_REFTAB32}, {0x520, 1, &Data_ZGEOMREF},
        {0x524, 1, &Data_REFTAB32}, {0x5D4, 1, &Data_ZGEOMREF},
        {0x6A0, 1, &Data_ZGEOMREF}, {0x6A4, 1, &Data_ZGEOMREF},
        {0x6A8, 1, &Data_ZGEOMREF}, {0x6AC, 1, &Data_ZGEOMREF},
        {0x6B0, 1, &Data_ZGEOMREF}, {0x6B4, 1, &Data_ZGEOMREF}
    };
    static_assert(sizeof(expected) / sizeof(expected[0]) == 29);
    const auto delta = RTP::SerializableSubobjectDelta<ZHM3LevelControlM00>();
    EXPECT_EQ(delta, 4u);
    auto* node = info.First;
    for (const auto& property : expected)
    {
        SCOPED_TRACE(property.Offset);
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, property.Filter);
        const void* type = nullptr;
        uintptr_t offset = 0;
        const auto* bytes = reinterpret_cast<const unsigned char*>(node);
        std::memcpy(&type, bytes + offsetof(RTP::ZDataProperty<int>, m_VirtualTable), sizeof(type));
        std::memcpy(&offset, bytes + offsetof(RTP::ZDataProperty<int>, m_Offset), sizeof(offset));
        EXPECT_EQ(type, property.Type);
        EXPECT_EQ(offset, property.Offset - delta);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr); // Reject extra nodes and cycles after the expected tail.
}

TEST_F(ZHM3LevelControlM00Test, VirtualPropertiesAndInstanceReferToM00)
{
    ZHM3LevelControl& base = Control->Level;
    EXPECT_EQ(&base.GetProperties(), &ZHM3LevelControlM00::Info);
    EXPECT_EQ(ZHM3LevelControlM00::m_pInstance, &Control->Level);
    EXPECT_EQ(Owner->Game.m_LevelControl, &base);
    ASSERT_NE(Control->Level._p, nullptr);
    ASSERT_NE(Control->Level._StoredData, nullptr);
    EXPECT_NE(Control->Level._p, Control->Level._StoredData);
}

TEST_F(ZHM3LevelControlM00Test, HintWithoutOsdCopiesIdAndDeduplicatesByContentAcrossModes)
{
    auto& level = Control->Level;
    ASSERT_EQ(Owner->Game.m_OSD, nullptr);
    ASSERT_EQ(level.m_TutorialsHintsShown.Count(), 0u);
    char id[] = "34_Snipe";
    level.ShowTutorialHint(id, true);
    const char* lookup = "34_Snipe";
    auto* entry = level.m_TutorialsHintsShown.Find(&lookup);
    ASSERT_NE(entry, nullptr);
    EXPECT_NE(entry->m_Key, static_cast<const char*>(id));
    const char* stored = entry->m_Key;
    id[0] = 'X';
    ExpectHint("34_Snipe");
    level.ShowTutorialHint(lookup, false, true);
    level.ShowTutorialHint(lookup, true, false);
    // Duplicate splash must return before localization even without locale services.
    level.ShowTutorialSplash(lookup, true, true, 6);
    EXPECT_EQ(level.m_TutorialsHintsShown.Count(), 1u);
    entry = level.m_TutorialsHintsShown.Find(&lookup);
    ASSERT_NE(entry, nullptr);
    EXPECT_EQ(entry->m_Key, stored);
    level.ShowTutorialHint("H29_Snipe", false);
    ExpectHint("H29_Snipe");
    EXPECT_EQ(level.m_TutorialsHintsShown.Count(), 2u);
}

TEST_F(ZHM3LevelControlM00Test, SniperBombAndSyringeCallbacksRecordExactHintsOnlyOnce)
{
    ZHM3LevelControl& base = Control->Level;
    for (int repeat = 0; repeat < 2; ++repeat)
    {
        base.OnHitmanUnpackSniper();
        base.OnHitmanPlacedBomb();
        base.OnHitmanUseSyringeOnItem(nullptr);
        for (const char* id : {"34_Snipe", "H29_Snipe", "H40_BlowBomb", "48_BombController", "H50_HideInCloset2"})
            ExpectHint(id);
        EXPECT_EQ(Control->Level.m_TutorialsHintsShown.Count(), 5u);
    }
}

TEST_F(ZHM3LevelControlM00Test, CloseInventoryConsumesGateFlagAndLeavesOtherStateAlone)
{
    auto& level = Control->Level;
    ZHM3LevelControl& base = level;
    level._p->m_bAtGate = false;
    level._p->m_iTestersHidden = 7;
    base.OnHitmanCloseInventory();
    EXPECT_EQ(level.m_TutorialsHintsShown.Count(), 0u);
    level._p->m_bAtGate = true;
    base.OnHitmanCloseInventory();
    EXPECT_FALSE(level._p->m_bAtGate);
    ExpectHint("H03_EnterTheShop");
    EXPECT_EQ(level.m_TutorialsHintsShown.Count(), 1u);
    base.OnHitmanCloseInventory();
    level._p->m_bAtGate = true;
    base.OnHitmanCloseInventory();
    EXPECT_FALSE(level._p->m_bAtGate);
    EXPECT_EQ(level.m_TutorialsHintsShown.Count(), 1u);
    EXPECT_EQ(level._p->m_iTestersHidden, 7);
}

TEST_F(ZHM3LevelControlM00Test, PickupAndDisarmCallbacksPrioritizeHolsterOverPsychoBobClimb)
{
    auto& level = Control->Level;
    ZHM3LevelControl& base = level;
    level._p->m_bShowHolsterGunHint = false;
    level._p->m_bPsychoBobDead = false;
    level._p->m_bPsychoBobHasGun = true;
    base.OnHitmanPickupItem(nullptr);
    base.OnHitmanPickupWeapon(nullptr);
    base.OnHitmanDisarmNPC(nullptr);
    EXPECT_EQ(level.m_TutorialsHintsShown.Count(), 0u);
    level._p->m_bShowHolsterGunHint = true;
    level._p->m_bPsychoBobDead = true;
    base.OnHitmanPickupItem(nullptr);
    ExpectHint("53_HolsterWeapon");
    ExpectHint("H14_HolsterThePistol");
    EXPECT_EQ(level.m_TutorialsHintsShown.Count(), 2u);
    base.OnHitmanPickupWeapon(nullptr);
    base.OnHitmanDisarmNPC(nullptr);
    EXPECT_EQ(level.m_TutorialsHintsShown.Count(), 2u);
    level._p->m_bShowHolsterGunHint = false;
    base.OnHitmanPickupWeapon(nullptr);
    ExpectHint("12_Climb");
    ExpectHint("H07_Climb");
    EXPECT_EQ(level.m_TutorialsHintsShown.Count(), 4u);
    base.OnHitmanPickupItem(nullptr);
    base.OnHitmanDisarmNPC(nullptr);
    EXPECT_EQ(level.m_TutorialsHintsShown.Count(), 4u);
    EXPECT_FALSE(level._p->m_bShowHolsterGunHint);
    EXPECT_TRUE(level._p->m_bPsychoBobDead);
    EXPECT_TRUE(level._p->m_bPsychoBobHasGun);
}

TEST_F(ZHM3LevelControlM00Test, SafeCallbackEarlyOutsDoNotRequireSceneOrItems)
{
    auto& level = Control->Level;
    ZHM3LevelControl& base = level;
    EXPECT_TRUE(base.CanHitmanFiberWireTarget(nullptr));
    level._p->m_iTestersHidden = 7;
    base.HitmanDropDeadBody(0, 4); // Reason 4 must return before resolving the actor REF.
    EXPECT_EQ(level._p->m_iTestersHidden, 7);
    base.OnHitmanHideInCloset(nullptr); // Only exactly 100 hidden testers sends a scene command.
    level._p->m_bShowHolsterGunHint = true;
    base.OnHitmanPutWeaponRightHandItem(nullptr);
    EXPECT_TRUE(level._p->m_bShowHolsterGunHint);
    EXPECT_EQ(level.m_TutorialsHintsShown.Count(), 0u);
}
