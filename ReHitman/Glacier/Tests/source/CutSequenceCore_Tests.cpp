#include <Glacier/EventBase/CCutSequence.h>
#include <Glacier/EventBase/CCutSequenceInfo.h>
#include <Glacier/EventBase/CCutSequenceList.h>
#include <Glacier/EventBase/CCutSequenceEvent.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/CCutSequenceMove.h>
#include <Glacier/EventBase/CCutSequenceObject.h>
#include <Glacier/EventBase/CCutSequenceObjects.h>
#include <Glacier/EventBase/CCutSequenceProxy.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/EventBase/CutSequenceEvents.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <string>
#include <variant>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(std::is_same_v<decltype(&ZEventBase::RegisterInstance),
        void (ZEventBase::*)(uint32_t)>);
    static_assert(std::is_same_v<decltype(&CCutSequenceList::RegisterInstance),
        void (CCutSequenceList::*)(uint32_t)>);

    // Exercise the real RTP callbacks independently of the packed-stream encoding.
    class CoreValueStream final : public ISerializerStream
    {
    public:
        using Value = std::variant<bool, uint32_t, float, std::string>;
        CoreValueStream() : ISerializerStream(TYPE_Tags, CONTENT_SavedGame) {}
        ~CoreValueStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        ZToken GetToken(const char*) override { return ZToken::Void; }
        void ExchangeContainer(ZToken, unsigned int* count) override { Number(*count); }
        void ExchangeRaw(ZToken token, void* data, unsigned int size) override
        {
            EXPECT_EQ(token, ZToken::Void);
            ASSERT_NE(data, nullptr);
            if (Saving)
            {
                const auto* bytes = static_cast<const uint8_t*>(data);
                RawBlocks.emplace_back(bytes, bytes + size);
                RawOffsets.push_back(Values.size());
            }
            else
            {
                ASSERT_LT(RawCursor, RawBlocks.size());
                ASSERT_LT(RawCursor, RawOffsets.size());
                EXPECT_EQ(Cursor, RawOffsets[RawCursor]);
                const auto& bytes = RawBlocks[RawCursor++];
                ASSERT_EQ(size, bytes.size());
                std::memcpy(data, bytes.data(), size);
            }
        }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB* table) override
        {
            uint32_t count = static_cast<uint32_t>(table->Count());
            Number(count);
            if (Saving)
            {
                for (auto value : table->As<ZREF>())
                    Number(value);
            }
            else
            {
                table->Clear();
                for (uint32_t i = 0; i < count; ++i)
                {
                    uint32_t value = 0;
                    Number(value);
                    table->Add(value);
                }
            }
        }
        void BeginArray(ZToken, unsigned int) override {}
        void EndArray() override {}
        void ExchangeHeader(ZToken, EPropertyType) override {}
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*& value) override
        {
            if (Saving)
                Values.emplace_back(std::string(value ? value : ""));
            else
                value = std::get<std::string>(Values.at(Cursor++)).c_str();
        }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float& value) override { Number(value); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool& value) override { Number(value); }
        template <typename T> void Number(T& value)
        {
            if (Saving)
                Values.emplace_back(value);
            else
                value = std::get<T>(Values.at(Cursor++));
        }
        void Read() { Saving = false; Cursor = 0; RawCursor = 0; }
        bool Saving = true;
        size_t Cursor = 0;
        size_t RawCursor = 0;
        std::vector<Value> Values;
        std::vector<std::vector<uint8_t>> RawBlocks;
        std::vector<size_t> RawOffsets;
    };

    class SequenceResetProbe final : public CCutSequence
    {
    public:
        void Reset() override { ++ResetCalls; }
        unsigned int ResetCalls = 0;
    };

    class ListProbe final : public CCutSequenceList
    {
    public:
        void InitScenes() override
        {
            ++SceneInitializations;
            m_Starting = false;
            for (uint32_t i = 0; i < m_SceneCount; ++i)
                m_SceneStates[i] = {false, false};
        }
        void FindObjects() override { ++ObjectSearches; }
        unsigned SceneInitializations = 0;
        unsigned ObjectSearches = 0;
    };

    class ListEventProbe final : public CCutSequenceEvent
    {
    public:
        void Run(REFTAB* created, REFTAB* reused) override
        {
            ++Calls;
            Created = created;
            Reused = reused;
        }
        unsigned Calls = 0;
        REFTAB* Created = nullptr;
        REFTAB* Reused = nullptr;
    };

    class CoreCommandGeom final : public ZLIST
    {
    public:
        using ZLIST::ZLIST;
        struct Call { ZREF Target; ZMSGID Message; ZDATA Data; };
        void SendCommand(ZREF target, ZMSGID message, ZDATA data) override
        {
            Calls.push_back({target, message, data});
        }
        void SendCommand(ZGEOM* target, ZMSGID message, ZDATA data) override
        {
            auto* recorder = dynamic_cast<CoreCommandGeom*>(target);
            if (recorder && message == RequestData && recorder->SceneData)
                *static_cast<SCutSequenceData**>(data) = recorder->SceneData;
            else if (recorder && message == RequestInfo)
                static_cast<SCutSequenceInfoRequest*>(data)->m_Data = recorder->ObjectData;
            else
                Calls.push_back({target ? target->GetRef() : 0, message, data});
        }
        void SendCommand(ZMSGID message, ZDATA data, ZGEOM* target) override
        {
            Calls.push_back({target ? target->GetRef() : 0, message, data});
        }
        void SendCommandRecursive(ZMSGID message, ZDATA data, ZGEOM* target) override
        {
            Calls.push_back({target ? target->GetRef() : 0, message, data});
        }
        ZMSGID RequestData = 0;
        ZMSGID RequestInfo = 0;
        SCutSequenceData* SceneData = nullptr;
        SCutSequenceObjectData* ObjectData = nullptr;
        ZEventBase* FindEvent(const char* name) const override
        {
            return PlayerEvent && !std::strcmp(name, "CutSequencePlayer") ? PlayerEvent : ZLIST::FindEvent(name);
        }
        ZEventBase* PlayerEvent = nullptr;
        std::vector<Call> Calls;
    };

    class CutSequenceCoreTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGameData = g_pGameData;
            g_pGameData = nullptr;
            PreviousGeoms = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 16384, 4096, 8192);
        }
        void TearDown() override
        {
            // Probes are engine-allocated and tracked too: never leave stack nodes in
            // the engine's intrusive lists when a test exits through an assertion/SEH.
            while (!Events.empty())
                DestroyEvent(*Events.back());
            while (!Geoms.empty())
            {
                auto* geom = Geoms.back();
                Geoms.pop_back();
                if (auto* group = dynamic_cast<ZGROUP*>(geom))
                {
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
                auto* base = geom->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            g_pGameData = PreviousGameData;
            ZGeomBuffer::m_Instance = PreviousGeoms;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }
        template <typename T> T* Make(const char* name)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (event)
                Events.push_back(event);
            return dynamic_cast<T*>(event);
        }
        template <typename T> T* MakeProbe(const ZROUTCLASSINFO& metadata)
        {
            auto* storage = reinterpret_cast<T*>(ZEventBuffer::Instance().AllocEventRam(sizeof(T)));
            auto* event = znew_placement(storage);
            event->InitBaseConRout(&metadata);
            Events.push_back(event);
            return event;
        }
        void DestroyEvent(ZBaseConRout& event)
        {
            const auto it = std::find(Events.begin(), Events.end(), &event);
            ASSERT_NE(it, Events.end());
            Events.erase(it);
            // Preserve real list ownership for its destructor. Other tests may
            // either borrow an owner or attach a rout for real command dispatch.
            if (!dynamic_cast<CCutSequenceList*>(&event))
            {
                if (auto* owner = event.m_pBaseGeom; owner && owner->BaseGeom()->ChkEvents())
                    owner->RemoveEventFromList(&event);
                event.m_pBaseGeom = nullptr;
            }
            event.Delete();
        }
        static void LinkChild(ZGROUP& group, ZGEOM& child)
        {
            // Supply loaded-scene pool topology without starting renderer/tree updates.
            auto* base = child.BaseGeom();
            base->SetParent(group.BaseGeom());
            base->SetPrev(group.m_pGroupLast);
            base->SetNext(nullptr);
            if (group.m_pGroupLast)
                group.m_pGroupLast->SetNext(base);
            else
                group.m_pGroupFirst = base;
            group.m_pGroupLast = base;
            ++group.m_NrAttachGeom;
        }
        template <typename T> T* MakeExtraGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                // The engine's extra-geometry allocation normally zeroes these pool links.
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
                geom->m_LightList = 0;
            }
            Geoms.push_back(geom);
            return geom;
        }
        CoreCommandGeom* MakeGeom() { return MakeExtraGeom<CoreCommandGeom>("CutSequenceCoreTest"); }
        ZMSGID Message(const char* name)
        {
            return EngineData().RegisterZMsg(name, 0, __FILE__, __LINE__);
        }
        static void SetString(ZRTString& target, const char* value) { target = value; }
        static void PropertyCallbacks(ZSerializableBase& owner, const RTP::ZPropertyInfo& info,
            CoreValueStream& stream)
        {
            for (auto* node = info.First; node; node = node->m_Next)
            {
                auto* property = reinterpret_cast<RTP::cProperty*>(node);
                if (stream.IsSaving())
                    property->m_VirtualTable->Save(node, &stream, &owner);
                else
                    property->m_VirtualTable->Load(node, &stream, &owner);
            }
        }
        static void SetInfo(CCutSequenceInfo& info)
        {
            SetString(info.m_Name, "Scene!Guard");
            SetString(info.m_AnimationNames, "walk,  turn,stop");
            info.m_Position.m_Value = 0;
            info.m_HandObject.m_Value = 27;
            info.m_StartFrame = 2.0f;
            info.m_EndFrame = 8.0f;
            info.m_InstantDeath = true;
            info.m_KeepEndPosition = false;
            info.m_HideItems = true;
        }

    private:
        ZGameData* PreviousGameData = nullptr;
        ZGeomBuffer* PreviousGeoms = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        std::vector<ZBaseConRout*> Events;
        std::vector<ZGEOM*> Geoms;
    };

    template <typename T> struct CutSequenceSaved
    {
        T& Value;
        T Previous;
        explicit CutSequenceSaved(T& value) : Value(value), Previous(value) {}
        ~CutSequenceSaved() { Value = Previous; }
    };

    template <typename T, size_t N> struct CutSequenceSavedArray
    {
        T (&Value)[N];
        T Previous[N];
        explicit CutSequenceSavedArray(T (&value)[N]) : Value(value)
        { std::memcpy(Previous, Value, sizeof(Previous)); }
        ~CutSequenceSavedArray() { std::memcpy(Value, Previous, sizeof(Previous)); }
    };

    struct CutSequenceAnimationStatics
    {
        CutSequenceSaved<int> FirstRun{ZHumanState::firstRun};
        CutSequenceSavedArray<const char*, 9> StateNames{ZHumanState::m_StateName};
        CutSequenceSavedArray<const char*, 74> Names{ZHumanState::m_Names};
        CutSequenceSavedArray<int, 9> FloatCount{ZHumanState::m_FloatCount};
        CutSequenceSavedArray<int, 9> FloatStart{ZHumanState::m_FloatStart};
        CutSequenceSavedArray<int, 9> QuatCount{ZHumanState::m_QuatCount};
        CutSequenceSavedArray<int, 9> QuatStart{ZHumanState::m_QuatStart};
        CutSequenceSavedArray<DataInfo, 74> Data{ZHumanState::m_DataInfo};
        CutSequenceSavedArray<int16_t, 74> Positions{ZHumanState::m_StateId2Pos};
    };

    class CutSequenceActorProbe final : public ZIKLNKOBJ
    {
    public:
        CutSequenceActorProbe(const char* name, ZBaseGeom* base) : ZIKLNKOBJ(name, base)
        { ZIKLNKOBJ::CreateActionDispatcher(); }
        void Invisible() override { ++InvisibleCalls; }
        void UpdateGeometry(bool update) override
        {
            EXPECT_TRUE(update);
            ++GeometryUpdates; // Stop at the renderer boundary, not at animation activation.
        }
        Animation::Header* GetAnim(const char* name) override
        {
            if (!std::strcmp(name, "first")) return First;
            if (!std::strcmp(name, "second")) return Second;
            ADD_FAILURE() << "Unexpected cutsequence animation: " << name;
            return nullptr;
        }
        Animation::ActiveAnimation* ActivateAnimSegment(Animation::Header* header, int control,
            float from, float to, float speed) override
        {
            ++Activations;
            LastControl = control;
            return ZLNKOBJ::ActivateAnimSegment(header, control, from, to, speed);
        }
        int32_t ClassCommand(ZMSGID message, void* data) override
        {
            if (message == TimelineMessage)
            {
                ++TimelineCalls;
                TimelinePayload = reinterpret_cast<uintptr_t>(data);
            }
            return 0;
        }
        Animation::Header* First = nullptr;
        Animation::Header* Second = nullptr;
        int Activations = 0, LastControl = 0, GeometryUpdates = 0, InvisibleCalls = 0;
        ZMSGID TimelineMessage = 0;
        int TimelineCalls = 0;
        uintptr_t TimelinePayload = 0;
    };

    class CutSequenceAnimationTest : public CutSequenceCoreTest
    {
    protected:
        void SetUp() override
        {
            CutSequenceCoreTest::SetUp();
            MaterialStream.Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterials, Definitions);
            MaterialStream.Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterials, Properties);
            MaterialStream.Root.m_EnumDefinition.Offset = offsetof(EmptyMaterials, Enums);
            MaterialStream.Root.m_StringDB.Offset = offsetof(EmptyMaterials, Strings);
            MaterialStream.Root.m_MaterialData.Offset = offsetof(EmptyMaterials, Data);
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            EngineData().m_AnimationManager = &Manager;
            Manager.m_Headers = Headers;
            Manager.m_Animcount = 3;
            for (auto& header : Headers)
            {
                header.m_Frames = 11;
                header.m_RealFPS = 25;
                header.m_GroundOffset = -1;
            }
            Headers[2].m_Frames = 21;
            Variations.Pairs[0].iFlags = Variations.Pairs[1].iFlags = 0;
            Variations.Pairs[0].iOffset = 1;
            Variations.Pairs[1].iOffset = 2;
            auto* metadata = Make<CCutSequenceList>("CutSequenceList");
            List = MakeProbe<ListProbe>(*metadata->GetRoutClassInfo());
            Owner = MakeExtraGeom<ZLIST>("AnimationCutsequence");
            Scene = MakeExtraGeom<ZLIST>("AnimationScene");
            Group = MakeExtraGeom<ZGROUP>("Scene!Guard");
            Group->BaseGeom()->m_lControl &= ~0x400u;
            Owner->m_pZList = ZUniMemory::New<REFTAB>(16, 0);
            Owner->m_pZList->Add(Scene->GetRef());
            Scene->m_pZList = ZUniMemory::New<REFTAB>(16, 0);
            Scene->m_pZList->Add(Group->GetRef());
            Owner->AttachEvent(*List);
            List->ChangeStatus(ZEventBase::STATUS_OK, false);
            List->m_ReuseObjects = true;
            List->m_LetterBox = false;
            List->m_NoSkip = true;
            List->m_Objects = List->m_HiddenObjects = nullptr;
            List->m_EndFrame = 200.0f;
            List->m_StartTime = SysInterface().FrameTime;
            List->m_Playing = true;
            List->m_SceneStates[0] = {false, false};
            auto* sequence = Make<CCutSequence>("CutSequence");
            sequence->m_StartFrame = 0.0f;
            sequence->m_EndFrame = 100.0f;
            sequence->m_RestoreObjects = false;
            CoreValueStream stream;
            sequence->PostLoad(stream);
            Scene->AttachEvent(*sequence);
            sequence->ChangeStatus(ZEventBase::STATUS_OK, false);
        }
        void TearDown() override
        {
            EngineData().m_AnimationManager = nullptr; // Manager borrows this fixture's arrays.
            Manager.m_Headers = nullptr;
            Manager.m_Animcount = 0;
            CutSequenceCoreTest::TearDown();
        }
        CutSequenceActorProbe* Actor(const char* name, ZGROUP* group = nullptr)
        {
            auto* actor = MakeExtraGeom<CutSequenceActorProbe>(name);
            actor->First = &Headers[1];
            actor->Second = &Headers[2];
            actor->m_TemplateNames.SetBuffer(reinterpret_cast<const char*>(&Templates));
            actor->m_AnimVariations.m_pBuffer = reinterpret_cast<const char*>(&Variations);
            actor->m_AnimVariations.m_AnimList = Variations.List;
            LinkChild(group ? *group : *Group, *actor);
            return actor;
        }
        CCutSequenceInfo* LoadInfo(const char* animations, bool segment, uint32_t positions = 0)
        {
            auto* info = Make<CCutSequenceInfo>("CutSequenceInfo");
            // Native anonymous-property wire order, not a save/read round trip.
            CoreValueStream stream;
            stream.m_Content = ISerializerStream::CONTENT_LevelFile;
            stream.Values = {std::string("Scene!Guard"), std::string{}, positions};
            // Level-file RTP delegates the table to ExchangeReftab, unlike
            // the saved-game raw-entry format covered by the existing test.
            for (uint32_t i = 0; i < positions; ++i)
                stream.Values.emplace_back(uint32_t{0});
            stream.Values.insert(stream.Values.end(), {std::string(animations),
                segment ? 2.0f : 0.0f, segment ? 5.0f : 0.0f,
                std::string{}, false, false, false});
            stream.Read();
            PropertyCallbacks(*info, info->GetProperties(), stream);
            EXPECT_EQ(stream.Cursor, stream.Values.size());
            EXPECT_EQ(stream.RawCursor, stream.RawBlocks.size());
            EXPECT_TRUE(info->PostLoad(stream));
            Scene->AttachEvent(*info);
            info->ChangeStatus(ZEventBase::STATUS_OK, false);
            return info;
        }

        struct EmptyMaterials
        {
            BS_Runtime::SRoot Root{};
            BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Definitions{};
            BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
            BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
            BS_Runtime::ZStringDB Strings{};
            BS_Runtime::ZStream Data{};
        } MaterialStream;
        CutSequenceSaved<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        CutSequenceSaved<TScenePropertyID> SavedDust{ZIKLNKOBJ::ContactDepris};
        BS_Runtime::ZMaterialDescriptionDB Materials;
        CutSequenceAnimationStatics SavedStatics;
        CutSequenceSaved<Animation::Manager*> SavedManager{Animation::instance};
        Animation::Manager Manager;
        Animation::Header Headers[3]{};
        struct
        {
            int32_t Count = 2;
            struct { int32_t Offset; int16_t Id; int16_t Padding; } Entries[2]{{0, 0, 0}, {6, 1, 0}};
            char Names[13] = "first\0second";
        } Templates;
        struct
        {
            int32_t List[3]{2, 12, 20};
            SFlagOffsetPair Pairs[2];
        } Variations;
        ListProbe* List = nullptr;
        ZLIST* Owner = nullptr;
        ZLIST* Scene = nullptr;
        ZGROUP* Group = nullptr;
    };
}

TEST_F(CutSequenceCoreTest, PcFactoryAliasesRetainMetadataSizesCasesAndPriorities)
{
    struct Registration { const char* Short; const char* Full; uint32_t Size; int Priority; uint32_t Cases = 32; };
    const Registration registrations[] = {
        {"CutSequence", "ZLIST_CutSequence", 0x50, 1},
        {"CutSequenceList", "ZLIST_CutSequenceList", 0x1CC, 0, 48},
        {"CutSequenceInfo", "ZLIST_CutSequenceInfo", 0x1D4, 0},
        {"CutSequenceObject", "ZLIST_CutSequenceObject", 0x38, 0},
        {"CutSequenceMove", "ZGEOM_CutSequenceMove", 0x3C, 1},
        {"CutSequenceObjects", "ZLIST_CutSequenceObjects", 0x30, 0},
        {"CutSequenceProxy", "ZGROUP_CutSequenceProxy", 0x38, 1}
    };
    for (const auto& expected : registrations)
    {
        auto* shortEvent = Make<ZBaseConRout>(expected.Short);
        auto* fullEvent = Make<ZBaseConRout>(expected.Full);
        ASSERT_NE(shortEvent, nullptr);
        ASSERT_NE(fullEvent, nullptr);
        // Each producer owns a metadata copy; aliases must agree by content.
        const auto* shortInfo = shortEvent->GetRoutClassInfo();
        const auto* fullInfo = fullEvent->GetRoutClassInfo();
        ASSERT_NE(shortInfo, nullptr);
        ASSERT_NE(fullInfo, nullptr);
        EXPECT_STREQ(shortInfo->m_szGeomName, fullInfo->m_szGeomName);
        ZBaseConRout* aliases[]{shortEvent, fullEvent};
        for (auto* event : aliases)
        {
            const auto* info = event->GetRoutClassInfo();
            EXPECT_EQ(info->Size(), expected.Size);
            EXPECT_EQ(info->m_lPrio, expected.Priority);
            EXPECT_EQ(info->RoutCases(), expected.Cases);
            EXPECT_STREQ(info->ClassInfoName(), expected.Full);
            EXPECT_STREQ(info->RoutName(), expected.Short);
            EXPECT_EQ(event->m_lRoutCases, expected.Cases);
            EXPECT_EQ(static_cast<int>(event->GetEventPriority()), expected.Priority);
            EXPECT_STREQ(event->EventName(), expected.Short);
            EXPECT_EQ(event->GetProperties().Name, nullptr);
            EXPECT_EQ(event->GetProperties().Super, &ZEventBase::Info);
        }
    }
}

TEST_F(CutSequenceCoreTest, SequenceRefreshesDataAndOnlyAnswersItsRequestMessage)
{
    auto* sequence = Make<CCutSequence>("CutSequence");
    ASSERT_NE(sequence, nullptr);
    sequence->m_StartFrame = 10.5f;
    sequence->m_EndFrame = 50.0f;
    sequence->m_RestoreObjects = true;
    CoreValueStream stream;
    ASSERT_TRUE(sequence->PostLoad(stream));
    sequence->Init();
    EXPECT_EQ(sequence->m_msgPause, Message("Pause"));
    EXPECT_EQ(sequence->m_msgUnPause, Message("UnPause"));
    SCutSequenceData* reply = nullptr;
    sequence->Command(Message("NotASequenceRequest"), &reply);
    EXPECT_EQ(reply, nullptr);
    sequence->Command(Message("CutSequenceRequestData"), &reply);
    ASSERT_EQ(reply, &sequence->m_Data);
    EXPECT_FLOAT_EQ(reply->m_StartFrame, 10.5f);
    EXPECT_FLOAT_EQ(reply->m_EndFrame, 50.0f);
    EXPECT_TRUE(reply->m_RestoreObjects);
}

TEST_F(CutSequenceCoreTest, SequenceOnlyResetsForSavedGameContent)
{
    auto* metadata = Make<CCutSequence>("CutSequence");
    ASSERT_NE(metadata, nullptr);
    auto& sequence = *MakeProbe<SequenceResetProbe>(*metadata->GetRoutClassInfo());
    sequence.m_StartFrame = 1;
    sequence.m_EndFrame = 2;
    sequence.m_RestoreObjects = false;
    CoreValueStream stream;
    stream.m_Content = ISerializerStream::CONTENT_LevelFile;
    EXPECT_TRUE(sequence.PostLoad(stream));
    EXPECT_EQ(sequence.ResetCalls, 0u);
    stream.m_Content = ISerializerStream::CONTENT_SimpleRepack;
    EXPECT_TRUE(sequence.PostLoad(stream));
    EXPECT_EQ(sequence.ResetCalls, 0u);
    stream.m_Content = ISerializerStream::CONTENT_SavedGame;
    EXPECT_TRUE(sequence.PostLoad(stream));
    EXPECT_EQ(sequence.ResetCalls, 1u);
}

TEST_F(CutSequenceCoreTest, AnonymousPcPropertiesKeepTheirLevelFileOnlyFilters)
{
    const struct Expected { const RTP::ZPropertyInfo* Info; unsigned int Count; } expected[] = {
        {&CCutSequence::Info, 3}, {&CCutSequenceInfo::Info, 10},
        {&CCutSequenceMove::Info, 1}, {&CCutSequenceObject::Info, 2},
        {&CCutSequenceObjects::Info, 0}, {&CCutSequenceProxy::Info, 1}
    };
    for (const auto& entry : expected)
    {
        unsigned int count = 0;
        for (auto* node = entry.Info->First; node; node = node->m_Next)
        {
            EXPECT_EQ(node->m_Filter, 1u);
            EXPECT_EQ(node->m_Name, nullptr);
            ++count;
        }
        EXPECT_EQ(count, entry.Count);
    }
}

TEST_F(CutSequenceCoreTest, SequenceAnonymousPropertyCallbacksRoundTrip)
{
    auto* sequence = Make<CCutSequence>("CutSequence");
    ASSERT_NE(sequence, nullptr);
    sequence->m_StartFrame = 3.5f;
    sequence->m_EndFrame = 19.0f;
    sequence->m_RestoreObjects = true;
    CoreValueStream stream;
    PropertyCallbacks(*sequence, sequence->GetProperties(), stream);
    ASSERT_EQ(stream.Values.size(), 3u);
    EXPECT_FLOAT_EQ(std::get<float>(stream.Values[0]), 3.5f);
    EXPECT_FLOAT_EQ(std::get<float>(stream.Values[1]), 19.0f);
    EXPECT_TRUE(std::get<bool>(stream.Values[2]));
    sequence->m_StartFrame = sequence->m_EndFrame = 0;
    sequence->m_RestoreObjects = false;
    stream.Read();
    PropertyCallbacks(*sequence, sequence->GetProperties(), stream);
    EXPECT_FLOAT_EQ(sequence->m_StartFrame, 3.5f);
    EXPECT_FLOAT_EQ(sequence->m_EndFrame, 19.0f);
    EXPECT_TRUE(sequence->m_RestoreObjects);
}

TEST_F(CutSequenceCoreTest, RootObjectRequestOnlyReplacesTheMatchingReference)
{
    auto* object = Make<CCutSequenceObject>("CutSequenceObject");
    ASSERT_NE(object, nullptr);
    object->m_Object.m_Value = 17;
    object->m_RootGeom.m_Value = 29;
    ZREF ref = 18;
    object->Command(Message("CutSequence_RootGeom"), &ref);
    EXPECT_EQ(ref, 18u);
    ref = 17;
    object->Command(Message("Unrelated"), &ref);
    EXPECT_EQ(ref, 17u);
    object->Command(Message("CutSequence_RootGeom"), &ref);
    EXPECT_EQ(ref, 29u);
}

TEST_F(CutSequenceCoreTest, ObjectsRegistersItsOwnerInTheSceneCom)
{
    auto* objects = Make<CCutSequenceObjects>("CutSequenceObjects");
    ASSERT_NE(objects, nullptr);
    objects->m_pBaseGeom = MakeGeom();
    objects->Init();
    int ref = 0;
    EngineData().GetSceneCom()->GetVal("rCutSequenceObjects", &ref);
    EXPECT_EQ(static_cast<ZREF>(ref), objects->m_pBaseGeom->GetRef());
    EXPECT_EQ(objects->GetProperties().First, nullptr);
}

TEST_F(CutSequenceCoreTest, ProxySendsDestinationBeforeForwardingStartPayload)
{
    auto* proxy = Make<CCutSequenceProxy>("CutSequenceProxy");
    ASSERT_NE(proxy, nullptr);
    auto* geom = MakeGeom();
    proxy->m_pBaseGeom = geom;
    proxy->m_CutSequence.m_Value = 76;
    CoreValueStream stream;
    ASSERT_TRUE(proxy->PostLoad(stream));
    int payload = 47;
    proxy->Command(Message("Unrelated"), &payload);
    EXPECT_TRUE(geom->Calls.empty());
    proxy->Command(Message("CutSequence_Start"), &payload);
    ASSERT_EQ(geom->Calls.size(), 2u);
    EXPECT_EQ(geom->Calls[0].Target, 76u);
    EXPECT_EQ(geom->Calls[0].Message, Message("CutSequence_SetDestPos"));
    EXPECT_EQ(reinterpret_cast<uintptr_t>(geom->Calls[0].Data), geom->GetRef());
    EXPECT_EQ(geom->Calls[1].Target, 76u);
    EXPECT_EQ(geom->Calls[1].Message, Message("CutSequence_Start"));
    EXPECT_EQ(geom->Calls[1].Data, &payload);
}

TEST_F(CutSequenceCoreTest, InfoRefreshesAnimationFlagsAndAnswersCaseInsensitiveSuffixes)
{
    auto* info = Make<CCutSequenceInfo>("CutSequenceInfo");
    ASSERT_NE(info, nullptr);
    SetInfo(*info);
    CoreValueStream stream;
    ASSERT_TRUE(info->PostLoad(stream));
    info->Init();
    EXPECT_STREQ(info->m_Data.m_Name, "Scene!Guard");
    EXPECT_FALSE(info->m_Data.m_HasPosition);
    EXPECT_TRUE(info->m_Data.m_HasAnimation);
    EXPECT_TRUE(info->m_Data.m_HasFrameRange);
    EXPECT_TRUE(info->m_Data.m_InstantDeath);
    EXPECT_TRUE(info->m_Data.m_HideItems);
    EXPECT_FALSE(info->m_Data.m_KeepEndPosition);
    SCutSequenceInfoRequest request{"gUaRd", nullptr};
    info->Command(Message("CutSequenceRequestInfo"), &request);
    EXPECT_EQ(request.m_Data, &info->m_Data);
    request = {"GuardSuffix", nullptr};
    info->Command(Message("CutSequenceRequestInfo"), &request);
    EXPECT_EQ(request.m_Data, nullptr);
    request = {"Guard", nullptr};
    info->Command(Message("Unrelated"), &request);
    EXPECT_EQ(request.m_Data, nullptr);
}

TEST_F(CutSequenceCoreTest, InfoPositionListsUseIndependentStorageAcrossRefreshAndDestruction)
{
    auto* info = Make<CCutSequenceInfo>("CutSequenceInfo");
    ASSERT_NE(info, nullptr);
    SetInfo(*info);
    auto* position = MakeGeom();
    info->m_Positions.Add(position->GetRef());
    info->m_Positions.Add(81);
    info->RefreshData();
    ASSERT_EQ(info->m_Data.m_Positions.Count(), 2);
    EXPECT_NE(info->m_Data.m_Positions.TabFirstPtr, info->m_Positions.TabFirstPtr);
    EXPECT_EQ(info->m_Data.m_Position, position->GetRef());
    EXPECT_TRUE(info->m_Data.m_HasPosition);
    EXPECT_EQ(info->m_Data.GetPosition(1), 81u);
    info->m_Data.m_AnimationIndex = 4;
    info->m_Data.m_AnimationEndFrame = 40;
    info->m_Positions.Clear();
    info->m_Positions.Add(position->GetRef());
    info->RefreshData();
    EXPECT_EQ(info->m_Data.m_Positions.Count(), 1);
    EXPECT_EQ(info->m_Data.m_AnimationIndex, 0);
    EXPECT_FLOAT_EQ(info->m_Data.m_AnimationEndFrame, 0);
}

TEST_F(CutSequenceCoreTest, InfoAnonymousPropertyCallbacksRoundTripStringsRefsListsAndFlags)
{
    auto* source = Make<CCutSequenceInfo>("CutSequenceInfo");
    auto* dest = Make<CCutSequenceInfo>("CutSequenceInfo");
    ASSERT_NE(source, nullptr);
    ASSERT_NE(dest, nullptr);
    SetInfo(*source);
    source->m_Positions.Add(11);
    source->m_Positions.Add(22);
    CoreValueStream stream;
    PropertyCallbacks(*source, source->GetProperties(), stream);
    EXPECT_EQ(stream.Values, (std::vector<CoreValueStream::Value>{
        std::string("Scene!Guard"), uint32_t{0}, uint32_t{2}, std::string("walk,  turn,stop"),
        2.0f, 8.0f, uint32_t{27}, true, false, true}));
    EXPECT_EQ(stream.RawBlocks, (std::vector<std::vector<uint8_t>>{
        {0x0B, 0x00, 0x00, 0x00}, {0x16, 0x00, 0x00, 0x00}}));
    EXPECT_EQ(stream.RawOffsets, (std::vector<size_t>{3, 3}));
    stream.Read();
    PropertyCallbacks(*dest, dest->GetProperties(), stream);
    EXPECT_STREQ(dest->m_Name.c_str(), "Scene!Guard");
    EXPECT_STREQ(dest->m_AnimationNames.c_str(), "walk,  turn,stop");
    EXPECT_EQ(dest->m_Position.GetRef(), 0u);
    EXPECT_EQ(dest->m_HandObject.GetRef(), 27u);
    ASSERT_EQ(dest->m_Positions.Count(), 2);
    EXPECT_EQ(dest->m_Positions[0], 11u);
    EXPECT_EQ(dest->m_Positions[1], 22u);
    EXPECT_FLOAT_EQ(dest->m_StartFrame, 2);
    EXPECT_FLOAT_EQ(dest->m_EndFrame, 8);
    EXPECT_TRUE(dest->m_InstantDeath);
    EXPECT_FALSE(dest->m_KeepEndPosition);
    EXPECT_TRUE(dest->m_HideItems);
    EXPECT_EQ(stream.Cursor, stream.Values.size());
    EXPECT_EQ(stream.RawCursor, stream.RawBlocks.size());
}

TEST_F(CutSequenceCoreTest, MoveDiscoversPlayerMovesSequenceAndForwardsSceneStart)
{
    auto* move = Make<CCutSequenceMove>("CutSequenceMove");
    auto* marker = Make<CCutSequence>("CutSequence");
    ASSERT_NE(move, nullptr);
    ASSERT_NE(marker, nullptr);
    EXPECT_EQ(move->m_Player, 0u);
    auto* root = MakeExtraGeom<ZGROUP>("MoveSceneRoot");
    auto* owner = MakeGeom();
    auto* sequence = MakeGeom();
    LinkChild(*root, *owner);
    LinkChild(*root, *sequence);
    ASSERT_EQ(owner->BaseGeom()->Parent(), root->BaseGeom());
    ASSERT_EQ(sequence->BaseGeom()->Parent(), root->BaseGeom());
    sequence->PlayerEvent = marker;
    move->m_pBaseGeom = owner;
    move->m_CutSequence.m_Value = sequence->GetRef();
    move->PostInit();
    EXPECT_EQ(move->m_Player, sequence->GetRef());
    EXPECT_EQ(move->m_msgEnd, Message("CutSequence_End"));
    ZMat3x3 matrix;
    mreset(matrix.data);
    const ZVector3 position(11.0f, 12.0f, 13.0f);
    owner->SetRootTM(matrix, position);
    ZMat3x3 ownerMatrix;
    ZVector3 ownerPosition;
    owner->GetRootTM(ownerMatrix, ownerPosition);
    ASSERT_FLOAT_EQ(ownerPosition.x, position.x);
    ASSERT_FLOAT_EQ(ownerPosition.y, position.y);
    ASSERT_FLOAT_EQ(ownerPosition.z, position.z);
    int payload = 47;
    move->Command(Message("Unrelated"), &payload);
    EXPECT_TRUE(owner->Calls.empty());
    move->Command(Message("CutSequence_StartScene"), &payload);
    ASSERT_EQ(owner->Calls.size(), 1u);
    EXPECT_EQ(owner->Calls[0].Target, sequence->GetRef());
    EXPECT_EQ(owner->Calls[0].Message, Message("CutSequence_StartScene"));
    EXPECT_EQ(owner->Calls[0].Data, &payload);
    ZMat3x3 resultMatrix;
    ZVector3 resultPosition;
    sequence->BaseGeom()->GetRootTM(resultMatrix, resultPosition);
    EXPECT_FLOAT_EQ(resultPosition.x, position.x);
    EXPECT_FLOAT_EQ(resultPosition.y, position.y);
    EXPECT_FLOAT_EQ(resultPosition.z, position.z);
    for (unsigned i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(resultMatrix.data[i], matrix.data[i]);
}

TEST_F(CutSequenceCoreTest, ListConstructorAndPropertyFiltersMatchPc)
{
    auto* list = Make<CCutSequenceList>("CutSequenceList");
    ASSERT_NE(list, nullptr);
    EXPECT_EQ(list->m_SceneStates, nullptr);
    EXPECT_EQ(list->m_SceneCount, 0u);
    EXPECT_FALSE(list->m_Playing);
    EXPECT_FALSE(list->m_EndPending);
    EXPECT_FALSE(list->m_PlayerCollisionDisabled);
    EXPECT_FALSE(list->m_MoveMode);
    EXPECT_EQ(list->m_CreatedObjects.EleSize, 5);
    EXPECT_EQ(list->m_ReusedObjects.EleSize, 5);
    EXPECT_EQ(list->m_Events.Count(), 0);
    unsigned count = 0;
    for (auto* property = list->GetProperties().First; property; property = property->m_Next)
    {
        EXPECT_EQ(property->m_Name, nullptr);
        EXPECT_EQ(property->m_Filter, count == 1 ? 2u : 1u);
        ++count;
    }
    EXPECT_EQ(count, 8u);
}

TEST_F(CutSequenceCoreTest, ListInitializesMessagesSceneStorageDurationAndVirtualHooks)
{
    auto* metadata = Make<CCutSequenceList>("CutSequenceList");
    ASSERT_NE(metadata, nullptr);
    auto& list = *MakeProbe<ListProbe>(*metadata->GetRoutClassInfo());
    auto* owner = MakeGeom();
    auto* scene = MakeGeom();
    SCutSequenceData data{4, 62, true};
    scene->SceneData = &data;
    owner->m_pZList = ZUniMemory::New<REFTAB>(16, 0);
    owner->m_pZList->Add(scene->GetRef());
    owner->AttachEvent(list);
    list.Init();
    owner->RequestData = list.m_msgRequestData;
    EXPECT_EQ(list.SceneInitializations, 1u);
    ASSERT_EQ(list.m_SceneCount, 1u);
    EXPECT_FALSE(list.m_SceneStates[0].m_Started);
    EXPECT_FALSE(list.m_SceneStates[0].m_Ended);
    EXPECT_EQ(list.m_msgStart, Message("CutSequence_Start"));
    EXPECT_EQ(list.m_msgStartScene, Message("CutSequence_StartScene"));
    EXPECT_EQ(list.m_msgDeleteObject, Message("MSG_DELETEOBJECT"));
    EXPECT_EQ(list.GetScene(0), scene);
    EXPECT_EQ(list.GetScene(1), nullptr);
    EngineData().GetSceneCom()->SetVal("rActiveCameraList", 91);
    list.Init2();
    EXPECT_EQ(list.m_ActiveCameraList, 91u);
    EXPECT_FLOAT_EQ(list.m_EndFrame, 62);
    EXPECT_EQ(list.ObjectSearches, 1u);
    list.SetSceneCount(0);
    EXPECT_EQ(list.m_SceneStates, nullptr);
}

TEST_F(CutSequenceCoreTest, ListFindObjectsResolvesBothSceneComLists)
{
    auto* list = Make<CCutSequenceList>("CutSequenceList");
    ASSERT_NE(list, nullptr);
    auto* objects = MakeGeom();
    auto* hidden = MakeGeom();
    EngineData().GetSceneCom()->SetVal("rCutSequenceObjects", static_cast<int>(objects->GetRef()));
    EngineData().GetSceneCom()->SetVal("HiddenCutsequenceObjects", static_cast<int>(hidden->GetRef()));
    list->FindObjects();
    EXPECT_EQ(list->m_Objects, objects);
    EXPECT_EQ(list->m_HiddenObjects, hidden);
}

TEST_F(CutSequenceCoreTest, ListStateArrayCallbacksRetainPcNestedFilters)
{
    auto* list = Make<CCutSequenceList>("CutSequenceList");
    ASSERT_NE(list, nullptr);
    list->SetSceneCount(2);
    list->m_SceneStates[0] = {true, false};
    list->m_SceneStates[1] = {false, true};
    auto* node = list->GetProperties().First->m_Next;
    auto* property = reinterpret_cast<RTP::cProperty*>(node);
    CoreValueStream stream;
    stream.m_Content = ISerializerStream::CONTENT_LevelFile;
    property->m_VirtualTable->Save(node, &stream, list);
    ASSERT_EQ(stream.Values.size(), 5u);
    EXPECT_EQ(std::get<uint32_t>(stream.Values[0]), 2u);
    list->SetSceneCount(0);
    stream.Read();
    property->m_VirtualTable->Load(node, &stream, list);
    ASSERT_EQ(list->m_SceneCount, 2u);
    EXPECT_TRUE(list->m_SceneStates[0].m_Started);
    EXPECT_FALSE(list->m_SceneStates[0].m_Ended);
    EXPECT_FALSE(list->m_SceneStates[1].m_Started);
    EXPECT_TRUE(list->m_SceneStates[1].m_Ended);
    CoreValueStream savegame;
    property->m_VirtualTable->Save(node, &savegame, list);
    // PC's nested state Info has filter-1 bools, although the outer array is filter 2.
    ASSERT_EQ(savegame.Values.size(), 1u);
    EXPECT_EQ(std::get<uint32_t>(savegame.Values[0]), 2u);
}

TEST_F(CutSequenceCoreTest, ListSchedulesEventsOnceAndEndsScenesInSeparatePass)
{
    auto* metadata = Make<CCutSequenceList>("CutSequenceList");
    ASSERT_NE(metadata, nullptr);
    auto& list = *MakeProbe<ListProbe>(*metadata->GetRoutClassInfo());
    auto* owner = MakeGeom();
    auto* scene = MakeGeom();
    owner->m_pZList = ZUniMemory::New<REFTAB>(16, 0);
    owner->m_pZList->Add(scene->GetRef());
    SCutSequenceData data{0, 5, false};
    scene->SceneData = &data;
    owner->AttachEvent(list);
    list.Init();
    owner->RequestData = list.m_msgRequestData;
    list.m_EndFrame = 100;
    list.m_NoSkip = true;
    list.m_LetterBox = false;
    list.m_Playing = true;
    list.m_CurrentEvent = nullptr;
    list.m_StartTime.secs = SysInterface().FrameTime.secs;
    auto& early = *MakeProbe<ListEventProbe>(*metadata->GetRoutClassInfo());
    auto& late = *MakeProbe<ListEventProbe>(*metadata->GetRoutClassInfo());
    early.m_iTime = 1;
    late.m_iTime = 10;
    list.AddEvent(&late);
    list.AddEvent(&early);
    list.FrameUpdate();
    EXPECT_TRUE(list.m_SceneStates[0].m_Started);
    EXPECT_FALSE(list.m_SceneStates[0].m_Ended);
    EXPECT_EQ(early.Calls, 0u);
    SysInterface().FrameTime.secs += 1024;
    list.FrameUpdate();
    EXPECT_TRUE(list.m_SceneStates[0].m_Ended);
    EXPECT_EQ(early.Calls, 1u);
    EXPECT_EQ(late.Calls, 1u);
    EXPECT_EQ(early.Created, &list.m_CreatedObjects);
    EXPECT_EQ(early.Reused, &list.m_ReusedObjects);
    ++SysInterface().FrameTime.secs;
    list.FrameUpdate();
    EXPECT_EQ(early.Calls, 1u);
    EXPECT_EQ(late.Calls, 1u);
    SysInterface().FrameTime.secs = list.m_StartTime.secs + 4096;
    list.FrameUpdate();
    EXPECT_TRUE(list.m_EndPending);
    list.FrameUpdate();
    EXPECT_FALSE(list.m_Playing);
    EXPECT_FALSE(list.m_SceneStates[0].m_Started);
}

TEST_F(CutSequenceCoreTest, ListAcquiresTypedReuseRecordsAndReleasesLastSceneUser)
{
    auto* list = Make<CCutSequenceList>("CutSequenceList");
    ASSERT_NE(list, nullptr);
    auto* owner = MakeGeom();
    auto* object = MakeGeom();
    object->BaseGeom()->m_lControl &= ~0x400u;
    owner->AttachEvent(*list);
    list->m_ReuseObjects = true;
    list->m_Objects = nullptr;
    list->m_HiddenObjects = nullptr;
    list->m_msgEnd = Message("CutSequence_End");
    REFTAB objects(16, 0);
    objects.Add(object->GetRef());
    EXPECT_EQ(list->AcquireObject("CoreTest", &objects, nullptr), object->GetRef());
    EXPECT_EQ(list->AcquireObject("CoreTest", &objects, nullptr), object->GetRef());
    ASSERT_EQ(list->m_ReusedObjects.Count(), 1);
    auto* record = reinterpret_cast<CCutSequenceList::ObjectRecord*>(list->m_ReusedObjects.Find(object->GetRef()));
    ASSERT_NE(record, nullptr);
    EXPECT_EQ(record->m_Ref, object->GetRef());
    EXPECT_EQ(record->m_Data.m_Original, object->GetRef());
    EXPECT_EQ(record->m_Data.m_Users, 2u);
    auto* scene = MakeGeom();
    scene->m_pZList = ZUniMemory::New<REFTAB>(16, 0);
    scene->m_pZList->Add(object->GetRef());
    list->EndScene(scene, false);
    EXPECT_EQ(list->m_ReusedObjects.Count(), 1);
    EXPECT_EQ(record->m_Data.m_Users, 1u);
    list->EndScene(scene, false);
    EXPECT_EQ(list->m_ReusedObjects.Count(), 0);
}

TEST_F(CutSequenceCoreTest, HiddenCounterpartCopiesVariantIdWithoutSharingOwnedAnimationModels)
{
    auto* list = Make<CCutSequenceList>("CutSequenceList");
    ASSERT_NE(list, nullptr);
    auto* owner = MakeGeom();
    auto* hiddenObjects = MakeGeom();
    auto* source = MakeExtraGeom<ZGROUP>("Scene!Guard");
    auto* hidden = MakeExtraGeom<ZGROUP>("Hidden!Guard");
    auto* sourceChild = MakeExtraGeom<ZLNKOBJ>("SourceChild");
    auto* hiddenChild = MakeExtraGeom<ZLNKOBJ>("HiddenChild");
    // Supply the same typed pool topology used by a loaded single-child group.
    source->m_pGroupFirst = source->m_pGroupLast = sourceChild->BaseGeom();
    source->m_NrAttachGeom = 1;
    sourceChild->BaseGeom()->SetParent(source->BaseGeom());
    hidden->m_pGroupFirst = hidden->m_pGroupLast = hiddenChild->BaseGeom();
    hidden->m_NrAttachGeom = 1;
    hiddenChild->BaseGeom()->SetParent(hidden->BaseGeom());
    sourceChild->m_lVariantId = 17;
    hiddenChild->m_lVariantId = 29;
    auto* sourceModel = sourceChild->m_Model;
    auto* hiddenModel = hiddenChild->m_Model;
    ASSERT_NE(sourceModel, nullptr);
    ASSERT_NE(hiddenModel, nullptr);
    ASSERT_NE(sourceModel, hiddenModel);
    sourceModel->m_ActiveAnims[0].frame = 3.0f;
    hiddenModel->m_ActiveAnims[0].frame = 9.0f;
    hiddenObjects->m_pZList = ZUniMemory::New<REFTAB>(16, 0);
    hiddenObjects->m_pZList->Add(hidden->GetRef());
    owner->AttachEvent(*list);
    list->m_Objects = nullptr;
    list->m_HiddenObjects = hiddenObjects;
    list->m_ReuseObjects = true;
    source->BaseGeom()->m_lControl &= ~0x400u;
    REFTAB objects(16, 0);
    objects.Add(source->GetRef());
    EXPECT_EQ(list->AcquireObject("Guard", &objects, nullptr), source->GetRef());
    EXPECT_EQ(sourceChild->m_lVariantId, 29u);
    EXPECT_EQ(hiddenChild->m_lVariantId, 29u);
    EXPECT_EQ(sourceChild->m_Model, sourceModel);
    EXPECT_EQ(hiddenChild->m_Model, hiddenModel);
    EXPECT_FLOAT_EQ(sourceChild->m_Model->m_ActiveAnims[0].frame, 3.0f);
    EXPECT_FLOAT_EQ(hiddenChild->m_Model->m_ActiveAnims[0].frame, 9.0f);
    // Keep cleanup safe even if a future regression aliases the owning model pointers.
    sourceChild->m_Model = sourceModel;
    hiddenChild->m_Model = hiddenModel;
}

TEST_F(CutSequenceCoreTest, ListDestinationMoveStartsFromAuthoredLocalMatrixAndPosition)
{
    auto* list = Make<CCutSequenceList>("CutSequenceList");
    ASSERT_NE(list, nullptr);
    auto* root = MakeExtraGeom<ZGROUP>("DestinationSceneRoot");
    auto* owner = MakeGeom();
    auto* source = MakeGeom();
    auto* target = MakeGeom();
    auto* destination = MakeGeom();
    owner->AttachEvent(*list);
    list->m_DestinationPosition.m_Value = destination->GetRef();
    ZMat3x3 matrix;
    mreset(matrix.data);
    const ZVector3 position(4, 7, 11);
    source->BaseGeom()->m_mMat = matrix;
    source->BaseGeom()->m_vPos = position;
    // Rootless destination leaves the supplied local TM unchanged in GetRootMatPos;
    // the moved target must still be a scene child for SetRootTM to apply it.
    LinkChild(*root, *target);
    ASSERT_EQ(target->BaseGeom()->Parent(), root->BaseGeom());
    ASSERT_EQ(destination->BaseGeom()->Parent(), nullptr);
    list->MoveObject(target->GetRef(), source->GetRef());
    ZMat3x3 result;
    ZVector3 translation;
    target->GetRootTM(result, translation);
    EXPECT_FLOAT_EQ(translation.x, position.x);
    EXPECT_FLOAT_EQ(translation.y, position.y);
    EXPECT_FLOAT_EQ(translation.z, position.z);
    for (unsigned i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(result.data[i], matrix.data[i]);
}

TEST_F(CutSequenceCoreTest, ListQueuesDisabledStartsWithoutDuplicatingRecordsAndClearsOnDestruction)
{
    auto* metadata = Make<CCutSequenceList>("CutSequenceList");
    ASSERT_NE(metadata, nullptr);
    auto* owner = MakeGeom();
    auto* requester = MakeGeom();
    {
        auto& list = *MakeProbe<ListProbe>(*metadata->GetRoutClassInfo());
        owner->AttachEvent(list);
        owner->m_pZList = ZUniMemory::New<REFTAB>(16, 0);
        list.m_LetterBox = false;
        list.RegisterInstance(0);
        list.Init();
        EngineData().GetSceneCom()->SetVal("HitmanDisabled", 1);
        list.Command(list.m_msgStart, requester);
        ASSERT_NE(CCutSequenceList::s_Queue, nullptr);
        EXPECT_EQ(list.m_InstanceCount, 0u);
        EXPECT_EQ(CCutSequenceList::s_Queue->Count(), 1);
        EXPECT_FALSE(list.m_Playing);
        EXPECT_TRUE(list.m_Autostarted);
        list.Command(list.m_msgStart, requester);
        EXPECT_EQ(CCutSequenceList::s_Queue->Count(), 1);
        list.Command(list.m_msgSetDestPos, reinterpret_cast<ZDATA>(73));
        EXPECT_EQ(list.m_DestinationPosition.GetRef(), 73u);
        DestroyEvent(list);
    }
    EXPECT_EQ(CCutSequenceList::s_Queue, nullptr);
}

TEST(CutSequenceObjectData, AnimationTokenizerPreservesPcWhitespaceAndLengthRules)
{
    SCutSequenceObjectData data;
    data.m_AnimationNames = "first,   second ,third";
    EXPECT_STREQ(data.GetAnimationName(0), "first");
    EXPECT_STREQ(data.GetAnimationName(1), "second ");
    EXPECT_STREQ(data.GetAnimationName(2), "third");
    EXPECT_EQ(data.GetAnimationName(3), nullptr);
    data.m_AnimationNames = ",next";
    EXPECT_STREQ(data.GetAnimationName(0), "");
    EXPECT_STREQ(data.GetAnimationName(1), "next");
    data.m_AnimationNames = nullptr;
    EXPECT_EQ(data.GetAnimationName(0), nullptr);
    const std::string accepted(62, 'a');
    data.m_AnimationNames = accepted.c_str();
    ASSERT_NE(data.GetAnimationName(0), nullptr);
    EXPECT_EQ(std::strlen(data.GetAnimationName(0)), 62u);
    const std::string rejected(63, 'a');
    data.m_AnimationNames = rejected.c_str();
    EXPECT_EQ(data.GetAnimationName(0), nullptr);
}

TEST(CutSequenceObjectData, PositionFallsBackWhenNoListExists)
{
    SCutSequenceObjectData data;
    data.m_Position = 37;
    EXPECT_EQ(data.GetPosition(0), 37u);
    EXPECT_EQ(data.GetPosition(6), 37u);
}

TEST_F(CutSequenceAnimationTest, LoadedInfoReachesRealActorSlotsThroughFrameUpdateAndTimelineCommand)
{
    // PC 0x532CE0/0x532BC0 -> 0x534100 -> 0x533C90 -> 0x530B40.
    auto* actor = Actor("cutsequence actor");
    auto* info = LoadInfo("first", true);
    auto* command = Make<CCutSequenceCommand>("CutSequenceCommand");
    Owner->AttachEvent(*command);
    command->m_iTime = 0;
    command->m_rObject.m_Value = 0;
    SetString(command->m_sObject, "Scene!Guard");
    SetString(command->m_sSceneVariable, "");
    command->m_Command.m_Value = actor->TimelineMessage = Message("AnimationTimelineCommand");
    command->m_iData = 37;
    command->ChangeStatus(ZEventBase::STATUS_OK, false);
    ASSERT_EQ(List->m_Events.Count(), 1);

    List->FrameUpdate();

    EXPECT_TRUE(List->m_SceneStates[0].m_Started);
    ASSERT_EQ(actor->Activations, 1);
    EXPECT_EQ(actor->LastControl, 17);
    EXPECT_EQ(actor->InvisibleCalls, 1);
    EXPECT_EQ(actor->GeometryUpdates, 1);
    auto& active = actor->m_Model->m_ActiveAnims[0];
    EXPECT_EQ(active.header, &Headers[1]);
    EXPECT_EQ(active.mode & 7, 3);
    EXPECT_FLOAT_EQ(active.frame, 2.0f);
    EXPECT_FLOAT_EQ(active.endFrame, 5.0f);
    EXPECT_FLOAT_EQ(active.deltaframe, 25.0f);
    EXPECT_FLOAT_EQ(info->m_Data.m_AnimationEndFrame, 5.0f);
    EXPECT_EQ(actor->TimelineCalls, 0); // Native strict event-time < frame boundary.
    actor->UpdateAnimationsAndGroundLink(0.04f);
    EXPECT_FLOAT_EQ(active.frame, 3.0f);

    ++SysInterface().FrameTime.secs;
    List->FrameUpdate();
    EXPECT_EQ(actor->Activations, 1);
    EXPECT_EQ(actor->TimelineCalls, 1);
    EXPECT_EQ(actor->TimelinePayload, 37u);
    ++SysInterface().FrameTime.secs;
    List->FrameUpdate();
    EXPECT_EQ(actor->TimelineCalls, 1);
}

TEST_F(CutSequenceAnimationTest, LinkedObjectWalksBackwardPastOrdinaryLinksButNotGroups)
{
    auto* actor = Actor("earlier IK actor");
    auto* plain = MakeExtraGeom<ZLNKOBJ>("later ordinary link");
    LinkChild(*Group, *plain);
    auto* info = LoadInfo("first", false);
    List->FrameUpdate();
    ASSERT_EQ(actor->Activations, 1);
    EXPECT_EQ(actor->LastControl, 1);
    EXPECT_EQ(actor->m_Model->m_ActiveAnims[0].header, &Headers[1]);
    EXPECT_FLOAT_EQ(info->m_Data.m_AnimationEndFrame, 10.0f);
    EXPECT_EQ(plain->m_Model->m_ActiveAnims[0].mode & 7, 0);

    auto* barrier = MakeExtraGeom<ZGROUP>("later group boundary");
    LinkChild(*Group, *barrier);
    List->StartScene(Scene);
    EXPECT_EQ(actor->Activations, 1); // PC 0x530B40 does not scan across this boundary.
    EXPECT_EQ(actor->GeometryUpdates, 1);
}

TEST_F(CutSequenceAnimationTest, AnimationChainUsesLoadedPositionCountAndStrictEndBoundary)
{
    auto* actor = Actor("chained IK actor");
    auto* info = LoadInfo("first, second", true, 2);
    ASSERT_EQ(info->m_Data.m_Positions.Count(), 2);
    EXPECT_FALSE(info->m_Data.m_HasPosition); // Zero refs still bound the native chain count.
    List->FrameUpdate();
    ASSERT_EQ(actor->Activations, 1);
    List->UpdateScene(Scene, 5.0f);
    EXPECT_EQ(actor->Activations, 1);
    EXPECT_EQ(info->m_Data.m_AnimationIndex, 0);

    SysInterface().FrameTime.secs += 256; // 6.25 authored frames.
    List->FrameUpdate();
    ASSERT_EQ(actor->Activations, 2);
    EXPECT_EQ(actor->LastControl, 17);
    EXPECT_EQ(actor->GeometryUpdates, 2);
    EXPECT_EQ(actor->m_Model->m_ActiveAnims[0].header, &Headers[2]);
    EXPECT_EQ(info->m_Data.m_AnimationIndex, 1);
    EXPECT_FLOAT_EQ(info->m_Data.m_AnimationEndFrame, 25.0f);
    List->UpdateScene(Scene, 30.0f);
    EXPECT_EQ(actor->Activations, 2);
}

TEST_F(CutSequenceAnimationTest, AnimationNamesAloneDoNotInventUnpositionedChainEntries)
{
    auto* actor = Actor("single IK actor");
    auto* info = LoadInfo("first, second", true);
    List->FrameUpdate();
    ASSERT_EQ(actor->Activations, 1);
    List->UpdateScene(Scene, 20.0f);
    EXPECT_EQ(actor->Activations, 1);
    EXPECT_EQ(info->m_Data.m_AnimationIndex, 0);
    EXPECT_FLOAT_EQ(info->m_Data.m_AnimationEndFrame, 5.0f);
}

TEST_F(CutSequenceAnimationTest, TemplateActorAcquisitionReusesRootCounterpartWithoutSharingModel)
{
    auto* sourceActor = Actor("template IK actor");
    auto* counterpart = MakeExtraGeom<ZGROUP>("Root!Scene!Guard");
    auto* liveActor = Actor("live IK actor", counterpart);
    auto* objects = MakeExtraGeom<ZLIST>("root cutsequence objects");
    objects->m_pZList = ZUniMemory::New<REFTAB>(16, 0);
    objects->m_pZList->Add(counterpart->GetRef());
    List->m_Objects = objects;
    List->m_ReuseObjects = false;
    Group->BaseGeom()->m_lControl |= 0x400u;
    auto* info = LoadInfo("first", true);

    EXPECT_EQ(List->AcquireObject("Guard", Scene->m_pZList, &info->m_Data), counterpart->GetRef());
    EXPECT_EQ(List->m_CreatedObjects.Count(), 0);
    ASSERT_EQ(List->m_ReusedObjects.Count(), 1);
    auto* record = reinterpret_cast<CCutSequenceList::ObjectRecord*>(
        List->m_ReusedObjects.Find(counterpart->GetRef()));
    ASSERT_NE(record, nullptr);
    EXPECT_EQ(record->m_Data.m_Original, Group->GetRef());
    EXPECT_EQ(record->m_Data.m_Users, 1u);
    EXPECT_EQ(sourceActor->InvisibleCalls, 0);
    EXPECT_EQ(liveActor->InvisibleCalls, 1);
    EXPECT_NE(sourceActor->m_Model, liveActor->m_Model);

    List->StartScene(Scene);
    EXPECT_EQ(liveActor->Activations, 1);
    EXPECT_EQ(sourceActor->Activations, 0);
    EXPECT_EQ(liveActor->m_Model->m_ActiveAnims[0].header, &Headers[1]);
}
