#include <Tests/ActorMovesetsPC.h>
#include <Tests/EngineFixture.h>

#include <BloodMoney/Game/ZHM3ActorMovesets.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Animation/ZHumanState.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Locomotion/ZEnterElevator.h>
#include <Glacier/Locomotion/ZExitElevator.h>
#include <Glacier/Locomotion/ZMoveSets.h>
#include <Glacier/Locomotion/ZSet.h>
#include <Glacier/Locomotion/ZStates.h>
#include <Glacier/Locomotion/ZTravelInElevator.h>
#include <Glacier/Locomotion/ZUseDoor.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZSTL/CHUNKFILE.h>
#include <Glacier/ZUniMemory.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>

namespace
{
    using namespace Glacier;
    using namespace Glacier::Locomotion;
    using Hitman::ZHM3Actor;
    using Hitman::ZHM3ActorMovesets;
    using Hitman::ZHM3GameData;
    namespace PC = Tests::ActorMovesetsPC;

    // ANM chunk 7: count, sorted {string offset, int16 handle, padding}, strings.
    // Handles deliberately differ from both table positions and moveset slots.
    class PackedMovesetNames
    {
    public:
        PackedMovesetNames()
        {
            for (const auto& entry : PC::Entries) Names[Count++] = entry.Name;
            for (const auto& transition : PC::Transitions) Names[Count++] = transition.Name;
            for (const char* door : PC::DoorNames) Names[Count++] = door;
            Names[Count++] = "/FirstPerson/UB_1P_Hold_Taurus";
            Names[Count++] = "/FirstPerson/UB_1P_Recoil_Taurus";
            const auto less = [](const char* a, const char* b) { return std::strcmp(a, b) < 0; };
            const auto equal = [](const char* a, const char* b) { return std::strcmp(a, b) == 0; };
            std::sort(Names, Names + Count, less);
            Count = static_cast<int>(std::unique(Names, Names + Count, equal) - Names);
            size_t stringsSize = 0;
            for (int i = 0; i < Count; ++i) stringsSize += std::strlen(Names[i]) + 1;
            const size_t size = 0x1C + Count * 8 + stringsSize;
            Buffer = static_cast<uint8_t*>(ZUniMemory::Allocate(static_cast<uint32_t>(size)));
            std::memset(Buffer, 0, size);
            Write32(0x00, 0);
            Write32(0x04, 0x80000000u | static_cast<uint32_t>(size));
            Write32(0x08, static_cast<uint32_t>(size));
            Write32(0x0C, 1);
            Write32(0x10, 7);
            Write32(0x14, static_cast<uint32_t>(size - 0x10));
            Write32(0x18, Count);
            uint32_t stringOffset = 0;
            for (int i = 0; i < Count; ++i)
            {
                Write32(0x1C + i * 8, stringOffset);
                const int16_t handle = static_cast<int16_t>(100 + i * 3);
                std::memcpy(Buffer + 0x20 + i * 8, &handle, sizeof(handle));
                const size_t length = std::strlen(Names[i]) + 1;
                std::memcpy(Buffer + 0x1C + Count * 8 + stringOffset, Names[i], length);
                stringOffset += static_cast<uint32_t>(length);
            }
        }
        ~PackedMovesetNames() { ZUniMemory::Free(Buffer); }
        PackedMovesetNames(const PackedMovesetNames&) = delete;
        PackedMovesetNames& operator=(const PackedMovesetNames&) = delete;

        CHUNKFILE* Root() const { return reinterpret_cast<CHUNKFILE*>(Buffer); }
        const char* Templates() const { return reinterpret_cast<const char*>(Buffer + 0x18); }
        void HideTemplateChunk() { Write32(0x10, 8); }
        int16_t Handle(const char* name) const
        {
            for (int i = 0; i < Count; ++i)
                if (std::strcmp(Names[i], name) == 0) return static_cast<int16_t>(100 + i * 3);
            ADD_FAILURE() << "Name missing from PC fixture: " << name;
            return -1;
        }

    private:
        void Write32(size_t offset, uint32_t value) { std::memcpy(Buffer + offset, &value, 4); }
        const char* Names[84]{};
        int Count = 0;
        uint8_t* Buffer = nullptr;
    };

    struct LocomotionRegistry
    {
        LocomotionRegistry()
        {
            std::copy(std::begin(ZMoveSets::m_pSets), std::end(ZMoveSets::m_pSets), Sets);
            std::copy(std::begin(ZStates::m_States), std::end(ZStates::m_States), States);
            std::copy(std::begin(ZStates::m_PathAction2Program), std::end(ZStates::m_PathAction2Program), Actions);
            Size = ZMoveSets::m_iSize;
        }
        void Restore() const
        {
            std::copy(std::begin(Sets), std::end(Sets), ZMoveSets::m_pSets);
            std::copy(std::begin(States), std::end(States), ZStates::m_States);
            std::copy(std::begin(Actions), std::end(Actions), ZStates::m_PathAction2Program);
            ZMoveSets::m_iSize = Size;
        }
        void ExpectUnchanged() const
        {
            EXPECT_EQ(ZMoveSets::m_iSize, Size);
            for (int i = 0; i < 15; ++i) EXPECT_EQ(ZMoveSets::m_pSets[i], Sets[i]) << i;
            for (int i = 0; i < 20; ++i)
            {
                EXPECT_EQ(ZStates::m_States[i], States[i]) << i;
                EXPECT_EQ(ZStates::m_PathAction2Program[i], Actions[i]) << i;
            }
        }
        ZSet* Sets[15]{};
        ZState* States[20]{};
        int Actions[20]{};
        int Size = 0;
    };

    // PC does not give the moveset owner a recursive destructor. Set 8 shares
    // set 0's subtransitions 1..17, while transition 0 has its own allocation.
    void DeleteMovesets(ZHM3ActorMovesets* owner)
    {
        if (!owner) return;
        ZSubTransition* distinct[15 * ZSet::MaxTransitions]{};
        ZSet* distinctSets[15]{};
        size_t count = 0;
        size_t setCount = 0;
        for (auto* set : owner->m_Sets)
        {
            if (!set || std::find(distinctSets, distinctSets + setCount, set) != distinctSets + setCount)
                continue;
            distinctSets[setCount++] = set;
            for (auto& transition : set->m_Transitions)
            {
                auto* sub = transition.m_Sub[0];
                if (sub && std::find(distinct, distinct + count, sub) == distinct + count)
                    distinct[count++] = sub;
            }
        }
        for (size_t i = 0; i < count; ++i) ZUniMemory::Delete(distinct[i]);
        for (size_t i = 0; i < setCount; ++i) ZUniMemory::Delete(distinctSets[i]);
        ZUniMemory::Delete(owner);
    }

    class ZHM3ActorMovesetsTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            EngineFixture::SetUp();
            Registry = ZUniMemory::New<LocomotionRegistry>();
            Packed = ZUniMemory::New<PackedMovesetNames>();
            PreviousPacked = EngineData().m_pPackedAnims;
            EngineData().m_pPackedAnims = Packed->Root();
        }
        void TearDown() override
        {
            DeleteMovesets(Owner);
            ZUniMemory::Delete(HelperSubs[0]);
            if (HelperSubs[1] != HelperSubs[0]) ZUniMemory::Delete(HelperSubs[1]);
            Registry->Restore();
            EngineData().m_pPackedAnims = PreviousPacked;
            ZUniMemory::Delete(Packed);
            ZUniMemory::Delete(Registry);
            EngineFixture::TearDown();
        }
        void Construct() { Owner = ZUniMemory::New<ZHM3ActorMovesets>(); }
        void ExpectEntry(const ZEntry& actual, const PC::Entry* expected)
        {
            EXPECT_FLOAT_EQ(actual.m_SpeedThreshold[0], 0.0f);
            EXPECT_FLOAT_EQ(actual.m_SpeedThreshold[1], 10000.0f);
            EXPECT_FLOAT_EQ(actual.m_Direction[0], expected ? expected->DirectionX : 1.0f);
            EXPECT_FLOAT_EQ(actual.m_Direction[1], expected ? expected->DirectionY : 0.0f);
            EXPECT_FLOAT_EQ(actual.m_DistanceThreshold[0], expected ? expected->MinDistance : 0.0f);
            EXPECT_FLOAT_EQ(actual.m_DistanceThreshold[1], expected ? expected->MaxDistance : 100000.0f);
            EXPECT_EQ(actual.m_AnimHandle.iIndex, expected ? Packed->Handle(expected->Name) : -1);
            EXPECT_EQ(actual.m_Flags, expected ? expected->Flags : 0);
            EXPECT_EQ(actual.m_CompanionEntryTo, expected ? expected->Companion : -1);
            EXPECT_EQ(static_cast<bool>(actual.m_bSeekFullMoveCycles), expected ? expected->FullCycles : false);
            EXPECT_FLOAT_EQ(actual.m_CycleCorrectionSpeed, expected ? expected->Correction : 0.05f);
        }
        void ExpectTransition(const ZTransition& actual, const PC::Transition* expected)
        {
            EXPECT_EQ(actual.m_Transition[0], expected ? expected->From : -1);
            EXPECT_EQ(actual.m_Transition[1], expected ? expected->To : -1);
            EXPECT_FLOAT_EQ(actual.m_Direction.x, expected ? expected->X : 0.0f);
            EXPECT_FLOAT_EQ(actual.m_Direction.y, expected ? expected->Y : 1.0f);
            EXPECT_FLOAT_EQ(actual.m_BlendInFromPhase, expected ? expected->BlendIn : 0.0f);
            EXPECT_FLOAT_EQ(actual.m_BlendOutToPhase, expected ? expected->BlendOut : 0.0f);
            EXPECT_FLOAT_EQ(actual.m_QuickStartFramePct, expected ? expected->ManualStart : 0.0f);
            EXPECT_FALSE(actual.m_UseGroundAnimFully);
            ASSERT_EQ(actual.m_SubCount, expected ? 1 : 0);
            if (!expected)
            {
                EXPECT_EQ(actual.m_Sub[0], nullptr);
                return;
            }
            ASSERT_NE(actual.m_Sub[0], nullptr);
            const auto& sub = *actual.m_Sub[0];
            EXPECT_EQ(sub.m_AnimHandle.iIndex, Packed->Handle(expected->Name));
            EXPECT_FLOAT_EQ(sub.m_StartFramePct, 0.0f);
            EXPECT_FLOAT_EQ(sub.m_EndFramePct, expected->EndFrame);
            EXPECT_FLOAT_EQ(sub.m_BlendFrames, -1.0f);
            EXPECT_EQ(sub.m_Mirrored, expected->Mirrored);
            EXPECT_NEAR(actual.m_Direction.x * actual.m_Direction.x +
                actual.m_Direction.y * actual.m_Direction.y, 1.0f, 0.000001f);
        }
        void ExpectPublicationAndSets()
        {
            ASSERT_NE(Owner, nullptr);
            ASSERT_EQ(ZMoveSets::m_iSize, 15);
            for (int i = 0; i < 15; ++i)
            {
                SCOPED_TRACE(testing::Message() << "set " << i);
                ASSERT_NE(Owner->m_Sets[i], nullptr);
                EXPECT_EQ(ZMoveSets::m_pSets[i], Owner->m_Sets[i]);
                EXPECT_EQ(ZMoveSets::Get(i), Owner->m_Sets[i]);
                for (int previous = 0; previous < i; ++previous)
                    EXPECT_NE(Owner->m_Sets[i], Owner->m_Sets[previous]);
                const auto& actual = *Owner->m_Sets[i];
                const auto& expected = PC::Sets[i];
                EXPECT_EQ(actual.m_iEntries, expected.Entries);
                EXPECT_EQ(actual.m_iTransitions, expected.Transitions);
                EXPECT_EQ(actual.m_DefaultState, expected.Default);
                EXPECT_FLOAT_EQ(actual.m_fTurnSpeed, expected.Turn);
                EXPECT_FLOAT_EQ(actual.m_AccelerationFactor, expected.Accel);
                EXPECT_FLOAT_EQ(actual.m_DecelerationFactor, expected.Decel);
            }
        }
        PackedMovesetNames* Packed = nullptr;
        ZHM3ActorMovesets* Owner = nullptr;
        ZSubTransition* HelperSubs[2]{};
        LocomotionRegistry* Registry = nullptr;
        CHUNKFILE* PreviousPacked = nullptr;
    };

    TEST_F(ZHM3ActorMovesetsTest, ConstructorPublishesAll15DistinctSetsWithPcParameters)
    {
        Construct();
        ExpectPublicationAndSets();
    }

    TEST_F(ZHM3ActorMovesetsTest, All47EntryInitializersAndInheritedEntriesMatchPc)
    {
        Construct();
        int initialized = 0;
        for (int set = 0; set < 15; ++set)
            for (int slot = 0; slot < ZSet::MaxEntries; ++slot)
            {
                SCOPED_TRACE(testing::Message() << "set " << set << ", entry " << slot);
                const PC::Entry* expected = nullptr;
                for (const auto& entry : PC::Entries)
                    if (entry.Set == (set == 8 ? 0 : set) && entry.Slot == slot) expected = &entry;
                if (expected && set != 8) ++initialized;
                ExpectEntry(Owner->m_Sets[set]->m_Entries[slot], expected);
            }
        EXPECT_EQ(initialized, 47);
    }

    TEST_F(ZHM3ActorMovesetsTest, All31TransitionInitializersAndUnusedSlotsMatchPc)
    {
        Construct();
        int initialized = 0;
        for (int set = 0; set < 15; ++set)
            for (int slot = 0; slot < ZSet::MaxTransitions; ++slot)
            {
                SCOPED_TRACE(testing::Message() << "set " << set << ", transition " << slot);
                const int source = set == 8 && slot != 0 ? 0 : set;
                const PC::Transition* expected = nullptr;
                for (const auto& transition : PC::Transitions)
                    if (transition.Set == source && transition.Slot == slot) expected = &transition;
                if (expected && !(set == 8 && slot != 0)) ++initialized;
                ExpectTransition(Owner->m_Sets[set]->m_Transitions[slot], expected);
            }
        EXPECT_EQ(initialized, 31);
        ZSubTransition* distinct[15 * ZSet::MaxTransitions]{};
        size_t count = 0;
        int populated = 0;
        for (auto* set : Owner->m_Sets)
            for (const auto& transition : set->m_Transitions)
                if (auto* sub = transition.m_Sub[0])
                {
                    ++populated;
                    if (std::find(distinct, distinct + count, sub) == distinct + count)
                        distinct[count++] = sub;
                }
        EXPECT_EQ(populated, 48); // 31 native Init calls plus 17 inherited aliases.
        EXPECT_EQ(count, 31u);
    }

    TEST_F(ZHM3ActorMovesetsTest, TouristGuideShallowCopiesSetZeroButReinitializesTransitionZero)
    {
        Construct();
        const auto& source = *Owner->m_Sets[0];
        const auto& copy = *Owner->m_Sets[8];
        EXPECT_NE(copy.m_Transitions[0].m_Sub[0], source.m_Transitions[0].m_Sub[0]);
        EXPECT_EQ(copy.m_Transitions[0].m_SubCount, 1);
        EXPECT_FLOAT_EQ(source.m_Transitions[0].m_QuickStartFramePct, 0.416666657f);
        EXPECT_FLOAT_EQ(copy.m_Transitions[0].m_QuickStartFramePct, 0.0f);
        ASSERT_NE(copy.m_Transitions[0].m_Sub[0], nullptr);
        EXPECT_EQ(copy.m_Transitions[0].m_Sub[0]->m_AnimHandle.iIndex,
            Packed->Handle("/_Special/TouristGuideWalk"));
        for (int i = 1; i < ZSet::MaxTransitions; ++i)
            EXPECT_EQ(copy.m_Transitions[i].m_Sub[0], source.m_Transitions[i].m_Sub[0]) << i;
        // Check aliasing behavior without relying on uninitialized padding bytes.
        ASSERT_NE(copy.m_Transitions[1].m_Sub[0], nullptr);
        copy.m_Transitions[1].m_Sub[0]->m_StartFramePct = 0.125f;
        EXPECT_FLOAT_EQ(source.m_Transitions[1].m_Sub[0]->m_StartFramePct, 0.125f);
    }

    TEST_F(ZHM3ActorMovesetsTest, DoorHandlesAreResolvedOnlyForPcSetsIncludingShallowCopy)
    {
        Construct();
        for (int i = 0; i < 15; ++i)
        {
            const auto& set = *Owner->m_Sets[i];
            const bool hasDoors = i == 0 || i == 1 || i == 2 || i == 6 || i == 7 || i == 8;
            const ZAnimVariationHandle handles[] = {set.m_OpenDoorAnim, set.m_OpenDoubleDoorAnim,
                set.m_RunOpenDoorAnim, set.m_RunOpenDoubleDoorAnim};
            for (int door = 0; door < 4; ++door)
                EXPECT_EQ(handles[door].iIndex, hasDoors ? Packed->Handle(PC::DoorNames[door]) : -1)
                    << "set " << i << ", door " << door;
        }
    }

    TEST_F(ZHM3ActorMovesetsTest, PublishesFourRealStatesAndOnlyTheFourPcActionMappings)
    {
        Construct();
        EXPECT_NE(dynamic_cast<ZUseDoor*>(ZStates::GetState(6)), nullptr);
        EXPECT_NE(dynamic_cast<ZEnterElevator*>(ZStates::GetState(7)), nullptr);
        EXPECT_NE(dynamic_cast<ZExitElevator*>(ZStates::GetState(8)), nullptr);
        EXPECT_NE(dynamic_cast<ZTravelInElevator*>(ZStates::GetState(9)), nullptr);
        for (int i = 0; i < 20; ++i)
        {
            if (i < 6 || i > 9) EXPECT_EQ(ZStates::m_States[i], Registry->States[i]) << i;
            const int expected = i == 7 ? 6 : i == 8 ? 7 : i == 9 ? 8 : i == 6 ? 9 : Registry->Actions[i];
            EXPECT_EQ(ZStates::GetActionProgram(i), expected) << i;
        }
        ZState* door = ZStates::GetState(6);
        ASSERT_NE(door, nullptr);
        EXPECT_FLOAT_EQ(door->ApproachSpeed(nullptr), 700.0f);
        EXPECT_TRUE(door->ReleaseControl(nullptr, false));
        EXPECT_TRUE(door->ReleaseControl(nullptr, true));
        EXPECT_TRUE(door->Interruptable(nullptr));
        EXPECT_TRUE(door->Breakable(nullptr));
        ZState* travel = ZStates::GetState(9);
        ASSERT_NE(travel, nullptr);
        EXPECT_FALSE(travel->Interruptable(nullptr));
        EXPECT_TRUE(travel->Breakable(nullptr));
        EXPECT_TRUE(travel->ReleaseControl(nullptr, true));
        const bool loading = EngineData().m_LoadingGame;
        EngineData().m_LoadingGame = true;
        for (int program = 7; program <= 9; ++program)
        {
            ZState* state = ZStates::GetState(program);
            ASSERT_NE(state, nullptr);
            EXPECT_FLOAT_EQ(state->ApproachSpeed(nullptr), 0.0f);
            float direction[] = {0.25f, 0.75f};
            EXPECT_FLOAT_EQ(state->ApproachDirection(nullptr, direction), 0.0f);
            EXPECT_FLOAT_EQ(direction[0], 0.25f);
            EXPECT_FLOAT_EQ(direction[1], 0.75f);
            EXPECT_FALSE(state->TakeControl(nullptr, false));
            EXPECT_FALSE(state->TakeControl(nullptr, true));
        }
        EngineData().m_LoadingGame = loading;
    }

    TEST_F(ZHM3ActorMovesetsTest, MissingChunkLeavesExistingOwnerAndAllRegistriesUntouched)
    {
        Construct();
        ZSet* before[15];
        std::copy(std::begin(Owner->m_Sets), std::end(Owner->m_Sets), before);
        const LocomotionRegistry published;
        Packed->HideTemplateChunk();
        Owner->Initialize();
        EXPECT_EQ(std::memcmp(before, Owner->m_Sets, sizeof(before)), 0);
        published.ExpectUnchanged();
        EngineData().m_pPackedAnims = nullptr;
        Owner->Initialize();
        EXPECT_EQ(std::memcmp(before, Owner->m_Sets, sizeof(before)), 0);
        published.ExpectUnchanged();
    }

    TEST_F(ZHM3ActorMovesetsTest, MissingChunkConstructorDoesNotZeroOrPublishOwnerStorage)
    {
        Packed->HideTemplateChunk();
        const LocomotionRegistry before;
        union Storage
        {
            Storage() : Bytes{} {}
            ~Storage() {}
            uint8_t Bytes[sizeof(ZHM3ActorMovesets)];
            ZHM3ActorMovesets Value;
        } storage;
        std::memset(storage.Bytes, 0xA5, sizeof(storage.Bytes));
        auto* value = znew_placement(&storage.Value);
        const auto* bytes = reinterpret_cast<const uint8_t*>(value);
        for (size_t i = 0; i < sizeof(*value); ++i) EXPECT_EQ(bytes[i], 0xA5) << i;
        before.ExpectUnchanged();
        value->~ZHM3ActorMovesets();
    }

    TEST_F(ZHM3ActorMovesetsTest, EntryInitWritesDirectionNotSpeedAndResetsModifiers)
    {
        ZAnimTemplatesNames names;
        ASSERT_TRUE(names.Init());
        ZEntry entry;
        entry.SetParameters(7.0f, 8.0f, 9.0f, 10.0f, 11.0f, 12.0f);
        entry.SetFlags(3)->SetCompanionEntryTo(4)->SeekFullMoveCycles(true)->SetCycleCorrectionSpeed(2.0f);
        ASSERT_EQ(entry.Init(names, 3.0f, 4.0f, 5.0f, 6.0f, PC::Entries[0].Name), &entry);
        const PC::Entry expected = {0, 0, PC::Entries[0].Name, 3.0f, 4.0f, 5.0f, 6.0f, 0, -1, false, 0.05f};
        ExpectEntry(entry, &expected);
    }

    TEST_F(ZHM3ActorMovesetsTest, TransitionReinitResetsSubcountAndBlendOutUsesPcFields)
    {
        ZAnimTemplatesNames names;
        ASSERT_TRUE(names.Init());
        ZTransition transition;
        transition.Init(names, 1, 2, "/Movement/Run/Start", 3.0f, 4.0f);
        HelperSubs[0] = transition.m_Sub[0];
        ASSERT_NE(HelperSubs[0], nullptr);
        transition.SetBlendIn(0.2f)->SetBlendOut(0.3f, 0.4f)->SetManualAnimStart(0.6f)->SetMirrored(true);
        EXPECT_FLOAT_EQ(transition.m_BlendOutToPhase, 0.4f);
        EXPECT_FLOAT_EQ(transition.m_Sub[0]->m_EndFramePct, 0.3f);
        const float direction[] = {-3.0f, 4.0f};
        ASSERT_EQ(transition.Init(names, 2, 0, "/Movement/Run/Stop", direction), &transition);
        HelperSubs[1] = transition.m_Sub[0];
        ASSERT_NE(HelperSubs[1], nullptr);
        EXPECT_NE(HelperSubs[0], HelperSubs[1]);
        const PC::Transition expected = {0, 0, 2, 0, "/Movement/Run/Stop", -0.6f, 0.8f,
            0.0f, 0.0f, 0.0f, 1.0f, false};
        ExpectTransition(transition, &expected);
    }

    void ReleaseMenuExtras(Hitman::ZHM3MenuElements* menus)
    {
        if (!menus) return;
        if (menus->m_pHM3MenuFactory)
        {
            auto*& online = menus->m_pHM3MenuFactory->m_pOnlineLevelStats;
            ZUniMemory::Delete(static_cast<Hitman::ZOnlineLevelStats*>(online));
            online = nullptr;
        }
        for (int i = 0; i < menus->m_iNumOfMenuFactories; ++i)
        {
            auto*& factory = menus->m_apMenuFactory[i];
            if (factory != menus->m_pStandardFactory && factory != menus->m_pHM3MenuFactory)
            {
                ZUniMemory::Delete(static_cast<Hitman::ZOnlineElements*>(factory));
                factory = nullptr;
            }
        }
    }

    class InitMenuProbe : public Hitman::ZHM3MenuElements
    {
    public:
        void Init() override
        {
            ++Calls;
            // Prove base Init precedes owner creation, rather than merely checking
            // the final result of the derived lifecycle.
            EXPECT_FALSE(static_cast<ZHM3GameData*>(g_pGameData)->m_pActorMoveSets);
            Before.ExpectUnchanged();
        }
        int Calls = 0;
        LocomotionRegistry Before;
    };

    class ConstructedMovesetGame
    {
    public:
        ConstructedMovesetGame() : Bytes{} { znew_placement(&Data); }
        ~ConstructedMovesetGame()
        {
            ReleaseMenuExtras(static_cast<Hitman::ZHM3MenuElements*>(Data.m_pMenuElements));
            Data.~ZHM3GameData();
        }
        union
        {
            uint8_t Bytes[sizeof(ZHM3GameData)];
            ZHM3GameData Data;
        };
    };

    template <typename T, size_t Count> class SavedStaticArray
    {
    public:
        explicit SavedStaticArray(T (&target)[Count]) : Target(target)
        {
            std::copy(std::begin(target), std::end(target), Values);
        }
        ~SavedStaticArray() { std::copy(std::begin(Values), std::end(Values), Target); }
    private:
        T* Target;
        T Values[Count];
    };

    // Manager construction resets the process-wide channel/compression tables.
    struct SavedHumanStateStatics
    {
        ~SavedHumanStateStatics() { ZHumanState::firstRun = FirstRun; }
        int FirstRun = ZHumanState::firstRun;
        SavedStaticArray<const char*, 9> StateNames{ZHumanState::m_StateName};
        SavedStaticArray<const char*, 74> Names{ZHumanState::m_Names};
        SavedStaticArray<int, 9> FloatCount{ZHumanState::m_FloatCount};
        SavedStaticArray<int, 9> FloatStart{ZHumanState::m_FloatStart};
        SavedStaticArray<int, 9> QuatCount{ZHumanState::m_QuatCount};
        SavedStaticArray<int, 9> QuatStart{ZHumanState::m_QuatStart};
        SavedStaticArray<DataInfo, 74> Data{ZHumanState::m_DataInfo};
        SavedStaticArray<int16_t, 74> Positions{ZHumanState::m_StateId2Pos};
    };

    class ElevatorPolicyActor : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        uint32_t CurrentLnkActionId() const override { return Action; }
        uint32_t Action = 0;
    };

    class ZHM3GameDataInitTest : public ZHM3ActorMovesetsTest
    {
    protected:
        void SetUp() override
        {
            ZHM3ActorMovesetsTest::SetUp();
            PreviousGame = g_pGameData;
            PreviousStaticAnims = ZHM3Actor::bInitializedStaticAnimsZHM3Actor;
            PreviousHold = ZHM3Actor::m_pFirstPersonHoldTaurus;
            PreviousRecoil = ZHM3Actor::m_pFirstPersonRecoilTaurus;
            std::copy(std::begin(ZHM3Actor::m_MoodPoseIds), std::end(ZHM3Actor::m_MoodPoseIds), PreviousMoods);
            // Isolate profile seeding and load-failure consumption from the
            // process COM, including tests that previously published dataProfile.
            PreviousFixtureGlobal = g_pGlobalCOM;
            g_pGlobalCOM = &LocalGlobal;
            PreviousDefaultWeapons = Hitman::g_bAddDefaultWeapons;
            PreviousAnimation = EngineData().m_AnimationManager;
            PreviousAnimationInstance = Animation::instance;
            AnimationManager = ZUniMemory::New<Animation::Manager>();
            EngineData().m_AnimationManager = AnimationManager;
            // Nontrivial pose IDs prove ResolveStaticResourceRefs ran, including
            // the native 127 fallback for the other 21 names.
            AnimationManager->m_PoseNames.m_Names = PoseNames;
            AnimationManager->m_PoseNames.m_Size = sizeof(PoseNames);
            AnimationManager->m_PoseNames.m_Count = 3;
            const bool initConfig = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = initConfig;
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<ConstructedMovesetGame>();
            auto* original = static_cast<Hitman::ZHM3MenuElements*>(Game->Data.m_pMenuElements);
            ReleaseMenuExtras(original);
            ZUniMemory::Delete(original);
            Menu = ZUniMemory::New<InitMenuProbe>();
            Game->Data.m_pMenuElements = Menu;

            PreviousGeomBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousGeomName = g_pGeomName;
            PreviousBaseGeom = g_pBaseGeom;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 16384, 4096, 8192);
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            BodyBag = ZUniMemory::New<ZGROUP>("MovesetInitBodyBag", base);
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousContactDust = ZIKLNKOBJ::ContactDepris;
            MaterialStream.Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterials, Materials);
            MaterialStream.Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterials, Properties);
            MaterialStream.Root.m_EnumDefinition.Offset = offsetof(EmptyMaterials, Enums);
            MaterialStream.Root.m_StringDB.Offset = offsetof(EmptyMaterials, Strings);
            MaterialStream.Root.m_MaterialData.Offset = offsetof(EmptyMaterials, Data);
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
        }
        void TearDown() override
        {
            // The PC GameData destructor deliberately does not release this owner.
            // Move it into the base fixture's explicit, alias-aware cleanup.
            if (Game)
                Owner = reinterpret_cast<ZHM3ActorMovesets*>(Game->Data.m_pActorMoveSets);
            DeleteTestGeom(Actor);
            DeleteTestGeom(BodyBag);
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            ZHM3Actor::bInitializedStaticAnimsZHM3Actor = PreviousStaticAnims;
            ZHM3Actor::m_pFirstPersonHoldTaurus = PreviousHold;
            ZHM3Actor::m_pFirstPersonRecoilTaurus = PreviousRecoil;
            std::copy(std::begin(PreviousMoods), std::end(PreviousMoods), ZHM3Actor::m_MoodPoseIds);
            Hitman::g_bAddDefaultWeapons = PreviousDefaultWeapons;
            g_pGlobalCOM = PreviousFixtureGlobal;
            AnimationManager->m_PoseNames = {};
            EngineData().m_AnimationManager = PreviousAnimation;
            ZUniMemory::Delete(AnimationManager);
            Animation::instance = PreviousAnimationInstance;
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            ZHM3ActorMovesetsTest::TearDown();
            ZGeomBuffer::m_Instance = PreviousGeomBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousGeomName;
            g_pBaseGeom = PreviousBaseGeom;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousContactDust;
        }
        template <typename T> void DeleteTestGeom(T* geom)
        {
            if (!geom) return;
            auto* base = geom->BaseGeom();
            base->SetParent(nullptr);
            base->SetPrev(nullptr);
            base->SetNext(nullptr);
            base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(geom);
            base->m_pExtraGeom = nullptr;
            base->~ZBaseGeom();
        }
        ElevatorPolicyActor* MakeActor()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            Actor = ZUniMemory::New<ElevatorPolicyActor>("MovesetPolicyActor", base);
            Actor->CreateActionDispatcher();
            return Actor;
        }
        void InitThroughBase()
        {
            ZGameData* base = &Game->Data;
            base->Init();
            EXPECT_EQ(Menu->Calls, 1);
            Owner = reinterpret_cast<ZHM3ActorMovesets*>(Game->Data.m_pActorMoveSets);
            ExpectPublicationAndSets();
        }
        void PoisonActorStatics()
        {
            ZHM3Actor::bInitializedStaticAnimsZHM3Actor = true;
            ZHM3Actor::m_pFirstPersonHoldTaurus.iIndex = -123;
            ZHM3Actor::m_pFirstPersonRecoilTaurus.iIndex = -124;
            std::fill(std::begin(ZHM3Actor::m_MoodPoseIds), std::end(ZHM3Actor::m_MoodPoseIds), -55);
        }
        void ExpectActorStaticsResolved()
        {
            EXPECT_FALSE(ZHM3Actor::bInitializedStaticAnimsZHM3Actor);
            EXPECT_EQ(ZHM3Actor::m_pFirstPersonHoldTaurus.iIndex, Packed->Handle("/FirstPerson/UB_1P_Hold_Taurus"));
            EXPECT_EQ(ZHM3Actor::m_pFirstPersonRecoilTaurus.iIndex, Packed->Handle("/FirstPerson/UB_1P_Recoil_Taurus"));
            for (int i = 0; i < 23; ++i)
                EXPECT_EQ(ZHM3Actor::m_MoodPoseIds[i], i == 0 ? 2 : i == 1 ? 1 : 127) << i;
        }
        ConstructedMovesetGame* Game = nullptr;
        InitMenuProbe* Menu = nullptr;
        ZGROUP* BodyBag = nullptr;
        ElevatorPolicyActor* Actor = nullptr;
        struct EmptyMaterials
        {
            BS_Runtime::SRoot Root;
            BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials;
            BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties;
            BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums;
            BS_Runtime::ZStringDB Strings;
            BS_Runtime::ZStream Data;
        } MaterialStream{};
        BS_Runtime::ZMaterialDescriptionDB Materials;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousContactDust{};
        CConfiguration* Configuration = nullptr;
        Animation::Manager* AnimationManager = nullptr;
        Animation::Manager* PreviousAnimation = nullptr;
        Animation::Manager* PreviousAnimationInstance = nullptr;
        ZGameData* PreviousGame = nullptr;
        ZGeomBuffer* PreviousGeomBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousGeomName = nullptr;
        ZBaseGeom* PreviousBaseGeom = nullptr;
        bool PreviousStaticAnims = false;
        ZAnimVariationHandle PreviousHold, PreviousRecoil;
        int32_t PreviousMoods[23]{};
        SavedHumanStateStatics HumanStateStatics;
        CGlobalCom* PreviousFixtureGlobal = nullptr;
        bool PreviousDefaultWeapons = false;
        alignas(4) uint8_t GlobalBuffer[65536]{};
        CGlobalCom LocalGlobal{GlobalBuffer, sizeof(GlobalBuffer)};
        char PoseNames[sizeof("unrelated\0B_Sad\0B_Blink")] = "unrelated\0B_Sad\0B_Blink";
    };

    TEST_F(ZHM3GameDataInitTest, PublishedElevatorStatesEnforcePcInterruptAndReleasePolicies)
    {
        InitThroughBase();
        auto* actor = MakeActor();
        auto* enter = ZStates::GetState(7);
        auto* exit = ZStates::GetState(8);
        auto* travel = ZStates::GetState(9);
        ASSERT_NE(enter, nullptr);
        ASSERT_NE(exit, nullptr);
        ASSERT_NE(travel, nullptr);
        const uint32_t actions[] = {0, 0x20000009, 0x2000000A, 0x2000000B, 0x2000000C};
        for (int state = Hitman::AE_NONE; state <= Hitman::AE_MOVE_OUTSIDEELEVATOR; ++state)
        {
            actor->m_sActorElevatorInfo = {};
            actor->m_sActorElevatorInfo.eAEState = static_cast<Hitman::eActorElevatorState>(state);
            actor->m_sActorElevatorInfo.nCellIdx = -1;
            for (uint32_t action : actions)
            {
                SCOPED_TRACE(testing::Message() << "elevator state " << state << ", action " << action);
                actor->Action = action;
                const bool exempt = action == 0x2000000A || action == 0x2000000C;
                const bool enterAllowed = state == Hitman::AE_WAITING_FORELEVATOR ||
                    state == Hitman::AE_INSIDE_ELEVATOR || exempt;
                const bool exitAllowed = state != Hitman::AE_MOVE_OUTSIDEELEVATOR || exempt;
                EXPECT_EQ(enter->Interruptable(actor), enterAllowed);
                EXPECT_EQ(enter->Breakable(actor), enterAllowed);
                EXPECT_EQ(exit->Interruptable(actor), exitAllowed);
                EXPECT_EQ(exit->Breakable(actor), exitAllowed);
                EXPECT_FALSE(travel->Interruptable(actor));
                EXPECT_TRUE(travel->Breakable(actor));
            }
            actor->m_sActorElevatorInfo.bMoving = true;
            EXPECT_TRUE(enter->ReleaseControl(actor, true));
            EXPECT_FALSE(actor->m_sActorElevatorInfo.bMoving);
            EXPECT_EQ(enter->ReleaseControl(actor, false), state == Hitman::AE_INSIDE_ELEVATOR);
            EXPECT_TRUE(exit->ReleaseControl(actor, true));
            EXPECT_EQ(exit->ReleaseControl(actor, false), state == Hitman::AE_NONE);
            EXPECT_TRUE(travel->ReleaseControl(actor, true));
            // The outside branch also advances the live path queue; its policy
            // counterpart is tested here without inventing a pathfinder graph.
            if (state != Hitman::AE_MOVE_OUTSIDEELEVATOR)
                EXPECT_FALSE(travel->ReleaseControl(actor, false));
        }
    }

    TEST_F(ZHM3GameDataInitTest, BaseDispatchBuildsOwnerResolvesSceneBodyBagAndActorStatics)
    {
        EngineData().GetSceneCom()->SetVal("BodyBag", static_cast<int>(BodyBag->GetRef()), CCOM_TYPE_REF);
        EngineData().m_pPathfinder4Data = nullptr;
        Game->Data.m_iPFBodyBagBoxTypeId = 123;
        PoisonActorStatics();
        InitThroughBase();
        EXPECT_EQ(Game->Data.m_pBodyBagGroup, BodyBag);
        EXPECT_EQ(Game->Data.m_iPFBodyBagBoxTypeId, -1);
        ExpectActorStaticsResolved();
    }

    TEST_F(ZHM3GameDataInitTest, MissingBodyBagAndLoadFailedGlobalProduceNativeDefaults)
    {
        EngineData().GetSceneCom()->RemoveVal("BodyBag", 0);
        ZEngineDataBase::GetGlobalCom()->RemoveVal("bLoadGameFailed", 0);
        Game->Data.m_pBodyBagGroup = BodyBag;
        Game->Data.m_bLoadError = true;
        Game->Data.m_bLoadErrorM00 = true;
        Game->Data.m_bForceBriefingM00 = true;
        InitThroughBase();
        EXPECT_EQ(Game->Data.m_pBodyBagGroup, nullptr);
        EXPECT_FALSE(Game->Data.m_bLoadError);
        EXPECT_FALSE(Game->Data.m_bLoadErrorM00);
        EXPECT_FALSE(Game->Data.m_bForceBriefingM00);
        bool remaining = true;
        ZEngineDataBase::GetGlobalCom()->GetVal("bLoadGameFailed", &remaining);
        EXPECT_FALSE(remaining);
    }

    TEST_F(ZHM3GameDataInitTest, LoadFailedBoolIsConsumedOnceAndM00FlagsResetOnEachInit)
    {
        auto* global = ZEngineDataBase::GetGlobalCom();
        global->SetVal("bLoadGameFailed", true);
        Game->Data.m_bLoadErrorM00 = true;
        Game->Data.m_bForceBriefingM00 = true;
        PoisonActorStatics();
        InitThroughBase();
        EXPECT_TRUE(Game->Data.m_bLoadError);
        EXPECT_FALSE(Game->Data.m_bLoadErrorM00);
        EXPECT_FALSE(Game->Data.m_bForceBriefingM00);
        ExpectActorStaticsResolved();
        bool remaining = true;
        global->GetVal("bLoadGameFailed", &remaining);
        EXPECT_FALSE(remaining);

        // Init allocates a fresh owner natively; release the first explicitly
        // before exercising a second lifecycle in the same process.
        Registry->Restore();
        DeleteMovesets(Owner);
        Owner = nullptr;
        Game->Data.m_pActorMoveSets = {};
        Menu->Before = LocomotionRegistry();
        Menu->Calls = 0;
        Game->Data.m_bLoadErrorM00 = true;
        Game->Data.m_bForceBriefingM00 = true;
        PoisonActorStatics();
        InitThroughBase();
        EXPECT_FALSE(Game->Data.m_bLoadError);
        EXPECT_FALSE(Game->Data.m_bLoadErrorM00);
        EXPECT_FALSE(Game->Data.m_bForceBriefingM00);
        ExpectActorStaticsResolved();
    }
}
