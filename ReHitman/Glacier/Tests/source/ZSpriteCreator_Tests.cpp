#include <BloodMoney/Engine/ZSpriteCreator.h>
#include <Glacier/Com/ComValueInfo.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/GUI/ZWINOBJ.h>
#include <Glacier/GUI/ZWINOBJSPRITEHOLDER.h>
#include <Glacier/Render/Draw/ZRenderDrawBase.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/Sprite/SSpriteArray.h>
#include <Glacier/Render/Sprite/SSpriteArrayElementUV.h>
#include <Glacier/Render/Sprite/SPRITETYPE.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/ZTextureBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Tests/EngineFixture.h>
#include <cstring>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace
{
    using namespace Glacier;
    using Hitman::ZOSD;
    using Hitman::ZSpriteCreator;

    static_assert(sizeof(ZSpriteCreator) == 0x2DC);
    static_assert(sizeof(ZSTDOBJ) == 0x10);
    static_assert(sizeof(ZOSD::SSpriteResource) == 0xC);
    static_assert(std::is_same_v<decltype(std::declval<const ZSpriteCreator&>().GetSpriteResources()),
        const ZOSD::SSpriteResource*>);
    static_assert(std::is_same_v<decltype(&ZSpriteCreator::LoadSave), decltype(&ZGEOM::LoadSave)>);
    static_assert(std::is_same_v<decltype(&ZSpriteCreator::ClassInit2), decltype(&ZGEOM::ClassInit2)>);

    class SpritePrimProbe final : public ZPrimControlWintel
    {
    public:
        struct Creation
        {
            uint32_t Texture;
            uint32_t Flags;
            SPRITETYPE Type;
            bool SaveLoad;
            uint32_t Primitive;
        };

        SpritePrimProbe() : ZPrimControlWintel(false) {}

        uint32_t CreateSpriteArray(uint32_t texture, uint32_t flags, SPRITETYPE type, bool saveLoad) override
        {
            EXPECT_LT(Count, 64);
            int publishedRef = 0;
            SceneCom->GetVal("rSpriteCreator", &publishedRef);
            EXPECT_EQ(static_cast<uint32_t>(publishedRef), ExpectedRef);
            const auto* publishedValue = SceneCom->GetpVal("rSpriteCreator", 0);
            EXPECT_NE(publishedValue, nullptr);
            if (publishedValue)
                EXPECT_EQ(publishedValue->lType->eComType, CCOM_TYPE_REF);
            const uint32_t primitive = ReturnBase + Count;
            if (Count < 64)
                Calls[Count++] = {texture, flags, type, saveLoad, primitive};
            return primitive;
        }
        void FreePrimData(uint32_t) override { ++Frees; }

        CCom* SceneCom = nullptr;
        uint32_t ExpectedRef = 0;
        uint32_t ReturnBase = 10000;
        Creation Calls[64]{};
        uint32_t Count = 0;
        uint32_t Frees = 0;
    };

    class SpriteRenderProbe final : public ZRenderBaseDll
    {
    public:
        ZTextureBase* GetTexture(uint32_t texture) override
        {
            auto* control = static_cast<SpritePrimProbe*>(m_pPrimControl);
            EXPECT_EQ(control->Count, Fetches + 1);
            EXPECT_GE(texture, 100u);
            EXPECT_LT(texture, 117u);
            if (Fetches < 64)
                FetchedTextures[Fetches++] = texture;
            if (texture < 100 || texture >= 117)
                return nullptr;
            return &Textures[texture - 100];
        }

        ZTextureBase Textures[17];
        uint32_t FetchedTextures[64]{};
        uint32_t Fetches = 0;
    };

    class SpriteSceneRender final : public ZRender
    {
    public:
        SpriteSceneRender() : ZRender(0, nullptr) {}
        void Flip() override { ADD_FAILURE() << "Headless fixture must not present frames"; }
        void DrawMouse(int) override { ADD_FAILURE() << "Headless fixture must not draw a mouse"; }
        void UpdateBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); ++Updates; }
        void RemoveBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); }
        uint32_t Updates = 0;
    };

    class SpriteTextureStream final : public ISerializerStream
    {
    public:
        explicit SpriteTextureStream(bool saving)
            : ISerializerStream(TYPE_DataOnly, CONTENT_LevelFile), Saving(saving) {}
        ~SpriteTextureStream() override { End(); }
        void Skip() override { ADD_FAILURE(); }
        bool IsSaving() const override { return Saving; }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken::Void; }
        void BeginArray(ZToken, unsigned int count) override { ++Arrays; EXPECT_EQ(count, 128u); }
        void EndArray() override { ++ArrayEnds; }
        void ExchangeHeader(ZToken, EPropertyType type) override { EXPECT_EQ(type, PT_UInt32); ++Headers; }
        void ExchangeFooter(EPropertyType type) override { EXPECT_EQ(type, PT_UInt32); ++Footers; }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override
        {
            EXPECT_LT(Count, 128u);
            if (Count < 128)
            {
                if (Saving)
                    Values[Count] = value;
                else
                    value = Values[Count];
                ++Count;
            }
        }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool&) override { ADD_FAILURE(); }

        bool Saving;
        uint32_t Values[128]{};
        uint32_t Count = 0;
        uint32_t Arrays = 0;
        uint32_t ArrayEnds = 0;
        uint32_t Headers = 0;
        uint32_t Footers = 0;
    };

    class SpriteCreatorTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGeomBuffer = ZGeomBuffer::m_Instance;
            PreviousEventBuffer = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousRender = g_pRenderDll;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            // Root->CreateGeom attaches STDOBJs to room draw lists and notifies WindowFirst.
            Window = ZUniMemory::New<SpriteSceneRender>();
            ASSERT_EQ(SysInterface().WindowFirst, Window);
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 16384, 4096, 4096);
            Render = ZUniMemory::New<SpriteRenderProbe>();
            Control = ZUniMemory::New<SpritePrimProbe>();
            Render->m_pPrimControl = Control;
            g_pRenderDll = Render;
            for (int index = 0; index < 17; ++index)
            {
                Render->Textures[index].m_usSize[0] = static_cast<uint16_t>(200 + index);
                Render->Textures[index].m_usSize[1] = static_cast<uint16_t>(300 + index);
            }
            auto* rootBase = ZGeomBuffer::Instance().AllocGeom("SPRITE_TEST_ROOT", ZROOM::m_TypeId, nullptr);
            ASSERT_NE(rootBase, nullptr);
            Root = static_cast<ZROOM*>(rootBase->GetGeom());
            EngineData().m_pRoot = Root;
            Creator = static_cast<ZSpriteCreator*>(Root->CreateGeom("SpriteCreator", ZSpriteCreator::m_TypeId, false));
            ASSERT_NE(Creator, nullptr);
            ASSERT_GT(Window->Updates, 0u);
            for (auto& texture : Creator->m_aSpriteTextures)
                texture = 0;
            for (auto& resource : Creator->m_aSpriteResources)
                resource = Untouched;
            Control->SceneCom = EngineData().GetSceneCom();
            Control->ExpectedRef = Creator->GetRef();
        }

        void TearDown() override
        {
            if (Root)
            {
                Root->Delete();
                Root = nullptr;
            }
            EngineData().m_pRoot = nullptr;
            // ZRender's destructor unlinks itself through the still-live system singleton.
            ZUniMemory::Delete(Window);
            Window = nullptr;
            EngineFixture::TearDown();
            ZUniMemory::Delete(Render); // the DLL owns Control
            g_pRenderDll = PreviousRender;
            ZGeomBuffer::m_Instance = PreviousGeomBuffer;
            ZEventBuffer::m_Instance = PreviousEventBuffer;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        void EnableAllTextures()
        {
            for (int index = 0; index < 17; ++index)
                Creator->m_aSpriteTextures[index] = 100 + index;
        }

        static void ExpectResource(const ZOSD::SSpriteResource& actual, const ZOSD::SSpriteResource& expected)
        {
            EXPECT_EQ(actual.m_lPrimitive, expected.m_lPrimitive);
            EXPECT_EQ(actual.m_iWidth, expected.m_iWidth);
            EXPECT_EQ(actual.m_iHeight, expected.m_iHeight);
        }

        static RTP::ZDataProperty<uint32_t[128]>* TextureProperty()
        {
            return reinterpret_cast<RTP::ZDataProperty<uint32_t[128]>*>(ZSpriteCreator::Info.First);
        }

        inline static constexpr ZOSD::SSpriteResource Untouched{0xDEADBEEFu, -123, -456};
        ZROOM* Root = nullptr;
        ZSpriteCreator* Creator = nullptr;
        SpriteRenderProbe* Render = nullptr;
        SpritePrimProbe* Control = nullptr;
        SpriteSceneRender* Window = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        ZGeomBuffer* PreviousGeomBuffer = nullptr;
        ZEventBuffer* PreviousEventBuffer = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };
}

TEST_F(SpriteCreatorTest, RegistersNativeFactoryIdentityAndLayout)
{
    EXPECT_EQ(sizeof(ZSpriteCreator), 0x2DCu);
    EXPECT_EQ(offsetof(ZSpriteCreator, m_aSpriteTextures), 0x10u);
    EXPECT_EQ(offsetof(ZSpriteCreator, m_aSpriteResources), 0x210u);
    EXPECT_EQ(ZSpriteCreator::m_TypeId, 0x200453u);
    EXPECT_NE(ZGEOM::GetFactory().Find(ZSpriteCreator::m_TypeId), nullptr);
    EXPECT_EQ(Creator->GetOldClassInfo(), ZSpriteCreator::m_OldClassInfo);
    EXPECT_STREQ(ZSpriteCreator::FactoryName, "ZSpriteCreator");
    uint32_t id = 0, mask = 0;
    Creator->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, ZSpriteCreator::m_Id);
    EXPECT_EQ(mask, ZSpriteCreator::m_Mask);
    EXPECT_EQ(Creator->GetObjectId(), id);
    EXPECT_TRUE(Creator->IsDerivedFrom<ZSpriteCreator>());
    EXPECT_TRUE(Creator->IsDerivedFrom<ZSTDOBJ>());
    EXPECT_EQ(Control->Count, 0u);
    EXPECT_FALSE(EngineData().GetSceneCom()->Exists("rSpriteCreator", 0));
}

TEST_F(SpriteCreatorTest, HasExactlyOneUnnamedTextureArrayProperty)
{
    EXPECT_EQ(&Creator->GetProperties(), &ZSpriteCreator::Info);
    EXPECT_EQ(ZSpriteCreator::Info.Super, &ZSTDOBJ::Info);
    EXPECT_EQ(ZSpriteCreator::Info.Name, nullptr);
    const auto* property = TextureProperty();
    ASSERT_NE(property, nullptr);
    EXPECT_EQ(property->m_Node.m_Name, nullptr);
    EXPECT_EQ(property->m_Node.m_Next, nullptr);
    EXPECT_EQ(property->m_Node.m_Filter, 1u);
    EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_uint_128);
    EXPECT_EQ(property->m_Offset, CLASS_PROPERTY(ZSpriteCreator, m_aSpriteTextures));
}

TEST_F(SpriteCreatorTest, PropertyLoadsAll128TexturesWithoutTouchingResources)
{
    SpriteTextureStream stream(false);
    for (uint32_t index = 0; index < 128; ++index)
        stream.Values[index] = 0x80000000u + index;
    auto* property = TextureProperty();
    property->m_VirtualTable->Load(property, stream, *Creator);
    EXPECT_EQ(stream.Arrays, 1u);
    EXPECT_EQ(stream.ArrayEnds, 1u);
    EXPECT_EQ(stream.Headers, 128u);
    EXPECT_EQ(stream.Footers, 128u);
    EXPECT_EQ(stream.Count, 128u);
    for (uint32_t index = 0; index < 128; ++index)
        EXPECT_EQ(Creator->m_aSpriteTextures[index], stream.Values[index]);
    for (const auto& resource : Creator->m_aSpriteResources)
        ExpectResource(resource, Untouched);
}

TEST_F(SpriteCreatorTest, PropertySavesAll128TexturesIncludingUnusedTail)
{
    for (uint32_t index = 0; index < 128; ++index)
        Creator->m_aSpriteTextures[index] = 100 + index;
    SpriteTextureStream stream(true);
    auto* property = TextureProperty();
    property->m_VirtualTable->Save(property, stream, *Creator);
    EXPECT_EQ(stream.Count, 128u);
    EXPECT_EQ(stream.ArrayEnds, 1u);
    for (uint32_t index = 0; index < 128; ++index)
        EXPECT_EQ(stream.Values[index], 100 + index);
    EXPECT_EQ(Control->Count, 0u);
}

TEST_F(SpriteCreatorTest, TypedAccessorReturnsStableInlineResourceTable)
{
    const ZSpriteCreator& creator = *Creator;
    const ZOSD::SSpriteResource* resources = creator.GetSpriteResources();
    EXPECT_EQ(resources, Creator->m_aSpriteResources);
    Creator->m_aSpriteResources[16] = {1234, 65535, 321};
    ExpectResource(resources[16], Creator->m_aSpriteResources[16]);
    EXPECT_EQ(creator.GetSpriteResources(), resources);
}

TEST_F(SpriteCreatorTest, EmptyInitStillPublishesTypedRefAndPreservesEverySlot)
{
    Creator->ClassInit();
    int reference = 0;
    ASSERT_NE(EngineData().GetSceneCom()->GetVal("rSpriteCreator", &reference), 0);
    EXPECT_EQ(static_cast<uint32_t>(reference), Creator->GetRef());
    const auto* value = EngineData().GetSceneCom()->GetpVal("rSpriteCreator", 0);
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(value->lType->eComType, CCOM_TYPE_REF);
    EXPECT_EQ(Control->Count, 0u);
    EXPECT_EQ(Render->Fetches, 0u);
    for (const auto& resource : Creator->m_aSpriteResources)
        ExpectResource(resource, Untouched);
}

TEST_F(SpriteCreatorTest, InitUsesEveryPcDescriptorInAscendingSpriteIdOrder)
{
    constexpr uint32_t expectedFlags[17] = {
        0x60210, 0x60210, 0x60210, 0x60210, 0x60210, 0x60210, 0x60210, 0x10,
        0x60210, 0x60210, 0x60210, 0x1060010, 0x1060010, 0x1060010, 0x60210, 0x60210, 0x60210};
    constexpr SPRITETYPE expectedTypes[17] = {
        SPRITETYPE_ARRAY_UV, SPRITETYPE_ARRAY_UV, SPRITETYPE_ARRAY_UV, SPRITETYPE_ARRAY_UV,
        SPRITETYPE_ARRAY_UV, SPRITETYPE_ARRAY_RAW, SPRITETYPE_ARRAY_RAW, SPRITETYPE_ARRAY_UV,
        SPRITETYPE_ARRAY_RAW, SPRITETYPE_ARRAY_UV, SPRITETYPE_ARRAY_UV, SPRITETYPE_ARRAY_RAW,
        SPRITETYPE_ARRAY_RAW, SPRITETYPE_ARRAY_RAW, SPRITETYPE_ARRAY_RAW, SPRITETYPE_ARRAY_UV, SPRITETYPE_ARRAY_UV};
    EnableAllTextures();
    Creator->ClassInit();
    ASSERT_EQ(Control->Count, 17u);
    ASSERT_EQ(Render->Fetches, 17u);
    for (uint32_t index = 0; index < 17; ++index)
    {
        const auto& call = Control->Calls[index];
        EXPECT_EQ(call.Texture, 100 + index);
        EXPECT_EQ(call.Flags, expectedFlags[index]);
        EXPECT_EQ(call.Type, expectedTypes[index]);
        EXPECT_TRUE(call.SaveLoad);
        EXPECT_EQ(Render->FetchedTextures[index], call.Texture);
        ExpectResource(Creator->m_aSpriteResources[index],
            {call.Primitive, static_cast<int32_t>(200 + index), static_cast<int32_t>(300 + index)});
    }
}

TEST_F(SpriteCreatorTest, MissingDescriptorSevenUsesNativeDefaults)
{
    Creator->m_aSpriteTextures[7] = 107;
    Creator->ClassInit();
    ASSERT_EQ(Control->Count, 1u);
    EXPECT_EQ(Control->Calls[0].Flags, 0x10u);
    EXPECT_EQ(Control->Calls[0].Type, SPRITETYPE_ARRAY_UV);
    EXPECT_TRUE(Control->Calls[0].SaveLoad);
    ExpectResource(Creator->m_aSpriteResources[7], {10000, 207, 307});
}

TEST_F(SpriteCreatorTest, SparseTexturesDoNotResetSkippedResourceSlots)
{
    Creator->m_aSpriteTextures[5] = 105;
    Creator->m_aSpriteTextures[16] = 116;
    Creator->ClassInit();
    ASSERT_EQ(Control->Count, 2u);
    EXPECT_EQ(Control->Calls[0].Texture, 105u);
    EXPECT_EQ(Control->Calls[1].Texture, 116u);
    for (int index = 0; index < 17; ++index)
        if (index != 5 && index != 16)
            ExpectResource(Creator->m_aSpriteResources[index], Untouched);
}

TEST_F(SpriteCreatorTest, SerializedTextureTailDoesNotCreateResources)
{
    for (int index = 17; index < 128; ++index)
        Creator->m_aSpriteTextures[index] = 100;
    Creator->ClassInit();
    EXPECT_EQ(Control->Count, 0u);
    EXPECT_EQ(Render->Fetches, 0u);
    for (const auto& resource : Creator->m_aSpriteResources)
        ExpectResource(resource, Untouched);
}

TEST_F(SpriteCreatorTest, TextureDimensionsAreUnsigned16BitValues)
{
    Creator->m_aSpriteTextures[0] = 100;
    Render->Textures[0].m_usSize[0] = 65535;
    Render->Textures[0].m_usSize[1] = 32768;
    Creator->ClassInit();
    EXPECT_EQ(Creator->m_aSpriteResources[0].m_iWidth, 65535);
    EXPECT_EQ(Creator->m_aSpriteResources[0].m_iHeight, 32768);
}

TEST_F(SpriteCreatorTest, ZeroReturnedPrimitiveStillReceivesTextureDimensions)
{
    Control->ReturnBase = 0;
    Creator->m_aSpriteTextures[0] = 100;
    Creator->ClassInit();
    ASSERT_EQ(Render->Fetches, 1u);
    ExpectResource(Creator->m_aSpriteResources[0], {0, 200, 300});
}

TEST_F(SpriteCreatorTest, ReinitializationRecreatesWithoutFreeingAndKeepsClearedTextureSlot)
{
    Creator->m_aSpriteTextures[0] = 100;
    Creator->m_aSpriteTextures[1] = 101;
    Creator->ClassInit();
    const auto previous = Creator->m_aSpriteResources[1];
    Creator->m_aSpriteTextures[1] = 0;
    Creator->ClassInit();
    ASSERT_EQ(Control->Count, 3u);
    EXPECT_EQ(Creator->m_aSpriteResources[0].m_lPrimitive, Control->Calls[2].Primitive);
    ExpectResource(Creator->m_aSpriteResources[1], previous);
    EXPECT_EQ(Control->Frees, 0u);
}

TEST_F(SpriteCreatorTest, SharedTextureIdsAreNotDeduplicated)
{
    Creator->m_aSpriteTextures[0] = Creator->m_aSpriteTextures[1] = Creator->m_aSpriteTextures[7] = 100;
    Creator->ClassInit();
    ASSERT_EQ(Control->Count, 3u);
    EXPECT_NE(Creator->m_aSpriteResources[0].m_lPrimitive, Creator->m_aSpriteResources[1].m_lPrimitive);
    EXPECT_EQ(Control->Calls[2].Flags, 0x10u);
}

TEST_F(SpriteCreatorTest, NativeCustomDrawAndCopyOverridesHaveNoSideEffects)
{
    const auto geomControl = Creator->m_lGeomControl;
    EXPECT_FALSE(Creator->RequestCustomDraw());
    EXPECT_EQ(Creator->m_lGeomControl, geomControl);
    Creator->m_aSpriteTextures[0] = 100;
    Creator->CopyData(Root);
    EXPECT_EQ(Creator->m_aSpriteTextures[0], 100u);
    EXPECT_EQ(Creator->m_lGeomControl, geomControl);
    for (const auto& resource : Creator->m_aSpriteResources)
        ExpectResource(resource, Untouched);
    EXPECT_EQ(Control->Count, 0u);
}

TEST_F(SpriteCreatorTest, ClassInitDoesNotRunBaseDynamicParentInitialization)
{
    const uint32_t previousControl = Creator->BaseGeom()->m_lControl;
    Creator->BaseGeom()->m_lControl = (previousControl | ZCHASDYNAMICPARENT) & ~0x02000000u;
    Creator->ClassInit();
    EXPECT_EQ(Creator->BaseGeom()->m_lControl & 0x02000000u, 0u);
    Creator->BaseGeom()->m_lControl = previousControl;
}

TEST_F(SpriteCreatorTest, LastInitializedCreatorBecomesSharedSceneProvider)
{
    Creator->ClassInit();
    auto* other = static_cast<ZSpriteCreator*>(Root->CreateGeom("SecondCreator", ZSpriteCreator::m_TypeId, false));
    ASSERT_NE(other, nullptr);
    for (auto& texture : other->m_aSpriteTextures)
        texture = 0;
    other->ClassInit();
    int reference = 0;
    EngineData().GetSceneCom()->GetVal("rSpriteCreator", &reference);
    EXPECT_EQ(static_cast<uint32_t>(reference), other->GetRef());
    Creator->ClassInit();
    EngineData().GetSceneCom()->GetVal("rSpriteCreator", &reference);
    EXPECT_EQ(static_cast<uint32_t>(reference), Creator->GetRef());
}

TEST_F(SpriteCreatorTest, DestructorDoesNotFreeSceneOwnedPrimitivesOrClearSceneRef)
{
    EnableAllTextures();
    Creator->ClassInit();
    const auto reference = Creator->GetRef();
    Creator->Delete();
    Creator = nullptr;
    EXPECT_EQ(Control->Frees, 0u);
    int publishedRef = 0;
    EngineData().GetSceneCom()->GetVal("rSpriteCreator", &publishedRef);
    EXPECT_EQ(static_cast<uint32_t>(publishedRef), reference);
}

namespace
{
    class WinObjReleaseDraw final : public ZRenderDrawBase
    {
    public:
        void FreeSprites(void* memory, int size) override
        {
            EXPECT_LT(Frees, 3u);
            if (Frees < 3)
            {
                Freed[Frees] = memory;
                Sizes[Frees] = size;
            }
            ++Frees;
            ZRenderDrawBase::FreeSprites(memory, size);
        }
        uint32_t AddMark(const float*, const float*, uint32_t, uint32_t, float, float,
            const float*, bool, float) override { ADD_FAILURE(); return 0; }
        void RemoveMark(uint32_t) override { ADD_FAILURE(); }
        void ModifyMark(uint32_t, float) override { ADD_FAILURE(); }
        void SetMarkCallBack(uint32_t, DecalViewCallback_t, void*, uint32_t) override { ADD_FAILURE(); }
        uint32_t GetVisibleBoneObjects(ZBaseGeom**, int) override { ADD_FAILURE(); return 0; }
        void RemoveBaseGeom(ZBaseGeom*, bool) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override { ADD_FAILURE(); return nullptr; }

        void* Freed[3]{};
        int Sizes[3]{};
        unsigned Frees = 0;
    };

    class WinObjSpriteReleaseTest : public SpriteCreatorTest
    {
    protected:
        void SetUp() override
        {
            SpriteCreatorTest::SetUp();
            Draw = ZUniMemory::New<WinObjReleaseDraw>();
            Window->m_pRenderDraw = Draw;
            Holder = static_cast<ZWINOBJSPRITEHOLDER*>(Root->CreateGeom(
                "ReleaseHolder", ZWINOBJSPRITEHOLDER::m_TypeId, false));
            ASSERT_NE(Holder, nullptr);
            HolderRef = Holder->GetRef();
            ASSERT_NE(HolderRef, 0u);
            Owner = static_cast<ZWINOBJ*>(Root->CreateGeom("ReleaseOwner", ZWINOBJ::m_TypeId, false));
            ASSERT_NE(Owner, nullptr);
            Owner->m_iNumSprites = 3;
            Owner->m_iNumSpriteArrays = 2;
            Owner->m_pSprites = Control->AllocSpriteArrayUV(Owner->m_iNumSprites);
            Owner->m_pPrims = Control->AllocPrimList(Owner->m_iNumSpriteArrays);
            Owner->m_pSpriteArrays = Control->AllocSpriteArrays(Owner->m_iNumSpriteArrays);
            Owner->m_pPrims[0] = 41;
            Owner->m_pPrims[1] = 42;
            Elements = Owner->m_pSprites;
            PrimList = Owner->m_pPrims;
            Arrays = Owner->m_pSpriteArrays;
        }

        void TearDown() override
        {
            if (Owner)
            {
                // Restore only fixture state after tests that deliberately assert or borrow.
                Owner->m_bStaticSprites = false;
                EngineData().GetSceneCom()->SetVal("rWINOBJSPRITEHOLDER", HolderRef, CCOM_TYPE_REF);
                if (Holder)
                    Holder->m_rtFreeSpriteArrays.Clear();
                Owner->Delete();
                Owner = nullptr;
            }
            Window->m_pRenderDraw = nullptr;
            ZUniMemory::Delete(Draw);
            SpriteCreatorTest::TearDown();
        }

        void DestroyHolder()
        {
            Holder->Delete();
            Holder = nullptr;
            EXPECT_EQ(ZGEOM::RefToPtr(HolderRef), nullptr);
            int publishedRef = 0;
            EngineData().GetSceneCom()->GetVal("rWINOBJSPRITEHOLDER", &publishedRef);
            EXPECT_EQ(static_cast<ZREF>(publishedRef), HolderRef);
        }

        void ExpectReleased()
        {
            EXPECT_FALSE(Owner->m_bModified);
            EXPECT_EQ(Owner->m_pSprites, nullptr);
            EXPECT_EQ(Owner->m_iNumSprites, 0u);
            EXPECT_EQ(Owner->m_pPrims, nullptr);
            EXPECT_EQ(Owner->m_pSpriteArrays, nullptr);
            EXPECT_EQ(Owner->m_iNumSpriteArrays, 0u);
            ExpectFreedBuffers();
        }

        void ExpectFreedBuffers()
        {
            ASSERT_EQ(Draw->Frees, 3u);
            EXPECT_EQ(Draw->Freed[0], Elements);
            EXPECT_EQ(Draw->Sizes[0], static_cast<int>(sizeof(SSpriteArrayElementUV) * 3));
            EXPECT_EQ(Draw->Freed[1], PrimList);
            EXPECT_EQ(Draw->Sizes[1], static_cast<int>(sizeof(uint32_t) * 2));
            EXPECT_EQ(Draw->Freed[2], Arrays);
            EXPECT_EQ(Draw->Sizes[2], static_cast<int>(sizeof(SSpriteArray) * 2));
            EXPECT_EQ(Control->Frees, 0u);
        }

        WinObjReleaseDraw* Draw = nullptr;
        ZWINOBJSPRITEHOLDER* Holder = nullptr;
        ZWINOBJ* Owner = nullptr;
        ZREF HolderRef = 0;
        SSpriteArrayElementUV* Elements = nullptr;
        uint32_t* PrimList = nullptr;
        SSpriteArray* Arrays = nullptr;
    };
}

TEST_F(WinObjSpriteReleaseTest, LiveHolderReceivesEachHandleAndRepeatedReleaseIsEmpty)
{
    ASSERT_NO_THROW(Owner->RemoveGeometry());
    ExpectReleased();
    EXPECT_EQ(Holder->m_rtFreeSpriteArrays.Count(), 2);
    EXPECT_TRUE(Holder->m_rtFreeSpriteArrays.Find(41));
    EXPECT_TRUE(Holder->m_rtFreeSpriteArrays.Find(42));

    ASSERT_NO_THROW(Owner->RemoveGeometry());
    ExpectReleased();
    EXPECT_EQ(Holder->m_rtFreeSpriteArrays.Count(), 2);
}

TEST_F(WinObjSpriteReleaseTest, DestroyedHolderSkipsCacheReturnButReleasesAndClearsOwnedBuffers)
{
    DestroyHolder();
    ASSERT_NO_THROW(Owner->RemoveGeometry());
    ExpectReleased();
    ASSERT_NO_THROW(Owner->RemoveGeometry());
    ExpectReleased();
}

TEST_F(WinObjSpriteReleaseTest, DestructorReleasesOwnedBuffersAfterHolderDestruction)
{
    DestroyHolder();
    ASSERT_NO_THROW(Owner->Delete());
    Owner = nullptr;
    ExpectFreedBuffers();
}

TEST_F(WinObjSpriteReleaseTest, ZeroHolderReferenceStillAssertsAfterClearingElements)
{
    EngineData().GetSceneCom()->SetVal("rWINOBJSPRITEHOLDER", 0u, CCOM_TYPE_REF);
    try
    {
        Owner->RemoveGeometry();
        FAIL() << "RemoveGeometry accepted a zero holder reference";
    }
    catch (const std::runtime_error& error)
    {
        EXPECT_NE(std::string(error.what()).find("ZASSERT failed: rHolder != 0"), std::string::npos);
    }
    EXPECT_EQ(Draw->Frees, 1u);
    EXPECT_EQ(Owner->m_pSprites, nullptr);
    EXPECT_EQ(Owner->m_iNumSprites, 0u);
    EXPECT_EQ(Owner->m_pPrims, PrimList);
    EXPECT_EQ(Owner->m_pSpriteArrays, Arrays);
    EXPECT_EQ(Owner->m_iNumSpriteArrays, 2u);
    EXPECT_EQ(Holder->m_rtFreeSpriteArrays.Count(), 0);
}

TEST_F(WinObjSpriteReleaseTest, LiveHolderDuplicateReturnStillAssertsWithoutFreeingIdList)
{
    Holder->m_rtFreeSpriteArrays.Add(41);
    try
    {
        Owner->RemoveGeometry();
        FAIL() << "RemoveGeometry masked a duplicate sprite handle return";
    }
    catch (const std::runtime_error& error)
    {
        EXPECT_NE(std::string(error.what()).find("ZASSERT failed: !pFreeSpriteArrays->Find(iPrimId)"),
            std::string::npos);
    }
    EXPECT_EQ(Draw->Frees, 1u);
    EXPECT_EQ(Owner->m_pSprites, nullptr);
    EXPECT_EQ(Owner->m_iNumSprites, 0u);
    EXPECT_EQ(Owner->m_pPrims, PrimList);
    EXPECT_EQ(Owner->m_pSpriteArrays, Arrays);
    EXPECT_EQ(Owner->m_iNumSpriteArrays, 2u);
    EXPECT_EQ(Holder->m_rtFreeSpriteArrays.Count(), 1);
    EXPECT_FALSE(Holder->m_rtFreeSpriteArrays.Find(42));
}

TEST_F(WinObjSpriteReleaseTest, StaticSpritesPreserveBorrowedStateEvenWithZeroHolderReference)
{
    Owner->m_bStaticSprites = true;
    EngineData().GetSceneCom()->SetVal("rWINOBJSPRITEHOLDER", 0u, CCOM_TYPE_REF);
    ASSERT_NO_THROW(Owner->RemoveGeometry());
    EXPECT_FALSE(Owner->m_bModified);
    EXPECT_EQ(Owner->m_pSprites, Elements);
    EXPECT_EQ(Owner->m_iNumSprites, 3u);
    EXPECT_EQ(Owner->m_pPrims, PrimList);
    EXPECT_EQ(Owner->m_pSpriteArrays, Arrays);
    EXPECT_EQ(Owner->m_iNumSpriteArrays, 2u);
    EXPECT_EQ(Draw->Frees, 0u);
    EXPECT_EQ(Holder->m_rtFreeSpriteArrays.Count(), 0);
}
