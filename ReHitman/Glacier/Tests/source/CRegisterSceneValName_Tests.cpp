#include <Glacier/EventBase/CRegisterSceneValName.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/Serializer/ZPackedOutput.h>
#include <Glacier/ZMessageResolver.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(CRegisterSceneValName) == 0x30);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, CRegisterSceneValName>);
    static_assert(std::is_same_v<decltype(&CRegisterSceneValName::LoadObject), decltype(&ZBaseConRout::LoadObject)>);
    static_assert(std::is_same_v<decltype(&CRegisterSceneValName::SaveObject), decltype(&ZBaseConRout::SaveObject)>);
    static_assert(std::is_same_v<decltype(&CRegisterSceneValName::Command), decltype(&ZBaseConRout::Command)>);
    static_assert(std::is_same_v<decltype(&CRegisterSceneValName::DoEvent), decltype(&ZBaseConRout::DoEvent)>);
    static_assert(std::is_same_v<decltype(&CRegisterSceneValName::Remove), decltype(&ZBaseConRout::Remove)>);

    struct PackedBytes final : ZInputStreamBase
    {
        std::vector<char> Bytes;
        size_t Offset = 0;

        explicit PackedBytes(std::vector<char> bytes) : Bytes(std::move(bytes))
        {
            m_ChangeEndianness = false;
        }
        uint32_t ReadRaw(char* address, uint32_t size) override
        {
            const auto count = std::min(size, static_cast<uint32_t>(Bytes.size() - Offset));
            if (count) std::memcpy(address, Bytes.data() + Offset, count);
            Offset += count;
            return count;
        }
        uint32_t ReadChangeEndianness(char* address, uint32_t size, uint32_t mask) override
        {
            uint32_t count = 0;
            while (count < size && Offset < Bytes.size())
            {
                address[count ^ mask] = Bytes[Offset++];
                ++count;
            }
            return count;
        }
    };

    struct PackedSink final : IOutputStream
    {
        std::vector<char> Bytes;
        uint32_t Write(const void* address, uint32_t size) override
        {
            const auto* bytes = static_cast<const char*>(address);
            Bytes.insert(Bytes.end(), bytes, bytes + size);
            return size;
        }
    };

    template <typename T>
    void Append(std::vector<char>& bytes, T value, bool bigEndian = false)
    {
        const auto* raw = reinterpret_cast<const char*>(&value);
        if (bigEndian)
            for (size_t i = sizeof(T); i; --i) bytes.push_back(raw[i - 1]);
        else
            bytes.insert(bytes.end(), raw, raw + sizeof(T));
    }

    // Independent PC wire fixture, not produced by the class's property table/writer.
    std::vector<char> LevelWire(ISerializerStream::EType type, bool bigEndian, uint32_t nameToken)
    {
        static constexpr char signature[] = "IOPacked v0.1";
        static constexpr char strings[] = "\0rSceneAnchor";
        std::vector<char> bytes(std::begin(signature), std::end(signature));
        Append<uint8_t>(bytes, bigEndian ? 1 : 0);
        Append<uint32_t>(bytes, type, bigEndian);
        Append<uint32_t>(bytes, ISerializerStream::CONTENT_LevelFile, bigEndian);
        Append<uint32_t>(bytes, 1, bigEndian); // Largest string token (zero is an allocated empty string).
        Append<uint32_t>(bytes, sizeof(strings), bigEndian);
        bytes.insert(bytes.end(), std::begin(strings), std::end(strings));
        Append<uint32_t>(bytes, 0, bigEndian); // Object count; loading the RTP body directly.
        if (type & ISerializerStream::TYPE_Tags)
            Append<uint8_t>(bytes, ZPackedStream::TAG_String);
        Append<uint32_t>(bytes, nameToken, bigEndian);
        return bytes;
    }

    struct RemovalProbe final : CRegisterSceneValName
    {
        RemovalProbe() {}
        void Remove() override { ++Calls; CRegisterSceneValName::Remove(); }
        static inline int Calls = 0;
    };

    class RegisterSceneValNameTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousStatus = ZEventBase::m_DefaultStatus;
            PreviousClass = RTP::GetSerializationClassContext();
            PreviousProperty = RTP::GetSerializationPropertyContext();
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 16384, 4096, 8192);
            Host = MakeGeom("scene registration host");
            Other = MakeGeom("replacement scene host");
        }
        void TearDown() override
        {
            for (auto* event : Events) event->Delete();
            for (auto* geom : {Other, Host})
            {
                auto* base = geom->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            for (const auto& saved : ResolverIds) saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZEventBase::m_DefaultStatus = PreviousStatus;
            RTP::ZPropertyInfo context{};
            context.Name = PreviousClass;
            RTP::BeginSerializationContext(context);
            RTP::SetSerializationPropertyContext(PreviousProperty);
        }
        ZSTDOBJ* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            return ZUniMemory::New<ZSTDOBJ>(name, base);
        }
        CRegisterSceneValName* Create(const char* alias = "RegisterSceneValName")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (event) Events.push_back(event);
            return dynamic_cast<CRegisterSceneValName*>(event);
        }
        void ExpectPublished(const char* name, ZGEOM* geom)
        {
            auto* scene = EngineData().GetSceneCom();
            auto* value = scene->GetpVal(name, 0);
            ASSERT_NE(value, nullptr);
            ASSERT_NE(value->lType, nullptr);
            EXPECT_EQ(value->lType->eComType, CCOM_TYPE_INT32);
            EXPECT_EQ(value->lDataLen, sizeof(ZREF));
            uint32_t raw = 0;
            std::memcpy(&raw, reinterpret_cast<const char*>(value + 1) + value->lNameLen, sizeof(raw));
            EXPECT_EQ(raw, geom->GetRef());
            EXPECT_EQ(EngineData().GetSceneVar(name), geom->GetRef());
        }
        ZSTDOBJ* Host = nullptr;
        ZSTDOBJ* Other = nullptr;
        std::vector<ZBaseConRout*> Events;

    private:
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        uint32_t PreviousDirectRef = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousLock = false;
        ZEventBase::EStatus PreviousStatus{};
        const char* PreviousClass = nullptr;
        const char* PreviousProperty = nullptr;
    };

    TEST_F(RegisterSceneValNameTest, RealFactoryAliasesPreserveNativeSizeCasesAndDefaults)
    {
        for (const char* alias : {"RegisterSceneValName", "ZGEOM_RegisterSceneValName"})
        {
            auto* event = Create(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_STREQ(event->EventName(), "RegisterSceneValName");
            EXPECT_EQ(event->m_lEventAllocSize, 0x30u / 4);
            EXPECT_EQ(event->m_lRoutCases, 0u);
            EXPECT_EQ(event->m_Status, ZEventBase::STATUS_New);
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
            EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_RegisterSceneValName");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->m_lSize, 0x30u);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_EQ(info->RoutCases(), 0u);
        }
        EXPECT_FALSE(EngineData().GetSceneCom()->Exists("rSceneAnchor", 0));
    }

    TEST_F(RegisterSceneValNameTest, AnonymousWriteOnlyPropertyHasPcChainAndAdjustedMemberPointers)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &CRegisterSceneValName::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        const auto* property = reinterpret_cast<const RTP::ZVirtualProperty<ZRTString>*>(info.First);
        ASSERT_NE(property, nullptr);
        EXPECT_EQ(property->m_Node.m_Name, nullptr);
        EXPECT_EQ(property->m_Node.m_Next, nullptr);
        EXPECT_EQ(property->m_Node.m_Filter, 1u);
        EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_ZRTString);
        EXPECT_NE(property->m_Get.__pfn, nullptr);
        EXPECT_NE(property->m_Set.__pfn, nullptr);
        EXPECT_EQ(property->m_Get.__delta, -RTP::SerializableSubobjectDelta<CRegisterSceneValName>());
        EXPECT_EQ(property->m_Set.__delta, -RTP::SerializableSubobjectDelta<CRegisterSceneValName>());
    }

    TEST_F(RegisterSceneValNameTest, NativePackedLevelBodyPublishesBeforeInitInTaggedAndReleaseEncodings)
    {
        for (const char* alias : {"RegisterSceneValName", "ZGEOM_RegisterSceneValName"})
        for (const auto type : {ISerializerStream::TYPE_LevelFile, ISerializerStream::TYPE_LevelFileRelease})
        for (const bool bigEndian : {false, true})
        for (const uint32_t nameToken : {0u, 1u})
        {
            auto* event = Create(alias);
            ASSERT_NE(event, nullptr);
            Host->AttachEvent(*event);
            const char* name = nameToken ? "rSceneAnchor" : "";
            EngineData().GetSceneCom()->RemoveVal(name, 0);
            event->m_TimerInterval = 0.375f;
            PackedBytes bytes(LevelWire(type, bigEndian, nameToken));
            ZPackedInput input(&bytes);
            event->LoadObject(input);
            EXPECT_EQ(bytes.Offset, bytes.Bytes.size());
            EXPECT_EQ(event->m_Status, ZEventBase::STATUS_New);
            EXPECT_FLOAT_EQ(event->m_TimerInterval, 0.375f); // Saved-game-only base fields were not consumed.
            ExpectPublished(name, Host);
            input.End();
            event->ChangeStatus(ZEventBase::STATUS_OK, false);
            EXPECT_EQ(event->m_Status, ZEventBase::STATUS_End);
            ExpectPublished(name, Host);
        }
    }

    TEST_F(RegisterSceneValNameTest, SetterCopiesNameOverwritesValueAndDoesNotInferTypeFromPrefix)
    {
        auto* first = Create();
        auto* second = Create();
        ASSERT_NE(first, nullptr);
        ASSERT_NE(second, nullptr);
        Host->AttachEvent(*first);
        Other->AttachEvent(*second);
        for (const char* text : {"rSceneAnchor", "strNotAString", "", "plain name with spaces"})
        {
            EngineData().GetSceneCom()->SetVal(text, "old string", CCOM_TYPE_STRING);
            {
                ZRTString name(text);
                first->SetSceneValName(name);
            }
            ExpectPublished(text, Host);
            second->SetSceneValName(ZRTString(text));
            ExpectPublished(text, Other);
            second->SetSceneValName(ZRTString(text));
            ExpectPublished(text, Other);
        }
        first->Init();
        second->Init();
        ExpectPublished("rSceneAnchor", Other); // Removal does not unregister or restore the older value.
    }

    TEST_F(RegisterSceneValNameTest, GetterAndLevelSaveRejectUnsupportedReadbackWithoutInventingStorage)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Host->AttachEvent(*event);
        event->SetSceneValName(ZRTString("rSceneAnchor"));
        ZRTString name("unchanged output");
        EXPECT_THROW(event->GetSceneValName(name), std::runtime_error);
        EXPECT_STREQ(name.c_str(), "unchanged output");
        PackedSink sink;
        ZPackedOutput output(sink, nullptr, ISerializerStream::TYPE_LevelFile, ISerializerStream::CONTENT_LevelFile, false);
        EXPECT_THROW(event->SaveObject(output), std::runtime_error);
        output.End();
        ExpectPublished("rSceneAnchor", Host);
    }

    TEST_F(RegisterSceneValNameTest, SetterRequiresAttachedGeometry)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        EXPECT_THROW(event->SetSceneValName(ZRTString("rSceneAnchor")), std::runtime_error);
        EXPECT_FALSE(EngineData().GetSceneCom()->Exists("rSceneAnchor", 0));
    }

    TEST_F(RegisterSceneValNameTest, NullStringHandleRetainsNativeInvalidNameFailure)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Host->AttachEvent(*event);
        // Unlike token zero's allocated empty string, this reaches CCom's strlen(nullptr).
        EXPECT_DEATH(event->SetSceneValName(ZRTString{}), "");
    }

    TEST_F(RegisterSceneValNameTest, InitUsesVirtualRemoveAndPreservesInheritedStatusTransitions)
    {
        auto* registration = Create();
        ASSERT_NE(registration, nullptr);
        RemovalProbe::Calls = 0;
        auto* probe = ZBaseConRout::ZRoutCreator::Create::Do<RemovalProbe>(*registration->GetRoutClassInfo());
        ASSERT_NE(probe, nullptr);
        Events.push_back(probe);
        for (uint8_t status = 0; status <= ZEventBase::STATUS_End; ++status)
        {
            probe->m_Status = static_cast<ZEventBase::EStatus>(status);
            probe->Init();
            EXPECT_EQ(RemovalProbe::Calls, status + 1);
            EXPECT_EQ(probe->m_Status, status < ZEventBase::STATUS_OK ? ZEventBase::STATUS_End :
                status == ZEventBase::STATUS_OK ? ZEventBase::STATUS_Remove : static_cast<ZEventBase::EStatus>(status));
        }
        EXPECT_EQ(probe->m_pBaseGeom, nullptr); // Init itself needs neither a host nor a name.
    }

    TEST_F(RegisterSceneValNameTest, SavedGameRoundTripUsesOnlyInheritedPropertiesAndDoesNotRepublish)
    {
        auto* source = Create();
        auto* target = Create();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        Host->AttachEvent(*source);
        source->SetSceneValName(ZRTString("rSceneAnchor"));
        source->m_TimerInterval = 2.25f;
        source->m_fTimePassed.secs = -123456;
        source->m_lRoutCases = 0x12345678;
        source->m_ClassCall = 0xA5;
        PackedSink sink;
        {
            ZPackedOutput output(sink, nullptr, ISerializerStream::TYPE_Tags, ISerializerStream::CONTENT_SavedGame, false);
            source->SaveObject(output); // Must not call the asserting own getter.
            output.End();
        } // End finalizes the format; writer destruction flushes its buffered output to the sink.
        ASSERT_GE(sink.Bytes.size(), sizeof("IOPacked v0.1"));
        ASSERT_EQ(std::memcmp(sink.Bytes.data(), "IOPacked v0.1", sizeof("IOPacked v0.1")), 0);
        PackedBytes bytes(sink.Bytes);
        ZPackedInput input(&bytes);
        target->LoadObject(input); // No host: the level-only setter must not run.
        EXPECT_FLOAT_EQ(target->m_TimerInterval, 2.25f);
        EXPECT_EQ(target->m_fTimePassed.secs, -123456);
        EXPECT_EQ(target->m_lRoutCases, 0x12345678u);
        EXPECT_EQ(target->m_ClassCall, 0xA5);
        EXPECT_EQ(target->m_pBaseGeom, nullptr);
        EXPECT_EQ(bytes.Offset + 1, bytes.Bytes.size()); // Packed output's final EndOfStream marker.
        input.End();
        ExpectPublished("rSceneAnchor", Host);
    }

    TEST_F(RegisterSceneValNameTest, SimpleRepackFiltersBothOwnAndInheritedProperties)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        PackedSink sink;
        {
            ZPackedOutput output(sink, nullptr, ISerializerStream::TYPE_Tags, ISerializerStream::CONTENT_SimpleRepack, false);
            event->SaveObject(output);
            output.End();
        } // Flush the writer before copying the sink into the reader.
        ASSERT_GE(sink.Bytes.size(), sizeof("IOPacked v0.1"));
        ASSERT_EQ(std::memcmp(sink.Bytes.data(), "IOPacked v0.1", sizeof("IOPacked v0.1")), 0);
        PackedBytes bytes(sink.Bytes);
        ZPackedInput input(&bytes);
        const auto before = bytes.Offset;
        event->LoadObject(input);
        EXPECT_EQ(bytes.Offset, before);
        EXPECT_EQ(event->m_Status, ZEventBase::STATUS_New);
        EXPECT_FALSE(EngineData().GetSceneCom()->Exists("rSceneAnchor", 0));
        input.End();
    }
}
