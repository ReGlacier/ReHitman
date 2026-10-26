#include <Glacier/ScriptEngine/ZScriptC.h>
#include <Glacier/ScriptEngine/Globals.h>
#include <Glacier/ScriptEngine/ScriptEngine.h>
#include <Glacier/ScriptEngine/ScriptState.h>
#include <Glacier/ScriptEngine/ScriptStateInfo.h>
#include <Glacier/ScriptEngine/SCRIPTCREATOR.h>
#include <Glacier/ScriptEngine/STATECONTROLLER.h>
#include <Glacier/ScriptEngine/LocalVarEntry.h>
#include <Glacier/ScriptEngine/AsyncCall_Struct.h>
#include <Glacier/ScriptEngine/MessageCue.h>
#include <Glacier/EventBase/ZScheduledScript.h>
#include <Glacier/EventBase/ZScheduledUpdate.h>
#include <Glacier/EventBase/ScriptCoroutineScheduler.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/ZOffsetAlloc.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <type_traits>

using namespace Glacier;

namespace Glacier
{
    extern bool s_bSleeperChanged;
    extern bool g_bBlockSchedUpdate;
    extern bool s_bFreedPriorities[ZScheduledEvent::MAX_PRIORITIES_NR];
}

namespace
{
    static_assert(sizeof(ZScheduledEvent) == 0x1C);
    static_assert(!std::has_virtual_destructor_v<ZScheduledEvent>);
    static_assert(offsetof(ZScheduledEvent, m_tNextRun) == 0x18);
    static_assert(sizeof(ZScriptC) == 0x38);
    static_assert(sizeof(ScriptState) == 0x40);
    static_assert(offsetof(LocalVarEntry, m_lFunctionIndex) == 0x0C);
    static_assert(offsetof(FUNCTIONCONTROLLER, m_lFrameSize) == 0x04);

    template <typename T>
    struct SavedGlobal
    {
        T& Slot;
        T Value;
        explicit SavedGlobal(T& slot) : Slot(slot), Value(slot) {}
        ~SavedGlobal() { Slot = Value; }
    };

    uint32_t PackedSchedulerWord(const ZScheduledEvent& event)
    {
        uint32_t word;
        std::memcpy(&word, reinterpret_cast<const char*>(&event) + 0x14, sizeof(word));
        return word;
    }

    void SetPackedSchedulerWord(ZScheduledEvent& event, uint32_t word)
    {
        std::memcpy(reinterpret_cast<char*>(&event) + 0x14, &word, sizeof(word));
    }

    struct SchedulerSignals
    {
        bool SleeperChanged{s_bSleeperChanged};
        bool FreedPriorities[16];
        SchedulerSignals()
        {
            std::memcpy(FreedPriorities, s_bFreedPriorities, sizeof(FreedPriorities));
            s_bSleeperChanged = false;
            std::memset(s_bFreedPriorities, 0, sizeof(FreedPriorities));
        }
        ~SchedulerSignals()
        {
            s_bSleeperChanged = SleeperChanged;
            std::memcpy(s_bFreedPriorities, FreedPriorities, sizeof(FreedPriorities));
        }
    };

    struct SchedulerQueues
    {
        SavedGlobal<ZScheduledUpdate*> Previous{ZScheduledUpdate::s_pScheduler};
        ZScheduledUpdate Scheduler;
        ~SchedulerQueues()
        {
            // Nodes are test-owned, not owned by the scheduler's pool allocator.
            for (auto& queue : Scheduler.m_pRunningThreads)
                queue.m_pLast = nullptr;
            Scheduler.m_pSleepingThreads.m_pLast = nullptr;
        }
    };

    class CoroutineWordProbe final : public ZEventBase
    {
    public:
        ZScheduledEvent* Scheduled{nullptr};
        uint32_t IncomingBytes{0};
        bool SawRunning{false};
        void SchedUpdate() override
        {
            IncomingBytes = g_lStoredStackLength;
            SawRunning = (PackedSchedulerWord(*Scheduled) & 0x40000000u) != 0;
            g_lStoredStackLength = 55;
            Scheduled->m_bChanged = 1;
        }
    };

    class RuntimeClock final : public ZSysInterface
    {
    public:
        RuntimeClock() : ZSysInterface(0) {}
        int64_t Now{0};
        int64_t Step{0};
        void Init() override {}
        void PrintStatus() override {}
        bool WindowDoMessages(void*) override { return false; }
        void CloseDownMain() override {}
        void CloseAllWindows() override {}
        void ReloadDLLs() override {}
        void EditorMessage(int, void*, int) override {}
        ZDllBase* AddDll(const char*) override { return nullptr; }
        bool RemoveDll(ZDllBase*) override { return false; }
        void ReloadRender() override {}
        void CloseForRestart() override {}
        void InitConfiguration() override {}
        void SetGameName(const char*) override {}
        void SetEngineData(ZEngineDataBase* data) override { m_pEngineData = data; }
        MYSTR ConvertFileName(const char* name) override { return MYSTR(name ? name : ""); }
        void RunMain(char*) override {}
        bool RunMainOnce(bool) override { return false; }
        void DumpAutoShots() override {}
        TIMETYPE StepTime() override { return TIMETYPE(0); }
        void StillFrame() override {}
        void ClearTime() override {}
        void ResetTime() override {}
        void CalcCycSec() override {}
        void Sleep(float) override {}
        int64_t TimeStampCounter(const char*, int) override
        {
            const int64_t result = Now;
            Now += Step;
            return result;
        }
    };

    class RuntimeEvent final : public ZScriptC
    {
    public:
        bool Removed{false};
        void Remove() override { Removed = true; }
    };

    // Keep fork tests independent of the real scheduler queues and pool allocator.
    class RuntimeThread final : public ZScheduledScript
    {
    public:
        explicit RuntimeThread(ZEventBase* event) : ZScheduledScript(event) {}
        RuntimeThread* ForkTarget{nullptr};
        ZScheduledEvent* Fork() override
        {
            ForkTarget->m_pThread = m_pThread ? m_pThread : this;
            m_pThread = ForkTarget;
            ForkTarget->m_lPriority = m_lPriority;
            return ForkTarget;
        }
    };

    struct RuntimeContext
    {
        LocalVarEntry* Replacement;
        RuntimeEvent* Event;
        ZScheduledEvent* ScheduledReplacement;
        int Calls;
        uint32_t Capacity;
        uint16_t FunctionDuringMessage;
        uint16_t ExitDuringMessage;
        uintptr_t LinkOffset;
        uintptr_t PayloadOffset;
        ZOffsetAlloc* OuterAllocator;
        bool NestedAllocatorMatches;
        ZMSGID ReceivedMessage;
        const void* ReceivedPayload;
        const SCRIPTCREATOR* HandlerDuringMessage;
        uint8_t DamagePayload[0x38];
    };

    RuntimeContext& Context(ScriptState* state)
    {
        return *static_cast<RuntimeContext*>(state->m_pScriptVariables);
    }

    float YieldScriptFrame(ScriptState* state)
    {
        auto& context = Context(state);
        ++context.Calls;
        context.Capacity = ScriptEngine::AllocSize(state->m_pVariables);
        return 0.25f;
    }

    float Continue(ScriptState* state)
    {
        ++Context(state).Calls;
        return -3.0f;
    }

    float ReplaceScheduledThread(ScriptState* state)
    {
        auto& context = Context(state);
        ++context.Calls;
        context.Event->m_pScheduleEvent = context.ScheduledReplacement;
        return 0.25f;
    }

    float Stop(ScriptState* state)
    {
        ++Context(state).Calls;
        return -7.0f;
    }

    void ReplaceMessageFrame(ScriptState* state, ZMSGID, const void*)
    {
        auto& context = Context(state);
        ++context.Calls;
        context.FunctionDuringMessage = state->m_pVariables->m_lFunctionIndex;
        context.ExitDuringMessage = state->m_pVariables->m_lExitFunctionIndex;
        if (context.Replacement)
            state->m_pVariables = context.Replacement;
    }

    void CaptureActorDamage(ScriptState* state, ZMSGID message, const void* payload)
    {
        auto& context = Context(state);
        ++context.Calls;
        context.ReceivedMessage = message;
        context.ReceivedPayload = payload;
        context.HandlerDuringMessage = state->m_pMessageHandler;
        context.FunctionDuringMessage = state->m_pVariables->m_lFunctionIndex;
        EXPECT_NE(state->m_Flags & ZSC_FLAG_HANDLING_MESSAGE, 0);
        ASSERT_NE(payload, nullptr);
        std::memcpy(context.DamagePayload, payload, sizeof(context.DamagePayload));
    }

    void NestedMessage(ScriptState* state, ZMSGID message, const void*)
    {
        auto& context = Context(state);
        ++context.Calls;
        if (context.Calls == 1)
        {
            context.OuterAllocator = g_pMessageAllocator;
            context.Event->Command(message, nullptr);
        }
        else
        {
            context.NestedAllocatorMatches = context.OuterAllocator == g_pMessageAllocator;
            context.LinkOffset = reinterpret_cast<uintptr_t>(g_pMessageAllocator->m_pLinks) -
                reinterpret_cast<uintptr_t>(g_pMessageAllocator);
            void* payload = ScriptEngine::Alloc(12, __FILE__, __LINE__);
            context.PayloadOffset = reinterpret_cast<uintptr_t>(payload) - reinterpret_cast<uintptr_t>(g_pMessageAllocator);
            ScriptEngine::Free(payload);
        }
    }

    const ZROUTCLASSINFO RuntimeScriptInfo("RuntimeScriptProbe", sizeof(RuntimeEvent), nullptr,
        "RuntimeScriptProbe", "ZGEOM", 1, 0, nullptr);

    class ZScriptCRuntimeTest : public Tests::EngineFixture
    {
    protected:
        SavedGlobal<ZMallocSimple> SavedAllocator{g_ScriptAllocator};
        SavedGlobal<ZOffsetAlloc*> SavedMessageAllocator{g_pMessageAllocator};
        SavedGlobal<INTERNALSCRIPTFUNCTIONS> SavedISF{ISF};
        SavedGlobal<ZScheduledScript*> SavedRunningScript{g_pZSC};
        SavedGlobal<ScriptState*> SavedCurrentState{g_pCurrentSS};
        SavedGlobal<ZREF> SavedRootRef{s_CurrentRootScriptCRef};
        SavedGlobal<int64_t> SavedTimestamp{g_lCurrentScriptMaxTime};
        SavedGlobal<uint32_t> SavedLoadCount{lScriptLoadedCount};
        SavedGlobal<StringMap*> SavedStringMap{s_pStringMap};
        SavedGlobal<const char*> SavedGeomName{g_pGeomName};
        SavedGlobal<ZBaseGeom*> SavedBaseGeom{g_pBaseGeom};
        SavedGlobal<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        char Heap[16384]{};
        INTERNALSCRIPTFUNCTIONS DllISF{};
        ZGeomBuffer* PreviousBuffer{nullptr};
        ZEventBuffer* PreviousEvents{nullptr};
        ZGeomEventListBuffers* PreviousEventLists{nullptr};
        ZSysInterface* FixtureInterface{nullptr};
        RuntimeClock* Clock{nullptr};
        RuntimeEvent* Event{nullptr};
        RuntimeThread* Thread{nullptr};
        RuntimeThread* ForkThread{nullptr};
        ZMessageResolver* CameraResolver{nullptr};
        uint32_t PreviousCameraId{0};
        FUNCTIONCONTROLLER Run{YieldScriptFrame, 0x70, 0x20, nullptr, nullptr};
        int RootTable{0};
        STATECONTROLLER Controller{&Run, nullptr, nullptr, nullptr, &RootTable, 0, 2, nullptr, nullptr, nullptr};
        SCRIPTCREATOR Creator{};
        ScriptStateInfo* Info{nullptr};

        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            EngineFixture::SetUp();
            FixtureInterface = g_pSysInterface;
            Clock = ZUniMemory::New<RuntimeClock>();
            Clock->SetEngineData(&EngineData());
            g_ScriptAllocator = ZMallocSimple(0x800, 4);
            g_ScriptAllocator.AddBlock(Heap, sizeof(Heap));
            g_pMessageAllocator = nullptr;
            lScriptLoadedCount = 0;
            s_pStringMap = nullptr;
            ISF.RunningThread = reinterpret_cast<ScriptState*>(&DllISF);
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 2, 512, 128, 512);
            Event = ZUniMemory::New<RuntimeEvent>();
            Event->InitBaseConRout(&RuntimeScriptInfo);
            Thread = ZUniMemory::New<RuntimeThread>(Event);
            ForkThread = ZUniMemory::New<RuntimeThread>(Event);
            Thread->ForkTarget = ForkThread;
            Event->m_pScheduleEvent = Thread;
            Creator.m_pName = "Runtime_Test";
            Creator.m_pStateController = &Controller;
            Creator.m_lScriptVariablesSize = sizeof(RuntimeContext);
            Creator.m_lStateVariablesSize = 16;
            auto* base = EngineData().m_pGeomBuffer->AllocGeom("runtime-test", ZGROUP::m_TypeId, nullptr);
            ASSERT_NE(base, nullptr);
            Event->m_pBaseGeom = base->GetGeom();
            Info = Event->CreateScript(&Creator);
            Event->m_pBaseGeom = nullptr;
            ASSERT_NE(Info, nullptr);
            Thread->SetUserData(Info);
            Info->m_pRootScriptState->m_pThreadInfo = Thread;
            Context(Info->m_pRootScriptState).Event = Event;
            for (auto& resolver : ZMessageResolver::GetResolvers())
            {
                if (std::strcmp(resolver.m_MessageName, "CAM_ENTERCAMERA") == 0)
                {
                    CameraResolver = &resolver;
                    PreviousCameraId = resolver.m_MessageID;
                    resolver.m_MessageID = 0x806;
                    break;
                }
            }
            ASSERT_NE(CameraResolver, nullptr);
        }

        void TearDown() override
        {
            if (ForkThread && ForkThread->GetUserData())
            {
                Event->m_pScheduleEvent = ForkThread;
                Event->FreeThread(static_cast<ScriptStateInfo*>(ForkThread->GetUserData()));
            }
            if (Thread && Thread->GetUserData())
            {
                Thread->m_pThread = nullptr;
                Event->m_pScheduleEvent = Thread;
                Event->FreeThread(static_cast<ScriptStateInfo*>(Thread->GetUserData()));
            }
            if (Event)
            {
                Event->m_pScheduleEvent = nullptr;
                Event->m_pBaseGeom = nullptr;
            }
            ZUniMemory::Delete(ForkThread);
            ZUniMemory::Delete(Thread);
            ZUniMemory::Delete(Event);
            if (CameraResolver)
                CameraResolver->m_MessageID = PreviousCameraId;
            EXPECT_TRUE(g_ScriptAllocator.CheckAllFreed());
            auto* memory = EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager;
            while (memory->Count())
            {
                auto* base = *memory->Begin();
                base->GetGeom()->Delete();
            }
            g_pSysInterface = FixtureInterface;
            Clock->SetEngineData(nullptr);
            ZUniMemory::Delete(Clock);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
        }

        ScriptState* Root() { return Info->m_pRootScriptState; }
        RuntimeContext& Data() { return Context(Root()); }
        template <typename T>
        T* Alloc() { return static_cast<T*>(ScriptEngine::Alloc(sizeof(T), __FILE__, __LINE__)); }
    };
}

TEST_F(ZScriptCRuntimeTest, CreateScriptInitializesThePcRootStateContract)
{
    EXPECT_EQ(Info->m_pCurrentScriptState, Root());
    EXPECT_EQ(Root()->m_pCreator, &Creator);
    EXPECT_EQ(Root()->m_pStateController, &Controller);
    EXPECT_EQ(Root()->m_pFunctionsVirtualTable, &RootTable);
    EXPECT_EQ(Root()->m_Flags, 0x224);
    EXPECT_EQ(Root()->m_pVariables->m_pFunctionController, nullptr);
    EXPECT_EQ(Root()->m_pVariables->m_pPrevVariables, nullptr);
    EXPECT_EQ(Root()->m_pVariables->m_pNextVariables, nullptr);
    EXPECT_EQ(Root()->m_pAsyncCall, nullptr);
    EXPECT_NE(Root()->m_pStateVariables, nullptr);
    EXPECT_NE(Root()->m_pScriptVariables, nullptr);
    EXPECT_NE(Root()->m_rThis, 0u);
    EXPECT_EQ(Event->m_pScriptCreator, nullptr);
    EXPECT_EQ(Event->m_pStoredDataBlock, nullptr);
}

TEST_F(ZScriptCRuntimeTest, SchedulerUsesControllerWordAtPlusFourForFrameCapacity)
{
    Root()->m_Flags = 0;
    Event->SchedUpdate();
    EXPECT_GE(Data().Capacity, Run.m_lFrameSize);
    EXPECT_EQ(Data().Calls, 1);
    EXPECT_EQ(Thread->m_tNextRun.secs, 256);
    EXPECT_EQ(DllISF.RunningThread, Root());
    EXPECT_EQ(s_CurrentRootScriptCRef, Event->GetRef());
}

TEST_F(ZScriptCRuntimeTest, SchedulerKeepsHighTimestampBitsAndYieldsAt5000Ticks)
{
    Clock->Now = (int64_t{1} << 40) + 123;
    Clock->Step = 5000;
    const int64_t expectedBaseline = Clock->Now;
    Run.m_pEntryPoint = Continue;
    Root()->m_pVariables->m_pFunctionController = &Run;
    Root()->m_Flags = 0;
    Event->SchedUpdate();
    EXPECT_EQ(g_lCurrentScriptMaxTime, expectedBaseline);
    EXPECT_EQ(Data().Calls, 1);
    EXPECT_EQ(Thread->m_tNextRun.secs, 0);
}

TEST_F(ZScriptCRuntimeTest, SchedulerReloadsTheScheduledThreadAfterTheEntrypoint)
{
    Run.m_pEntryPoint = ReplaceScheduledThread;
    Root()->m_pVariables->m_pFunctionController = &Run;
    Root()->m_Flags = 0;
    Data().ScheduledReplacement = ForkThread;
    Thread->m_tNextRun.secs = 123;
    Event->SchedUpdate();
    EXPECT_EQ(ForkThread->m_tNextRun.secs, 256);
    EXPECT_EQ(Thread->m_tNextRun.secs, 123);
}

TEST_F(ZScriptCRuntimeTest, SchedulerWithoutStateInfoDispatchesVirtualRemove)
{
    Thread->SetUserData(nullptr);
    Event->m_lRoutCases |= 0x20;
    Event->SchedUpdate();
    EXPECT_TRUE(Event->Removed);
    EXPECT_EQ(Event->m_lRoutCases & 0x20, 0);
    Thread->SetUserData(Info);
}

TEST_F(ZScriptCRuntimeTest, CommandMarksFunctionIndexAndRestoresTheReplacementFrame)
{
    Root()->m_Flags = 0;
    Controller.ProcessMessage = ReplaceMessageFrame;
    auto* original = Root()->m_pVariables;
    original->m_lFunctionIndex = 3;
    original->m_lExitFunctionIndex = 0x1234;
    auto* replacement = Alloc<LocalVarEntry>();
    replacement->m_lFunctionIndex = 0x8005;
    replacement->m_lExitFunctionIndex = 0x4567;
    replacement->m_pPrevVariables = original;
    original->m_pNextVariables = replacement;
    Data().Replacement = replacement;
    Event->Command(0x800, nullptr);
    EXPECT_EQ(Data().FunctionDuringMessage, 0x8003);
    EXPECT_EQ(Data().ExitDuringMessage, 0x1234);
    EXPECT_EQ(replacement->m_lFunctionIndex, 5);
    EXPECT_EQ(replacement->m_lExitFunctionIndex, 0x4567);
    EXPECT_EQ(original->m_lFunctionIndex, 0x8003);
    EXPECT_EQ(Root()->m_pMessageHandler, nullptr);
    EXPECT_EQ(Root()->m_Flags & ZSC_FLAG_HANDLING_MESSAGE, 0);
}

TEST_F(ZScriptCRuntimeTest, CommandPreservesAnAlreadySetFunctionMarker)
{
    Root()->m_Flags = 0;
    Controller.ProcessMessage = ReplaceMessageFrame;
    Root()->m_pVariables->m_lFunctionIndex = 0x8003;
    Event->Command(0x800, nullptr);
    EXPECT_EQ(Root()->m_pVariables->m_lFunctionIndex, 0x8003);
}

TEST_F(ZScriptCRuntimeTest, NestedCommandSharesThePcInlineMessageArena)
{
    Root()->m_Flags = 0;
    Controller.ProcessMessage = NestedMessage;
    Event->Command(0x800, nullptr);
    EXPECT_EQ(Data().Calls, 2);
    EXPECT_TRUE(Data().NestedAllocatorMatches);
    EXPECT_EQ(Data().LinkOffset, sizeof(ZOffsetAlloc));
    EXPECT_EQ(Data().PayloadOffset, 0x118u);
    EXPECT_EQ(g_pMessageAllocator, nullptr);
    EXPECT_EQ(g_pZSC, nullptr);
    EXPECT_EQ(Root()->m_pVariables->m_lFunctionIndex, 0);
}

TEST_F(ZScriptCRuntimeTest, CommandQueueDeduplicatesInlinePayloadsAndTracksItsTail)
{
    Root()->m_Flags = ZSC_FLAG_SKIP_MESSAGE_QUEUE;
    uint32_t payload[2]{1, 2};
    Event->Command(0x800, payload);
    Event->Command(0x800, payload);
    EXPECT_EQ(Root()->m_Flags >> 12, 1);
    auto* first = Root()->m_pMessageCue;
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(first->m_pLast, first);
    EXPECT_EQ(std::memcmp(first->GetData(), payload, sizeof(payload)), 0);
    payload[0] = 3;
    Event->Command(0x800, payload);
    EXPECT_EQ(Root()->m_Flags >> 12, 2);
    ASSERT_NE(first->m_pNext, nullptr);
    EXPECT_EQ(first->m_pLast, first->m_pNext);
    EXPECT_EQ(first->m_pNext->m_pNext, nullptr);
}

TEST_F(ZScriptCRuntimeTest, ActorDamageStateHandlerReceivesTheOriginalFullPayload)
{
    Root()->m_Flags = 0;
    Controller.ProcessMessage = CaptureActorDamage;
    Creator.ProcessMessage = ReplaceMessageFrame;
    uint32_t payload[14]{};
    payload[6] = 37;
    payload[13] = 0x12345678;
    static_assert(sizeof(payload) == 0x38);

    EXPECT_EQ(Event->DoEvent(0x20, 0x921, payload), 0);

    EXPECT_EQ(Data().Calls, 1);
    EXPECT_EQ(Data().ReceivedMessage, 0x921);
    EXPECT_EQ(Data().ReceivedPayload, payload);
    EXPECT_EQ(std::memcmp(Data().DamagePayload, payload, sizeof(payload)), 0);
    EXPECT_EQ(Data().HandlerDuringMessage, &Creator);
    EXPECT_EQ(Data().FunctionDuringMessage, 0x8000);
    EXPECT_EQ(Root()->m_pMessageHandler, nullptr);
    EXPECT_EQ(Root()->m_pVariables->m_lFunctionIndex, 0);
    EXPECT_EQ(Root()->m_Flags, 0);
    EXPECT_EQ(g_pMessageAllocator, nullptr);
}

TEST_F(ZScriptCRuntimeTest, ActorDamageFallsBackThroughCreatorsAndRestoresTheHandlerCursor)
{
    Root()->m_Flags = 0;
    SCRIPTCREATOR ancestor{};
    SCRIPTCREATOR parent{};
    SCRIPTCREATOR previousHandler{};
    ancestor.ProcessMessage = CaptureActorDamage;
    parent.m_pParentCreator = &ancestor;
    Creator.m_pParentCreator = &parent;
    Root()->m_pMessageHandler = &previousHandler;
    uint32_t payload[14]{};
    payload[13] = 1;

    Event->Command(0x921, payload);

    EXPECT_EQ(Data().Calls, 1);
    EXPECT_EQ(Data().ReceivedMessage, 0x921);
    EXPECT_EQ(Data().ReceivedPayload, payload);
    EXPECT_EQ(std::memcmp(Data().DamagePayload, payload, sizeof(payload)), 0);
    // PC advances the cursor past the selected creator before invoking it.
    EXPECT_EQ(Data().HandlerDuringMessage, nullptr);
    EXPECT_EQ(Root()->m_pMessageHandler, &previousHandler);
    EXPECT_EQ(Root()->m_Flags, 0);
    Root()->m_pMessageHandler = nullptr;
    Creator.m_pParentCreator = nullptr;
}

TEST_F(ZScriptCRuntimeTest, ActorDamageQueueCopiesAndDeduplicatesAllBytesThenReplaysInlineData)
{
    Root()->m_Flags = ZSC_FLAG_SKIP_MESSAGE_QUEUE;
    Controller.ProcessMessage = CaptureActorDamage;
    uint32_t payload[14]{};
    payload[6] = 37;
    payload[13] = 1;
    ASSERT_EQ(ZScriptC_MessageSizes[0x921 - 0x800], 0x38);
    Event->Command(0x921, payload);
    Event->Command(0x921, payload);
    EXPECT_EQ(Root()->m_Flags >> 12, 1);
    payload[13] = 2;
    Event->Command(0x921, payload);
    ASSERT_EQ(Root()->m_Flags >> 12, 2);
    auto* first = Root()->m_pMessageCue;
    ASSERT_NE(first, nullptr);
    auto* second = first->m_pNext;
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(first->m_pLast, second);
    EXPECT_EQ(std::memcmp(second->GetData(), payload, sizeof(payload)), 0);
    payload[13] = 1;
    EXPECT_EQ(std::memcmp(first->GetData(), payload, sizeof(payload)), 0);

    // Each slice yields after one replay, before the normal run entry executes.
    Clock->Step = 5000;
    Root()->m_Flags &= ~ZSC_FLAG_SKIP_MESSAGE_QUEUE;
    Event->SchedUpdate();
    EXPECT_EQ(Data().Calls, 1);
    EXPECT_EQ(Data().ReceivedMessage, 0x921);
    EXPECT_EQ(std::memcmp(Data().DamagePayload, payload, sizeof(payload)), 0);
    EXPECT_EQ(Root()->m_pMessageCue, second);
    EXPECT_EQ(Root()->m_Flags >> 12, 1);
    ASSERT_NE(Root()->m_pMessageCue, nullptr);
    EXPECT_EQ(Root()->m_pMessageCue->m_pLast, second);

    payload[13] = 2;
    Event->SchedUpdate();
    EXPECT_EQ(Data().Calls, 2);
    EXPECT_EQ(std::memcmp(Data().DamagePayload, payload, sizeof(payload)), 0);
    EXPECT_EQ(Root()->m_pMessageCue, nullptr);
    EXPECT_EQ(Root()->m_Flags, 0);
    EXPECT_EQ(g_pMessageAllocator, nullptr);
}

TEST_F(ZScriptCRuntimeTest, CommandQueuesTheFullPcMessageRangeIncludingTheFormerlyMissingTail)
{
    Root()->m_Flags = ZSC_FLAG_SKIP_MESSAGE_QUEUE;
    uint8_t payload[256]{};
    for (ZMSGID message : {ZMSGID{0xB12}, ZMSGID{0xB3E}})
    {
        SCOPED_TRACE(message);
        const auto size = ZScriptC_MessageSizes[message - 0x800];
        ASSERT_LE(size, sizeof(payload));
        Event->Command(message, payload);
        auto* queued = Root()->m_pMessageCue;
        ASSERT_NE(queued, nullptr);
        auto* tail = queued->m_pLast;
        ASSERT_NE(tail, nullptr);
        EXPECT_EQ(tail->msg, message);
        EXPECT_EQ(std::memcmp(tail->GetData(), payload, size), 0);
    }
    EXPECT_EQ(Root()->m_Flags >> 12, 2);
    Event->Command(0xB3F, payload);
    EXPECT_EQ(Root()->m_Flags >> 12, 2);
}

TEST_F(ZScriptCRuntimeTest, ForkAllocatesRunAndEnterFramesUsingThePcSizeWord)
{
    FUNCTIONCONTROLLER enter{YieldScriptFrame, 0x60, 0x14, nullptr, nullptr};
    int targetTable = 0;
    STATECONTROLLER target{&Run, &enter, nullptr, nullptr, &targetTable, 0, 1, nullptr, nullptr, nullptr};
    auto* forked = Event->ForkState(&target);
    ASSERT_NE(forked, nullptr);
    EXPECT_EQ(forked->m_pScriptVariables, Root()->m_pScriptVariables);
    EXPECT_NE(forked->m_pStateVariables, Root()->m_pStateVariables);
    EXPECT_EQ(forked->m_pFunctionsVirtualTable, &RootTable);
    EXPECT_EQ(forked->m_pThreadInfo, ForkThread);
    auto* enterFrame = forked->m_pVariables;
    auto* freeFrame = enterFrame->m_pPrevVariables;
    ASSERT_NE(freeFrame, nullptr);
    auto* runFrame = freeFrame->m_pPrevVariables;
    ASSERT_NE(runFrame, nullptr);
    EXPECT_GE(ScriptEngine::AllocSize(enterFrame), enter.m_lFrameSize);
    EXPECT_GE(ScriptEngine::AllocSize(runFrame), Run.m_lFrameSize);
    EXPECT_EQ(enterFrame->m_lExitFunctionIndex, 0x7FFF);
    EXPECT_EQ(freeFrame->m_lExitFunctionIndex, 0x7FFF);
    EXPECT_EQ(runFrame->m_lExitFunctionIndex, 0xFFFF);
    EXPECT_EQ(runFrame->m_pNextVariables, freeFrame);
    EXPECT_EQ(freeFrame->m_pNextVariables, enterFrame);
    EXPECT_EQ(Event->GetNrThreads(), 2);
    EXPECT_TRUE(Event->IsValidThread(forked));
}

TEST_F(ZScriptCRuntimeTest, AlienAsyncUnlinkUsesTheAsyncFramesPredecessor)
{
    Root()->m_Flags = ZSC_FLAG_ALIEN_CALL_ACTIVE | ZSC_FLAG_ALIEN_ASYNC_UNLINK | ZSC_FLAG_ASYNC_WAITING;
    auto* runFrame = Root()->m_pVariables;
    runFrame->m_pFunctionController = &Run;
    auto* async = Alloc<AsyncCall_Struct>();
    auto* asyncFrame = Alloc<LocalVarEntry>();
    asyncFrame->m_pPrevVariables = runFrame;
    runFrame->m_pNextVariables = asyncFrame;
    async->m_pLVE = asyncFrame;
    Root()->m_pAsyncCall = async;
    auto* alien = Alloc<ScriptState>();
    auto* returnedFrame = Alloc<LocalVarEntry>();
    alien->m_pVariables = returnedFrame;
    alien->m_Flags = ZSC_FLAG_ALIEN_ASYNC_UNLINK;
    Root()->m_pAlienCall = alien;
    Event->SchedUpdate();
    EXPECT_EQ(Root()->m_pAlienCall, nullptr);
    EXPECT_EQ(returnedFrame->m_pPrevVariables, runFrame);
    EXPECT_EQ(runFrame->m_pNextVariables, returnedFrame);
    EXPECT_EQ(Root()->m_Flags & ZSC_FLAG_ALIEN_ASYNC_UNLINK, 0);
    EXPECT_EQ(Info->m_pCurrentScriptState, Root());
}

TEST_F(ZScriptCRuntimeTest, ThreadAccessorsAndNullSchedulerTermination)
{
    EXPECT_EQ(Event->GetRootScriptState(), Root());
    EXPECT_TRUE(Event->IsValidThread(Root()));
    ScriptState unrelated{};
    EXPECT_FALSE(Event->IsValidThread(&unrelated));
    EXPECT_EQ(Event->GetNrThreads(), 1);
    EXPECT_EQ(Event->GetSchedEvent(), Thread);
    Thread->m_lPriority = 7;
    Thread->m_tNextRun.secs = 456;
    EXPECT_EQ(Event->GetPriority(), 7);
    EXPECT_EQ(Event->GetNextRun().secs, 456);
    Event->m_pScheduleEvent = nullptr;
    EXPECT_EQ(Event->GetRootScriptState(), nullptr);
    EXPECT_EQ(Event->GetNrThreads(), 0);
    EXPECT_FALSE(Event->IsValidThread(Root()));
    EXPECT_TRUE(Event->TerminateScript());
    Event->m_pScheduleEvent = Thread;
}

TEST_F(ZScriptCRuntimeTest, TerminateLastThreadReleasesScriptMemoryAndRequestsRemoval)
{
    EXPECT_TRUE(Event->TerminateScript());
    EXPECT_EQ(Thread->GetUserData(), nullptr);
    EXPECT_TRUE(Event->Removed);
    EXPECT_TRUE(g_ScriptAllocator.CheckAllFreed());
}

TEST_F(ZScriptCRuntimeTest, FreeThreadForkRetainsTheSharedScriptVariableBlock)
{
    STATECONTROLLER target{&Run, nullptr, nullptr, nullptr, &RootTable, 0, 2, nullptr, nullptr, nullptr};
    auto* forked = Event->ForkState(&target);
    ASSERT_NE(forked, nullptr);
    void* sharedVariables = Root()->m_pScriptVariables;
    Event->m_pScheduleEvent = ForkThread;
    EXPECT_FALSE(Event->FreeThread(static_cast<ScriptStateInfo*>(ForkThread->GetUserData())));
    EXPECT_EQ(ForkThread->GetUserData(), nullptr);
    EXPECT_EQ(Root()->m_pScriptVariables, sharedVariables);
    EXPECT_EQ(Context(Root()).Event, Event);
    Event->m_pScheduleEvent = Thread;
    Thread->m_pThread = nullptr;
}

TEST_F(ZScriptCRuntimeTest, PostInitFreesAndClearsTheLoadEntryArray)
{
    SavedGlobal<SaveRefEntry*> saved(s_pLoadEntries);
    s_pLoadEntries = static_cast<SaveRefEntry*>(ZUniMemory::Allocate(sizeof(SaveRefEntry)));
    Event->PostInit();
    EXPECT_EQ(s_pLoadEntries, nullptr);
    Event->PostInit();
    EXPECT_EQ(s_pLoadEntries, nullptr);
}

TEST_F(ZScriptCRuntimeTest, Init2BindsTheInitialStateInfoAndSchedulerBackPointer)
{
    Event->m_pInitialScriptStateInfo = Info;
    Thread->SetUserData(nullptr);
    Root()->m_pThreadInfo = nullptr;
    Event->Init2();
    EXPECT_EQ(Thread->GetUserData(), Info);
    EXPECT_EQ(Root()->m_pThreadInfo, Thread);
}

TEST_F(ZScriptCRuntimeTest, FindScriptNormalizesBothPathSeparatorsButRequiresTheFullName)
{
    SavedGlobal<SCRIPTCREATOR**> saved(ScriptsPtr);
    SCRIPTCREATOR* scripts[]{nullptr, &Creator, nullptr};
    ScriptsPtr = scripts;
    EXPECT_EQ(ZScriptC::FindScript("RUNTIME/TEST"), &Creator);
    EXPECT_EQ(ZScriptC::FindScript("runtime\\test"), &Creator);
    EXPECT_EQ(ZScriptC::FindScript("Runtime"), nullptr);
    EXPECT_EQ(ZScriptC::FindScript("Runtime.Test"), nullptr);
    EXPECT_EQ(ZScriptC::FindScript("Runtime_Test_extra"), nullptr);
}

TEST_F(ZScriptCRuntimeTest, SchedulerBitfieldsMatchThePcPackedWordInBothDirections)
{
    Thread->m_lPriority = 0xA;
    Thread->m_lStoredStackLength = 0x03FFFFFF;
    Thread->m_bRunning = 1;
    Thread->m_bChanged = 1;
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0xFFFFFFFAu);
    SetPackedSchedulerWord(*Thread, 0xD234567Bu);
    EXPECT_EQ(Thread->m_lPriority, 0xB);
    EXPECT_EQ(Thread->m_lStoredStackLength, 0x01234567u);
    EXPECT_EQ(Thread->m_bRunning, 1);
    EXPECT_EQ(Thread->m_bChanged, 1);
    Thread->m_bRunning = 0;
    Thread->m_bChanged = 0;
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0x1234567Bu);
}

TEST_F(ZScriptCRuntimeTest, SetPriorityPreservesStackBitsAndMarksTheOldRunnablePriority)
{
    SchedulerSignals signals;
    SetPackedSchedulerWord(*Thread, 0x53u);
    Thread->m_tNextRun.secs = 0;
    EXPECT_EQ(Thread->SetPriority(7), 3u);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0x80000057u);
    EXPECT_TRUE(s_bSleeperChanged);
    EXPECT_TRUE(s_bFreedPriorities[3]);
    EXPECT_FALSE(s_bFreedPriorities[7]);
}

TEST_F(ZScriptCRuntimeTest, SetPriorityDoesNotMarkRunningOrSleepingEvents)
{
    SchedulerSignals signals;
    SetPackedSchedulerWord(*Thread, 0x40000053u);
    Thread->m_tNextRun.secs = 0;
    EXPECT_EQ(Thread->SetPriority(7), 3u);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0x40000057u);
    EXPECT_FALSE(s_bSleeperChanged);
    EXPECT_FALSE(s_bFreedPriorities[3]);
    SetPackedSchedulerWord(*Thread, 0x53u);
    Thread->m_tNextRun.secs = 256;
    EXPECT_EQ(Thread->SetPriority(9), 3u);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0x59u);
    EXPECT_FALSE(s_bSleeperChanged);
    EXPECT_FALSE(s_bFreedPriorities[3]);
}

TEST_F(ZScriptCRuntimeTest, CoroutineRunConvertsDwordLengthAndClearsOnlyRunning)
{
    SavedGlobal<uintptr_t> savedEsp(g_pSchedulerSavedESP);
    SavedGlobal<void*> savedStack(g_pStoredStack);
    SavedGlobal<uint32_t> savedLength(g_lStoredStackLength);
    SavedGlobal<void*> savedFrame(g_pNewStackFrame);
    SavedGlobal<GlacierCoroFunction_t> savedFunction(g_pFunction);
    SavedGlobal<ZREF> savedEvent(ZScheduledEvent::s_rEvent);
    CoroutineWordProbe probe;
    ZScheduledEvent coroutine(&probe);
    probe.Scheduled = &coroutine;
    coroutine.m_lPriority = 9;
    coroutine.m_lStoredStackLength = 7;
    // A null image invokes a fresh callback, avoiding a fabricated native stack.
    coroutine.Run();
    EXPECT_EQ(probe.IncomingBytes, 28u);
    EXPECT_TRUE(probe.SawRunning);
    EXPECT_EQ(coroutine.m_lStoredStackLength, 13u);
    EXPECT_EQ(PackedSchedulerWord(coroutine), 0x800000D9u);
    EXPECT_EQ(ZScheduledEvent::s_rEvent, 0u);
    EXPECT_EQ(g_pFunction, nullptr);
}

TEST_F(ZScriptCRuntimeTest, ScriptSleepUsesChangedBitWithoutCorruptingPriorityOrStack)
{
    SchedulerSignals signals;
    SetPackedSchedulerWord(*Thread, 0x400001E5u);
    Thread->m_pNxt = Thread;
    Thread->m_tNextRun.secs = 0;
    Thread->Sleep(0.25f);
    EXPECT_EQ(Thread->m_tNextRun.secs, 256);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0xC00001E5u);
    EXPECT_TRUE(s_bSleeperChanged);
    Thread->m_bChanged = 0;
    s_bSleeperChanged = false;
    Thread->Sleep(0.25f);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0x400001E5u);
    EXPECT_FALSE(s_bSleeperChanged);
    Thread->Sleep(-4.0f);
    EXPECT_EQ(Thread->m_tNextRun.secs, -1024);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0xC00001E5u);
}

TEST_F(ZScriptCRuntimeTest, AttachEventUsesTheRawPriorityNibbleAndClearsChanged)
{
    SchedulerQueues queues;
    SetPackedSchedulerWord(*Thread, 0x800001EBu);
    Thread->m_tNextRun.secs = 0;
    queues.Scheduler.AttachEvent(Thread);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0x1EBu);
    EXPECT_EQ(queues.Scheduler.m_pRunningThreads[11].Exists(Thread), 1);
    EXPECT_EQ(queues.Scheduler.m_pRunningThreads[0].Exists(Thread), 0);
}

TEST_F(ZScriptCRuntimeTest, AttachEventRetainsSubsecondTicksAndUsesFrameTime)
{
    SchedulerQueues queues;
    Clock->FrameTime.secs = 100;
    Clock->m_fRealTime.secs = 9000;
    ForkThread->m_tNextRun.secs = 10000;
    queues.Scheduler.m_pSleepingThreads.Insert(ForkThread);
    SetPackedSchedulerWord(*Thread, 0x800001E5u);
    Thread->m_tNextRun.secs = 256;
    queues.Scheduler.AttachEvent(Thread);
    EXPECT_EQ(Thread->m_tNextRun.secs, 356);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0x1E5u);
    EXPECT_EQ(queues.Scheduler.m_pSleepingThreads.Exists(Thread), 1);
    EXPECT_EQ(queues.Scheduler.m_pRunningThreads[5].Exists(Thread), 0);
}

TEST_F(ZScriptCRuntimeTest, SchedulerDispatchesScriptRunAcrossTheFirstSleepAndWake)
{
    SchedulerSignals signals;
    SchedulerQueues queues;
    SavedGlobal<bool> savedBlock(g_bBlockSchedUpdate);
    SavedGlobal<uint32_t> savedBudget(ZScheduledUpdate::m_lMaxCyclesToRun);
    g_bBlockSchedUpdate = false;
    ZScheduledUpdate::m_lMaxCyclesToRun = 1000000;
    EngineData().m_bPause = false;
    Event->m_pBaseGeom = (*EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager->Begin())->GetGeom();
    Event->m_Status = ZEventBase::STATUS_Init2;
    Root()->m_Flags = 0;
    Clock->Step = 10000;
    Clock->FrameTime.secs = 100;
    queues.Scheduler.m_pRunningThreads[0].Insert(Thread);
    queues.Scheduler.ScheduleEvents();
    EXPECT_EQ(Data().Calls, 1);
    EXPECT_EQ(Thread->m_bRunning, 0);
    EXPECT_EQ(Thread->m_tNextRun.secs, 356);
    EXPECT_EQ(queues.Scheduler.m_pSleepingThreads.First(), Thread);
    EXPECT_EQ(queues.Scheduler.m_pRunningThreads[0].First(), nullptr);
    Clock->FrameTime.secs = 355;
    queues.Scheduler.ScheduleEvents();
    EXPECT_EQ(Data().Calls, 1);
    Clock->FrameTime.secs = 356;
    queues.Scheduler.ScheduleEvents();
    EXPECT_EQ(Data().Calls, 2);
    EXPECT_EQ(Thread->m_tNextRun.secs, 612);
    EXPECT_EQ(queues.Scheduler.m_pSleepingThreads.First(), Thread);
    EXPECT_EQ(DllISF.RunningThread, Root());
}

TEST_F(ZScriptCRuntimeTest, FirstPositiveSleepAttachesToAnEmptyListAndWakesAtTheDeadline)
{
    SchedulerSignals signals;
    SchedulerQueues queues;
    Clock->FrameTime.secs = 100;
    SetPackedSchedulerWord(*Thread, 0x800001E5u);
    Thread->m_tNextRun.secs = 256;
    queues.Scheduler.AttachEvent(Thread);
    EXPECT_EQ(Thread->m_tNextRun.secs, 356);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0x1E5u);
    EXPECT_EQ(queues.Scheduler.m_pSleepingThreads.First(), Thread);
    EXPECT_EQ(Thread->m_pNxt, Thread);
    // TIMETYPE(int) takes seconds; the scheduler compares raw 1024-Hz ticks.
    Clock->FrameTime.secs = 355;
    queues.Scheduler.WakeSleepingThreads(Clock->FrameTime);
    EXPECT_EQ(queues.Scheduler.m_pSleepingThreads.First(), Thread);
    EXPECT_EQ(queues.Scheduler.m_pRunningThreads[5].First(), nullptr);
    Clock->FrameTime.secs = 356;
    queues.Scheduler.WakeSleepingThreads(Clock->FrameTime);
    EXPECT_EQ(queues.Scheduler.m_pSleepingThreads.First(), nullptr);
    EXPECT_EQ(queues.Scheduler.m_pRunningThreads[5].First(), Thread);
    EXPECT_EQ(Thread->m_tNextRun.secs, 0);
    EXPECT_EQ(Thread->m_pNxt, Thread);
}

TEST_F(ZScriptCRuntimeTest, LazyListReattachmentConsumesThePcChangedBit)
{
    SchedulerQueues queues;
    Thread->m_tNextRun.secs = 0;
    SetPackedSchedulerWord(*Thread, 7);
    queues.Scheduler.m_pRunningThreads[7].Insert(Thread);
    SetPackedSchedulerWord(*Thread, 0x80000009u);
    EXPECT_EQ(queues.Scheduler.m_pRunningThreads[7].First(), nullptr);
    EXPECT_EQ(queues.Scheduler.m_pRunningThreads[9].Exists(Thread), 1);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 9u);
}

TEST_F(ZScriptCRuntimeTest, ForkCopiesOnlyParentPriorityAndPreservesChildPackedState)
{
    SchedulerQueues queues;
    SetPackedSchedulerWord(*Thread, 0x1234567Du);
    SetPackedSchedulerWord(*ForkThread, 0x400001E2u);
    EXPECT_EQ(Thread->ZScheduledEvent::Fork(ForkThread), ForkThread);
    EXPECT_EQ(PackedSchedulerWord(*ForkThread), 0xC00001EDu);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0x1234567Du);
    EXPECT_EQ(queues.Scheduler.m_pRunningThreads[13].Exists(ForkThread), 1);
}

TEST_F(ZScriptCRuntimeTest, ScriptPriorityConsumersReadThePcLowNibble)
{
    SchedulerSignals signals;
    SetPackedSchedulerWord(*Thread, 0xC00001ABu);
    EXPECT_EQ(Event->GetPriority(), 11);
    EXPECT_EQ(ScriptEngine::GetPriority(Root()), 11);
    ScriptEngine::SetPriority(Root(), 99);
    EXPECT_EQ(PackedSchedulerWord(*Thread), 0xC00001AFu);
    EXPECT_EQ(Event->GetPriority(), 15);
    EXPECT_FALSE(s_bSleeperChanged);
}

TEST_F(ZScriptCRuntimeTest, RemoveEventUsesRunningBit30AndChangedBit31)
{
    SchedulerQueues queues;
    for (uint32_t running : {0u, 0x40000000u})
    {
        Event->m_pScheduleEvent = Thread;
        SetPackedSchedulerWord(*Thread, running | 0x1E5u);
        queues.Scheduler.RemoveEvent(Event);
        EXPECT_EQ(Event->m_pScheduleEvent, nullptr);
        EXPECT_EQ(Thread->m_tNextRun.secs, -2048);
        EXPECT_EQ(PackedSchedulerWord(*Thread), running | 0x1E5u | (running ? 0u : 0x80000000u));
    }
    Event->m_pScheduleEvent = Thread;
}

TEST_F(ZScriptCRuntimeTest, RetiringAForkThroughTheSchedulerCollapsesTheOwnerRing)
{
    SchedulerQueues queues;
    auto* retired = static_cast<ZScheduledScript*>(Thread->ZScheduledScript::Fork());
    ASSERT_EQ(Thread->m_pThread, retired);
    ASSERT_EQ(retired->m_pThread, Thread);
    Event->m_pScheduleEvent = retired;
    retired->m_tNextRun.secs = -2048;
    EXPECT_EQ(queues.Scheduler.m_pRunningThreads[0].First(), nullptr);
    ASSERT_EQ(Thread->m_pThread, nullptr);
    ASSERT_EQ(Event->m_pScheduleEvent, Thread);
    EXPECT_FALSE(Thread->HasThreads());
    EXPECT_EQ(Event->GetNrThreads(), 1);
}

TEST_F(ZScriptCRuntimeTest, DestroyingAMiddleThreadSplicesTheRingAndSelectsItsPredecessor)
{
    auto* retired = ZUniMemory::New<ZScheduledScript>(Event);
    Thread->m_pThread = retired;
    retired->m_pThread = ForkThread;
    ForkThread->m_pThread = Thread;
    Event->m_pScheduleEvent = ForkThread;
    ZUniMemory::Delete(retired);
    EXPECT_EQ(Thread->m_pThread, ForkThread);
    EXPECT_EQ(ForkThread->m_pThread, Thread);
    EXPECT_EQ(Event->m_pScheduleEvent, Thread);
}

TEST_F(ZScriptCRuntimeTest, DestroyingTheOwnerCurrentThreadSelectsTheSurvivingPredecessor)
{
    auto* retired = ZUniMemory::New<ZScheduledScript>(Event);
    retired->m_pThread = Thread;
    Thread->m_pThread = ForkThread;
    ForkThread->m_pThread = retired;
    Event->m_pScheduleEvent = retired;
    ZUniMemory::Delete(retired);
    EXPECT_EQ(Thread->m_pThread, ForkThread);
    EXPECT_EQ(ForkThread->m_pThread, Thread);
    EXPECT_EQ(Event->m_pScheduleEvent, ForkThread);
}

TEST_F(ZScriptCRuntimeTest, ReusingARetiredThreadForAnotherOwnerDoesNotRedirectCommand)
{
    ZEventBase otherOwner;
    ZScheduledScript otherThread(&otherOwner);
    auto* retired = ZUniMemory::New<ZScheduledScript>(Event);
    Thread->m_pThread = retired;
    retired->m_pThread = Thread;
    Event->m_pScheduleEvent = retired;
    retired->~ZScheduledScript();
    auto* reused = znew_placement(retired, &otherOwner);
    reused->m_pThread = &otherThread;
    otherThread.m_pThread = reused;
    otherOwner.m_pScheduleEvent = reused;

    // Check before dispatch so a regression fails instead of hanging the test runner.
    const bool detached = Thread->m_pThread == nullptr && Event->m_pScheduleEvent == Thread;
    if (detached)
    {
        Root()->m_Flags = 0;
        Controller.ProcessMessage = ReplaceMessageFrame;
        Event->Command(0x91E, nullptr);
        EXPECT_EQ(Data().Calls, 1);
        EXPECT_EQ(Event->GetNrThreads(), 1);
    }
    ZUniMemory::Delete(reused);
    // Restore fixture links even if the old missing-destructor behavior regresses.
    Thread->m_pThread = nullptr;
    Event->m_pScheduleEvent = Thread;
    otherThread.m_pThread = nullptr;
    otherOwner.m_pScheduleEvent = nullptr;
    EXPECT_TRUE(detached);
}

TEST_F(ZScriptCRuntimeTest, ThreadDestructionSkipsOwnerResolutionAfterEventBufferTeardown)
{
    auto* retired = ZUniMemory::New<ZScheduledScript>(Event);
    Thread->m_pThread = retired;
    retired->m_pThread = Thread;
    {
        SavedGlobal<ZEventBuffer*> saved(EngineData().m_pGeomBuffer->m_pEventBuffer);
        EngineData().m_pGeomBuffer->m_pEventBuffer = nullptr;
        ZUniMemory::Delete(retired);
    }
    EXPECT_EQ(Thread->m_pThread, retired);
    Thread->m_pThread = nullptr;
    EXPECT_EQ(Event->m_pScheduleEvent, Thread);
}

TEST_F(ZScriptCRuntimeTest, SpecialMinusSevenStopsImmediatelyWithoutASleepContinuation)
{
    Run.m_pEntryPoint = Stop;
    Root()->m_pVariables->m_pFunctionController = &Run;
    Root()->m_Flags = ZSC_CONTINUE_AFTER_SLEEP_MASK;
    Event->SchedUpdate();
    EXPECT_EQ(Data().Calls, 1);
    EXPECT_EQ(Thread->m_tNextRun.secs, 0);
}
