#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM13.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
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
    using Hitman::ZHM3LevelControlM13;
    using Hitman::ZPodiumController;

    static_assert(sizeof(ZHM3LevelControlM13) == 0x668);
    static_assert(sizeof(ZPodiumController) == 0x30);

    // As in DifficultySettings_Tests: construct real game data over zero-backed
    // storage, and release the two menu allocations not owned by its destructors.
    struct M13Game
    {
        M13Game() : Bytes{} { znew_placement(&Game); }
        ~M13Game()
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

    template <typename T>
    struct M13Storage
    {
        explicit M13Storage(unsigned char poison) : Bytes{}
        {
            // Do not poison the base's property-owned containers or event metadata.
            std::memset(Bytes + 0x5D8, poison, sizeof(ZHM3LevelControlM13) - 0x5D8);
            znew_placement(&Level);
            Level.InitBaseConRout(&ZHM3LevelControlM13::ZHM3LevelControlM13_Producer.m_Data);
        }
        ~M13Storage()
        {
            Level.End(); // The base owns its music controller until End, not destruction.
            Level.~T();
        }
        union { unsigned char Bytes[sizeof(T)]; T Level; };
    };

    class M13TailProbe final : public ZHM3LevelControlM13
    {
    public:
        void OnHitmanHideInCloset(ZGEOM* geom) override { Seen = geom; ++Calls; }
        ZGEOM* Seen = nullptr;
        unsigned Calls = 0;
    };

    class ZHM3LevelControlM13Test : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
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
            // No geoms, scene, Hitman, render or sound services are needed.
            Events = ZUniMemory::New<ZEventBuffer>(4096);
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            Owner = ZUniMemory::New<M13Game>();
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Control);
            ZUniMemory::Delete(Probe);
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
        ZHM3LevelControlM13& Create(unsigned char poison = 0xA5)
        {
            Control = ZUniMemory::New<M13Storage<ZHM3LevelControlM13>>(poison);
            return Control->Level;
        }
        M13Storage<ZHM3LevelControlM13>* Control = nullptr;
        M13Storage<M13TailProbe>* Probe = nullptr;
        M13Game* Owner = nullptr;
        ZEventBuffer* Events = nullptr;
        CConfiguration* Configuration = nullptr;
        ZGameData* PreviousGame = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDirectRef = 0;
        bool PreviousLock = false;
        HANDLE FrameReady = nullptr, SoundReady = nullptr, Processed = nullptr;
    };

    void ExpectBytes(const void* object, size_t offset, size_t size, unsigned char expected)
    {
        const auto* bytes = static_cast<const unsigned char*>(object);
        for (size_t i = 0; i < size; ++i)
            EXPECT_EQ(bytes[offset + i], expected) << "offset " << offset + i;
    }
}

TEST_F(ZHM3LevelControlM13Test, ConstructorMatchesPcResetWithoutClearingPropertyOwnedState)
{
    // PC 0x6CA300: use both patterns so zero-filled allocation cannot hide omissions.
    for (unsigned char poison : {0xA5, 0x5A})
    {
        SCOPED_TRACE(static_cast<unsigned>(poison));
        auto& level = Create(poison);
        EXPECT_EQ(Owner->Game.m_LevelControl, &level);
        EXPECT_FALSE(level.m_bTriggerHumanShield);
        EXPECT_FALSE(level.m_bHitmanRevived);
        EXPECT_TRUE(level.m_bFirstFrame);
        EXPECT_FALSE(level.m_bHitmanLeftTable);
        EXPECT_FALSE(level.m_bMissionComplete);
        EXPECT_EQ(level.m_iDeathToll, 0);
        EXPECT_FLOAT_EQ(level.m_fLevelCompleteTime, -1.0f);
        EXPECT_FLOAT_EQ(level.m_vPreviousMoveSpeed.x, 0.0f);
        EXPECT_FLOAT_EQ(level.m_vPreviousMoveSpeed.y, 0.0f);
        EXPECT_FLOAT_EQ(level.m_vPreviousMoveSpeed.z, 0.0f);
        EXPECT_EQ(level.m_podiumControl.m_fMoveEndTime.secs, 0);
        ExpectBytes(&level, 0x5DC, 8, poison); // table / trap-door references
        ExpectBytes(&level, 0x5E8, 16, poison); // times, sound and boost belong to Init
        ExpectBytes(&level, 0x604, 24, poison); // actor / cutscene references
        ExpectBytes(&level, 0x628, 1, poison); // table-moving belongs to Init
        ExpectBytes(&level, 0x62C, 12, poison); // M13's shadow PF pointers
        ExpectBytes(&level, 0x638, 10, poison); // podium bindings and flags belong to Init
        ExpectBytes(&level, 0x648, 5, poison); // trap-door pointer and closed flag
        auto& base = static_cast<ZHM3LevelControl&>(level);
        EXPECT_EQ(base.m_pPFCollection, nullptr);
        EXPECT_EQ(base.m_pPF, nullptr);
        EXPECT_EQ(base.m_pPFSet, nullptr);
        EXPECT_NE(&base.m_pPFCollection, &level.m_pPFCollection);
        EXPECT_NE(&base.m_pPF, &level.m_pPF);
        EXPECT_NE(&base.m_pPFSet, &level.m_pPFSet);
        ZUniMemory::Delete(Control);
        Control = nullptr;
        Owner->Game.m_LevelControl = nullptr;
    }
}

TEST(ZHM3LevelControlM13Metadata, RegistersPcSizeParentAndAll26PropertiesInOrder)
{
    const auto* qualified = ZBaseConRout::GetFactory().Find("ZBoxPrimitive_LevelControlM13");
    const auto* shortName = ZBaseConRout::GetFactory().Find("LevelControlM13");
    ASSERT_NE(qualified, nullptr);
    ASSERT_NE(shortName, nullptr);
    for (const auto* producer : {qualified, shortName})
    {
        EXPECT_EQ(producer->Size(), 0x668u);
        EXPECT_EQ(producer->RoutCases(), 0x130u);
        EXPECT_EQ(producer->m_lPrio, 1);
        EXPECT_STREQ(producer->RoutName(), "LevelControlM13");
    }
    const auto& info = ZHM3LevelControlM13::Properties();
    EXPECT_EQ(&info, &ZHM3LevelControlM13::Info);
    EXPECT_EQ(info.Super, &ZHM3LevelControl::Info);
    EXPECT_STREQ(info.Name, "LevelControlM13");

    using namespace RTP::VirtualTables;
    struct Property { uintptr_t Offset; unsigned Filter; const void* Type; };
    // Absolute PC object offsets, not the PC descriptors' vptr-excluded offsets.
    const Property expected[]{
        {0x31C, 1, &Data_REFTAB32}, {0x3C8, 1, &Data_REFTAB32},
        {0x038, 1, &Data_ZSDOwner}, {0x520, 1, &Data_ZGEOMREF},
        {0x524, 1, &Data_REFTAB32}, {0x5D4, 1, &Data_ZGEOMREF},
        {0x5DC, 1, &Data_ZGEOMREF}, {0x5E0, 1, &Data_ZGEOMREF},
        {0x5E4, 2, &Data_bool}, {0x5E5, 2, &Data_bool}, {0x5E6, 2, &Data_bool},
        {0x5E8, 2, &Data_float}, {0x5EC, 2, &Data_float}, {0x5F0, 1, &Data_uint},
        {0x5F4, 2, &Data_float}, {0x5F8, 2, &Data_float_3},
        {0x604, 1, &Data_ZGEOMREF}, {0x608, 1, &Data_ZGEOMREF},
        {0x60C, 1, &Data_ZGEOMREF}, {0x610, 1, &Data_ZGEOMREF},
        {0x614, 1, &Data_ZGEOMREF}, {0x618, 1, &Data_ZGEOMREF},
        {0x61C, 2, &Data_bool}, {0x620, 2, &Data_int},
        {0x624, 2, &Data_float}, {0x628, 2, &Data_bool}
    };
    static_assert(sizeof(expected) / sizeof(expected[0]) == 26);
    const auto delta = RTP::SerializableSubobjectDelta<ZHM3LevelControlM13>();
    auto* node = info.First;
    for (const auto& property : expected)
    {
        SCOPED_TRACE(property.Offset);
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, property.Filter);
        // Read the common data-property representation without aliasing its T.
        const void* type = nullptr;
        uintptr_t offset = 0;
        const auto* bytes = reinterpret_cast<const unsigned char*>(node);
        std::memcpy(&type, bytes + offsetof(RTP::ZDataProperty<int>, m_VirtualTable), sizeof(type));
        std::memcpy(&offset, bytes + offsetof(RTP::ZDataProperty<int>, m_Offset), sizeof(offset));
        EXPECT_EQ(type, property.Type);
        EXPECT_EQ(offset, property.Offset - delta);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr); // Also detects extra nodes or a cycle after the expected tail.
}

TEST_F(ZHM3LevelControlM13Test, VirtualPropertiesReturnM13RatherThanBaseInfo)
{
    ZHM3LevelControl& base = Create();
    EXPECT_EQ(&base.GetProperties(), &ZHM3LevelControlM13::Info);
}

TEST_F(ZHM3LevelControlM13Test, AllFourDenyActionsClearBoolOutAndReturnFalse)
{
    // PC 0x6C9280 is shared by slots 78, 81, 82 and 87.
    ZHM3LevelControl& base = Create();
    for (bool initial : {true, false})
    {
        bool allowed = initial;
        EXPECT_FALSE(base.CanHMOperateElevatorButton(nullptr, allowed));
        EXPECT_FALSE(allowed);
        allowed = initial;
        EXPECT_FALSE(base.CanHMPlaceItemToContainer(nullptr, allowed));
        EXPECT_FALSE(allowed);
        allowed = initial;
        EXPECT_FALSE(base.CanHMRetrieveItemFromContainer(nullptr, allowed));
        EXPECT_FALSE(allowed);
        allowed = initial;
        EXPECT_FALSE(base.CanHitmanOperateGenericAction(nullptr, allowed));
        EXPECT_FALSE(allowed);
    }
}

TEST_F(ZHM3LevelControlM13Test, Native101SlotPrefixRetainsTerminalSlot100)
{
#if defined(_MSC_VER) && defined(_M_IX86)
    // PC vtable 0x7B074C has entries 0..100. C++ exposes no safe table-length
    // query: check its populated prefix and last slot without reading slot 101.
    Probe = ZUniMemory::New<M13Storage<M13TailProbe>>(0xA5);
    auto* level = &Probe->Level;
    void** table = nullptr;
    std::memcpy(&table, level, sizeof(table));
    ASSERT_NE(table, nullptr);
    for (unsigned i = 0; i < 101; ++i)
        EXPECT_NE(table[i], nullptr) << "slot " << i;
    using HideInCloset = void(__thiscall*)(ZHM3LevelControlM13*, ZGEOM*);
    reinterpret_cast<HideInCloset>(table[100])(level, nullptr);
    EXPECT_EQ(level->Calls, 1u);
    EXPECT_EQ(level->Seen, nullptr);
#else
    GTEST_SKIP() << "Native slot numbering is the MSVC x86 ABI contract";
#endif
}

TEST_F(ZHM3LevelControlM13Test, HeartBeatWithoutSoundUsesStrictThresholdAndPreservesExistingBoost)
{
    // PC 0x6C9A50: no Hitman or audio lookup when the sound handle is zero.
    auto& level = Create();
    ASSERT_EQ(Owner->Game.m_Hitman3, nullptr);
    level.m_sndHeartBeat = 0;
    level.m_fHeartBeatBoost = 7.0f;
    // An exactly representable quotient equal to the native float threshold.
    level.TriggerHeartBeat(12.5f, 1.0f, 0.8f);
    EXPECT_FLOAT_EQ(level.m_fLastHeartBeat, 12.5f);
    EXPECT_FLOAT_EQ(level.m_fHeartBeatBoost, 7.0f);
    // PC retains the quotient in x87: 80/100 is below the float 0.8 threshold.
    level.TriggerHeartBeat(13.0f, 100.0f, 80.0f);
    EXPECT_FLOAT_EQ(level.m_fHeartBeatBoost, 20.0f);
    level.TriggerHeartBeat(-2.0f, 100.0f, 79.0f);
    EXPECT_FLOAT_EQ(level.m_fLastHeartBeat, -2.0f);
    EXPECT_FLOAT_EQ(level.m_fHeartBeatBoost, 21.0f);
    level.TriggerHeartBeat(19.0f, 100.0f, 90.0f);
    EXPECT_FLOAT_EQ(level.m_fLastHeartBeat, 19.0f);
    EXPECT_FLOAT_EQ(level.m_fHeartBeatBoost, 21.0f);
}

namespace
{
    class PodiumStream final : public ISerializerStream
    {
    public:
        explicit PodiumStream(bool saving) : ISerializerStream(TYPE_Tags, CONTENT_SavedGame), Saving(saving) {}
        ~PodiumStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE() << "Bindings must not be serialized"; }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override
        {
            const char* expected[]{"m_bMoving", "m_fMoveEndTime", "m_bTrapDoorClosed",
                "m_bHitmanOnTable", "m_vCameraTargetPos", "m_vCameraFocusPos"};
            EXPECT_LT(Tokens, 6u);
            if (Tokens < 6) EXPECT_STREQ(name, expected[Tokens]);
            ++Tokens;
            return ZToken::Void;
        }
        void BeginArray(ZToken, unsigned count) override
        {
            EXPECT_EQ(count, 3u);
            EXPECT_EQ(Headers, Arrays == 0 ? 4u : 7u);
            ++Arrays;
        }
        void EndArray() override { ++ArrayEnds; }
        void ExchangeHeader(ZToken, EPropertyType type) override
        {
            const EPropertyType expected[]{PT_Bool, PT_Int32, PT_Bool, PT_Bool,
                PT_Float32, PT_Float32, PT_Float32, PT_Float32, PT_Float32, PT_Float32};
            EXPECT_LT(Headers, 10u);
            if (Headers < 10) EXPECT_EQ(type, expected[Headers]);
            ++Headers;
        }
        void ExchangeFooter(EPropertyType type) override
        {
            EXPECT_EQ(Headers, Footers + 1);
            EXPECT_EQ(type, Footers == 1 ? PT_Int32 : Footers < 4 ? PT_Bool : PT_Float32);
            ++Footers;
        }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t&) override { ADD_FAILURE(); }
        void ExchangeData(int32_t& value) override
        {
            ++Ints;
            if (Saving) EXPECT_EQ(value, -123456789);
            else value = -123456789;
        }
        void ExchangeData(bool& value) override
        {
            const bool expected[]{true, false, true};
            ASSERT_LT(Bools, 3u);
            if (Saving) EXPECT_EQ(value, expected[Bools]);
            else value = expected[Bools];
            ++Bools;
        }
        void ExchangeData(float& value) override
        {
            const float expected[]{1.25f, -2.5f, 3.75f, -4.0f, 5.5f, -6.25f};
            ASSERT_LT(Floats, 6u);
            if (Saving) EXPECT_FLOAT_EQ(value, expected[Floats]);
            else value = expected[Floats];
            ++Floats;
        }
        void ExpectComplete() const
        {
            EXPECT_EQ(Tokens, 6u);
            EXPECT_EQ(Headers, 10u);
            EXPECT_EQ(Footers, 10u);
            EXPECT_EQ(Arrays, 2u);
            EXPECT_EQ(ArrayEnds, 2u);
            EXPECT_EQ(Bools, 3u);
            EXPECT_EQ(Ints, 1u);
            EXPECT_EQ(Floats, 6u);
        }
        bool Saving;
        unsigned Tokens = 0, Headers = 0, Footers = 0, Arrays = 0, ArrayEnds = 0;
        unsigned Bools = 0, Ints = 0, Floats = 0;
    };
}

TEST(ZPodiumControllerTest, ConstructorResetsTickDeadlineAndIdleFrameNeedsNoBindings)
{
    auto* podium = ZUniMemory::New<ZPodiumController>();
    EXPECT_EQ(podium->m_fMoveEndTime.secs, 0);
    podium->m_pPodium = nullptr;
    podium->m_pLevelControl = nullptr;
    podium->m_pTrapDoor = nullptr;
    podium->m_bMoving = false;
    podium->m_fMoveEndTime.secs = -731;
    podium->FrameUpdate();
    EXPECT_FALSE(podium->m_bMoving);
    EXPECT_EQ(podium->m_fMoveEndTime.secs, -731);
    ZUniMemory::Delete(podium);
}

TEST(ZPodiumControllerTest, LoadSavePreservesPcFieldOrderSignedTicksAndBindings)
{
    // PC 0x6CA3F0: timer is PT_Int32, not float or a nested TIMETYPE object.
    auto* podium = ZUniMemory::New<ZPodiumController>();
    podium->m_bMoving = true;
    podium->m_bTrapDoorClosed = false;
    podium->m_bHitmanOnTable = true;
    podium->m_fMoveEndTime.secs = -123456789;
    podium->m_vCameraTargetPos = ZVector3(1.25f, -2.5f, 3.75f);
    podium->m_vCameraFocusPos = ZVector3(-4.0f, 5.5f, -6.25f);
    // Opaque, never dereferenced: distinguish pointer preservation from zeroing.
    unsigned char binding = 0;
    auto* geom = reinterpret_cast<ZGEOM*>(&binding);
    auto* owner = reinterpret_cast<ZHM3LevelControlM13*>(&binding);
    auto* trapDoor = reinterpret_cast<ZGROUP*>(&binding);
    podium->m_pPodium = geom;
    podium->m_pLevelControl = owner;
    podium->m_pTrapDoor = trapDoor;
    {
        PodiumStream save(true);
        podium->LoadSave(save);
        save.ExpectComplete();
    }
    EXPECT_EQ(podium->m_pPodium, geom);
    EXPECT_EQ(podium->m_pLevelControl, owner);
    EXPECT_EQ(podium->m_pTrapDoor, trapDoor);
    podium->m_bMoving = false;
    podium->m_bTrapDoorClosed = true;
    podium->m_bHitmanOnTable = false;
    podium->m_fMoveEndTime.secs = 0;
    podium->m_vCameraTargetPos.Reset();
    podium->m_vCameraFocusPos.Reset();
    {
        PodiumStream load(false);
        podium->LoadSave(load);
        load.ExpectComplete();
    }
    EXPECT_TRUE(podium->m_bMoving);
    EXPECT_FALSE(podium->m_bTrapDoorClosed);
    EXPECT_TRUE(podium->m_bHitmanOnTable);
    EXPECT_EQ(podium->m_fMoveEndTime.secs, -123456789);
    EXPECT_FLOAT_EQ(podium->m_vCameraTargetPos.x, 1.25f);
    EXPECT_FLOAT_EQ(podium->m_vCameraTargetPos.y, -2.5f);
    EXPECT_FLOAT_EQ(podium->m_vCameraTargetPos.z, 3.75f);
    EXPECT_FLOAT_EQ(podium->m_vCameraFocusPos.x, -4.0f);
    EXPECT_FLOAT_EQ(podium->m_vCameraFocusPos.y, 5.5f);
    EXPECT_FLOAT_EQ(podium->m_vCameraFocusPos.z, -6.25f);
    EXPECT_EQ(podium->m_pPodium, geom);
    EXPECT_EQ(podium->m_pLevelControl, owner);
    EXPECT_EQ(podium->m_pTrapDoor, trapDoor);
    ZUniMemory::Delete(podium);
}
