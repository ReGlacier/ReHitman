#include <Glacier/ScriptEngine/AsyncCall_Struct.h>
#include <Glacier/ScriptEngine/FUNCTIONCONTROLLER.h>
#include <Glacier/ScriptEngine/Globals.h>
#include <Glacier/ScriptEngine/LocalVarEntry.h>
#include <Glacier/ScriptEngine/MessageCue.h>
#include <Glacier/ScriptEngine/ScriptEngine.h>
#include <Glacier/ScriptEngine/ScriptSaveLoad.h>
#include <Glacier/ScriptEngine/ScriptState.h>
#include <Glacier/ScriptEngine/SCRIPTCREATOR.h>
#include <Glacier/ScriptEngine/STATECONTROLLER.h>
#include <Glacier/ScriptEngine/ZScriptC.h>
#include <Glacier/ScriptEngine/ScriptStateInfo.h>
#include <Glacier/ScriptEngine/SAVEGAMESTATICS.h>
#include <Glacier/ScriptEngine/SCRIPTIMPORTS.h>
#include <Glacier/ScriptEngine/SCRIPTIMPORTTYPE.h>
#include <Glacier/EventBase/ZScheduledScript.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZSTL/ISaveMemoryManager.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <array>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace Glacier;

namespace
{
    class TestSaveMemoryManager final : public ISaveMemoryManager
    {
    public:
        ~TestSaveMemoryManager()
        {
            for (void* ptr : m_Allocations)
            {
                std::free(ptr);
            }
        }

        void Release(void* ptr)
        {
            FreeMemory(ptr);
        }

    private:
        void* AllocMemory(int lSize) override
        {
            void* ptr = std::malloc(static_cast<size_t>(lSize));
            m_Allocations.push_back(ptr);
            return ptr;
        }

        void FreeMemory(void* ptr) override
        {
            if (!ptr)
            {
                return;
            }

            for (auto it = m_Allocations.begin(); it != m_Allocations.end(); ++it)
            {
                if (*it == ptr)
                {
                    m_Allocations.erase(it);
                    break;
                }
            }

            std::free(ptr);
        }

        std::vector<void*> m_Allocations;
    };

    template <typename T>
    struct SaveLoadGlobal
    {
        explicit SaveLoadGlobal(T& slot) : Slot(slot), Previous(slot) {}
        ~SaveLoadGlobal() { Slot = Previous; }
        T& Slot;
        T Previous;
    };

    class ScriptSaveLoadStream final : public ISerializerStream
    {
    public:
        ScriptSaveLoadStream() : ISerializerStream(TYPE_DataOnly, CONTENT_SavedGame) {}
        ~ScriptSaveLoadStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ++Skips; }
        void ExchangeContainer(const ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(const ZToken, void* data, const unsigned int size) override { Transfer(data, size); }
        void ExchangeREF(const ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(const ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char*) override { return ZToken::Void; }
        void BeginArray(const ZToken, const unsigned int) override {}
        void EndArray() override {}
        void ExchangeHeader(const ZToken, const EPropertyType) override {}
        void ExchangeFooter(const EPropertyType) override {}
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*& value) override { Transfer(&value, sizeof(value)); }
        void ExchangeData(double& value) override { Transfer(&value, sizeof(value)); }
        void ExchangeData(float& value) override { Transfer(&value, sizeof(value)); }
        void ExchangeData(uint8_t& value) override { Transfer(&value, sizeof(value)); }
        void ExchangeData(int8_t& value) override { Transfer(&value, sizeof(value)); }
        void ExchangeData(uint16_t& value) override { Transfer(&value, sizeof(value)); }
        void ExchangeData(int16_t& value) override { Transfer(&value, sizeof(value)); }
        void ExchangeData(uint32_t& value) override
        {
            if (Saving) UInts.push_back(value);
            Transfer(&value, sizeof(value));
        }
        void ExchangeData(int32_t& value) override { Transfer(&value, sizeof(value)); }
        void ExchangeData(bool& value) override { Transfer(&value, sizeof(value)); }

        void Transfer(void* data, size_t size)
        {
            if (!size) return;
            if (Saving)
            {
                const auto* bytes = static_cast<const uint8_t*>(data);
                Bytes.insert(Bytes.end(), bytes, bytes + size);
            }
            else
            {
                ASSERT_LE(Cursor + size, Bytes.size());
                std::memcpy(data, Bytes.data() + Cursor, size);
                Cursor += size;
            }
        }

        bool Saving = true;
        size_t Cursor = 0;
        unsigned Skips = 0;
        std::vector<uint8_t> Bytes;
        std::vector<uint32_t> UInts;
    };

    const ZROUTCLASSINFO SaveLoadScriptInfo("SaveLoadScriptProbe", sizeof(ZScriptC), nullptr,
        "SaveLoadScriptProbe", "ZGEOM", 1, 0, nullptr);

    class ZScriptSaveLoadFixture : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            g_ScriptAllocator = ZMallocSimple(0x800, 4);
            g_ScriptAllocator.AddBlock(Heap.data(), static_cast<uint32_t>(Heap.size()));
            g_pMessageAllocator = nullptr;
            g_pScripts = nullptr;
            lScriptLoadedCount = 0;
            ScriptsPtr = nullptr;
            g_pSaveTable = nullptr;
            g_pSavedPointersMap = nullptr;
            s_pLoadEntries = nullptr;
            s_pStringMap = nullptr;
            s_bSaving = false;
            s_bLoading = false;
            s_lObjectSaveCount = 0;
            s_pCurrentSaveGameObject = nullptr;
            Script = ZUniMemory::New<ZScriptC>();
            Script->InitBaseConRout(&SaveLoadScriptInfo);
        }

        void TearDown() override
        {
            // Scheduler nodes in these tests live on the stack, not in the event pool.
            Script->m_pScheduleEvent = nullptr;
            Script->m_pBaseGeom = nullptr;
            ZUniMemory::Delete(Script);
            if (Owner)
            {
                auto* base = Owner->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Owner);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            if (g_pSaveTable)
            {
                g_pSaveTable->~SaveTableVector();
                SaveMemory.Release(g_pSaveTable);
            }
            if (g_pSavedPointersMap)
            {
                g_pSavedPointersMap->~SaveTableMap();
                SaveMemory.Release(g_pSavedPointersMap);
            }
            ZUniMemory::Free(s_pLoadEntries);
            ZUniMemory::Delete(s_pStringMap);
            EngineFixture::TearDown();
        }

        void MakeOwner()
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            Owner = ZUniMemory::New<ZGROUP>("script save test", base);
            Owner->m_pGroupFirst = nullptr;
            Owner->m_pGroupLast = nullptr;
            Owner->m_NrAttachGeom = 0;
            Script->m_pBaseGeom = Owner;
        }

        template <typename T>
        T* ScriptAlloc() { return static_cast<T*>(ScriptEngine::Alloc(sizeof(T), __FILE__, __LINE__)); }


        SaveLoadGlobal<decltype(ZGeomBuffer::m_Instance)> SavedGeomBuffer{ZGeomBuffer::m_Instance};
        SaveLoadGlobal<decltype(ZEventBuffer::m_Instance)> SavedEventBuffer{ZEventBuffer::m_Instance};
        SaveLoadGlobal<decltype(ZGeomEventList::m_pGeomEventListBuffers)> SavedGeomLists{ZGeomEventList::m_pGeomEventListBuffers};
        SaveLoadGlobal<decltype(ZGeomBuffer::m_lDeleteGeomType)> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        SaveLoadGlobal<decltype(g_pGeomName)> SavedGeomName{g_pGeomName};
        SaveLoadGlobal<decltype(g_pBaseGeom)> SavedBaseGeom{g_pBaseGeom};
        SaveLoadGlobal<decltype(g_ScriptAllocator)> SavedAllocator{g_ScriptAllocator};
        SaveLoadGlobal<decltype(g_pMessageAllocator)> SavedMessageAllocator{g_pMessageAllocator};
        SaveLoadGlobal<decltype(g_pScripts)> SavedScripts{g_pScripts};
        SaveLoadGlobal<decltype(lScriptLoadedCount)> SavedScriptCount{lScriptLoadedCount};
        SaveLoadGlobal<decltype(ScriptsPtr)> SavedCreators{ScriptsPtr};
        SaveLoadGlobal<decltype(g_pSaveTable)> SavedTable{g_pSaveTable};
        SaveLoadGlobal<decltype(g_pSavedPointersMap)> SavedMap{g_pSavedPointersMap};
        SaveLoadGlobal<decltype(s_pLoadEntries)> SavedLoadEntries{s_pLoadEntries};
        SaveLoadGlobal<decltype(s_pStringMap)> SavedStrings{s_pStringMap};
        SaveLoadGlobal<decltype(s_bSaving)> SavedSaving{s_bSaving};
        SaveLoadGlobal<decltype(s_bLoading)> SavedLoading{s_bLoading};
        SaveLoadGlobal<decltype(s_lObjectSaveCount)> SavedObjectCount{s_lObjectSaveCount};
        SaveLoadGlobal<decltype(s_pCurrentSaveGameObject)> SavedCurrentObject{s_pCurrentSaveGameObject};
        SaveLoadGlobal<decltype(g_pZScriptCDataBlock)> SavedDataBlock{g_pZScriptCDataBlock};
        TestSaveMemoryManager SaveMemory;
        std::array<char, 8192> Heap{};
        ZScriptC* Script = nullptr;
        ZGROUP* Owner = nullptr;
    };

    class ScriptSaveLoadFixture : public testing::Test
    {
    protected:
        void SetUp() override
        {
            m_pPreviousScripts = g_pScripts;
            g_pScripts = m_ScriptCode.data();
            g_pSavedPointersMap = nullptr;
            g_pSaveTable = nullptr;
            g_pMessageAllocator = nullptr;
            s_pCurrentSaveGameObject = nullptr;

            g_ScriptAllocator = ZMallocSimple(0x800, 4);
            m_ScriptHeap.fill(0);
            g_ScriptAllocator.AddBlock(m_ScriptHeap.data(), static_cast<uint32_t>(m_ScriptHeap.size()));
        }

        void TearDown() override
        {
            if (g_pSaveTable)
            {
                g_pSaveTable->~SaveTableVector();
                m_SaveMemory.Release(g_pSaveTable);
                g_pSaveTable = nullptr;
            }

            if (g_pSavedPointersMap)
            {
                g_pSavedPointersMap->~SaveTableMap();
                m_SaveMemory.Release(g_pSavedPointersMap);
                g_pSavedPointersMap = nullptr;
            }

            s_pCurrentSaveGameObject = nullptr;
            g_pMessageAllocator = nullptr;
            g_pScripts = m_pPreviousScripts;
        }

        void InitSaveTables()
        {
            PrepareSave(nullptr);
        }

        template <typename T>
        T* ScriptAlloc()
        {
            return static_cast<T*>(ScriptEngine::Alloc(sizeof(T), __FILE__, __LINE__));
        }

        TestSaveMemoryManager m_SaveMemory;
        std::array<char, 8192> m_ScriptHeap {};
        std::array<char, 64> m_ScriptCode {};
        void* m_pPreviousScripts { nullptr };
    };
}

TEST_F(ScriptSaveLoadFixture, PrepareSaveCreatesTablesAndSentinelEntries)
{
    PrepareSave(nullptr);

    ASSERT_NE(g_pSavedPointersMap, nullptr);
    ASSERT_NE(g_pSaveTable, nullptr);
    EXPECT_EQ((*g_pSavedPointersMap)[nullptr], 0u);
    ASSERT_EQ(g_pSaveTable->size(), 1u);
    EXPECT_EQ((*g_pSaveTable)[0].m_pAddr, nullptr);
    EXPECT_EQ((*g_pSaveTable)[0].m_lSize, 0u);
}

TEST_F(ScriptSaveLoadFixture, PrepareVariablesAddsFrameAndNestedFrames)
{
    InitSaveTables();

    uint16_t offsets[] = { 0 };
    FUNCTIONCONTROLLER controller { nullptr, 0, 0, offsets, nullptr };
    auto* root = ScriptAlloc<LocalVarEntry>();
    auto* next = ScriptAlloc<LocalVarEntry>();
    auto* prev = ScriptAlloc<LocalVarEntry>();

    root->m_pFunctionController = &controller;
    root->m_pNextVariables = next;
    root->m_pPrevVariables = prev;

    PrepareVariables(root);

    ASSERT_EQ(g_pSaveTable->size(), 4u);
    EXPECT_EQ((*g_pSavedPointersMap)[root], 1u);
    EXPECT_EQ((*g_pSavedPointersMap)[next], 2u);
    EXPECT_EQ((*g_pSavedPointersMap)[prev], 3u);
    EXPECT_EQ((*g_pSaveTable)[1].m_pAddr, root);
    EXPECT_EQ((*g_pSaveTable)[1].m_lSize, sizeof(LocalVarEntry));
    EXPECT_EQ((*g_pSaveTable)[1].m_srt, SRT_VARIABLES);
    EXPECT_EQ((*g_pSaveTable)[1].m_pExtra, offsets);
}

TEST_F(ScriptSaveLoadFixture, PrepareAsyncCallAddsCallChainBeforeLocalVariables)
{
    InitSaveTables();

    auto* first = ScriptAlloc<AsyncCall_Struct>();
    auto* second = ScriptAlloc<AsyncCall_Struct>();
    auto* variables = ScriptAlloc<LocalVarEntry>();

    first->pNext = second;
    first->m_pLVE = variables;

    PrepareAsyncCall(first);

    ASSERT_EQ(g_pSaveTable->size(), 4u);
    EXPECT_EQ((*g_pSavedPointersMap)[first], 1u);
    EXPECT_EQ((*g_pSavedPointersMap)[second], 2u);
    EXPECT_EQ((*g_pSavedPointersMap)[variables], 3u);
    EXPECT_EQ((*g_pSaveTable)[1].m_srt, SRT_ASYNCCALL_STRUCT);
    EXPECT_EQ((*g_pSaveTable)[2].m_srt, SRT_ASYNCCALL_STRUCT);
    EXPECT_EQ((*g_pSaveTable)[3].m_srt, SRT_VARIABLES);
}

TEST_F(ScriptSaveLoadFixture, PrepareMessageCueAddsLastBeforeNextCue)
{
    InitSaveTables();

    auto* root = ScriptAlloc<MessageCue>();
    auto* last = ScriptAlloc<MessageCue>();
    auto* next = ScriptAlloc<MessageCue>();

    root->m_pLast = last;
    root->m_pNext = next;

    PrepareMessageCue(root);

    ASSERT_EQ(g_pSaveTable->size(), 4u);
    EXPECT_EQ((*g_pSavedPointersMap)[root], 1u);
    EXPECT_EQ((*g_pSavedPointersMap)[last], 2u);
    EXPECT_EQ((*g_pSavedPointersMap)[next], 3u);
    EXPECT_EQ((*g_pSaveTable)[1].m_srt, SRT_MESSAGECUE);
    EXPECT_EQ((*g_pSaveTable)[2].m_pAddr, last);
    EXPECT_EQ((*g_pSaveTable)[3].m_pAddr, next);
}

TEST_F(ScriptSaveLoadFixture, PrepareScriptVariablesDeduplicatesSharedBlockByPointerValue)
{
    InitSaveTables();

    uint16_t offsets[] = { 0 };
    STATECONTROLLER controller { nullptr, nullptr, nullptr, nullptr, nullptr, 1, 1, nullptr, offsets, nullptr };
    SCRIPTCREATOR creator {};
    creator.m_lScriptVariablesSize = 16;
    creator.m_pStateController = &controller;

    ScriptState state {};
    state.m_pCreator = &creator;
    state.m_pScriptVariables = ScriptEngine::Alloc(16, __FILE__, __LINE__);

    ScriptState sharedState = state;
    PrepareScriptVariables(&state);
    PrepareScriptVariables(&sharedState);

    ASSERT_EQ(g_pSaveTable->size(), 2u);
    EXPECT_EQ((*g_pSavedPointersMap)[state.m_pScriptVariables], 1u);
    EXPECT_EQ(g_pSavedPointersMap->find(&state.m_pScriptVariables), g_pSavedPointersMap->end());
    EXPECT_EQ((*g_pSaveTable)[1].m_pAddr, state.m_pScriptVariables);
    EXPECT_EQ((*g_pSaveTable)[1].m_lSize, 16u);
    EXPECT_EQ((*g_pSaveTable)[1].m_srt, SRT_SCRIPTVARIABLES);
    EXPECT_EQ((*g_pSaveTable)[1].m_pExtra, &controller);
}

TEST_F(ScriptSaveLoadFixture, PrepareStateVariablesDeduplicatesSharedBlockByPointerValue)
{
    InitSaveTables();

    uint16_t offsets[] = { 0 };
    STATECONTROLLER controller { nullptr, nullptr, nullptr, nullptr, nullptr, 2, 0, nullptr, offsets, nullptr };
    SCRIPTCREATOR creator {};
    creator.m_lStateVariablesSize = 20;

    ScriptState state {};
    state.m_pCreator = &creator;
    state.m_pStateController = &controller;
    state.m_pStateVariables = ScriptEngine::Alloc(20, __FILE__, __LINE__);

    ScriptState sharedState = state;
    PrepareStateVariables(&state);
    PrepareStateVariables(&sharedState);

    ASSERT_EQ(g_pSaveTable->size(), 2u);
    EXPECT_EQ((*g_pSavedPointersMap)[state.m_pStateVariables], 1u);
    EXPECT_EQ(g_pSavedPointersMap->find(&state.m_pStateVariables), g_pSavedPointersMap->end());
    EXPECT_EQ((*g_pSaveTable)[1].m_pAddr, state.m_pStateVariables);
    EXPECT_EQ((*g_pSaveTable)[1].m_lSize, 20u);
    EXPECT_EQ((*g_pSaveTable)[1].m_srt, SRT_STATEVARIABLES);
    EXPECT_EQ((*g_pSaveTable)[1].m_pExtra, &controller);
}

TEST_F(ScriptSaveLoadFixture, PrepareDataAddsDynamicStringEntries)
{
    InitSaveTables();

    auto* block = static_cast<char**>(ScriptEngine::Alloc(sizeof(char*), __FILE__, __LINE__));
    const char* text = "save me";
    block[0] = const_cast<char*>(text);

    uint16_t offsets[] = { SRT_VARIABLES, 0, sizeof(char*), 0 };
    PrepareData(offsets, reinterpret_cast<int8_t*>(block));

    ASSERT_EQ(g_pSaveTable->size(), 2u);
    EXPECT_EQ((*g_pSavedPointersMap)[block[0]], 1u);
    EXPECT_EQ((*g_pSaveTable)[1].m_pAddr, text);
    EXPECT_EQ((*g_pSaveTable)[1].m_lSize, std::strlen(text) + 1u);
    EXPECT_EQ((*g_pSaveTable)[1].m_srt, SRT_DYNSTRING);
    EXPECT_EQ((*g_pSaveTable)[1].m_pExtra, nullptr);
}

TEST_F(ScriptSaveLoadFixture, FixupDataConvertsThreadPointersToIndicesAndBack)
{
    InitSaveTables();
    auto* thread = ScriptAlloc<ScriptState>();
    PrepareScriptState(thread);
    auto** block = static_cast<ScriptState**>(ScriptEngine::Alloc(2 * sizeof(ScriptState*), __FILE__, __LINE__));
    block[0] = thread;
    block[1] = nullptr;
    uint16_t offsets[] = { SRT_SCRIPTSTATE, 0, 2 * sizeof(ScriptState*), 0 };

    FixupData(offsets, reinterpret_cast<int8_t*>(block), false, false);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(block[0]), (*g_pSavedPointersMap)[thread]);
    EXPECT_EQ(block[1], nullptr);

    FixupData(offsets, reinterpret_cast<int8_t*>(block), true, false);
    EXPECT_EQ(block[0], thread);
    EXPECT_EQ(block[1], nullptr);
}

TEST_F(ScriptSaveLoadFixture, FixupDataUsesIsScriptCodeRatherThanPointerSignWhenSavingStrings)
{
    InitSaveTables();
    auto* highAddress = reinterpret_cast<void*>(0xF0000100u);
    g_pSaveTable->push_back({ highAddress, 0, SRT_DYNSTRING, nullptr });
    (*g_pSavedPointersMap)[highAddress] = 1;
    auto** block = static_cast<void**>(ScriptEngine::Alloc(2 * sizeof(void*), __FILE__, __LINE__));
    block[0] = highAddress;
    block[1] = nullptr;
    uint16_t offsets[] = { SRT_VARIABLES, 0, 2 * sizeof(void*), 0 };

    ASSERT_FALSE(ScriptEngine::IsScriptCode(highAddress));
    FixupData(offsets, reinterpret_cast<int8_t*>(block), false, false);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(block[0]), 1u);
    EXPECT_EQ(block[1], nullptr);

    FixupData(offsets, reinterpret_cast<int8_t*>(block), true, false);
    EXPECT_EQ(block[0], highAddress);
    EXPECT_EQ(block[1], nullptr);
}

TEST_F(ScriptSaveLoadFixture, PrepareDataUsesTypeFourAndPointerValueForInteriorReferences)
{
    InitSaveTables();
    auto** block = static_cast<void**>(ScriptEngine::Alloc(6 * sizeof(void*), __FILE__, __LINE__));
    int external = 0;
    block[0] = reinterpret_cast<void*>(0x1234u);
    block[1] = &block[5];
    block[2] = reinterpret_cast<void*>(0x5678u);
    block[3] = &external;
    block[4] = reinterpret_cast<void*>(0x9ABCu);
    block[5] = nullptr;
    g_pSaveTable->push_back({ block, 6 * sizeof(void*), SRT_STATEVARIABLES, nullptr });
    (*g_pSavedPointersMap)[block] = 1;
    uint16_t offsets[] = { SRT_STATEVARIABLES, 0, 6 * sizeof(void*), 0 };

    PrepareData(offsets, reinterpret_cast<int8_t*>(block));

    ASSERT_EQ(g_pSaveTable->size(), 3u);
    const auto& ref = (*g_pSaveTable)[2];
    EXPECT_EQ(ref.m_srt, SRT_EVENTREF);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(ref.m_pAddr), 5 * sizeof(void*));
    EXPECT_EQ(ref.m_lSize, 0u);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(ref.m_pExtra), 1u);
    EXPECT_EQ((*g_pSavedPointersMap)[block[1]], 2u);
    EXPECT_EQ(g_pSavedPointersMap->find(&block[1]), g_pSavedPointersMap->end());
}

TEST_F(ScriptSaveLoadFixture, FixupDataRoundTripsInteriorReferenceFromBaseEntryAndByteOffset)
{
    InitSaveTables();
    auto** block = static_cast<void**>(ScriptEngine::Alloc(4 * sizeof(void*), __FILE__, __LINE__));
    block[0] = reinterpret_cast<void*>(0x1234u);
    block[1] = &block[3];
    block[2] = reinterpret_cast<void*>(0x5678u);
    block[3] = nullptr;
    g_pSaveTable->push_back({ block, 4 * sizeof(void*), SRT_STATEVARIABLES, nullptr });
    (*g_pSavedPointersMap)[block] = 1;
    uint16_t offsets[] = { SRT_STATEVARIABLES, 0, 4 * sizeof(void*), 0 };
    PrepareData(offsets, reinterpret_cast<int8_t*>(block));

    FixupData(offsets, reinterpret_cast<int8_t*>(block), false, false);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(block[0]), 0x1234u);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(block[1]), 2u);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(block[2]), 0x5678u);
    EXPECT_EQ(block[3], nullptr);

    FixupData(offsets, reinterpret_cast<int8_t*>(block), true, false);
    EXPECT_EQ(block[1], &block[3]);
    EXPECT_EQ(block[3], nullptr);
}

TEST_F(ScriptSaveLoadFixture, FixupDataRestoresZeroOffsetInteriorReference)
{
    InitSaveTables();
    auto** block = static_cast<void**>(ScriptEngine::Alloc(2 * sizeof(void*), __FILE__, __LINE__));
    g_pSaveTable->push_back({ block, 2 * sizeof(void*), SRT_STATEVARIABLES, nullptr });
    g_pSaveTable->push_back({ nullptr, 0, SRT_EVENTREF, reinterpret_cast<void*>(1u) });
    block[0] = nullptr;
    block[1] = reinterpret_cast<void*>(2u);
    uint16_t offsets[] = { SRT_STATEVARIABLES, 0, 2 * sizeof(void*), 0 };

    FixupData(offsets, reinterpret_cast<int8_t*>(block), true, false);

    EXPECT_EQ(block[0], nullptr);
    EXPECT_EQ(block[1], block);
}

TEST_F(ScriptSaveLoadFixture, PrepareDataDoesNotTreatTypeNineAsAnInteriorReferenceDescriptor)
{
    InitSaveTables();
    auto** block = static_cast<void**>(ScriptEngine::Alloc(2 * sizeof(void*), __FILE__, __LINE__));
    block[0] = nullptr;
    block[1] = &block[1];
    uint16_t offsets[] = { SRT_EVENTREF, 0, 2 * sizeof(void*), 0 };

    PrepareData(offsets, reinterpret_cast<int8_t*>(block));

    EXPECT_EQ(g_pSaveTable->size(), 1u);
}

TEST_F(ScriptSaveLoadFixture, FixupDataRoundTripsEmbeddedAsyncEnterListAndCodePointers)
{
    InitSaveTables();
    auto* block = static_cast<uint32_t*>(ScriptEngine::Alloc(9 * sizeof(uint32_t), __FILE__, __LINE__));
    auto** enters = static_cast<void**>(ScriptEngine::Alloc(2 * sizeof(void*), __FILE__, __LINE__));
    enters[0] = m_ScriptCode.data() + 4;
    enters[1] = nullptr;
    block[5] = reinterpret_cast<uint32_t>(enters);
    block[7] = reinterpret_cast<uint32_t>(m_ScriptCode.data() + 8);
    block[8] = reinterpret_cast<uint32_t>(m_ScriptCode.data() + 12);
    std::array<uint32_t, 9> original;
    std::memcpy(original.data(), block, sizeof(original));
    uint16_t offsets[] = { SRT_ASYNCCALL_STRUCT, 0, 9 * sizeof(uint32_t), 0 };
    PrepareData(offsets, reinterpret_cast<int8_t*>(block));
    PrepareData(offsets, reinterpret_cast<int8_t*>(block));
    ASSERT_EQ(g_pSaveTable->size(), 2u);
    EXPECT_EQ((*g_pSaveTable)[1].m_srt, SRT_ENTERS);
    EXPECT_EQ((*g_pSaveTable)[1].m_pAddr, enters);

    FixupData(offsets, reinterpret_cast<int8_t*>(block), false, false);
    EXPECT_EQ(block[5], 1u);
    EXPECT_EQ(block[7], 0x80000008u);
    EXPECT_EQ(block[8], 0x8000000Cu);
    FixupSaveTable(false);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(enters[0]), 0x80000004u);
    EXPECT_EQ(enters[1], nullptr);

    FixupSaveTable(true);
    FixupData(offsets, reinterpret_cast<int8_t*>(block), true, false);
    EXPECT_EQ(std::memcmp(block, original.data(), sizeof(original)), 0);
    EXPECT_EQ(enters[0], m_ScriptCode.data() + 4);
    EXPECT_EQ(enters[1], nullptr);
}

TEST_F(ScriptSaveLoadFixture, PrepareDataStopsAtAnEmbeddedAsyncWithNoEnterList)
{
    InitSaveTables();
    auto* block = static_cast<uint32_t*>(ScriptEngine::Alloc(10 * sizeof(uint32_t), __FILE__, __LINE__));
    block[5] = 0;
    block[9] = reinterpret_cast<uint32_t>("not visited");
    uint16_t offsets[] = {
        SRT_ASYNCCALL_STRUCT, 0, 9 * sizeof(uint32_t),
        SRT_VARIABLES, 9 * sizeof(uint32_t), 10 * sizeof(uint32_t), 0
    };

    PrepareData(offsets, reinterpret_cast<int8_t*>(block));

    EXPECT_EQ(g_pSaveTable->size(), 1u);
}

TEST_F(ScriptSaveLoadFixture, FixupDataRoundTripsCodeReferenceDescriptorTypesAndForkSentinel)
{
    InitSaveTables();
    auto** block = static_cast<void**>(ScriptEngine::Alloc(4 * sizeof(void*), __FILE__, __LINE__));
    block[0] = m_ScriptCode.data() + 4;
    block[1] = nullptr;
    block[2] = const_cast<FUNCTIONCONTROLLER*>(g_pForkStateFree);
    block[3] = nullptr;
    uint16_t offsets[] = {
        SRT_SCRIPTVARIABLES, 0, 2 * sizeof(void*),
        SRT_DYNSTRING, 2 * sizeof(void*), 4 * sizeof(void*), 0
    };

    FixupData(offsets, reinterpret_cast<int8_t*>(block), false, false);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(block[0]), 0x80000004u);
    EXPECT_EQ(block[1], nullptr);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(block[2]), 0xFFFFFFFFu);
    EXPECT_EQ(block[3], nullptr);

    FixupData(offsets, reinterpret_cast<int8_t*>(block), true, false);
    EXPECT_EQ(block[0], m_ScriptCode.data() + 4);
    EXPECT_EQ(block[1], nullptr);
    EXPECT_EQ(block[2], g_pForkStateFree);
    EXPECT_EQ(block[3], nullptr);
}

TEST_F(ScriptSaveLoadFixture, FixupSaveTableRoundTripsSharedVariableBlocksAndNestedReferences)
{
    struct Code
    {
        uint16_t offsets[4];
        STATECONTROLLER controller;
        SCRIPTCREATOR creator;
    } code {
        { SRT_VARIABLES, 0, sizeof(void*), 0 },
        { nullptr, nullptr, nullptr, nullptr, nullptr, 2, 2, nullptr, nullptr, nullptr },
        {}
    };
    code.controller.m_pSaveOffsets = code.offsets;
    code.creator.m_pStateController = &code.controller;
    code.creator.m_lScriptVariablesSize = sizeof(void*);
    code.creator.m_lStateVariablesSize = sizeof(void*);
    g_pScripts = &code;

    auto* root = ScriptAlloc<ScriptState>();
    auto* child = ScriptAlloc<ScriptState>();
    auto** scriptVariables = static_cast<void**>(ScriptEngine::Alloc(sizeof(void*), __FILE__, __LINE__));
    auto** stateVariables = static_cast<void**>(ScriptEngine::Alloc(sizeof(void*), __FILE__, __LINE__));
    scriptVariables[0] = const_cast<char*>("script string");
    stateVariables[0] = const_cast<char*>("state string");
    root->m_pCreator = child->m_pCreator = &code.creator;
    root->m_pStateController = child->m_pStateController = &code.controller;
    root->m_pScriptVariables = child->m_pScriptVariables = scriptVariables;
    root->m_pStateVariables = child->m_pStateVariables = stateVariables;
    root->m_pAlienCall = child;
    child->m_pAlienCall = root;
    root->m_pVariables = ScriptAlloc<LocalVarEntry>();
    root->m_pAsyncCall = ScriptAlloc<AsyncCall_Struct>();
    root->m_pAsyncCallLast = root->m_pAsyncCall;
    root->m_pAsyncCall->m_pLVE = root->m_pVariables;
    root->m_pMessageCue = ScriptAlloc<MessageCue>();
    root->m_pMessageCue->m_pNext = root->m_pMessageCue;

    const ScriptState originalRoot = *root;
    const ScriptState originalChild = *child;
    const LocalVarEntry originalVariables = *root->m_pVariables;
    const AsyncCall_Struct originalAsync = *root->m_pAsyncCall;
    const MessageCue originalMessage = *root->m_pMessageCue;
    void* originalScriptString = scriptVariables[0];
    void* originalStateString = stateVariables[0];
    PrepareSave(root);
    const auto entryCount = g_pSaveTable->size();
    PrepareSave(child);
    ASSERT_EQ(g_pSaveTable->size(), entryCount);
    const uint32_t scriptIndex = (*g_pSavedPointersMap)[scriptVariables];
    const uint32_t stateIndex = (*g_pSavedPointersMap)[stateVariables];
    ASSERT_NE(scriptIndex, 0u);
    ASSERT_NE(stateIndex, 0u);

    FixupSaveTable(false);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(root->m_pScriptVariables), scriptIndex);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(child->m_pScriptVariables), scriptIndex);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(root->m_pStateVariables), stateIndex);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(child->m_pStateVariables), stateIndex);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(scriptVariables[0]), (*g_pSavedPointersMap)[originalScriptString]);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(stateVariables[0]), (*g_pSavedPointersMap)[originalStateString]);

    FixupSaveTable(true);
    EXPECT_EQ(std::memcmp(root, &originalRoot, sizeof(originalRoot)), 0);
    EXPECT_EQ(std::memcmp(child, &originalChild, sizeof(originalChild)), 0);
    EXPECT_EQ(std::memcmp(root->m_pVariables, &originalVariables, sizeof(originalVariables)), 0);
    EXPECT_EQ(std::memcmp(root->m_pAsyncCall, &originalAsync, sizeof(originalAsync)), 0);
    EXPECT_EQ(std::memcmp(root->m_pMessageCue, &originalMessage, sizeof(originalMessage)), 0);
    EXPECT_EQ(scriptVariables[0], originalScriptString);
    EXPECT_EQ(stateVariables[0], originalStateString);
}

TEST_F(ScriptSaveLoadFixture, PrepareVariablesReadsPcDescriptorSlotInsteadOfTrailingHeaderField)
{
    InitSaveTables();
    uint16_t offsets[] = { SRT_VARIABLES, sizeof(LocalVarEntry), sizeof(LocalVarEntry) + sizeof(void*), 0 };
    uint16_t decoy[] = { 0 };
    FUNCTIONCONTROLLER controller { nullptr, 0, 0, offsets, decoy };
    EXPECT_EQ(controller.m_pSaveOffsets, offsets);
    EXPECT_EQ(controller.m_pUnresolvedTrailingData, decoy);
    auto* frame = static_cast<LocalVarEntry*>(ScriptEngine::Alloc(sizeof(LocalVarEntry) + sizeof(void*), __FILE__, __LINE__));
    frame->m_pFunctionController = &controller;
    auto** text = reinterpret_cast<const char**>(frame + 1);
    *text = "PC descriptor slot";

    PrepareVariables(frame);

    ASSERT_EQ(g_pSaveTable->size(), 3u);
    EXPECT_EQ((*g_pSaveTable)[1].m_pExtra, offsets);
    EXPECT_EQ((*g_pSaveTable)[2].m_pAddr, *text);
    EXPECT_EQ((*g_pSaveTable)[2].m_srt, SRT_DYNSTRING);
}

TEST_F(ScriptSaveLoadFixture, StateVariableTraversalUsesPcLevelWordAndDescriptorSlot)
{
    struct Code
    {
        uint16_t childOffsets[4];
        uint16_t parentOffsets[4];
        STATECONTROLLER parent;
        STATECONTROLLER child;
        SCRIPTCREATOR creator;
    } code {
        { SRT_VARIABLES, 0, sizeof(void*), 0 },
        { SRT_VARIABLES, sizeof(void*), 2 * sizeof(void*), 0 },
        { nullptr, nullptr, nullptr, nullptr, nullptr, 1, 3, nullptr, nullptr, nullptr },
        { nullptr, nullptr, nullptr, nullptr, nullptr, 2, 0, nullptr, nullptr, nullptr },
        {}
    };
    code.parent.m_pSaveOffsets = code.parentOffsets;
    code.child.m_pSaveOffsets = code.childOffsets;
    code.child.m_pUnresolvedTrailingData = code.parentOffsets;
    code.child.m_pParent = &code.parent;
    code.creator.m_lStateVariablesSize = 2 * sizeof(void*);
    g_pScripts = &code;
    auto* state = ScriptAlloc<ScriptState>();
    auto** variables = static_cast<const char**>(ScriptEngine::Alloc(2 * sizeof(void*), __FILE__, __LINE__));
    variables[0] = "child variables";
    variables[1] = "outside state levels";
    state->m_pCreator = &code.creator;
    state->m_pStateController = &code.child;
    state->m_pStateVariables = variables;
    const char* childText = variables[0];
    const char* parentText = variables[1];

    PrepareSave(state);
    ASSERT_EQ(g_pSaveTable->size(), 4u);
    EXPECT_EQ((*g_pSaveTable)[3].m_pAddr, childText);
    FixupSaveTable(false);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(variables[0]), 3u);
    EXPECT_EQ(variables[1], parentText);
    FixupSaveTable(true);
    EXPECT_EQ(variables[0], childText);
    EXPECT_EQ(variables[1], parentText);
}

TEST_F(ZScriptSaveLoadFixture, SavesStatePointerKeysIgnoresUnknownStaticsAndLoadsPcControllerData)
{
    uint32_t staticValue = 0xAABBCCDDu;
    SAVEGAMESTATICS statics[] {
        { SRT_EVENTREF, sizeof(staticValue), &staticValue },
        { 0xFEu, sizeof(staticValue), &staticValue },
        { SRT_NULL, sizeof(staticValue), &staticValue },
        { SRT_DYNSTRING, 0, nullptr }
    };
    struct Code
    {
        uint16_t offsets[4];
        STATECONTROLLER controller;
        SCRIPTCREATOR creator;
    } code {
        { SRT_VARIABLES, 0, sizeof(void*), 0 },
        { nullptr, nullptr, nullptr, nullptr, nullptr, 2, 0, nullptr, nullptr, nullptr },
        {}
    };
    code.controller.m_pSaveOffsets = code.offsets;
    code.creator.m_pStateController = &code.controller;
    code.creator.m_lStateVariablesSize = sizeof(void*);
    code.creator.m_pSaveGameStatics = statics;
    SCRIPTCREATOR* creators[] { nullptr, &code.creator, nullptr };
    ScriptsPtr = creators;
    g_pScripts = &code;
    auto* root = ScriptAlloc<ScriptState>();
    auto* child = ScriptAlloc<ScriptState>();
    auto** variables = static_cast<const char**>(ScriptEngine::Alloc(sizeof(void*), __FILE__, __LINE__));
    *variables = "serialized state string";
    root->m_pCreator = child->m_pCreator = &code.creator;
    root->m_pStateController = child->m_pStateController = &code.controller;
    root->m_pStateVariables = child->m_pStateVariables = variables;
    root->m_pAlienCall = child;
    ScriptStateInfo info { root, child };
    ZScheduledScript thread(Script);
    thread.SetUserData(&info);
    thread.m_pThread = &thread;
    thread.m_pNxt = &thread;
    thread.m_lPriority = 3;
    SysInterface().m_fRealTime = TIMETYPE(0);
    thread.m_tNextRun = TIMETYPE(2.0f);
    Script->m_pScheduleEvent = &thread;

    Script->PreSaveGame();
    ASSERT_TRUE(s_bSaving);
    ASSERT_EQ(s_lObjectSaveCount, 1);
    const uint32_t rootIndex = (*g_pSavedPointersMap)[root];
    const uint32_t childIndex = (*g_pSavedPointersMap)[child];
    ASSERT_NE(rootIndex, 0u);
    ASSERT_NE(childIndex, 0u);
    ASSERT_NE(rootIndex, childIndex);
    ScriptSaveLoadStream stream;
    Script->PostSave(stream);
    ASSERT_GE(stream.UInts.size(), 4u);
    const size_t tail = stream.UInts.size() - 4;
    EXPECT_EQ(stream.UInts[tail], 1u);
    EXPECT_EQ(stream.UInts[tail + 1], rootIndex);
    EXPECT_EQ(stream.UInts[tail + 2], childIndex);
    EXPECT_EQ(stream.UInts[tail + 3], 3u);
    EXPECT_EQ(g_pSaveTable, nullptr);
    EXPECT_EQ(g_pSavedPointersMap, nullptr);
    EXPECT_EQ(root->m_pStateVariables, variables);
    EXPECT_STREQ(*variables, "serialized state string");

    staticValue = 0;
    stream.Saving = false;
    s_bLoading = true;
    Script->LoadSaveGame(stream);
    EXPECT_EQ(stream.Cursor, stream.Bytes.size());
    EXPECT_EQ(staticValue, 0xAABBCCDDu);
    auto* restored = static_cast<ScriptStateInfo*>(thread.GetUserData());
    ASSERT_NE(restored, nullptr);
    EXPECT_EQ(restored->m_pRootScriptState, s_pLoadEntries[rootIndex].m_pAddr);
    EXPECT_EQ(restored->m_pCurrentScriptState, s_pLoadEntries[childIndex].m_pAddr);
    EXPECT_EQ(restored->m_pRootScriptState->m_pAlienCall, restored->m_pCurrentScriptState);
    EXPECT_EQ(restored->m_pRootScriptState->m_pThreadInfo, &thread);
    EXPECT_EQ(restored->m_pRootScriptState->m_pStateVariables, restored->m_pCurrentScriptState->m_pStateVariables);
    EXPECT_STREQ(*static_cast<const char**>(restored->m_pRootScriptState->m_pStateVariables), "serialized state string");
    EXPECT_EQ(thread.GetPriority(), 3u);
    EXPECT_FLOAT_EQ(thread.GetSleepTimeLeft(), 2.0f);
}

TEST_F(ZScriptSaveLoadFixture, PostLoadStoresOnlyPcSceneSubstringMatches)
{
    MakeOwner();
    STATECONTROLLER controller{};
    SCRIPTIMPORT imports[] { { SIT_LONG, 1 }, { SIT_END, 0 } };
    SCRIPTCREATOR creator{};
    creator.m_pStateController = &controller;
    creator.m_pImports = imports;
    creator.Imports = []() {};
    creator.UnpackResources = []() {};
    struct SceneCase { const char* Name; bool Store; };
    const SceneCase scenes[] {
        { "M00_MAIN", true }, { "prefix_m00_main_suffix", true },
        { "Respawn", true }, { "prefix_rEsPaWn_suffix", true },
        { "M01_MAIN", false }, { "unrelated", false }, { "", false }
    };
    EngineData().m_LoadingGame = false;
    for (const auto& scene : scenes)
    {
        SCOPED_TRACE(scene.Name);
        EngineData().m_FileName = scene.Name;
        Script->m_pScriptCreator = &creator;
        ScriptSaveLoadStream stream;
        int32_t imported = 0x12345678;
        stream.ExchangeData(imported);
        stream.Saving = false;
        stream.m_Content = ISerializerStream::CONTENT_LevelFile;
        stream.m_Type = ISerializerStream::TYPE_Tags;

        EXPECT_TRUE(Script->PostLoad(stream));
        EXPECT_EQ(stream.Cursor, stream.Bytes.size());
        EXPECT_EQ(stream.Skips, 1u);
        EXPECT_EQ(Script->m_pStoredDataBlock != nullptr, scene.Store);
        if (Script->m_pStoredDataBlock)
        {
            EXPECT_EQ(*static_cast<int32_t*>(Script->m_pStoredDataBlock), imported);
            ZUniMemory::Free(Script->m_pStoredDataBlock);
            Script->m_pStoredDataBlock = nullptr;
        }
    }
}

TEST_F(ZScriptSaveLoadFixture, PostLoadKeepsRespawnExceptionWhileLoadingGame)
{
    SCRIPTIMPORT imports[] { { SIT_REF, 1 }, { SIT_END, 0 } };
    SCRIPTCREATOR creator{};
    creator.m_pImports = imports;
    struct SceneCase { const char* Name; bool Store; };
    const SceneCase scenes[] {
        { "Respawn", true }, { "prefix_rEsPaWn_suffix", true },
        { "M00_MAIN", false }, { "M01_MAIN", false }
    };
    EngineData().m_LoadingGame = true;
    for (const auto& scene : scenes)
    {
        SCOPED_TRACE(scene.Name);
        EngineData().m_FileName = scene.Name;
        Script->m_pScriptCreator = &creator;
        ScriptSaveLoadStream stream;
        const char* ignoredReference = "ignored while loading game";
        stream.ExchangeData(ignoredReference);
        stream.Saving = false;
        stream.m_Content = ISerializerStream::CONTENT_LevelFile;

        EXPECT_TRUE(Script->PostLoad(stream));
        EXPECT_EQ(stream.Cursor, stream.Bytes.size());
        EXPECT_EQ(Script->m_pStoredDataBlock != nullptr, scene.Store);
        // PC consumes the reference name but supplies no packed import bytes in this mode.
        ZUniMemory::Free(Script->m_pStoredDataBlock);
        Script->m_pStoredDataBlock = nullptr;
    }
}
