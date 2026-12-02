#include <Tests/EngineFixture.h>

#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZTreeGroup.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Physics/ZOctreeCompiled.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Prim/EPrimType.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZSTL/CObjectInfo.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/ZUniMemory.h>

#include <cstddef>
#include <cstring>

namespace
{
    using namespace Glacier;

    template <typename T>
    class SavedValue
    {
    public:
        explicit SavedValue(T& value) : Value(value), Previous(value) {}
        ~SavedValue() { Value = Previous; }
    private:
        T& Value;
        T Previous;
    };

    struct EmptyMaterialStream
    {
        BS_Runtime::SRoot Root {};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials {};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties {};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums {};
        BS_Runtime::ZStringDB Strings {};
        BS_Runtime::ZStream Data {};

        EmptyMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterialStream, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterialStream, Properties);
            Root.m_EnumDefinition.Offset = offsetof(EmptyMaterialStream, Enums);
            Root.m_StringDB.Offset = offsetof(EmptyMaterialStream, Strings);
            Root.m_MaterialData.Offset = offsetof(EmptyMaterialStream, Data);
        }
    };

    constexpr size_t FloorRecordSize = sizeof(ZRawStrip) + 9 * sizeof(float);

    class GatheringRecorder final : public ZCollisionWintel
    {
    public:
        GatheringRecorder() : ZCollisionWintel(false) {}

        bool GetStripsInsideBox(uint32_t* count, char* buffer, uint32_t capacity,
            const float* matrix, const float* position, const float* dimensions,
            uint32_t mask, bool checkStatic, bool checkDynamic, bool ignoreActors,
            eGlobalTreeType tree) override
        {
            ++GatherCalls;
            EXPECT_TRUE(IsCollisionBoxLocked());
            EXPECT_EQ(count, &m_CollisionBox.m_lNrStrips);
            EXPECT_EQ(buffer, m_CollisionBox.m_pMemBuffer);
            EXPECT_EQ(matrix, m_CollisionBox.m_mBoxMatrix.data);
            EXPECT_EQ(position, m_CollisionBox.m_vBoxPosition.Get());
            EXPECT_EQ(dimensions, m_CollisionBox.m_vBoxDimensions.Get());
            EXPECT_EQ(mask, 32u);
            EXPECT_TRUE(checkStatic);
            EXPECT_TRUE(checkDynamic);
            EXPECT_FALSE(ignoreActors);
            EXPECT_EQ(tree, GT_StdObjs);
            EXPECT_GE(capacity, FloorRecordSize);
            *count = 0;
            if (capacity < FloorRecordSize)
                return false;

            ZRawStrip header {};
            header.m_lLength = 3;
            header.m_lTriangleStartNr = 101;
            // Primitive zero uses the production material-descriptor fallback (1).
            header.m_HitCache.___u0.__s0.lIdHi = 0;
            header.m_HitCache.___u0.__s0.lIdLo = 21;
            const float vertices[3][3] = {
                {-1000.0f, 0.0f, -1000.0f},
                {1000.0f, 0.0f, -1000.0f},
                {0.0f, 0.0f, 1000.0f}
            };
            float localVertices[3][3];
            for (int i = 0; i < 3; ++i)
                m_CollisionBox.GetLocalPoint(localVertices[i], vertices[i]);
            std::memcpy(buffer, &header, sizeof(header));
            std::memcpy(buffer + sizeof(header), localVertices, sizeof(localVertices));
            *count = 1;
            return true;
        }

        int GatherCalls = 0;
    };

    class CollisionPlayer final : public ZPlayer
    {
    public:
        using ZPlayer::ZPlayer;
        void ControlBody() override { ADD_FAILURE(); }
    };

    class SphereMovementProbe final : public ZMovementBase
    {
    public:
        explicit SphereMovementProbe(ZPlayer* player) : ZMovementBase(player, 0) {}

        void Move(const float* matrix, const float* position, float* newMatrix,
            float* newPosition, float* speed) override
        {
            ++MoveCalls;
            ASSERT_NE(m_pCollisionData, nullptr);
            EXPECT_TRUE(m_pCollisionData->IsLocked());
            StripsAtMove = m_pCollisionData->StripCount();
            EXPECT_FLOAT_EQ(m_fFrameTime, g_pSysInterface->DeltaFrameTime);
            EXPECT_FLOAT_EQ(m_fDeltaFrameTime, g_pSysInterface->DeltaFrameTime);
            std::memcpy(newMatrix, matrix, 9 * sizeof(float));
            vadd(newPosition, position, speed);
            // Only animation/displacement generation is replaced. Keep the real
            // movement collision gate and concrete moving-sphere solver intact.
            Grounded = CheckMovingSphereCollision(&m_pPlayer->m_SphereImpact,
                matrix, position, newMatrix, newPosition, speed);
            m_pPlayer->SetGroundContact(Grounded);
        }

        void FrameUpdate() override
        {
            ++FrameUpdates;
            EXPECT_EQ(m_pCollisionData, nullptr);
            EXPECT_FALSE(ZCollisionBase::s_pCollisionBase->IsCollisionBoxLocked());
        }

        int MoveCalls = 0;
        int FrameUpdates = 0;
        uint32_t StripsAtMove = 0;
        bool Grounded = false;
    };

    class PlayerCollisionGatherTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().DeltaFrameTime = 1.0f / 60.0f;
            SysInterface().m_fFramesPerSecond = 60.0f;
            SysInterface().FrameTime = TIMETYPE(0);
            SysInterface().m_pSoundDll = nullptr;
            SysInterface().WindowFirst = nullptr;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 8192, 16384);
            ZCollisionBase::s_pCollisionBase = &Collision;
            Base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            Player = ZUniMemory::New<CollisionPlayer>("collision gather player", Base);
            Player->m_eStatus = ZGEOM::STATUS_New;
            Player->m_vCenterSize = ZVector3(10.0f, 40.0f, 10.0f);
            Player->m_vCenterSpeed = ZVector3(0.0f, -7.0f, 0.0f);
            Player->m_SphereImpact = {};
            Movement = ZUniMemory::New<SphereMovementProbe>(Player);
            // No animation or control arbitration is needed: exercise the public
            // MovementControl with its real, already-active movement state.
            Player->m_pActiveMovement = Movement;
        }

        void TearDown() override
        {
            Player->m_pActiveMovement = nullptr;
            ZUniMemory::Delete(Movement);
            Base->SetParent(nullptr);
            Base->SetPrev(nullptr);
            Base->SetNext(nullptr);
            Base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(Player);
            Base->m_pExtraGeom = nullptr;
            Base->~ZBaseGeom();
            EngineFixture::TearDown();
        }

        void ExpectMovement(bool collisionEnabled, bool displayBounds)
        {
            if (!collisionEnabled)
                Player->DisableCollision();
            Player->DisplayCollisionsBounds(displayBounds);
            ASSERT_EQ(Player->IsCollisionEnabled(), collisionEnabled);
            ASSERT_EQ(Player->m_bDisplayCollisionsBounds, displayBounds);
            ASSERT_EQ(Player->GetGroundAnimation(), nullptr);

            ZMat3x3 matrix, newMatrix;
            mreset(matrix);
            ZVector3 position(0.0f, 42.0f, 0.0f);
            ZVector3 newPosition;
            Player->MovementControl(matrix.data, position.Get(), newMatrix.data, newPosition.Get());

            EXPECT_EQ(Collision.GatherCalls, collisionEnabled ? 1 : 0);
            EXPECT_EQ(Movement->MoveCalls, 1);
            EXPECT_EQ(Movement->FrameUpdates, 1);
            EXPECT_EQ(Movement->StripsAtMove, collisionEnabled ? 1u : 0u);
            EXPECT_EQ(Movement->m_pCollisionData, nullptr);
            EXPECT_FALSE(Collision.IsCollisionBoxLocked());
            EXPECT_EQ(Movement->Grounded, collisionEnabled);
            EXPECT_EQ(Player->GetGroundContact(), collisionEnabled);
            EXPECT_EQ(Player->m_SphereImpact.m_bGroundContact, collisionEnabled);
            EXPECT_FLOAT_EQ(newPosition.x, 0.0f);
            EXPECT_FLOAT_EQ(newPosition.z, 0.0f);
            for (int i = 0; i < 9; ++i)
                EXPECT_FLOAT_EQ(newMatrix.data[i], matrix.data[i]);

            if (collisionEnabled)
            {
                EXPECT_NEAR(newPosition.y, 40.0f * (1.0f + 0.00012207031f), 0.0001f);
                EXPECT_GT(Player->m_vCenterSpeed.y, -7.0f);
                EXPECT_LE(Player->m_vCenterSpeed.y, 0.0f);
                EXPECT_EQ(Player->m_SphereImpact.m_iGroundMaterial, 1);
                ASSERT_EQ(Player->m_SphereImpact.m_lNrActiveImpacts, 1u);
                const auto& impact = Player->m_SphereImpact.m_ActiveImpacts[0];
                EXPECT_EQ(impact.m_lType, 64u);
                EXPECT_EQ(impact.m_lImpactTriangleNr, 101u);
                EXPECT_EQ(impact.m_StripId.___u0.__s0.lIdLo, 21u);
                EXPECT_FALSE(impact.m_bInvalid);
            }
            else
            {
                EXPECT_FLOAT_EQ(newPosition.y, 35.0f);
                EXPECT_FLOAT_EQ(Player->m_vCenterSpeed.y, -7.0f);
                EXPECT_EQ(Player->m_SphereImpact.m_lNrActiveImpacts, 0u);
            }
        }

    private:
        SavedValue<ZGeomBuffer*> SavedGeoms {ZGeomBuffer::m_Instance};
        SavedValue<ZEventBuffer*> SavedEvents {ZEventBuffer::m_Instance};
        SavedValue<uint32_t> SavedDeleteType {ZGeomBuffer::m_lDeleteGeomType};
        SavedValue<const char*> SavedName {g_pGeomName};
        SavedValue<ZBaseGeom*> SavedBase {g_pBaseGeom};
        SavedValue<ZCollisionBase*> SavedCollision {ZCollisionBase::s_pCollisionBase};
        SavedValue<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials {BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        SavedValue<TScenePropertyID> SavedDust {ZIKLNKOBJ::ContactDepris};
        SavedValue<TAudioPropertyID> SavedContactSound {ZLNKWHANDS::m_MaterialProperty_SoundContact};
        SavedValue<TAudioPropertyID> SavedSoundMaterial {ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        SavedValue<ZMSGID> SavedCutEnd {ZLNKWHANDS::s_msgCutSequenceEnd};
        SavedValue<bool> SavedStaticAnims {ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        SavedValue<int32_t> SavedMovementSound {ZMovementBase::m_lContactSoundProperty};
        EmptyMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        GatheringRecorder Collision;
        ZBaseGeom* Base = nullptr;
        CollisionPlayer* Player = nullptr;
        SphereMovementProbe* Movement = nullptr;
    };
}

// PC 0x529FC0: gathering must follow collision enablement, not debug display.
TEST_F(PlayerCollisionGatherTest, CollisionEnabledDisplayDisabledGathersAndLandsOnFloor)
{
    ExpectMovement(true, false);
}

TEST_F(PlayerCollisionGatherTest, CollisionEnabledDisplayEnabledStillGathersAndLandsOnFloor)
{
    ExpectMovement(true, true);
}

TEST_F(PlayerCollisionGatherTest, CollisionDisabledDisplayEnabledDoesNotGatherOrLand)
{
    ExpectMovement(false, true);
}

TEST_F(PlayerCollisionGatherTest, CollisionDisabledDisplayDisabledDoesNotGatherOrLand)
{
    ExpectMovement(false, false);
}

namespace
{
    class DynamicGroupLineCollisionTest : public Tests::EngineFixture
    {
    protected:
        struct PackedTriangle
        {
            SPrimStripsWintel Header {};
            float Vertices[3][9] { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 } };
            uint16_t Indices[5] { 1, 3, 0, 1, 2 };
        };

        struct StripTreeData
        {
            uint32_t ObjectsOffset = offsetof(StripTreeData, Objects);
            ZVector3 Origin { 0.0f };
            float Scale = 1.0f;
            ZNodeCompiled Root { 0x8008u, 0, 0 };
            CObjectInfo Objects[1] { { 0, 0, 0, 0, 65535, 65535, 65535 } };
        };
        static_assert(offsetof(StripTreeData, Root) == 0x14);

        void SetUp() override
        {
            PreviousRender = g_pRenderDll;
            PreviousHandle = g_apPrimHandleToPointerTable[1];
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 8192, 16384);
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Render->m_pPrimControl = ZUniMemory::New<ZPrimControlWintel>(false);
            Render->m_pPrimBuffer = reinterpret_cast<char*>(&Triangle);
            g_pRenderDll = Render;
            g_apPrimHandleToPointerTable[1] = &Triangle.Header;
            Triangle.Header.lType = EPrimType::PTSTRIP;
            Triangle.Header.lColiBits = 0x20u;
            Triangle.Header.lVertices = static_cast<uint32_t>(offsetof(PackedTriangle, Vertices));
            Triangle.Header.lIndices = static_cast<uint32_t>(offsetof(PackedTriangle, Indices));
            Triangle.Header.lColiId = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&StripTree));
            StripTree.Init(&TreeData);
            StripId.___u0.__s0.lIdHi = 1;
            StripId.___u0.__s0.lIdLo = (2u << 16) | 3u;
            Collision.m_pUniqueSubStripInfo = &StripId;
            ZCollisionBase::s_pCollisionBase = &Collision;

            Root = ZUniMemory::New<ZTreeGroup>("dynamic collision root", MakeBase(nullptr, 0x20u, ZVector3(0.0f)));
            InitChildren(Root);
            Root->m_bDynamicContainer = true;
            Root->m_pDynamicTree = ZUniMemory::New<CQuadtree>(16);
            Outer = MakeGroup("dynamic target", Root, 0x20u, ZVector3(10.0f, 20.0f, 30.0f));
            // A group has GT_Groups, and its mask need not match the leaf query.
            Inner = MakeGroup("nested target", Outer, 1u, ZVector3(2.0f, 3.0f, 4.0f));
            Far = MakeLeaf(Inner, ZVector3(1.0f, 2.0f, 5.0f));
            Near = MakeLeaf(Inner, ZVector3(1.0f, 2.0f, 3.0f));
            // Keep the real quadtree candidate callback, compiled strip tree and Wintel narrowphase.
            Root->m_pDynamicTree->AddMinMax(16384, 16384, 16384, 49152, 49152, 49152,
                Outer->BaseGeom()->GetRef());
        }

        void TearDown() override
        {
            auto* tree = Root->m_pDynamicTree;
            tree->Delete(static_cast<CQuadtreeObj*>(tree->m_pRoot->m_tObjectList.GetHead()));
            for (uint32_t i = 0; i < BaseCount; ++i)
            {
                Bases[i]->SetParent(nullptr);
                Bases[i]->SetPrev(nullptr);
                Bases[i]->SetNext(nullptr);
                Bases[i]->m_lControl = 0x80000000u;
            }
            while (BaseCount)
            {
                auto* base = Bases[--BaseCount];
                if (auto* geom = base->GetGeom())
                {
                    InitChildren(geom_cast<ZGROUP>(geom));
                    ZUniMemory::Delete(geom);
                    base->m_pExtraGeom = nullptr;
                }
                base->~ZBaseGeom();
            }
            Render->m_pPrimBuffer = nullptr;
            ZUniMemory::Delete(Render);
            g_pRenderDll = PreviousRender;
            g_apPrimHandleToPointerTable[1] = PreviousHandle;
            Collision.m_pUniqueSubStripInfo = nullptr;
            EngineFixture::TearDown();
        }

        static void InitChildren(ZGROUP* group)
        {
            group->m_pGroupFirst = nullptr;
            group->m_pGroupLast = nullptr;
            group->m_NrAttachGeom = 0;
        }

        ZBaseGeom* MakeBase(ZGROUP* parent, uint32_t control, const ZVector3& position)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            Bases[BaseCount++] = base;
            base->m_lControl = control;
            base->m_vPos = position;
            base->m_vSize = ZVector3(20.0f);
            if (parent)
            {
                base->SetParent(parent->BaseGeom());
                base->SetPrev(parent->m_pGroupLast);
                if (parent->m_pGroupLast)
                    parent->m_pGroupLast->SetNext(base);
                else
                    parent->m_pGroupFirst = base;
                parent->m_pGroupLast = base;
                ++parent->m_NrAttachGeom;
            }
            return base;
        }

        ZGROUP* MakeGroup(const char* name, ZGROUP* parent, uint32_t control, const ZVector3& position)
        {
            auto* group = ZUniMemory::New<ZGROUP>(name, MakeBase(parent, control, position));
            InitChildren(group);
            return group;
        }

        ZBaseGeom* MakeLeaf(ZGROUP* parent, const ZVector3& position)
        {
            auto* base = MakeBase(parent, 0x20u, position);
            base->m_lPrim = 1;
            base->m_vCen = ZVector3(2.0f, 2.0f, 0.0f);
            base->m_vSize = ZVector3(2.0f, 2.0f, 0.25f);
            return base;
        }

        bool Query(SExtendedImpactInfo& impact, eGlobalTreeType type = GT_StdObjs, uint32_t mask = 0x20u)
        {
            impact.m_BoneId = 0;
            const float start[3] { 14, 26, 33 };
            const float direction[3] { 0, 0, 8 };
            return Collision.CalcDynamicLineCollision(&impact, Root, type, start, direction, false, mask);
        }

        SavedValue<ZGeomBuffer*> SavedGeoms { ZGeomBuffer::m_Instance };
        SavedValue<ZEventBuffer*> SavedEvents { ZEventBuffer::m_Instance };
        SavedValue<uint32_t> SavedDeleteType { ZGeomBuffer::m_lDeleteGeomType };
        SavedValue<const char*> SavedName { g_pGeomName };
        SavedValue<ZBaseGeom*> SavedBase { g_pBaseGeom };
        SavedValue<ZCollisionBase*> SavedCollision { ZCollisionBase::s_pCollisionBase };
        ZCollisionWintel Collision { false };
        ZRenderBaseDll* Render = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        void* PreviousHandle = nullptr;
        PackedTriangle Triangle;
        StripTreeData TreeData;
        ZOctreeCompiled StripTree;
        STempStripsUniqueId StripId {};
        ZBaseGeom* Bases[8] {};
        uint32_t BaseCount = 0;
        ZTreeGroup* Root = nullptr;
        ZGROUP* Outer = nullptr;
        ZGROUP* Inner = nullptr;
        ZBaseGeom* Far = nullptr;
        ZBaseGeom* Near = nullptr;
    };
}

TEST_F(DynamicGroupLineCollisionTest, NestedDynamicGroupHitsRealClosestPackedLeaf)
{
    ASSERT_EQ(Inner->GetBoundTreeType(), GT_Groups);
    ASSERT_EQ(Inner->BaseGeom()->Control() & 0x20u, 0u);
    SExtendedImpactInfo impact;
    ASSERT_TRUE(Query(impact));
    EXPECT_EQ(impact.pBaseGeom, Near);
    EXPECT_FLOAT_EQ(impact.fPercent, 0.5f);
    EXPECT_FLOAT_EQ(impact.vPosition.x, 1.0f);
    EXPECT_FLOAT_EQ(impact.vPosition.y, 1.0f);
    EXPECT_FLOAT_EQ(impact.vPosition.z, 0.0f);
    EXPECT_FLOAT_EQ(impact.vP1.x, 0.0f);
    EXPECT_FLOAT_EQ(impact.vP2.x, 4.0f);
    EXPECT_FLOAT_EQ(impact.vP3.y, 4.0f);
    EXPECT_EQ(impact.lTriangleNr, 2);
    EXPECT_EQ(impact.m_HitCache.___u0.__s0.lIdHi, 1u);
    EXPECT_EQ(impact.m_HitCache.___u0.__s0.lIdLo, (2u << 16) | 3u);

    // Visiting a farther sibling after the nearest must not replace or erase the hit.
    Far->m_vPos.z = 3.0f;
    Near->m_vPos.z = 5.0f;
    SExtendedImpactInfo reversed;
    ASSERT_TRUE(Query(reversed));
    EXPECT_EQ(reversed.pBaseGeom, Far);
    EXPECT_FLOAT_EQ(reversed.fPercent, 0.5f);
}

TEST_F(DynamicGroupLineCollisionTest, RecursionRejectsDisabledAndZeroLowByteChildren)
{
    Far->m_lControl = 0;
    const uint32_t rejected[] { 0x420u, 0x820u, 0xC20u, 0x10000u, 0u };
    for (uint32_t control : rejected)
    {
        SCOPED_TRACE(control);
        Near->m_lControl = control;
        SExtendedImpactInfo impact;
        EXPECT_FALSE(Query(impact));
        EXPECT_FLOAT_EQ(impact.fPercent, 1.0f);
    }
    Near->m_lControl = 0x20u;
    for (uint32_t control : rejected)
    {
        SCOPED_TRACE(control);
        Inner->BaseGeom()->m_lControl = control;
        SExtendedImpactInfo impact;
        EXPECT_FALSE(Query(impact));
    }
    Inner->BaseGeom()->m_lControl = 1;
    SExtendedImpactInfo restored;
    EXPECT_TRUE(Query(restored));
    EXPECT_EQ(restored.pBaseGeom, Near);
}

TEST_F(DynamicGroupLineCollisionTest, LeavesStillRequireMatchingMaskAndBoundTreeType)
{
    Far->m_lControl = 0;
    Near->m_lControl = 0x40u;
    SExtendedImpactInfo maskMiss;
    EXPECT_FALSE(Query(maskMiss));
    Near->m_lControl = 0x20u;
    SExtendedImpactInfo typeMiss;
    EXPECT_FALSE(Query(typeMiss, GT_Groups));
    SExtendedImpactInfo valid;
    EXPECT_TRUE(Query(valid));
    EXPECT_EQ(valid.pBaseGeom, Near);
}

TEST_F(DynamicGroupLineCollisionTest, GroupAabbAndIncomingClosestLimitPruneRecursion)
{
    Inner->BaseGeom()->m_vCen = ZVector3(100.0f);
    SExtendedImpactInfo boundsMiss;
    EXPECT_FALSE(Query(boundsMiss));
    Inner->BaseGeom()->m_vCen = ZVector3(0.0f);
    SExtendedImpactInfo limitMiss;
    limitMiss.fPercent = 0.25f;
    EXPECT_FALSE(Query(limitMiss));
    EXPECT_FLOAT_EQ(limitMiss.fPercent, 0.25f);
    SExtendedImpactInfo valid;
    EXPECT_TRUE(Query(valid));
    EXPECT_FLOAT_EQ(valid.fPercent, 0.5f);
}
