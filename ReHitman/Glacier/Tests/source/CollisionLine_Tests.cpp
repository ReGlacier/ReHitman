#include <Tests/EngineFixture.h>

#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Data/ZGameStats.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/SHitInfo.h>
#include <Glacier/ZProjectile.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Prim/EPrimType.h>
#include <Glacier/Render/Prim/SPrimStrips.h>
#include <Glacier/Render/Prim/SPrimStripsWintel.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZSTL/CObjectInfo.h>
#include <Glacier/ZUniMemory.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace
{
    using namespace Glacier;

    constexpr uint32_t CollisionMask = 0x20u;
    constexpr uint32_t MaxRooms = 20;

    struct BinaryTreeHeader
    {
        uint32_t ObjectsOffset;
        ZVector3 Origin;
        float Scale;
    };
    static_assert(sizeof(BinaryTreeHeader) == 0x14);

    // Serialized SOctreeObjectData, not an engine object or a geometry reference.
    struct RoomMetadata
    {
        uint32_t Unused;
        ZMat3x3 Transform;
        ZVector3 BoundsCenter;
        ZVector3 BoundsSize;
        ZVector3 Position;
        uint32_t RoomRef;
        uint32_t ObjectRef;
    };
    static_assert(sizeof(RoomMetadata) == 0x54);

    struct RoomTreeData
    {
        BinaryTreeHeader Header {};
        ZNodeCompiled Root {};
        CObjectInfo Objects[MaxRooms + 1] {};
        RoomMetadata Metadata[MaxRooms] {};
    };

    class RecordingRoomTree final : public ZOctreeCompiled
    {
    public:
        RecordingRoomTree()
        {
            Data.Header.ObjectsOffset = static_cast<uint32_t>(offsetof(RoomTreeData, Objects));
            Data.Header.Origin = ZVector3(0.0f);
            Data.Header.Scale = 1.0f;
            Init(&Data);
        }

        uint32_t AddRoom(ZROOM* room)
        {
            const uint32_t index = Count++;
            const auto offset = static_cast<uint32_t>(
                offsetof(RoomTreeData, Metadata) + index * sizeof(RoomMetadata));
            Data.Metadata[index].RoomRef = room->BaseGeom()->GetRef();
            AddObject(offset);
            return offset;
        }

        void AddObject(uint32_t metadataOffset)
        {
            auto& object = Data.Objects[ObjectCount++];
            object = { metadataOffset, 0, 0, 0, 65535, 65535, 65535 };
            Data.Root.m_iInfo = static_cast<uint16_t>(0x8000u | (ObjectCount << 3));
        }

        bool CheckLinesegment(SRecurseInfoCompiled* info, float* a, float* b) override
        {
            ++Calls;
            const auto* room = static_cast<SRoomLineChk*>(info);
            const auto* geom = room->pGeomLineChk;
            const auto* strip = geom->pStripLineChk;
            Start = ZVector3(a);
            End = ZVector3(b);
            QueryStart = room->vStart;
            QueryDirection = room->vVect;
            MetadataBase = room->m_pRoomTreePtr;
            RoomLimit = room->fResT;
            GeomLimit = geom->fResT;
            StripLimit = strip->fResT;
            CacheAtEntry = strip->pImpact->m_HitCache.___u0.lId;
            // Keep the real OCS conversion, packed node and CObjectInfo traversal.
            const bool hit = ZOctreeCompiled::CheckLinesegment(info, a, b);
            FinalRoomLimit = room->fResT;
            FinalGeomLimit = geom->fResT;
            FinalStripLimit = strip->fResT;
            return hit;
        }

        RoomTreeData Data {};
        uint32_t Count = 0;
        uint32_t ObjectCount = 0;
        uint32_t Calls = 0;
        ZVector3 Start {0.0f};
        ZVector3 End {0.0f};
        ZVector3 QueryStart {0.0f};
        ZVector3 QueryDirection {0.0f};
        char* MetadataBase = nullptr;
        float RoomLimit = -1.0f;
        float GeomLimit = -1.0f;
        float StripLimit = -1.0f;
        float FinalRoomLimit = -1.0f;
        float FinalGeomLimit = -1.0f;
        float FinalStripLimit = -1.0f;
        uint64_t CacheAtEntry = 0;
    };

    class RecordingGeomTree final : public ZOctreeCompiled
    {
    public:
        bool CheckLinesegment(SRecurseInfoCompiled* info, float* a, float* b) override
        {
            ++Calls;
            Start = ZVector3(a);
            End = ZVector3(b);
            Limit = info->fResT;
            auto* geom = static_cast<SGeomLineChk*>(info);
            QueryStart = geom->vStart;
            QueryDirection = geom->vVect;
            return GeomRef ? info->pChkFunc(GeomRef, info) : false;
        }

        uint32_t Calls = 0;
        uint32_t GeomRef = 0;
        ZVector3 Start {0.0f};
        ZVector3 End {0.0f};
        ZVector3 QueryStart {0.0f};
        ZVector3 QueryDirection {0.0f};
        float Limit = -1.0f;
    };

    class RecordingStripTree final : public ZOctreeCompiled
    {
    public:
        bool CheckLinesegment(SRecurseInfoCompiled* info, float* a, float* b) override
        {
            ++Calls;
            Start = ZVector3(a);
            End = ZVector3(b);
            Limit = info->fResT;
            auto* strip = static_cast<SStripLineChk*>(info);
            QueryStart = ZVector3(strip->vStart);
            QueryDirection = ZVector3(strip->vVect);
            // A nonzero byte offset also checks the unique-strip callback plumbing.
            return info->pChkFunc(sizeof(STempStripsUniqueId), info);
        }

        uint32_t Calls = 0;
        ZVector3 Start {0.0f};
        ZVector3 End {0.0f};
        ZVector3 QueryStart {0.0f};
        ZVector3 QueryDirection {0.0f};
        float Limit = -1.0f;
    };

    class RecordingRoom final : public ZROOM
    {
    public:
        using ZROOM::ZROOM;

        ZOctree* GetGlobalTreePtr(eGlobalTreeType type) override
        {
            ++TreeLookups;
            LastType = type;
            MarkAtLookup = RoomControl();
            return Tree;
        }

        void SetRoomControl(uint32_t add, uint32_t remove) override
        {
            if (add & 1u) ++Marks;
            if (remove & 1u) ++Clears;
            ZROOM::SetRoomControl(add, remove);
        }

        ZOctree* Tree = nullptr;
        uint32_t TreeLookups = 0;
        uint32_t MarkAtLookup = 0;
        uint32_t Marks = 0;
        uint32_t Clears = 0;
        eGlobalTreeType LastType = GT_None;
    };

    class RecordingCollision final : public ZCollisionWintel
    {
    public:
        RecordingCollision() : ZCollisionWintel(false) {}
        using ZCollisionWintel::CalcLineCollision;

        bool CalcLineCollision(SExtendedImpactInfo* impact, const STempStripsUniqueId* id,
            const float* start, const float* direction, bool bothSides, uint32_t mask) override
        {
            ++StripCalls;
            StripId = id;
            Start = ZVector3(start);
            Direction = ZVector3(direction);
            BothSides = bothSides;
            Mask = mask;
            CacheAtStrip = impact->m_HitCache.___u0.lId;
            if (!Hit || HitPercent >= impact->fPercent)
                return false;
            impact->fPercent = HitPercent;
            impact->vPosition = ZVector3(start[0] + direction[0] * HitPercent,
                start[1] + direction[1] * HitPercent, start[2] + direction[2] * HitPercent);
            impact->m_HitCache = *id;
            return true;
        }

        uint32_t FindMaterialDescriptor(uint32_t prim) override
        {
            ++MaterialCalls;
            MaterialPrim = prim;
            return 73u;
        }

        bool CalcDynamicLineCollision(SExtendedImpactInfo* impact, const ZTreeGroup* group,
            eGlobalTreeType type, const float* start, const float* direction,
            bool bothSides, int mask) override
        {
            ++DynamicCalls;
            DynamicGroup = group;
            DynamicType = type;
            DynamicStart = ZVector3(start);
            DynamicDirection = ZVector3(direction);
            DynamicBothSides = bothSides;
            DynamicMask = mask;
            DynamicCache = impact->m_HitCache.___u0.lId;
            DynamicLimit = impact->fPercent;
            return false;
        }

        bool Hit = false;
        float HitPercent = 0.25f;
        uint32_t StripCalls = 0;
        const STempStripsUniqueId* StripId = nullptr;
        ZVector3 Start {0.0f};
        ZVector3 Direction {0.0f};
        bool BothSides = false;
        uint32_t Mask = 0;
        uint64_t CacheAtStrip = 0;
        uint32_t MaterialCalls = 0;
        uint32_t MaterialPrim = 0;
        uint32_t DynamicCalls = 0;
        const ZTreeGroup* DynamicGroup = nullptr;
        eGlobalTreeType DynamicType = GT_None;
        ZVector3 DynamicStart {0.0f};
        ZVector3 DynamicDirection {0.0f};
        bool DynamicBothSides = false;
        int DynamicMask = 0;
        uint64_t DynamicCache = 0;
        float DynamicLimit = -1.0f;
    };

    class CollisionLineTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            // The STLport offsetof macro exposed by packed primitive headers is not constexpr.
            ASSERT_EQ(offsetof(RoomMetadata, RoomRef), 0x4Cu);
            ASSERT_EQ(offsetof(RoomTreeData, Root), sizeof(BinaryTreeHeader));
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousCollision = ZCollisionBase::s_pCollisionBase;
            PreviousRender = g_pRenderDll;
            PreviousHandle = g_apPrimHandleToPointerTable[1];
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 64, 65536, 4096, 8192);
            Collision = ZUniMemory::New<RecordingCollision>();
            ZCollisionBase::s_pCollisionBase = Collision;
            Collision->m_pRoomColiTree = &RoomTree;
            Collision->m_pUniqueSubStripInfo = UniqueStrips;
            Collision->m_lUniqueSubStripInfoCount = 2;
            UniqueStrips[1].___u0.__s0.lIdLo = 9;
            UniqueStrips[1].___u0.__s0.lIdHi = 1;

            Root = MakeGroup<RecordingRoom>("collision root");
            ASSERT_NE(Root, nullptr);
            EngineData().m_pRoot = Root;
            Room = MakeGroup<RecordingRoom>("collision room");
            ASSERT_NE(Room, nullptr);
            Room->BaseGeom()->m_pParent = Root->BaseGeom();
            Room->Tree = &GeomTree;
            MetadataOffset = RoomTree.AddRoom(Room);

            Render = ZUniMemory::New<ZRenderBaseDll>();
            Render->m_pPrimControl = ZUniMemory::New<ZPrimControlWintel>(false);
            Render->m_pPrimBuffer = reinterpret_cast<char*>(&Prim);
            g_pRenderDll = Render;
            g_apPrimHandleToPointerTable[1] = &Prim;
            Prim.lType = EPrimType::PTSTRIP;
            Prim.lColiId = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&StripTree));
            ASSERT_EQ(Prim.lColiId & 1u, 0u);

            Impact.fPercent = 0.625f;
            Impact.m_HitCache.___u0.lId = 0xFEDCBA9876543210ull;
        }

        void TearDown() override
        {
            EngineData().m_pRoot = nullptr;
            // Heap extras must never be returned to ZGeomBuffer's extra arena.
            for (uint32_t i = 0; i < NumGeoms; ++i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->m_pParent = nullptr;
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
            }
            while (NumGeoms)
            {
                auto* geom = Geoms[--NumGeoms];
                auto* base = geom->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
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
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* MakeGroup(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            EXPECT_NE(base, nullptr);
            if (!base) return nullptr;
            auto* geom = ZUniMemory::New<T>(name, base);
            geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
            geom->m_NrAttachGeom = 0;
            geom->m_LightList = 0;
            base->m_lControl = 0;
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(0.0f);
            Geoms[NumGeoms++] = geom;
            return geom;
        }

        void InstallGeom()
        {
            auto* geom = MakeGroup<ZGROUP>("collision primitive owner");
            ASSERT_NE(geom, nullptr);
            Geom = geom->BaseGeom();
            Geom->m_pParent = Room->BaseGeom();
            Geom->m_lControl = CollisionMask;
            Geom->m_lPrim = 1;
            GeomTree.GeomRef = Geom->GetRef();
        }

        void SetTransforms()
        {
            // Inverse room basis maps (x,y,z) to (y,-x,z).
            const float matrix[9] { 0, 0, 1, -1, 0, 0, 0, 1, 0 };
            Room->BaseGeom()->m_mMat = ZMat3x3(matrix);
            Room->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
            if (Geom) Geom->m_vPos = ZVector3(1.0f, -2.0f, 1.0f);
        }

        bool Query(bool checkStatic = true, bool checkDynamic = false, bool bothSides = true)
        {
            // Call the public virtual overload, never the underscore helper or callbacks.
            ZCollisionBase* api = Collision;
            return api->CalcLineColi(&Impact, GT_StdObjs, Start, Direction,
                bothSides, CollisionMask, checkStatic, checkDynamic);
        }

        RecordingRoomTree RoomTree;
        RecordingGeomTree GeomTree;
        RecordingStripTree StripTree;
        RecordingCollision* Collision = nullptr;
        RecordingRoom* Root = nullptr;
        RecordingRoom* Room = nullptr;
        ZBaseGeom* Geom = nullptr;
        ZRenderBaseDll* Render = nullptr;
        SPrimStrips Prim {};
        STempStripsUniqueId UniqueStrips[2] {};
        SExtendedImpactInfo Impact;
        const float Start[3] { 11, 22, 33 };
        const float Direction[3] { 4, 6, 8 };
        uint32_t MetadataOffset = 0;
        ZGROUP* Geoms[64] {};
        uint32_t NumGeoms = 0;

    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZCollisionBase* PreviousCollision = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        void* PreviousHandle = nullptr;
    };
}

namespace
{
    // These fixtures intentionally use no query overrides at any traversal level.
    struct PackedLineTreeData
    {
        BinaryTreeHeader Header {};
        ZNodeCompiled Root {};
        CObjectInfo Object {};
    };


    struct PackedLineWall
    {
        SPrimStripsWintel Header {};
        float Vertices[3][9] {}; // PC strip vertex stride: 36 bytes.
        uint16_t Indices[5] {1, 3, 0, 1, 2};
    };

    class PackedCollisionLineTest : public Tests::EngineFixture
    {
    protected:
        static constexpr uint32_t WallMask = 6;

        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            ASSERT_EQ(offsetof(RoomMetadata, RoomRef), 0x4Cu);
            ASSERT_EQ(offsetof(RoomTreeData, Root), sizeof(BinaryTreeHeader));
            ASSERT_EQ(offsetof(PackedLineTreeData, Root), sizeof(BinaryTreeHeader));
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousCollision = ZCollisionBase::s_pCollisionBase;
            PreviousRender = g_pRenderDll;
            PreviousHandle = g_apPrimHandleToPointerTable[1];
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            Root = Make<ZROOM>("packed collision root");
            Room = Make<ZROOM>("packed collision room");
            Wall = Make<ZGROUP>("packed collision wall");
            ASSERT_NE(Root, nullptr);
            ASSERT_NE(Room, nullptr);
            ASSERT_NE(Wall, nullptr);
            EngineData().m_pRoot = Root;
            Room->BaseGeom()->m_pParent = Root->BaseGeom();
            Wall->BaseGeom()->m_pParent = Room->BaseGeom();
            Wall->BaseGeom()->m_lControl = WallMask;
            Wall->BaseGeom()->m_lPrim = 1;

            RoomData.Header.ObjectsOffset = offsetof(RoomTreeData, Objects);
            RoomData.Header.Scale = 1.0f;
            RoomData.Root.m_iInfo = 0x8008u;
            RoomData.Objects[0] = {offsetof(RoomTreeData, Metadata),
                32640, 32640, 32640, 32896, 32896, 32896};
            RoomData.Metadata[0].RoomRef = Room->GetRef();
            RoomTree.Init(&RoomData);
            InitTree(GeomTree, GeomData, Wall->GetRef());
            InitTree(StripTree, StripData, sizeof(STempStripsUniqueId));
            // Quantized AABBs are in the room and primitive local spaces respectively.
            SetWallBounds(GeomData.Object);
            SetWallBounds(StripData.Object);
            Room->m_pGlobalTrees[GT_StdObjs] = &GeomTree;

            Collision = ZUniMemory::New<ZCollisionWintel>(false);
            ZCollisionBase::s_pCollisionBase = Collision;
            Collision->m_pRoomColiTree = &RoomTree;
            Collision->m_pUniqueSubStripInfo = UniqueStrips;
            Collision->m_lUniqueSubStripInfoCount = 2;
            UniqueStrips[1].___u0.__s0.lIdLo = (2u << 16) | 3u;
            UniqueStrips[1].___u0.__s0.lIdHi = 1;

            Packed.Header.lType = EPrimType::PTSTRIP;
            Packed.Header.lColiBits = WallMask;
            Packed.Header.lNrStrips = 1;
            Packed.Header.lNrEntries = 3;
            Packed.Header.lIndicesCount = 5;
            Packed.Header.lVertices = offsetof(PackedLineWall, Vertices);
            Packed.Header.lIndices = offsetof(PackedLineWall, Indices);
            Packed.Header.lColiId = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&StripTree));
            ASSERT_EQ(Packed.Header.lColiId & 1u, 0u);
            const float vertices[3][3] {{16, 16, 24}, {32, 16, 24}, {16, 32, 24}};
            for (unsigned i = 0; i < 3; ++i)
                for (unsigned axis = 0; axis < 3; ++axis)
                    Packed.Vertices[i][axis] = vertices[i][axis];
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Render->m_pPrimControl = ZUniMemory::New<ZPrimControlWintel>(false);
            Render->m_pPrimBuffer = reinterpret_cast<char*>(&Packed);
            g_pRenderDll = Render;
            g_apPrimHandleToPointerTable[1] = &Packed.Header;
        }

        void TearDown() override
        {
            EngineData().m_pRoot = nullptr;
            if (Room) Room->m_pGlobalTrees[GT_StdObjs] = nullptr; // Borrowed compiled tree.
            // Only parent transforms were wired, not intrusive group ownership lists.
            // Leave the base-destruction guard clear so native Delete releases both slots.
            for (unsigned i = 0; i < Count; ++i)
                if (auto* geom = ZGEOM::RefToPtr(Refs[i]))
                    PrepareDelete(geom);
            while (Count)
                if (auto* geom = ZGEOM::RefToPtr(Refs[--Count]))
                    DeleteOwnedGeom(geom);
            if (EngineData().m_pGeomBuffer)
                EXPECT_EQ(EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager->Count(), 0u);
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
            auto* geom = static_cast<T*>(base->GetGeom());
            Refs[Count++] = geom->GetRef();
            return geom;
        }
        static void PrepareDelete(ZGEOM* geom)
        {
            auto* base = geom->BaseGeom();
            base->m_pParent = nullptr;
            base->SetPrev(nullptr);
            base->SetNext(nullptr);
            base->m_lPrim = 0; // Borrowed packed primitive, not renderer-owned.
            // PC 0x4E8A90: bit 31 skips base destruction; Delete must set it itself.
            base->m_lControl = 0;
        }
        static void DeleteOwnedGeom(ZGEOM* geom)
        {
            const ZREF ref = geom->GetRef();
            auto* pool = ZGeomBuffer::Instance().m_BaseGeomMemoryManager;
            const auto before = pool->Count();
            PrepareDelete(geom);
            geom->Delete();
            EXPECT_EQ(ZGEOM::RefToPtr(ref), nullptr);
            EXPECT_EQ(pool->Count(), before - 1u);
        }
        static void InitTree(ZOctreeCompiled& tree, PackedLineTreeData& data, uint32_t id)
        {
            data.Header.ObjectsOffset = offsetof(PackedLineTreeData, Object);
            data.Header.Scale = 1.0f;
            data.Root.m_iInfo = 0x8008u;
            data.Object.iID = id;
            tree.Init(&data);
        }
        static void SetWallBounds(CObjectInfo& object)
        {
            object.iMinX = object.iMinY = 32768 + 16;
            object.iMinZ = 32768 + 23;
            object.iMaxX = object.iMaxY = 32768 + 32;
            object.iMaxZ = 32768 + 25;
        }
        bool Query(COLI& coli)
        {
            return Root->ChkLineColi(&coli, GT_StdObjs, WallMask, -1, true, false);
        }
        static COLI Ray()
        {
            COLI coli;
            coli.lp = ZVector3(20, 20, 8);
            coli.ln = ZVector3(0, 0, 32);
            coli.cp = ZVector3(-777.0f);
            coli.vP1 = coli.vP2 = coli.vP3 = ZVector3(-888.0f);
            return coli;
        }
        void ExpectWallHit(const COLI& coli, const ZVector3& position)
        {
            EXPECT_EQ(coli.ColiRef, Wall->GetRef());
            EXPECT_FLOAT_EQ(coli.t, 0.5f);
            EXPECT_EQ(coli.cp, position);
            EXPECT_EQ(coli.vP1, ZVector3(16, 16, 24));
            EXPECT_EQ(coli.vP2, ZVector3(32, 16, 24));
            EXPECT_EQ(coli.vP3, ZVector3(16, 32, 24));
            EXPECT_EQ(coli.m_HitCache.___u0.__s0.lIdLo, (2u << 16) | 3u);
            EXPECT_EQ(coli.m_HitCache.___u0.__s0.lIdHi, 1u);
            EXPECT_EQ(coli.m_iColiMaterialDescId, 1u);
            EXPECT_EQ(Room->RoomControl() & 1u, 0u);
        }

        ZROOM* Root = nullptr;
        ZROOM* Room = nullptr;
        ZGROUP* Wall = nullptr;
        ZCollisionWintel* Collision = nullptr;
        ZRenderBaseDll* Render = nullptr;
        RoomTreeData RoomData {};
        PackedLineTreeData GeomData {}, StripData {};
        ZOctreeCompiled RoomTree, GeomTree, StripTree;
        PackedLineWall Packed {};
        STempStripsUniqueId UniqueStrips[2] {};
        ZREF Refs[8] {};
        unsigned Count = 0;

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
    };
}

namespace
{
    struct PackedProjectileNegotiation
    {
        ZItemTemplateWeapon* WeaponTemplate;
        ZProjectile* Projectile;
        bool Continue;
        int32_t Count;
        ZGEOM* Weapon;
    };
    static_assert(sizeof(PackedProjectileNegotiation) == 0x14);

    struct PackedProjectileImpact
    {
        ZVector3 Position, Direction, Velocity;
        ZREF Owner;
    };
    static_assert(sizeof(PackedProjectileImpact) == 0x28);

    struct PackedProjectileTrace
    {
        ZGEOM* Wall = nullptr;
        ZGEOM* Host = nullptr;
        ZGEOM* Owner = nullptr;
        ZMSGID CanPenetrate = 0, ProjectileHit = 0, ExplodeImpact = 0;
        unsigned Negotiations = 0, Damages = 0, Impacts = 0, OwnerNotifications = 0;
        ZMSGID Sequence[4] {};
        unsigned Commands = 0;
        PackedProjectileNegotiation Negotiation {};
        SHitInfo Damage {};
        COLI Collision {};
        PackedProjectileImpact Impact {};
        ZREF OwnerHit = 0;
        uint32_t OwnerCollisionBitsAtHit = ~0u;
    };
    PackedProjectileTrace* ActivePackedProjectileTrace = nullptr;

    // Keep ZGROUP's native size/factory metadata. Only observe messages, never collision queries.
    class PackedProjectileReceiver : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        int32_t ClassCommand(ZMSGID message, void* data) override
        {
            auto* trace = ActivePackedProjectileTrace;
            if (!trace) return ZGROUP::ClassCommand(message, data);
            bool observed = true;
            if (this == trace->Wall && message == trace->CanPenetrate)
            {
                ++trace->Negotiations;
                trace->Negotiation = *static_cast<const PackedProjectileNegotiation*>(data);
                trace->OwnerCollisionBitsAtHit = trace->Owner->BaseGeom()->m_lControl & 6u;
            }
            else if (this == trace->Wall && message == trace->ProjectileHit)
            {
                ++trace->Damages;
                EXPECT_EQ(trace->Negotiations, trace->Damages);
                if (trace->Negotiations != trace->Damages) return 0;
                trace->Damage = *static_cast<const SHitInfo*>(data);
                EXPECT_NE(trace->Damage.pColi, nullptr);
                if (trace->Damage.pColi) trace->Collision = *trace->Damage.pColi;
            }
            else if (this == trace->Owner && message == static_cast<ZMSGID>(2375))
            {
                ++trace->OwnerNotifications;
                trace->OwnerHit = *static_cast<const ZREF*>(data);
            }
            else if (this == trace->Host && message == trace->ExplodeImpact)
            {
                ++trace->Impacts;
                trace->Impact = *static_cast<const PackedProjectileImpact*>(data);
            }
            else
                observed = false;
            if (!observed) return ZGROUP::ClassCommand(message, data);
            EXPECT_LT(trace->Commands, 4u);
            if (trace->Commands < 4) trace->Sequence[trace->Commands] = message;
            ++trace->Commands;
            return 0;
        }
    };
    static_assert(sizeof(PackedProjectileReceiver) == sizeof(ZGROUP));

    struct PackedProjectileGame : ZGameData
    {
        TEnumID GetAmmoEnumId(const char*) override { return {0}; }
    };

    // Valid native material stream with no effects properties: Initialize must resolve all to -1.
    struct PackedProjectileMaterials
    {
        BS_Runtime::SRoot Root {};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> MaterialCount {1};
        BS_Runtime::SMaterialDef Material {};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> PropertyCount {0};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> EnumCount {0};
        BS_Runtime::ZStringDB Strings {};
        BS_Runtime::ZReference<BS_Runtime::ZStringData> NameRef {};
        char Name[4] {};
        uint32_t Data = 0;
    };

    class PackedProjectileCollisionLineTest : public PackedCollisionLineTest
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousTrace = ActivePackedProjectileTrace;
            PreviousStatus = ZEventBase::m_DefaultStatus;
            for (auto& binding : Properties) binding.Previous = *binding.Value;
            for (auto& binding : References) binding.Previous = *binding.Value;
            PackedCollisionLineTest::SetUp();
            Materials.Root.m_MaterialDefinition.Offset = offsetof(PackedProjectileMaterials, MaterialCount);
            Materials.Root.m_PropertyDefinition.Offset = offsetof(PackedProjectileMaterials, PropertyCount);
            Materials.Root.m_EnumDefinition.Offset = offsetof(PackedProjectileMaterials, EnumCount);
            Materials.Root.m_StringDB.Offset = offsetof(PackedProjectileMaterials, Strings);
            Materials.Root.m_MaterialData.Offset = offsetof(PackedProjectileMaterials, Data);
            Materials.Root.m_MaterialSize = sizeof(Materials.Data);
            Materials.Material.m_ID = 1;
            Materials.Strings.StringTable.m_Size = 1;
            Materials.NameRef.Offset = offsetof(PackedProjectileMaterials, Name);
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&Materials));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
            Game = ZUniMemory::New<PackedProjectileGame>();
            g_pGameData = Game;
            ActivePackedProjectileTrace = &Trace;
            SysInterface().m_pSoundDll = nullptr;
            SysInterface().m_bWantBlood = false;
            SysInterface().PreFrameTime.secs = SysInterface().FrameTime.secs = 1024;
            EngineData().m_bPause = false;
            ZEventBase::SetPreferedStatus(ZEventBase::STATUS_PostInit2);

            DeleteOwnedGeom(Wall);
            Wall = MakeReceiver("routed projectile wall");
            ASSERT_NE(Wall, nullptr);
            Wall->BaseGeom()->m_pParent = Room->BaseGeom();
            Wall->BaseGeom()->m_lControl = WallMask;
            Wall->BaseGeom()->m_lPrim = 1;
            GeomData.Object.iID = Wall->GetRef();
            Trace.Wall = Wall;
            Owner = MakeReceiver("routed projectile owner");
            ASSERT_NE(Owner, nullptr);
            Owned[OwnedCount++] = Owner->GetRef();
            Owner->BaseGeom()->m_pParent = Root->BaseGeom();
            Owner->BaseGeom()->m_lControl = WallMask;
            Trace.Owner = Owner;
            WeaponTemplate = Make<ZItemTemplateWeapon>("routed projectile weapon template");
            ASSERT_NE(WeaponTemplate, nullptr);
            Owned[OwnedCount++] = WeaponTemplate->GetRef();
            ASSERT_TRUE(ZItem::CanAllocateItemTables());
            Weapon = Make<ZItemWeapon>("routed projectile weapon");
            ASSERT_NE(Weapon, nullptr);
            Owned[OwnedCount++] = Weapon->GetRef();
            // These references normally come from RTP loading, not the weapon constructor.
            Weapon->m_rMuzzleLight = Weapon->m_rParticleController = 0;
            Weapon->m_rSlide = Weapon->m_rClip = Weapon->m_rAmmoTemplate = 0;
            Weapon->m_rItemTemplate = WeaponTemplate->GetRef();
            Weapon->m_rItemOwner = Owner->GetRef();
            Host = MakeReceiver("routed projectile host");
            ASSERT_NE(Host, nullptr);
            Owned[OwnedCount++] = Host->GetRef();
            Host->BaseGeom()->m_pParent = Root->BaseGeom();
            Host->BaseGeom()->m_vPos = ZVector3(20, 20, 8);
            Host->BaseGeom()->m_vSize = ZVector3(1, 0, 0);
            Trace.Host = Host;
            auto* event = Host->AddEvent("Projectile");
            ASSERT_NE(event, nullptr);
            // AddEvent uses the short alias; each producer owns a separate descriptor copy.
            auto* producer = ZBaseConRout::GetFactory().Find("Projectile");
            ASSERT_NE(producer, nullptr);
            ASSERT_EQ(producer, &ZProjectile::ZProjectile_Producer2.m_Data);
            ASSERT_EQ(event->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(producer));
            EXPECT_STREQ(event->GetRoutClassInfo()->ClassInfoName(), "ZGEOM_Projectile");
            EXPECT_STREQ(event->EventName(), "Projectile");
            EXPECT_EQ(event->GetRoutClassInfo()->Size(), sizeof(ZProjectile));
            EXPECT_EQ(event->GetRoutClassInfo()->RoutCases(), 0x30u);
            EXPECT_EQ(&event->GetProperties(), &ZProjectile::Info);
            Flight = dynamic_cast<ZProjectile*>(event);
            ASSERT_NE(Flight, nullptr);
            EventRef = Flight->GetRef();
            Trace.CanPenetrate = Flight->m_msgCanPenetrate;
            Trace.ProjectileHit = Flight->m_msgProjectileHit;
            Trace.ExplodeImpact = EngineData().RegisterZMsg("EXPLODE_Explode_Impact", 0, __FILE__, __LINE__);
            for (const auto& binding : Properties) EXPECT_EQ(*binding.Value, -1);
            for (const auto& binding : References) EXPECT_EQ(*binding.Value, 0u);
        }

        void TearDown() override
        {
            // Delete the attached event through its arena-owned host while game/materials still live.
            while (OwnedCount)
                if (auto* geom = ZGEOM::RefToPtr(Owned[--OwnedCount]))
                    DeleteOwnedGeom(geom);
            if (EventRef) EXPECT_EQ(ZEventBase::RefToPtr(EventRef), nullptr);
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ActivePackedProjectileTrace = PreviousTrace;
            ZEventBase::SetPreferedStatus(PreviousStatus);
            for (const auto& binding : Properties) *binding.Value = binding.Previous;
            for (const auto& binding : References) *binding.Value = binding.Previous;
            PackedCollisionLineTest::TearDown();
        }
        ZGROUP* MakeReceiver(const char* name)
        {
            auto* producer = ZGEOM::GetFactory().Find(ZGROUP::m_TypeId);
            EXPECT_NE(producer, nullptr);
            if (!producer) return nullptr;
            const auto previous = producer->m_pCreator;
            producer->m_pCreator = [](const ZGEOMCLASSINFO& info) -> ZGEOM*
            {
                return ZGEOM::ZGeomCreator::Create::Do<PackedProjectileReceiver>(info);
            };
            auto* result = Make<ZGROUP>(name);
            producer->m_pCreator = previous;
            return result;
        }

        PackedProjectileTrace Trace;
        ZGROUP* Owner = nullptr;
        ZGROUP* Host = nullptr;
        ZItemTemplateWeapon* WeaponTemplate = nullptr;
        ZItemWeapon* Weapon = nullptr;
        ZProjectile* Flight = nullptr;
        PackedProjectileGame* Game = nullptr;
        ZREF EventRef = 0;

    private:
        ZGameData* PreviousGame = nullptr;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        PackedProjectileTrace* PreviousTrace = nullptr;
        ZEventBase::EStatus PreviousStatus = ZEventBase::STATUS_New;
        PackedProjectileMaterials Materials;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        ZREF Owned[4] {};
        unsigned OwnedCount = 0;
        struct PropertyBinding { int32_t* Value; int32_t Previous = -1; } Properties[7] {
            {&ZProjectileBase::m_MaterialProperty_SoundEnter},
            {&ZProjectileBase::m_MaterialProperty_DebrisEnter},
            {&ZProjectileBase::m_MaterialProperty_DebrisExit},
            {&ZProjectileBase::m_MaterialProperty_BulletHole},
            {&ZProjectileBase::m_MaterialProperty_BulletHoleSize},
            {&ZProjectileBase::m_MaterialProperty_BulletHoleSizeVariation},
            {&ZProjectileBase::m_MaterialProperty_BloodSplatter}};
        struct RefBinding { uint32_t* Value; uint32_t Previous = 0; } References[3] {
            {&ZProjectileBase::m_rBulletMarks}, {&ZProjectileBase::m_rCrowd},
            {&ZProjectileBase::m_rBloodSplatters}};
    };
}

TEST_F(PackedProjectileCollisionLineTest, RoutedActivateAndFrameDeliverRealWallNegotiationDamageAndImpact)
{
    ASSERT_EQ(Host->FindEvent("Projectile"), Flight);
    ASSERT_EQ(ZEventBase::RefToPtr(EventRef), Flight);
    ASSERT_EQ(Flight->m_Status, ZEventBase::STATUS_PostInit2);
    ASSERT_TRUE(Flight->IsWorking());
    ASSERT_EQ(Flight->m_lRoutCases, 0x30u);
    ASSERT_NE(Trace.CanPenetrate, Trace.ProjectileHit);
    ASSERT_EQ(Game->GetStats().GetCurrentShotCount(), 0);
    CProjectileActivate info {};
    info.m_rOwner = Owner->GetRef();
    info.m_rWeapon = Weapon->GetRef();
    info.m_fSpeed = 2048.0f;
    info.m_fRange = 1000.0f;
    info.m_vTarget = ZVector3(20, 20, 100);
    info.m_eAmmoMaterialEnumId = 1;
    info.m_pWeaponTemplate = WeaponTemplate;
    Host->SendCommand(Flight->m_msgActivate, &info, nullptr);
    EXPECT_EQ(Game->GetStats().GetCurrentShotCount(), 1);
    EXPECT_EQ(Trace.Commands, 0u);
    EXPECT_EQ(Flight->m_rWeaponOwner, Owner->GetRef());
    EXPECT_EQ(Flight->m_rWeapon, Weapon->GetRef());
    EXPECT_EQ(Flight->m_vOrigin, ZVector3(20, 20, 8));
    EXPECT_FLOAT_EQ(Flight->m_fTravelDistance, 0.0f);
    EXPECT_NEAR(Host->BaseGeom()->m_mMat.data[6], 0.0f, 0.00001f);
    EXPECT_NEAR(Host->BaseGeom()->m_mMat.data[7], 0.0f, 0.00001f);
    EXPECT_NEAR(Host->BaseGeom()->m_mMat.data[8], -1.0f, 0.00001f);

    // 16/1024 seconds at 2048 cm/s: a real 32 cm segment through the packed wall.
    SysInterface().FrameTime.secs = 1040;
    Host->CallEvents(0x10, nullptr, 0, nullptr);
    ASSERT_EQ(Trace.Negotiations, 1u);
    ASSERT_EQ(Trace.Damages, 1u);
    EXPECT_EQ(Trace.Negotiation.WeaponTemplate, WeaponTemplate);
    EXPECT_EQ(Trace.Negotiation.Projectile, Flight);
    EXPECT_EQ(Trace.Negotiation.Weapon, Weapon);
    EXPECT_FALSE(Trace.Negotiation.Continue);
    EXPECT_EQ(Trace.Negotiation.Count, 1);
    EXPECT_EQ(Trace.Damage.pColi, Flight->m_pColi);
    EXPECT_EQ(Trace.Damage.rShot, Host->GetRef());
    EXPECT_EQ(Trace.Damage.rWeapon, Weapon->GetRef());
    EXPECT_EQ(Trace.Damage.rWeaponOwner, Owner->GetRef());
    EXPECT_EQ(Trace.Damage.rWeaponTemplate, WeaponTemplate->GetRef());
    // Native ShotImpact delivers before the current step is added to travel distance.
    EXPECT_FLOAT_EQ(Trace.Damage.fRange, 0.0f);
    EXPECT_EQ(Trace.Collision.lp, ZVector3(20, 20, 8));
    EXPECT_EQ(Trace.Collision.ln, ZVector3(0, 0, 32));
    ExpectWallHit(Trace.Collision, ZVector3(20, 20, 24));
    EXPECT_EQ(Trace.OwnerCollisionBitsAtHit, 0u);
    EXPECT_EQ(Owner->BaseGeom()->m_lControl & WallMask, WallMask);
    EXPECT_EQ(Trace.OwnerNotifications, 1u);
    EXPECT_EQ(Trace.OwnerHit, Wall->GetRef());
    EXPECT_EQ(Trace.Impacts, 1u);
    EXPECT_EQ(Trace.Impact.Position, ZVector3(20, 20, 24));
    EXPECT_EQ(Trace.Impact.Direction, ZVector3(0.0f));
    EXPECT_EQ(Trace.Impact.Velocity, ZVector3(0.0f));
    EXPECT_EQ(Trace.Impact.Owner, Owner->GetRef());
    EXPECT_EQ(Trace.Commands, 4u);
    EXPECT_EQ(Trace.Sequence[0], Trace.CanPenetrate);
    EXPECT_EQ(Trace.Sequence[1], Trace.ProjectileHit);
    EXPECT_EQ(Trace.Sequence[2], static_cast<ZMSGID>(2375));
    EXPECT_EQ(Trace.Sequence[3], Trace.ExplodeImpact);
    EXPECT_EQ(Game->GetStats().GetCurrentShotCount(), 0);
    EXPECT_EQ(Flight->m_nHitCount, 1);
    EXPECT_NE(Flight->m_lStatusFlag & 8u, 0u);
    EXPECT_FLOAT_EQ(Flight->m_fTravelDistance, 17.0f);
    EXPECT_EQ(Host->BaseGeom()->m_vPos, ZVector3(20, 20, 25));
    SysInterface().FrameTime.secs = 1056;
    Host->CallEvents(0x10, nullptr, 0, nullptr);
    EXPECT_FALSE(Host->BaseGeom()->Active());
    EXPECT_EQ(Trace.Commands, 4u);
    EXPECT_EQ(Game->GetStats().GetCurrentShotCount(), 0);
}

TEST_F(PackedCollisionLineTest, RootQueryTraversesAllThreeCompiledTreesAndFillsRealTriangleImpact)
{
    auto coli = Ray();
    ASSERT_TRUE(Query(coli));
    ExpectWallHit(coli, ZVector3(20, 20, 24));
}

TEST_F(PackedCollisionLineTest, RayInsideEveryBroadphaseBoxStillMissesOutsidePackedTriangle)
{
    auto coli = Ray();
    coli.lp.x = coli.lp.y = 29.0f; // Inside the AABB, outside x + y <= 48.
    EXPECT_FALSE(Query(coli));
    EXPECT_EQ(coli.ColiRef, 0u);
    EXPECT_FLOAT_EQ(coli.t, 1.0f);
    EXPECT_EQ(coli.cp, ZVector3(-777.0f));
    EXPECT_EQ(Room->RoomControl() & 1u, 0u);
    auto hit = Ray(); // A miss must not leave the room's visitation bit set.
    ASSERT_TRUE(Query(hit));
    ExpectWallHit(hit, ZVector3(20, 20, 24));
}

TEST_F(PackedCollisionLineTest, SegmentEndingBeforeWallDoesNotReportInfiniteLineHit)
{
    auto coli = Ray();
    // Reach the strip AABB (z >= 23), but stop before the triangle at z = 24.
    // The cached boolean infinite-line implementation would incorrectly accept this.
    coli.ln.z = 15.5f;
    EXPECT_FALSE(Query(coli));
    EXPECT_EQ(coli.ColiRef, 0u);
    EXPECT_EQ(coli.cp, ZVector3(-777.0f));
    EXPECT_EQ(Room->RoomControl() & 1u, 0u);
}

TEST_F(PackedCollisionLineTest, ExistingPercentLimitRejectsFartherTriangleButNotItsBroadphaseBox)
{
    auto limited = Ray();
    limited.t = 0.49f; // Box entry = 15/32, triangle = 16/32.
    EXPECT_FALSE(Query(limited));
    EXPECT_FLOAT_EQ(limited.t, 0.49f);
    EXPECT_EQ(limited.cp, ZVector3(-777.0f));
    EXPECT_EQ(Room->RoomControl() & 1u, 0u);
    auto hit = Ray();
    hit.t = 0.51f;
    ASSERT_TRUE(Query(hit));
    ExpectWallHit(hit, ZVector3(20, 20, 24));
}

TEST_F(PackedCollisionLineTest, BackFaceIsRejectedUnlessBothSidesAreRequested)
{
    auto front = Ray();
    front.m_bBothSides = false;
    ASSERT_TRUE(Query(front));
    ExpectWallHit(front, ZVector3(20, 20, 24));
    auto back = Ray();
    back.lp.z = 40.0f;
    back.ln.z = -32.0f;
    back.m_bBothSides = false;
    EXPECT_FALSE(Query(back));
    EXPECT_EQ(back.cp, ZVector3(-777.0f));
    back.m_bBothSides = true;
    ASSERT_TRUE(Query(back));
    ExpectWallHit(back, ZVector3(20, 20, 24));
}

TEST_F(PackedCollisionLineTest, RotatedTranslatedRoomAndOffsetWallProduceRootSpaceImpact)
{
    // Forward room rotation is (-y,x,z); the query is not transformed via test helpers.
    const float rotation[9] {0, 0, 1, -1, 0, 0, 0, 1, 0};
    Room->BaseGeom()->m_mMat = ZMat3x3(rotation);
    Room->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
    Wall->BaseGeom()->m_vPos = ZVector3(1, -2, 1);
    GeomData.Object.iMinX += 1; GeomData.Object.iMaxX += 1;
    GeomData.Object.iMinY -= 2; GeomData.Object.iMaxY -= 2;
    GeomData.Object.iMinZ += 1; GeomData.Object.iMaxZ += 1;
    auto coli = Ray();
    coli.lp = ZVector3(-8, 41, 39);
    ASSERT_TRUE(Query(coli));
    ExpectWallHit(coli, ZVector3(-8, 41, 55));
    auto miss = Ray(); // The old untransformed ray no longer intersects the moved wall.
    EXPECT_FALSE(Query(miss));
    EXPECT_EQ(Room->RoomControl() & 1u, 0u);
}

TEST_F(PackedCollisionLineTest, ArenaOwnedWallCanBeDeletedAndReplacedWithoutStaleGeometryRef)
{
    auto first = Ray();
    ASSERT_TRUE(Query(first));
    const ZREF oldRef = Wall->GetRef();
    DeleteOwnedGeom(Wall);
    Wall = nullptr;
    EXPECT_EQ(ZGEOM::RefToPtr(oldRef), nullptr);
    auto stale = Ray();
    EXPECT_FALSE(Query(stale));
    Wall = Make<ZGROUP>("replacement packed collision wall");
    ASSERT_NE(Wall, nullptr);
    EXPECT_NE(Wall->GetRef(), oldRef);
    Wall->BaseGeom()->m_pParent = Room->BaseGeom();
    Wall->BaseGeom()->m_lControl = WallMask;
    Wall->BaseGeom()->m_lPrim = 1;
    GeomData.Object.iID = Wall->GetRef();
    auto replacement = Ray();
    ASSERT_TRUE(Query(replacement));
    ExpectWallHit(replacement, ZVector3(20, 20, 24));
}

TEST_F(CollisionLineTest, RealCompiledRoomTraversalResolvesMetadataOffsetRatherThanGeometryRef)
{
    ASSERT_NE(MetadataOffset, Room->BaseGeom()->GetRef());
    ASSERT_NE(RoomTree.GetTreeDataPtr(), RoomTree.GetBasePtrObjects());
    ASSERT_EQ(RoomTree.Data.Objects[0].iID, MetadataOffset);
    ASSERT_EQ(RoomTree.Data.Metadata[0].RoomRef, Room->BaseGeom()->GetRef());

    EXPECT_FALSE(Query());

    EXPECT_EQ(RoomTree.Calls, 1u);
    EXPECT_EQ(RoomTree.MetadataBase, reinterpret_cast<char*>(RoomTree.GetTreeDataPtr()));
    EXPECT_EQ(Room->TreeLookups, 1u);
    EXPECT_EQ(GeomTree.Calls, 1u);
    EXPECT_EQ(Room->LastType, GT_StdObjs);
    EXPECT_EQ(RoomTree.Start, ZVector3(11, 22, 33));
    EXPECT_EQ(RoomTree.End, ZVector3(15, 28, 41));
}

TEST_F(CollisionLineTest, SeedsAllThreeTraversalLimitsFromImpactAndClearsBothCacheWords)
{
    EXPECT_FALSE(Query());

    EXPECT_FLOAT_EQ(RoomTree.RoomLimit, 0.625f);
    EXPECT_FLOAT_EQ(RoomTree.GeomLimit, 0.625f);
    EXPECT_FLOAT_EQ(RoomTree.StripLimit, 0.625f);
    EXPECT_FLOAT_EQ(GeomTree.Limit, 0.625f);
    EXPECT_EQ(RoomTree.CacheAtEntry, 0ull);
    EXPECT_EQ(Impact.m_HitCache.___u0.lId, 0ull);
    EXPECT_FLOAT_EQ(Impact.fPercent, 0.625f);
    EXPECT_EQ(Collision->MaterialCalls, 0u);
}

TEST_F(CollisionLineTest, RoomTreeReceivesQueryInitializedThenTransformedEndpoints)
{
    SetTransforms();

    EXPECT_FALSE(Query());

    EXPECT_EQ(RoomTree.QueryStart, ZVector3(11, 22, 33));
    EXPECT_EQ(RoomTree.QueryDirection, ZVector3(4, 6, 8));
    EXPECT_EQ(GeomTree.QueryStart, ZVector3(11, 22, 33));
    EXPECT_EQ(GeomTree.QueryDirection, ZVector3(4, 6, 8));
    EXPECT_EQ(GeomTree.Start, ZVector3(2, -1, 3));
    EXPECT_EQ(GeomTree.End, ZVector3(8, -5, 11));
}

TEST_F(CollisionLineTest, ParentlessRoomStillReceivesInitializedWorldEndpoints)
{
    Room->BaseGeom()->m_pParent = nullptr;

    EXPECT_FALSE(Query());

    EXPECT_EQ(GeomTree.Start, ZVector3(11, 22, 33));
    EXPECT_EQ(GeomTree.End, ZVector3(15, 28, 41));
}

TEST_F(CollisionLineTest, RoomInactiveOrHiddenFlagsSkipBeforeMarkingOrLookingUpGlobalTree)
{
    for (uint32_t flags : { 0x400u, 0x800u, 0xC00u })
    {
        SCOPED_TRACE(flags);
        Room->BaseGeom()->m_lControl = flags;
        EXPECT_FALSE(Query());
        EXPECT_EQ(Room->Marks, 0u);
        EXPECT_EQ(Room->Clears, 0u);
        EXPECT_EQ(Room->TreeLookups, 0u);
        EXPECT_EQ(Room->RoomControl() & 1u, 0u);
    }
    Room->BaseGeom()->m_lControl = 0;
    EXPECT_FALSE(Query());
    EXPECT_EQ(Room->TreeLookups, 1u);
}

TEST_F(CollisionLineTest, GeometryInactiveOrHiddenFlagsSkipBeforePrimitiveTraversal)
{
    ASSERT_NO_FATAL_FAILURE(InstallGeom());
    for (uint32_t flags : { 0x400u, 0x800u, 0xC00u })
    {
        SCOPED_TRACE(flags);
        Geom->m_lControl = CollisionMask | flags;
        EXPECT_FALSE(Query());
        EXPECT_EQ(StripTree.Calls, 0u);
        EXPECT_EQ(Collision->StripCalls, 0u);
        EXPECT_EQ(Room->RoomControl() & 1u, 0u);
    }
    Geom->m_lControl = CollisionMask;
    EXPECT_FALSE(Query());
    EXPECT_EQ(StripTree.Calls, 1u);
    EXPECT_EQ(Collision->StripCalls, 1u);
}

TEST_F(CollisionLineTest, GeometryWithoutMatchingMaskOrPrimitiveDoesNotReachStripTree)
{
    ASSERT_NO_FATAL_FAILURE(InstallGeom());
    Geom->m_lControl = 0x10u;
    EXPECT_FALSE(Query());
    Geom->m_lControl = CollisionMask;
    Geom->m_lPrim = 0;
    EXPECT_FALSE(Query());
    EXPECT_EQ(StripTree.Calls, 0u);
    EXPECT_EQ(Collision->StripCalls, 0u);
    EXPECT_EQ(Room->Marks, 2u);
    EXPECT_EQ(Room->Clears, 2u);
}

TEST_F(CollisionLineTest, PrimitiveMissUsesGeometryLocalStartAndDirectionInRealStripCallback)
{
    ASSERT_NO_FATAL_FAILURE(InstallGeom());
    SetTransforms();

    EXPECT_FALSE(Query(true, false, false));

    EXPECT_EQ(StripTree.Calls, 1u);
    EXPECT_FLOAT_EQ(StripTree.Limit, 0.625f);
    EXPECT_EQ(StripTree.Start, ZVector3(1, 1, 2));
    EXPECT_EQ(StripTree.End, ZVector3(7, -3, 10));
    EXPECT_EQ(StripTree.QueryStart, ZVector3(1, 1, 2));
    EXPECT_EQ(StripTree.QueryDirection, ZVector3(6, -4, 8));
    EXPECT_EQ(Collision->StripCalls, 1u);
    EXPECT_EQ(Collision->Start, ZVector3(1, 1, 2));
    EXPECT_EQ(Collision->Direction, ZVector3(6, -4, 8));
    EXPECT_EQ(Collision->StripId, &UniqueStrips[1]);
    EXPECT_EQ(Collision->Mask, CollisionMask);
    EXPECT_FALSE(Collision->BothSides);
    EXPECT_EQ(Collision->CacheAtStrip, 0ull);
    EXPECT_EQ(Impact.m_HitCache.___u0.lId, 0ull);
    EXPECT_EQ(Room->Clears, 1u);
}

TEST_F(CollisionLineTest, PrimitiveHitPropagatesOwnerPercentCacheAndWorldPosition)
{
    ASSERT_NO_FATAL_FAILURE(InstallGeom());
    SetTransforms();
    Collision->Hit = true;

    ASSERT_TRUE(Query());

    EXPECT_EQ(Collision->Start, ZVector3(1, 1, 2));
    EXPECT_EQ(Collision->Direction, ZVector3(6, -4, 8));
    EXPECT_TRUE(Collision->BothSides);
    EXPECT_EQ(Impact.pBaseGeom, Geom);
    EXPECT_FLOAT_EQ(Impact.fPercent, 0.25f);
    EXPECT_FLOAT_EQ(RoomTree.FinalRoomLimit, 0.25f);
    EXPECT_FLOAT_EQ(RoomTree.FinalGeomLimit, 0.25f);
    EXPECT_FLOAT_EQ(RoomTree.FinalStripLimit, 0.25f);
    EXPECT_EQ(Impact.vPosition, ZVector3(12, 23.5f, 35));
    EXPECT_EQ(Impact.m_HitCache.___u0.lId, UniqueStrips[1].___u0.lId);
    EXPECT_EQ(Collision->MaterialCalls, 1u);
    EXPECT_EQ(Collision->MaterialPrim, 1u);
    EXPECT_EQ(Impact.m_iColiMaterialDescId, 73u);
    EXPECT_EQ(Room->RoomControl() & 1u, 0u);
    EXPECT_EQ(Room->Clears, 1u);
}

TEST_F(CollisionLineTest, DuplicateRoomIsVisitedOncePerMissAndMarksAreClearedForRepeatedCalls)
{
    RoomTree.AddObject(MetadataOffset);
    Room->SetRoomControl(0x20u, 0);
    for (uint32_t call = 1; call <= 3; ++call)
    {
        SCOPED_TRACE(call);
        EXPECT_FALSE(Query());
        EXPECT_EQ(GeomTree.Calls, call);
        EXPECT_EQ(Room->Marks, call);
        EXPECT_EQ(Room->Clears, call);
        EXPECT_EQ(Room->MarkAtLookup, 0x21u);
        EXPECT_EQ(Room->RoomControl(), 0x20u);
    }
}

TEST_F(CollisionLineTest, DuplicateRoomIsVisitedOncePerHitAndCanBeQueriedAgain)
{
    ASSERT_NO_FATAL_FAILURE(InstallGeom());
    RoomTree.AddObject(MetadataOffset);
    Collision->Hit = true;
    for (uint32_t call = 1; call <= 3; ++call)
    {
        SCOPED_TRACE(call);
        Impact.fPercent = 0.625f;
        Impact.m_HitCache.___u0.lId = 0xFEDCBA9876543210ull;
        ASSERT_TRUE(Query());
        EXPECT_EQ(Collision->StripCalls, call);
        EXPECT_EQ(Collision->CacheAtStrip, 0ull);
        EXPECT_EQ(Room->Marks, call);
        EXPECT_EQ(Room->Clears, call);
        EXPECT_EQ(Room->RoomControl() & 1u, 0u);
    }
}

TEST_F(CollisionLineTest, RoomWithoutGlobalTreeStillHasItsVisitedMarkCleared)
{
    Room->Tree = nullptr;
    for (uint32_t call = 1; call <= 2; ++call)
    {
        EXPECT_FALSE(Query());
        EXPECT_EQ(Room->TreeLookups, call);
        EXPECT_EQ(Room->Marks, call);
        EXPECT_EQ(Room->Clears, call);
        EXPECT_EQ(Room->RoomControl() & 1u, 0u);
    }
}

TEST_F(CollisionLineTest, WorkRoomRingWrapClearsEvictedAndRemainingRoomsOnMissAndHit)
{
    ASSERT_NO_FATAL_FAILURE(InstallGeom());
    RecordingRoom* rooms[18] { Room };
    for (uint32_t i = 1; i < 18; ++i)
    {
        rooms[i] = MakeGroup<RecordingRoom>("ring collision room");
        ASSERT_NE(rooms[i], nullptr);
        rooms[i]->Tree = &GeomTree;
        RoomTree.AddRoom(rooms[i]);
    }
    for (auto* room : rooms) room->SetRoomControl(0x20u, 0);

    // First miss, then hit: both paths must survive a second full >16-room query.
    for (uint32_t call = 1; call <= 4; ++call)
    {
        SCOPED_TRACE(call);
        Collision->Hit = call > 2;
        Impact.fPercent = 0.625f;
        EXPECT_EQ(Query(), Collision->Hit);
        EXPECT_EQ(GeomTree.Calls, call * 18);
        for (auto* room : rooms)
        {
            EXPECT_EQ(room->Marks, call);
            EXPECT_EQ(room->Clears, call);
            EXPECT_EQ(room->RoomControl(), 0x20u);
        }
    }
}

TEST_F(CollisionLineTest, RealCompiledTraversalPrunesRoomBeyondInitialImpactPercent)
{
    // Query enters this box at t=0.75, beyond the caller's existing t=0.5 limit.
    RoomTree.Data.Objects[0].iMinX = 32768 + 14;
    Impact.fPercent = 0.5f;

    EXPECT_FALSE(Query());

    EXPECT_FLOAT_EQ(RoomTree.RoomLimit, 0.5f);
    EXPECT_EQ(Room->TreeLookups, 0u);
    EXPECT_EQ(Room->Marks, 0u);
    EXPECT_EQ(Impact.m_HitCache.___u0.lId, 0ull);
}

TEST_F(CollisionLineTest, DisabledStaticAndDynamicChecksStillResetStaleCacheWithoutTraversal)
{
    EXPECT_FALSE(Query(false, false));
    EXPECT_EQ(Impact.m_HitCache.___u0.lId, 0ull);
    EXPECT_FLOAT_EQ(Impact.fPercent, 0.625f);
    EXPECT_EQ(RoomTree.Calls, 0u);
    EXPECT_EQ(Collision->DynamicCalls, 0u);
}

TEST_F(CollisionLineTest, DynamicDispatchRequiresEnabledCheckAndDynamicRootContainer)
{
    Root->m_bDynamicContainer = false;
    EXPECT_FALSE(Query(false, true));
    EXPECT_EQ(Collision->DynamicCalls, 0u);

    Root->m_bDynamicContainer = true;
    EXPECT_FALSE(Query(false, false));
    EXPECT_EQ(Collision->DynamicCalls, 0u);

    Impact.m_HitCache.___u0.lId = 0xFEDCBA9876543210ull;
    EXPECT_FALSE(Query(false, true));
    EXPECT_EQ(Collision->DynamicCalls, 1u);
    EXPECT_EQ(Collision->DynamicGroup, Root);
    EXPECT_EQ(Collision->DynamicType, GT_StdObjs);
    EXPECT_EQ(Collision->DynamicStart, ZVector3(11, 22, 33));
    EXPECT_EQ(Collision->DynamicDirection, ZVector3(4, 6, 8));
    EXPECT_TRUE(Collision->DynamicBothSides);
    EXPECT_EQ(Collision->DynamicMask, static_cast<int>(CollisionMask));
    EXPECT_EQ(Collision->DynamicCache, 0ull);
    EXPECT_FLOAT_EQ(Collision->DynamicLimit, 0.625f);
    EXPECT_EQ(RoomTree.Calls, 0u);
}
