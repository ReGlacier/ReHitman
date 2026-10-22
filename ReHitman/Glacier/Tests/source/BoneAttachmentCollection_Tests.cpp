#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/Entry/ZRenderEntryBones.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <type_traits>
#include <cstring>
#include <initializer_list>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZBoneModifyBase) == 0x328);
    static_assert(sizeof(ZBoneModifyBase::ZAttachGeom) == 0x38);
    static_assert(sizeof(ZRenderEntryBones) == 0xB0);
    static_assert(std::is_same_v<decltype(&ZBoneModifyBase::GetAttachedBaseGeoms),
        uint32_t (ZBoneModifyBase::*)(ZBaseGeom**, const ZLNKOBJ*)>);

    class CollectionGame final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
        void AddItemOnGround(ZItem*) override {}
        void RemoveItemOnGround(ZItem*) override {}
    };

    class CollectionPrims final : public ZPrimControlWintel
    {
    public:
        CollectionPrims() : ZPrimControlWintel(false)
        {
            for (auto& matrix : Conversion) matrix.Reset();
            for (auto& definition : Definitions) definition.lPrevBoneNr = 0xFF;
        }
        const float* GetConvBones(uint32_t prim) override
        {
            ++ConversionQueries;
            ConversionPrim = prim;
            return Conversion[0];
        }
        const uint8_t* GetBoneIdToIndexLookup(uint32_t prim) override
        {
            ++LookupQueries;
            LookupPrim = prim;
            return Lookup;
        }
        const SBoneDefinition* GetBoneDefinitions(uint32_t) override { return Definitions; }
        ZMat3x3 Conversion[2];
        SBoneDefinition Definitions[2]{};
        uint8_t Lookup[256]{};
        int ConversionQueries = 0;
        int LookupQueries = 0;
        uint32_t ConversionPrim = 0;
        uint32_t LookupPrim = 0;
    };

    class CollectionDraw final : public ZRenderDraw
    {
    public:
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override { ADD_FAILURE(); return nullptr; }
    };

    class CollectionLeafEntry final : public ZRenderEntryGeom
    {
    public:
        CollectionLeafEntry() : ZRenderEntryGeom({nullptr, nullptr, 0}) {}
        void Update() override { ++Updates; }
        int Updates = 0;
    };

    class RootTMOwner final : public ZLNKOBJ
    {
    public:
        using ZLNKOBJ::ZLNKOBJ;

        bool GetAttachedGeomMatPos(const ZBaseGeom* target, float* matrix, float* position) const override
        {
            ++AttachmentCalls;
            AttachmentTarget = target;
            *reinterpret_cast<ZMat3x3*>(matrix) = AttachmentMatrix;
            *reinterpret_cast<ZVector3*>(position) = AttachmentPosition;
            return true;
        }

        ZMat3x3 AttachmentMatrix{0, -1, 0, 0, 0, 1, 1, 0, 0};
        ZVector3 AttachmentPosition{1.0f, 2.0f, 3.0f};
        mutable uint32_t AttachmentCalls = 0;
        mutable const ZBaseGeom* AttachmentTarget = nullptr;
    };

    class BoneAttachmentCollectionTest : public Tests::EngineFixture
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
            PreviousRender = g_pRenderDll;
            PreviousGame = g_pGameData;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 64, 0x40000, 4096, 0x10000);
            Game = ZUniMemory::New<CollectionGame>();
            g_pGameData = Game;
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Prims = ZUniMemory::New<CollectionPrims>();
            Render->m_pPrimControl = Prims;
            g_pRenderDll = Render;
            Owner = MakeGeom<ZLNKOBJ>("attachment_owner");
            Owner->BaseGeom()->m_lPrim = 0x41;
            Bones = ZUniMemory::New<ZBoneModifyBase>(1);
            Owner->m_pBoneModify = Bones;
            Entry = ZUniMemory::New<ZRenderEntryBones>(ZRenderEntryGeomCreateInfo{nullptr, nullptr, 0});
            Entry->m_pBaseGeom = Owner->BaseGeom();
        }

        void TearDown() override
        {
            if (BufferOwnedCopy)
            {
                // CopyGeom allocates through the geom factory/arena, not ZUniMemory::New.
                const ZREF ref = BufferOwnedCopy->GetRef();
                auto* memory = ZGeomBuffer::Instance().m_BaseGeomMemoryManager;
                const uint32_t count = memory->Count();
                BufferOwnedCopy->Delete();
                BufferOwnedCopy = nullptr;
                EXPECT_EQ(ZGeomBuffer::Instance().GeomRefToPtr(ref), nullptr);
                EXPECT_EQ(memory->Count(), count - 1);
            }
            if (Draw)
            {
                Draw->m_apRenderEntryLookup[1] = Draw->m_apRenderEntryLookup[2] = nullptr;
                ZUniMemory::Delete(Draw);
            }
            for (auto* leafEntry : LeafEntries) ZUniMemory::Delete(leafEntry);
            ZUniMemory::Delete(Entry);
            Owner->m_pBoneModify = nullptr;
            ZUniMemory::Delete(Bones);
            // The fixture owns every real geom separately; detach the test hierarchy
            // before invoking destructors so ZGROUP does not delete its children twice.
            for (uint32_t i = 0; i < GeomCount; ++i)
            {
                auto* geom = Geoms[i];
                if (geom->IsDerivedFrom<ZGROUP>())
                {
                    auto* group = static_cast<ZGROUP*>(geom);
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
                auto* base = geom->BaseGeom();
                base->m_pParent = nullptr;
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
            }
            while (GeomCount)
            {
                auto* geom = Geoms[--GeomCount];
                auto* base = geom->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            Render->m_pPrimControl = nullptr;
            ZUniMemory::Delete(Prims);
            ZUniMemory::Delete(Render);
            g_pRenderDll = PreviousRender;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T> T* MakeGeom(const char* name, ZGROUP* parent = nullptr)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_lControl = 0;
            base->m_lPrim = 0;
            base->m_lDrawId = 0;
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            base->m_pParent = nullptr;
            base->SetPrev(nullptr);
            base->SetNext(nullptr);
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
            }
            if constexpr (std::is_base_of_v<ZItemWeapon, T>)
                geom->m_rMuzzleLight = 0;
            Geoms[GeomCount++] = geom;
            // Link actual base geoms in a deterministic order without invoking
            // unrelated state creation, room assignment or primitive allocation.
            if (parent)
            {
                base->m_pParent = parent->BaseGeom();
                base->SetPrev(parent->m_pGroupLast);
                if (parent->m_pGroupLast)
                    parent->m_pGroupLast->SetNext(base);
                else
                    parent->m_pGroupFirst = base;
                parent->m_pGroupLast = base;
                ++parent->m_NrAttachGeom;
            }
            return geom;
        }

        ZSTDOBJ* Leaf(ZGROUP* parent = nullptr, uint32_t prim = 0x1368)
        {
            auto* leaf = MakeGeom<ZSTDOBJ>("weapon_mesh", parent);
            leaf->BaseGeom()->m_lPrim = prim;
            leaf->BaseGeom()->m_lControl = ZCOWNERDRAW;
            return leaf;
        }

        void Attach(ZGEOM* geom, uint32_t bone = 31)
        {
            ZBoneModifyBase::ZAttachGeom attachment{};
            attachment.m_rBaseGeom = geom ? geom->GetRef() : 0;
            attachment.m_lBoneId = bone;
            attachment.m_mOffset.Reset();
            attachment.m_vOffset = ZVector3(11.0f, -8.0f, 0.1f);
            Bones->m_AttachedGeoms.Push(attachment);
        }

        uint32_t Collect() { return Bones->GetAttachedBaseGeoms(Output, Owner); }

        static uint32_t GateMask(unsigned bits)
        {
            return ((bits & 1) ? ZCHIDDEN : 0u)
                | ((bits & 2) ? ZCINACTIVE : 0u)
                | ((bits & 4) ? ZCINVISIBLE : 0u);
        }

        ZLNKOBJ* Owner = nullptr;
        ZBoneModifyBase* Bones = nullptr;
        ZRenderEntryBones* Entry = nullptr;
        CollectionDraw* Draw = nullptr;
        CollectionLeafEntry* LeafEntries[2]{};
        CollectionGame* Game = nullptr;
        CollectionPrims* Prims = nullptr;
        ZRenderBaseDll* Render = nullptr;
        ZBaseGeom* Output[13]{};
        ZGEOM* Geoms[64]{};
        uint32_t GeomCount = 0;
        ZGEOM* BufferOwnedCopy = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        ZGameData* PreviousGame = nullptr;
    };

    TEST_F(BoneAttachmentCollectionTest, ItemRootTMUsesOwnerNotMainAndFollowsOwnerChanges)
    {
        auto* world = MakeGeom<ZGROUP>("owner_world");
        auto* firstOwner = MakeGeom<RootTMOwner>("first_owner", world);
        auto* nextOwner = MakeGeom<RootTMOwner>("next_owner", world);
        auto* main = MakeGeom<RootTMOwner>("template_Ground01", world);
        auto* weapon = MakeGeom<ZItemWeapon>("weapon");
        world->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
        firstOwner->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, -1, 0, 0, 0, 1, 0);
        firstOwner->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
        nextOwner->BaseGeom()->m_vPos = ZVector3(-10.0f, -20.0f, -30.0f);
        main->BaseGeom()->m_vPos = ZVector3(900.0f);
        weapon->BaseGeom()->m_lControl = ZCOWNERDRAW;
        weapon->SetMain(main->GetRef());
        // Isolate the root-TM reader from SetItemOwner's inventory/state callbacks.
        weapon->m_rItemOwner = firstOwner->GetRef();
        ASSERT_NE(weapon->GetMain(), weapon->GetItemOwner());

        ZMat3x3 matrix;
        for (auto& component : matrix.data) component = -107374176.0f;
        ZVector3 position(-17.0f);
        weapon->GetItemRootTM(matrix, position);

        EXPECT_EQ(firstOwner->AttachmentCalls, 1u);
        EXPECT_EQ(firstOwner->AttachmentTarget, weapon->BaseGeom());
        EXPECT_EQ(main->AttachmentCalls, 0u);
        EXPECT_EQ(nextOwner->AttachmentCalls, 0u);
        EXPECT_EQ(matrix, ZMat3x3(1, 0, 0, 0, 0, 1, 0, 1, 0));
        EXPECT_EQ(position, ZVector3(108.0f, 221.0f, 333.0f));

        weapon->m_rItemOwner = nextOwner->GetRef();
        weapon->GetMainItemRootTM(matrix, position);

        EXPECT_EQ(nextOwner->AttachmentCalls, 1u);
        EXPECT_EQ(nextOwner->AttachmentTarget, weapon->BaseGeom());
        EXPECT_EQ(firstOwner->AttachmentCalls, 1u);
        EXPECT_EQ(main->AttachmentCalls, 0u);
        EXPECT_EQ(weapon->GetMain(), main);
        EXPECT_EQ(matrix, nextOwner->AttachmentMatrix);
        EXPECT_EQ(position, ZVector3(91.0f, 182.0f, 273.0f));
    }

    TEST_F(BoneAttachmentCollectionTest, ItemRootTMResolvesContainerOwnerAndUsesContainerAttachment)
    {
        auto* world = MakeGeom<ZGROUP>("container_owner_world");
        auto* owner = MakeGeom<RootTMOwner>("container_owner", world);
        auto* main = MakeGeom<RootTMOwner>("weapon_template_main", world);
        auto* containerMain = MakeGeom<RootTMOwner>("container_template_main", world);
        auto* container = MakeGeom<ZItemContainer>("container");
        auto* weapon = MakeGeom<ZItemWeapon>("contained_weapon");
        world->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
        owner->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, -1, 0, 0, 0, 1, 0);
        owner->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
        weapon->BaseGeom()->m_lControl = ZCOWNERDRAW;
        weapon->SetMain(main->GetRef());
        container->SetMain(containerMain->GetRef());
        weapon->m_rItemOwner = container->GetRef();
        container->m_rItemOwner = owner->GetRef();
        ASSERT_TRUE(container->IsDerivedFrom<ZItemContainer>());
        ASSERT_NE(container->GetMain(), container->GetItemOwner());

        ZMat3x3 matrix;
        for (auto& component : matrix.data) component = -107374176.0f;
        ZVector3 position(-17.0f);
        weapon->GetItemRootTM(matrix, position);

        EXPECT_EQ(owner->AttachmentCalls, 1u);
        EXPECT_EQ(owner->AttachmentTarget, container->BaseGeom());
        EXPECT_EQ(main->AttachmentCalls, 0u);
        EXPECT_EQ(containerMain->AttachmentCalls, 0u);
        EXPECT_EQ(matrix, ZMat3x3(1, 0, 0, 0, 0, 1, 0, 1, 0));
        EXPECT_EQ(position, ZVector3(108.0f, 221.0f, 333.0f));
        EXPECT_EQ(weapon->GetMain(), main);
        EXPECT_EQ(container->GetMain(), containerMain);
    }

    TEST_F(BoneAttachmentCollectionTest, ItemRootTMWithNullOwnerLeavesOutputsAndMainUntouched)
    {
        auto* main = MakeGeom<RootTMOwner>("unowned_template_main");
        auto* weapon = MakeGeom<ZItemWeapon>("unowned_weapon");
        weapon->BaseGeom()->m_lControl = ZCOWNERDRAW;
        weapon->SetMain(main->GetRef());
        weapon->m_rItemOwner = 0;
        const ZMat3x3 original(2, 3, 5, 7, 11, 13, 17, 19, 23);
        const ZVector3 originalPosition(29.0f, 31.0f, 37.0f);
        ZMat3x3 matrix = original;
        ZVector3 position = originalPosition;

        weapon->GetItemRootTM(matrix, position);
        EXPECT_EQ(matrix, original);
        EXPECT_EQ(position, originalPosition);
        weapon->GetMainItemRootTM(matrix, position);
        EXPECT_EQ(matrix, original);
        EXPECT_EQ(position, originalPosition);
        EXPECT_EQ(main->AttachmentCalls, 0u);
        EXPECT_EQ(weapon->GetMain(), main);
    }

    TEST_F(BoneAttachmentCollectionTest, WeaponCopyGeomKeepsPartAlignmentInsteadOfIdentityDestination)
    {
        auto* sourceGroup = MakeGeom<ZGROUP>("weapon_template");
        auto* source = MakeGeom<ZSTDOBJ>("Ground01", sourceGroup);
        auto* weapon = MakeGeom<ZItemWeapon>("created_weapon");
        const ZMat3x3 sourceMat(-1, 0, 0, 0, 1, 0, 0, 0, 1);
        const ZVector3 sourcePos(0, -2, -14);
        source->BaseGeom()->m_mMat = sourceMat;
        source->BaseGeom()->m_vPos = sourcePos;
        const ZMat3x3 destinationMat = weapon->BaseGeom()->m_mMat;
        const ZVector3 destinationPos = weapon->BaseGeom()->m_vPos;

        // Exercise the real duplication path without requiring scene resource headers.
        EngineData().DisableResources();
        auto* copy = weapon->CopyGeom(source, source, weapon, true);
        BufferOwnedCopy = copy;
        EngineData().EnableResources();
        ASSERT_NE(copy, nullptr);
        EXPECT_NE(copy, source);
        EXPECT_EQ(copy->BaseGeom()->ParentGroup(), weapon);
        EXPECT_EQ(copy->BaseGeom()->m_mMat, sourceMat);
        EXPECT_EQ(copy->BaseGeom()->m_vPos, sourcePos);
        EXPECT_EQ(source->BaseGeom()->m_mMat, sourceMat);
        EXPECT_EQ(source->BaseGeom()->m_vPos, sourcePos);
        EXPECT_EQ(weapon->BaseGeom()->m_mMat, destinationMat);
        EXPECT_EQ(weapon->BaseGeom()->m_vPos, destinationPos);
    }

    TEST_F(BoneAttachmentCollectionTest, WeaponCopyGeomUsesSeparateAlignmentArgumentForMarkerCopies)
    {
        auto* sourceGroup = MakeGeom<ZGROUP>("weapon_template");
        auto* source = MakeGeom<ZSTDOBJ>("light_source", sourceGroup);
        auto* alignment = MakeGeom<ZSTDOBJ>("PosBox_Light", sourceGroup);
        auto* destination = MakeGeom<ZGROUP>("effect_destination");
        auto* weapon = MakeGeom<ZItemWeapon>("weapon");
        const ZMat3x3 sourceMat(0, 1, 0, 0, 0, 1, 1, 0, 0);
        const ZVector3 sourcePos(11, 13, 17);
        const ZMat3x3 alignmentMat(0, 0, 1, -1, 0, 0, 0, 1, 0);
        const ZVector3 alignmentPos(19, 23, 29);
        source->BaseGeom()->m_mMat = sourceMat;
        source->BaseGeom()->m_vPos = sourcePos;
        alignment->BaseGeom()->m_mMat = alignmentMat;
        alignment->BaseGeom()->m_vPos = alignmentPos;
        destination->BaseGeom()->m_vPos = ZVector3(1000, 2000, 3000);
        const ZMat3x3 destinationMat = destination->BaseGeom()->m_mMat;

        // PC 0x50F9B7 reads entryESP+8: argument 2, not from or inGroup.
        EngineData().DisableResources();
        auto* copy = weapon->CopyGeom(source, alignment, destination, false);
        BufferOwnedCopy = copy;
        EngineData().EnableResources();
        ASSERT_NE(copy, nullptr);
        EXPECT_EQ(copy->BaseGeom()->ParentGroup(), destination);
        EXPECT_EQ(copy->BaseGeom()->m_mMat, alignmentMat);
        EXPECT_EQ(copy->BaseGeom()->m_vPos, alignmentPos);
        EXPECT_EQ(source->BaseGeom()->m_mMat, sourceMat);
        EXPECT_EQ(source->BaseGeom()->m_vPos, sourcePos);
        EXPECT_EQ(alignment->BaseGeom()->m_mMat, alignmentMat);
        EXPECT_EQ(alignment->BaseGeom()->m_vPos, alignmentPos);
        EXPECT_EQ(destination->BaseGeom()->m_mMat, destinationMat);
        EXPECT_EQ(destination->BaseGeom()->m_vPos, ZVector3(1000, 2000, 3000));
    }

    TEST_F(BoneAttachmentCollectionTest, AttachmentUpdatesUseRenderedOwnerTMForGroupsAndDirectLeaves)
    {
        auto* weapon = MakeGeom<ZItemWeapon>("render_only_weapon");
        auto* mesh = Leaf(weapon);
        auto* direct = Leaf();
        mesh->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, -1, 0, 0, 0, 1, 0);
        mesh->BaseGeom()->m_vPos = ZVector3(7, 8, 9);
        Owner->BaseGeom()->m_mMat = ZMat3x3(0, 1, 0, 0, 0, 1, 1, 0, 0);
        Owner->BaseGeom()->m_vPos = ZVector3(-1000, -2000, -3000);
        Entry->m_ObjectToWorldMatrix.m0 = ZMat3x3(-1, 0, 0, 0, 1, 0, 0, 0, 1);
        Entry->m_ObjectToWorldMatrix.p0 = ZVector3(100, 200, 300);
        Attach(weapon, 31);
        Attach(direct, 32);
        Bones->m_AttachedGeoms.Get(0)->m_vOffset = ZVector3(4, 5, 6);
        Bones->m_AttachedGeoms.Get(1)->m_vOffset.Reset();
        Prims->Lookup[31] = 1;
        Prims->Lookup[32] = 0;
        Bones->m_lNumActiveBones = 2;
        Entry->m_lPrimId = Owner->Prim();
        Entry->m_lNumAllocatedBones = 2;
        const size_t bytes = 144 + 2 * (48 + sizeof(ZBone));
        Entry->m_pBoneData = static_cast<char*>(ZUniMemory::Allocate(bytes));
        std::memset(Entry->m_pBoneData, 0, bytes);
        auto* pose = const_cast<ZBone*>(Entry->GetBones());
        pose[0]._Mat.Reset();
        pose[1]._Mat.Reset();
        pose[0]._Pos = ZVector3(10, 20, 30);
        pose[1]._Pos = ZVector3(1, 2, 3);
        Draw = ZUniMemory::New<CollectionDraw>();
        mesh->BaseGeom()->m_lDrawId = 1;
        direct->BaseGeom()->m_lDrawId = 2;
        for (uint32_t i = 0; i < 2; ++i)
        {
            LeafEntries[i] = ZUniMemory::New<CollectionLeafEntry>();
            Draw->m_apRenderEntryLookup[i + 1] = LeafEntries[i];
        }
        for (bool firstPerson : {false, true})
        {
            SCOPED_TRACE(firstPerson);
            ASSERT_TRUE(Draw->UpdateAttachedBaseGeomsPositions(Entry, firstPerson));
            EXPECT_EQ(LeafEntries[0]->m_ObjectToWorldMatrix.m0,
                ZMat3x3(-1, 0, 0, 0, 0, -1, 0, 1, 0));
            EXPECT_EQ(LeafEntries[0]->m_ObjectToWorldMatrix.p0, ZVector3(82, 215, 312));
            EXPECT_EQ(LeafEntries[1]->m_ObjectToWorldMatrix.m0, Entry->m_ObjectToWorldMatrix.m0);
            EXPECT_EQ(LeafEntries[1]->m_ObjectToWorldMatrix.p0, ZVector3(70, 220, 310));
        }
        EXPECT_EQ(LeafEntries[0]->Updates, 2);
        EXPECT_EQ(LeafEntries[1]->Updates, 2);
        EXPECT_EQ(Owner->BaseGeom()->m_vPos, ZVector3(-1000, -2000, -3000));
        EXPECT_EQ(mesh->BaseGeom()->m_vPos, ZVector3(7, 8, 9));
    }

    TEST_F(BoneAttachmentCollectionTest, PrimitiveFreeWeaponRootEmitsDrawableChildrenNotRoot)
    {
        auto* weapon = MakeGeom<ZItemWeapon>("SMG_FamaeSAF_01");
        auto* mesh = Leaf(weapon);
        auto* nested = MakeGeom<ZGROUP>("weapon_subgroup", weapon);
        auto* nestedMesh = Leaf(nested, 0x1369);
        Attach(weapon);
        ASSERT_EQ(weapon->BaseGeom()->m_lPrim, 0u);
        ASSERT_EQ(Collect(), 2u);
        EXPECT_EQ(Output[0], mesh->BaseGeom());
        EXPECT_EQ(Output[1], nestedMesh->BaseGeom());
        EXPECT_EQ(Bones->m_AttachedGeoms.Count(), 1u);
        EXPECT_EQ(Bones->m_AttachedGeoms.Get(0)->m_rBaseGeom, weapon->GetRef());
        EXPECT_EQ(Bones->m_AttachedGeoms.Get(0)->m_lBoneId, 31u);
        EXPECT_EQ(weapon->BaseGeom()->m_lControl, 0u);
        EXPECT_EQ(mesh->BaseGeom()->m_lControl, ZCOWNERDRAW);
    }

    TEST_F(BoneAttachmentCollectionTest, BoneEntryAppendsLeavesWithOwnerAndPreservesBothHandSlots)
    {
        auto* right = MakeGeom<ZItemWeapon>("right_weapon");
        auto* first = Leaf(right);
        auto* second = Leaf(right);
        auto* left = MakeGeom<ZItemWeapon>("left_weapon");
        auto* third = Leaf(left);
        Attach(right, 31);
        Attach(left, 32);
        ZStackArray<1024, ZRenderEntry::ZAttachedBaseGeom> collected;
        collected.Push({Owner->BaseGeom(), nullptr});
        Entry->GetAttachedBaseGeoms(&collected);
        ASSERT_EQ(collected.Count(), 4u);
        EXPECT_EQ(collected.Get(0)->m_pBaseGeom, Owner->BaseGeom());
        ZBaseGeom* expected[] = {first->BaseGeom(), second->BaseGeom(), third->BaseGeom()};
        for (uint32_t i = 0; i < 3; ++i)
        {
            EXPECT_EQ(collected.Get(i + 1)->m_pBaseGeom, expected[i]);
            EXPECT_EQ(collected.Get(i + 1)->m_pOwner, Entry);
        }
        ASSERT_EQ(Bones->m_AttachedGeoms.Count(), 2u);
        EXPECT_EQ(Bones->GetAttachedBaseGeomBoneId(right->BaseGeom()), 31u);
        EXPECT_EQ(Bones->GetAttachedBaseGeomBoneId(left->BaseGeom()), 32u);
        EXPECT_EQ(Bones->m_AttachedGeoms.Get(0)->m_vOffset, ZVector3(11.0f, -8.0f, 0.1f));
    }

    TEST_F(BoneAttachmentCollectionTest, CollectedMeshesUseTheirOriginalHandBoneForPositionUpdates)
    {
        auto* right = MakeGeom<ZItemWeapon>("right_weapon");
        auto* rightMesh = Leaf(right);
        rightMesh->BaseGeom()->m_vPos = ZVector3(4.0f, 5.0f, 6.0f);
        auto* left = MakeGeom<ZItemWeapon>("left_weapon");
        auto* leftMesh = Leaf(left);
        Attach(right, 31);
        Attach(left, 32);
        Bones->m_AttachedGeoms.Get(0)->m_vOffset.Reset();
        Bones->m_AttachedGeoms.Get(1)->m_vOffset.Reset();
        Owner->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
        Entry->m_ObjectToWorldMatrix.m0 = Owner->BaseGeom()->m_mMat;
        Entry->m_ObjectToWorldMatrix.p0 = Owner->BaseGeom()->m_vPos;
        Prims->Lookup[31] = 1;
        Prims->Lookup[32] = 0;
        Bones->m_lNumActiveBones = 2;
        Entry->m_lPrimId = Owner->Prim();
        Entry->m_lNumAllocatedBones = 2;
        const size_t bytes = 144 + 2 * (48 + sizeof(ZBone));
        Entry->m_pBoneData = static_cast<char*>(ZUniMemory::Allocate(bytes));
        std::memset(Entry->m_pBoneData, 0, bytes);
        auto* pose = const_cast<ZBone*>(Entry->GetBones());
        pose[0]._Mat.Reset();
        pose[1]._Mat.Reset();
        pose[0]._Pos = ZVector3(10.0f, 20.0f, 30.0f);
        pose[1]._Pos = ZVector3(1.0f, 2.0f, 3.0f);
        Draw = ZUniMemory::New<CollectionDraw>();
        rightMesh->BaseGeom()->m_lDrawId = 1;
        leftMesh->BaseGeom()->m_lDrawId = 2;
        for (uint32_t i = 0; i < 2; ++i)
        {
            LeafEntries[i] = ZUniMemory::New<CollectionLeafEntry>();
            Draw->m_apRenderEntryLookup[i + 1] = LeafEntries[i];
        }
        ZStackArray<1024, ZRenderEntry::ZAttachedBaseGeom> collected;
        Entry->GetAttachedBaseGeoms(&collected);
        ASSERT_EQ(collected.Count(), 2u);
        EXPECT_EQ(collected.Get(0)->m_pBaseGeom, rightMesh->BaseGeom());
        EXPECT_EQ(collected.Get(1)->m_pBaseGeom, leftMesh->BaseGeom());
        ASSERT_TRUE(Draw->UpdateAttachedBaseGeomsPositions(Entry, true));
        EXPECT_EQ(LeafEntries[0]->Updates, 1);
        EXPECT_EQ(LeafEntries[1]->Updates, 1);
        EXPECT_EQ(LeafEntries[0]->m_ObjectToWorldMatrix.p0, ZVector3(105.0f, 207.0f, 309.0f));
        EXPECT_EQ(LeafEntries[1]->m_ObjectToWorldMatrix.p0, ZVector3(110.0f, 220.0f, 330.0f));
        EXPECT_EQ(Bones->GetAttachedBaseGeomBoneId(right->BaseGeom()), 31u);
        EXPECT_EQ(Bones->GetAttachedBaseGeomBoneId(left->BaseGeom()), 32u);
    }

    TEST_F(BoneAttachmentCollectionTest, GroupRootRejectMaskMatchesPc)
    {
        auto* root = MakeGeom<ZGROUP>("root");
        auto* child = Leaf(root);
        Attach(root);
        for (unsigned bits = 0; bits < 8; ++bits)
        {
            SCOPED_TRACE(bits);
            root->BaseGeom()->m_lControl = GateMask(bits);
            EXPECT_EQ(Collect(), bits == 0 ? 1u : 0u);
        }
        root->BaseGeom()->m_lControl = ZCINVIEW | ZCCHKLIGHT;
        ASSERT_EQ(Collect(), 1u);
        EXPECT_EQ(Output[0], child->BaseGeom());
    }

    TEST_F(BoneAttachmentCollectionTest, GroupLeafRejectMaskMatchesPc)
    {
        auto* root = MakeGeom<ZGROUP>("root");
        auto* child = Leaf(root);
        Attach(root);
        for (unsigned bits = 0; bits < 8; ++bits)
        {
            SCOPED_TRACE(bits);
            child->BaseGeom()->m_lControl = ZCOWNERDRAW | GateMask(bits);
            EXPECT_EQ(Collect(), bits == 0 ? 1u : 0u);
        }
    }

    TEST_F(BoneAttachmentCollectionTest, GroupImmediateParentRejectMaskMatchesPc)
    {
        auto* root = MakeGeom<ZGROUP>("root");
        auto* nested = MakeGeom<ZGROUP>("parent", root);
        Leaf(nested);
        Attach(root);
        for (unsigned bits = 0; bits < 8; ++bits)
        {
            SCOPED_TRACE(bits);
            nested->BaseGeom()->m_lControl = GateMask(bits);
            EXPECT_EQ(Collect(), bits == 0 ? 1u : 0u);
        }
    }

    TEST_F(BoneAttachmentCollectionTest, HiddenGrandparentIsNotAnAdditionalRecursiveGate)
    {
        auto* root = MakeGeom<ZGROUP>("root");
        auto* hidden = MakeGeom<ZGROUP>("hidden_grandparent", root);
        hidden->BaseGeom()->m_lControl = ZCHIDDEN;
        auto* clear = MakeGeom<ZGROUP>("clear_parent", hidden);
        auto* child = Leaf(clear);
        Attach(root);
        // Native tests the attached root, leaf and immediate parent only.
        ASSERT_EQ(Collect(), 1u);
        EXPECT_EQ(Output[0], child->BaseGeom());
    }

    TEST_F(BoneAttachmentCollectionTest, EligibleNonOwnerDrawLeafStopsOnlyCurrentGroup)
    {
        auto* root = MakeGeom<ZGROUP>("root");
        auto* first = Leaf(root);
        auto* privateLeaf = Leaf(root);
        privateLeaf->BaseGeom()->m_lControl = 0;
        Leaf(root);
        auto* nextAttachment = Leaf();
        Attach(root);
        Attach(nextAttachment, 32);
        ASSERT_EQ(Collect(), 2u);
        EXPECT_EQ(Output[0], first->BaseGeom());
        EXPECT_EQ(Output[1], nextAttachment->BaseGeom());
    }

    TEST_F(BoneAttachmentCollectionTest, HiddenNonOwnerDrawLeafDoesNotStopTraversal)
    {
        auto* root = MakeGeom<ZGROUP>("root");
        auto* hidden = Leaf(root);
        hidden->BaseGeom()->m_lControl = ZCHIDDEN;
        auto* visible = Leaf(root);
        Attach(root);
        ASSERT_EQ(Collect(), 1u);
        EXPECT_EQ(Output[0], visible->BaseGeom());
    }

    TEST_F(BoneAttachmentCollectionTest, DirectPrimitiveRejectsHiddenInvisibleButRetainsInactive)
    {
        auto* parent = MakeGeom<ZGROUP>("hidden_parent");
        parent->BaseGeom()->m_lControl = ZCHIDDEN | ZCINACTIVE | ZCINVISIBLE;
        auto* leaf = Leaf(parent);
        Attach(leaf);
        for (unsigned bits = 0; bits < 8; ++bits)
        {
            SCOPED_TRACE(bits);
            leaf->BaseGeom()->m_lControl = ZCOWNERDRAW | GateMask(bits);
            EXPECT_EQ(Collect(), (bits & 5) == 0 ? 1u : 0u);
        }
    }

    TEST_F(BoneAttachmentCollectionTest, GroupsAndPrimitiveFreeLeavesAreNotDrawableOutput)
    {
        auto* root = MakeGeom<ZGROUP>("root");
        root->BaseGeom()->m_lPrim = 100;
        auto* nested = MakeGeom<ZGROUP>("nested", root);
        nested->BaseGeom()->m_lPrim = 101;
        Leaf(nested, 0);
        auto* visible = Leaf(nested);
        Attach(root);
        ASSERT_EQ(Collect(), 1u);
        EXPECT_EQ(Output[0], visible->BaseGeom());
    }

    TEST_F(BoneAttachmentCollectionTest, TwelveOutputLimitDoesNotOverwriteCallerSentinel)
    {
        auto* root = MakeGeom<ZGROUP>("root");
        ZSTDOBJ* children[13];
        for (auto& child : children)
            child = Leaf(root);
        Attach(root);
        Output[12] = Owner->BaseGeom();
        ASSERT_EQ(Collect(), 12u);
        for (uint32_t i = 0; i < 12; ++i)
            EXPECT_EQ(Output[i], children[i]->BaseGeom());
        EXPECT_EQ(Output[12], Owner->BaseGeom());
    }

    TEST_F(BoneAttachmentCollectionTest, InvalidSlotRemovalProcessesSwapLastBeforeNextIndex)
    {
        auto* first = Leaf();
        auto* last = Leaf();
        Attach(nullptr, 1);
        Attach(first, 20);
        Attach(last, 31);
        ASSERT_EQ(Collect(), 2u);
        EXPECT_EQ(Output[0], last->BaseGeom());
        EXPECT_EQ(Output[1], first->BaseGeom());
        ASSERT_EQ(Bones->m_AttachedGeoms.Count(), 2u);
        EXPECT_EQ(Bones->m_AttachedGeoms.Get(0)->m_rBaseGeom, last->GetRef());
        EXPECT_EQ(Bones->m_AttachedGeoms.Get(0)->m_lBoneId, 31u);
        EXPECT_EQ(Bones->m_AttachedGeoms.Get(1)->m_lBoneId, 20u);
    }

    TEST_F(BoneAttachmentCollectionTest, NoGroupTraverseStillReturnsTheOriginalAttachmentRoot)
    {
        auto* weapon = MakeGeom<ZItemWeapon>("weapon");
        auto* child = Leaf(weapon);
        Attach(weapon);
        ASSERT_EQ(Bones->GetAttachedBaseGeomsNoGroupTraverse(Output, Owner), 1u);
        EXPECT_EQ(Output[0], weapon->BaseGeom());
        ASSERT_EQ(Collect(), 1u);
        EXPECT_EQ(Output[0], child->BaseGeom());
    }

    TEST_F(BoneAttachmentCollectionTest, ConnectedPhysicsAppendsAfterLeavesWithoutGroupExpansion)
    {
        auto* weapon = MakeGeom<ZItemWeapon>("weapon");
        auto* mesh = Leaf(weapon);
        Attach(weapon);
        auto* connected = MakeGeom<ZGROUP>("connected_group");
        connected->BaseGeom()->m_lControl = ZCHIDDEN;
        Leaf(connected);
        Bones->m_ConnectedPhysics.Push(connected->GetRef());
        ZStackArray<1024, ZRenderEntry::ZAttachedBaseGeom> collected;
        Entry->GetAttachedBaseGeoms(&collected);
        ASSERT_EQ(collected.Count(), 2u);
        EXPECT_EQ(collected.Get(0)->m_pBaseGeom, mesh->BaseGeom());
        EXPECT_EQ(collected.Get(1)->m_pBaseGeom, connected->BaseGeom());
        EXPECT_EQ(collected.Get(0)->m_pOwner, Entry);
        EXPECT_EQ(collected.Get(1)->m_pOwner, Entry);
    }

    TEST_F(BoneAttachmentCollectionTest, EmptyListRetainsNativeOwnerPrimitiveQueries)
    {
        EXPECT_EQ(Collect(), 0u);
        EXPECT_EQ(Prims->ConversionQueries, 1);
        EXPECT_EQ(Prims->LookupQueries, 1);
        EXPECT_EQ(Prims->ConversionPrim, Owner->Prim());
        EXPECT_EQ(Prims->LookupPrim, Owner->Prim());
    }
}
