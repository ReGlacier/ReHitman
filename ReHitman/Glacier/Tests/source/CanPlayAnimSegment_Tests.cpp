#include <Tests/EngineFixture.h>
#include <SI/SI_ZLink.h>

#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Physics/ZCollisionWintel.h>

#include <cstddef>
#include <cstring>

namespace
{
    using namespace Glacier;

    // Supply gathered triangles, not query results: both segment and clearance
    // intersection tests execute the production ZCollisionBox implementation.
    class SegmentCollision final : public ZCollisionWintel
    {
    public:
        SegmentCollision() : ZCollisionWintel(false) {}

        ZCollisionBox* LockCollisionBox(char* buffer, uint32_t size) override
        {
            ++Locks;
            EXPECT_EQ(size, 98304u);
            return ZCollisionWintel::LockCollisionBox(buffer, size);
        }

        void UnlockCollisionBox(ZCollisionBox* box) override
        {
            ++Unlocks;
            ZCollisionWintel::UnlockCollisionBox(box);
        }

        bool GetStripsInsideBox(uint32_t* count, char* buffer, uint32_t size,
            const float* matrix, const float* position, const float* dimensions,
            uint32_t mask, bool checkStatic, bool checkDynamic, bool ignoreActors,
            eGlobalTreeType tree) override
        {
            ++Gathers;
            GatherPosition = ZVector3(position);
            GatherDimensions = ZVector3(dimensions);
            EXPECT_EQ(mask, 0x20u);
            EXPECT_TRUE(checkStatic);
            EXPECT_TRUE(checkDynamic);
            EXPECT_FALSE(ignoreActors);
            EXPECT_EQ(tree, GT_StdObjs);
            constexpr uint32_t stride = sizeof(ZRawStrip) + 9 * sizeof(float);
            EXPECT_LE(TriangleCount * stride, size);
            *count = TriangleCount;
            for (uint32_t i = 0; i < TriangleCount; ++i)
            {
                ZRawStrip header {};
                header.m_lLength = 0x80000001u;
                std::memcpy(buffer, &header, sizeof(header));
                float vertices[3][3];
                for (uint32_t j = 0; j < 3; ++j)
                {
                    vsub(vertices[j], Triangles[i][j], position);
                    vmtmul(vertices[j], matrix);
                }
                std::memcpy(buffer + sizeof(header), vertices, sizeof(vertices));
                buffer += stride;
            }
            return TriangleCount != 0;
        }

        void AddTriangle(const ZVector3& a, const ZVector3& b, const ZVector3& c)
        {
            ASSERT_LT(TriangleCount, 8u);
            Triangles[TriangleCount][0] = a;
            Triangles[TriangleCount][1] = b;
            Triangles[TriangleCount++][2] = c;
        }

        void AddFloor(float y, float endZ = 1000.0f, float startZ = -1000.0f)
        {
            AddTriangle({-1000.0f, y, startZ}, {1000.0f, y, startZ}, {-1000.0f, y, endZ});
            AddTriangle({1000.0f, y, endZ}, {-1000.0f, y, endZ}, {1000.0f, y, startZ});
        }

        void AddWall(float z, float bottom, float top)
        {
            // Front face points toward +Z, the native one-sided query direction.
            AddTriangle({-1000.0f, bottom, z}, {1000.0f, bottom, z}, {-1000.0f, top, z});
            AddTriangle({1000.0f, top, z}, {-1000.0f, top, z}, {1000.0f, bottom, z});
        }

        ZVector3 Triangles[8][3] {};
        uint32_t TriangleCount = 0;
        uint32_t Locks = 0, Unlocks = 0, Gathers = 0;
        ZVector3 GatherPosition {0.0f};
        ZVector3 GatherDimensions {0.0f};
    };

    class CanPlayAnimSegmentTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousDust = ZIKLNKOBJ::ContactDepris;
            PreviousCollision = ZCollisionBase::s_pCollisionBase;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 4, 32768, 4096, 8192);
            Materials.Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterials, Definitions);
            Materials.Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterials, Properties);
            Materials.Root.m_EnumDefinition.Offset = offsetof(EmptyMaterials, Enums);
            Materials.Root.m_StringDB.Offset = offsetof(EmptyMaterials, Strings);
            Materials.Root.m_MaterialData.Offset = offsetof(EmptyMaterials, Data);
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&Materials));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            Object = ZUniMemory::New<ZIKLNKOBJ>("animation segment test", base);
            Object->CreateActionDispatcher();
            ZCollisionBase::s_pCollisionBase = &Collision;
            EngineData().m_AnimationManager = &Manager;
            Header.m_Frames = 11;
            Header.m_GroundOffset = -1;
            Header.m_CycleDist[2] = 100.0f;
            RootMatrix.Reset();
        }

        void TearDown() override
        {
            EngineData().m_AnimationManager = nullptr; // Manager borrows fixture data.
            Manager.m_Headers = nullptr;
            Manager.m_Animcount = 0;
            if (Object)
                Object->m_AnimVariations = {};
            if (Object)
            {
                auto* base = Object->BaseGeom();
                base->m_lControl = 0x80000000u;
                ZUniMemory::Delete(Object);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZCollisionBase::s_pCollisionBase = PreviousCollision;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousDust;
        }

        bool CanPlay(bool mirror = false, float height = 50.0f, float depth = -130.0f)
        {
            return Object->CanPlayAnimSegment(&Header, 0.0f, 10.0f,
                RootMatrix, RootPosition, mirror, height, depth);
        }

        void SeedScriptAnimation()
        {
            ScriptVariation.Pair.iFlags = 0;
            ScriptVariation.Pair.iOffset = 0;
            Object->m_AnimVariations.m_pBuffer = reinterpret_cast<const char*>(&ScriptVariation);
            Object->m_AnimVariations.m_AnimList = ScriptVariation.List;
            Object->m_iAnimVariationFlags = 0;
            Manager.m_Headers = &Header;
            Manager.m_Animcount = 1;
        }

        struct ScriptVariationData
        {
            int32_t List[2] {1, 8};
            SFlagOffsetPair Pair;
        } ScriptVariation;

        void SetGroundMotion(const ZVector3& motion)
        {
            Header.m_Mask = Animation::Header::ZHM_UNCOMPRESSED;
            Header.m_StateOffset = 0;
            Header.m_QuatOffset = static_cast<int32_t>(offsetof(GroundData, Frames));
            for (auto& frame : Ground.Frames)
            {
                frame.m_Quat = {0.0f, 0.0f, 0.0f, 1.0f};
                frame.m_Pos = motion;
            }
            Manager.m_Data = reinterpret_cast<uint8_t*>(&Ground);
        }

        struct EmptyMaterials
        {
            BS_Runtime::SRoot Root {};
            BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Definitions {};
            BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties {};
            BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums {};
            BS_Runtime::ZStringDB Strings {};
            BS_Runtime::ZStream Data {};
        } Materials;
        struct GroundData
        {
            uint32_t Count = 1;
            uint32_t State = 56;
            Animation::ZAngelBone Frames[11] {};
        } Ground;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        // Manager construction/destruction changes the global animation instance.
        struct SavedAnimationInstance
        {
            Animation::Manager* Previous = Animation::instance;
            ~SavedAnimationInstance() { Animation::instance = Previous; }
        } SavedInstance;
        Animation::Manager Manager;
        SegmentCollision Collision;
        ZIKLNKOBJ* Object = nullptr;
        Animation::Header Header {};
        ZMat3x3 RootMatrix;
        ZVector3 RootPosition {0.0f};
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousDust {};
        ZCollisionBase* PreviousCollision = nullptr;
    };

    TEST_F(CanPlayAnimSegmentTest, ScriptMissingAnimationQueriesReturnFalseWithoutGeometry)
    {
        const auto missing = static_cast<anim>(-1);
        bool canPlay = true;
        EXPECT_NO_THROW(canPlay = Zlink__Canplayanim(Object->GetRef(), missing, 1));
        EXPECT_FALSE(canPlay);
        EXPECT_NO_THROW(canPlay = Zlink__Canplayanimsegment(Object->GetRef(), missing,
            0.0f, 10.0f, 0.0f, 0.0f));
        EXPECT_FALSE(canPlay);
        EXPECT_FALSE(Zlink__Canplayanim(0, missing, 1));
        EXPECT_FALSE(Zlink__Canplayanimsegment(0, missing, 0.0f, 10.0f, 0.0f, 0.0f));
        EXPECT_EQ(Collision.Locks, 0u);
    }

    TEST_F(CanPlayAnimSegmentTest, ScriptPlaybackRejectsSentinelBeforeChangingDestination)
    {
        const auto missing = static_cast<anim>(-1);
        EXPECT_EQ(Zlink__Playanimsegment(Object->GetRef(), missing, 1, 0.0f, 10.0f, 1.0f), 0);
        v3 position {1.0f, 2.0f, 3.0f};
        v3 direction {4.0f, 5.0f, 6.0f};
        EXPECT_EQ(Zlink__Playaniminterpolated(Object->GetRef(), missing, position, direction,
            -1.0f, 0.0f, 10.0f, 1.0f, 1), 0);
        EXPECT_EQ(position, v3(1.0f, 2.0f, 3.0f));
        EXPECT_EQ(direction, v3(4.0f, 5.0f, 6.0f));
        EXPECT_EQ(Zlink__Getnumberofframes(Object->GetRef(), missing), -1);
        EXPECT_EQ(Collision.Locks, 0u);
    }

    TEST_F(CanPlayAnimSegmentTest, ScriptPlaybackAdvancesRealSlotsAndCompletesAfterEndpointFrame)
    {
        // PC SI 0x59FEB0 -> 0x516900 -> 0x519610 -> update 0x519180.
        SeedScriptAnimation();
        Header.m_OldControl = 0x10; // No root-motion dependency for this timing test.
        const int sequence = Zlink__Playanimsegment(Object->GetRef(), 0, 0, 2.0f, 4.0f, 0.5f);
        ASSERT_NE(sequence, 0);
        auto* active = Object->IsAnimationRunning(sequence);
        ASSERT_EQ(active, &Object->m_Model->m_ActiveAnims[0]);
        EXPECT_EQ(active->header, &Header);
        EXPECT_FLOAT_EQ(active->deltaframe, 12.5f);
        EXPECT_TRUE(Zlink__Checkanimrunning(Object->GetRef(), sequence));
        Object->UpdateAnimationsAndGroundLink(0.1f);
        EXPECT_FLOAT_EQ(active->frame, 3.25f);
        Object->UpdateAnimationsAndGroundLink(0.1f);
        EXPECT_FLOAT_EQ(active->frame, 4.0f);
        EXPECT_TRUE(Zlink__Checkanimrunning(Object->GetRef(), sequence));
        Object->UpdateAnimationsAndGroundLink(0.1f);
        EXPECT_EQ(active->mode & 7, 0);
        EXPECT_FALSE(Zlink__Checkanimrunning(Object->GetRef(), sequence));
        EXPECT_EQ(Collision.Locks, 0u);
    }

    TEST_F(CanPlayAnimSegmentTest, AnimationUpdateUsesSystemInterfaceGroundManager)
    {
        // PC 0x519180 captures this manager, independently of Animation::instance.
        SetGroundMotion({17.0f, 3.0f, -9.0f});
        Header.m_Mask |= 0x40;
        auto& active = Object->m_Model->m_ActiveAnims[0];
        active.header = &Header;
        active.mode = 0x8403;
        active.frame = 2.0f;
        active.endFrame = 10.0f;
        active.deltaframe = 1.0f;
        struct RestoreInstance
        {
            Animation::Manager* Previous = Animation::instance;
            ~RestoreInstance() { Animation::instance = Previous; }
        } restore;
        Animation::instance = nullptr;
        EXPECT_TRUE(Object->UpdateAnimationsAndGroundLink(1.0f));
        EXPECT_EQ(Object->m_Ground._Pos, ZVector3(17.0f, 3.0f, -9.0f));
    }

    TEST_F(CanPlayAnimSegmentTest, ScriptInterpolatedPlaybackPreservesNativeFloatArgumentOrder)
    {
        // 0x5A0050: destination frame, from, to, speed; not two blend durations.
        SeedScriptAnimation();
        Header.m_OldControl = 0x10;
        const v3 position{11.0f, 22.0f, 33.0f};
        const v3 direction{0.0f, 0.0f, -1.0f};
        const int sequence = Zlink__Playaniminterpolated(Object->GetRef(), 0, position, direction,
            7.0f, 2.0f, 8.0f, 0.25f, 4);
        ASSERT_NE(sequence, 0);
        auto* active = Object->IsAnimationRunning(sequence);
        ASSERT_NE(active, nullptr);
        EXPECT_FLOAT_EQ(active->startFrame, 2.0f);
        EXPECT_FLOAT_EQ(active->endFrame, 8.0f);
        EXPECT_FLOAT_EQ(active->deltaframe, 6.25f);
        EXPECT_EQ(active->mode & 7, 1);
        EXPECT_EQ(position, v3(11.0f, 22.0f, 33.0f));
        EXPECT_EQ(direction, v3(0.0f, 0.0f, -1.0f));
    }

    TEST_F(CanPlayAnimSegmentTest, ScriptValidAnimationQueriesReachActualGroundChecks)
    {
        SeedScriptAnimation();
        Collision.AddFloor(0.0f);
        EXPECT_TRUE(Zlink__Canplayanim(Object->GetRef(), 0, 1));
        EXPECT_TRUE(Zlink__Canplayanimsegment(Object->GetRef(), 0, 0.0f, 10.0f, 999.0f, -999.0f));
        EXPECT_EQ(Collision.Locks, 2u);
        EXPECT_EQ(Collision.Unlocks, 2u);
        EXPECT_EQ(Zlink__Getnumberofframes(Object->GetRef(), 0), 10);
    }

    TEST_F(CanPlayAnimSegmentTest, ScriptMirrorUsesSignOfLowSixteenBits)
    {
        SeedScriptAnimation();
        Header.m_CycleDist[0] = 100.0f;
        Header.m_CycleDist[2] = 0.0f;
        const int modes[] {1, 0x8000, 0x10000, -1};
        const float centers[] {65.0f, -65.0f, 65.0f, -65.0f};
        for (int i = 0; i < 4; ++i)
        {
            EXPECT_FALSE(Zlink__Canplayanim(Object->GetRef(), 0, modes[i]));
            EXPECT_FLOAT_EQ(Collision.GatherPosition.x, centers[i]);
        }
    }

    TEST_F(CanPlayAnimSegmentTest, LockedBoxRejectsBeforeReadingAnimation)
    {
        auto* box = &Collision.m_CollisionBox;
        box->Lock();
        EXPECT_FALSE(Object->CanPlayAnimSegment(nullptr, 0.0f, 0.0f,
            RootMatrix, RootPosition, false, 50.0f, -130.0f));
        EXPECT_EQ(Collision.Gathers, 0u);
        EXPECT_EQ(Collision.Locks, 0u);
        EXPECT_EQ(Collision.Unlocks, 0u);
        box->Unlock();
    }

    TEST_F(CanPlayAnimSegmentTest, StationaryAndVerticalMotionSkipGeometry)
    {
        Header.m_CycleDist[2] = 0.0f;
        Header.m_CycleDist[1] = 500.0f;
        EXPECT_TRUE(CanPlay());
        EXPECT_EQ(Collision.Locks, 0u);
        EXPECT_EQ(Collision.Gathers, 0u);
    }

    TEST_F(CanPlayAnimSegmentTest, MissingGroundRejectsAndUnlocks)
    {
        EXPECT_FALSE(CanPlay());
        EXPECT_EQ(Collision.Locks, 1u);
        EXPECT_EQ(Collision.Unlocks, 1u);
        EXPECT_FALSE(Collision.IsCollisionBoxLocked());
        EXPECT_EQ(Collision.GatherPosition, ZVector3(0.0f, 90.0f, 65.0f));
        EXPECT_EQ(Collision.GatherDimensions, ZVector3(30.0f, 240.0f, 65.0f));
    }

    TEST_F(CanPlayAnimSegmentTest, ClearTranslatedFloorRemainsPlayable)
    {
        RootPosition = ZVector3(70.0f, -532.0f, -100.0f);
        Collision.AddFloor(RootPosition.y);
        EXPECT_TRUE(CanPlay());
        EXPECT_EQ(Collision.Unlocks, 1u);
        EXPECT_FALSE(Collision.IsCollisionBoxLocked());
    }

    TEST_F(CanPlayAnimSegmentTest, NativeIgnoresBothTrailingFloatArguments)
    {
        Collision.AddFloor(0.0f);
        EXPECT_TRUE(CanPlay(false, 1.0f, -1.0f));
        const auto position = Collision.GatherPosition;
        const auto dimensions = Collision.GatherDimensions;
        EXPECT_TRUE(CanPlay(false, 999.0f, -999.0f));
        EXPECT_EQ(Collision.GatherPosition, position);
        EXPECT_EQ(Collision.GatherDimensions, dimensions);
        EXPECT_EQ(Collision.Unlocks, 2u);
    }

    TEST_F(CanPlayAnimSegmentTest, GroundMustExtendThroughThirtyUnitMargin)
    {
        Collision.AddFloor(0.0f, 110.0f);
        EXPECT_FALSE(CanPlay());
        EXPECT_EQ(Collision.Unlocks, 1u);
    }

    TEST_F(CanPlayAnimSegmentTest, LowWallBlocksFinalStraightSegment)
    {
        Collision.AddFloor(0.0f);
        Collision.AddWall(65.0f, 0.0f, 40.0f);
        EXPECT_FALSE(CanPlay());
        EXPECT_EQ(Collision.Unlocks, 1u);
    }

    TEST_F(CanPlayAnimSegmentTest, UpperObstacleBlocksClearanceVolume)
    {
        Collision.AddFloor(0.0f);
        Collision.AddWall(65.0f, 100.0f, 180.0f);
        EXPECT_FALSE(CanPlay());
        EXPECT_EQ(Collision.Unlocks, 1u);
    }

    TEST_F(CanPlayAnimSegmentTest, MirrorChangesLateralCycleDirection)
    {
        Header.m_CycleDist[0] = 100.0f;
        Header.m_CycleDist[2] = 0.0f;
        EXPECT_FALSE(CanPlay(false)); // No floor, but gathering still records direction.
        EXPECT_FLOAT_EQ(Collision.GatherPosition.x, 65.0f);
        EXPECT_FALSE(CanPlay(true));
        EXPECT_FLOAT_EQ(Collision.GatherPosition.x, -65.0f);
    }

    TEST_F(CanPlayAnimSegmentTest, LongerGroundSampleOverridesCycleAndMirrors)
    {
        SetGroundMotion(ZVector3(200.0f, 0.0f, 0.0f));
        EXPECT_FALSE(CanPlay());
        EXPECT_FLOAT_EQ(Collision.GatherPosition.x, 115.0f);
        EXPECT_FLOAT_EQ(Collision.GatherPosition.z, 0.0f);
        EXPECT_FALSE(CanPlay(true));
        EXPECT_FLOAT_EQ(Collision.GatherPosition.x, -115.0f);
    }

    TEST_F(CanPlayAnimSegmentTest, ShorterGroundSampleDoesNotReplaceCycle)
    {
        SetGroundMotion(ZVector3(10.0f, 0.0f, 0.0f));
        EXPECT_FALSE(CanPlay());
        EXPECT_FLOAT_EQ(Collision.GatherPosition.x, 0.0f);
        EXPECT_FLOAT_EQ(Collision.GatherPosition.z, 65.0f);
    }

    TEST_F(CanPlayAnimSegmentTest, RisingFloorRunsHeightDeltaChordChecks)
    {
        Collision.AddTriangle({-1000.0f, -300.0f, -1000.0f},
            {1000.0f, -300.0f, -1000.0f}, {-1000.0f, 300.0f, 1000.0f});
        Collision.AddTriangle({1000.0f, 300.0f, 1000.0f},
            {-1000.0f, 300.0f, 1000.0f}, {1000.0f, -300.0f, -1000.0f});
        EXPECT_TRUE(CanPlay());
        EXPECT_EQ(Collision.Unlocks, 1u);
    }

    TEST_F(CanPlayAnimSegmentTest, SmallDownwardStepRemainsPlayable)
    {
        Collision.AddFloor(0.0f, 60.0f);
        Collision.AddFloor(-24.0f, 1000.0f, 60.0f);
        EXPECT_TRUE(CanPlay());
        EXPECT_EQ(Collision.Unlocks, 1u);
    }

    TEST_F(CanPlayAnimSegmentTest, TwentyFiveUnitDropMissesStrictProbeEndpoint)
    {
        Collision.AddFloor(0.0f, 60.0f);
        Collision.AddFloor(-25.0f, 1000.0f, 60.0f);
        EXPECT_FALSE(CanPlay());
        EXPECT_EQ(Collision.Unlocks, 1u);
    }

    TEST_F(CanPlayAnimSegmentTest, GroundSampleUsesHalfDurationNotAbsoluteMidpoint)
    {
        SetGroundMotion(ZVector3(0.0f));
        for (uint32_t i = 0; i < 11; ++i)
            Ground.Frames[i].m_Pos.x = static_cast<float>(40u * i);
        EXPECT_FALSE(Object->CanPlayAnimSegment(&Header, 2.0f, 8.0f,
            RootMatrix, RootPosition, false, 50.0f, -130.0f));
        // Frame (8-2)/2 = 3 gives 120 units, extended to 150.
        EXPECT_FLOAT_EQ(Collision.GatherPosition.x, 75.0f);
        EXPECT_FLOAT_EQ(Collision.GatherPosition.z, 0.0f);
    }

    TEST_F(CanPlayAnimSegmentTest, RootBasisRotatesMovementBeforeFlattening)
    {
        // Native storage is forward, up, right; face the forward axis along +X.
        RootMatrix.data[0] = 1.0f;
        RootMatrix.data[2] = 0.0f;
        RootMatrix.data[6] = 0.0f;
        RootMatrix.data[8] = -1.0f;
        EXPECT_FALSE(CanPlay());
        EXPECT_FLOAT_EQ(Collision.GatherPosition.x, 65.0f);
        EXPECT_FLOAT_EQ(Collision.GatherPosition.z, 0.0f);
    }

    TEST_F(CanPlayAnimSegmentTest, SegmentHitPositionMustBeInRootSpace)
    {
        // PC 0x4BF520 reconstructs from rootFrom + rootDirection * fPercent.
        // This guards the dependency used to update current.y in 0x50D330.
        ZMat3x3 matrix;
        matrix.Reset();
        const ZVector3 center(70.0f, -442.0f, -35.0f);
        const ZVector3 size(30.0f, 240.0f, 65.0f);
        char buffer[98304];
        auto* box = Collision.LockCollisionBox(buffer, sizeof(buffer));
        box->SetBox(matrix, center, size);
        Collision.AddFloor(-532.0f);
        box->GetStrips(0x20u);
        SExtendedImpactInfo impact;
        const ZVector3 from(70.0f, -507.0f, -100.0f);
        EXPECT_TRUE(box->CalcLineCollision(&impact, from, ZVector3(0.0f, -50.0f, 0.0f), false));
        EXPECT_FLOAT_EQ(impact.fPercent, 0.5f);
        EXPECT_EQ(impact.vPosition, ZVector3(70.0f, -532.0f, -100.0f));
        Collision.UnlockCollisionBox(box);
    }
}
