#include <BloodMoney/Game/ZHM3Actor.h>
#include <Glacier/Geom/ZBloodSplatters.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/Entry/ZRenderEntry.h>
#include <Glacier/Render/Prim/ZPrimAccessMesh.h>
#include <Glacier/Render/Prim/SPrimMesh.h>
#include <Glacier/Render/Prim/SPrimSubMesh.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <algorithm>
#include <cstddef>
#include <cmath>
#include <string>
#include <vector>

namespace
{
    using namespace Glacier;

    struct SplatterVisibility
    {
        SplatterVisibility()
            : Previous(ZCheckVisible::m_pCheckVisible), PreviousMask(ZCheckVisible::m_CallbackWantedMask)
        {
            Visible = ZUniMemory::New<ZCheckVisible>();
            Visible->InitBaseConRout(&ZCheckVisible::ZCheckVisible_Producer.m_Data);
            Visible->m_fDeltaTimeFraction = 0;
            auto& space = Visible->m_Space;
            space.m_vLow = ZVector3{-800, -100, -800};
            space.m_vHigh = ZVector3{800, 100, 800};
            space.m_vCellSize = ZVector3{100, 200, 100};
            space.m_vCellSizeInv = ZVector3{0.01f, 0.005f, 0.01f};
        }
        ~SplatterVisibility()
        {
            ZUniMemory::Delete(Visible);
            ZCheckVisible::m_pCheckVisible = Previous;
            ZCheckVisible::m_CallbackWantedMask = PreviousMask;
        }
        ZCheckVisible* Previous;
        uint16_t PreviousMask;
        ZCheckVisible* Visible = nullptr;
    };

    struct SplatterProbe : ZBloodSplatters
    {
        using ZBloodSplatters::ZBloodSplatters;
        using ZBloodSplatters::FadeMark;
        using ZBloodSplatters::RemoveMark;
        using ZBloodSplatters::RunMark;
        using ZProjectMarks::AddActive;
        void CalcCenSize() override {}
    };

    struct SplatterDraw final : ZRenderDraw
    {
        uint32_t AddMark(const float*, const float*, uint32_t array, uint32_t prim,
            float width, float height, const float* uv, bool store, float rotation) override
        {
            Array = array; Prim = prim; Width = width; Height = height;
            StoreUV = store; Rotation = rotation;
            for (unsigned i = 0; i < 4; ++i) UV[i] = uv[i];
            ++Adds;
            return 100 + Adds;
        }
        void ModifyMark(uint32_t handle, float opacity) override
        {
            ModifiedHandle = handle; Opacity = opacity; ++Modifications;
        }
        void RemoveMark(uint32_t handle) override { Removed = handle; }
        void SetMarkCallBack(uint32_t handle, DecalViewCallback_t callback, void* data, uint32_t mark) override
        {
            CallbackHandle = handle; Callback = callback; CallbackData = data; CallbackMark = mark; ++Callbacks;
        }
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override { ADD_FAILURE(); return nullptr; }
        uint32_t Adds = 0, Modifications = 0, Callbacks = 0;
        uint32_t Array = 0, Prim = 0, ModifiedHandle = 0, Removed = 0, CallbackHandle = 0, CallbackMark = 0;
        float Width = 0, Height = 0, UV[4]{}, Rotation = 0, Opacity = 0;
        bool StoreUV = false;
        DecalViewCallback_t Callback = nullptr;
        void* CallbackData = nullptr;
    };

    struct SplatterWindow final : ZRender
    {
        SplatterWindow() : ZRender(0, nullptr) {}
        ZRenderDrawBase* GetDrawBase() override { return Draw; }
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
        SplatterDraw* Draw = nullptr;
    };

    struct SplatterRoom final : ZROOM
    {
        using ZROOM::ZROOM;
        bool ChkLineColi(COLI* collision, eGlobalTreeType tree, int32_t control,
            int32_t type, bool checkStatic, bool checkDynamic) override
        {
            EXPECT_EQ(tree, GT_StdObjs); EXPECT_EQ(control, 6); EXPECT_EQ(type, -1);
            EXPECT_TRUE(checkStatic); EXPECT_FALSE(checkDynamic);
            LastPosition = collision->lp; LastDirection = collision->ln; ++Checks;
            if (Hit)
            {
                collision->ColiRef = Receiver;
                collision->t = HitFraction;
                collision->cp = collision->lp;
                collision->vP1 = ZVector3{0, 0, 0};
                collision->vP2 = ZVector3{0, 1, 0};
                collision->vP3 = ZVector3{1, 0, 0};
            }
            return Hit;
        }
        bool Hit = true;
        float HitFraction = 1.0f;
        ZREF Receiver = 0;
        unsigned Checks = 0;
        ZVector3 LastPosition, LastDirection;
    };

    struct SplatterEntry final : ZRenderEntry
    {
        SplatterEntry()
        {
            m_lControl = 0;
            m_lEntryListsMask = 0;
            m_lNumRenderEntryInstances = 0;
            m_pRenderEntryInstances = m_RenderEntryInstanceTable;
        }
        RENDERENTRY_BASETYPE GetType() const override { return RT_GEOM; }
    };

    struct SplatterMesh final : ZPrimAccessMesh
    {
        void Lock(uint32_t flags) override { EXPECT_EQ(flags, LF_WRITEONLY); ++Locks; }
        void Unlock() override { ++Unlocks; }
        ZPrimAccessMesh* CreateEditable(uint32_t, uint32_t) override { ADD_FAILURE(); return nullptr; }
        void GetPositions(uint32_t, uint32_t, float*) override { ADD_FAILURE(); }
        void SetPositions(uint32_t, uint32_t, const float*) override { ADD_FAILURE(); }
        void GetNormals(uint32_t, uint32_t, float*) override { ADD_FAILURE(); }
        void SetNormals(uint32_t, uint32_t, const float*) override { ADD_FAILURE(); }
        void GetColors(uint32_t, uint32_t, uint32_t*) override { ADD_FAILURE(); }
        void SetColors(uint32_t, uint32_t, const uint32_t*) override { ADD_FAILURE(); }
        void GetTexCoords(uint32_t, uint32_t, float*) override { ADD_FAILURE(); }
        void SetTexCoords(uint32_t start, uint32_t count, const float* uv) override
        {
            EXPECT_EQ(start, 0u); EXPECT_EQ(count, 2u); ++Writes;
            for (unsigned i = 0; i < 4; ++i) UV[i] = uv[i];
        }
        void GetVerticesRaw(uint32_t, uint32_t, void*) override { ADD_FAILURE(); }
        void SetVerticesRaw(uint32_t, uint32_t, const void*) override { ADD_FAILURE(); }
        void GetTriangles(uint32_t, uint32_t, float*) override { ADD_FAILURE(); }
        uint32_t GetTrianglesInBox(uint32_t, uint32_t, float*, uint32_t, const float*, const float*) override
        { ADD_FAILURE(); return 0; }
        uint32_t GetTrianglesInBox(uint32_t*, uint32_t, const float*, const float*) const override
        { ADD_FAILURE(); return 0; }
        unsigned Locks = 0, Unlocks = 0, Writes = 0;
        float UV[4]{};
    };

    struct SplatterStream final : IOutputSerializerStream
    {
        explicit SplatterStream(bool saving = true)
            : IOutputSerializerStream(TYPE_Tags, CONTENT_SimpleRepack), Saving(saving) {}
        ~SplatterStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override {}
        void ExchangeContainer(ZToken, unsigned int*) override {}
        void ExchangeRaw(ZToken, void*, unsigned int) override {}
        ZToken GetToken(const char* name) override
        {
            Names.emplace_back(name ? name : ""); return ZToken(static_cast<int32_t>(Names.size()));
        }
        void BeginArray(ZToken, unsigned int count) override { Arrays.push_back(count); }
        void EndArray() override { ++Ends; }
        void ExchangeHeader(ZToken, EPropertyType) override {}
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override {}
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override {}
        void ExchangeData(void*, const ZEnumInfo*) override {}
        void ExchangeData(zstring&) override {}
        void ExchangeData(const char*&) override {}
        void ExchangeData(double&) override {}
        void ExchangeData(float& value) override { Floats.push_back(value); }
        void ExchangeData(uint8_t&) override {}
        void ExchangeData(int8_t&) override {}
        void ExchangeData(uint16_t& value) override { UShorts.push_back(value); }
        void ExchangeData(int16_t& value) override { Shorts.push_back(value); }
        void ExchangeData(uint32_t& value) override { UInts.push_back(value); }
        void ExchangeData(int32_t&) override {}
        void ExchangeData(bool& value) override
        {
            Bools.push_back(value);
            if (!Saving) value = true;
        }
        bool Saving;
        unsigned Ends = 0;
        std::vector<std::string> Names;
        std::vector<unsigned> Arrays;
        std::vector<float> Floats;
        std::vector<uint32_t> UInts;
        std::vector<uint16_t> UShorts;
        std::vector<int16_t> Shorts;
        std::vector<bool> Bools;
    };

    class BloodSplattersTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName; PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            Draw = ZUniMemory::New<SplatterDraw>();
            Window = ZUniMemory::New<SplatterWindow>();
            Window->Draw = Draw;
            Splatters = Make<SplatterProbe>();
            Receiver = Make<ZSTDOBJ>();
            Receiver->BaseGeom()->m_mMat.Reset();
            Splatters->m_bMakeVisible = false;
            SysInterface().m_bWantBlood = true;
            EngineData().m_bPause = false;
        }
        void TearDown() override
        {
            EngineData().m_pRoot = nullptr;
            while (Count)
            {
                auto* geom = Objects[--Count];
                auto* base = geom->BaseGeom();
                base->m_pParent = nullptr;
                base->SetPrev(nullptr); base->SetNext(nullptr);
                base->m_lDrawId = 0; base->m_lPrim = 0; base->m_lControl = 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Window);
            ZUniMemory::Delete(Draw);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName; g_pBaseGeom = PreviousBase;
        }
        template <typename T> T* Make()
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("splatter test", base);
            Objects[Count++] = geom;
            return geom;
        }
        COLI Collision(bool wall = true)
        {
            COLI collision;
            collision.lp = ZVector3{1, 2, 3}; collision.ln = ZVector3{0, -100, 0};
            collision.cp = ZVector3{1, 0, 3}; collision.ColiRef = Receiver->GetRef();
            collision.vP1 = ZVector3{0, 0, 0};
            collision.vP2 = wall ? ZVector3{0, 1, 0} : ZVector3{1, 0, 0};
            collision.vP3 = wall ? ZVector3{1, 0, 0} : ZVector3{0, 0, 1};
            return collision;
        }
        SplatterRoom* InstallRoom()
        {
            auto* room = Make<SplatterRoom>();
            room->Receiver = Receiver->GetRef();
            EngineData().m_pRoot = room;
            return room;
        }
        SplatterProbe* Splatters = nullptr;
        ZSTDOBJ* Receiver = nullptr;
        SplatterDraw* Draw = nullptr;
        SplatterWindow* Window = nullptr;
        ZGEOM* Objects[16]{};
        unsigned Count = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };

    struct SplatterHitObject final : ZIKLNKOBJ
    {
        using ZIKLNKOBJ::ZIKLNKOBJ;
        int32_t GetBoneNrFromId(uint8_t bone) const override
        {
            LastBoneId = bone;
            ++BoneQueries;
            return 23;
        }
        float GetBoneVolume(int bone) override
        {
            EXPECT_EQ(bone, 23);
            EXPECT_EQ(BoneQueries, VolumeQueries + 1);
            ++VolumeQueries;
            return Volume;
        }
        uint32_t GetObjectId() const override
        {
            ++IdQueries;
            return Player ? ZPlayer::m_Id : ZIKLNKOBJ::m_Id;
        }
        float Volume = 3120.0f;
        bool Player = false;
        unsigned VolumeQueries = 0;
        mutable unsigned BoneQueries = 0, IdQueries = 0;
        mutable uint8_t LastBoneId = 0;
    };

    class ActorBloodSplattersTest : public BloodSplattersTest
    {
    protected:
        void SetUp() override
        {
            BloodSplattersTest::SetUp();
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousContactDust = ZIKLNKOBJ::ContactDepris;
            Materials.Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterialStream, MaterialDefinitions);
            Materials.Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterialStream, Properties);
            Materials.Root.m_EnumDefinition.Offset = offsetof(EmptyMaterialStream, Enums);
            Materials.Root.m_StringDB.Offset = offsetof(EmptyMaterialStream, Strings);
            Materials.Root.m_MaterialData.Offset = offsetof(EmptyMaterialStream, Data);
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&Materials));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
        }
        void TearDown() override
        {
            BloodSplattersTest::TearDown();
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousContactDust;
        }
        SplatterHitObject* MakeHitObject()
        {
            auto* object = Make<SplatterHitObject>();
            object->CreateActionDispatcher();
            return object;
        }
        struct EmptyMaterialStream
        {
            BS_Runtime::SRoot Root{};
            BS_Runtime::ZArray<BS_Runtime::SMaterialDef> MaterialDefinitions{};
            BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
            BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
            BS_Runtime::ZStringDB Strings{};
            BS_Runtime::ZStream Data{};
        } Materials;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousContactDust{};
    };

    template <typename T>
    const RTP::cNode* Property(const RTP::cNode* node, unsigned offset,
        RTP::tVirtualTable<RTP::ZDataProperty<T>>* table)
    {
        EXPECT_NE(node, nullptr);
        if (!node) return nullptr;
        auto* property = reinterpret_cast<const RTP::ZDataProperty<T>*>(node);
        EXPECT_EQ(node->m_Name, nullptr); EXPECT_EQ(node->m_Filter, 1u);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), offset);
        EXPECT_EQ(property->m_VirtualTable, table);
        return node->m_Next;
    }
}

TEST(BloodSplattersMetadata, PcSizeFactoryAndSevenPropertyDescriptors)
{
    EXPECT_EQ(sizeof(ZBloodSplatters), 0x88Cu);
    EXPECT_EQ(sizeof(ZBloodSplatters::SBloodSplatterData), 0x28u);
    EXPECT_EQ(offsetof(ZBloodSplatters, m_MarkData), 0x304u);
    EXPECT_EQ(offsetof(ZBloodSplatters, m_PreCalcPrims), 0x80Cu);
    EXPECT_EQ(ZBloodSplatters::m_TypeId, 0x2000F1u);
    EXPECT_STREQ(ZBloodSplatters::FactoryName, "ZBloodSplatters");
    EXPECT_NE(ZGEOM::GetFactory().Find(ZBloodSplatters::m_TypeId), nullptr);
    EXPECT_EQ(ZBloodSplatters::Info.Super, &ZSTDOBJ::Info);
    EXPECT_EQ(ZBloodSplatters::Info.Name, nullptr);
    const auto* node = ZBloodSplatters::Info.First;
    node = Property<uint32_t>(node, 0x10, &RTP::VirtualTables::Data_uint);
    node = Property<float>(node, 0x1C, &RTP::VirtualTables::Data_float);
    node = Property<float>(node, 0x20, &RTP::VirtualTables::Data_float);
    node = Property<uint32_t[32]>(node, 0x808, &RTP::VirtualTables::Data_uint_32);
    node = Property<bool>(node, 0x24, &RTP::VirtualTables::Data_bool);
    node = Property<float>(node, 0x28, &RTP::VirtualTables::Data_float);
    node = Property<float>(node, 0x2C, &RTP::VirtualTables::Data_float);
    EXPECT_EQ(node, nullptr);
}

TEST_F(BloodSplattersTest, ConstructorWiresEveryBufferAndClearsSavedRecords)
{
    EXPECT_EQ(Splatters->m_pProjectMarksIds, Splatters->m_ProjectMarksIds);
    EXPECT_EQ(Splatters->m_pActivePrims, Splatters->m_ActivePrims);
    EXPECT_EQ(Splatters->m_pRemovePrims, Splatters->m_RemovePrims);
    EXPECT_EQ(Splatters->m_pStartFrame, Splatters->m_StartFrame);
    EXPECT_EQ(Splatters->m_PrimsArray, Splatters->m_PreCalcPrims);
    EXPECT_EQ(Splatters->m_lMaxNrMarks, 32u);
    EXPECT_EQ(Splatters->m_lMaxNrMarksTypes, 4u);
    EXPECT_EQ(Splatters->m_lMaxPersistentMarks, 16u);
    EXPECT_TRUE(Splatters->m_bStoreUV); EXPECT_FALSE(Splatters->m_bMarksRestored);
    EXPECT_FLOAT_EQ(Splatters->m_fFade, 8); EXPECT_FLOAT_EQ(Splatters->m_fRemove, 10);
    for (const auto& data : Splatters->m_MarkData)
    {
        EXPECT_EQ(data.m_vStartPos, ZVector3(0, 0, 0));
        EXPECT_EQ(data.m_vDirAndLength, ZVector3(0, 0, 0));
        EXPECT_EQ(data.m_lSourcePrim, 0u); EXPECT_FLOAT_EQ(data.m_fSize, 0);
        EXPECT_FLOAT_EQ(data.m_fSlideCount, 0);
        EXPECT_FALSE(data.m_bFadeDown); EXPECT_FALSE(data.m_bSlide); EXPECT_FALSE(data.m_bOverrideVisibility);
    }
    EXPECT_EQ(&Splatters->GetProperties(), &ZBloodSplatters::Info);
    EXPECT_EQ(Splatters->GetOldClassInfo(), ZBloodSplatters::m_OldClassInfo);
    uint32_t id = 0, mask = 0;
    Splatters->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, Splatters->GetObjectId()); EXPECT_EQ(id, ZBloodSplatters::m_Id);
    EXPECT_EQ(mask, ZBloodSplatters::m_Mask);
}

TEST_F(BloodSplattersTest, NativeFactoryConstructsAndDeletesConcreteClass)
{
    auto* base = EngineData().m_pGeomBuffer->AllocGeom("splatter factory", ZBloodSplatters::m_TypeId, nullptr);
    ASSERT_NE(base, nullptr); ASSERT_NE(base->GetGeom(), nullptr);
    EXPECT_EQ(base->GetGeom()->GetOldClassInfo()->m_lType, ZBloodSplatters::m_TypeId);
    base->GetGeom()->Delete();
}

TEST_F(BloodSplattersTest, ClassInitPublishesSceneReferenceAndEnablesFrameCall)
{
    Splatters->ClassInit();
    int reference = 0;
    EngineData().GetSceneCom()->GetVal("rBloodSplatters", &reference);
    EXPECT_EQ(static_cast<ZREF>(reference), Splatters->GetRef());
    EXPECT_TRUE(Splatters->BaseGeom()->ChkEvents());
}

TEST_F(BloodSplattersTest, DisabledBloodDoesNotInspectCollisionOrTouchRenderer)
{
    SysInterface().m_bWantBlood = false;
    EXPECT_EQ(Splatters->CreateBloodSplatter(nullptr, 7, 10, true, true, false), 0u);
    EXPECT_EQ(Draw->Adds, 0u); EXPECT_EQ(Splatters->m_lWriteCount, 0u);
}

TEST_F(BloodSplattersTest, WallProjectionClampsSizeArmsSlideAndWritesSavedRecord)
{
    auto collision = Collision();
    EXPECT_EQ(Splatters->CreateBloodSplatter(&collision, 7, 1, true, true, false), 0u);
    EXPECT_EQ(Draw->Adds, 1u); EXPECT_EQ(Draw->Prim, 7u);
    EXPECT_EQ(Draw->Array, 0xFFFFFFFFu); EXPECT_TRUE(Draw->StoreUV);
    EXPECT_FLOAT_EQ(Draw->Width, 9); EXPECT_FLOAT_EQ(Draw->Height, 22.5f);
    EXPECT_FLOAT_EQ(Draw->UV[1], 0.5f); EXPECT_FLOAT_EQ(Draw->Rotation, 0);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[0], 0.5f);
    EXPECT_FLOAT_EQ(Splatters->m_fFadeDownSize[0], 15);
    EXPECT_FLOAT_EQ(Draw->Opacity, 0); EXPECT_EQ(Draw->Modifications, 1u);
    const auto& data = Splatters->m_MarkData[0];
    EXPECT_EQ(data.m_vStartPos, collision.lp); EXPECT_EQ(data.m_vDirAndLength, collision.ln);
    EXPECT_EQ(data.m_lSourcePrim, 7u); EXPECT_FLOAT_EQ(data.m_fSize, 15);
    EXPECT_FLOAT_EQ(data.m_fSlideCount, 0.5f);
    EXPECT_TRUE(data.m_bFadeDown); EXPECT_TRUE(data.m_bSlide); EXPECT_FALSE(data.m_bOverrideVisibility);
}

TEST_F(BloodSplattersTest, GroundProjectionIsSquareAndNeverArmsSlide)
{
    auto collision = Collision(false);
    Splatters->CreateBloodSplatter(&collision, 9, 40, false, true, true);
    EXPECT_FLOAT_EQ(Draw->Width, 30); EXPECT_FLOAT_EQ(Draw->Height, 30);
    for (float value : Draw->UV) EXPECT_FLOAT_EQ(value, 0);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[0], 0);
    EXPECT_FLOAT_EQ(Splatters->m_fFadeDownSize[0], 0);
    EXPECT_EQ(Draw->Modifications, 0u);
    EXPECT_TRUE(Splatters->m_MarkData[0].m_bOverrideVisibility);
}

TEST_F(BloodSplattersTest, SurfaceClassificationUsesReceiverRootTransform)
{
    auto collision = Collision();
    auto* parent = Make<ZSTDOBJ>();
    parent->BaseGeom()->m_mMat.Reset();
    auto& matrix = parent->BaseGeom()->m_mMat;
    matrix.XAxis() = ZVector3{1, 0, 0};
    matrix.YAxis() = ZVector3{0, 0, 1};
    matrix.ZAxis() = ZVector3{0, -1, 0};
    Receiver->BaseGeom()->m_pParent = parent->BaseGeom();
    Splatters->CreateBloodSplatter(&collision, 9, 40, false, true, true);
    EXPECT_FLOAT_EQ(Draw->Width, 30); EXPECT_FLOAT_EQ(Draw->Height, 30);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[0], 0);
}

TEST_F(BloodSplattersTest, WallThresholdUsesAbsoluteNormalYOnBothSides)
{
    for (float y : {0.29f, 0.31f, -0.29f, -0.31f})
    {
        auto collision = Collision();
        collision.vP2 = ZVector3{1, 0, 0};
        collision.vP3 = ZVector3{0, -std::sqrt(1.0f - y * y), y};
        Splatters->CreateBloodSplatter(&collision, 7, 40, false, false, true);
        EXPECT_FLOAT_EQ(Draw->Width, std::fabs(y) < 0.3f ? 24.0f : 30.0f);
        EXPECT_FLOAT_EQ(Draw->Height, std::fabs(y) < 0.3f ? 60.0f : 30.0f);
    }
}

TEST_F(BloodSplattersTest, SeeableSerializationKeepsSignedTimerAndDecalTypeIndependent)
{
    ZSeeable seeable;
    seeable.type = Vision::GROUNDDECAL;
    seeable.wTime = -1;
    seeable.wDecalType = 2;
    seeable.pos = ZVector3(1, 2, 3);
    SplatterStream stream;
    seeable.LoadSave(stream, true);
    EXPECT_EQ(stream.Names, (std::vector<std::string>{"type", "wTime", "wDecalType", "pos"}));
    EXPECT_EQ(stream.UShorts, (std::vector<uint16_t>{Vision::GROUNDDECAL, 2}));
    EXPECT_EQ(stream.Shorts, (std::vector<int16_t>{-1}));
    EXPECT_EQ(stream.Arrays, (std::vector<unsigned>{3}));
    EXPECT_EQ(stream.Floats, (std::vector<float>{1, 2, 3}));
}

TEST_F(BloodSplattersTest, BloodDecalsPreserveFiveMinuteLifetimeAndReuseOnlyAfterCellRemoval)
{
    SplatterVisibility visibility;
    auto& check = *visibility.Visible;
    Splatters->m_bMakeVisible = true;
    Splatters->m_fFade = 300;
    Splatters->m_fTimeBetweenVisibleMarks = 0;
    Splatters->m_fMinDistBetweenSeeables = -1;
    SysInterface().FrameTime.secs = 1024;
    auto collision = Collision(false);
    Splatters->CreateBloodSplatter(&collision, 7, 40, false, false, false);
    ASSERT_EQ(check.m_iNumSeeables, 1);
    auto& first = check.GetSeeable(0);
    ASSERT_TRUE(first.locator.IsValid());
    EXPECT_EQ(first.wTime, 18000);
    EXPECT_EQ(first.wDecalType, 2);
    const auto locator = first.locator;
    SysInterface().DeltaFrameTime = 300;
    check.PruneSeeableDecals();
    EXPECT_EQ(first.wTime, 0);
    ASSERT_TRUE(first.Exists());
    EXPECT_EQ(first.wDecalType, 2);
    ++SysInterface().FrameTime.secs;
    Splatters->CreateBloodSplatter(&collision, 7, 40, false, false, false);
    ASSERT_EQ(check.m_iNumSeeables, 2);
    ASSERT_EQ(check.m_Space.GetCell(locator).GetNumSeeables(), 2);
    EXPECT_EQ(check.GetSeeable(1).wTime, 18000);
    SysInterface().DeltaFrameTime = 1;
    check.PruneSeeableDecals();
    EXPECT_FALSE(first.Exists());
    EXPECT_EQ(check.GetSeeable(1).locator.GetCellIndex(), 0);
    EXPECT_EQ(check.m_Space.GetCell(locator).GetSeeableID(0), 1);
    ++SysInterface().FrameTime.secs;
    Splatters->CreateBloodSplatter(&collision, 7, 40, false, false, false);
    EXPECT_EQ(first.wTime, 18000);
    EXPECT_EQ(first.wDecalType, 2);
    const auto& cell = check.m_Space.GetCell(locator);
    ASSERT_EQ(cell.GetNumSeeables(), 2);
    EXPECT_EQ(cell.GetSeeableID(0), 1);
    EXPECT_EQ(cell.GetSeeableID(1), 0);
}

TEST_F(BloodSplattersTest, VisibilitySuppressionDoesNotConsumeIntervalTimestamp)
{
    Splatters->m_bMakeVisible = true;
    Splatters->m_fTimeBetweenVisibleMarks = 0.5f;
    SysInterface().FrameTime.secs = 1024;
    auto collision = Collision();
    Splatters->CreateBloodSplatter(&collision, 7, 40, false, false, true);
    EXPECT_EQ(Splatters->m_ttLastSeeableDecal.secs, 0);
    SysInterface().FrameTime.secs = 511;
    Splatters->CreateBloodSplatter(&collision, 7, 40, false, false, false);
    EXPECT_EQ(Splatters->m_ttLastSeeableDecal.secs, 0);
    EXPECT_EQ(Draw->Adds, 2u);
}

TEST_F(BloodSplattersTest, WallWithoutSlideDoesNotArmCallback)
{
    auto collision = Collision();
    Splatters->CreateBloodSplatter(&collision, 7, 80, false, false, true);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[0], 0);
    Splatters->RunMark(0);
    EXPECT_EQ(Draw->Callbacks, 0u);
}

TEST_F(BloodSplattersTest, FadeAddsLargeSplatBiasAndOnlyUpperClamps)
{
    Splatters->m_ProjectMarksIds[3] = 123;
    Splatters->m_fFadeDownSize[3] = 80;
    Splatters->FadeMark(3, 0.25f);
    EXPECT_EQ(Draw->ModifiedHandle, 123u); EXPECT_FLOAT_EQ(Draw->Opacity, 0.5f);
    Splatters->FadeMark(3, 0.95f); EXPECT_FLOAT_EQ(Draw->Opacity, 1);
    Splatters->m_fFadeDownSize[3] = 60;
    Splatters->FadeMark(3, -0.2f); EXPECT_FLOAT_EQ(Draw->Opacity, -0.2f);
}

TEST_F(BloodSplattersTest, RemoveClearsOnlyHandleAndSavedRecordPreservingReservedFlags)
{
    Splatters->m_ProjectMarksIds[2] = 222;
    auto& data = Splatters->m_MarkData[2];
    data.m_fSize = 45; data.m_fSlideCount = 0.5f; data.m_lSourcePrim = 8;
    data.m_bFadeDown = data.m_bSlide = data.m_bOverrideVisibility = true;
    data.m_ReservedFlags = 21;
    Splatters->m_fSlideCount[2] = 0.4f;
    Splatters->RemoveMark(2);
    EXPECT_EQ(Draw->Removed, 222u); EXPECT_EQ(Splatters->m_ProjectMarksIds[2], 0u);
    EXPECT_EQ(data.m_lSourcePrim, 0u); EXPECT_FLOAT_EQ(data.m_fSize, 0);
    EXPECT_FLOAT_EQ(data.m_fSlideCount, 0); EXPECT_EQ(data.m_ReservedFlags, 21u);
    EXPECT_FALSE(data.m_bFadeDown); EXPECT_FALSE(data.m_bSlide); EXPECT_FALSE(data.m_bOverrideVisibility);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[2], 0.4f);
}

TEST_F(BloodSplattersTest, FullRingRecyclesOldestThroughDerivedRemoval)
{
    Splatters->m_lNrActive = 31; Splatters->m_lReadCount = 31;
    Splatters->m_ActivePrims[31] = 7; Splatters->m_ProjectMarksIds[7] = 777;
    Splatters->m_MarkData[7].m_fSize = 90;
    EXPECT_EQ(Splatters->AddActive(), 7u);
    EXPECT_EQ(Draw->Removed, 777u); EXPECT_EQ(Splatters->m_lReadCount, 0u);
    EXPECT_FLOAT_EQ(Splatters->m_MarkData[7].m_fSize, 0);
}

TEST_F(BloodSplattersTest, RunHonorsPauseAndStrictSlideThreshold)
{
    Splatters->m_ProjectMarksIds[5] = 505;
    Splatters->m_fSlideCount[5] = 0.5f; EngineData().m_bPause = true;
    Splatters->RunMark(5); EXPECT_EQ(Draw->Callbacks, 0u);
    EngineData().m_bPause = false; Splatters->m_fSlideCount[5] = 0.01f;
    Splatters->RunMark(5); EXPECT_EQ(Draw->Callbacks, 0u);
    Splatters->m_fSlideCount[5] = 0.02f;
    Splatters->RunMark(5); EXPECT_EQ(Draw->Callbacks, 1u);
    EXPECT_EQ(Draw->CallbackHandle, 505u); EXPECT_EQ(Draw->CallbackMark, 5u);
    EXPECT_EQ(Draw->CallbackData, Splatters);
    ZDecalCallBack empty{0, nullptr};
    ASSERT_NE(Draw->Callback, nullptr);
    Draw->Callback(&empty, Draw->CallbackData, Draw->CallbackMark);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[5], 0.02f);
}

TEST_F(BloodSplattersTest, CallbackScalesOnlyVAndMarksRenderEntryForAttachUpdate)
{
    SplatterMesh mesh;
    SPrimMesh prim{}; uint32_t table[1]{3}; SPrimSubMesh submesh{2, 0, 0, 0};
    void* old1 = g_apPrimHandleToPointerTable[1];
    void* old2 = g_apPrimHandleToPointerTable[2];
    void* old3 = g_apPrimHandleToPointerTable[3];
    g_apPrimHandleToPointerTable[1] = &prim;
    g_apPrimHandleToPointerTable[2] = table;
    g_apPrimHandleToPointerTable[3] = &submesh;
    prim.lSubMeshTable = 2; mesh.m_hPrim.m_lHandleValue = 1;
    SplatterEntry entry;
    Draw->m_apRenderEntryLookup[1] = &entry; Receiver->BaseGeom()->m_lDrawId = 1;
    float uv[4]{2, 3, 4, 6};
    ZDecalCallBack::ZDecalCallBackEntries entries[]{{Receiver->BaseGeom(), uv, &mesh}};
    ZDecalCallBack callback{1, entries};
    Splatters->m_fSlideCount[0] = 0.5f; Splatters->m_fSlideFactor = 0.5f;
    Splatters->CallBack(&callback, 0);
    EXPECT_FLOAT_EQ(uv[0], 2); EXPECT_FLOAT_EQ(uv[2], 4);
    EXPECT_FLOAT_EQ(uv[1], 2.5f); EXPECT_FLOAT_EQ(uv[3], 5);
    EXPECT_FLOAT_EQ(mesh.UV[1], 2.5f);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[0], 0.25f);
    EXPECT_FLOAT_EQ(Splatters->m_MarkData[0].m_fSlideCount, 0.25f);
    EXPECT_EQ(mesh.Locks, 1u); EXPECT_EQ(mesh.Unlocks, 1u); EXPECT_EQ(mesh.Writes, 1u);
    EXPECT_NE(entry.m_lControl & ZRenderEntry::RE_ATTACH_UPDATE, 0);
    ZDecalCallBack::ZDecalCallBackEntries multiple[]{entries[0], entries[0]};
    ZDecalCallBack twoEntries{2, multiple};
    Splatters->CallBack(&twoEntries, 0);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[0], 0.0625f);
    EXPECT_FLOAT_EQ(Splatters->m_MarkData[0].m_fSlideCount, 0.0625f);
    EXPECT_EQ(mesh.Writes, 3u);
    entries[0].m_pStoredUV = nullptr;
    Splatters->CallBack(&callback, 0);
    EXPECT_EQ(mesh.Locks, 4u); EXPECT_EQ(mesh.Unlocks, 4u); EXPECT_EQ(mesh.Writes, 3u);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[0], 0.0625f);
    entries[0].m_pEditableMesh = nullptr;
    Splatters->CallBack(&callback, 0); EXPECT_EQ(mesh.Locks, 4u);
    Receiver->BaseGeom()->m_lDrawId = 0; Draw->m_apRenderEntryLookup[1] = nullptr;
    g_apPrimHandleToPointerTable[1] = old1;
    g_apPrimHandleToPointerTable[2] = old2;
    g_apPrimHandleToPointerTable[3] = old3;
}

TEST_F(BloodSplattersTest, FrameUpdateComputesExponentialFactorAndEmptyRestoreRunsOnce)
{
    SysInterface().DeltaFrameTime = 1.0f / 60.0f;
    Splatters->ClassFrameUpdate();
    EXPECT_NEAR(Splatters->m_fSlideFactor, 0.99f, 1e-6f);
    EXPECT_TRUE(Splatters->m_bMarksRestored); EXPECT_TRUE(Splatters->BaseGeom()->ChkEvents());
    SysInterface().DeltaFrameTime = 1.0f;
    Splatters->ClassFrameUpdate();
    EXPECT_NEAR(Splatters->m_fSlideFactor, std::pow(0.99f, 60), 1e-6f);
    EXPECT_EQ(Draw->Adds, 0u);
}

TEST_F(BloodSplattersTest, CollisionHelperPreservesLineAndUsesNativeStaticQuery)
{
    auto* room = InstallRoom(); room->Hit = false;
    COLI collision;
    EXPECT_FALSE(ZBloodSplatters::MakeBloodSplatterColiCheck({1, 2, 3}, {4, 5, 6}, collision));
    EXPECT_EQ(room->Checks, 1u);
    EXPECT_EQ(room->LastPosition, ZVector3(1, 2, 3)); EXPECT_EQ(room->LastDirection, ZVector3(4, 5, 6));
}

TEST_F(BloodSplattersTest, RestoreReallocatesSavedRecordsAndRestoresSlideCount)
{
    auto* room = InstallRoom();
    auto& saved = Splatters->m_MarkData[17];
    saved.m_vStartPos = ZVector3{1, 2, 3}; saved.m_vDirAndLength = ZVector3{0, -99, 0};
    saved.m_lSourcePrim = 9; saved.m_fSize = 80; saved.m_fSlideCount = 0.125f;
    saved.m_bFadeDown = true; saved.m_bSlide = true; saved.m_bOverrideVisibility = false;
    Splatters->RestoreBloodSplatters();
    EXPECT_EQ(room->Checks, 1u); EXPECT_EQ(Draw->Adds, 1u); EXPECT_EQ(Draw->Prim, 9u);
    EXPECT_FLOAT_EQ(Splatters->m_MarkData[17].m_fSize, 0);
    EXPECT_FLOAT_EQ(Splatters->m_MarkData[0].m_fSize, 80);
    EXPECT_FLOAT_EQ(Splatters->m_MarkData[0].m_fSlideCount, 0.125f);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[0], 0.125f);
    EXPECT_TRUE(Splatters->m_MarkData[0].m_bOverrideVisibility); EXPECT_TRUE(Splatters->m_bMarksRestored);
}

TEST_F(BloodSplattersTest, FailedRestoreCollisionDiscardsSavedRecord)
{
    auto* room = InstallRoom(); room->Hit = false;
    Splatters->m_MarkData[31].m_fSize = 40;
    Splatters->RestoreBloodSplatters();
    EXPECT_EQ(room->Checks, 1u); EXPECT_EQ(Draw->Adds, 0u);
    EXPECT_FLOAT_EQ(Splatters->m_MarkData[31].m_fSize, 0);
    EXPECT_TRUE(Splatters->m_bMarksRestored);
}

TEST_F(BloodSplattersTest, SerializationUsesNativeTokensRecordOrderAndVectorBoundaries)
{
    auto& data = Splatters->m_MarkData[0];
    data.m_vStartPos = ZVector3{1, 2, 3}; data.m_vDirAndLength = ZVector3{4, 5, 6};
    data.m_lSourcePrim = 123; data.m_fSize = 45; data.m_fSlideCount = 0.25f;
    data.m_bFadeDown = true; data.m_bSlide = false; data.m_bOverrideVisibility = true;
    SplatterStream stream;
    Splatters->LoadSave(stream, true);
    const auto begin = std::find(stream.Names.begin(), stream.Names.end(), "m_vStartPos");
    ASSERT_NE(begin, stream.Names.end());
    const char* names[]{"m_vStartPos", "m_vDirAndLength", "m_lSourcePrim", "m_fSize",
        "m_fSlideCount", "m_bFadeDown", "m_bSlide", "m_bOverrideVisibility"};
    ASSERT_EQ(stream.Names.end() - begin, 32 * 8);
    for (unsigned mark = 0; mark < 32; ++mark)
        for (unsigned field = 0; field < 8; ++field)
            EXPECT_EQ(begin[mark * 8 + field], names[field]);
    ASSERT_GE(stream.Arrays.size(), 64u);
    EXPECT_EQ(stream.Ends, stream.Arrays.size());
    for (auto it = stream.Arrays.end() - 64; it != stream.Arrays.end(); ++it) EXPECT_EQ(*it, 3u);
    ASSERT_GE(stream.Floats.size(), 32u * 8);
    auto values = stream.Floats.end() - 32 * 8;
    for (unsigned i = 0; i < 6; ++i) EXPECT_FLOAT_EQ(values[i], static_cast<float>(i + 1));
    EXPECT_FLOAT_EQ(values[6], 45); EXPECT_FLOAT_EQ(values[7], 0.25f);
    ASSERT_GE(stream.Bools.size(), 96u);
    auto bools = stream.Bools.end() - 96;
    EXPECT_TRUE(bools[0]); EXPECT_FALSE(bools[1]); EXPECT_TRUE(bools[2]);
}

TEST_F(BloodSplattersTest, LoadingExchangesPackedFlagsAndEnablesRestoreCall)
{
    SplatterStream stream(false);
    Splatters->LoadSave(stream, false);
    for (const auto& data : Splatters->m_MarkData)
    {
        EXPECT_TRUE(data.m_bFadeDown); EXPECT_TRUE(data.m_bSlide); EXPECT_TRUE(data.m_bOverrideVisibility);
    }
    EXPECT_TRUE(Splatters->BaseGeom()->ChkEvents());
    EXPECT_FALSE(Splatters->m_bMarksRestored);
}

TEST_F(ActorBloodSplattersTest, MissQueriesCollisionBeforeAccessingEitherObject)
{
    auto* room = InstallRoom();
    room->Hit = false;
    EXPECT_FALSE(Hitman::ZHM3Actor::CreateBloodSplatter(nullptr,
        {1, 2, 3}, {4, 5, 6}, 7, nullptr, 0, true));
    EXPECT_EQ(room->Checks, 1u);
    EXPECT_EQ(room->LastPosition, ZVector3(1, 2, 3));
    EXPECT_EQ(room->LastDirection, ZVector3(4, 5, 6));
    EXPECT_EQ(Draw->Adds, 0u);
}

TEST_F(ActorBloodSplattersTest, HitRoutesToSplattersWithFadeSlideAndUnmodifiedZeroPrimitive)
{
    auto* room = InstallRoom();
    auto* object = MakeHitObject();
    ASSERT_FALSE(object->IsDerivedFrom<ZPlayer>());
    object->IdQueries = 0;
    EXPECT_TRUE(Hitman::ZHM3Actor::CreateBloodSplatter(Splatters,
        {1, 2, 3}, {0, 0, -100}, 4, object, 0, true));
    EXPECT_EQ(room->Checks, 1u);
    EXPECT_EQ(Draw->Adds, 1u); EXPECT_EQ(Draw->Prim, 0u);
    EXPECT_EQ(object->LastBoneId, 4u);
    EXPECT_EQ(object->BoneQueries, 1u); EXPECT_EQ(object->VolumeQueries, 1u);
    EXPECT_EQ(object->IdQueries, 1u);
    const auto& data = Splatters->m_MarkData[0];
    EXPECT_FLOAT_EQ(data.m_fSize, 40.0f);
    EXPECT_EQ(data.m_lSourcePrim, 0u);
    EXPECT_EQ(data.m_vStartPos, ZVector3(1, 2, 3));
    EXPECT_EQ(data.m_vDirAndLength, ZVector3(0, 0, -100));
    EXPECT_TRUE(data.m_bFadeDown); EXPECT_TRUE(data.m_bSlide);
    EXPECT_FALSE(data.m_bOverrideVisibility);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[0], 0.5f);
    EXPECT_EQ(Draw->Modifications, 1u);
}

TEST_F(ActorBloodSplattersTest, AlternateFalseDisablesSlideWithoutDisablingFadeDown)
{
    InstallRoom();
    auto* object = MakeHitObject();
    EXPECT_TRUE(Hitman::ZHM3Actor::CreateBloodSplatter(Splatters,
        {0, 0, 0}, {0, -100, 0}, 4, object, 9, false));
    EXPECT_TRUE(Splatters->m_MarkData[0].m_bFadeDown);
    EXPECT_FALSE(Splatters->m_MarkData[0].m_bSlide);
    EXPECT_FLOAT_EQ(Splatters->m_fSlideCount[0], 0.0f);
    EXPECT_EQ(Draw->Modifications, 1u);
}

TEST_F(ActorBloodSplattersTest, PlayerIdentitySuppressesVisibilityIndependentlyOfAlternate)
{
    InstallRoom();
    auto* object = MakeHitObject();
    object->Player = true;
    Splatters->m_bMakeVisible = true;
    Splatters->m_fTimeBetweenVisibleMarks = 0.0f;
    SysInterface().FrameTime.secs = 1024;
    // A missing visibility controller is deliberately safe only on the native suppression path.
    for (bool alternate : {false, true})
    {
        EXPECT_TRUE(Hitman::ZHM3Actor::CreateBloodSplatter(Splatters,
            {0, 0, 0}, {0, -100, 0}, 4, object, 9, alternate));
        const auto& data = Splatters->m_MarkData[alternate ? 1 : 0];
        EXPECT_TRUE(data.m_bOverrideVisibility);
        EXPECT_EQ(static_cast<bool>(data.m_bSlide), alternate);
    }
    EXPECT_EQ(Splatters->m_ttLastSeeableDecal.secs, 0);
    EXPECT_EQ(object->IdQueries, 2u);
}

TEST_F(ActorBloodSplattersTest, BoneSevenMultiplierUsesLowByteBeforeSizeClamp)
{
    InstallRoom();
    auto* object = MakeHitObject();
    object->Volume = 156.0f;
    EXPECT_TRUE(Hitman::ZHM3Actor::CreateBloodSplatter(Splatters,
        {0, 0, 0}, {0, -100, 0}, 0x107, object, 9, true));
    EXPECT_EQ(object->LastBoneId, 7u);
    EXPECT_FLOAT_EQ(Splatters->m_MarkData[0].m_fSize, 20.0f);
}

TEST_F(ActorBloodSplattersTest, VolumeClampPrecedesQuadraticCollisionAttenuation)
{
    auto* room = InstallRoom();
    room->HitFraction = 0.5f;
    auto* object = MakeHitObject();
    object->Volume = 15600.0f;
    EXPECT_TRUE(Hitman::ZHM3Actor::CreateBloodSplatter(Splatters,
        {0, 0, 0}, {0, -100, 0}, 4, object, 9, false));
    EXPECT_FLOAT_EQ(Splatters->m_MarkData[0].m_fSize, 75.25f);
    EXPECT_FLOAT_EQ(Splatters->m_fFadeDownSize[0], 75.25f);
}

TEST_F(ActorBloodSplattersTest, SmallVolumeAndZeroHitFractionReachSplatterMinimumSize)
{
    auto* room = InstallRoom();
    auto* object = MakeHitObject();
    object->Volume = 0.0f;
    EXPECT_TRUE(Hitman::ZHM3Actor::CreateBloodSplatter(Splatters,
        {0, 0, 0}, {0, -100, 0}, 4, object, 9, false));
    EXPECT_FLOAT_EQ(Splatters->m_MarkData[0].m_fSize, 15.0f);
    object->Volume = 3120.0f;
    room->HitFraction = 0.0f;
    EXPECT_TRUE(Hitman::ZHM3Actor::CreateBloodSplatter(Splatters,
        {0, 0, 0}, {0, -100, 0}, 4, object, 9, false));
    EXPECT_FLOAT_EQ(Splatters->m_MarkData[1].m_fSize, 15.0f);
}

TEST_F(ActorBloodSplattersTest, DisabledBloodStillReportsCollisionHitAndQueriesBoneAndIdentity)
{
    auto* room = InstallRoom();
    auto* object = MakeHitObject();
    SysInterface().m_bWantBlood = false;
    EXPECT_TRUE(Hitman::ZHM3Actor::CreateBloodSplatter(Splatters,
        {0, 0, 0}, {0, -100, 0}, 4, object, 9, true));
    EXPECT_EQ(room->Checks, 1u);
    EXPECT_EQ(object->BoneQueries, 1u); EXPECT_EQ(object->VolumeQueries, 1u);
    EXPECT_EQ(object->IdQueries, 1u);
    EXPECT_EQ(Draw->Adds, 0u);
    EXPECT_EQ(Splatters->m_lWriteCount, 0u);
}
