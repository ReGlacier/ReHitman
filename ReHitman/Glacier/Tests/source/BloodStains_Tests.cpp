#include <Glacier/Geom/ZBloodStains.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBloodSpray.h>
#include <Glacier/Geom/ZBloodSplatters.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ExGeomData.h>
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
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace
{
    using namespace Glacier;

    struct StainProbe : ZBloodStains
    {
        using ZBloodStains::ZBloodStains;
        using ZBloodStains::RemoveMark;
        using ZBloodStains::RunMark;
        void CalcCenSize() override {}
    };

    struct StainDraw final : ZRenderDraw
    {
        uint32_t AddMark(const float*, const float*, uint32_t array, uint32_t prim,
            float width, float height, const float* uv, bool store, float rotation) override
        {
            Array = array; Prim = prim; Width = width; Height = height;
            StoreUV = store; Rotation = rotation;
            std::copy(uv, uv + 4, UV);
            ++Adds;
            return Fail ? 0 : 100 + Adds;
        }
        void ModifyMark(uint32_t, float) override { ++Modifications; }
        void RemoveMark(uint32_t handle) override { Removed = handle; }
        void SetMarkCallBack(uint32_t handle, DecalViewCallback_t callback, void* data, uint32_t mark) override
        {
            CallbackHandle = handle; Callback = callback; CallbackData = data;
            CallbackMark = mark; ++Callbacks;
        }
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override { ADD_FAILURE(); return nullptr; }
        unsigned Adds = 0, Callbacks = 0, Modifications = 0;
        uint32_t Array = 0, Prim = 0, Removed = 0, CallbackHandle = 0, CallbackMark = 0;
        float Width = 0, Height = 0, Rotation = 0, UV[4]{};
        bool StoreUV = false, Fail = false;
        DecalViewCallback_t Callback = nullptr;
        void* CallbackData = nullptr;
    };

    struct StainWindow final : ZRender
    {
        StainWindow() : ZRender(0, nullptr) {}
        ZRenderDrawBase* GetDrawBase() override { return Draw; }
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
        StainDraw* Draw = nullptr;
    };

    struct StainRoom final : ZROOM
    {
        using ZROOM::ZROOM;
        bool ChkLineColi(COLI* collision, eGlobalTreeType tree, int32_t control,
            int32_t type, bool checkStatic, bool checkDynamic) override
        {
            EXPECT_EQ(tree, GT_StdObjs); EXPECT_EQ(control, 3); EXPECT_EQ(type, -1);
            EXPECT_TRUE(checkStatic); EXPECT_FALSE(checkDynamic);
            LastPosition = collision->lp; LastDirection = collision->ln; ++Checks;
            collision->ColiRef = Receiver;
            collision->cp = collision->lp;
            collision->t = 1;
            collision->vP1 = ZVector3{0, 0, 0};
            collision->vP2 = ZVector3{0, 1, 0};
            collision->vP3 = ZVector3{1, 0, 0};
            return Hit;
        }
        bool Hit = true;
        ZREF Receiver = 0;
        unsigned Checks = 0;
        ZVector3 LastPosition, LastDirection;
    };

    struct StainEntry final : ZRenderEntry
    {
        StainEntry()
        {
            m_lControl = 0; m_lEntryListsMask = 0; m_lNumRenderEntryInstances = 0;
            m_pRenderEntryInstances = m_RenderEntryInstanceTable;
        }
        RENDERENTRY_BASETYPE GetType() const override { return RT_GEOM; }
    };

    struct StainMesh final : ZPrimAccessMesh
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
            std::copy(uv, uv + 4, UV);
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

    struct StainStream final : IOutputSerializerStream
    {
        explicit StainStream(bool saving = true)
            : IOutputSerializerStream(TYPE_Tags, CONTENT_SimpleRepack), Saving(saving) {}
        ~StainStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override {}
        void ExchangeContainer(ZToken, unsigned int*) override {}
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override
        {
            Names.emplace_back(name ? name : "");
            return ZToken(static_cast<int32_t>(Names.size()));
        }
        void BeginArray(ZToken, unsigned int count) override { Arrays.push_back(count); }
        void EndArray() override { ++Ends; }
        void ExchangeHeader(ZToken, EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override {}
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override {}
        void ExchangeData(void*, const ZEnumInfo*) override {}
        void ExchangeData(zstring&) override {}
        void ExchangeData(const char*&) override {}
        void ExchangeData(double&) override {}
        void ExchangeData(float& value) override
        {
            Floats.push_back(value);
            if (!Saving && LoadValues && !Names.empty() && Names.back().find("m_") == 0)
                value = 2.5f;
        }
        void ExchangeData(uint8_t&) override {}
        void ExchangeData(int8_t&) override {}
        void ExchangeData(uint16_t&) override {}
        void ExchangeData(int16_t&) override {}
        void ExchangeData(uint32_t& value) override
        {
            UInts.push_back(value);
            if (!Saving && LoadValues) value = 700 + static_cast<uint32_t>(UInts.size());
        }
        void ExchangeData(int32_t&) override {}
        void ExchangeData(bool& value) override
        {
            Bools.push_back(value);
            if (!Saving && LoadValues && !Names.empty() && Names.back() == "m_bOverrideVisibility")
                value = true;
        }
        bool Saving, LoadValues = false;
        unsigned Ends = 0;
        std::vector<std::string> Names;
        std::vector<unsigned> Arrays;
        std::vector<EPropertyType> Types;
        std::vector<float> Floats;
        std::vector<uint32_t> UInts;
        std::vector<bool> Bools;
    };

    ZFactory<ZGEOM>::ProducerData* StainClassByName()
    {
        auto& factory = ZGEOM::GetFactory();
        for (auto it = factory.Begin(); it != factory.End(); ++it)
            if (it->m_szClassInfoName && std::strcmp(it->m_szClassInfoName, "ZBloodStains") == 0)
                return *it;
        return nullptr;
    }

    template <typename T>
    const RTP::cNode* StainProperty(const RTP::cNode* node, unsigned offset,
        RTP::tVirtualTable<RTP::ZDataProperty<T>>* table)
    {
        EXPECT_NE(node, nullptr);
        if (!node) return nullptr;
        const auto* property = reinterpret_cast<const RTP::ZDataProperty<T>*>(node);
        EXPECT_EQ(node->m_Name, nullptr); EXPECT_EQ(node->m_Filter, 1u);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), offset);
        EXPECT_EQ(property->m_VirtualTable, table);
        return node->m_Next;
    }

    class BloodStainsTest : public Tests::EngineFixture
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
            Draw = ZUniMemory::New<StainDraw>();
            Window = ZUniMemory::New<StainWindow>();
            Window->Draw = Draw;
            Stains = Make<StainProbe>();
            Receiver = Make<ZSTDOBJ>();
            Receiver->BaseGeom()->m_mMat.Reset();
            Stains->m_bMakeVisible = false;
            // Runtime arrays are not constructor defaults in PC; initialize test inputs explicitly.
            std::fill_n(Stains->m_fRunFrameTime, 32, 0.0f);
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
            auto* geom = ZUniMemory::New<T>("stain test", base);
            Objects[Count++] = geom;
            return geom;
        }
        COLI Collision()
        {
            COLI collision;
            collision.lp = ZVector3{1, 2, 3}; collision.ln = ZVector3{0, -200, 0};
            collision.cp = ZVector3{1, 0, 3}; collision.ColiRef = Receiver->GetRef();
            collision.vP1 = ZVector3{0, 0, 0}; collision.vP2 = ZVector3{0, 1, 0};
            collision.vP3 = ZVector3{1, 0, 0};
            return collision;
        }
        StainRoom* InstallRoom()
        {
            auto* room = Make<StainRoom>();
            room->Receiver = Receiver->GetRef();
            EngineData().m_pRoot = room;
            return room;
        }
        ZEventBase* ClassCall()
        {
            if (!Stains->m_pExData) return nullptr;
            ZGeomEventListBuffers::ValueRun run{};
            Stains->m_pExData->_Events.InitValueRun(run);
            while (!run.m_bFin)
            {
                auto* event = ZEventBase::RefToPtr(Stains->m_pExData->_Events.GetValueFromValueRun(run));
                if (event && event->m_ClassCall) return event;
                Stains->m_pExData->_Events.NextValueRun(run);
            }
            return nullptr;
        }
        StainProbe* Stains = nullptr;
        ZSTDOBJ* Receiver = nullptr;
        StainDraw* Draw = nullptr;
        StainWindow* Window = nullptr;
        ZGEOM* Objects[16]{};
        unsigned Count = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };
}

TEST(BloodStainsMetadata, RuntimeClassTableFindsNameAndNumericFactoryWithNativeParent)
{
    auto* named = StainClassByName();
    ASSERT_NE(named, nullptr) << "Missing runtime class-table registration for ZBloodStains";
    EXPECT_EQ(ZGEOM::GetFactory().Find(0x2000EFu), named);
    EXPECT_EQ(named->m_lType, 0x2000EFu);
    EXPECT_EQ(named->Size(), 0x68Cu);
    EXPECT_FALSE(named->m_bResourceLinked);
    EXPECT_STREQ(named->ParentClass(), "ZSTDOBJ");
    EXPECT_EQ(named, ZBloodStains::m_OldClassInfo);
    EXPECT_NE(named->m_pCreator, nullptr);
    EXPECT_NE(named->m_pSetTypeIDAndMask, nullptr);
    EXPECT_EQ(named->m_pClassId, &ZBloodStains::m_Id);
    EXPECT_EQ(named->m_pMaskId, &ZBloodStains::m_Mask);
    EXPECT_EQ(ZBloodStains::m_TypeId, 0x2000EFu);
    EXPECT_STREQ(ZBloodStains::FactoryName, "ZBloodStains");
    EXPECT_EQ(sizeof(ZBloodStains), 0x68Cu);
    EXPECT_EQ(sizeof(ZBloodStains::SBloodStainData), 0x1Cu);
    EXPECT_EQ(offsetof(ZBloodStains, m_PreCalcPrims), 0x60Cu);
}

TEST(BloodStainsMetadata, SevenAnonymousPropertiesMatchPcTypesOrderAndOffsets)
{
    EXPECT_EQ(ZBloodStains::Info.Name, nullptr);
    EXPECT_EQ(ZBloodStains::Info.Super, &ZSTDOBJ::Info);
    const auto* node = ZBloodStains::Info.First;
    node = StainProperty<uint32_t>(node, 0x10, &RTP::VirtualTables::Data_uint);
    node = StainProperty<float>(node, 0x1C, &RTP::VirtualTables::Data_float);
    node = StainProperty<float>(node, 0x20, &RTP::VirtualTables::Data_float);
    node = StainProperty<uint32_t[32]>(node, 0x608, &RTP::VirtualTables::Data_uint_32);
    node = StainProperty<bool>(node, 0x24, &RTP::VirtualTables::Data_bool);
    node = StainProperty<float>(node, 0x28, &RTP::VirtualTables::Data_float);
    node = StainProperty<float>(node, 0x2C, &RTP::VirtualTables::Data_float);
    EXPECT_EQ(node, nullptr);
}

TEST_F(BloodStainsTest, ConstructorWiresEmbeddedArraysAndClearsEverySavedRecord)
{
    EXPECT_EQ(Stains->m_pProjectMarksIds, Stains->m_ProjectMarksIds);
    EXPECT_EQ(Stains->m_pActivePrims, Stains->m_ActivePrims);
    EXPECT_EQ(Stains->m_pRemovePrims, Stains->m_RemovePrims);
    EXPECT_EQ(Stains->m_pStartFrame, Stains->m_StartFrame);
    EXPECT_EQ(Stains->m_PrimsArray, Stains->m_PreCalcPrims);
    EXPECT_EQ(Stains->m_lMaxNrMarks, 32u); EXPECT_EQ(Stains->m_lMaxNrMarksTypes, 1u);
    EXPECT_EQ(Stains->m_lMaxPersistentMarks, 24u);
    EXPECT_TRUE(Stains->m_bStoreUV); EXPECT_FALSE(Stains->m_bMarksRestored);
    for (const auto& data : Stains->m_MarkData)
    {
        EXPECT_EQ(data.lp, ZVector3(0, 0, 0)); EXPECT_EQ(data.lPrim, 0u);
        EXPECT_FLOAT_EQ(data.fSize, 0); EXPECT_FLOAT_EQ(data.fRunTime, 0);
        EXPECT_EQ(data.lFlags & 1u, 0u);
    }
    EXPECT_EQ(&Stains->GetProperties(), &ZBloodStains::Info);
    EXPECT_EQ(Stains->GetOldClassInfo(), ZBloodStains::m_OldClassInfo);
    uint32_t id = 0, mask = 0;
    Stains->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, Stains->GetObjectId()); EXPECT_EQ(id, ZBloodStains::m_Id);
    EXPECT_EQ(mask, ZBloodStains::m_Mask);
}

TEST_F(BloodStainsTest, NameResolvedNonResourceClassAllocatesAndDeletesThroughNativeFactory)
{
    const auto* info = StainClassByName();
    ASSERT_NE(info, nullptr);
    // Scene loading resolves the compiled type through GetGeomClassInfo before allocation.
    EXPECT_EQ(EngineData().GetGeomClassInfo(0x2000EFu), info);
    for (unsigned cycle = 0; cycle < 2; ++cycle)
    {
        auto* base = EngineData().m_pGeomBuffer->AllocGeom("stain factory", info->Type(), nullptr);
        ASSERT_NE(base, nullptr);
        auto* geom = base->GetGeom();
        ASSERT_NE(geom, nullptr);
        auto* stain = dynamic_cast<ZBloodStains*>(geom);
        EXPECT_NE(stain, nullptr);
        if (stain)
        {
            EXPECT_EQ(stain->GetOldClassInfo(), info);
            EXPECT_EQ(stain->m_PrimsArray, stain->m_PreCalcPrims);
            EXPECT_EQ(stain->m_pProjectMarksIds, stain->m_ProjectMarksIds);
            EXPECT_EQ(stain->m_pActivePrims, stain->m_ActivePrims);
            EXPECT_EQ(stain->m_pRemovePrims, stain->m_RemovePrims);
            EXPECT_EQ(stain->m_pStartFrame, stain->m_StartFrame);
            EXPECT_EQ(stain->m_lMaxNrMarks, 32u);
            EXPECT_FALSE(stain->m_bMarksRestored);
        }
        geom->Delete();
    }
}

TEST_F(BloodStainsTest, SceneLoaderResolvesAllThreeBloodClassesToDistinctNativeRegistrations)
{
    struct BloodClass
    {
        uint32_t Type;
        const char* Name;
        uint32_t Size;
        const ZGEOMCLASSINFO* Info;
    };
    const BloodClass classes[]{
        {0x2000EDu, "ZBloodSpray", 0xEB4u, ZBloodSpray::m_OldClassInfo},
        {0x2000EFu, "ZBloodStains", 0x68Cu, ZBloodStains::m_OldClassInfo},
        {0x2000F1u, "ZBloodSplatters", 0x88Cu, ZBloodSplatters::m_OldClassInfo}};
    for (const auto& entry : classes)
    {
        SCOPED_TRACE(entry.Name);
        const auto* info = EngineData().GetGeomClassInfo(entry.Type);
        ASSERT_NE(info, nullptr);
        EXPECT_EQ(info, entry.Info);
        EXPECT_EQ(info->Type(), entry.Type);
        EXPECT_EQ(info->Size(), entry.Size);
        EXPECT_STREQ(info->ClassInfoName(), entry.Name);
        EXPECT_STREQ(info->ParentClass(), "ZSTDOBJ");
    }
    EXPECT_NE(classes[0].Info, classes[1].Info);
    EXPECT_NE(classes[1].Info, classes[2].Info);
    EXPECT_NE(classes[0].Info, classes[2].Info);
}

TEST_F(BloodStainsTest, PrimitivePropertyLoadsAll32UIntsIntoEmbeddedStorage)
{
    auto* node = ZBloodStains::Info.First;
    for (unsigned i = 0; i < 3; ++i) { ASSERT_NE(node, nullptr); node = node->m_Next; }
    ASSERT_NE(node, nullptr);
    auto* property = reinterpret_cast<RTP::ZDataProperty<uint32_t[32]>*>(node);
    ASSERT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_uint_32);
    std::fill_n(Stains->m_PreCalcPrims, 32, 0u);
    StainStream stream(false); stream.LoadValues = true;
    property->m_VirtualTable->Load(property, stream, *Stains);
    ASSERT_EQ(stream.Arrays.size(), 1u); EXPECT_EQ(stream.Arrays[0], 32u);
    EXPECT_EQ(stream.Ends, 1u); EXPECT_EQ(stream.UInts.size(), 32u);
    ASSERT_EQ(stream.Types.size(), 32u);
    for (auto type : stream.Types) EXPECT_EQ(type, ISerializerStream::PT_UInt32);
    for (unsigned i = 0; i < 32; ++i) EXPECT_EQ(Stains->m_PreCalcPrims[i], 701u + i);
    EXPECT_EQ(Stains->m_PrimsArray, Stains->m_PreCalcPrims);
    EXPECT_FALSE(Stains->m_bMarksRestored);
}

TEST_F(BloodStainsTest, ClassInitPublishesOwnReferenceAndEnablesFrameClassCall)
{
    EngineData().GetSceneCom()->SetVal("rBloodStains", Receiver->GetRef(), CCOM_TYPE_GEOMREF);
    Stains->ClassInit();
    int reference = 0;
    EngineData().GetSceneCom()->GetVal("rBloodStains", &reference);
    EXPECT_EQ(static_cast<ZREF>(reference), Stains->GetRef());
    auto* event = ClassCall(); ASSERT_NE(event, nullptr);
    EXPECT_NE(event->m_lRoutCases & 16u, 0u);
    EXPECT_EQ(event->m_pBaseGeom, Stains);
}

TEST_F(BloodStainsTest, DownwardHelperReturnsCollisionBoolIndependentlyOfHitReference)
{
    auto* room = InstallRoom();
    const float position[]{7, 8, 9}; COLI collision;
    room->Receiver = 0;
    EXPECT_TRUE(ZBloodStains::MakeBloodStainColiCheck(position, collision));
    EXPECT_EQ(collision.ColiRef, 0u);
    room->Hit = false; room->Receiver = Receiver->GetRef();
    EXPECT_FALSE(ZBloodStains::MakeBloodStainColiCheck(position, collision));
    EXPECT_EQ(collision.ColiRef, Receiver->GetRef());
    EXPECT_EQ(room->Checks, 2u);
    EXPECT_EQ(room->LastPosition, ZVector3(7, 8, 9));
    EXPECT_EQ(room->LastDirection, ZVector3(0, -200, 0));
}

TEST_F(BloodStainsTest, DisabledBloodReturnsBeforeReadingCollisionOrCallingRenderer)
{
    SysInterface().m_bWantBlood = false;
    EXPECT_EQ(Stains->CreateBloodStain(nullptr, 9, 12), 0u);
    EXPECT_EQ(Draw->Adds, 0u); EXPECT_EQ(Draw->Callbacks, 0u);
    EXPECT_EQ(Stains->m_lWriteCount, 0u); EXPECT_EQ(Stains->m_lNrActive, 0u);
}

TEST_F(BloodStainsTest, CreationIsSquareStoresOriginalOriginAndArmsTypedCallback)
{
    const auto collision = Collision();
    Stains->m_MarkData[0].lFlags = 0xA4;
    EXPECT_EQ(Stains->CreateBloodStain(&collision, 9, 42, true), 0u);
    EXPECT_EQ(Draw->Adds, 1u); EXPECT_EQ(Draw->Prim, 9u); EXPECT_EQ(Draw->Array, 0xFFFFFFFFu);
    EXPECT_FLOAT_EQ(Draw->Width, 42); EXPECT_FLOAT_EQ(Draw->Height, 42);
    for (float uv : Draw->UV) EXPECT_FLOAT_EQ(uv, 0);
    EXPECT_FLOAT_EQ(Draw->Rotation, 0); EXPECT_TRUE(Draw->StoreUV);
    EXPECT_EQ(Draw->Modifications, 0u);
    EXPECT_EQ(Draw->Callbacks, 1u); EXPECT_EQ(Draw->CallbackHandle, 101u);
    EXPECT_EQ(Draw->CallbackMark, 0u); EXPECT_EQ(Draw->CallbackData, Stains);
    ASSERT_NE(Draw->Callback, nullptr);
    ZDecalCallBack empty{0, nullptr};
    Draw->Callback(&empty, Draw->CallbackData, Draw->CallbackMark);
    const auto& saved = Stains->m_MarkData[0];
    EXPECT_EQ(saved.lp, collision.lp); EXPECT_NE(saved.lp, collision.cp);
    EXPECT_EQ(saved.lPrim, 9u); EXPECT_FLOAT_EQ(saved.fSize, 42);
    EXPECT_FLOAT_EQ(saved.fRunTime, 15); EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[0], 15);
    EXPECT_EQ(saved.lFlags, 0xA5u);
}

TEST_F(BloodStainsTest, CreationArmsReusedMarkAtOldWriteSlotAcrossRingWrap)
{
    const auto collision = Collision();
    Stains->m_lWriteCount = 31; Stains->m_lReadCount = 31;
    Stains->m_lNrRemove = 1; Stains->m_RemovePrims[0] = 7;
    Stains->m_fRunFrameTime[31] = 4;
    EXPECT_EQ(Stains->CreateBloodStain(&collision, 3, 20), 7u);
    EXPECT_EQ(Stains->m_ActivePrims[31], 7u); EXPECT_EQ(Stains->m_lWriteCount, 0u);
    EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[7], 15);
    EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[31], 4);
    EXPECT_FLOAT_EQ(Stains->m_MarkData[7].fRunTime, 15);
    EXPECT_EQ(Draw->CallbackMark, 7u);
}

TEST_F(BloodStainsTest, FailedRendererAllocationDoesNotCorruptSavedRecordsOrAdvanceRing)
{
    const auto collision = Collision(); Draw->Fail = true;
    Stains->m_MarkData[31].fSize = 91; Stains->m_MarkData[0].lPrim = 123;
    EXPECT_EQ(Stains->CreateBloodStain(&collision, 9, 42), std::numeric_limits<uint32_t>::max());
    EXPECT_EQ(Draw->Callbacks, 0u); EXPECT_EQ(Stains->m_lWriteCount, 0u);
    EXPECT_EQ(Stains->m_lNrActive, 0u); EXPECT_FLOAT_EQ(Stains->m_MarkData[31].fSize, 91);
    EXPECT_EQ(Stains->m_MarkData[0].lPrim, 123u);
}

TEST_F(BloodStainsTest, VisibilityOverrideStillConsumesNativeSeeableInterval)
{
    const auto collision = Collision();
    Stains->m_bMakeVisible = true; Stains->m_fTimeBetweenVisibleMarks = 1;
    SysInterface().FrameTime.secs = 2048;
    Stains->CreateBloodStain(&collision, 1, 10, true);
    EXPECT_EQ(Stains->m_ttLastSeeableDecal.secs, 2048);
    EXPECT_EQ(Stains->m_MarkData[0].lFlags & 1u, 1u);
    SysInterface().FrameTime.secs = 2560;
    Stains->CreateBloodStain(&collision, 1, 10, false);
    EXPECT_EQ(Stains->m_ttLastSeeableDecal.secs, 2048);
    EXPECT_EQ(Stains->m_MarkData[1].lFlags & 1u, 0u);
}

TEST_F(BloodStainsTest, RemovalClearsOnlySelectedSavedRecordAndPreservesReservedFlagsAndRuntime)
{
    auto& data = Stains->m_MarkData[7];
    data.lp = ZVector3{1, 2, 3}; data.lPrim = 8; data.fSize = 9; data.fRunTime = 10; data.lFlags = 0xA5;
    Stains->m_ProjectMarksIds[7] = 707; Stains->m_fRunFrameTime[7] = 10;
    Stains->m_MarkData[8].fSize = 88;
    Stains->RemoveMark(7);
    EXPECT_EQ(Draw->Removed, 707u); EXPECT_EQ(Stains->m_ProjectMarksIds[7], 0u);
    EXPECT_EQ(data.lp, ZVector3(0, 0, 0)); EXPECT_EQ(data.lPrim, 0u);
    EXPECT_FLOAT_EQ(data.fSize, 0); EXPECT_FLOAT_EQ(data.fRunTime, 0);
    EXPECT_EQ(data.lFlags, 0xA4u); EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[7], 10);
    EXPECT_FLOAT_EQ(Stains->m_MarkData[8].fSize, 88);
}

TEST_F(BloodStainsTest, RunSkipsPauseZeroAndNegativeTimesWithoutMirroringSavedData)
{
    SysInterface().DeltaFrameTime = 1;
    Stains->m_fRunFrameTime[5] = 3; Stains->m_MarkData[5].fRunTime = 99;
    EngineData().m_bPause = true; Stains->RunMark(5);
    EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[5], 3);
    EngineData().m_bPause = false;
    for (float time : {0.0f, -1.0f})
    {
        Stains->m_fRunFrameTime[5] = time; Stains->RunMark(5);
        EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[5], time);
    }
    EXPECT_EQ(Draw->Callbacks, 0u); EXPECT_FLOAT_EQ(Stains->m_MarkData[5].fRunTime, 99);
}

TEST_F(BloodStainsTest, RunMirrorsTimeAndRegistersCallbackOnFinalClampedFrame)
{
    Stains->m_ProjectMarksIds[5] = 505; Stains->m_fRunFrameTime[5] = 2;
    SysInterface().DeltaFrameTime = 0.5f; Stains->RunMark(5);
    EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[5], 1.5f);
    EXPECT_FLOAT_EQ(Stains->m_MarkData[5].fRunTime, 1.5f);
    SysInterface().DeltaFrameTime = 3; Stains->RunMark(5);
    EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[5], 0); EXPECT_FLOAT_EQ(Stains->m_MarkData[5].fRunTime, 0);
    EXPECT_EQ(Draw->Callbacks, 2u); EXPECT_EQ(Draw->CallbackHandle, 505u);
    EXPECT_EQ(Draw->CallbackMark, 5u); EXPECT_EQ(Draw->CallbackData, Stains);
    Stains->RunMark(5); EXPECT_EQ(Draw->Callbacks, 2u);
}

TEST_F(BloodStainsTest, CallbackScalesBothAxesAroundHalfWithoutMutatingOriginalUVs)
{
    StainMesh mesh; StainEntry entry;
    SPrimMesh prim{}; uint32_t table[]{3}; SPrimSubMesh submesh{2, 0, 0, 0};
    void* previous[]{g_apPrimHandleToPointerTable[1], g_apPrimHandleToPointerTable[2], g_apPrimHandleToPointerTable[3]};
    g_apPrimHandleToPointerTable[1] = &prim; g_apPrimHandleToPointerTable[2] = table;
    g_apPrimHandleToPointerTable[3] = &submesh;
    prim.lSubMeshTable = 2; mesh.m_hPrim.m_lHandleValue = 1;
    Draw->m_apRenderEntryLookup[1] = &entry; Receiver->BaseGeom()->m_lDrawId = 1;
    float uv[]{0, 0.25f, 0.75f, 1};
    ZDecalCallBack::ZDecalCallBackEntries entries[]{{Receiver->BaseGeom(), uv, &mesh}};
    ZDecalCallBack callback{1, entries};
    const float times[]{15, 7.5f, 0};
    const float scales[]{11, 1.625f, 1};
    for (unsigned sample = 0; sample < 3; ++sample)
    {
        Stains->m_fRunFrameTime[0] = times[sample];
        Stains->CallBack(&callback, 0);
        for (unsigned i = 0; i < 4; ++i)
            EXPECT_NEAR(mesh.UV[i], (uv[i] - 0.5f) * scales[sample] + 0.5f, 1e-5f);
        EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[0], times[sample]);
    }
    EXPECT_FLOAT_EQ(uv[0], 0); EXPECT_FLOAT_EQ(uv[1], 0.25f);
    EXPECT_FLOAT_EQ(uv[2], 0.75f); EXPECT_FLOAT_EQ(uv[3], 1);
    EXPECT_EQ(mesh.Locks, 3u); EXPECT_EQ(mesh.Unlocks, 3u); EXPECT_EQ(mesh.Writes, 3u);
    EXPECT_NE(entry.m_lControl & ZRenderEntry::RE_ATTACH_UPDATE, 0);
    entries[0].m_pStoredUV = nullptr; Stains->CallBack(&callback, 0);
    EXPECT_EQ(mesh.Locks, 4u); EXPECT_EQ(mesh.Unlocks, 4u); EXPECT_EQ(mesh.Writes, 3u);
    entries[0].m_pEditableMesh = nullptr; Stains->CallBack(&callback, 0);
    EXPECT_EQ(mesh.Locks, 4u);
    ZDecalCallBack empty{0, nullptr}; Stains->CallBack(&empty, 0);
    Receiver->BaseGeom()->m_lDrawId = 0; Draw->m_apRenderEntryLookup[1] = nullptr;
    for (unsigned i = 0; i < 3; ++i) g_apPrimHandleToPointerTable[i + 1] = previous[i];
}

TEST_F(BloodStainsTest, RestoreSnapshotsBeforeReindexingAndForcesVisibilityOverride)
{
    auto* room = InstallRoom();
    Stains->m_MarkData[17] = {ZVector3{1, 2, 3}, 9, 80, 4, 0};
    Stains->m_MarkData[31] = {ZVector3{4, 5, 6}, 10, 90, 7, 0};
    Stains->RestoreBloodStains();
    EXPECT_EQ(room->Checks, 2u); EXPECT_EQ(Draw->Adds, 2u);
    EXPECT_EQ(room->LastDirection, ZVector3(0, -200, 0));
    EXPECT_EQ(Stains->m_MarkData[0].lPrim, 9u); EXPECT_EQ(Stains->m_MarkData[1].lPrim, 10u);
    EXPECT_FLOAT_EQ(Stains->m_MarkData[0].fSize, 80); EXPECT_FLOAT_EQ(Stains->m_MarkData[1].fSize, 90);
    EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[0], 4); EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[1], 7);
    EXPECT_FLOAT_EQ(Stains->m_MarkData[0].fRunTime, 4); EXPECT_FLOAT_EQ(Stains->m_MarkData[1].fRunTime, 7);
    EXPECT_EQ(Stains->m_MarkData[0].lFlags & 1u, 1u); EXPECT_EQ(Stains->m_MarkData[1].lFlags & 1u, 1u);
    EXPECT_FLOAT_EQ(Stains->m_MarkData[17].fSize, 0); EXPECT_FLOAT_EQ(Stains->m_MarkData[31].fSize, 0);
    EXPECT_TRUE(Stains->m_bMarksRestored);
}

TEST_F(BloodStainsTest, RestoreDiscardsMissesAndIgnoresNonpositiveSizes)
{
    auto* room = InstallRoom(); room->Hit = false;
    Stains->m_MarkData[3].fSize = -10; Stains->m_MarkData[31].fSize = 40;
    Stains->RestoreBloodStains();
    EXPECT_EQ(room->Checks, 1u); EXPECT_EQ(Draw->Adds, 0u);
    EXPECT_FLOAT_EQ(Stains->m_MarkData[3].fSize, 0); EXPECT_FLOAT_EQ(Stains->m_MarkData[31].fSize, 0);
    EXPECT_TRUE(Stains->m_bMarksRestored);
}

TEST_F(BloodStainsTest, RestoreKeepsFrameUpdatesEnabledButClearsRunWhilePaused)
{
    Stains->EnableClassCall(16 | 256);
    auto* event = ClassCall(); ASSERT_NE(event, nullptr);
    EXPECT_NE(event->m_lRoutCases & 256u, 0u);
    Stains->RestoreBloodStains();
    EXPECT_EQ(ClassCall(), event);
    // PC 0x4F6700 calls 0x4E14E0(false): activate, not DeactivateFrameUpdate.
    EXPECT_NE(event->m_lRoutCases & 16u, 0u);
    EXPECT_EQ(event->m_lRoutCases & 256u, 0u);
}

TEST_F(BloodStainsTest, FrameRunsActiveMarksBeforeOneShotRestoration)
{
    auto* room = InstallRoom();
    const auto collision = Collision();
    Stains->CreateBloodStain(&collision, 2, 20);
    SysInterface().DeltaFrameTime = 1;
    Stains->ClassFrameUpdate();
    EXPECT_TRUE(Stains->m_bMarksRestored);
    EXPECT_EQ(room->Checks, 1u); EXPECT_EQ(Draw->Adds, 2u);
    EXPECT_FLOAT_EQ(Stains->m_MarkData[1].fRunTime, 14);
    Stains->ClassFrameUpdate();
    EXPECT_EQ(room->Checks, 1u); EXPECT_EQ(Draw->Adds, 2u);
    EXPECT_FLOAT_EQ(Stains->m_fRunFrameTime[1], 13);
}

TEST_F(BloodStainsTest, SaveUsesExactly32AnonymousRecordsWithNativeTokensAndVectorBoundaries)
{
    Stains->m_MarkData[0] = {ZVector3{1, 2, 3}, 123, 45, 6, 0xA5};
    Stains->m_fRunFrameTime[0] = 6;
    StainStream stream; Stains->LoadSave(stream, true);
    const auto begin = std::find(stream.Names.begin(), stream.Names.end(), "m_vPos");
    ASSERT_NE(begin, stream.Names.end());
    const char* names[]{"m_vPos", "m_lSourcePrim", "m_fSize", "m_fRunFrameTime", "m_bOverrideVisibility"};
    ASSERT_EQ(stream.Names.end() - begin, 32 * 5);
    for (unsigned mark = 0; mark < 32; ++mark)
        for (unsigned field = 0; field < 5; ++field) EXPECT_EQ(begin[mark * 5 + field], names[field]);
    ASSERT_GE(stream.Arrays.size(), 32u); EXPECT_EQ(stream.Ends, stream.Arrays.size());
    for (auto it = stream.Arrays.end() - 32; it != stream.Arrays.end(); ++it) EXPECT_EQ(*it, 3u);
    ASSERT_GE(stream.Floats.size(), 32u * 5);
    const auto floats = stream.Floats.end() - 32 * 5;
    EXPECT_FLOAT_EQ(floats[0], 1); EXPECT_FLOAT_EQ(floats[1], 2); EXPECT_FLOAT_EQ(floats[2], 3);
    EXPECT_FLOAT_EQ(floats[3], 45); EXPECT_FLOAT_EQ(floats[4], 6);
    ASSERT_GE(stream.UInts.size(), 32u); EXPECT_EQ(*(stream.UInts.end() - 32), 123u);
    ASSERT_GE(stream.Bools.size(), 32u); EXPECT_TRUE(*(stream.Bools.end() - 32));
    EXPECT_EQ(Stains->m_MarkData[0].lFlags, 0xA5u);
    ASSERT_GE(stream.Types.size(), 32u * 7);
    const auto types = stream.Types.end() - 32 * 7;
    const ISerializerStream::EPropertyType expected[]{ISerializerStream::PT_Float32,
        ISerializerStream::PT_Float32, ISerializerStream::PT_Float32, ISerializerStream::PT_UInt32,
        ISerializerStream::PT_Float32, ISerializerStream::PT_Float32, ISerializerStream::PT_Bool};
    for (unsigned mark = 0; mark < 32; ++mark)
        for (unsigned field = 0; field < 7; ++field) EXPECT_EQ(types[mark * 7 + field], expected[field]);
}

TEST_F(BloodStainsTest, LoadExchangesPackedVisibilityAndEnables256WithoutResettingRestoredState)
{
    Stains->m_bMarksRestored = true;
    for (auto& data : Stains->m_MarkData) data.lFlags = 0xA4;
    StainStream stream(false); stream.LoadValues = true;
    Stains->LoadSave(stream, false);
    for (const auto& data : Stains->m_MarkData)
    {
        EXPECT_EQ(data.lFlags, 0xA5u); EXPECT_FLOAT_EQ(data.fSize, 2.5f);
        EXPECT_FLOAT_EQ(data.fRunTime, 2.5f); EXPECT_EQ(data.lp, ZVector3(2.5f, 2.5f, 2.5f));
    }
    EXPECT_TRUE(Stains->m_bMarksRestored);
    auto* event = ClassCall(); ASSERT_NE(event, nullptr);
    EXPECT_NE(event->m_lRoutCases & 256u, 0u);
}
