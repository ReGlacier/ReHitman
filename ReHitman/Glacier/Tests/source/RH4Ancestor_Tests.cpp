#include <Tests/EngineFixture.h>

#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>
#include <Glacier/ZUniMemory.h>

#include <cstddef>
#include <cstring>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    template <typename T>
    class SavedAncestorValue
    {
    public:
        explicit SavedAncestorValue(T& value) : Value(value), Previous(value) {}
        ~SavedAncestorValue() { Value = Previous; }
    private:
        T& Value;
        T Previous;
    };

    struct AncestorMaterialStream
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};

        AncestorMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = offsetof(AncestorMaterialStream, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(AncestorMaterialStream, Properties);
            Root.m_EnumDefinition.Offset = offsetof(AncestorMaterialStream, Enums);
            Root.m_StringDB.Offset = offsetof(AncestorMaterialStream, Strings);
            Root.m_MaterialData.Offset = offsetof(AncestorMaterialStream, Data);
        }
    };

    class AncestorGameData final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
        void AddItemOnGround(ZItem*) override {}
        void RemoveItemOnGround(ZItem*) override {}
    };

    class AncestorAnimationProbe final : public ZLNKOBJ
    {
    public:
        using ZLNKOBJ::ZLNKOBJ;

        bool StopAnimSound(bool upperBody, int sequenceId, bool force) override
        {
            if (StopCalls < 4)
            {
                StopUpperBody[StopCalls] = upperBody;
                StopSequence[StopCalls] = sequenceId;
                StopForced[StopCalls] = force;
            }
            ++StopCalls;
            return false;
        }

        int32_t ClassCommand(ZMSGID message, void* data) override
        {
            EXPECT_EQ(message, 2051);
            EXPECT_EQ(*static_cast<int*>(data), 73);
            ++CommandCalls;
            return 0;
        }

        int32_t CallEvents(int type, void* data, int16_t message, ZGEOM* caller) override
        {
            EXPECT_EQ(type, 0x20);
            EXPECT_EQ(message, 2051);
            EXPECT_EQ(*static_cast<int*>(data), 73);
            EXPECT_EQ(caller, nullptr);
            EXPECT_EQ(CommandCalls, 1);
            ++EventCalls;
            return 0;
        }

        void AnimEnd(Animation::ActiveAnimation* animation, int) override
        {
            EXPECT_EQ(animation->sequenceId, 73);
            EXPECT_EQ(EventCalls, 1);
            ++EndCalls;
        }

        int StopCalls = 0;
        bool StopUpperBody[4]{};
        int StopSequence[4]{};
        bool StopForced[4]{};
        int CommandCalls = 0;
        int EventCalls = 0;
        int EndCalls = 0;
    };

    class AncestorIKProbe final : public ZIKLNKOBJ
    {
    public:
        AncestorIKProbe(const char* name, ZBaseGeom* base) : ZIKLNKOBJ(name, base)
        {
            CreateActionDispatcher();
        }
        int32_t PelvisBoneIndex() const override { return 1; }
        const SBoneDefinition* GetBoneDefinitions() const override { return Definitions; }
        const ZBone* GetOrigLocalBones() const override { return LocalBones; }
        SBoneDefinition Definitions[2]{};
        ZBone LocalBones[2];
    };

    class AncestorPlayerProbe final : public ZPlayer
    {
    public:
        AncestorPlayerProbe(const char* name, ZBaseGeom* base) : ZPlayer(name, base)
        {
            CreateActionDispatcher();
        }
        void ControlBody() override { ++BodyCalls; }
        bool UpdateAnimationsAndGroundLink(float) override { return false; }
        void GetCenterMatPos(float* matrix, float* position) override
        {
            ZMat3x3 identity;
            mreset(identity);
            std::memcpy(matrix, identity.data, sizeof(identity.data));
            std::memset(position, 0, 3 * sizeof(float));
        }
        void MovementControl(float* matrix, float* position, float* newMatrix, float* newPosition) override
        {
            std::memcpy(newMatrix, UseMovementMatrix ? MovementMatrix.data : matrix, 9 * sizeof(float));
            std::memcpy(newPosition, position, 3 * sizeof(float));
            newPosition[0] += Distance;
        }
        void CalcBonesFromMotion(const float*, const float*, const float*, const float*) override {}
        void SetGroupPos(const float* matrix, const float*) override
        {
            std::memcpy(PlantedMatrix.data, matrix, sizeof(PlantedMatrix.data));
            ++PositionCalls;
        }
        void UpdateBreathing() override {}
        float Distance = 10.0f;
        int BodyCalls = 0;
        int PositionCalls = 0;
        bool UseMovementMatrix = false;
        ZMat3x3 MovementMatrix;
        ZMat3x3 PlantedMatrix;
    };

    class AncestorWeaponProbe final : public ZHM3ItemWeapon
    {
    public:
        AncestorWeaponProbe(const char* name, ZBaseGeom* base) : ZHM3ItemWeapon(name, base)
        {
            m_rMuzzleLight = 0;
        }
        bool WantViewPrimHide(uint8_t lod, bool firstPerson) const override
        {
            ++HideCalls;
            LastLOD = lod;
            LastFirstPerson = firstPerson;
            return HideResult;
        }
        mutable int HideCalls = 0;
        mutable uint8_t LastLOD = 0;
        mutable bool LastFirstPerson = false;
        bool HideResult = false;
    };

    class RH4AncestorTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            Database.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Database;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().m_pSoundDll = nullptr;
            SysInterface().DeltaFrameTime = 0.1f;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 65536, 4096, 16384);
            // ZGeomBuffer owns the process event buffer and publishes it as the singleton.
            Game = ZUniMemory::New<AncestorGameData>();
            g_pGameData = Game;
            Header.m_Frames = 11;
            Header.m_GroundOffset = -1;
        }

        void TearDown() override
        {
            while (Count)
            {
                auto* object = Objects[--Count];
                auto* base = object->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(object);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Game);
            g_pGameData = nullptr;
            EngineFixture::TearDown();
        }

        template <typename T>
        T* Make()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* object = ZUniMemory::New<T>("RH4 ancestor regression", base);
            Objects[Count++] = object;
            return object;
        }

        Animation::ActiveAnimation& AnimationFor(AncestorAnimationProbe& object, int mode)
        {
            auto& animation = object.m_Model->m_ActiveAnims[0];
            animation.header = &Header;
            animation.mode = mode;
            animation.startFrame = 0.0f;
            animation.endFrame = 10.0f;
            animation.sequenceId = 73;
            return animation;
        }

        SavedAncestorValue<ZGeomBuffer*> SavedBuffer{ZGeomBuffer::m_Instance};
        SavedAncestorValue<ZEventBuffer*> SavedEvents{ZEventBuffer::m_Instance};
        SavedAncestorValue<ZGeomEventListBuffers*> SavedLists{ZGeomEventList::m_pGeomEventListBuffers};
        SavedAncestorValue<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        SavedAncestorValue<const char*> SavedName{g_pGeomName};
        SavedAncestorValue<ZBaseGeom*> SavedBase{g_pBaseGeom};
        SavedAncestorValue<ZGameData*> SavedGame{g_pGameData};
        SavedAncestorValue<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        SavedAncestorValue<TScenePropertyID> SavedDust{ZIKLNKOBJ::ContactDepris};
        SavedAncestorValue<TAudioPropertyID> SavedContact{ZLNKWHANDS::m_MaterialProperty_SoundContact};
        SavedAncestorValue<TAudioPropertyID> SavedMaterial{ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        SavedAncestorValue<ZMSGID> SavedCutEnd{ZLNKWHANDS::s_msgCutSequenceEnd};
        SavedAncestorValue<bool> SavedStaticAnims{ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        SavedAncestorValue<int32_t> SavedDecalLookup{lDecalLookup};
        AncestorMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Database;
        Animation::Header Header{};
        ZGEOM* Objects[8]{};
        int Count = 0;
        AncestorGameData* Game = nullptr;
    };

    TEST_F(RH4AncestorTest, AnimationCompletionDispatchesClassAndEventBeforeAnimEnd)
    {
        auto* object = Make<AncestorAnimationProbe>();
        object->m_eStatus = ZGEOM::STATUS_PostInit2;
        auto& animation = AnimationFor(*object, 3);
        animation.frame = animation.endFrame;
        animation.deltaframe = 1.0f;

        EXPECT_FALSE(object->UpdateAnimationsAndGroundLink(1.0f));
        EXPECT_EQ(object->CommandCalls, 1);
        EXPECT_EQ(object->EventCalls, 1);
        EXPECT_EQ(object->EndCalls, 1);
        EXPECT_EQ(animation.mode & 3, 0);
    }

    TEST_F(RH4AncestorTest, AnimationFirstOvershootClampsToEndBeforeCompletion)
    {
        auto* object = Make<AncestorAnimationProbe>();
        auto& animation = AnimationFor(*object, 3);
        animation.frame = 9.0f;
        animation.deltaframe = 4.0f;

        EXPECT_FALSE(object->UpdateAnimationsAndGroundLink(1.0f));
        EXPECT_FLOAT_EQ(animation.frame, 10.0f);
        EXPECT_EQ(object->EndCalls, 0);
        EXPECT_EQ(object->StopCalls, 0);
    }

    TEST_F(RH4AncestorTest, MissingModelDoesNotConsumeFrameResetFlag)
    {
        auto* object = Make<AncestorAnimationProbe>();
        auto* model = object->m_Model;
        object->m_Model = nullptr;
        object->m_FramesReset = true;

        EXPECT_FALSE(object->UpdateAnimationsAndGroundLink(0.0f));
        EXPECT_TRUE(object->m_FramesReset);
        object->m_Model = model;
    }

    TEST_F(RH4AncestorTest, LoopWrapRestartsSoundThroughExistingForcedStopBoundary)
    {
        auto* object = Make<AncestorAnimationProbe>();
        auto& animation = AnimationFor(*object, 1);
        animation.frame = 10.0f;
        animation.deltaframe = 2.0f;
        animation.startFrame = 2.0f;

        EXPECT_FALSE(object->UpdateAnimationsAndGroundLink(1.0f));
        EXPECT_FLOAT_EQ(animation.frame, 4.0f);
        ASSERT_EQ(object->StopCalls, 2);
        EXPECT_FALSE(object->StopForced[0]);
        EXPECT_TRUE(object->StopForced[1]);
        EXPECT_EQ(object->StopSequence[0], 73);
        EXPECT_EQ(object->StopSequence[1], 73);
        EXPECT_TRUE(object->StopUpperBody[0]);
        EXPECT_TRUE(object->StopUpperBody[1]);
    }

    TEST_F(RH4AncestorTest, LoopSoundUsesHeaderBodyMask)
    {
        auto* object = Make<AncestorAnimationProbe>();
        Header.m_Mask = 8;
        auto& animation = AnimationFor(*object, 1);
        animation.frame = 10.0f;
        animation.deltaframe = 1.0f;

        object->UpdateAnimationsAndGroundLink(1.0f);
        ASSERT_EQ(object->StopCalls, 2);
        EXPECT_FALSE(object->StopUpperBody[0]);
        EXPECT_FALSE(object->StopUpperBody[1]);
    }

    TEST_F(RH4AncestorTest, DestinationDeltaComparesComposedSampleAndCorrectionHistories)
    {
        auto* object = Make<AncestorAnimationProbe>();
        Header.m_Mask = 0x40;
        auto& animation = AnimationFor(*object, 0x8201);
        animation.frame = 1.0f;
        object->m_GroundAnimDestStartFrame = 0.0f;
        object->m_GroundAnimDestEndFrame = 2.0f;
        const float previousSample[3]{3.0f, 4.0f, 1.0f};
        const float previousCorrection[3]{2.0f, 1.0f, 0.0f};
        const float destination[3]{20.0f, 8.0f, 4.0f};
        std::memcpy(object->m_QGroundAnimCurrent.m_OffsetPos, previousSample, sizeof(previousSample));
        std::memcpy(object->m_QGroundAnimDestOld.m_OffsetPos, previousCorrection, sizeof(previousCorrection));
        std::memcpy(object->m_QGroundAnimDest.m_OffsetPos, destination, sizeof(destination));

        EXPECT_TRUE(object->UpdateAnimationsAndGroundLink(0.0f));
        EXPECT_FLOAT_EQ(object->m_Ground._Pos.x, 5.0f);
        EXPECT_FLOAT_EQ(object->m_Ground._Pos.y, -1.0f);
        EXPECT_FLOAT_EQ(object->m_Ground._Pos.z, 1.0f);
        EXPECT_FLOAT_EQ(object->m_QGroundAnimDestOld.m_OffsetPos[0], 10.0f);
        EXPECT_FLOAT_EQ(object->m_QGroundAnimCurrent.m_OffsetPos[0], 0.0f);
        EXPECT_FLOAT_EQ(object->m_GroundAnimDestStartFrame, 0.0f);
        EXPECT_FLOAT_EQ(object->m_GroundAnimDestEndFrame, 2.0f);
    }

    TEST_F(RH4AncestorTest, DestinationCompletionAdvancesWindowAndClearsCorrectionHistory)
    {
        auto* object = Make<AncestorAnimationProbe>();
        Header.m_Mask = 0x40;
        auto& animation = AnimationFor(*object, 0x8201);
        animation.frame = 2.0f;
        object->m_GroundAnimDestStartFrame = 0.0f;
        object->m_GroundAnimDestEndFrame = 2.0f;
        object->m_QGroundAnimDest.m_OffsetPos[0] = 12.0f;

        EXPECT_TRUE(object->UpdateAnimationsAndGroundLink(0.0f));
        EXPECT_FLOAT_EQ(object->m_Ground._Pos.x, 12.0f);
        EXPECT_FLOAT_EQ(object->m_GroundAnimDestStartFrame, 2.0f);
        EXPECT_FLOAT_EQ(object->m_GroundAnimDestEndFrame, 10.0f);
        EXPECT_FLOAT_EQ(object->m_QGroundAnimDest.m_OffsetPos[0], 0.0f);
        EXPECT_FLOAT_EQ(object->m_QGroundAnimDestOld.m_OffsetPos[0], 0.0f);
        EXPECT_FLOAT_EQ(object->m_QGroundAnimDestOld.m_OffsetQuat[3], 1.0f);
        animation.frame = 3.0f;
        EXPECT_TRUE(object->UpdateAnimationsAndGroundLink(0.0f));
        EXPECT_FLOAT_EQ(object->m_Ground._Pos.x, 0.0f);
    }

    TEST_F(RH4AncestorTest, PelvisPackedRealFirstBecomesProjectXYZWAndPreservesSignedPosition)
    {
        auto* object = Make<AncestorIKProbe>();
        object->m_pMotions2 = ZUniMemory::NewArray<ActBoneMotion2>(2);
        object->m_pMotions2BoneCount = 2;
        object->m_pBoneModify = ZUniMemory::New<ZBoneModifyBase>(2);
        const int8_t bytes[8]{-7, 11, -13, 0, 56, 28, -42, 14};
        std::memcpy(object->m_pMotions2, bytes, sizeof(bytes));
        ZBone bones[2];
        Animation::ZBlendBone blendBones[2]{};
        object->m_Model->m_BlendBones = blendBones;

        object->GetDefaultBones(bones, 0);
        ZQuat expected{28.0f, -42.0f, 14.0f, 56.0f};
        qnorm(expected);
        ZMat3x3 expectedMatrix;
        quattomat(expectedMatrix, expected);
        for (int i = 0; i < 9; ++i)
            EXPECT_NEAR(bones[1]._Mat.data[i], expectedMatrix.data[i], 0.00001f);
        EXPECT_EQ(bones[1]._Pos, ZVector3(-14.0f, 22.0f, -26.0f));
        EXPECT_FLOAT_EQ(blendBones[1].m_Quat.i, expected.i);
        EXPECT_FLOAT_EQ(blendBones[1].m_Quat.j, expected.j);
        EXPECT_FLOAT_EQ(blendBones[1].m_Quat.k, expected.k);
        EXPECT_FLOAT_EQ(blendBones[1].m_Quat.w, expected.w);
        EXPECT_EQ(blendBones[1].m_Pos, bones[1]._Pos);
        object->m_Model->m_BlendBones = nullptr;
    }

    TEST_F(RH4AncestorTest, PlayerFrameUsesNativeBobParametersAndSpeedCap)
    {
        auto* player = Make<AncestorPlayerProbe>();
        player->m_bReady = true;
        player->m_fPelvisBob = 9.0f;
        player->m_fStrideLength = 7.0f;
        player->Distance = 100.0f;
        SysInterface().DeltaFrameTime = 0.1f;

        player->ClassFrameUpdate();
        EXPECT_FLOAT_EQ(player->m_fStrideLength, 200.0f);
        EXPECT_FLOAT_EQ(player->m_fPelvisBob, 0.003f);
        EXPECT_NEAR(player->m_fPelvisBobAmplitude, 0.18f, 0.000001f);
        EXPECT_NEAR(player->m_fPelvisBobPhase, 0.18849556f, 0.000001f);
        EXPECT_EQ(player->BodyCalls, 1);
        EXPECT_EQ(player->PositionCalls, 1);
    }

    TEST_F(RH4AncestorTest, PlayerFrameRebuildsOrientationWithoutMirroringCharacterWinding)
    {
        auto* player = Make<AncestorPlayerProbe>();
        player->m_bReady = true;
        player->UseMovementMatrix = true;
        const ZVector3 directions[]{
            {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f},
            {0.0f, 0.0f, -1.0f}, {-1.0f, 0.0f, 0.0f},
            {3.0f, 4.0f, 4.0f}, {-3.0f, -2.0f, -4.0f}};
        for (const auto& direction : directions)
        {
            player->MovementMatrix.Reset();
            player->MovementMatrix.ZAxis() = direction;
            player->ClassFrameUpdate();
            const auto& matrix = player->PlantedMatrix;
            ZVector3 expectedForward(direction.x, 0.0f, direction.z);
            vnorm(expectedForward);
            EXPECT_NEAR(matrix.ZAxis().x, expectedForward.x, 0.000001f);
            EXPECT_NEAR(matrix.ZAxis().z, expectedForward.z, 0.000001f);
            EXPECT_EQ(matrix.YAxis(), ZVector3(0.0f, 1.0f, 0.0f));
            EXPECT_NEAR(matrix.XAxis().x, expectedForward.z, 0.000001f);
            EXPECT_NEAR(matrix.XAxis().z, -expectedForward.x, 0.000001f);
            ZVector3 cross;
            vcross(cross, matrix.XAxis(), matrix.YAxis());
            EXPECT_NEAR(vdot(cross, matrix.ZAxis()), 1.0f, 0.000001f);
        }
    }

    TEST_F(RH4AncestorTest, NonpositiveFrameTimeDoesNotOverwriteBobParameters)
    {
        auto* player = Make<AncestorPlayerProbe>();
        player->m_bReady = true;
        player->m_fPelvisBob = 0.25f;
        player->m_fStrideLength = 333.0f;
        SysInterface().DeltaFrameTime = 0.0f;

        player->ClassFrameUpdate();
        EXPECT_FLOAT_EQ(player->m_fPelvisBob, 0.25f);
        EXPECT_FLOAT_EQ(player->m_fStrideLength, 333.0f);
    }

    TEST_F(RH4AncestorTest, HideRequestRequiresHM3WeaponParentAndTemplateScopeEvent)
    {
        auto* object = Make<ZLNKOBJ>();
        EXPECT_FALSE(object->WantViewPrimHideUnhideRequest());
        auto* ordinaryParent = Make<ZGROUP>();
        object->BaseGeom()->SetParent(ordinaryParent->BaseGeom());
        EXPECT_FALSE(object->WantViewPrimHideUnhideRequest());
        auto* weapon = Make<AncestorWeaponProbe>();
        auto* weaponTemplate = Make<ZHM3ItemTemplateWeapon>();
        weapon->SetItemTemplate(weaponTemplate->GetRef());
        object->BaseGeom()->SetParent(weapon->BaseGeom());
        EXPECT_FALSE(object->WantViewPrimHideUnhideRequest());
        ASSERT_NE(weaponTemplate->AddEvent("ZHM3WeaponScope"), nullptr);
        EXPECT_TRUE(object->WantViewPrimHideUnhideRequest());
        EXPECT_EQ(weapon->HideCalls, 0);
    }

    TEST_F(RH4AncestorTest, HideForwardsBothArgumentsAndReturnValueOnlyToHM3WeaponParent)
    {
        auto* object = Make<ZLNKOBJ>();
        EXPECT_FALSE(object->WantViewPrimHide(0xA5, true));
        auto* parent = Make<ZGROUP>();
        object->BaseGeom()->SetParent(parent->BaseGeom());
        EXPECT_FALSE(object->WantViewPrimHide(0xA5, true));
        auto* weapon = Make<AncestorWeaponProbe>();
        object->BaseGeom()->SetParent(weapon->BaseGeom());
        weapon->HideResult = true;
        EXPECT_TRUE(object->WantViewPrimHide(0xA5, true));
        EXPECT_EQ(weapon->LastLOD, 0xA5);
        EXPECT_TRUE(weapon->LastFirstPerson);
        weapon->HideResult = false;
        EXPECT_FALSE(object->WantViewPrimHide(0x12, false));
        EXPECT_EQ(weapon->LastLOD, 0x12);
        EXPECT_FALSE(weapon->LastFirstPerson);
        EXPECT_EQ(weapon->HideCalls, 2);
    }
}
