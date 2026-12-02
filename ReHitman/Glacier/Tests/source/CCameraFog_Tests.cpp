#include <Glacier/EventBase/CCameraFog.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Com/ComValueInfo.h>
#include <Glacier/Geom/ZPICOBJ.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/Serializer/ZPackedOutput.h>
#include <Glacier/ZMessageResolver.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstring>
#include <stdexcept>
#include <type_traits>


namespace
{
    using namespace Glacier;

    static_assert(sizeof(CCameraFog) == 0x34);
    static_assert(std::is_base_of_v<CBaseEvent<ZPICOBJ>, CCameraFog>);
#define CAMERA_FOG_INHERITS(Method) \
    static_assert(std::is_same_v<decltype(&CCameraFog::Method), decltype(&ZBaseConRout::Method)>);
    CAMERA_FOG_INHERITS(PreSave)
    CAMERA_FOG_INHERITS(PostSave)
    CAMERA_FOG_INHERITS(PreLoad)
    CAMERA_FOG_INHERITS(PostLoad)
    CAMERA_FOG_INHERITS(PostProcess)
    CAMERA_FOG_INHERITS(LoadSave)
    CAMERA_FOG_INHERITS(LoadObject)
    CAMERA_FOG_INHERITS(SaveObject)
    CAMERA_FOG_INHERITS(ExchangeObject)
    CAMERA_FOG_INHERITS(SetToDefault)
    CAMERA_FOG_INHERITS(GetTypeID)
    CAMERA_FOG_INHERITS(GetEventPriority)
    CAMERA_FOG_INHERITS(Init)
    CAMERA_FOG_INHERITS(Init2)
    CAMERA_FOG_INHERITS(PostInit)
    CAMERA_FOG_INHERITS(PostInit2)
    CAMERA_FOG_INHERITS(CopyData)
    CAMERA_FOG_INHERITS(EventName)
    CAMERA_FOG_INHERITS(ExpandBounds)
    CAMERA_FOG_INHERITS(PreSaveGame)
    CAMERA_FOG_INHERITS(RegisterInstance)
    CAMERA_FOG_INHERITS(CheckPointSave)
    CAMERA_FOG_INHERITS(CheckPointLoad)
    CAMERA_FOG_INHERITS(Reset)
    CAMERA_FOG_INHERITS(TimeUpdate)
    CAMERA_FOG_INHERITS(Command)
    CAMERA_FOG_INHERITS(DoEvent)
    CAMERA_FOG_INHERITS(End)
    CAMERA_FOG_INHERITS(EditorCommand)
    CAMERA_FOG_INHERITS(Remove)
    CAMERA_FOG_INHERITS(SchedUpdate)
    CAMERA_FOG_INHERITS(InitBaseConRout)
    CAMERA_FOG_INHERITS(UnknownCommand)
#undef CAMERA_FOG_INHERITS

    class FogPicture final : public ZPICOBJ
    {
    public:
        FogPicture(const char* name, ZBaseGeom* base) : ZPICOBJ(name, base) {}

        int ReadPixel(const float*, int*) override
        {
            ++DirectPixelCalls;
            ADD_FAILURE() << "CCameraFog must call ReadGlobalPixel with world coordinates, not ReadPixel";
            return 0;
        }

        int ReadGlobalPixel(const float* position, int* auxiliary) override
        {
            ++Samples;
            Position = ZVector3(position[0], position[1], position[2]);
            AuxiliaryWasNull = auxiliary == nullptr;
            int color = 0;
            static_assert(sizeof(color) == sizeof(Color));
            std::memcpy(&color, &Color, sizeof(color));
            return color;
        }

        uint32_t Color = 0;
        unsigned Samples = 0;
        unsigned DirectPixelCalls = 0;
        ZVector3 Position{};
        bool AuxiliaryWasNull = false;
    };

    struct FogPackedBytes final : IOutputStream
    {
        uint32_t Write(const void* source, uint32_t count) override
        {
            if (count > sizeof(Data) - Size)
                throw std::runtime_error("CameraFog packed fixture overflow");
            std::memcpy(Data + Size, source, count);
            Size += count;
            return count;
        }
        void Byte(uint8_t value) { Write(&value, 1); }
        void Word(uint32_t value, bool bigEndian)
        {
            for (unsigned i = 0; i < 4; ++i)
                Byte(static_cast<uint8_t>(value >> (8 * (bigEndian ? 3 - i : i))));
        }
        void Header(uint32_t type, uint32_t content, bool bigEndian)
        {
            constexpr char signature[] = "IOPacked v0.1";
            Write(signature, sizeof(signature));
            Byte(bigEndian ? 1 : 0);
            Word(type, bigEndian);
            Word(content, bigEndian);
        }
        char Data[4096]{};
        uint32_t Size = 0;
        uint32_t BodyEnd = 0;
    };

    struct FogPackedInput final : ZInputStreamBase
    {
        explicit FogPackedInput(const FogPackedBytes& bytes) : Bytes(bytes)
        {
            m_ChangeEndianness = false;
        }
        uint32_t ReadRaw(char* destination, uint32_t count) override
        {
            if (count > Bytes.Size - Offset)
                throw std::runtime_error("CameraFog packed fixture overread");
            std::memcpy(destination, Bytes.Data + Offset, count);
            Offset += count;
            return count;
        }
        uint32_t ReadChangeEndianness(char* destination, uint32_t count, uint32_t mask) override
        {
            if (count > Bytes.Size - Offset)
                throw std::runtime_error("CameraFog packed fixture endian overread");
            for (uint32_t i = 0; i < count; ++i)
                destination[i ^ mask] = Bytes.Data[Offset++];
            return count;
        }
        const FogPackedBytes& Bytes;
        uint32_t Offset = 0;
    };

    constexpr uint32_t FogWireSentinel = 0xD36A925Fu;

    // Literal PC wire format, independent of the event metadata and packed writer.
    FogPackedBytes FogLevelWire(uint32_t type, bool bigEndian, uint32_t nameToken)
    {
        FogPackedBytes bytes;
        bytes.Header(type, 0, bigEndian);
        constexpr char strings[] = "\0fog sample\0missing fog sample";
        bytes.Word(2, bigEndian);
        bytes.Word(sizeof(strings), bigEndian);
        bytes.Write(strings, sizeof(strings));
        bytes.Word(0, bigEndian); // No object roster: the event RTP body follows directly.
        if (type & 1u) bytes.Byte(0x0C); // String.
        bytes.Word(nameToken, bigEndian);
        bytes.BodyEnd = bytes.Size;
        if (type & 1u) bytes.Byte(0x09); // UInt32 uses the Int32 wire tag.
        bytes.Word(FogWireSentinel, bigEndian);
        if (type & 1u) bytes.Byte(0x7F);
        return bytes;
    }

    FogPackedBytes FogSavedGameWire(uint32_t type, bool bigEndian)
    {
        FogPackedBytes bytes;
        bytes.Header(type, 1, bigEndian);
        bytes.Word(0, bigEndian); // No dictionary/string table for type 0 or 1; zero objects.
        if (type & 1u) bytes.Byte(0x0A);
        bytes.Word(0x3F400000u, bigEndian); // Float32 0.75.
        if (type & 1u) bytes.Byte(0x09);
        bytes.Word(static_cast<uint32_t>(-123456), bigEndian);
        if (type & 1u) bytes.Byte(0x09);
        bytes.Word(0x12345678u, bigEndian);
        if (type & 1u) bytes.Byte(0x07);
        bytes.Byte(0xA5);
        bytes.BodyEnd = bytes.Size;
        if (type & 1u) bytes.Byte(0x09);
        bytes.Word(FogWireSentinel, bigEndian);
        if (type & 1u) bytes.Byte(0x7F);
        return bytes;
    }

    void ExpectFogSentinel(ZPackedInput& input, FogPackedInput& transport)
    {
        EXPECT_EQ(transport.Offset, transport.Bytes.BodyEnd);
        uint32_t sentinel = 0;
        input.Exchange(ZToken::Void, sentinel);
        EXPECT_EQ(sentinel, FogWireSentinel);
        if (input.CheckType(ISerializerStream::TYPE_Tags))
            EXPECT_TRUE(static_cast<bool>(input.CheckTag(ZPackedStream::TAG_EndOfStream)));
        EXPECT_EQ(transport.Offset, transport.Bytes.Size);
        input.End();
    }

    class FogInput : public IInputSerializerStream
    {
    public:
        bool Visit(ISerializerVisitor*) override { return true; }
    };

    // Record only transport; the object traversal and RTP exchangers remain real.
    template <bool Saving>
    class FogStream final : public std::conditional_t<Saving, IOutputSerializerStream, FogInput>
    {
    public:
        explicit FogStream(ISerializerStream::EContent content)
        {
            this->m_Type = ISerializerStream::TYPE_TagsAndDictionary;
            this->m_Content = content;
        }
        ~FogStream() override { this->End(); }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override
        {
            EXPECT_LT(NameCount, 8u);
            if (NameCount < 8) Names[NameCount++] = name;
            return ZToken::Void;
        }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, ISerializerStream::EPropertyType type) override
        {
            ASSERT_LT(TypeCount, 8u);
            Types[TypeCount++] = type;
        }
        void ExchangeFooter(ISerializerStream::EPropertyType type) override
        {
            ASSERT_LT(FooterCount, 8u);
            Footers[FooterCount++] = type;
        }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*& value) override
        {
            ASSERT_LT(StringCount, 8u);
            if constexpr (Saving) Strings[StringCount++] = value;
            else value = Strings[StringCount++];
        }
        void ExchangeData(double& value) override { Number(value); }
        void ExchangeData(float& value) override { Number(value); }
        void ExchangeData(uint8_t& value) override { Number(value); }
        void ExchangeData(int8_t& value) override { Number(value); }
        void ExchangeData(uint16_t& value) override { Number(value); }
        void ExchangeData(int16_t& value) override { Number(value); }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t& value) override { Number(value); }
        void ExchangeData(bool& value) override { Number(value); }
        template <typename T> void Number(T& value)
        {
            ASSERT_LT(NumberCount, 8u);
            if constexpr (Saving) Numbers[NumberCount++] = static_cast<double>(value);
            else value = static_cast<T>(Numbers[NumberCount++]);
        }
        double Numbers[8]{};
        const char* Strings[8]{};
        const char* Names[8]{};
        ISerializerStream::EPropertyType Types[8]{};
        ISerializerStream::EPropertyType Footers[8]{};
        unsigned NumberCount = 0;
        unsigned StringCount = 0;
        unsigned NameCount = 0;
        unsigned TypeCount = 0;
        unsigned FooterCount = 0;
    };

    class CameraFogTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousStatus = ZEventBase::m_DefaultStatus;
            PreviousSerializationClass = RTP::GetSerializationClassContext();
            PreviousSerializationProperty = RTP::GetSerializationPropertyContext();
            for (auto& resolver : ZMessageResolver::GetResolvers())
            {
                (void)resolver;
                ++ResolverCount;
            }
            if (ResolverCount)
                ResolverIds = static_cast<SavedResolver*>(ZUniMemory::Allocate(sizeof(SavedResolver) * ResolverCount));
            unsigned resolverIndex = 0;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds[resolverIndex++] = {&resolver, resolver.m_MessageID};
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 8192, 4096, 8192);
            Root = MakeGeom<ZROOM>("fog root");
            Root->m_pGroupFirst = nullptr;
            Root->m_pGroupLast = nullptr;
            Root->m_LightList = 0;
            Root->m_NrAttachGeom = 0;
            Sample = MakeGeom<ZSTDOBJ>("fog sample");
            auto* base = Sample->BaseGeom();
            base->SetParent(Root->BaseGeom());
            base->SetPrev(nullptr);
            base->SetNext(nullptr);
            Root->m_pGroupFirst = base;
            Root->m_pGroupLast = base;
            Root->m_NrAttachGeom = 1;
        }
        void TearDown() override
        {
            EngineData().m_pRoot = nullptr;
            for (unsigned i = 0; i < EventCount; ++i)
                Events[i]->Delete();
            for (unsigned i = GeomCount; i > 0; --i)
                if (Geoms[i - 1])
                    DestroyGeom(Geoms[i - 1]);
            EngineFixture::TearDown();
            for (unsigned i = 0; i < ResolverCount; ++i)
                ResolverIds[i].Resolver->m_MessageID = ResolverIds[i].Id;
            if (ResolverIds)
                ZUniMemory::Free(ResolverIds);
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZEventBase::m_DefaultStatus = PreviousStatus;
            RTP::ZPropertyInfo context{};
            context.Name = PreviousSerializationClass;
            RTP::BeginSerializationContext(context);
            RTP::SetSerializationPropertyContext(PreviousSerializationProperty);
        }
        void DestroyGeom(ZGEOM* geom)
        {
            for (unsigned i = 0; i < GeomCount; ++i)
                if (Geoms[i] == geom)
                    Geoms[i] = nullptr;
            auto* base = geom->BaseGeom();
            if (auto* parent = base->ParentGroup())
            {
                if (base->GetPrev()) base->GetPrev()->SetNext(base->Next());
                else parent->m_pGroupFirst = base->Next();
                if (base->Next()) base->Next()->SetPrev(base->GetPrev());
                else parent->m_pGroupLast = base->GetPrev();
                --parent->m_NrAttachGeom;
            }
            base->SetParent(nullptr);
            base->SetPrev(nullptr);
            base->SetNext(nullptr);
            base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(geom);
            base->m_pExtraGeom = nullptr;
            base->~ZBaseGeom();
        }
        void ExpectFogValue(const char* name, float expected)
        {
            auto* scene = EngineData().GetSceneCom();
            auto* entry = scene->GetpVal(name, 0);
            ASSERT_NE(entry, nullptr);
            ASSERT_NE(entry->lType, nullptr);
            EXPECT_EQ(entry->lType->eComType, CCOM_TYPE_FLOAT);
            ASSERT_EQ(entry->lDataLen, sizeof(float));
            float raw = 0;
            std::memcpy(&raw, reinterpret_cast<const char*>(entry + 1) + entry->lNameLen, sizeof(raw));
            EXPECT_FLOAT_EQ(raw, expected);
            float converted = 0;
            scene->GetVal(name, &converted);
            EXPECT_FLOAT_EQ(converted, expected);
        }
        template <typename T> T* MakeGeom(const char* name)
        {
            if (GeomCount == 8)
                throw std::runtime_error("CameraFog geometry fixture capacity exceeded");
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms[GeomCount++] = geom;
            return geom;
        }
        CCameraFog* CreateFog(const char* alias = "CameraFog")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events[EventCount++] = event;
            return dynamic_cast<CCameraFog*>(event);
        }
        static RTP::ZDataProperty<ZGEOMREF>* SampleProperty()
        {
            return reinterpret_cast<RTP::ZDataProperty<ZGEOMREF>*>(CCameraFog::Info.First);
        }
        ZROOM* Root = nullptr;
        ZSTDOBJ* Sample = nullptr;

    private:
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        SavedResolver* ResolverIds = nullptr;
        unsigned ResolverCount = 0;
        ZBaseConRout* Events[8]{};
        ZGEOM* Geoms[8]{};
        unsigned EventCount = 0;
        unsigned GeomCount = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        uint32_t PreviousDirectRef = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousLock = false;
        ZEventBase::EStatus PreviousStatus{};
        const char* PreviousSerializationClass = nullptr;
        const char* PreviousSerializationProperty = nullptr;
    };

    TEST_F(CameraFogTest, BothRealFactoryAliasesPreserveNativeRegistration)
    {
        const char* aliases[]{"CameraFog", "ZPICOBJ_CameraFog"};
        const ZROUTCLASSINFO* registration = nullptr;
        for (const char* alias : aliases)
        {
            auto* fog = CreateFog(alias);
            ASSERT_NE(fog, nullptr);
            EXPECT_EQ(fog->m_lEventAllocSize, 0x34u / 4);
            EXPECT_EQ(fog->m_lRoutCases, 16u);
            EXPECT_EQ(fog->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_STREQ(fog->EventName(), "CameraFog");
            EXPECT_EQ(ZEventBase::RefToPtr(fog->GetRef()), fog);
            const auto* info = fog->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZPICOBJ_CameraFog");
            EXPECT_STREQ(info->m_szGeomName, "ZPICOBJ");
            EXPECT_STREQ(info->RoutName(), "CameraFog");
            EXPECT_EQ(info->m_lSize, 0x34u);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_EQ(info->RoutCases(), 16u);
            if (registration)
            {
                EXPECT_STREQ(info->ClassInfoName(), registration->ClassInfoName());
                EXPECT_STREQ(info->m_szGeomName, registration->m_szGeomName);
                EXPECT_STREQ(info->RoutName(), registration->RoutName());
                EXPECT_EQ(info->m_lSize, registration->m_lSize);
                EXPECT_EQ(info->m_lPrio, registration->m_lPrio);
                EXPECT_EQ(info->RoutCases(), registration->RoutCases());
            }
            registration = info;
            fog->m_rSamplePosition = 0xF1234567u;
            fog->Init();
            fog->Init2();
            fog->PostInit();
            fog->PostInit2();
            EXPECT_EQ(fog->m_rSamplePosition, 0xF1234567u);
        }
    }

    TEST_F(CameraFogTest, MetadataHasOneAnonymousLevelReferenceAtNativeOffset)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        EXPECT_EQ(&fog->GetProperties(), &CCameraFog::Info);
        EXPECT_EQ(CCameraFog::Info.Name, nullptr);
        EXPECT_EQ(CCameraFog::Info.Super, &ZEventBase::Info);
        auto* property = SampleProperty();
        ASSERT_NE(property, nullptr);
        EXPECT_EQ(property->m_Node.m_Name, nullptr);
        EXPECT_EQ(property->m_Node.m_Filter, 1u);
        EXPECT_EQ(property->m_Node.m_Next, nullptr);
        EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
        EXPECT_EQ(property->m_Offset, reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(CCameraFog, m_rSamplePosition)));
        auto* serializable = reinterpret_cast<unsigned char*>(static_cast<ZSerializableBase*>(fog));
        auto* field = reinterpret_cast<unsigned char*>(&fog->m_rSamplePosition);
        EXPECT_EQ(field - reinterpret_cast<unsigned char*>(fog), 0x30);
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(property->m_Offset), field);
    }

    TEST_F(CameraFogTest, VirtualLevelLoadResolvesTheActualGeometryByName)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        EngineData().m_pRoot = Root;
        FogStream<false> input(ISerializerStream::CONTENT_LevelFile);
        input.Strings[0] = "fog sample";
        static_cast<ZSerializable*>(fog)->LoadObject(input);
        EngineData().m_pRoot = nullptr;
        EXPECT_EQ(fog->m_rSamplePosition, Sample->GetRef());
        EXPECT_EQ(input.StringCount, 1u);
        EXPECT_EQ(input.NumberCount, 0u);
        ASSERT_EQ(input.NameCount, 1u);
        EXPECT_EQ(input.Names[0], nullptr);
        ASSERT_EQ(input.TypeCount, 1u);
        ASSERT_EQ(input.FooterCount, 1u);
        EXPECT_EQ(input.Types[0], ISerializerStream::PT_String);
        EXPECT_EQ(input.Footers[0], input.Types[0]);
    }

    TEST_F(CameraFogTest, EmptyAndMissingLevelReferencesClearPreviousValue)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        EngineData().m_pRoot = Root;
        const char* names[]{"", "missing fog sample"};
        for (const char* name : names)
        {
            fog->m_rSamplePosition = Sample->GetRef();
            FogStream<false> input(ISerializerStream::CONTENT_LevelFile);
            input.Strings[0] = name;
            fog->LoadObject(input);
            EXPECT_EQ(fog->m_rSamplePosition, 0u);
            EXPECT_EQ(input.StringCount, 1u);
        }
        EngineData().m_pRoot = nullptr;
    }

    TEST_F(CameraFogTest, OwnReferenceWireCallbacksReadAndWriteExactUnsignedRef)
    {
        auto* source = CreateFog();
        auto* target = CreateFog();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_rSamplePosition = 0xF1234567u;
        target->m_rSamplePosition = 0;
        auto* property = SampleProperty();
        FogStream<true> output(ISerializerStream::CONTENT_SavedGame);
        property->m_VirtualTable->Save(property, output, *source);
        ASSERT_EQ(output.NumberCount, 1u);
        EXPECT_EQ(output.Numbers[0], static_cast<double>(0xF1234567u));
        EXPECT_EQ(output.StringCount, 0u);
        ASSERT_EQ(output.NameCount, 1u);
        EXPECT_EQ(output.Names[0], nullptr);
        ASSERT_EQ(output.TypeCount, 1u);
        ASSERT_EQ(output.FooterCount, 1u);
        EXPECT_EQ(output.Types[0], ISerializerStream::PT_UInt32);
        EXPECT_EQ(output.Footers[0], output.Types[0]);
        FogStream<false> input(ISerializerStream::CONTENT_SavedGame);
        input.Numbers[0] = output.Numbers[0];
        property->m_VirtualTable->Load(property, input, *target);
        EXPECT_EQ(input.NumberCount, 1u);
        ASSERT_EQ(input.TypeCount, 1u);
        EXPECT_EQ(input.Types[0], ISerializerStream::PT_UInt32);
        EXPECT_EQ(target->m_rSamplePosition, source->m_rSamplePosition);
    }

    TEST_F(CameraFogTest, SavedGameTraversalRoundTripsAllBaseFieldsAndExcludesOwnRef)
    {
        auto* source = CreateFog();
        auto* target = CreateFog("ZPICOBJ_CameraFog");
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_rSamplePosition = 0xF1234567u;
        target->m_rSamplePosition = Sample->GetRef();
        source->m_TimerInterval = 0.75f;
        source->m_fTimePassed.secs = -1234;
        source->m_lRoutCases = 0x110;
        source->m_ClassCall = 0x81;
        FogStream<true> output(ISerializerStream::CONTENT_SavedGame);
        static_cast<ZSerializable*>(source)->SaveObject(output);
        ASSERT_EQ(output.NumberCount, 4u);
        ASSERT_EQ(output.NameCount, 4u);
        ASSERT_EQ(output.TypeCount, 4u);
        ASSERT_EQ(output.FooterCount, 4u);
        EXPECT_EQ(output.StringCount, 0u);
        const char* names[]{"m_TimeInterval", "m_fTimePassed", "m_lRoutCases", "m_ClassCall"};
        const ISerializerStream::EPropertyType types[]{ISerializerStream::PT_Float32,
            ISerializerStream::PT_Int32, ISerializerStream::PT_UInt32, ISerializerStream::PT_UInt8};
        FogStream<false> input(ISerializerStream::CONTENT_SavedGame);
        for (unsigned i = 0; i < 4; ++i)
        {
            EXPECT_STREQ(output.Names[i], names[i]);
            EXPECT_EQ(output.Types[i], types[i]);
            EXPECT_EQ(output.Footers[i], types[i]);
            input.Numbers[i] = output.Numbers[i];
        }
        static_cast<ZSerializable*>(target)->LoadObject(input);
        EXPECT_EQ(input.NumberCount, 4u);
        EXPECT_FLOAT_EQ(target->m_TimerInterval, 0.75f);
        EXPECT_EQ(target->m_fTimePassed.secs, -1234);
        EXPECT_EQ(target->m_lRoutCases, 0x110u);
        EXPECT_EQ(target->m_ClassCall, 0x81);
        EXPECT_EQ(target->m_rSamplePosition, Sample->GetRef());
        source->m_ClassCall = 0;
        target->m_ClassCall = 0;
    }

    TEST_F(CameraFogTest, SimpleRepackLeavesAllFieldsAndEmitsNoWireProperties)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        fog->m_rSamplePosition = 0xF1234567u;
        fog->m_TimerInterval = 0.625f;
        fog->m_fTimePassed.secs = 1234;
        FogStream<true> output(ISerializerStream::CONTENT_SimpleRepack);
        FogStream<false> input(ISerializerStream::CONTENT_SimpleRepack);
        fog->SaveObject(output);
        fog->LoadObject(input);
        EXPECT_EQ(output.NameCount, 0u);
        EXPECT_EQ(input.NameCount, 0u);
        EXPECT_EQ(fog->m_rSamplePosition, 0xF1234567u);
        EXPECT_FLOAT_EQ(fog->m_TimerInterval, 0.625f);
        EXPECT_EQ(fog->m_fTimePassed.secs, 1234);
    }

    TEST_F(CameraFogTest, NullReferenceDoesNotRequireHostOrModifySceneCom)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        auto* scene = EngineData().GetSceneCom();
        fog->m_rSamplePosition = 0;
        ASSERT_EQ(fog->m_pBaseGeom, nullptr);
        ASSERT_EQ(ZGEOM::RefToPtr(0), nullptr);
        scene->SetVal("CameraFogBegin", 0.25f, CCOM_TYPE_FLOAT);
        scene->SetVal("CameraFogFull", 0.75f, CCOM_TYPE_FLOAT);
        fog->FrameUpdate();
        EXPECT_EQ(fog->DoEvent(0x10, 0, nullptr), 0);
        float begin = 0;
        float full = 0;
        scene->GetVal("CameraFogBegin", &begin);
        scene->GetVal("CameraFogFull", &full);
        EXPECT_FLOAT_EQ(begin, 0.25f);
        EXPECT_FLOAT_EQ(full, 0.75f);
        EXPECT_EQ(fog->m_lRoutCases, 16u);
        scene->RemoveVal("CameraFogBegin", 0);
        scene->RemoveVal("CameraFogFull", 0);
        fog->FrameUpdate();
        EXPECT_FALSE(scene->Exists("CameraFogBegin", 0));
        EXPECT_FALSE(scene->Exists("CameraFogFull", 0));
    }

    TEST_F(CameraFogTest, FrameUpdateCallsReadGlobalPixelWithRootOriginAndNullAuxiliary)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        auto* picture = MakeGeom<FogPicture>("fog picture");
        picture->AttachEvent(*fog);
        fog->m_rSamplePosition = Sample->GetRef();
        picture->Color = 0xA5E03C11u;
        Sample->BaseGeom()->m_vPos = ZVector3(2, 3, 5);
        Sample->BaseGeom()->m_vCen = ZVector3(1000, 2000, 3000);
        auto* root = Root->BaseGeom();
        root->m_vPos = ZVector3(10, 20, 30);
        for (float& component : root->m_mMat.data) component = 0;
        root->m_mMat.data[2] = 1;
        root->m_mMat.data[3] = -1;
        root->m_mMat.data[7] = 1; // (x,y,z) -> (-y,x,z), independent expected point below.

        fog->FrameUpdate();
        EXPECT_EQ(picture->Samples, 1u);
        EXPECT_EQ(picture->DirectPixelCalls, 0u);
        EXPECT_TRUE(picture->AuxiliaryWasNull);
        EXPECT_FLOAT_EQ(picture->Position.x, 7.0f);
        EXPECT_FLOAT_EQ(picture->Position.y, 22.0f);
        EXPECT_FLOAT_EQ(picture->Position.z, 35.0f);
        ExpectFogValue("CameraFogBegin", 224.0f / 255.0f);
        ExpectFogValue("CameraFogFull", 17.0f / 255.0f);

        Sample->BaseGeom()->m_vPos = ZVector3(-4, 6, 8);
        root->m_vPos = ZVector3(-10, 40, 2);
        EXPECT_EQ(fog->DoEvent(0x10, 0, nullptr), 0);
        EXPECT_EQ(picture->Samples, 2u);
        EXPECT_EQ(picture->DirectPixelCalls, 0u);
        EXPECT_TRUE(picture->AuxiliaryWasNull);
        EXPECT_FLOAT_EQ(picture->Position.x, -16.0f);
        EXPECT_FLOAT_EQ(picture->Position.y, 36.0f);
        EXPECT_FLOAT_EQ(picture->Position.z, 10.0f);
        EXPECT_EQ(fog->m_lRoutCases, 16u);
    }

    TEST_F(CameraFogTest, FrameUpdateIgnoresAlphaAndGreenAndDoesNotSortRedAndBlue)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        auto* picture = MakeGeom<FogPicture>("fog color picture");
        picture->AttachEvent(*fog);
        fog->m_rSamplePosition = Sample->GetRef();
        const uint32_t colors[]{0x002000D0u, 0xFF20FFD0u, 0xA5E03C11u, 0x00E0FF11u};
        for (unsigned i = 0; i < 4; ++i)
        {
            picture->Color = colors[i];
            fog->FrameUpdate();
            EXPECT_EQ(picture->Samples, i + 1);
            EXPECT_EQ(picture->DirectPixelCalls, 0u);
            EXPECT_TRUE(picture->AuxiliaryWasNull);
            ExpectFogValue("CameraFogBegin", (i < 2 ? 32.0f : 224.0f) / 255.0f);
            ExpectFogValue("CameraFogFull", (i < 2 ? 208.0f : 17.0f) / 255.0f);
        }
    }

    TEST_F(CameraFogTest, FrameUpdateNormalizesChannelExtremesIndependently)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        auto* picture = MakeGeom<FogPicture>("fog extreme picture");
        picture->AttachEvent(*fog);
        fog->m_rSamplePosition = Sample->GetRef();
        struct Channels { uint32_t Red; uint32_t Blue; };
        const Channels channels[]{{0, 255}, {255, 0}, {0, 0}, {255, 255},
            {1, 254}, {254, 1}, {127, 128}, {128, 127}};
        unsigned calls = 0;
        for (const auto& channel : channels)
        {
            picture->Color = 0xFF00FF00u | (channel.Red << 16) | channel.Blue;
            fog->FrameUpdate();
            EXPECT_EQ(picture->Samples, ++calls);
            EXPECT_EQ(picture->DirectPixelCalls, 0u);
            EXPECT_TRUE(picture->AuxiliaryWasNull);
            ExpectFogValue("CameraFogBegin", static_cast<float>(channel.Red) / 255.0f);
            ExpectFogValue("CameraFogFull", static_cast<float>(channel.Blue) / 255.0f);
        }
    }

    TEST_F(CameraFogTest, FrameUpdateOverwritesScalarsAndStringsWithFloatTypedValues)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        auto* picture = MakeGeom<FogPicture>("fog COM picture");
        picture->AttachEvent(*fog);
        fog->m_rSamplePosition = Sample->GetRef();
        auto* scene = EngineData().GetSceneCom();
        scene->SetVal("CameraFogBegin", 12345, CCOM_TYPE_INT32);
        scene->SetVal("CameraFogFull", "old full fog string", CCOM_TYPE_STRING);
        scene->SetVal("UnrelatedFogSentinel", 9876, CCOM_TYPE_INT32);
        picture->Color = 0x8040AAE0u;
        fog->FrameUpdate();
        ExpectFogValue("CameraFogBegin", 64.0f / 255.0f);
        ExpectFogValue("CameraFogFull", 224.0f / 255.0f);

        scene->SetVal("CameraFogBegin", "old begin fog string", CCOM_TYPE_STRING);
        scene->SetVal("CameraFogFull", -11.5f, CCOM_TYPE_FLOAT);
        picture->Color = 0xFFA50023u;
        fog->FrameUpdate();
        ExpectFogValue("CameraFogBegin", 165.0f / 255.0f);
        ExpectFogValue("CameraFogFull", 35.0f / 255.0f);
        EXPECT_EQ(picture->Samples, 2u);
        EXPECT_EQ(picture->DirectPixelCalls, 0u);
        int sentinel = 0;
        scene->GetVal("UnrelatedFogSentinel", &sentinel);
        EXPECT_EQ(sentinel, 9876);
    }

    TEST_F(CameraFogTest, MissingHostAssertsOnlyAfterReferenceResolves)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        ASSERT_EQ(fog->m_pBaseGeom, nullptr);
        auto* scene = EngineData().GetSceneCom();
        scene->SetVal("CameraFogBegin", 0.25f, CCOM_TYPE_FLOAT);
        scene->SetVal("CameraFogFull", 0.75f, CCOM_TYPE_FLOAT);
        fog->m_rSamplePosition = 0;
        EXPECT_NO_THROW(fog->FrameUpdate());
        fog->m_rSamplePosition = Sample->GetRef();
        EXPECT_THROW(fog->FrameUpdate(), std::runtime_error);
        ExpectFogValue("CameraFogBegin", 0.25f);
        ExpectFogValue("CameraFogFull", 0.75f);
        EXPECT_EQ(fog->m_pBaseGeom, nullptr);
    }

    TEST_F(CameraFogTest, RealStaleNonzeroReferenceDoesNotSampleAssertOrMutateSceneCom)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        auto* picture = MakeGeom<FogPicture>("fog stale picture");
        auto* transient = MakeGeom<ZSTDOBJ>("fog transient sample");
        const ZREF stale = transient->GetRef();
        ASSERT_NE(stale, 0u);
        ASSERT_EQ(ZGEOM::RefToPtr(stale), transient);
        DestroyGeom(transient);
        ASSERT_EQ(ZGEOM::RefToPtr(stale), nullptr);
        fog->m_rSamplePosition = stale;
        auto* scene = EngineData().GetSceneCom();
        scene->SetVal("CameraFogBegin", 0.25f, CCOM_TYPE_FLOAT);
        scene->SetVal("CameraFogFull", 0.75f, CCOM_TYPE_FLOAT);
        EXPECT_NO_THROW(fog->FrameUpdate()); // Null host is intentionally not asserted.
        picture->AttachEvent(*fog);
        EXPECT_NO_THROW(fog->FrameUpdate());
        EXPECT_EQ(picture->Samples, 0u);
        EXPECT_EQ(picture->DirectPixelCalls, 0u);
        ExpectFogValue("CameraFogBegin", 0.25f);
        ExpectFogValue("CameraFogFull", 0.75f);
        scene->RemoveVal("CameraFogBegin", 0);
        scene->RemoveVal("CameraFogFull", 0);
        fog->FrameUpdate();
        EXPECT_FALSE(scene->Exists("CameraFogBegin", 0));
        EXPECT_FALSE(scene->Exists("CameraFogFull", 0));
        EXPECT_EQ(picture->Samples, 0u);
        EXPECT_EQ(picture->DirectPixelCalls, 0u);
        EXPECT_EQ(fog->m_rSamplePosition, stale);
        EXPECT_EQ(fog->m_lRoutCases, 16u);
    }

    TEST_F(CameraFogTest, IndependentPackedLevel13And12LoadBothEndiansWithoutConsumingSentinel)
    {
        const char* aliases[]{"CameraFog", "ZPICOBJ_CameraFog"};
        const uint32_t types[]{13, 12};
        const bool endians[]{false, true};
        for (const char* alias : aliases)
        {
            auto* fog = CreateFog(alias);
            ASSERT_NE(fog, nullptr);
            for (uint32_t type : types)
            for (bool bigEndian : endians)
            for (uint32_t token = 0; token < 3; ++token)
            {
                fog->m_rSamplePosition = 0xF1234567u;
                fog->m_TimerInterval = 0.375f;
                EngineData().m_pRoot = Root;
                const auto wire = FogLevelWire(type, bigEndian, token);
                FogPackedInput bytes(wire);
                ZPackedInput input(&bytes);
                static_cast<ZSerializable*>(fog)->LoadObject(input);
                EngineData().m_pRoot = nullptr;
                EXPECT_EQ(fog->m_rSamplePosition, token == 1 ? Sample->GetRef() : 0u);
                EXPECT_FLOAT_EQ(fog->m_TimerInterval, 0.375f);
                EXPECT_EQ(fog->m_lRoutCases, 16u);
                EXPECT_EQ(fog->m_Status, ZEventBase::STATUS_New);
                ExpectFogSentinel(input, bytes);
            }
        }
    }

    TEST_F(CameraFogTest, PackedSavedGameReaderAndWriterMatchIndependentBytesInBothEndians)
    {
        auto* source = CreateFog();
        auto* target = CreateFog("ZPICOBJ_CameraFog");
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        const uint32_t types[]{1, 0};
        const bool endians[]{false, true};
        for (uint32_t type : types)
        for (bool bigEndian : endians)
        {
            const auto expected = FogSavedGameWire(type, bigEndian);
            source->m_rSamplePosition = 0xF1234567u;
            source->m_TimerInterval = 0.75f;
            source->m_fTimePassed.secs = -123456;
            source->m_lRoutCases = 0x12345678;
            source->m_ClassCall = 0xA5;
            FogPackedBytes actual;
            {
                ZPackedOutput output(actual, nullptr, static_cast<ISerializerStream::EType>(type),
                    ISerializerStream::CONTENT_SavedGame, bigEndian);
                static_cast<ZSerializable*>(source)->SaveObject(output);
                uint32_t sentinel = FogWireSentinel;
                output.Exchange(ZToken::Void, sentinel);
                output.End();
            }
            source->m_ClassCall = 0;
            ASSERT_EQ(actual.Size, expected.Size);
            EXPECT_EQ(std::memcmp(actual.Data, expected.Data, expected.Size), 0);

            target->m_rSamplePosition = Sample->GetRef();
            target->m_TimerInterval = 0;
            target->m_fTimePassed.secs = 0;
            target->m_lRoutCases = 0;
            FogPackedInput bytes(expected); // Not the output above: independent reader oracle.
            ZPackedInput input(&bytes);
            static_cast<ZSerializable*>(target)->LoadObject(input);
            EXPECT_FLOAT_EQ(target->m_TimerInterval, 0.75f);
            EXPECT_EQ(target->m_fTimePassed.secs, -123456);
            EXPECT_EQ(target->m_lRoutCases, 0x12345678u);
            EXPECT_EQ(target->m_ClassCall, 0xA5);
            target->m_ClassCall = 0;
            EXPECT_EQ(target->m_rSamplePosition, Sample->GetRef());
            ExpectFogSentinel(input, bytes);
        }
    }

    TEST_F(CameraFogTest, PackedOwnReferenceCallbacksMatchIndependentUnsignedWireBytes)
    {
        auto* source = CreateFog();
        auto* target = CreateFog();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_rSamplePosition = 0xF1234567u;
        auto* property = SampleProperty();
        ASSERT_NE(property, nullptr);
        const uint32_t types[]{1, 0};
        const bool endians[]{false, true};
        for (uint32_t type : types)
        for (bool bigEndian : endians)
        {
            FogPackedBytes expected;
            expected.Header(type, 1, bigEndian);
            expected.Word(0, bigEndian);
            if (type & 1u) expected.Byte(0x09);
            expected.Word(0xF1234567u, bigEndian);
            expected.BodyEnd = expected.Size;
            if (type & 1u) expected.Byte(0x09);
            expected.Word(FogWireSentinel, bigEndian);
            if (type & 1u) expected.Byte(0x7F);
            FogPackedBytes actual;
            {
                ZPackedOutput output(actual, nullptr, static_cast<ISerializerStream::EType>(type),
                    ISerializerStream::CONTENT_SavedGame, bigEndian);
                property->m_VirtualTable->Save(property, output, *source);
                uint32_t sentinel = FogWireSentinel;
                output.Exchange(ZToken::Void, sentinel);
                output.End();
            }
            ASSERT_EQ(actual.Size, expected.Size);
            EXPECT_EQ(std::memcmp(actual.Data, expected.Data, expected.Size), 0);
            target->m_rSamplePosition = 0;
            FogPackedInput bytes(expected);
            ZPackedInput input(&bytes);
            property->m_VirtualTable->Load(property, input, *target);
            EXPECT_EQ(target->m_rSamplePosition, 0xF1234567u);
            ExpectFogSentinel(input, bytes);
        }
    }

    TEST_F(CameraFogTest, PackedLevelSavePreservesNativeReferenceExchangerAssertion)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        fog->m_rSamplePosition = Sample->GetRef();
        const uint32_t types[]{13, 12};
        const bool endians[]{false, true};
        for (uint32_t type : types)
        for (bool bigEndian : endians)
        {
            FogPackedBytes bytes;
            ZPackedOutput output(bytes, nullptr, static_cast<ISerializerStream::EType>(type),
                ISerializerStream::CONTENT_LevelFile, bigEndian);
            EXPECT_THROW(static_cast<ZSerializable*>(fog)->SaveObject(output), std::runtime_error);
            output.End();
            EXPECT_EQ(fog->m_rSamplePosition, Sample->GetRef());
        }
    }

    TEST_F(CameraFogTest, PackedSimpleRepackReaderAndWriterLeaveTheSentinelAndEventUntouched)
    {
        auto* fog = CreateFog();
        ASSERT_NE(fog, nullptr);
        fog->m_rSamplePosition = Sample->GetRef();
        fog->m_TimerInterval = 0.625f;
        fog->m_fTimePassed.secs = -777;
        const uint32_t types[]{1, 0};
        const bool endians[]{false, true};
        for (uint32_t type : types)
        for (bool bigEndian : endians)
        {
            FogPackedBytes expected;
            expected.Header(type, 2, bigEndian);
            expected.Word(0, bigEndian);
            expected.BodyEnd = expected.Size;
            if (type & 1u) expected.Byte(0x09);
            expected.Word(FogWireSentinel, bigEndian);
            if (type & 1u) expected.Byte(0x7F);
            FogPackedBytes actual;
            {
                ZPackedOutput output(actual, nullptr, static_cast<ISerializerStream::EType>(type),
                    ISerializerStream::CONTENT_SimpleRepack, bigEndian);
                fog->SaveObject(output);
                uint32_t sentinel = FogWireSentinel;
                output.Exchange(ZToken::Void, sentinel);
                output.End();
            }
            ASSERT_EQ(actual.Size, expected.Size);
            EXPECT_EQ(std::memcmp(actual.Data, expected.Data, expected.Size), 0);
            FogPackedInput bytes(expected);
            ZPackedInput input(&bytes);
            fog->LoadObject(input);
            ExpectFogSentinel(input, bytes);
            EXPECT_EQ(fog->m_rSamplePosition, Sample->GetRef());
            EXPECT_FLOAT_EQ(fog->m_TimerInterval, 0.625f);
            EXPECT_EQ(fog->m_fTimePassed.secs, -777);
            EXPECT_EQ(fog->m_lRoutCases, 16u);
        }
    }
}
