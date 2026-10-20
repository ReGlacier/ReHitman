#include <Glacier/ZProjectile.h>
#include <Glacier/ZProjectileBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Data/ZGameStats.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZBulletMarks.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZProjectMarks.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/ZRender.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>

namespace
{
    using namespace Glacier;

    struct ProjectileGame final : ZGameData
    {
        TEnumID GetAmmoEnumId(const char*) override { return {0}; }
    };

    struct ProjectileMarkDraw final : ZRenderDraw
    {
        uint32_t AddMark(const float* position, const float* normal, uint32_t array,
            uint32_t prim, float width, float height, const float* uv, bool storeUV,
            float rotation) override
        {
            ++Adds;
            Position = ZVector3{position}; Normal = ZVector3{normal};
            Array = array; Prim = prim; Width = width; Height = height;
            StoreUV = storeUV; Rotation = rotation;
            EXPECT_NE(uv, nullptr);
            if (uv) std::copy_n(uv, 4, UV);
            return 101;
        }
        void AddBoneMark(ZBaseGeom* receiver, const float* position, const float* normal,
            float size, uint32_t bone, uint32_t prim) override
        {
            ++BoneAdds; Receiver = receiver; Bone = bone; Prim = prim; Width = size;
            Position = ZVector3{position}; Normal = ZVector3{normal};
        }
        void RemoveMark(uint32_t) override {}
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override { ADD_FAILURE(); return nullptr; }
        unsigned Adds = 0, BoneAdds = 0;
        ZBaseGeom* Receiver = nullptr;
        ZVector3 Position{}, Normal{};
        uint32_t Array = 0, Prim = 0, Bone = 0;
        float Width = 0, Height = 0, Rotation = -1, UV[4]{};
        bool StoreUV = true;
    };

    struct ProjectileMarkWindow final : ZRender
    {
        ProjectileMarkWindow() : ZRender(0, nullptr) {}
        ZRenderDrawBase* GetDrawBase() override { return Draw; }
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
        ProjectileMarkDraw* Draw = nullptr;
    };

    // The normal material APIs read two enum entries per property. No material helper is mocked.
    struct BulletMaterialStream
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> MaterialCount{1};
        BS_Runtime::SMaterialDef Material{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> PropertyCount{3};
        BS_Runtime::SPropertyDef Properties[3]{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> EnumCount{1};
        BS_Runtime::SEnumDef Enum{};
        BS_Runtime::ZArray<BS_Runtime::SEnumValueDef> EnumValueCount{2};
        BS_Runtime::SEnumValueDef EnumValues[2]{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZReference<BS_Runtime::ZStringData> NameRef{};
        char Name[4] = "";
        struct Payload
        {
            int32_t SceneStride = sizeof(ZREF);
            ZREF Scenes[2]{};
            int32_t SizeStride = sizeof(float);
            float Sizes[2]{10.0f, 42.5f};
            int32_t VariationStride = sizeof(float);
            float Variations[2]{};
        } Data;
    };

    class ProjectileBulletMarksTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName; PreviousBase = g_pBaseGeom;
            PreviousGame = g_pGameData;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousVisible = ZCheckVisible::m_pCheckVisible;
            PreviousCallbackMask = ZCheckVisible::m_CallbackWantedMask;
            for (auto& binding : Properties) binding.Previous = *binding.Value;
            for (auto& binding : References) binding.Previous = *binding.Value;
            EngineFixture::SetUp();
            InstallMaterials();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 24, 32768, 4096, 8192);
            Game = ZUniMemory::New<ProjectileGame>();
            g_pGameData = Game;
            Draw = ZUniMemory::New<ProjectileMarkDraw>();
            Window = ZUniMemory::New<ProjectileMarkWindow>();
            Window->Draw = Draw;
            Room = Make<ZROOM>();
            Receiver = Make<ZSTDOBJ>();
            Receiver->BaseGeom()->m_pParent = Room->BaseGeom();
            Template = Make<ZSTDOBJ>();
            Template->BaseGeom()->m_lPrim = 31;
            Marks = Make<ZBulletMarks>();
            Marks->m_bMakeVisible = false;
            Marks->m_fTimeBetweenVisibleMarks = 0.5f;
            Marks->m_fMinDistBetweenSeeables = -1.0f;
            Marks->m_lArrayIndex = 17;
            std::fill_n(Marks->m_ProjectMarksIds, 64, 0u);
            std::fill_n(Marks->m_ActivePrims, 64, uint8_t{0});
            std::fill_n(Marks->m_RemovePrims, 64, 0u);
            std::fill_n(Marks->m_StartFrame, 64, 0);
            std::fill_n(Marks->m_PreCalcPrims, 64, 0u);
            Projectile = ZUniMemory::New<ZProjectileBase>();
            // Direct construction bypasses the event factory's rout metadata initialization.
            Projectile->InitBaseConRout(&ZProjectile::ZProjectile_Producer.m_Data);
            for (auto& binding : Properties) *binding.Value = -1;
            ZProjectileBase::m_MaterialProperty_BulletHole = 0;
            ZProjectileBase::m_MaterialProperty_BulletHoleSize = 1;
            ZProjectileBase::m_MaterialProperty_BulletHoleSizeVariation = 2;
            ZProjectileBase::m_rBulletMarks = Marks->GetRef();
            ZProjectileBase::m_rBloodSplatters = 0;
            Projectile->m_eAmmoMaterialEnumId = 1;
            Materials.Data.Scenes[1] = Template->GetRef();
            SysInterface().m_pSoundDll = nullptr;
            SysInterface().m_bWantBlood = false;
            SysInterface().FrameTime.secs = 0;
            EngineData().m_bPause = false;
        }
        void TearDown() override
        {
            if (Projectile)
                EXPECT_EQ(Projectile->GetRoutClassInfo(), &ZProjectile::ZProjectile_Producer.m_Data);
            if (Visible)
                EXPECT_EQ(Visible->GetRoutClassInfo(), &ZCheckVisible::ZCheckVisible_Producer.m_Data);
            ZUniMemory::Delete(Projectile);
            ZUniMemory::Delete(Visible);
            EngineData().m_pRoot = nullptr;
            // These tests wire only the selection list, not group ownership.
            for (unsigned i = 0; i < Count; ++i)
            {
                if (Objects[i]->IsDerivedFrom<ZGROUP>())
                {
                    auto* group = static_cast<ZGROUP*>(Objects[i]);
                    group->m_pGroupFirst = nullptr;
                    group->m_NrAttachGeom = 0;
                }
            }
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
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName; g_pBaseGeom = PreviousBase;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZCheckVisible::m_pCheckVisible = PreviousVisible;
            ZCheckVisible::m_CallbackWantedMask = PreviousCallbackMask;
            for (auto& binding : Properties) *binding.Value = binding.Previous;
            for (auto& binding : References) *binding.Value = binding.Previous;
            EXPECT_EQ(BS_Runtime::ZMaterialDescriptionDB::m_Instance, PreviousMaterials);
            EXPECT_EQ(g_pGameData, PreviousGame);
            EXPECT_EQ(ZCheckVisible::m_pCheckVisible, PreviousVisible);
            EXPECT_EQ(ZCheckVisible::m_CallbackWantedMask, PreviousCallbackMask);
            for (const auto& binding : Properties) EXPECT_EQ(*binding.Value, binding.Previous);
            for (const auto& binding : References) EXPECT_EQ(*binding.Value, binding.Previous);
        }
        void InstallMaterials()
        {
            Materials.Root.m_MaterialDefinition.Offset = offsetof(BulletMaterialStream, MaterialCount);
            Materials.Root.m_PropertyDefinition.Offset = offsetof(BulletMaterialStream, PropertyCount);
            Materials.Root.m_EnumDefinition.Offset = offsetof(BulletMaterialStream, EnumCount);
            Materials.Root.m_StringDB.Offset = offsetof(BulletMaterialStream, Strings);
            Materials.Root.m_MaterialData.Offset = offsetof(BulletMaterialStream, Data);
            Materials.Root.m_MaterialSize = sizeof(Materials.Data);
            Materials.Material.m_ID = 1;
            Materials.Properties[0].m_Type = BS_Runtime::PT_ResID_Scene;
            Materials.Properties[0].m_Offset = offsetof(BulletMaterialStream::Payload, SceneStride);
            Materials.Properties[1].m_Type = Materials.Properties[2].m_Type = BS_Runtime::PT_Float;
            Materials.Properties[1].m_Offset = offsetof(BulletMaterialStream::Payload, SizeStride);
            Materials.Properties[2].m_Offset = offsetof(BulletMaterialStream::Payload, VariationStride);
            for (auto& property : Materials.Properties) property.m_EnumIndex = 0;
            Materials.Enum.m_Values.Offset = offsetof(BulletMaterialStream, EnumValueCount);
            Materials.Strings.StringTable.m_Size = 1;
            Materials.NameRef.Offset = offsetof(BulletMaterialStream, Name);
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&Materials));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
            for (int32_t ammo = 0; ammo < 2; ++ammo)
            {
                EXPECT_EQ(MaterialDatabase.GetProperty<ZREF>(BS_Runtime::PT_ResID_Scene, 1, 0, ammo),
                    &Materials.Data.Scenes[ammo]);
                EXPECT_EQ(MaterialDatabase.GetProperty<float>(BS_Runtime::PT_Float, 1, 1, ammo),
                    &Materials.Data.Sizes[ammo]);
                EXPECT_EQ(MaterialDatabase.GetProperty<float>(BS_Runtime::PT_Float, 1, 2, ammo),
                    &Materials.Data.Variations[ammo]);
            }
        }
        template <typename T> T* Make()
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("projectile bullet test", base);
            base->m_mMat.Reset();
            ZGEOM* pGeom = geom;
            if (pGeom->IsDerivedFrom<ZGROUP>())
            {
                auto* group = static_cast<ZGROUP*>(pGeom);
                group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                group->m_NrAttachGeom = 0;
            }
            Objects[Count++] = geom;
            return geom;
        }
        COLI Collision()
        {
            COLI coli;
            coli.ColiRef = Receiver->GetRef();
            coli.m_iColiMaterialDescId = 1;
            coli.lp = ZVector3{1, 2, 3};
            coli.cp = ZVector3{1, 0, 3}; coli.ln = ZVector3{0, -200, 0};
            coli.vP1 = ZVector3{0, 0, 0}; coli.vP2 = ZVector3{0, 1, 0};
            coli.vP3 = ZVector3{1, 0, 0};
            coli.m_BoneId = 7;
            return coli;
        }
        void Impact(COLI& coli)
        {
            ASSERT_EQ(BS_Runtime::ZMaterialDescriptionDB::m_Instance, &MaterialDatabase);
            ASSERT_EQ(g_pGameData, Game);
            ASSERT_EQ(ZProjectileBase::m_MaterialProperty_BulletHole, 0);
            ASSERT_EQ(ZProjectileBase::m_MaterialProperty_BulletHoleSize, 1);
            ASSERT_EQ(ZProjectileBase::m_MaterialProperty_BulletHoleSizeVariation, 2);
            ASSERT_EQ(Projectile->m_eAmmoMaterialEnumId, 1u);
            Game->GetStats().IncreaseCurrentShotCount();
            Projectile->ShotImpact(&coli);
        }
        void InstallVisibility()
        {
            Visible = ZUniMemory::New<ZCheckVisible>();
            Visible->InitBaseConRout(&ZCheckVisible::ZCheckVisible_Producer.m_Data);
            auto& space = Visible->m_Space;
            space.m_vLow = ZVector3{-800, -100, -800};
            space.m_vHigh = ZVector3{800, 100, 800};
            space.m_vCellSize = ZVector3{100, 200, 100};
            space.m_vCellSizeInv = ZVector3{0.01f, 0.005f, 0.01f};
            Marks->m_bMakeVisible = true;
        }
        struct PropertyBinding { int32_t* Value; int32_t Previous = -1; } Properties[7]{
            {&ZProjectileBase::m_MaterialProperty_SoundEnter},
            {&ZProjectileBase::m_MaterialProperty_DebrisEnter},
            {&ZProjectileBase::m_MaterialProperty_DebrisExit},
            {&ZProjectileBase::m_MaterialProperty_BulletHole},
            {&ZProjectileBase::m_MaterialProperty_BulletHoleSize},
            {&ZProjectileBase::m_MaterialProperty_BulletHoleSizeVariation},
            {&ZProjectileBase::m_MaterialProperty_BloodSplatter}};
        struct ReferenceBinding { uint32_t* Value; uint32_t Previous = 0; } References[3]{
            {&ZProjectileBase::m_rBulletMarks}, {&ZProjectileBase::m_rCrowd},
            {&ZProjectileBase::m_rBloodSplatters}};
        BulletMaterialStream Materials;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        ZProjectileBase* Projectile = nullptr;
        ZBulletMarks* Marks = nullptr;
        ZSTDOBJ* Receiver = nullptr;
        ZSTDOBJ* Template = nullptr;
        ZROOM* Room = nullptr;
        ProjectileGame* Game = nullptr;
        ZGameData* PreviousGame = nullptr;
        ProjectileMarkDraw* Draw = nullptr;
        ProjectileMarkWindow* Window = nullptr;
        ZCheckVisible* Visible = nullptr;
        ZCheckVisible* PreviousVisible = nullptr;
        uint16_t PreviousCallbackMask = 0;
        ZGEOM* Objects[24]{};
        unsigned Count = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };
}

TEST_F(ProjectileBulletMarksTest, ShotImpactUsesRealBulletMarksBookkeepingAndTypeFourVisibility)
{
    InstallVisibility();
    SysInterface().FrameTime.secs = 512;
    auto coli = Collision();
    Impact(coli);
    ASSERT_EQ(Draw->Adds, 1u);
    EXPECT_EQ(Draw->BoneAdds, 0u);
    EXPECT_EQ(Draw->Prim, 31u); EXPECT_EQ(Draw->Array, 17u);
    EXPECT_FLOAT_EQ(Draw->Width, 42.5f); EXPECT_FLOAT_EQ(Draw->Height, 42.5f);
    EXPECT_FLOAT_EQ(Draw->Rotation, 0.0f); EXPECT_FALSE(Draw->StoreUV);
    for (float uv : Draw->UV) EXPECT_FLOAT_EQ(uv, 0.0f);
    EXPECT_FLOAT_EQ(Draw->Position.x, coli.cp.x);
    EXPECT_FLOAT_EQ(Draw->Position.z, coli.cp.z);
    EXPECT_FLOAT_EQ(Draw->Normal.y, coli.ln.y);
    EXPECT_EQ(Marks->m_lWriteCount, 1u); EXPECT_EQ(Marks->m_lNrActive, 1u);
    EXPECT_EQ(Marks->m_ProjectMarksIds[Marks->m_ActivePrims[0]], 101u);
    ASSERT_EQ(Visible->m_iNumSeeables, 1u);
    EXPECT_EQ(Visible->m_Seeables[0].wDecalType, 4u);
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 512);
}

TEST_F(ProjectileBulletMarksTest, RejectsPlainProjectMarksBeforeConsumingTemplateRandom)
{
    auto* wrongMarks = Make<ZProjectMarks>();
    ZProjectileBase::m_rBulletMarks = wrongMarks->GetRef();
    auto coli = Collision();
    Impact(coli);
    EXPECT_EQ(Draw->Adds, 0u);

    auto* group = Make<ZGROUP>();
    group->m_pGroupFirst = Template->BaseGeom();
    group->m_NrAttachGeom = 1;
    Materials.Data.Scenes[1] = group->GetRef();
    SysInterface().SRand(17, __FILE__, __LINE__);
    const int expectedNext = SysInterface().Rand(const_cast<char*>(__FILE__), __LINE__);
    SysInterface().SRand(17, __FILE__, __LINE__);
    Impact(coli);
    EXPECT_EQ(Draw->Adds, 0u); EXPECT_EQ(Draw->BoneAdds, 0u);
    EXPECT_EQ(SysInterface().Rand(const_cast<char*>(__FILE__), __LINE__), expectedNext);
}

TEST_F(ProjectileBulletMarksTest, LinkedReceiverWithPlainTemplateDoesNotFallBackToProjection)
{
    Receiver = Make<ZLNKOBJ>();
    Receiver->BaseGeom()->m_pParent = Room->BaseGeom();
    auto coli = Collision();
    Impact(coli);
    EXPECT_EQ(Draw->Adds, 0u); EXPECT_EQ(Draw->BoneAdds, 0u);
    EXPECT_EQ(Marks->m_lWriteCount, 0u);
}

TEST_F(ProjectileBulletMarksTest, LinkedReceiverAndTemplateUseOnlyBoneMark)
{
    Receiver = Make<ZLNKOBJ>();
    Receiver->BaseGeom()->m_pParent = Room->BaseGeom();
    auto* linkedTemplate = Make<ZLNKOBJ>();
    linkedTemplate->BaseGeom()->m_lPrim = 81;
    Materials.Data.Scenes[1] = linkedTemplate->GetRef();
    auto coli = Collision();
    Impact(coli);
    EXPECT_EQ(Draw->Adds, 0u); ASSERT_EQ(Draw->BoneAdds, 1u);
    EXPECT_EQ(Draw->Receiver, Receiver->BaseGeom());
    EXPECT_EQ(Draw->Bone, 7u); EXPECT_EQ(Draw->Prim, 81u);
    EXPECT_FLOAT_EQ(Draw->Width, 42.5f);
    EXPECT_FLOAT_EQ(Draw->Position.x, coli.cp.x);
    EXPECT_FLOAT_EQ(Draw->Normal.y, coli.ln.y);
    EXPECT_EQ(Marks->m_lWriteCount, 0u);
}

TEST_F(ProjectileBulletMarksTest, VariationThenGroupRandomPreserveSelectedPrimitiveAndZeroRotation)
{
    auto* group = Make<ZGROUP>();
    ZSTDOBJ* children[4];
    for (unsigned i = 0; i < 4; ++i)
    {
        children[i] = Make<ZSTDOBJ>();
        children[i]->BaseGeom()->m_lPrim = 100 + i;
        if (i) children[i - 1]->BaseGeom()->SetNext(children[i]->BaseGeom());
    }
    group->m_pGroupFirst = children[0]->BaseGeom();
    group->m_NrAttachGeom = 4;
    Materials.Data.Scenes[1] = group->GetRef();
    Materials.Data.Variations[1] = 0.5f;
    auto coli = Collision();
    for (int seed : {1, 17, 89, 1234})
    {
        SysInterface().SRand(seed, __FILE__, __LINE__);
        const float variation = SysInterface().FRand(const_cast<char*>(__FILE__), __LINE__);
        const auto index = static_cast<uint32_t>(
            static_cast<double>(SysInterface().Rand(const_cast<char*>(__FILE__), __LINE__)) * 4.0 / 32768.0);
        const int next = SysInterface().Rand(const_cast<char*>(__FILE__), __LINE__);
        SysInterface().SRand(seed, __FILE__, __LINE__);
        Impact(coli);
        EXPECT_EQ(Draw->Prim, 100u + index);
        EXPECT_FLOAT_EQ(Draw->Width, 42.5f * (1.0f - variation * 0.5f));
        EXPECT_FLOAT_EQ(Draw->Rotation, 0.0f);
        EXPECT_EQ(SysInterface().Rand(const_cast<char*>(__FILE__), __LINE__), next);
    }
}

TEST_F(ProjectileBulletMarksTest, EmptyGroupRetainsNativeTemplateFallbackAndMinimumSize)
{
    auto* group = Make<ZGROUP>();
    group->BaseGeom()->m_lPrim = 91;
    Materials.Data.Scenes[1] = group->GetRef();
    Materials.Data.Sizes[1] = 0.25f;
    auto coli = Collision();
    Impact(coli);
    ASSERT_EQ(Draw->Adds, 1u);
    EXPECT_EQ(Draw->Prim, 91u);
    EXPECT_FLOAT_EQ(Draw->Width, 2.0f);
    EXPECT_FLOAT_EQ(Draw->Rotation, 0.0f);
}
