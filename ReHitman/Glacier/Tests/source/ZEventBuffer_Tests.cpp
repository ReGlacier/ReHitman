#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZSTL/ZOffsetAlloc.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

using namespace Glacier;

namespace
{
    static_assert(sizeof(ZEventBuffer) == 0x1C);
    static_assert(sizeof(ZEventBase) == 0x2C);

    struct TestEvent : public ZEventBase
    {
        // A user-provided constructor prevents value-initialization from zeroing arena metadata.
        TestEvent() {}
        const char* EventName() override { return "TestEvent"; }
    };

    struct RecordingOutputStream final : public IOutputSerializerStream
    {
        std::vector<std::string> Events;
        std::vector<uint32_t> ContainerCounts;
        std::vector<uint32_t> UInt32Values;
        std::vector<std::string> StringValues;
        uint32_t NextToken{ 0 };

        RecordingOutputStream()
            : IOutputSerializerStream(TYPE_TagsAndDictionary, CONTENT_SimpleRepack)
        {
        }

        ~RecordingOutputStream() override
        {
            if (!m_Finished)
                End();
        }

        void Skip() override {}
        void ExchangeContainer(const ZToken, unsigned int* count) override
        {
            ContainerCounts.push_back(*count);
            Events.emplace_back("Container");
        }
        void ExchangeRaw(const ZToken, void*, const unsigned int) override {}
        ZToken GetToken(const char*) override { return ZToken(static_cast<int32_t>(NextToken++)); }
        void BeginArray(const ZToken, const unsigned int count) override
        {
            ContainerCounts.push_back(count);
            Events.emplace_back("BeginArray");
        }
        void EndArray() override { Events.emplace_back("EndArray"); }
        void ExchangeHeader(const ZToken, const EPropertyType) override { Events.emplace_back("Header"); }
        void ExchangeFooter(const EPropertyType) override { Events.emplace_back("Footer"); }
        void ExchangeData(ZSerializable*) override {}
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override {}
        void ExchangeData(void*, const ZEnumInfo*) override {}
        void ExchangeData(zstring&) override {}
        void ExchangeData(const char*& value) override
        {
            StringValues.emplace_back(value ? value : "");
            Events.emplace_back("String");
        }
        void ExchangeData(double&) override {}
        void ExchangeData(float&) override {}
        void ExchangeData(uint8_t&) override {}
        void ExchangeData(int8_t&) override {}
        void ExchangeData(uint16_t&) override {}
        void ExchangeData(int16_t&) override {}
        void ExchangeData(uint32_t& value) override
        {
            UInt32Values.push_back(value);
            Events.emplace_back("U32");
        }
        void ExchangeData(int32_t&) override {}
        void ExchangeData(bool&) override {}
    };

    struct PlaybackInputStream final : public IInputSerializerStream
    {
        const RecordingOutputStream& Saved;
        size_t UInt32Index{ 0 };
        size_t StringIndex{ 0 };
        uint32_t NextToken{ 0 };

        explicit PlaybackInputStream(const RecordingOutputStream& saved)
            : Saved(saved)
        {
            m_Type = TYPE_TagsAndDictionary;
            m_Content = CONTENT_SimpleRepack;
        }

        ~PlaybackInputStream() override { End(); }
        void ExchangeContainer(const ZToken, unsigned int* count) override
        {
            *count = Saved.ContainerCounts.at(0);
        }
        void ExchangeRaw(const ZToken, void*, const unsigned int) override {}
        ZToken GetToken(const char*) override { return ZToken(static_cast<int32_t>(NextToken++)); }
        void BeginArray(const ZToken, const unsigned int) override {}
        void EndArray() override {}
        void ExchangeHeader(const ZToken, const EPropertyType) override {}
        void ExchangeFooter(const EPropertyType) override {}
        void ExchangeData(ZSerializable*) override {}
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override {}
        void ExchangeData(void*, const ZEnumInfo*) override {}
        void ExchangeData(zstring&) override {}
        void ExchangeData(const char*& value) override
        {
            value = Saved.StringValues.at(StringIndex++).c_str();
        }
        void ExchangeData(double&) override {}
        void ExchangeData(float&) override {}
        void ExchangeData(uint8_t&) override {}
        void ExchangeData(int8_t&) override {}
        void ExchangeData(uint16_t&) override {}
        void ExchangeData(int16_t&) override {}
        void ExchangeData(uint32_t& value) override
        {
            value = Saved.UInt32Values.at(UInt32Index++);
        }
        void ExchangeData(int32_t&) override {}
        void ExchangeData(bool&) override {}
        bool Visit(ISerializerVisitor*) override { return false; }
    };
}

TEST(ZEventBuffer, ConstructorInitializesAlignedEventRamAndRefs)
{
    ZEventBuffer buffer(30);

    EXPECT_EQ(buffer.m_lEventRamSize, 32u);
    ASSERT_NE(buffer.m_pEventRam, nullptr);
    ASSERT_NE(buffer.m_pEventAlloc, nullptr);
    ASSERT_NE(buffer.m_EventRefs, nullptr);
    EXPECT_EQ(buffer.m_lAllocatedEventsRam, 0u);
    EXPECT_EQ(buffer.m_lNrAllocatedEvents, 0u);
}

TEST(ZEventBuffer, AllocAndFreeEventRamTrackAlignedSizes)
{
    ZEventBuffer buffer(128);

    ZEventBase* event = buffer.AllocEventRam(0x2C);

    ASSERT_NE(event, nullptr);
    EXPECT_EQ(event->m_lEventAllocSize, 0x2Cu >> 2);
    EXPECT_EQ(buffer.m_lAllocatedEventsRam, 0x2Cu);
    EXPECT_EQ(buffer.m_lNrAllocatedEvents, 1u);

    buffer.FreeEventRam(event);

    EXPECT_EQ(buffer.m_lAllocatedEventsRam, 0u);
    EXPECT_EQ(buffer.m_lNrAllocatedEvents, 0u);
}

TEST(ZEventBuffer, AllocRefStoresAndResolvesEventPointer)
{
    ZEventBuffer buffer(128);
    alignas(TestEvent) unsigned char eventStorage[sizeof(TestEvent)]{};
    TestEvent* event = reinterpret_cast<TestEvent*>(eventStorage);

    ZREF ref = buffer.AllocRef(event);

    EXPECT_EQ(ref, 1u);
    EXPECT_EQ(buffer.m_EventRefs->Ptr2REF(buffer.m_EventRefs->GetBufferPtr()), 0u);
    EXPECT_EQ(buffer.ConvEventRefToPtr(ref), event);
    EXPECT_EQ(buffer.ConvEventRefToPtr(0), nullptr);
    EXPECT_EQ(buffer.ConvEventRefToPtr(2), nullptr);
    EXPECT_EQ(buffer.ConvEventRefToPtr(0xFFFFFFFF), nullptr);

    buffer.FreeRef(ref);
    EXPECT_EQ(buffer.m_EventRefs->Count(), 0u);
    EXPECT_EQ(buffer.ConvEventRefToPtr(ref), nullptr);
}

TEST(ZEventBuffer, AllocRefDirectStoresRequestedReference)
{
    ZEventBuffer buffer(128);
    alignas(TestEvent) unsigned char eventStorage[sizeof(TestEvent)]{};
    TestEvent* event = reinterpret_cast<TestEvent*>(eventStorage);

    int returnedRef = buffer.AllocRefDirect(event, 5);

    EXPECT_EQ(returnedRef, 6);
    EXPECT_EQ(buffer.ConvEventRefToPtr(returnedRef), event);
    EXPECT_EQ(buffer.ConvEventRefToPtr(5), nullptr);
    buffer.FreeRef(returnedRef);
    EXPECT_EQ(buffer.m_EventRefs->Count(), 0u);
}

using ZEventBufferEngineTest = Tests::EngineFixture;

TEST_F(ZEventBufferEngineTest, SaveObjectWritesEventRefsAndTypes)
{
    ZEventBuffer buffer(128);
    TestEvent event;
    alignas(ZGEOM) unsigned char geomStorage[sizeof(ZGEOM)]{};
    ZGEOM* geom = reinterpret_cast<ZGEOM*>(geomStorage);
    geom->m_baseGeom = nullptr;
    event.m_pBaseGeom = geom;
    ZREF ref = event.GetRef();

    RecordingOutputStream stream;

    buffer.SaveObject(stream);

    ASSERT_FALSE(stream.ContainerCounts.empty());
    EXPECT_EQ(stream.ContainerCounts[0], 1u);
    ASSERT_FALSE(stream.UInt32Values.empty());
    EXPECT_EQ(ref, 1u);
    EXPECT_EQ(stream.UInt32Values[0], static_cast<uint32_t>(ref - 1));
    ASSERT_FALSE(stream.StringValues.empty());
    EXPECT_EQ(stream.StringValues[0], "TestEvent");

    event.m_pBaseGeom = nullptr;
}

TEST(ZEventBuffer, RegisteredNullPointerHasNonzeroFreeableRef)
{
    ZEventBuffer buffer(128);
    const ZREF ref = buffer.AllocRef(nullptr);

    EXPECT_EQ(ref, 1u);
    EXPECT_EQ(buffer.m_EventRefs->Count(), 1u);
    EXPECT_EQ(buffer.ConvEventRefToPtr(ref), nullptr);
    EXPECT_EQ(buffer.ConvEventRefToPtr(0), nullptr);
    buffer.FreeRef(ref);
    EXPECT_EQ(buffer.m_EventRefs->Count(), 0u);
}

TEST(ZEventBuffer, FreeRefRejectsNullUnallocatedAndStaleRefs)
{
    ZEventBuffer buffer(128);
    alignas(TestEvent) unsigned char eventStorage[sizeof(TestEvent)]{};
    auto* event = reinterpret_cast<TestEvent*>(eventStorage);
    const ZREF ref = buffer.AllocRef(event);

    EXPECT_THROW(buffer.FreeRef(0), std::runtime_error);
    EXPECT_THROW(buffer.FreeRef(2), std::runtime_error);
    EXPECT_THROW(buffer.FreeRef(0xFFFFFFFF), std::runtime_error);
    EXPECT_EQ(buffer.m_EventRefs->Count(), 1u);
    EXPECT_EQ(buffer.ConvEventRefToPtr(ref), event);

    buffer.FreeRef(ref);
    EXPECT_THROW(buffer.FreeRef(ref), std::runtime_error);
    EXPECT_EQ(buffer.m_EventRefs->Count(), 0u);
}

TEST(ZEventBuffer, ReusingFirstSlotChangesGenerationAndKeepsNullInvalid)
{
    ZEventBuffer buffer(128);
    ZUniMemory::Delete(buffer.m_EventRefs);
    buffer.m_EventRefs = ZUniMemory::New<ZFixedSizeMemoryManager<ZEventBase*>>(1);
    alignas(TestEvent) unsigned char eventStorage[sizeof(TestEvent)]{};
    auto* event = reinterpret_cast<TestEvent*>(eventStorage);

    const ZREF first = buffer.AllocRefDirect(event, 0);
    EXPECT_EQ(first, 1u);
    EXPECT_EQ(buffer.ConvEventRefToPtr(first), event);
    buffer.FreeRef(first);

    const ZREF reused = buffer.AllocRef(event);
    EXPECT_EQ(reused, 2u);
    EXPECT_EQ(buffer.ConvEventRefToPtr(first), nullptr);
    EXPECT_EQ(buffer.ConvEventRefToPtr(0), nullptr);
    EXPECT_EQ(buffer.ConvEventRefToPtr(reused), event);
    EXPECT_THROW(buffer.FreeRef(first), std::runtime_error);
    buffer.FreeRef(reused);
    EXPECT_EQ(buffer.m_EventRefs->Count(), 0u);
}

TEST_F(ZEventBufferEngineTest, FirstConstructedEventHasNonzeroRefAndDestructorReleasesIt)
{
    ZEventBuffer buffer(128);
    ZREF ref = 0;
    {
        TestEvent event;
        ref = event.GetRef();
        EXPECT_EQ(ref, 1u);
        EXPECT_EQ(ZEventBase::RefToPtr(ref), &event);
        EXPECT_EQ(ZEventBase::RefToPtr(0), nullptr);
        EXPECT_EQ(buffer.m_EventRefs->Count(), 1u);
    }

    EXPECT_EQ(buffer.m_EventRefs->Count(), 0u);
    EXPECT_EQ(ZEventBase::RefToPtr(ref), nullptr);
}

TEST_F(ZEventBufferEngineTest, DeleteReleasesFirstEventRefAndEventRam)
{
    ZEventBuffer buffer(128);
    auto* storage = static_cast<TestEvent*>(buffer.AllocEventRam(sizeof(TestEvent)));
    EXPECT_EQ(storage->m_lEventAllocSize, sizeof(TestEvent) >> 2);
    auto* event = znew_placement(storage);
    EXPECT_EQ(event->m_lEventAllocSize, sizeof(TestEvent) >> 2);
    const ZREF ref = event->GetRef();
    EXPECT_EQ(ref, 1u);
    EXPECT_EQ(buffer.m_lNrAllocatedEvents, 1u);
    EXPECT_EQ(buffer.m_lAllocatedEventsRam, sizeof(TestEvent));

    event->Delete();

    EXPECT_EQ(buffer.m_EventRefs->Count(), 0u);
    EXPECT_EQ(buffer.m_lNrAllocatedEvents, 0u);
    EXPECT_EQ(buffer.m_lAllocatedEventsRam, 0u);
    EXPECT_EQ(ZEventBase::RefToPtr(ref), nullptr);
    EXPECT_EQ(ZEventBase::RefToPtr(0), nullptr);
}

TEST_F(ZEventBufferEngineTest, ConstructorConsumesPublicDirectRefIncludingGeneration)
{
    ZEventBuffer buffer(128);
    const ZREF rawRef = 2 * buffer.m_EventRefs->GetCapacity() + 5;
    EXPECT_EQ(ZEventBase::m_DirectRef, 0u);
    ZEventBase::m_DirectRef = rawRef + 1;
    {
        ZEventBase event;
        EXPECT_EQ(event.GetRef(), rawRef + 1);
        EXPECT_EQ(ZEventBase::m_DirectRef, 0u);
        EXPECT_EQ(ZEventBase::RefToPtr(rawRef + 1), &event);
        EXPECT_EQ(ZEventBase::RefToPtr(rawRef), nullptr);
        EXPECT_EQ(buffer.m_EventRefs->Ptr2REF(buffer.m_EventRefs->REF2Ptr(rawRef)), rawRef);
    }
    EXPECT_EQ(buffer.m_EventRefs->Count(), 0u);
    EXPECT_EQ(ZEventBase::RefToPtr(rawRef + 1), nullptr);
}

TEST_F(ZEventBufferEngineTest, BufferAndPointerSerializationRestoreFirstEventWithoutReservingNull)
{
    ZEventBuffer buffer(128);
    RecordingOutputStream savedBuffer;
    RecordingOutputStream savedPointers;
    {
        ZEventBase event;
        alignas(ZGEOM) unsigned char geomStorage[sizeof(ZGEOM)]{};
        auto* geom = reinterpret_cast<ZGEOM*>(geomStorage);
        geom->m_baseGeom = nullptr;
        event.m_pBaseGeom = geom;

        buffer.SaveObject(savedBuffer);
        ZEventBase* pointer = &event;
        savedPointers.Exchange("Event", pointer);
        pointer = nullptr;
        savedPointers.Exchange("NullEvent", pointer);
        event.m_pBaseGeom = nullptr;
    }

    EXPECT_EQ(buffer.m_EventRefs->Count(), 0u);
    EXPECT_EQ(savedBuffer.UInt32Values, (std::vector<uint32_t>{ 0 }));
    EXPECT_EQ(savedBuffer.StringValues, (std::vector<std::string>{ "" }));
    EXPECT_EQ(savedPointers.UInt32Values, (std::vector<uint32_t>{ 1, 0 }));

    PlaybackInputStream bufferInput(savedBuffer);
    buffer.LoadObject(bufferInput);
    auto* restored = ZEventBase::RefToPtr(1);
    EXPECT_NE(restored, nullptr);
    EXPECT_EQ(ZEventBase::m_DirectRef, 0u);
    EXPECT_EQ(buffer.m_EventRefs->Count(), 1u);
    EXPECT_EQ(buffer.m_lNrAllocatedEvents, 1u);
    EXPECT_EQ(ZEventBase::RefToPtr(0), nullptr);

    PlaybackInputStream pointerInput(savedPointers);
    ZEventBase* pointer = nullptr;
    pointerInput.Exchange("Event", pointer);
    EXPECT_EQ(pointer, restored);
    pointerInput.Exchange("NullEvent", pointer);
    EXPECT_EQ(pointer, nullptr);

    if (restored)
    {
        EXPECT_EQ(restored->GetRef(), 1u);
        restored->Delete();
    }
    EXPECT_EQ(buffer.m_EventRefs->Count(), 0u);
    EXPECT_EQ(buffer.m_lNrAllocatedEvents, 0u);
    EXPECT_EQ(buffer.m_lAllocatedEventsRam, 0u);
}

TEST_F(ZEventBufferEngineTest, LoadObjectRetainsMatchingRawRef)
{
    ZEventBuffer buffer(128);
    TestEvent event;
    RecordingOutputStream saved;
    saved.ContainerCounts = { 1 };
    saved.UInt32Values = { event.GetRef() - 1 };
    saved.StringValues = { "TestEvent" };

    PlaybackInputStream input(saved);
    buffer.LoadObject(input);

    EXPECT_EQ(ZEventBase::RefToPtr(event.GetRef()), &event);
    EXPECT_EQ(buffer.m_EventRefs->Count(), 1u);
    EXPECT_EQ(buffer.m_lNrAllocatedEvents, 0u);
    EXPECT_EQ(ZEventBase::m_DirectRef, 0u);
}

TEST_F(ZEventBufferEngineTest, LoadObjectDeletesGapsAndReplacesMismatchedGeneration)
{
    ZEventBuffer buffer(256);
    auto* first = znew_placement(buffer.AllocEventRam(sizeof(ZEventBase)));
    auto* second = znew_placement(buffer.AllocEventRam(sizeof(ZEventBase)));
    const ZREF firstRef = first->GetRef();
    const ZREF secondRef = second->GetRef();
    const ZREF rawRef = buffer.m_EventRefs->GetCapacity() + 1;
    RecordingOutputStream saved;
    saved.ContainerCounts = { 1 };
    saved.UInt32Values = { rawRef };
    saved.StringValues = { "" };

    PlaybackInputStream input(saved);
    buffer.LoadObject(input);

    EXPECT_EQ(ZEventBase::RefToPtr(firstRef), nullptr);
    EXPECT_EQ(ZEventBase::RefToPtr(secondRef), nullptr);
    EXPECT_EQ(buffer.m_EventRefs->Count(), 1u);
    EXPECT_EQ(buffer.m_lNrAllocatedEvents, 1u);
    EXPECT_EQ(ZEventBase::m_DirectRef, 0u);
    auto* restored = ZEventBase::RefToPtr(rawRef + 1);
    EXPECT_NE(restored, nullptr);
    if (restored)
    {
        EXPECT_EQ(restored->GetRef(), rawRef + 1);
        restored->Delete();
    }
    EXPECT_EQ(buffer.m_EventRefs->Count(), 0u);
    EXPECT_EQ(buffer.m_lNrAllocatedEvents, 0u);
}
