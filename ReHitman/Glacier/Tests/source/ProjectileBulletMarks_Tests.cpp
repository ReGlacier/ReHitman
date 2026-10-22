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
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Physics/SHitInfo.h>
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

    struct ProjectileFlightProbe final : ZProjectile
    {
        void ShotImpact(COLI*) override { ++Impacts; }
        unsigned Impacts = 0;
    };

    struct ProjectileFlightWorld final : ZROOM
    {
        using ZROOM::ZROOM;
        bool ChkLineColi(COLI* coli, eGlobalTreeType tree, int32_t mask, int32_t type,
            bool checkStatic, bool checkDynamic) override
        {
            ++Queries;
            Start = coli->lp; Direction = coli->ln;
            EXPECT_EQ(tree, GT_StdObjs);
            EXPECT_EQ(mask, 6); EXPECT_EQ(type, -1);
            EXPECT_TRUE(checkStatic); EXPECT_TRUE(checkDynamic);
            EXPECT_TRUE(coli->m_bBothSides); EXPECT_FLOAT_EQ(coli->t, 1.0f);
            if (Owner) EXPECT_EQ(Owner->BaseGeom()->m_lControl & 6u, 0u);
            if (Queries == 2 && Hit) EXPECT_EQ(Hit->BaseGeom()->m_lControl & 6u, 0u);
            if (Hit && Queries == 1)
            {
                coli->ColiRef = Hit->GetRef();
                coli->t = HitFraction;
                coli->cp = coli->lp + coli->ln * HitFraction;
                coli->m_iColiMaterialDescId = 1;
                coli->vP1 = ZVector3{0, 0, 0};
                coli->vP2 = ZVector3{0, 1, 0};
                coli->vP3 = ZVector3{0, 0, 1};
                return true;
            }
            return false;
        }
        unsigned Queries = 0;
        ZVector3 Start{}, Direction{};
        ZGEOM* Owner = nullptr;
        ZGEOM* Hit = nullptr;
        float HitFraction = 0.0f;
    };

    struct ProjectileFlightReceiver final : ZSTDOBJ
    {
        using ZSTDOBJ::ZSTDOBJ;
        int32_t ClassCommand(ZMSGID message, void* data) override
        {
            if (message == HitMessage)
            {
                // PC 0x540C10 stack payload: pointers +0/+4, bool +8, count +12, pointer +16.
                struct HitInfo
                {
                    ZItemTemplateWeapon* WeaponTemplate;
                    ZProjectile* Projectile;
                    bool Continue;
                    int32_t Count;
                    ZGEOM* Weapon;
                };
                static_assert(sizeof(HitInfo) == 20);
                auto& hit = *static_cast<HitInfo*>(data);
                ++Messages;
                EXPECT_EQ(hit.WeaponTemplate, ExpectedTemplate);
                EXPECT_EQ(hit.Projectile, ExpectedProjectile);
                EXPECT_EQ(hit.Weapon, ExpectedWeapon);
                EXPECT_FALSE(hit.Continue);
                EXPECT_EQ(hit.Count, 1);
                if (Continue)
                {
                    hit.Continue = true;
                    hit.Count = 7;
                }
            }
            else if (DamageMessage && message == DamageMessage)
            {
                ++DamageMessages;
                // Reject a misrouted negotiation before reading the larger damage payload.
                EXPECT_EQ(Messages, ExpectedNegotiations);
                if (Messages != ExpectedNegotiations) return 0;
                static_assert(sizeof(SHitInfo) == 24);
                Damage = *static_cast<SHitInfo*>(data);
                if (Draw) EXPECT_EQ(Draw->Adds, 1u);
            }
            else if (ImpactMessage && message == ImpactMessage)
            {
                ++ImpactMessages;
                Impact = *static_cast<ImpactInfo*>(data);
            }
            else if (message == static_cast<ZMSGID>(2375))
            {
                ++OwnerMessages;
                OwnerHit = *static_cast<ZREF*>(data);
            }
            return 0;
        }
        struct ImpactInfo
        {
            ZVector3 Position;
            ZVector3 Direction;
            ZVector3 Velocity;
            ZREF Owner;
        };
        static_assert(sizeof(ImpactInfo) == 40);
        ZMSGID DamageMessage = 0, ImpactMessage = 0;
        unsigned DamageMessages = 0, ImpactMessages = 0, OwnerMessages = 0;
        unsigned ExpectedNegotiations = 1;
        SHitInfo Damage{};
        ImpactInfo Impact{};
        ZREF OwnerHit = 0;
        ProjectileMarkDraw* Draw = nullptr;
        ZMSGID HitMessage = 0;
        unsigned Messages = 0;
        bool Continue = false;
        ZItemTemplateWeapon* ExpectedTemplate = nullptr;
        ZProjectile* ExpectedProjectile = nullptr;
        ZGEOM* ExpectedWeapon = nullptr;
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
            BindImpactMaterials();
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
        void BindImpactMaterials()
        {
            for (auto& binding : Properties) *binding.Value = -1;
            ZProjectileBase::m_MaterialProperty_BulletHole = 0;
            ZProjectileBase::m_MaterialProperty_BulletHoleSize = 1;
            ZProjectileBase::m_MaterialProperty_BulletHoleSizeVariation = 2;
            ZProjectileBase::m_rBulletMarks = Marks->GetRef();
            ZProjectileBase::m_rCrowd = 0;
            ZProjectileBase::m_rBloodSplatters = 0;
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
        template <typename T = ProjectileFlightProbe, typename THost = ZSTDOBJ>
        T* InstallFlight()
        {
            ZUniMemory::Delete(Projectile);
            auto* flight = ZUniMemory::New<T>();
            Projectile = flight;
            flight->InitBaseConRout(&ZProjectile::ZProjectile_Producer.m_Data);
            // Initialize() re-reads static material IDs and scene refs in every projectile ctor.
            BindImpactMaterials();
            FlightWorld = Make<ProjectileFlightWorld>();
            EngineData().m_pRoot = FlightWorld;
            FlightHost = Make<THost>();
            FlightHost->BaseGeom()->m_pParent = FlightWorld->BaseGeom();
            FlightHost->BaseGeom()->m_vPos = ZVector3{10, 20, 30};
            FlightHost->BaseGeom()->m_vCen = ZVector3{19, 23, 29};
            FlightHost->BaseGeom()->m_vSize = ZVector3{10, 2, 3};
            FlightHost->AttachEvent(*flight);
            SysInterface().PreFrameTime.secs = 1024;
            SysInterface().FrameTime.secs = 1040;
            // AttachEvent alone leaves STATUS_New; PC CallEvents deliberately skips it.
            // Advance through Init/Init2/PostInit/PostInit2, as scene initialization does.
            flight->ChangeStatus(ZEventBase::STATUS_PostInit2, false);
            EXPECT_EQ(flight->m_lRoutCases, 0x30u);
            EXPECT_EQ(flight->m_Status, ZEventBase::STATUS_PostInit2);
            EXPECT_TRUE(flight->IsWorking());
            return flight;
        }
        static CProjectileActivate FlightInfo()
        {
            CProjectileActivate info{};
            info.m_fSpeed = 1024.0f;
            info.m_fRange = 1000.0f;
            info.m_vTarget = ZVector3{110, 20, 30};
            return info;
        }
        void FlightFrame(ZProjectile* flight, int ticks)
        {
            SysInterface().FrameTime.secs = ticks;
            EXPECT_EQ(flight->m_pBaseGeom, FlightHost);
            FlightHost->CallEvents(0x10, nullptr, 0, nullptr);
        }
        ProjectileFlightWorld* FlightWorld = nullptr;
        ZSTDOBJ* FlightHost = nullptr;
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

TEST_F(ProjectileBulletMarksTest, BaseInitPreservesAuthoredFlagsAndIgnoresUnrelatedCommand)
{
    Projectile->m_lStatusFlag = 0xFFu;
    Projectile->m_rWeapon = 123;
    Projectile->m_rWeaponOwner = 456;
    Projectile->Init();
    EXPECT_EQ(Projectile->m_lStatusFlag, 0xB1u);
    EXPECT_EQ(Projectile->m_rWeapon, 0u);
    EXPECT_EQ(Projectile->m_rWeaponOwner, 0u);
    EXPECT_EQ(Projectile->Command(Projectile->m_msgActivate + 1, nullptr), 1);
    EXPECT_EQ(Projectile->m_lStatusFlag, 0xB1u);
}

TEST_F(ProjectileBulletMarksTest, FlightInitDispatchesConcreteResetWithoutChangingTransform)
{
    auto* flight = InstallFlight();
    flight->m_lStatusFlag = 0xFFu;
    flight->m_fTravelDistance = 900.0f;
    flight->m_rLastRefHit = Receiver->GetRef();
    flight->m_rFlyBySound = Template->GetRef();
    flight->m_nHitCount = 8;
    flight->m_vOrigin = ZVector3{1, 2, 3};
    flight->Init();
    EXPECT_EQ(flight->m_lStatusFlag, 0xB1u);
    EXPECT_FLOAT_EQ(flight->m_fMetersPerSecond, 1.0f);
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 0.0f);
    EXPECT_FLOAT_EQ(flight->m_fMaxTravelDistance, 20000.0f);
    EXPECT_FLOAT_EQ(flight->m_fRemFrameTime, 1.0f);
    EXPECT_EQ(flight->m_rLastRefHit, 0u);
    EXPECT_EQ(flight->m_rFlyBySound, 0u);
    EXPECT_EQ(flight->m_nHitCount, 0);
    EXPECT_EQ(flight->m_vOrigin, (ZVector3{1, 2, 3}));
    EXPECT_EQ(FlightHost->BaseGeom()->m_vPos, (ZVector3{10, 20, 30}));
    EXPECT_EQ(FlightWorld->Queries, 0u);
}

TEST_F(ProjectileBulletMarksTest, BothFactoryAliasesPreservePcMetadataAndNewStatusDispatchGate)
{
    InstallFlight();
    for (const char* alias : {"Projectile", "ZGEOM_Projectile"})
    {
        SCOPED_TRACE(alias);
        const auto* metadata = ZBaseConRout::GetFactory().Find(alias);
        ASSERT_NE(metadata, nullptr);
        EXPECT_STREQ(metadata->ClassInfoName(), "ZGEOM_Projectile");
        EXPECT_STREQ(metadata->RoutName(), "Projectile");
        EXPECT_STREQ(metadata->m_szGeomName, "ZGEOM");
        EXPECT_EQ(metadata->Size(), 0x84u);
        EXPECT_EQ(metadata->m_lPrio, 0);
        EXPECT_EQ(metadata->RoutCases(), 0x30u);

        auto* event = ZBaseConRout::GetFactory().Create(alias);
        ASSERT_NE(event, nullptr);
        auto* flight = dynamic_cast<ZProjectile*>(event);
        ASSERT_NE(flight, nullptr);
        auto* host = Make<ZSTDOBJ>();
        host->BaseGeom()->m_pParent = FlightWorld->BaseGeom();
        host->BaseGeom()->m_vPos = ZVector3{10, 20, 30};
        host->BaseGeom()->m_vSize = ZVector3{10, 2, 3};
        host->AttachEvent(*flight);
        EXPECT_EQ(flight->m_lRoutCases, 0x30u);
        EXPECT_EQ(flight->m_Status, ZEventBase::STATUS_New);
        EXPECT_FALSE(flight->IsWorking());
        EXPECT_EQ(host->FindEvent("Projectile"), flight);
        const auto activate = EngineData().RegisterZMsg("Activate", 0, __FILE__, __LINE__);
        EXPECT_EQ(flight->m_msgActivate, activate);

        FlightWorld->Queries = 0;
        auto info = FlightInfo();
        host->SendCommand(activate, &info, nullptr);
        EXPECT_FLOAT_EQ(flight->m_fMetersPerSecond, 0.0f);
        EXPECT_FLOAT_EQ(flight->m_fMaxTravelDistance, 0.0f);
        EXPECT_EQ(FlightWorld->Queries, 0u);

        flight->ChangeStatus(ZEventBase::STATUS_PostInit2, false);
        EXPECT_EQ(flight->m_Status, ZEventBase::STATUS_PostInit2);
        EXPECT_FLOAT_EQ(flight->m_fMetersPerSecond, 1.0f);
        EXPECT_FLOAT_EQ(flight->m_fMaxTravelDistance, 20000.0f);
        EXPECT_FLOAT_EQ(flight->m_fRemFrameTime, 1.0f);
        EXPECT_EQ(flight->m_lRoutCases, 0x30u);
        host->SendCommand(activate, &info, nullptr);
        EXPECT_FLOAT_EQ(flight->m_fMetersPerSecond, 10.24f);
        EXPECT_FLOAT_EQ(flight->m_fMaxTravelDistance, 1000.0f);
        EXPECT_EQ(flight->m_vOrigin, (ZVector3{10, 20, 30}));
        EXPECT_EQ(host->BaseGeom()->m_vPos, (ZVector3{26, 20, 30}));
        EXPECT_EQ(FlightWorld->Queries, 1u);
        event->Delete();
    }
}

TEST_F(ProjectileBulletMarksTest, InitializedProjectileReceivesActivateWithoutCommandRoutBit)
{
    auto* flight = InstallFlight();
    // PC 0x4E7400 dispatches Type 0x20 irrespective of the per-event case mask.
    flight->m_lRoutCases = 0x10u;
    flight->ChangeEventActivity();
    auto info = FlightInfo();
    FlightHost->SendCommand(flight->m_msgActivate, &info, nullptr);
    EXPECT_EQ(flight->GetRoutClassInfo()->RoutCases(), 0x30u);
    EXPECT_EQ(flight->m_lRoutCases, 0x10u);
    EXPECT_FLOAT_EQ(flight->m_fMetersPerSecond, 10.24f);
    EXPECT_FLOAT_EQ(flight->m_fMaxTravelDistance, 1000.0f);
    EXPECT_EQ(flight->m_vOrigin, (ZVector3{10, 20, 30}));
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 16.0f);
    EXPECT_EQ(FlightWorld->Queries, 1u);
}

TEST_F(ProjectileBulletMarksTest, RoutedActivateAimsAndMovesImmediatelyUsingPreviousFrameTime)
{
    auto* flight = InstallFlight();
    auto info = FlightInfo();
    FlightHost->SendCommand(flight->m_msgActivate, &info, nullptr);
    EXPECT_FLOAT_EQ(flight->m_fMetersPerSecond, 10.24f);
    EXPECT_FLOAT_EQ(flight->m_fMaxTravelDistance, 1000.0f);
    EXPECT_EQ(flight->m_vOrigin, (ZVector3{10, 20, 30}));
    EXPECT_EQ((ZVector3{&FlightHost->BaseGeom()->m_mMat.data[6]}), (ZVector3{-1, 0, 0}));
    EXPECT_EQ(FlightHost->BaseGeom()->m_vPos, (ZVector3{26, 20, 30}));
    EXPECT_EQ(FlightHost->BaseGeom()->m_vCen, (ZVector3{19, 23, 29}));
    EXPECT_EQ(FlightHost->BaseGeom()->m_vSize, (ZVector3{10, 2, 3}));
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 16.0f);
    EXPECT_EQ(FlightWorld->Queries, 1u);
    EXPECT_EQ(FlightWorld->Start, (ZVector3{10, 20, 30}));
    EXPECT_EQ(FlightWorld->Direction, (ZVector3{16, 0, 0}));
    FlightFrame(flight, 1040);
    EXPECT_EQ(FlightWorld->Queries, 1u);
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 16.0f);
}

TEST_F(ProjectileBulletMarksTest, FlightMovesInParentSpaceButQueriesCollisionInRootSpace)
{
    auto* flight = InstallFlight();
    auto* parent = Make<ZGROUP>();
    // Logical X -> root +Z, Y -> +Y, Z -> -X in Glacier's reversed row storage.
    parent->BaseGeom()->m_mMat = ZMat3x3{-1, 0, 0, 0, 1, 0, 0, 0, 1};
    parent->BaseGeom()->m_vPos = ZVector3{1000, 2000, 3000};
    FlightHost->BaseGeom()->m_pParent = parent->BaseGeom();
    auto info = FlightInfo();
    info.m_vTarget.Reset();
    FlightHost->SendCommand(flight->m_msgActivate, &info, nullptr);
    EXPECT_EQ(FlightHost->BaseGeom()->m_vPos, (ZVector3{-6, 20, 30}));
    EXPECT_EQ(FlightWorld->Start, (ZVector3{970, 2020, 3010}));
    EXPECT_EQ(FlightWorld->Direction, (ZVector3{0, 0, -16}));
    EXPECT_EQ(flight->m_vOrigin, (ZVector3{970, 2020, 3010}));
    EXPECT_EQ(FlightHost->BaseGeom()->m_vCen, (ZVector3{19, 23, 29}));
    EXPECT_EQ(FlightHost->BaseGeom()->m_mMat, (ZMat3x3{0, 0, 1, 0, 1, 0, 1, 0, 0}));
}

TEST_F(ProjectileBulletMarksTest, FlightRangeExpirationAfterTracerLengthDeactivatesNextFrame)
{
    auto* flight = InstallFlight();
    auto info = FlightInfo();
    info.m_fRange = 20.0f;
    FlightHost->SendCommand(flight->m_msgActivate, &info, nullptr);
    EXPECT_TRUE(FlightHost->BaseGeom()->Active());
    FlightFrame(flight, 1056);
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 32.0f);
    EXPECT_NE(flight->m_lStatusFlag & 8u, 0u);
    EXPECT_TRUE(FlightHost->BaseGeom()->Active());
    FlightFrame(flight, 1072);
    EXPECT_FALSE(FlightHost->BaseGeom()->Active());
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 32.0f);
    EXPECT_EQ(FlightWorld->Queries, 2u);
}

TEST_F(ProjectileBulletMarksTest, FlightRangeAndTracerLengthEqualityUseNativeBoundaries)
{
    auto* flight = InstallFlight();
    FlightHost->BaseGeom()->m_vSize.x = 32.0f;
    auto info = FlightInfo();
    info.m_fRange = 16.0f;
    FlightHost->SendCommand(flight->m_msgActivate, &info, nullptr);
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 16.0f);
    EXPECT_EQ(flight->m_lStatusFlag & 8u, 0u);
    EXPECT_TRUE(FlightHost->BaseGeom()->Active());
    FlightFrame(flight, 1056);
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 32.0f);
    EXPECT_NE(flight->m_lStatusFlag & 8u, 0u);
    EXPECT_TRUE(FlightHost->BaseGeom()->Active());
    FlightFrame(flight, 1072);
    EXPECT_FALSE(FlightHost->BaseGeom()->Active());
    EXPECT_EQ(FlightWorld->Queries, 2u);
}

TEST_F(ProjectileBulletMarksTest, FlightRangeExpirationBeforeTracerLengthDeactivatesImmediately)
{
    auto* flight = InstallFlight();
    FlightHost->BaseGeom()->m_vSize.x = 100.0f;
    auto info = FlightInfo();
    info.m_fRange = 10.0f;
    FlightHost->SendCommand(flight->m_msgActivate, &info, nullptr);
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 16.0f);
    EXPECT_FALSE(FlightHost->BaseGeom()->Active());
    EXPECT_EQ(flight->m_lStatusFlag & 8u, 0u);
}

TEST_F(ProjectileBulletMarksTest, FlightReactivationClearsFinishedShotAndStaleTimestamp)
{
    auto* flight = InstallFlight();
    flight->m_lStatusFlag = 8u;
    flight->m_fTravelDistance = 3000.0f;
    flight->m_fRemFrameTime = 29.0f;
    flight->m_nHitCount = 9;
    flight->m_rLastRefHit = Receiver->GetRef();
    flight->m_rFlyBySound = Template->GetRef();
    auto info = FlightInfo();
    FlightHost->SendCommand(flight->m_msgActivate, &info, nullptr);
    EXPECT_EQ(flight->m_lStatusFlag & 8u, 0u);
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 16.0f);
    EXPECT_FLOAT_EQ(flight->m_fRemFrameTime, 1040.0f / 1024.0f);
    EXPECT_EQ(flight->m_nHitCount, 0);
    EXPECT_EQ(flight->m_rLastRefHit, 0u);
    EXPECT_EQ(flight->m_rFlyBySound, 0u);
    EXPECT_TRUE(FlightHost->BaseGeom()->Active());
}

TEST_F(ProjectileBulletMarksTest, FlightZeroDistanceImpactStopsDespiteNonzeroHitCount)
{
    auto* flight = InstallFlight();
    auto* receiver = Make<ProjectileFlightReceiver>();
    receiver->BaseGeom()->m_pParent = FlightWorld->BaseGeom();
    receiver->ExpectedProjectile = flight;
    receiver->HitMessage = flight->m_msgCanPenetrate;
    FlightWorld->Hit = receiver;
    auto info = FlightInfo();
    FlightHost->SendCommand(flight->m_msgActivate, &info, nullptr);
    EXPECT_EQ(receiver->Messages, 1u);
    EXPECT_EQ(flight->Impacts, 1u);
    EXPECT_EQ(flight->m_nHitCount, 1);
    EXPECT_EQ(FlightWorld->Queries, 1u);
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 1.0f);
    EXPECT_EQ(FlightHost->BaseGeom()->m_vPos, (ZVector3{11, 20, 30}));
    EXPECT_FALSE(FlightHost->BaseGeom()->Active());
}

TEST_F(ProjectileBulletMarksTest, FlightContinueFeedbackMasksOwnerAndPreviousHitAndMakesProgress)
{
    auto* flight = InstallFlight();
    auto* receiver = Make<ProjectileFlightReceiver>();
    receiver->BaseGeom()->m_pParent = FlightWorld->BaseGeom();
    receiver->BaseGeom()->m_lControl |= 2u;
    receiver->ExpectedProjectile = flight;
    receiver->ExpectedWeapon = Template;
    receiver->HitMessage = flight->m_msgCanPenetrate;
    receiver->Continue = true;
    FlightWorld->Hit = receiver;
    FlightWorld->Owner = Receiver;
    Receiver->BaseGeom()->m_lControl |= 6u;
    auto info = FlightInfo();
    info.m_rOwner = Receiver->GetRef();
    info.m_rWeapon = Template->GetRef();
    FlightHost->SendCommand(flight->m_msgActivate, &info, nullptr);
    EXPECT_EQ(receiver->Messages, 1u);
    EXPECT_EQ(flight->Impacts, 1u);
    EXPECT_EQ(flight->m_nHitCount, 7);
    EXPECT_EQ(FlightWorld->Queries, 2u);
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 16.0f);
    EXPECT_EQ(FlightHost->BaseGeom()->m_vPos, (ZVector3{26, 20, 30}));
    EXPECT_EQ(Receiver->BaseGeom()->m_lControl & 6u, 6u);
    EXPECT_EQ(receiver->BaseGeom()->m_lControl & 6u, 2u);
    EXPECT_EQ(flight->m_rLastRefHit, 0u);
    EXPECT_EQ(flight->m_lStatusFlag & 8u, 0u);
    EXPECT_TRUE(FlightHost->BaseGeom()->Active());
}

TEST_F(ProjectileBulletMarksTest, RealFlightSeparatesNegotiationAndDamageAndAddsWallMark)
{
    auto* flight = InstallFlight<ZProjectile, ProjectileFlightReceiver>();
    auto* host = static_cast<ProjectileFlightReceiver*>(FlightHost);
    auto* wall = Make<ProjectileFlightReceiver>();
    wall->BaseGeom()->m_pParent = FlightWorld->BaseGeom();
    auto* owner = Make<ProjectileFlightReceiver>();
    owner->BaseGeom()->m_pParent = FlightWorld->BaseGeom();
    owner->BaseGeom()->m_lControl |= 6u;
    auto* weaponTemplate = Make<ZItemTemplateWeapon>();
    auto* negotiationTemplate = Make<ZItemTemplateWeapon>();
    ASSERT_TRUE(ZItem::CanAllocateItemTables());
    auto* weapon = Make<ZItemWeapon>();
    // These references normally come from RTP loading, not the weapon constructor.
    weapon->m_rMuzzleLight = 0;
    weapon->m_rAmmoTemplate = 0;
    weapon->m_rItemTemplate = weaponTemplate->GetRef();
    ASSERT_EQ(weapon->GetItemTemplate(), weaponTemplate);

    ASSERT_EQ(ZProjectileBase::m_MaterialProperty_BulletHole, 0);
    ASSERT_EQ(ZProjectileBase::m_MaterialProperty_BulletHoleSize, 1);
    ASSERT_EQ(ZProjectileBase::m_MaterialProperty_BulletHoleSizeVariation, 2);
    ASSERT_EQ(ZProjectileBase::m_rBulletMarks, Marks->GetRef());
    ASSERT_NE(flight->m_msgCanPenetrate, flight->m_msgProjectileHit);
    wall->HitMessage = flight->m_msgCanPenetrate;
    wall->DamageMessage = flight->m_msgProjectileHit;
    wall->ExpectedProjectile = flight;
    wall->ExpectedTemplate = negotiationTemplate;
    wall->ExpectedWeapon = weapon;
    wall->Draw = Draw;
    host->DamageMessage = owner->DamageMessage = flight->m_msgProjectileHit;
    host->ExpectedNegotiations = owner->ExpectedNegotiations = 0;
    host->ImpactMessage = EngineData().RegisterZMsg("EXPLODE_Explode_Impact", 0, __FILE__, __LINE__);
    FlightWorld->Owner = owner;

    auto info = FlightInfo();
    info.m_rOwner = owner->GetRef();
    info.m_rWeapon = weapon->GetRef();
    info.m_pWeaponTemplate = negotiationTemplate;
    info.m_eAmmoMaterialEnumId = 1;
    FlightHost->SendCommand(flight->m_msgActivate, &info, nullptr);
    ASSERT_EQ(FlightWorld->Queries, 1u);
    ASSERT_FLOAT_EQ(flight->m_fTravelDistance, 16.0f);
    ASSERT_EQ(wall->Messages, 0u);
    ASSERT_EQ(wall->DamageMessages, 0u);
    ASSERT_EQ(Draw->Adds, 0u);

    FlightWorld->Queries = 0;
    FlightWorld->Hit = wall;
    FlightWorld->HitFraction = 0.25f;
    FlightFrame(flight, 1056);

    EXPECT_EQ(FlightWorld->Queries, 1u);
    EXPECT_EQ(wall->Messages, 1u);
    ASSERT_EQ(wall->DamageMessages, 1u);
    ASSERT_EQ(wall->Damage.pColi, flight->m_pColi);
    EXPECT_EQ(wall->Damage.pColi->ColiRef, wall->GetRef());
    EXPECT_EQ(wall->Damage.rShot, FlightHost->GetRef());
    EXPECT_EQ(wall->Damage.rWeapon, weapon->GetRef());
    EXPECT_EQ(wall->Damage.rWeaponOwner, owner->GetRef());
    EXPECT_EQ(wall->Damage.rWeaponTemplate, weaponTemplate->GetRef());
    EXPECT_NE(wall->Damage.rWeaponTemplate, negotiationTemplate->GetRef());
    // ShotImpact runs before this frame's collision step is added to travel distance.
    EXPECT_FLOAT_EQ(wall->Damage.fRange, 16.0f);
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 21.0f);
    EXPECT_EQ(flight->m_nHitCount, 1);
    EXPECT_NE(flight->m_lStatusFlag & 8u, 0u);
    EXPECT_EQ(FlightHost->BaseGeom()->m_vPos, (ZVector3{31, 20, 30}));
    EXPECT_EQ(owner->BaseGeom()->m_lControl & 6u, 6u);

    ASSERT_EQ(Draw->Adds, 1u);
    EXPECT_EQ(Draw->BoneAdds, 0u);
    EXPECT_EQ(Draw->Array, 17u); EXPECT_EQ(Draw->Prim, 31u);
    EXPECT_FLOAT_EQ(Draw->Width, 42.5f); EXPECT_FLOAT_EQ(Draw->Height, 42.5f);
    EXPECT_FLOAT_EQ(Draw->Rotation, 0.0f); EXPECT_FALSE(Draw->StoreUV);
    EXPECT_EQ(Draw->Position, (ZVector3{30, 20, 30}));
    EXPECT_EQ(Draw->Normal, flight->m_pColi->ln);
    EXPECT_EQ(Marks->m_lWriteCount, 1u); EXPECT_EQ(Marks->m_lNrActive, 1u);
    EXPECT_EQ(Marks->m_ProjectMarksIds[Marks->m_ActivePrims[0]], 101u);

    EXPECT_EQ(owner->OwnerMessages, 1u);
    EXPECT_EQ(owner->OwnerHit, wall->GetRef());
    ASSERT_EQ(host->ImpactMessages, 1u);
    EXPECT_EQ(host->Impact.Position, flight->m_pColi->cp);
    EXPECT_EQ(host->Impact.Direction, (ZVector3{}));
    EXPECT_EQ(host->Impact.Velocity, (ZVector3{}));
    EXPECT_EQ(host->Impact.Owner, owner->GetRef());
    EXPECT_EQ(host->DamageMessages, 0u);
    EXPECT_EQ(owner->DamageMessages, 0u);
}

TEST_F(ProjectileBulletMarksTest, RealShotImpactIgnoresInvalidHitWithoutMarksOrNotifications)
{
    auto* flight = InstallFlight<ZProjectile, ProjectileFlightReceiver>();
    auto* host = static_cast<ProjectileFlightReceiver*>(FlightHost);
    auto* owner = Make<ProjectileFlightReceiver>();
    flight->m_rWeaponOwner = owner->GetRef();
    flight->m_fTravelDistance = 37.5f;
    host->ImpactMessage = EngineData().RegisterZMsg("EXPLODE_Explode_Impact", 0, __FILE__, __LINE__);
    host->DamageMessage = flight->m_msgProjectileHit;
    auto coli = Collision();
    coli.ColiRef = 0;
    flight->ShotImpact(&coli);
    EXPECT_EQ(Draw->Adds, 0u); EXPECT_EQ(Draw->BoneAdds, 0u);
    EXPECT_EQ(Marks->m_lWriteCount, 0u);
    EXPECT_EQ(owner->OwnerMessages, 0u);
    EXPECT_EQ(host->ImpactMessages, 0u);
    EXPECT_EQ(host->DamageMessages, 0u);
    EXPECT_FLOAT_EQ(flight->m_fTravelDistance, 37.5f);
    EXPECT_EQ(FlightWorld->Queries, 0u);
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
