#include <Tests/EngineFixture.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Physics/Fysix/ConstrainedParticleSystem.h>
#include <Glacier/Physics/SFastBoxColiTri.h>
#include <Glacier/Physics/SCapsuleColiInfo.h>
#include <Glacier/Physics/ZCommonAlgorithms.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Physics/ZCollisionBox.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Physics/ZFastBoxColi.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Prim/EPrimType.h>
#include <Glacier/Render/Prim/SPrimStripsWintel.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZSTL/CObjectInfo.h>
#include <Glacier/ZUniMemory.h>
#include <cmath>
#include <cstddef>
#include <initializer_list>

namespace
{
    using namespace Glacier;

    struct CollectionTreeHeader
    {
        uint32_t ObjectsOffset;
        ZVector3 Origin;
        float Scale;
    };

    struct CollectionRoomMetadata
    {
        uint32_t AxisAligned;
        ZMat3x3 Transform;
        ZVector3 Center;
        ZVector3 Size;
        ZVector3 Position;
        ZREF Room;
        ZREF Object;
    };


    struct CollectionRoomTree
    {
        CollectionTreeHeader Header {};
        ZNodeCompiled Root {};
        CObjectInfo Object {};
        CollectionRoomMetadata Metadata {};
    };

    struct CollectionLeafTree
    {
        CollectionTreeHeader Header {};
        ZNodeCompiled Root {};
        CObjectInfo Object {};
    };


    struct CollectionFloor
    {
        SPrimStripsWintel Header {};
        float Vertices[4][9] {}; // Native PC strip vertices have a 36-byte stride.
        uint16_t Indices[6] {1, 4, 0, 1, 2, 3};
    };

    // No collision-result overrides: room broadphase, geometry broadphase,
    // primitive tree callbacks and Wintel extraction all execute production code.
    class RagdollCollisionCollectionTest : public Tests::EngineFixture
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
            PreviousCollision = ZCollisionBase::s_pCollisionBase;
            PreviousRender = g_pRenderDll;
            PreviousHandle = g_apPrimHandleToPointerTable[1];
            PreviousWater = ConstrainedParticleSystem::m_pWaterBoxManager;
            EngineFixture::SetUp();
            ASSERT_EQ(offsetof(CollectionRoomMetadata, Room), 0x4Cu);
            ASSERT_EQ(offsetof(CollectionLeafTree, Root), 0x14u);
            ASSERT_EQ(offsetof(CollectionRoomTree, Root), 0x14u);
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            Root = Make<ZROOM>("collection root");
            Room = Make<ZROOM>("collection room");
            Floor = Make<ZSTDOBJ>("collection floor");
            ASSERT_NE(Root, nullptr);
            ASSERT_NE(Room, nullptr);
            ASSERT_NE(Floor, nullptr);
            EngineData().m_pRoot = Root;
            Root->m_bDynamicContainer = true; // A legal root with no dynamic candidates.
            Room->BaseGeom()->m_pParent = Root->BaseGeom();
            Floor->BaseGeom()->m_pParent = Room->BaseGeom();
            Floor->BaseGeom()->m_lControl = 0x20u;
            Floor->BaseGeom()->m_lPrim = 1;
            Floor->BaseGeom()->m_vSize = ZVector3(1024, 1, 1024);

            Rooms.Header.ObjectsOffset = offsetof(CollectionRoomTree, Object);
            Rooms.Header.Scale = 1.0f;
            Rooms.Root.m_iInfo = 0x8008u;
            Rooms.Object = {offsetof(CollectionRoomTree, Metadata), 30720, 30720, 30720, 34816, 34816, 34816};
            Rooms.Metadata.AxisAligned = 1;
            Rooms.Metadata.Transform.Reset();
            Rooms.Metadata.Size = ZVector3(2048.0f);
            Rooms.Metadata.Room = Room->GetRef();
            RoomTree.Init(&Rooms);
            InitLeaf(GeomTree, Geoms, Floor->GetRef());
            InitLeaf(StripTree, Strips, sizeof(STempStripsUniqueId));
            Room->m_pGlobalTrees[GT_StdObjs] = &GeomTree;

            Collision = ZUniMemory::New<ZCollisionWintel>(false);
            Collision->m_pRoomColiTree = &RoomTree;
            Collision->m_pUniqueSubStripInfo = UniqueStrips;
            Collision->m_lUniqueSubStripInfoCount = 2;
            ZCollisionBase::s_pCollisionBase = Collision;
            UniqueStrips[1].___u0.__s0.lIdLo = (2u << 16) | 4u;
            UniqueStrips[1].___u0.__s0.lIdHi = 1;
            Packed.Header.lType = EPrimType::PTSTRIP;
            Packed.Header.lColiBits = 0x20u;
            Packed.Header.lNrStrips = 1;
            Packed.Header.lNrEntries = 4;
            Packed.Header.lIndicesCount = 6;
            Packed.Header.lVertices = offsetof(CollectionFloor, Vertices);
            Packed.Header.lIndices = offsetof(CollectionFloor, Indices);
            Packed.Header.lColiId = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&StripTree));
            ASSERT_EQ(Packed.Header.lColiId & 1u, 0u);
            const float vertices[4][3] {{-1024, 0, -1024}, {1024, 0, -1024},
                {-1024, 0, 1024}, {1024, 0, 1024}};
            for (int i = 0; i < 4; ++i)
                vcpy(Packed.Vertices[i], vertices[i]);
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Render->m_pPrimControl = ZUniMemory::New<ZPrimControlWintel>(false);
            Render->m_pPrimBuffer = reinterpret_cast<char*>(&Packed);
            g_pRenderDll = Render;
            g_apPrimHandleToPointerTable[1] = &Packed.Header;
            ConstrainedParticleSystem::m_pWaterBoxManager = nullptr;
        }

        void TearDown() override
        {
            EngineData().m_pRoot = nullptr;
            if (Room) Room->m_pGlobalTrees[GT_StdObjs] = nullptr;
            // Parent transforms only: no intrusive group ownership was installed.
            for (auto* geom : {static_cast<ZGEOM*>(Floor), static_cast<ZGEOM*>(Room), static_cast<ZGEOM*>(Root)})
            {
                if (!geom) continue;
                auto* base = geom->BaseGeom();
                base->m_pParent = nullptr;
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lPrim = 0;
                base->m_lControl = 0;
                geom->Delete();
            }
            if (Collision)
            {
                Collision->m_pRoomColiTree = nullptr;
                Collision->m_pUniqueSubStripInfo = nullptr;
            }
            ZUniMemory::Delete(Collision);
            if (Render) Render->m_pPrimBuffer = nullptr;
            ZUniMemory::Delete(Render);
            g_apPrimHandleToPointerTable[1] = PreviousHandle;
            g_pRenderDll = PreviousRender;
            ZCollisionBase::s_pCollisionBase = PreviousCollision;
            ConstrainedParticleSystem::m_pWaterBoxManager = PreviousWater;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T> T* Make(const char* name)
        {
            auto* base = EngineData().m_pGeomBuffer->AllocGeom(name, T::m_TypeId, nullptr);
            if (!base) return nullptr;
            base->m_mMat.Reset();
            base->m_vPos = base->m_vCen = base->m_vSize = ZVector3(0.0f);
            base->m_lControl = base->m_lPrim = 0;
            return static_cast<T*>(base->GetGeom());
        }

        static void InitLeaf(ZOctreeCompiled& tree, CollectionLeafTree& data, uint32_t id)
        {
            data.Header.ObjectsOffset = offsetof(CollectionLeafTree, Object);
            data.Header.Scale = 1.0f;
            data.Root.m_iInfo = 0x8008u;
            data.Object = {id, 31744, 32767, 31744, 33792, 32769, 33792};
            tree.Init(&data);
        }

        static void SetBox(ZFastBoxColi& box, ZVector3 center = ZVector3(0.0f), bool refresh = true)
        {
            ZMat3x3 identity;
            identity.Reset();
            ZVector3 size(64.0f);
            box.SetBox(center, identity, size, refresh);
        }

        void ExpectFaces(ZFastBoxColi& box, const ZVector3& normal)
        {
            ASSERT_EQ(box.GetNumFaces(), 2u);
            ASSERT_EQ(box.GetFacesPtr()->Count(), 2);
            EXPECT_EQ(box.GetFacesPtr()->EleSize * sizeof(uint32_t), sizeof(SFastBoxColiTri));
            RefRun run;
            box.GetFacesPtr()->RunInitNxtRef(&run);
            for (int i = 0; i < 2; ++i)
            {
                const auto* face = reinterpret_cast<const SFastBoxColiTri*>(box.GetFacesPtr()->RunNxtRefPtr(&run));
                ASSERT_NE(face, nullptr);
                EXPECT_EQ(face->m_rGeom, Floor->GetRef());
                EXPECT_NEAR(face->m_vTriNorm.x, normal.x, 0.00001f);
                EXPECT_NEAR(face->m_vTriNorm.y, normal.y, 0.00001f);
                EXPECT_NEAR(face->m_vTriNorm.z, normal.z, 0.00001f);
                // Independently multiply the stored inverse by its edge/normal basis.
                const ZVector3 rows[] {face->m_avVerts[1] - face->m_avVerts[0],
                    face->m_avVerts[2] - face->m_avVerts[0], face->m_vTriNorm};
                for (int row = 0; row < 3; ++row)
                    for (int col = 0; col < 3; ++col)
                    {
                        double result = 0.0;
                        for (int k = 0; k < 3; ++k)
                            result += static_cast<double>(rows[row].Get()[k]) * face->m_mTri.data[k * 3 + col];
                        EXPECT_NEAR(result, row == col ? 1.0 : 0.0, 0.0001);
                    }
            }
            EXPECT_EQ(box.GetFacesPtr()->RunNxtRefPtr(&run), nullptr);
        }

        ZROOM* Root = nullptr;
        ZROOM* Room = nullptr;
        ZSTDOBJ* Floor = nullptr;
        ZCollisionWintel* Collision = nullptr;
        ZRenderBaseDll* Render = nullptr;
        CollectionRoomTree Rooms {};
        CollectionLeafTree Geoms {}, Strips {};
        ZOctreeCompiled RoomTree, GeomTree, StripTree;
        CollectionFloor Packed {};
        STempStripsUniqueId UniqueStrips[2] {};

    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZCollisionBase* PreviousCollision = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        void* PreviousHandle = nullptr;
        ZWaterBoxManager* PreviousWater = nullptr;
    };

    TEST_F(RagdollCollisionCollectionTest, WintelQueryExtractsPackedFloorThroughAllThreeTrees)
    {
        alignas(ZRawStrip) char buffer[4096] {};
        uint32_t count = 999;
        ZMat3x3 matrix;
        matrix.Reset();
        ZVector3 center(0.0f), size(64.0f);
        ASSERT_TRUE(Collision->GetStripsInsideBox(&count, buffer, sizeof(buffer), matrix.data,
            center, size, 0x20u, true, true, false, GT_StdObjs));
        ASSERT_EQ(count, 1u);
        const auto* raw = reinterpret_cast<const ZRawStrip*>(buffer);
        EXPECT_EQ(raw->m_pBaseGeom, Floor->BaseGeom());
        EXPECT_EQ(raw->m_lLength, 4u);
        EXPECT_EQ(raw->m_HitCache.___u0.lId, UniqueStrips[1].___u0.lId);
        const auto* vertices = reinterpret_cast<const ZVector3*>(raw + 1);
        for (int i = 0; i < 4; ++i)
            EXPECT_EQ(vertices[i], ZVector3(Packed.Vertices[i]));
        count = 999;
        EXPECT_FALSE(Collision->GetStripsInsideBox(&count, buffer, 0x497, matrix.data,
            center, size, 0x20u, true, true, false, GT_StdObjs));
        EXPECT_EQ(count, 0u);
    }

    TEST_F(RagdollCollisionCollectionTest, FastBoxCollectsBothWindingsAndStoresNativeFaceRecords)
    {
        ZFastBoxColi box(10.0f, 0x20);
        box.EnableExtendedMode(true);
        SetBox(box);
        ExpectFaces(box, ZVector3(0, 1, 0));
    }

    TEST_F(RagdollCollisionCollectionTest, RotatedTranslatedQueryReturnsWorldSpaceFloor)
    {
        ZFastBoxColi box(0.0f, 0x20);
        box.EnableExtendedMode(true);
        ZMat3x3 matrix;
        matrix.Reset();
        matrix.XAxis() = ZVector3(0, 0, -1);
        matrix.ZAxis() = ZVector3(1, 0, 0);
        ZVector3 center(32, 10, -48), size(64.0f);
        box.SetBox(center, matrix, size, true);
        ExpectFaces(box, ZVector3(0, 1, 0));
        RefRun run;
        box.GetFacesPtr()->RunInitNxtRef(&run);
        const auto* face = reinterpret_cast<const SFastBoxColiTri*>(box.GetFacesPtr()->RunNxtRefPtr(&run));
        ASSERT_NE(face, nullptr);
        EXPECT_EQ(face->m_avVerts[0], ZVector3(Packed.Vertices[0]));
        EXPECT_EQ(face->m_avVerts[1], ZVector3(Packed.Vertices[1]));
        EXPECT_EQ(face->m_avVerts[2], ZVector3(Packed.Vertices[2]));
    }

    TEST_F(RagdollCollisionCollectionTest, RefreshClearsOldFacesAndHonorsPrimitiveCollisionMask)
    {
        ZFastBoxColi box(10.0f, 0x20);
        box.EnableExtendedMode(true);
        SetBox(box);
        ASSERT_EQ(box.GetNumFaces(), 2u);
        Packed.Header.lColiBits = 0x04u;
        SetBox(box); // Geometry mask still matches; extraction must reject the primitive.
        EXPECT_EQ(box.GetNumFaces(), 0u);
        EXPECT_EQ(box.GetFacesPtr()->Count(), 0);
        Packed.Header.lColiBits = 0x20u;
        SetBox(box);
        ExpectFaces(box, ZVector3(0, 1, 0));
        SetBox(box, ZVector3(0, 512, 0), false);
        EXPECT_EQ(box.GetNumFaces(), 0u);
        EXPECT_EQ(box.GetFacesPtr()->Count(), 0);
    }

    TEST_F(RagdollCollisionCollectionTest, WallCollectionRetainsInwardNormal)
    {
        for (auto& vertex : Packed.Vertices)
        {
            vertex[1] = vertex[0];
            vertex[0] = 0;
        }
        Floor->BaseGeom()->m_vSize = ZVector3(1, 1024, 1024);
        for (auto* object : {&Geoms.Object, &Strips.Object})
            *object = {object->iID, 32767, 31744, 31744, 32769, 33792, 33792};
        ZFastBoxColi box(0.0f, 0x20);
        box.EnableExtendedMode(true);
        SetBox(box);
        ExpectFaces(box, ZVector3(-1, 0, 0));
    }

    TEST_F(RagdollCollisionCollectionTest, ParticleWallCrossingUsesCollectedInverseAndNormal)
    {
        for (auto& vertex : Packed.Vertices)
        {
            vertex[1] = vertex[0];
            vertex[0] = 0;
        }
        Floor->BaseGeom()->m_vSize = ZVector3(1, 1024, 1024);
        for (auto* object : {&Geoms.Object, &Strips.Object})
            *object = {object->iID, 32767, 31744, 31744, 32769, 33792, 33792};
        ConstrainedParticleSystem system(3, 6);
        system.m_pLnkObj = nullptr;
        for (int i = 0; i < 6; ++i)
        {
            system.InitParticle(i, ZVector3(16, 0, 0), ZVector3(32, 0, 0), 1.0f);
            system.m_pParticles[i].ok_x = ZVector3(-16, 0, 0);
        }
        system.FindFaces();
        ASSERT_NE(system.m_pFastBox, nullptr);
        ExpectFaces(*system.m_pFastBox, ZVector3(-1, 0, 0));
        SRagdollCollisionInfo info {};
        system.HandleCollision(info);
        EXPECT_NEAR(system.m_pParticles[5].x.x, -15.0f, 0.0001f);
        EXPECT_NEAR(system.m_pParticles[5].v.x, 0.0f, 0.0001f);
    }

    TEST_F(RagdollCollisionCollectionTest, CollectedFloorCapsuleContactUsesPCPenetrationAndFrictionWithoutBounce)
    {
        ZFastBoxColi box(10.0f, 0x20);
        box.EnableExtendedMode(true);
        SetBox(box);
        ExpectFaces(box, ZVector3(0, 1, 0));
        RefRun run;
        box.GetFacesPtr()->RunInitNxtRef(&run);
        const auto* triangle = reinterpret_cast<const SFastBoxColiTri*>(box.GetFacesPtr()->RunNxtRefPtr(&run));
        ASSERT_NE(triangle, nullptr);
        EXPECT_EQ(triangle->m_rGeom, Floor->GetRef());
        // Both endpoints project strictly inside the first extracted triangle.
        // PC 0x581E70 selects endpoint 1 on this equal-distance tie.
        float from[3] {-32, 8, -256};
        float to[3] {32, 8, -256};
        float fromVelocity[3] {2, -4, 0};
        float toVelocity[3] {2, -4, 0};
        SCapsuleColiInfo contact;
        ASSERT_TRUE(ZCommonAlgorithms::CollideCapsuleAndTriangle(from, to, 13.0f, triangle, contact));
        EXPECT_FLOAT_EQ(contact.t0, 1.0f);
        EXPECT_FLOAT_EQ(contact.fScaledDist, 5.0f);
        EXPECT_EQ(contact.vDir, ZVector3(0, -1, 0));
        // PC 0x583540 removes the incoming normal velocity and the tangent here;
        // it does not convert the penetration correction into upward velocity.
        ZCommonAlgorithms::PullTriangleCyl2(from, to, fromVelocity, toVelocity, contact);
        EXPECT_EQ(ZVector3(from), ZVector3(-32, 8, -256));
        EXPECT_EQ(ZVector3(to), ZVector3(32, 13, -256));
        EXPECT_EQ(ZVector3(fromVelocity), ZVector3(2, -4, 0));
        EXPECT_EQ(ZVector3(toVelocity), ZVector3(0.0f));
    }

    TEST_F(RagdollCollisionCollectionTest, MoveRagdollRepeatedFloorCrossingsUseCollectedFaces)
    {
        // Isolate collection + MoveRagdoll's production particle/plane response
        // from the independently owned angular/body constraint solver.
        ConstrainedParticleSystem system(3, 6);
        ZUniMemory::DeleteArray(system.m_pConstraints, system.m_iNumConstraints);
        ZUniMemory::DeleteArray(system.m_pSpecialConstraints, system.m_iNumSpecialConstraints);
        system.m_pConstraints = nullptr;
        system.m_pSpecialConstraints = nullptr;
        system.m_iNumConstraints = 0;
        system.m_iNumSpecialConstraints = 0;
        system.m_bFollow = false;
        system.m_pLnkObj = nullptr;
        for (int i = 0; i < 6; ++i)
            system.InitParticle(i, ZVector3(0, 16, 0), ZVector3(0.0f), 1.0f);
        // PC HandleCollision 0x56CC90 / projection 0x584FB0 uses radius 15,
        // without a .99 skin factor. This ray crosses on substep 2 of 4.
        // MoveRagdoll 0x56F970 then integrates two more dry substeps: starting
        // from y=15 and zero velocity, y3=15-g and y4=15-g*(2+d).
        // PC g_lGravity 0x7FE568 is 1500; dt=.02 gives g=.0500000235 and
        // d=pow(1-.01,.25)=.99749057, hence final y=14.8501254, not 15.
        constexpr double substepGravity = (2.0 * 0.02 * 0.02 / 16.0) * 1500.0 * 0.66666698;
        const double substepDamping = std::pow(1.0 - system.m_fDamping, 0.25);
        const double expectedFinalY = 15.0 - substepGravity * (2.0 + substepDamping);
        for (int frame = 0; frame < 128; ++frame)
        {
            SCOPED_TRACE(frame);
            for (int i = 0; i < 6; ++i)
                system.InitParticle(i, ZVector3(0, 16, 0), ZVector3(0, -32, 0), 1.0f);
            auto& probe = system.m_pParticles[5];
            SRagdollCollisionInfo info {};
            EXPECT_TRUE(std::isfinite(system.MoveRagdoll(info, 1.0f / 50.0f, false)));
            ASSERT_NE(system.m_pFastBox, nullptr);
            EXPECT_GT(system.m_pFastBox->GetNumFaces(), 0u);
            // Float integration/intersection roundoff, not geometric clearance.
            EXPECT_NEAR(probe.x.y, expectedFinalY, 0.0001);
            EXPECT_LT(probe.x.y, 32.0f);
            EXPECT_TRUE(std::isfinite(probe.v.y));
        }
    }

    TEST_F(RagdollCollisionCollectionTest, UninterruptedMoveRagdollProbeDoesNotFallThroughFloor)
    {
        ConstrainedParticleSystem system(3, 6);
        ZUniMemory::DeleteArray(system.m_pConstraints, system.m_iNumConstraints);
        ZUniMemory::DeleteArray(system.m_pSpecialConstraints, system.m_iNumSpecialConstraints);
        system.m_pConstraints = nullptr;
        system.m_pSpecialConstraints = nullptr;
        system.m_iNumConstraints = 0;
        system.m_iNumSpecialConstraints = 0;
        system.m_bFollow = false;
        system.m_pLnkObj = nullptr;
        for (int i = 0; i < 6; ++i)
            system.InitParticle(i, ZVector3(0, 64, 0), ZVector3(0.0f), i == 5 ? 1.0f : 10000.0f);
        bool sawFaces = false;
        bool sawPlaneResponse = false;
        for (int frame = 0; frame < 256; ++frame)
        {
            SCOPED_TRACE(frame);
            const float previousY = system.m_pParticles[5].x.y;
            SRagdollCollisionInfo info {};
            EXPECT_TRUE(std::isfinite(system.MoveRagdoll(info, 1.0f / 50.0f, false)));
            ASSERT_NE(system.m_pFastBox, nullptr);
            sawFaces |= system.m_pFastBox->GetNumFaces() != 0;
            const auto& probe = system.m_pParticles[5];
            sawPlaneResponse |= probe.x.y > previousY + 1.0f;
            EXPECT_TRUE(std::isfinite(probe.x.y));
            EXPECT_TRUE(std::isfinite(probe.v.y));
            EXPECT_GE(probe.x.y, 0.0f);
            EXPECT_LE(probe.x.y, 64.0f);
        }
        EXPECT_TRUE(sawFaces);
        EXPECT_TRUE(sawPlaneResponse);
    }

    TEST_F(RagdollCollisionCollectionTest, TranslatedCollisionBoxLineHitReturnsRootGroundHeight)
    {
        alignas(ZRawStrip) char buffer[4096] {};
        ZCollisionBox box;
        ZMat3x3 matrix;
        matrix.Reset();
        const ZVector3 center(32, 24, -48), size(128.0f);
        box.SetMemBuffer(buffer, sizeof(buffer));
        box.SetBox(matrix, center, size);
        box.GetStrips(0x20u);
        ASSERT_EQ(box.StripCount(), 1u);
        const ZVector3 from(16, 80, -16), direction(8, -128, 12);
        SExtendedImpactInfo impact;
        ASSERT_TRUE(box.CalcLineCollision(&impact, from, direction, false));
        EXPECT_FLOAT_EQ(impact.fPercent, 0.625f);
        EXPECT_EQ(impact.vPosition, ZVector3(21, 0, -8.5f));
        EXPECT_EQ(impact.pBaseGeom, Floor->BaseGeom());
        EXPECT_EQ(impact.m_HitCache.___u0.lId, UniqueStrips[1].___u0.lId);
    }

    TEST_F(RagdollCollisionCollectionTest, RotatedTranslatedCollisionBoxConvertsOnlyLineHitPositionToRoot)
    {
        alignas(ZRawStrip) char buffer[4096] {};
        ZCollisionBox box;
        ZMat3x3 matrix;
        matrix.Reset();
        // A quarter turn about root Z: box-local Y is not root-space height.
        matrix.XAxis() = ZVector3(0, 1, 0);
        matrix.YAxis() = ZVector3(-1, 0, 0);
        const ZVector3 center(32, 24, -48), size(128.0f);
        box.SetMemBuffer(buffer, sizeof(buffer));
        box.SetBox(matrix, center, size);
        box.GetStrips(0x20u);
        ASSERT_EQ(box.StripCount(), 1u);
        const ZVector3 from(16, 80, -16), direction(8, -128, 12);
        // Independently transformed ray in the specified quarter-turn basis.
        const ZVector3 localFrom(56, 16, 32), localDirection(-128, -8, 12);
        SExtendedImpactInfo localImpact, rootImpact;
        ASSERT_TRUE(box.CalcLineCollisionLocal(&localImpact, localFrom, localDirection, false));
        EXPECT_FLOAT_EQ(localImpact.fPercent, 0.625f);
        EXPECT_EQ(localImpact.vPosition, ZVector3(-24, 11, 39.5f));
        ASSERT_TRUE(box.CalcLineCollision(&rootImpact, from, direction, false));
        EXPECT_FLOAT_EQ(rootImpact.fPercent, localImpact.fPercent);
        EXPECT_EQ(rootImpact.vPosition, ZVector3(21, 0, -8.5f));
        EXPECT_EQ(rootImpact.vP1, localImpact.vP1);
        EXPECT_EQ(rootImpact.vP2, localImpact.vP2);
        EXPECT_EQ(rootImpact.vP3, localImpact.vP3);
        EXPECT_EQ(rootImpact.pBaseGeom, localImpact.pBaseGeom);
        EXPECT_EQ(rootImpact.m_HitCache.___u0.lId, localImpact.m_HitCache.___u0.lId);
        EXPECT_EQ(rootImpact.lTriangleNr, localImpact.lTriangleNr);
        EXPECT_EQ(rootImpact.m_iColiMaterialDescId, localImpact.m_iColiMaterialDescId);
        EXPECT_EQ(rootImpact.pBaseGeom, Floor->BaseGeom());
    }

    TEST_F(RagdollCollisionCollectionTest, RotatedTranslatedCollisionBoxLineMissPreservesPosition)
    {
        alignas(ZRawStrip) char buffer[4096] {};
        ZCollisionBox box;
        ZMat3x3 matrix;
        matrix.Reset();
        matrix.XAxis() = ZVector3(0, 1, 0);
        matrix.YAxis() = ZVector3(-1, 0, 0);
        const ZVector3 center(32, 24, -48), size(128.0f);
        box.SetMemBuffer(buffer, sizeof(buffer));
        box.SetBox(matrix, center, size);
        box.GetStrips(0x20u);
        ASSERT_EQ(box.StripCount(), 1u);
        const ZVector3 from(16, 80, -16), direction(8, 128, 12);
        SExtendedImpactInfo impact;
        impact.vPosition = ZVector3(-777, -888, -999);
        impact.fPercent = 0.25f;
        EXPECT_FALSE(box.CalcLineCollision(&impact, from, direction, true));
        EXPECT_FLOAT_EQ(impact.fPercent, 1.0f);
        EXPECT_EQ(impact.vPosition, ZVector3(-777, -888, -999));
    }

    TEST_F(RagdollCollisionCollectionTest, DegenerateNormalUsesPCUpAxis)
    {
        const float a[3] {0, 0, 0};
        const float b[3] {1, 0, 0};
        const float c[3] {2, 0, 0};
        ZVector3 normal;
        CalcNormal(normal, a, b, c);
        EXPECT_EQ(normal, ZVector3(0, 1, 0));
    }
}
