#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZEngineGeomControl.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemState.h>
#include <Glacier/Runtime/ZGEOMCLASSINFO.h>
#include <Glacier/ZSTL/ZOffsetAlloc.h>
#include <Glacier/ZSTL/ZPoolAllocRefTab.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

#include <bit>
#include <limits>

namespace
{
    using namespace Glacier;

    class GeomClassInfoDerivationTest : public testing::Test
    {
    protected:
        // Unregistered metadata: reproduce the runtime 5/7 case without changing real IDs.
        uint32_t BaseId = 1, BaseMask = 3;
        uint32_t DerivedId = 5, DerivedMask = 7;
        uint32_t SiblingId = 9, SiblingMask = 15;
        ZGEOMCLASSINFO Base{"DuplicationTestBase", 0, nullptr, 0, 0, nullptr, nullptr, &BaseId, &BaseMask};
        ZGEOMCLASSINFO Derived{"DuplicationTestDerived", 0, "DuplicationTestBase", 0, 0,
            nullptr, nullptr, &DerivedId, &DerivedMask};
        ZGEOMCLASSINFO Sibling{"DuplicationTestSibling", 0, "DuplicationTestBase", 0, 0,
            nullptr, nullptr, &SiblingId, &SiblingMask};
    };

    struct GeometrySnapshot
    {
        explicit GeometrySnapshot(const ZGEOM& geom)
            : Mat(geom.BaseGeom()->m_mMat), Pos(geom.BaseGeom()->m_vPos),
              Cen(geom.BaseGeom()->m_vCen), Size(geom.BaseGeom()->m_vSize),
              Radius(geom.BaseGeom()->m_fRadius), Control(geom.BaseGeom()->m_lControl),
              Ref(geom.BaseGeom()->GetRef()), Parent(geom.BaseGeom()->ParentGroup()),
              Name(geom.BaseGeom()->Name()), Extra(geom.m_pExData),
              GeomControl(geom.m_lGeomControl), Status(geom.m_eStatus)
        {
        }

        ZMat3x3 Mat;
        ZVector3 Pos, Cen, Size;
        float Radius;
        uint32_t Control;
        ZREF Ref;
        ZGROUP* Parent;
        const char* Name;
        ExGeomData* Extra;
        uint16_t GeomControl;
        ZGEOM::EStatus Status;
    };

    void SeedGeometry(ZGEOM& geom, float value)
    {
        auto* base = geom.BaseGeom();
        // Primitive-free geometry keeps these tests independent of render resources.
        base->m_mMat.Reset();
        if (value > 0.0f)
        {
            base->m_mMat.data[0] = 0.0f;
            base->m_mMat.data[1] = 1.0f;
            base->m_mMat.data[3] = -1.0f;
            base->m_mMat.data[4] = 0.0f;
        }
        base->m_vPos = ZVector3(value, value + 2.0f, value + 4.0f);
        base->m_vCen = ZVector3(value + 1.0f, value + 3.0f, value + 5.0f);
        base->m_vSize = ZVector3(value + 20.0f, value + 21.0f, value + 22.0f);
        base->m_fRadius = value + 40.0f;
    }

    void ExpectCopiedGeometry(const ZGEOM& geom, const GeometrySnapshot& expected)
    {
        const auto* base = geom.BaseGeom();
        for (int i = 0; i < 9; ++i)
            EXPECT_FLOAT_EQ(base->m_mMat.data[i], expected.Mat.data[i]) << "matrix component " << i;
        for (int i = 0; i < 3; ++i)
        {
            EXPECT_FLOAT_EQ(base->m_vPos[i], expected.Pos[i]) << "position component " << i;
            EXPECT_FLOAT_EQ(base->m_vCen[i], expected.Cen[i]) << "center component " << i;
            EXPECT_FLOAT_EQ(base->m_vSize[i], expected.Size[i]) << "size component " << i;
        }
        EXPECT_FLOAT_EQ(base->m_fRadius, expected.Radius);
    }

    void ExpectUntouched(const ZGEOM& geom, const GeometrySnapshot& expected)
    {
        ExpectCopiedGeometry(geom, expected);
        EXPECT_EQ(geom.BaseGeom()->m_lControl, expected.Control);
        EXPECT_EQ(geom.BaseGeom()->GetRef(), expected.Ref);
        EXPECT_EQ(geom.BaseGeom()->ParentGroup(), expected.Parent);
        EXPECT_EQ(geom.BaseGeom()->Name(), expected.Name);
        EXPECT_EQ(geom.m_pExData, expected.Extra);
        EXPECT_EQ(geom.m_lGeomControl, expected.GeomControl);
        EXPECT_EQ(geom.m_eStatus, expected.Status);
    }

    void SeedWorldPositionHierarchy(ZGROUP& root, ZGROUP& parent, ZGEOM& child)
    {
        // Glacier stores the X/Y/Z basis rows at indices 6/3/0.
        root.BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, -1, 0, 0, 0, 1, 0);
        root.BaseGeom()->m_vPos = ZVector3(100, 200, 300);
        parent.BaseGeom()->m_mMat = ZMat3x3(0, -1, 0, 0, 0, 1, 1, 0, 0);
        parent.BaseGeom()->m_vPos = ZVector3(10, 20, 30);
        child.BaseGeom()->m_mMat = ZMat3x3(1, 0, 0, 0, 1, 0, 0, 0, -1);
        child.BaseGeom()->m_vPos = ZVector3(1, 2, 3);
    }

    class DuplicationGameData : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
    };

    class GeomDuplicationTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousGame = g_pGameData;
            PreviousChangeDetection = ZEngineGeomControl::GetInstance().GetChangeDetection();
            PreviousStatus = ZGEOM::m_PreferedStatus;
            EngineFixture::SetUp();
            ZEngineGeomControl::GetInstance().SetChangeDetection(false);
            ZGEOM::m_PreferedStatus = ZGEOM::STATUS_OK;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 2048, 16384);
            Game = ZUniMemory::New<DuplicationGameData>();
            g_pGameData = Game;
            auto* sourceBase = Buffer().AllocGeom("source group", ZGROUP::m_TypeId, nullptr);
            ASSERT_NE(sourceBase, nullptr);
            SourceGroup = static_cast<ZGROUP*>(sourceBase->GetGeom());
            auto* destinationBase = Buffer().AllocGeom("destination group", ZGROUP::m_TypeId, nullptr);
            ASSERT_NE(destinationBase, nullptr);
            DestinationGroup = static_cast<ZGROUP*>(destinationBase->GetGeom());
        }

        void TearDown() override
        {
            if (State)
            {
                State->DetachFromGeom();
                // State is heap-owned, not event-arena-owned: do not call State->Delete().
                const ZREF stateRef = State->GetRef();
                ZUniMemory::Delete(State);
                State = nullptr;
                EXPECT_EQ(ZEventBuffer::Instance().ConvEventRefToPtr(stateRef), nullptr);
            }
            if (Item)
            {
                Item->m_pStateRemove->Clear();
                Item->m_pStateReuse->Clear();
                Item->SetMain(0);
            }
            // Use the buffer as the ownership ledger for the remaining geometry.
            if (EngineData().m_pGeomBuffer)
            {
                auto* memory = Buffer().m_BaseGeomMemoryManager;
                // The fixture owns every allocation independently. Unlink the hierarchy
                // before destroying objects so group destructors cannot revisit children.
                for (auto it = memory->Begin(); it != memory->End(); ++it)
                {
                    auto* base = *it;
                    if (auto* parent = base->ParentGroup())
                        parent->DetachGeom(base, true);
                }
                while (memory->Count())
                {
                    auto* base = *memory->Begin();
                    if (auto* geom = base->GetGeom())
                        geom->Delete();
                    else
                        base->~ZBaseGeom();
                }
            }
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEngineGeomControl::GetInstance().SetChangeDetection(PreviousChangeDetection);
            ZGEOM::m_PreferedStatus = PreviousStatus;
        }

        ZGeomBuffer& Buffer() { return *EngineData().m_pGeomBuffer; }

        template <typename T>
        T* Create(ZGROUP* parent, const char* name)
        {
            return static_cast<T*>(parent->CreateGeom(name, T::m_TypeId, false));
        }

        void ExpectCopy(ZGEOM& source, ZGEOM& destination)
        {
            SeedGeometry(source, 11.0f);
            SeedGeometry(destination, -7.0f);
            const GeometrySnapshot original(source);
            const GeometrySnapshot oldDestination(destination);
            // PC 0x4E6580: this is the source; the argument is the destination.
            ASSERT_TRUE(source.DuplicateData(&destination));
            ExpectCopiedGeometry(destination, original);
            ExpectUntouched(source, original);
            EXPECT_EQ(destination.BaseGeom()->GetRef(), oldDestination.Ref);
            EXPECT_EQ(destination.BaseGeom()->ParentGroup(), oldDestination.Parent);
            EXPECT_EQ(destination.BaseGeom()->Name(), oldDestination.Name);
        }

        ZGROUP* SourceGroup = nullptr;
        ZGROUP* DestinationGroup = nullptr;
        ZItemState* State = nullptr;
        ZItem* Item = nullptr;

    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
        DuplicationGameData* Game = nullptr;
        bool PreviousChangeDetection = false;
        ZGEOM::EStatus PreviousStatus = ZGEOM::STATUS_New;
    };
}

TEST_F(GeomClassInfoDerivationTest, SameClassWithDifferentIdAndMaskIsCompatible)
{
    EXPECT_EQ(Derived.GetClassId(), 5u);
    EXPECT_EQ(Derived.GetMaskId(), 7u);
    EXPECT_TRUE(Derived.IsDerivedFrom(&Derived));
    const ZGEOMCLASSINFO sameClass(Derived);
    EXPECT_TRUE(Derived.IsDerivedFrom(&sameClass));
}

TEST_F(GeomClassInfoDerivationTest, DerivedClassMatchesBaseMask)
{
    EXPECT_TRUE(Derived.IsDerivedFrom(&Base));
    EXPECT_TRUE(Sibling.IsDerivedFrom(&Base));
}

TEST_F(GeomClassInfoDerivationTest, BaseIsNotDerivedFromChild)
{
    EXPECT_FALSE(Base.IsDerivedFrom(&Derived));
    EXPECT_FALSE(Base.IsDerivedFrom(&Sibling));
}

TEST_F(GeomClassInfoDerivationTest, SiblingsAreNotDerivedFromEachOther)
{
    EXPECT_FALSE(Derived.IsDerivedFrom(&Sibling));
    EXPECT_FALSE(Sibling.IsDerivedFrom(&Derived));
}

TEST_F(GeomClassInfoDerivationTest, NullIsNotCompatible)
{
    EXPECT_FALSE(Base.IsDerivedFrom(nullptr));
    EXPECT_FALSE(Derived.IsDerivedFrom(nullptr));
}

TEST_F(GeomDuplicationTest, GetWorldPositionOverwritesFiniteOutputAtIdentityRoot)
{
    ASSERT_EQ(SourceGroup->BaseGeom()->Parent(), nullptr);
    SourceGroup->BaseGeom()->m_mMat.Reset();
    SourceGroup->BaseGeom()->m_vPos.Reset();
    const GeometrySnapshot original(*SourceGroup);

    ZVector3 position(17.0f, -29.0f, 43.0f);
    SourceGroup->GetWorldPosition(position);
    EXPECT_EQ(position, ZVector3(0.0f, 0.0f, 0.0f));
    ExpectUntouched(*SourceGroup, original);
}

TEST_F(GeomDuplicationTest, GetWorldPositionOverwritesDebugPoisonAtRotatedRoot)
{
    ASSERT_EQ(SourceGroup->BaseGeom()->Parent(), nullptr);
    auto* base = SourceGroup->BaseGeom();
    base->m_mMat.Reset();
    // Live Characters!Rat#01!Rat basis; use explicit poison, never uninitialized memory.
    base->m_mMat.data[0] = 0.5447149873f;
    base->m_mMat.data[2] = -0.8386210203f;
    base->m_mMat.data[6] = -0.8386210203f;
    base->m_mMat.data[8] = -0.5447149873f;
    base->m_vPos = ZVector3(-120.0f, 35.0f, 640.0f);
    const GeometrySnapshot original(*SourceGroup);
    const float poison = std::bit_cast<float>(uint32_t{0xCCCCCCCCu});
    ASSERT_FLOAT_EQ(poison, -107374176.0f);

    ZVector3 position(poison, poison, poison);
    SourceGroup->GetWorldPosition(position);
    EXPECT_EQ(position, ZVector3(-120.0f, 35.0f, 640.0f));
    ExpectUntouched(*SourceGroup, original);
}

TEST_F(GeomDuplicationTest, GetWorldPositionOverwritesNanAndInfinities)
{
    SeedGeometry(*SourceGroup, 11.0f);
    const GeometrySnapshot original(*SourceGroup);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    const ZVector3 dirtyOutputs[] = {{nan, inf, -inf}, {inf, -inf, nan}, {-inf, nan, inf}};

    for (int i = 0; i < 3; ++i)
    {
        SCOPED_TRACE(i);
        ZVector3 position = dirtyOutputs[i];
        SourceGroup->GetWorldPosition(position);
        EXPECT_EQ(position, ZVector3(11.0f, 13.0f, 15.0f));
        ExpectUntouched(*SourceGroup, original);
    }
}

TEST_F(GeomDuplicationTest, GetWorldPositionIsOutputIndependentThroughNestedTransforms)
{
    auto* parent = Create<ZGROUP>(SourceGroup, "rotated parent");
    ASSERT_NE(parent, nullptr);
    auto* child = Create<ZGROUP>(parent, "nested group");
    ASSERT_NE(child, nullptr);
    SeedWorldPositionHierarchy(*SourceGroup, *parent, *child);
    const GeometrySnapshot rootBefore(*SourceGroup);
    const GeometrySnapshot parentBefore(*parent);
    const GeometrySnapshot childBefore(*child);
    const float poison = std::bit_cast<float>(uint32_t{0xCCCCCCCCu});
    const ZVector3 dirtyOutputs[] = {
        {7.0f, -11.0f, 19.0f}, {poison, poison, poison},
        {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
            -std::numeric_limits<float>::infinity()}};

    for (int i = 0; i < 3; ++i)
    {
        SCOPED_TRACE(i);
        ZVector3 position = dirtyOutputs[i];
        child->GetWorldPosition(position);
        // Rz90(Rx90((1, 2, 3)) + (10, 20, 30)) + (100, 200, 300).
        EXPECT_EQ(position, ZVector3(83.0f, 211.0f, 332.0f));
        child->GetWorldPosition(position);
        EXPECT_EQ(position, ZVector3(83.0f, 211.0f, 332.0f));
        ExpectUntouched(*SourceGroup, rootBefore);
        ExpectUntouched(*parent, parentBefore);
        ExpectUntouched(*child, childBefore);
    }
}

TEST_F(GeomDuplicationTest, GetRootPointStillTransformsSuppliedNonzeroLocalPoint)
{
    auto* parent = Create<ZGROUP>(SourceGroup, "rotated parent");
    ASSERT_NE(parent, nullptr);
    auto* child = Create<ZSTDOBJ>(parent, "nested object");
    ASSERT_NE(child, nullptr);
    SeedWorldPositionHierarchy(*SourceGroup, *parent, *child);
    const GeometrySnapshot rootBefore(*SourceGroup);
    const GeometrySnapshot parentBefore(*parent);
    const GeometrySnapshot childBefore(*child);

    ZVector3 point(2.0f, 3.0f, 5.0f);
    child->GetRootPoint(point);
    // Rz90(Rx90(Ry90((2, 3, 5)) + (1, 2, 3)) + (10, 20, 30)) + root.
    EXPECT_EQ(point, ZVector3(81.0f, 216.0f, 335.0f));
    ZVector3 basePoint(2.0f, 3.0f, 5.0f);
    child->BaseGeom()->GetRootPoint(basePoint);
    EXPECT_EQ(basePoint, ZVector3(81.0f, 216.0f, 335.0f));
    ExpectUntouched(*SourceGroup, rootBefore);
    ExpectUntouched(*parent, parentBefore);
    ExpectUntouched(*child, childBefore);
}

TEST_F(GeomDuplicationTest, RealStdObjClassInfoAcceptsSameClass)
{
    auto* source = Create<ZSTDOBJ>(SourceGroup, "source");
    ASSERT_NE(source, nullptr);
    const auto* info = source->GetOldClassInfo();
    ASSERT_NE(info, nullptr);
    EXPECT_EQ(info, ZSTDOBJ::m_OldClassInfo);
    EXPECT_EQ(info->GetClassId(), ZSTDOBJ::m_Id);
    EXPECT_EQ(info->GetMaskId(), ZSTDOBJ::m_Mask);
    // IDs are assigned by the real factory; do not impose a registration-order-dependent value.
    ASSERT_NE(info->GetClassId(), info->GetMaskId());
    EXPECT_TRUE(info->IsDerivedFrom(info));
}

TEST_F(GeomDuplicationTest, DuplicateDataCopiesSameClassSourceIntoArgument)
{
    auto* source = Create<ZSTDOBJ>(SourceGroup, "source");
    auto* destination = Create<ZSTDOBJ>(DestinationGroup, "destination");
    ASSERT_NE(source, nullptr);
    ASSERT_NE(destination, nullptr);
    ExpectCopy(*source, *destination);
}

TEST_F(GeomDuplicationTest, DuplicateDataAcceptsDerivedSourceAndBaseDestination)
{
    auto* source = Create<ZSNDOBJ>(SourceGroup, "derived source");
    auto* destination = Create<ZSTDOBJ>(DestinationGroup, "base destination");
    ASSERT_NE(source, nullptr);
    ASSERT_NE(destination, nullptr);
    ExpectCopy(*source, *destination);
}

TEST_F(GeomDuplicationTest, DuplicateDataAcceptsBaseSourceAndDerivedDestination)
{
    auto* source = Create<ZSTDOBJ>(SourceGroup, "base source");
    auto* destination = Create<ZSNDOBJ>(DestinationGroup, "derived destination");
    ASSERT_NE(source, nullptr);
    ASSERT_NE(destination, nullptr);
    ExpectCopy(*source, *destination);
}

TEST_F(GeomDuplicationTest, DuplicateDataRejectsSiblingsWithoutChangingEitherObject)
{
    auto* source = Create<ZSTDOBJ>(SourceGroup, "source");
    ASSERT_NE(source, nullptr);
    SeedGeometry(*source, 11.0f);
    SeedGeometry(*DestinationGroup, -7.0f);
    const GeometrySnapshot original(*source);
    const GeometrySnapshot oldDestination(*DestinationGroup);
    EXPECT_FALSE(source->DuplicateData(DestinationGroup));
    EXPECT_FALSE(DestinationGroup->DuplicateData(source));
    ExpectUntouched(*source, original);
    ExpectUntouched(*DestinationGroup, oldDestination);
}

TEST_F(GeomDuplicationTest, DuplicateCreatesDistinctSameClassChildAndPreservesSource)
{
    auto* source = Create<ZSTDOBJ>(SourceGroup, "source");
    ASSERT_NE(source, nullptr);
    SeedGeometry(*source, 11.0f);
    const GeometrySnapshot original(*source);
    // PC 0x4E6600 calls source->DuplicateData(copy), not the reverse.
    auto* copy = source->Duplicate(DestinationGroup, nullptr, true);
    ASSERT_NE(copy, nullptr);
    EXPECT_NE(copy, source);
    EXPECT_NE(copy->BaseGeom(), source->BaseGeom());
    EXPECT_NE(copy->GetRef(), source->GetRef());
    EXPECT_EQ(copy->GetOldClassInfo(), source->GetOldClassInfo());
    EXPECT_EQ(copy->BaseGeom()->ParentGroup(), DestinationGroup);
    EXPECT_STREQ(copy->Name(), "source");
    EXPECT_EQ(DestinationGroup->FindGeom("source", nullptr), copy);
    ExpectCopiedGeometry(*copy, original);
    ExpectUntouched(*source, original);
}

TEST_F(GeomDuplicationTest, DuplicateUsesRequestedNameWithoutRenamingSource)
{
    auto* source = Create<ZSTDOBJ>(SourceGroup, "source");
    ASSERT_NE(source, nullptr);
    SeedGeometry(*source, 11.0f);
    const GeometrySnapshot original(*source);
    auto* copy = source->Duplicate(DestinationGroup, "renamed copy", false);
    ASSERT_NE(copy, nullptr);
    EXPECT_STREQ(copy->Name(), "renamed copy");
    EXPECT_EQ(copy->BaseGeom()->ParentGroup(), DestinationGroup);
    ExpectCopiedGeometry(*copy, original);
    ExpectUntouched(*source, original);
}

TEST_F(GeomDuplicationTest, ItemStateCreatesRealStdObjGeometryUnderItem)
{
    auto* source = Create<ZSTDOBJ>(SourceGroup, "state geometry");
    Item = Create<ZItem>(DestinationGroup, "item");
    auto* item = Item;
    ASSERT_NE(source, nullptr);
    ASSERT_NE(item, nullptr);
    SeedGeometry(*source, 11.0f);
    const GeometrySnapshot original(*source);

    // Fail cleanly on the old bug instead of reaching SetItemGeometry's null dereference.
    auto* probe = source->Duplicate(DestinationGroup, "duplication precondition", true);
    ASSERT_NE(probe, nullptr) << "ZItemState requires same-class ZSTDOBJ duplication to succeed";

    State = ZUniMemory::New<ZItemState>();
    State->InitBaseConRout(&ZItemState::ZItemState_Producer.m_Data);
    State->m_bIsMain = true;
    State->m_lDestination = ID_ITEM;
    State->m_fActivateDelay = 0.0f;
    State->m_fDeactivateTime = 0.0f;
    State->m_bReuseStateGeom = true;
    State->m_bAutoRemove = true;
    State->m_rUseGeom = 0;
    State->m_bOnlyVisible = false;
    // Match the crash: a zero use-geom ref falls back to the event's own host.
    // Bind the heap-owned event directly; the fixture retains its ownership.
    State->AttachToGeom(source);
    State->SetItemGeometry(nullptr, item);

    auto* geometry = item->GetMain();
    ASSERT_NE(geometry, nullptr);
    EXPECT_NE(geometry, source);
    EXPECT_EQ(geometry->GetOldClassInfo(), source->GetOldClassInfo());
    EXPECT_EQ(geometry->BaseGeom()->ParentGroup(), item);
    EXPECT_STREQ(geometry->Name(), "state geometry");
    EXPECT_EQ(item->FindGeom("state geometry", nullptr), geometry);
    EXPECT_TRUE(geometry->BaseGeom()->Active());
    EXPECT_TRUE(geometry->IsInitialized());
    EXPECT_TRUE(item->m_pStateRemove->Exists(geometry->GetRef()));
    EXPECT_TRUE(item->m_pStateReuse->Exists(geometry->GetRef()));
    ExpectCopiedGeometry(*geometry, original);
    ExpectUntouched(*source, original);
}
