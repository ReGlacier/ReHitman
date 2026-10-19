#include <Glacier/ScriptEngine/FUNCTIONCONTROLLER.h>
#include <Glacier/ScriptEngine/Globals.h>
#include <Glacier/ScriptEngine/LocalVarEntry.h>
#include <Glacier/ScriptEngine/SCRIPTCREATOR.h>
#include <Glacier/ScriptEngine/SCRIPTFUNCTIONS.h>
#include <Glacier/ScriptEngine/ScriptEngine.h>
#include <Glacier/ScriptEngine/ScriptState.h>
#include <Glacier/ScriptEngine/ScriptStateInfo.h>
#include <Glacier/ScriptEngine/STATECONTROLLER.h>
#include <Glacier/ScriptEngine/SF.h>
#include <Glacier/ScriptEngine/ZScriptImportTable.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/EventBase/ZScheduledEvent.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <Windows.h>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <type_traits>

using namespace Glacier;

namespace
{
    static_assert(sizeof(g_lCurrentScriptMaxTime) == 8);
    static_assert(std::is_same_v<decltype(g_lCurrentScriptMaxTime), int64_t>);
    static_assert(std::is_array_v<ScriptInterfacesArray_t>);
    static_assert(sizeof(ScriptInterfaces) == sizeof(void*) * 716);
    static_assert(sizeof(ScriptState) == 0x40);
    static_assert(offsetof(ScriptState, m_pVariables) == 0x0C);
    static_assert(offsetof(ScriptState, m_pFunctionsVirtualTable) == 0x34);
    static_assert(offsetof(ScriptState, m_pThreadInfo) == 0x38);
    static_assert(sizeof(INTERNALSCRIPTFUNCTIONS) == 4);
    static_assert(sizeof(SCRIPTFUNCTIONS) == 0x6C);
    static_assert(sizeof(STATECONTROLLER) == 0x24);
    static_assert(offsetof(STATECONTROLLER, ProcessMessage) == 0x0C);
    static_assert(offsetof(SCRIPTCREATOR, ProcessMessage) == 0x18);
    static_assert(std::is_same_v<ProcessMessage_t, void (*)(ScriptState*, ZMSGID, const void*)>);
    static_assert(std::is_same_v<decltype(STATECONTROLLER::ProcessMessage), ProcessMessage_t>);

    template <typename T>
    struct RestoreGlobal
    {
        T& Slot;
        T Previous;
        explicit RestoreGlobal(T& slot) : Slot(slot), Previous(slot) {}
        ~RestoreGlobal() { Slot = Previous; }
    };

    float CountUntilFrameEnds(ScriptState* state)
    {
        if (++state->m_rThis == 3)
            state->m_pVariables = nullptr;
        return 1.0f;
    }

    float PopFrame(ScriptState* state)
    {
        ++state->m_rThis;
        state->m_pVariables = state->m_pVariables->m_pPrevVariables;
        return -3.0f;
    }

    class ScriptRegistryTest : public testing::Test
    {
    protected:
        RestoreGlobal<ZScriptC_ZMessage*> SavedMessages{g_pZScriptC_Messages};
        RestoreGlobal<const char**> SavedUniques{g_pZScriptC_Uniques};
        ZScriptC_Indexes RootIndexes[2]{{1, 1, 0x800}, {0, 0, 0x803}};
        ZScriptC_Indexes ChildIndexes[2]{{0, 2, 0x801}, {0, 0, 0x802}};
        ZScriptC_ZMessage Messages[2]{{"AB", RootIndexes}, {"CD", ChildIndexes}};
        const char* UniqueTexts[2]{"B", "_TAIL"};

        void SetUp() override
        {
            g_pZScriptC_Messages = nullptr;
            g_pZScriptC_Uniques = nullptr;
            ScriptEngine::InstallScriptMessages(Messages, UniqueTexts);
        }
    };

    class ScriptEvent final : public ZEventBase
    {
    public:
        const char* Name{"ScriptC"};
        int Calls{0};
        ZMSGID LastMessage{0};
        void* LastData{nullptr};
        void (*AfterCommand)(void*){nullptr};
        void* CommandContext{nullptr};
        const char* EventName() override { return Name; }
        int Command(ZMSGID message, ZDATA data) override
        {
            ++Calls;
            LastMessage = message;
            LastData = data;
            if (AfterCommand)
                AfterCommand(CommandContext);
            return 0;
        }
    };

    // Events remain stack-owned; detach their references before their destructors run.
    struct EventAttachments
    {
        ZGEOM& Geom;
        explicit EventAttachments(ZGEOM& geom) : Geom(geom) { Geom.CreateExData(); }
        ~EventAttachments() { Geom.m_pExData->_Events.Clear(); }
        void Add(ScriptEvent& event) { Geom.m_pExData->_Events.Add(event.GetRef()); }
    };

    class ScriptCoreEventsTest : public Tests::EngineFixture
    {
    protected:
        ZGeomBuffer* PreviousBuffer{nullptr};
        ZEventBuffer* PreviousEvents{nullptr};
        ZGeomEventListBuffers* PreviousEventLists{nullptr};
        const char* PreviousName{nullptr};
        ZBaseGeom* PreviousBase{nullptr};
        uint32_t PreviousDeleteType{0};

        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 4, 1024, 256, 1024);
        }

        void TearDown() override
        {
            auto* memory = EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager;
            while (memory->Count())
            {
                auto* base = *memory->Begin();
                if (auto* geom = base->GetGeom())
                    geom->Delete();
                else
                    base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        ZGEOM* MakeGeom()
        {
            auto* base = EngineData().m_pGeomBuffer->AllocGeom("script-core", ZGROUP::m_TypeId, nullptr);
            return base ? base->GetGeom() : nullptr;
        }
    };
}

TEST(ScriptEngineCore, BuiltHideoutLoadsWithAllScriptOrdinals)
{
    static_assert(sizeof(void*) == 4);
    struct LoadedModule
    {
        HMODULE Handle;
        ~LoadedModule()
        {
            if (Handle)
                FreeLibrary(Handle);
        }
    } module{LoadLibraryA(GLACIER_TESTS_HIDEOUT_DLL_PATH)};
    const DWORD loadError = module.Handle ? ERROR_SUCCESS : GetLastError();
    ASSERT_NE(module.Handle, nullptr)
        << "LoadLibraryA failed for '" << GLACIER_TESTS_HIDEOUT_DLL_PATH
        << "'; GetLastError=" << loadError;

    for (const auto ordinal : {ZScriptImportTable::Z_SF, ZScriptImportTable::Z_ISF,
                              ZScriptImportTable::Z_Scripts, ZScriptImportTable::Z_ScriptImports})
    {
        const auto address = GetProcAddress(module.Handle, MAKEINTRESOURCEA(ordinal));
        const DWORD exportError = address ? ERROR_SUCCESS : GetLastError();
        EXPECT_NE(address, nullptr)
            << "Missing script export ordinal " << static_cast<int>(ordinal)
            << "; GetLastError=" << exportError;
    }
}

TEST(ScriptEngineCore, RunningThreadUpdatesDllSlotWithoutReplacingEngineLink)
{
    RestoreGlobal<INTERNALSCRIPTFUNCTIONS> saved(ISF);
    INTERNALSCRIPTFUNCTIONS dll{};
    ScriptState first{};
    ScriptState second{};
    ISF.RunningThread = reinterpret_cast<ScriptState*>(&dll);

    ScriptEngine::SetRunningThread(&first);
    EXPECT_EQ(dll.RunningThread, &first);
    EXPECT_EQ(ISF.RunningThread, reinterpret_cast<ScriptState*>(&dll));
    ScriptEngine::SetRunningThread(&second);
    EXPECT_EQ(dll.RunningThread, &second);
    ScriptEngine::SetRunningThread(nullptr);
    EXPECT_EQ(dll.RunningThread, nullptr);
    EXPECT_EQ(ISF.RunningThread, reinterpret_cast<ScriptState*>(&dll));
}

TEST(ScriptEngineCore, RunNoBreakRepeatsEvenWhenEntryReturnsSleep)
{
    FUNCTIONCONTROLLER controller{CountUntilFrameEnds, 0, 0, nullptr, nullptr};
    LocalVarEntry frame{};
    frame.m_pFunctionController = &controller;
    ScriptState state{};
    state.m_pVariables = &frame;

    ScriptEngine::RunNoBreak(&state);
    EXPECT_EQ(state.m_rThis, 3u);
    EXPECT_EQ(state.m_pVariables, nullptr);
}

TEST(ScriptEngineCore, RunNoBreakReloadsFramesAndStopsAtNullController)
{
    FUNCTIONCONTROLLER controller{PopFrame, 0, 0, nullptr, nullptr};
    LocalVarEntry sentinel{};
    LocalVarEntry parent{};
    LocalVarEntry child{};
    parent.m_pFunctionController = &controller;
    parent.m_pPrevVariables = &sentinel;
    child.m_pFunctionController = &controller;
    child.m_pPrevVariables = &parent;
    ScriptState state{};
    state.m_pVariables = &child;

    ScriptEngine::RunNoBreak(&state);
    EXPECT_EQ(state.m_rThis, 2u);
    EXPECT_EQ(state.m_pVariables, &sentinel);
    ScriptEngine::RunNoBreak(&state);
    EXPECT_EQ(state.m_rThis, 2u);
}

TEST(ScriptEngineCore, RunNoBreakAcceptsEmptyFrameChain)
{
    ScriptState state{};
    ScriptEngine::RunNoBreak(&state);
    EXPECT_EQ(state.m_pVariables, nullptr);
}

TEST(ScriptEngineCore, TerminatePreservesOtherFlagsAndAcceptsNull)
{
    ScriptState state{};
    state.m_Flags = 0xA105;
    ScriptEngine::TerminateThread(&state);
    EXPECT_EQ(state.m_Flags, 0xA185);
    ScriptEngine::TerminateThread(nullptr);
    ScriptEngine::ResumeThread(nullptr);
    ScriptEngine::StopThread(nullptr);
    ScriptEngine::SetPriority(nullptr, 5);
    EXPECT_EQ(ScriptEngine::GetPriority(nullptr), 0);
}

TEST(ScriptEngineCore, PcDebugPrintDoesNotFormatArguments)
{
    int formattedCount = -1;
    SF_DebugPrint("%n", &formattedCount);
    EXPECT_EQ(formattedCount, -1);
}

TEST(ScriptEngineCore, InputAdvancesAndZeroHelpersRespectByteCounts)
{
    RestoreGlobal<uint8_t*> saved(g_pZScriptCDataBlock);
    uint8_t input[]{1, 2, 3, 4};
    uint8_t output[4]{};
    g_pZScriptCDataBlock = input;
    SF_Input(output, 2);
    SF_Input(output + 2, 2);
    EXPECT_EQ(std::memcmp(input, output, sizeof(input)), 0);
    EXPECT_EQ(g_pZScriptCDataBlock, input + sizeof(input));
    SF_Pack(output + 1, 2);
    EXPECT_EQ(output[0], 1);
    EXPECT_EQ(output[1], 0);
    EXPECT_EQ(output[2], 0);
    EXPECT_EQ(output[3], 4);
    SF_Unpack(output, 1);
    SF_GetZDefine("absent", output + 3, 1);
    for (auto value : output)
        EXPECT_EQ(value, 0);
    SF_Memset(output, 0xA5, 3);
    EXPECT_EQ(output[3], 0);
    SF_Memcpy(output, input, sizeof(input));
    EXPECT_EQ(std::memcmp(input, output, sizeof(input)), 0);
}

TEST(ScriptEngineCore, RestoredPcRegistryRoundTripsAll831MessageIds)
{
    RestoreGlobal<ZScriptC_ZMessage*> savedMessages(g_pZScriptC_Messages);
    RestoreGlobal<const char**> savedUniques(g_pZScriptC_Uniques);
    g_pZScriptC_Messages = nullptr;
    g_pZScriptC_Uniques = nullptr;
    ScriptEngine::InstallScriptMessages(ZScriptC_ZMessages, Uniques);
    ASSERT_EQ(g_pZScriptC_Messages, ZScriptC_ZMessages);
    ASSERT_EQ(g_pZScriptC_Uniques, Uniques);
    EXPECT_EQ(ScriptEngine::GetRegisterZMessageID("cam_entercamera"), 0x806);
    EXPECT_EQ(ScriptEngine::GetRegisterZMessageID("ho_happyfunness"), 0xB3E);
    EXPECT_EQ(ScriptEngine::GetRegisterZMessageID("CAM_ENTERCAMERA"), 0);
    EXPECT_EQ(ScriptEngine::GetRegisterZMessageID("cam_entercamera_extra"), 0);
    for (ZMSGID id = 0x800; id <= 0xB3E; ++id)
    {
        const char* name = ScriptEngine::GetZMessageName(id);
        ASSERT_STRNE(name, "<unknown>") << id;
        EXPECT_EQ(ScriptEngine::GetRegisterZMessageID(name), id) << name;
    }
    EXPECT_EQ(ZScriptC_MessageSizes[0xB3B - 0x800], 4);
    EXPECT_EQ(ZScriptC_MessageSizes[0xB3E - 0x800], 0);
}

TEST(ScriptEngineCore, InterfaceStorageHasWritableFirstAndLastSlots)
{
    RestoreGlobal<void*> first(ScriptInterfaces[0]);
    RestoreGlobal<void*> last(ScriptInterfaces[715]);
    int firstToken = 0;
    int lastToken = 0;
    ScriptInterfaces[0] = &firstToken;
    ScriptInterfaces[715] = &lastToken;
    EXPECT_EQ(ScriptInterfaces[0], &firstToken);
    EXPECT_EQ(ScriptInterfaces[715], &lastToken);
}

using ScriptCoreClockTest = Tests::EngineFixture;

TEST_F(ScriptCoreClockTest, TimeoutUsesSigned64BitBaselineAndStrict5000TickThreshold)
{
    RestoreGlobal<int64_t> saved(g_lCurrentScriptMaxTime);
    // EngineFixture's deterministic clock returns zero.
    g_lCurrentScriptMaxTime = -5000;
    EXPECT_FALSE(SF_CheckTimeout());
    g_lCurrentScriptMaxTime = -5001;
    EXPECT_TRUE(SF_CheckTimeout());
    g_lCurrentScriptMaxTime = int64_t{1} << 40;
    EXPECT_FALSE(SF_CheckTimeout());
    EXPECT_EQ(g_lCurrentScriptMaxTime, int64_t{1} << 40);
    g_lCurrentScriptMaxTime = -(int64_t{1} << 40);
    EXPECT_TRUE(SF_CheckTimeout());
}

TEST_F(ScriptRegistryTest, CompressedTrieRequiresExactCaseAndCompleteName)
{
    EXPECT_EQ(ScriptEngine::GetRegisterZMessageID("AB"), 0x800);
    EXPECT_EQ(ScriptEngine::GetRegisterZMessageID("ABC_TAIL"), 0x801);
    EXPECT_EQ(ScriptEngine::GetRegisterZMessageID("ABD"), 0x802);
    EXPECT_EQ(ScriptEngine::GetRegisterZMessageID("B"), 0x803);
    for (const char* name : {"", "A", "ABC", "ABC_TAI", "ABC_TAILX", "ab", "Z"})
        EXPECT_EQ(ScriptEngine::GetRegisterZMessageID(name), 0) << name;
    EXPECT_STREQ(ScriptEngine::GetZMessageName(0x801), "ABC_TAIL");
    EXPECT_STREQ(ScriptEngine::GetZMessageName(0x802), "ABD");
    EXPECT_STREQ(ScriptEngine::GetZMessageName(0xFFFF), "<unknown>");
}

TEST_F(ScriptRegistryTest, DestroyClearsBothSlotsAndRejectsPlaceholderRegistry)
{
    ScriptEngine::DestroyScriptMessages();
    EXPECT_EQ(g_pZScriptC_Messages, nullptr);
    EXPECT_EQ(g_pZScriptC_Uniques, nullptr);
    EXPECT_EQ(ScriptEngine::GetRegisterZMessageID("AB"), 0);
    ZScriptC_ZMessage placeholder{};
    ScriptEngine::InstallScriptMessages(&placeholder, UniqueTexts);
    EXPECT_EQ(g_pZScriptC_Messages, nullptr);
    g_pZScriptC_Uniques = UniqueTexts;
    ScriptEngine::DestroyScriptMessages();
    EXPECT_EQ(g_pZScriptC_Uniques, nullptr);
}

TEST_F(ScriptCoreEventsTest, SendScriptCommandProcessesEventRefOneAndFinishesDirectRun)
{
    auto* geom = MakeGeom();
    ASSERT_NE(geom, nullptr);
    ScriptEvent event;
    EventAttachments attached(*geom);
    attached.Add(event);
    ASSERT_EQ(event.GetRef(), 1u);
    int payload = 42;
    EXPECT_EQ(ScriptEngine::SendScriptCommand(geom->GetRef(), 0x812, &payload, 0), 0);
    EXPECT_EQ(event.Calls, 1);
    EXPECT_EQ(event.LastMessage, 0x812);
    EXPECT_EQ(event.LastData, &payload);
}

TEST_F(ScriptCoreEventsTest, SendScriptCommandFinishesEmptyAndLinkedRuns)
{
    auto* geom = MakeGeom();
    ASSERT_NE(geom, nullptr);
    ScriptEvent first;
    ScriptEvent unrelated;
    ScriptEvent last;
    unrelated.Name = "OtherEvent";
    EventAttachments attached(*geom);
    EXPECT_EQ(ScriptEngine::SendScriptCommand(geom->GetRef(), 0x813, nullptr, 0), 0);
    attached.Add(first);
    attached.Add(unrelated);
    attached.Add(last);
    EXPECT_EQ(ScriptEngine::SendScriptCommand(geom->GetRef(), 0x813, nullptr, 0), 0);
    EXPECT_EQ(first.Calls, 1);
    EXPECT_EQ(unrelated.Calls, 0);
    EXPECT_EQ(last.Calls, 1);
    ScriptSendCommand(geom, 0x814, nullptr);
    EXPECT_EQ(first.Calls, 2);
    EXPECT_EQ(unrelated.Calls, 0);
    EXPECT_EQ(last.Calls, 2);
}

TEST_F(ScriptCoreEventsTest, ScriptSendCommandReloadsExtendedDataAfterCallback)
{
    auto* geom = MakeGeom();
    ASSERT_NE(geom, nullptr);
    ScriptEvent first;
    ScriptEvent last;
    ExGeomData replacement;
    EventAttachments attached(*geom);
    attached.Add(first);
    attached.Add(last);
    RestoreGlobal<ExGeomData*> saved(geom->m_pExData);
    replacement._Events.Add(last.GetRef());
    struct Replacement
    {
        ZGEOM* Geom;
        ExGeomData* Data;
    } context{geom, &replacement};
    first.CommandContext = &context;
    first.AfterCommand = [](void* pointer)
    {
        auto* replacement = static_cast<Replacement*>(pointer);
        replacement->Geom->m_pExData = replacement->Data;
    };

    ScriptSendCommand(geom, 0x814, nullptr);
    EXPECT_EQ(first.Calls, 1);
    EXPECT_EQ(last.Calls, 0);
}

TEST_F(ScriptCoreEventsTest, FindScriptStateScansPastMismatchesAndMatchesCreatorParents)
{
    auto* geom = MakeGeom();
    ASSERT_NE(geom, nullptr);
    ScriptEvent first;
    ScriptEvent second;
    ZScheduledEvent firstSchedule(&first);
    ZScheduledEvent secondSchedule(&second);
    SCRIPTCREATOR wrong{};
    SCRIPTCREATOR parent{};
    SCRIPTCREATOR child{};
    wrong.m_pName = "Unrelated";
    parent.m_pName = "Base.Script";
    child.m_pName = "Derived";
    child.m_pParentCreator = &parent;
    ScriptState firstState{};
    ScriptState secondState{};
    firstState.m_pCreator = &wrong;
    secondState.m_pCreator = &child;
    ScriptStateInfo firstInfo{&firstState, nullptr};
    ScriptStateInfo secondInfo{&secondState, nullptr};
    firstSchedule.m_pStoredStack = reinterpret_cast<char*>(&firstInfo);
    secondSchedule.m_pStoredStack = reinterpret_cast<char*>(&secondInfo);
    first.m_pScheduleEvent = &firstSchedule;
    second.m_pScheduleEvent = &secondSchedule;
    EventAttachments attached(*geom);
    attached.Add(first);
    attached.Add(second);

    EXPECT_EQ(ScriptEngine::FindScriptStateByRef(geom->GetRef(), "base_script_extra"), second.GetRef());
    EXPECT_EQ(ScriptEngine::FindScriptStateByRef(geom->GetRef(), "DERIVED"), second.GetRef());
    EXPECT_EQ(ScriptEngine::FindScriptStateByRef(geom->GetRef(), "Missing"), 0u);
    EXPECT_EQ(ScriptEngine::GetAlienScriptState(second.GetRef()), &secondState);

    FUNCTIONCONTROLLER entry{};
    const FUNCTIONCONTROLLER* table[]{nullptr, &entry};
    secondState.m_pFunctionsVirtualTable = table;
    EXPECT_EQ(ScriptEngine::GetAlienVirtualTableEntry(second.GetRef(), sizeof(void*)), &entry);
    EXPECT_EQ(ScriptEngine::GetAlienVirtualTableEntry(second.GetRef(), 0), nullptr);
}
