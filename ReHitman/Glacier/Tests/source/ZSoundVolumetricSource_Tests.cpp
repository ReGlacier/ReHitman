#include <Glacier/Audio/ZSoundVolumetricSource.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

namespace
{
    using namespace Glacier;
    using Source = ZSoundVolumetricSource;

    // Transport only: LoadObject still traverses the production property chain.
    class VolumetricInput final : public IInputSerializerStream
    {
    public:
        VolumetricInput() { m_Type = TYPE_TagsAndDictionary; m_Content = CONTENT_LevelFile; }
        ~VolumetricInput() override { End(); }
        bool Visit(ISerializerVisitor*) override { return true; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); ++Tokens; return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType type) override { Headers.push_back(type); }
        void ExchangeFooter(EPropertyType type) override { Footers.push_back(type); }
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
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(float& value) override { Read(value); }
        void ExchangeData(bool& value) override { Read(value); }
        template <typename T> void Read(T& value)
        {
            ASSERT_LT(Cursor, Values.size());
            value = static_cast<T>(Values[Cursor++]);
        }
        std::vector<float> Values{12.5f, 23.5f, 34.5f, 1, 6, 0.5f, 2, 3, 4, 80, 1};
        std::vector<EPropertyType> Headers, Footers;
        size_t Cursor = 0, Tokens = 0;
    };

    class ZSoundVolumetricSourceTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().m_pSoundDll = nullptr;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 16384, 4096, 8192);
            Root = MakeGeom<ZGROUP>("volumetric root");
            ASSERT_NE(Root, nullptr);
            Root->m_pGroupFirst = Root->m_pGroupLast = nullptr;
            Root->m_NrAttachGeom = 0;
            Host = MakeGeom<ZSNDOBJ>("volumetric host");
            ASSERT_NE(Host, nullptr);
            Host->BaseGeom()->SetParent(Root->BaseGeom());
            Event = dynamic_cast<Source*>(ZBaseConRout::GetFactory().Create("SoundVolumetricSource"));
            ASSERT_NE(Event, nullptr);
            Host->AttachEvent(*Event);
        }
        void TearDown() override
        {
            if (Event) Event->Delete();
            if (Host) { Host->BaseGeom()->SetParent(nullptr); Host->Delete(); }
            if (Root) Root->Delete();
            EngineFixture::TearDown();
            for (const auto& saved : ResolverIds) saved.first->m_MessageID = saved.second;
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
        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = EngineData().m_pGeomBuffer->AllocGeom(name, T::m_TypeId, nullptr);
            if (!base) return nullptr;
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            return static_cast<T*>(base->GetGeom());
        }
        Source* Event = nullptr;
        ZGROUP* Root = nullptr;
        ZSNDOBJ* Host = nullptr;

    private:
        ZGeomBuffer* PreviousBuffer = ZGeomBuffer::m_Instance;
        ZEventBuffer* PreviousEvents = ZEventBuffer::m_Instance;
        ZGeomEventListBuffers* PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
        uint32_t PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
        decltype(g_pGeomName) PreviousName = g_pGeomName;
        decltype(g_pBaseGeom) PreviousBase = g_pBaseGeom;
        decltype(ZEventBase::m_DirectRef) PreviousDirectRef = ZEventBase::m_DirectRef;
        bool PreviousLock = ZEventBase::m_LockCreation;
        decltype(ZEventBase::m_DefaultStatus) PreviousStatus = ZEventBase::m_DefaultStatus;
        const char* PreviousClass = RTP::GetSerializationClassContext();
        const char* PreviousProperty = RTP::GetSerializationPropertyContext();
        std::vector<std::pair<ZMessageResolver*, uint32_t>> ResolverIds;
    };

    class VolumetricAudioEvents
    {
    public:
        VolumetricAudioEvents()
            : FrameReady(g_hFrameReady), EngineReady(g_hSoundEngineReady), Processed(g_hCmdFrameProcessed)
        {
            // Wintel destruction closes these globals even without a synthesizer.
            g_hFrameReady = g_hSoundEngineReady = g_hCmdFrameProcessed = nullptr;
        }
        ~VolumetricAudioEvents()
        {
            if (g_hFrameReady) CloseHandle(g_hFrameReady);
            if (g_hSoundEngineReady) CloseHandle(g_hSoundEngineReady);
            if (g_hCmdFrameProcessed) CloseHandle(g_hCmdFrameProcessed);
            g_hFrameReady = FrameReady;
            g_hSoundEngineReady = EngineReady;
            g_hCmdFrameProcessed = Processed;
        }
    private:
        HANDLE FrameReady, EngineReady, Processed;
    };

    class VolumetricSoundDll final : public ZDllSoundWintel
    {
    public:
        ZSoundObject* SRefToPtr(ZREF reference) override { return reference == 1 ? &Sound : nullptr; }
        ZGEOM* GetPlayerListener() override { return Listener; }
        ZGEOM* GetCameraListener() override { return Listener; }
        bool IsListenerFreeCam(ZGEOM*) override { return false; }
        ZSoundObject Sound;
        ZGEOM* Listener = nullptr;
    };

    class ZSoundVolumetricRuntimeTest : public ZSoundVolumetricSourceTest
    {
    protected:
        void SetUp() override
        {
            ZSoundVolumetricSourceTest::SetUp();
            if (HasFatalFailure()) return;
            Listener = MakeGeom<ZSTDOBJ>("volumetric listener");
            ASSERT_NE(Listener, nullptr);
            Listener->BaseGeom()->SetParent(Root->BaseGeom());
            Dll = ZUniMemory::New<VolumetricSoundDll>();
            Dll->Sound.Initalize();
            Dll->Listener = Listener;
            SysInterface().m_pSoundDll = Dll;
            Host->m_rZSoundRef = 1;
            Event->m_vHalfSize = {10, 20, 30};
            Event->m_bInsideEnabled = true;
            Event->m_fInsideAttenuationDb = 0;
            Event->m_fFadeDuration = 0.1f;
            Event->m_fReferenceDistance = 1;
            Event->m_fDistanceFactor = 1;
            Event->m_fPanFactor = 1;
            Event->m_fMaxDistance = 1;
        }
        void TearDown() override
        {
            SysInterface().m_pSoundDll = nullptr;
            if (Host) Host->m_rZSoundRef = 0;
            ZUniMemory::Delete(Dll);
            if (Listener) { Listener->BaseGeom()->SetParent(nullptr); Listener->Delete(); }
            ZSoundVolumetricSourceTest::TearDown();
        }
        VolumetricAudioEvents AudioEvents;
        VolumetricSoundDll* Dll = nullptr;
        ZSTDOBJ* Listener = nullptr;
    };

    TEST_F(ZSoundVolumetricSourceTest, FactoryAliasesMatchMetadata)
    {
        for (const char* alias : {"SoundVolumetricSource", "ZSNDOBJ_SoundVolumetricSource"})
        {
            const auto* info = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZSNDOBJ_SoundVolumetricSource");
            EXPECT_STREQ(info->RoutName(), "SoundVolumetricSource");
            EXPECT_STREQ(info->m_szGeomName, "ZSNDOBJ");
            EXPECT_EQ(info->Size(), 0xD0u);
            EXPECT_EQ(info->RoutCases(), 16u);
            EXPECT_EQ(info->m_lPrio, 0);
            auto* instance = ZBaseConRout::GetFactory().Create(alias);
            ASSERT_NE(instance, nullptr);
            EXPECT_NE(dynamic_cast<Source*>(instance), nullptr);
            EXPECT_EQ(instance->GetRoutClassInfo(), info);
            instance->Delete();
        }
        EXPECT_EQ(sizeof(Source), 0xD0u);
        EXPECT_EQ(Event->m_lRoutCases, 16u);
    }

    TEST_F(ZSoundVolumetricSourceTest, SchemaHasElevenAnonymousPropertiesInOrder)
    {
        const auto& info = Event->GetProperties();
        EXPECT_EQ(&info, &Source::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        using Virtual = RTP::ZVirtualProperty<float>;
        const Virtual::GetPMF getters[]{&Source::GetScaleX, &Source::GetScaleY, &Source::GetScaleZ};
        const Virtual::SetPMF setters[]{&Source::SetScaleX, &Source::SetScaleY, &Source::SetScaleZ};
        const auto* node = info.First;
        const auto* serializable = reinterpret_cast<const unsigned char*>(static_cast<ZSerializableBase*>(Event));
        for (int i = 0; i < 11; ++i)
        {
            SCOPED_TRACE(i);
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 3u);
            if (i < 3)
            {
                const auto* property = reinterpret_cast<const Virtual*>(node);
                EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_float);
                EXPECT_EQ(property->m_Get.__pfn, getters[i].__pfn);
                EXPECT_EQ(property->m_Get.__delta, getters[i].__delta);
                EXPECT_EQ(property->m_Set.__pfn, setters[i].__pfn);
                EXPECT_EQ(property->m_Set.__delta, setters[i].__delta);
            }
            else
            {
                const auto* property = reinterpret_cast<const RTP::ZDataProperty<float>*>(node);
                const void* expected = (i == 3 || i == 10)
                    ? static_cast<const void*>(&RTP::VirtualTables::Data_bool)
                    : static_cast<const void*>(&RTP::VirtualTables::Data_float);
                EXPECT_EQ(static_cast<const void*>(property->m_VirtualTable), expected);
                EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(property->m_Offset),
                    reinterpret_cast<const unsigned char*>(Event) + 0xA4 + 4 * i);
            }
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(ZSoundVolumetricSourceTest, LevelLoadConsumesScalesThroughVirtualSetters)
    {
        VolumetricInput input;
        Event->m_TimerInterval = 0.75f;
        static_cast<ZSerializable*>(Event)->LoadObject(input);
        EXPECT_EQ(input.Cursor, 11u);
        EXPECT_EQ(input.Tokens, 11u);
        EXPECT_EQ(input.Headers, (std::vector<ISerializerStream::EPropertyType>{
            ISerializerStream::PT_Float32, ISerializerStream::PT_Float32, ISerializerStream::PT_Float32,
            ISerializerStream::PT_Bool, ISerializerStream::PT_Float32, ISerializerStream::PT_Float32,
            ISerializerStream::PT_Float32, ISerializerStream::PT_Float32, ISerializerStream::PT_Float32,
            ISerializerStream::PT_Float32, ISerializerStream::PT_Bool}));
        EXPECT_EQ(input.Footers, input.Headers);
        float scale = 0;
        Event->GetScaleX(scale); EXPECT_FLOAT_EQ(scale, 12.5f);
        Event->GetScaleY(scale); EXPECT_FLOAT_EQ(scale, 23.5f);
        Event->GetScaleZ(scale); EXPECT_FLOAT_EQ(scale, 34.5f);
        EXPECT_TRUE(Event->m_bInsideEnabled);
        EXPECT_FLOAT_EQ(Event->m_fInsideAttenuationDb, 6);
        EXPECT_FLOAT_EQ(Event->m_fFadeDuration, 0.5f);
        EXPECT_FLOAT_EQ(Event->m_fReferenceDistance, 2);
        EXPECT_FLOAT_EQ(Event->m_fDistanceFactor, 3);
        EXPECT_FLOAT_EQ(Event->m_fPanFactor, 4);
        EXPECT_FLOAT_EQ(Event->m_fMaxDistance, 80);
        EXPECT_TRUE(Event->m_bUnusedFlag);
        EXPECT_FLOAT_EQ(Event->m_TimerInterval, 0.75f);
    }

    TEST_F(ZSoundVolumetricSourceTest, PostInitNormalizesSettingsAndCachesRootWithoutSound)
    {
        Root->BaseGeom()->m_vPos = {100, 200, 300};
        Host->BaseGeom()->m_vPos = {4, 5, 6};
        Host->BaseGeom()->m_mMat = ZMat3x3{0, 1, 0, -1, 0, 0, 0, 0, 1};
        ZMat3x3 matrix;
        ZVector3 position{};
        Host->GetRootTM(matrix, position);
        ASSERT_EQ(Host->GetSoundObject(), nullptr);
        for (int mode = 0; mode < 3; ++mode)
        {
            SCOPED_TRACE(mode);
            Event->m_vHalfSize = {1, 5, 30};
            Event->m_bInsideEnabled = mode != 1;
            Event->m_fInsideAttenuationDb = mode == 2 ? -12.0f : 0.0f;
            Event->m_fFadeDuration = 0;
            Event->m_fReferenceDistance = 0;
            Event->m_fDistanceFactor = -2;
            Event->m_fPanFactor = -3;
            Event->PostInit();
            EXPECT_EQ(Event->m_vHalfSize, (ZVector3{10, 10, 30}));
            EXPECT_FLOAT_EQ(Event->m_fInsideAttenuationDb, mode == 2 ? 12.0f : 0.0f);
            EXPECT_FLOAT_EQ(Event->m_fFadeDuration, 0.1f);
            EXPECT_FLOAT_EQ(Event->m_fReferenceDistance, 1);
            EXPECT_FLOAT_EQ(Event->m_fDistanceFactor, 2);
            EXPECT_FLOAT_EQ(Event->m_fPanFactor, 3);
            EXPECT_EQ(Event->m_bImmediate, mode == 0);
            EXPECT_EQ(Event->m_lOutside, 1);
            EXPECT_EQ(Event->m_lPreviousOutside, 1);
            EXPECT_FLOAT_EQ(Event->m_fTargetAttenuation, 0);
            EXPECT_FLOAT_EQ(Event->m_fTargetPan, 0);
            EXPECT_FLOAT_EQ(Event->m_fUpdateInterval, 0.04f);
            EXPECT_FLOAT_EQ(Event->m_fLastUpdate, 0);
            EXPECT_EQ(static_cast<int>(Event->m_eSourceType), 2);
            for (int i = 0; i < 9; ++i) EXPECT_FLOAT_EQ(Event->m_mRoot.data[i], matrix.data[i]);
            EXPECT_EQ(Event->m_vRootPosition, position);
        }
    }

    TEST_F(ZSoundVolumetricSourceTest, FrameWithoutSoundDllLeavesStateUntouched)
    {
        ASSERT_EQ(SysInterface().GetSoundDll(), nullptr);
        Event->m_lOutside = 7;
        Event->m_fTargetAttenuation = 0.37f;
        Event->m_fTargetPan = -42;
        Event->m_fLastUpdate = 123;
        unsigned char before[sizeof(Source)];
        std::memcpy(before, static_cast<const void*>(Event), sizeof(before));
        Event->FrameUpdate();
        EXPECT_EQ(std::memcmp(before, static_cast<const void*>(Event), sizeof(before)), 0);
    }

    TEST_F(ZSoundVolumetricRuntimeTest, Immediate2dSoundMutesAtCutoffAndRecoversInside)
    {
        Dll->Sound.SetSourceType(ZSoundObject::SOURCE_2D);
        Event->PostInit();
        ASSERT_TRUE(Event->m_bImmediate);
        ASSERT_EQ(Host->GetSoundObject(), &Dll->Sound);
        EXPECT_FLOAT_EQ(Dll->Sound.GetVolumeAttenuation(), 0);
        for (float x : {0.0f, 150.0f, 0.0f})
        {
            SCOPED_TRACE(x);
            Listener->SetPos(ZVector3{x, 0, 0});
            Event->FrameUpdate();
            EXPECT_EQ(Event->m_lOutside, x != 0 ? 1 : 0);
            EXPECT_FLOAT_EQ(Event->m_fTargetAttenuation, x != 0 ? 0.0f : 1.0f);
            EXPECT_FLOAT_EQ(Dll->Sound.GetVolumeAttenuation(), x != 0 ? 0.0f : 1.0f);
            EXPECT_EQ(Dll->Sound.GetPan(), 0);
        }
    }

    TEST_F(ZSoundVolumetricRuntimeTest, Source3dRestoresCachedTransformAndProjectsWithoutChangingVolume)
    {
        Dll->Sound.SetSourceType(ZSoundObject::SOURCE_3D);
        Dll->Sound.SetVolumeAttenuation(0.37f);
        Dll->Sound.SetPan(23);
        Dll->Sound.m_lSoundFlags |= 0x200u;
        Host->SetPos(ZVector3{40, 50, 60});
        Event->PostInit();
        const ZVector3 listeners[]{{240, 55, 60}, {-160, 55, 60}, {45, 55, 65}};
        const ZVector3 projected[]{{50, 55, 60}, {30, 55, 60}, {0, 0, 0}};
        for (int i = 0; i < 3; ++i)
        {
            SCOPED_TRACE(i);
            Listener->SetPos(listeners[i]);
            Event->FrameUpdate();
            EXPECT_EQ(Event->m_lOutside, i < 2 ? 1 : 0);
            EXPECT_EQ(Host->BaseGeom()->m_vPos, projected[i]);
            EXPECT_EQ(Host->BaseGeom()->m_mMat, Event->m_mRoot);
            EXPECT_EQ(Dll->Sound.m_lSoundFlags & 0x200u, i < 2 ? 0u : 0x200u);
            EXPECT_FLOAT_EQ(Dll->Sound.GetVolumeAttenuation(), 0.37f);
            EXPECT_EQ(Dll->Sound.GetPan(), 23);
        }
    }
}
