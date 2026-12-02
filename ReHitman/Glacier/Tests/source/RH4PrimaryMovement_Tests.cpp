#include <BloodMoney/Game/ZHM3MovementPrimaryMove.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cstddef>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using Hitman::ZHM3MovementPrimaryMove;

    static_assert(sizeof(ZHM3MovementPrimaryMove) == 0xE74);
    static_assert(sizeof(ZHM3MovementPrimaryMove::SAnimPair) == 8);
    static_assert(sizeof(ZHM3MovementPrimaryMove::SPostureAnims) == 12);
    static_assert(std::is_base_of_v<Hitman::ZHM3MovementBaseMove, ZHM3MovementPrimaryMove>);
    static_assert(std::is_same_v<decltype(&ZHM3MovementPrimaryMove::GotControl),
        void (ZHM3MovementPrimaryMove::*)()>);
    static_assert(std::is_same_v<decltype(&ZHM3MovementPrimaryMove::TerminateControl),
        bool (ZHM3MovementPrimaryMove::*)(bool)>);

    struct EmptyPrimaryMaterials
    {
        BS_Runtime::SRoot root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> enums{};
        BS_Runtime::ZStringDB strings{};
        BS_Runtime::ZStream data{};

        EmptyPrimaryMaterials()
        {
            root.m_MaterialDefinition.Offset = offsetof(EmptyPrimaryMaterials, materials);
            root.m_PropertyDefinition.Offset = offsetof(EmptyPrimaryMaterials, properties);
            root.m_EnumDefinition.Offset = offsetof(EmptyPrimaryMaterials, enums);
            root.m_StringDB.Offset = offsetof(EmptyPrimaryMaterials, strings);
            root.m_MaterialData.Offset = offsetof(EmptyPrimaryMaterials, data);
        }
    };

    class RH4PrimaryMovement : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            previousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            previousContact = ZMovementBase::m_lContactSoundProperty;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 3072;
            SysInterface().DeltaFrameTime = 0.25f;
            database.Init(reinterpret_cast<uint8_t*>(&materials));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &database;
            movement = ZUniMemory::New<ZHM3MovementPrimaryMove>(nullptr, 3);
        }

        void TearDown() override
        {
            ZUniMemory::Delete(movement);
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = previousMaterials;
            ZMovementBase::m_lContactSoundProperty = previousContact;
            EngineFixture::TearDown();
        }

        EmptyPrimaryMaterials materials;
        BS_Runtime::ZMaterialDescriptionDB database;
        BS_Runtime::ZMaterialDescriptionDB* previousMaterials = nullptr;
        int32_t previousContact = 0;
        ZHM3MovementPrimaryMove* movement = nullptr;
    };

    TEST_F(RH4PrimaryMovement, ConstructorInitializesNativeStateWithoutSelectingAnimations)
    {
        EXPECT_EQ(movement->GetType(), 3u);
        EXPECT_EQ(movement->m_ePosture, ZHM3MovementPrimaryMove::eStanding);
        EXPECT_FALSE(movement->m_bPostureBlocked);
        EXPECT_EQ(movement->m_pActiveAnims, nullptr);
        EXPECT_EQ(movement->m_lActiveAnim, 0);
        EXPECT_FLOAT_EQ(movement->m_fStateE24, 0.0f);
        EXPECT_FLOAT_EQ(movement->m_fBanking, 0.0f);
        EXPECT_EQ(movement->m_eMode, ZHM3MovementPrimaryMove::eNormal);
        EXPECT_TRUE(movement->m_bResetAnimPrc);
        EXPECT_FALSE(movement->m_bShootPose);
        EXPECT_EQ(movement->m_ttLastStanding.secs, 0);
        EXPECT_EQ(movement->m_ttLastStationary.secs, 0);
        EXPECT_EQ(movement->m_ttLastMovementStart.secs, 3072);
        EXPECT_EQ(movement->m_ttStateE6C.secs, 3072);
        EXPECT_FALSE(movement->m_ShootPose.m_hAnim.IsValid());
        EXPECT_EQ(movement->m_ShootPose.m_pHeader, nullptr);
        for (const auto& entry : movement->m_PostureAnims)
            for (auto* pair : entry.m_Anims)
                EXPECT_EQ(pair, nullptr);
    }

    TEST_F(RH4PrimaryMovement, LifecycleUsesNativeSlotsAndDoesNotClearPostureCollision)
    {
        movement->m_bPostureBlocked = true;
        movement->m_ePosture = ZHM3MovementPrimaryMove::eCrouching;
        movement->m_bMovementBlocked = true;
        movement->m_bTransitionMirrored = true;
        movement->m_eMode = ZHM3MovementPrimaryMove::eRunStartForward;
        ZMovementBase* base = movement;
        EXPECT_TRUE(base->TerminateControl(false));
        EXPECT_EQ(movement->m_eMode, ZHM3MovementPrimaryMove::eNormal);
        EXPECT_TRUE(movement->m_bMovementBlocked);
        EXPECT_TRUE(movement->m_bTransitionMirrored);
        base->GotControl();
        EXPECT_FALSE(movement->m_bMovementBlocked);
        EXPECT_FALSE(movement->m_bTransitionMirrored);
        EXPECT_TRUE(movement->m_bPostureBlocked);
        EXPECT_EQ(movement->m_ePosture, ZHM3MovementPrimaryMove::eCrouching);
    }

    TEST_F(RH4PrimaryMovement, AnimationTablesUseOwnedRecordsAndNativeStairFallbacks)
    {
        movement->InitAnimTables();
        EXPECT_EQ(movement->m_StandingAnims[1].m_Anims[0], &movement->m_Animations[7]);
        EXPECT_EQ(movement->m_StandingAnims[1].m_Anims[1], &movement->m_Animations[0]);
        EXPECT_EQ(movement->m_CrouchingAnims[0].m_Anims[1], &movement->m_SneakAmbient);
        EXPECT_EQ(movement->m_CrouchingAnims[5].m_Anims[0], &movement->m_CrouchTurnLeft);
        EXPECT_EQ(movement->m_CrouchingAnims[5].m_Anims[1], &movement->m_SneakTurnRight);
        EXPECT_EQ(movement->m_DraggingAnims[3].m_Anims[0], &movement->m_Animations[31]);
        for (int i = 0; i != 13; ++i)
        {
            EXPECT_EQ(movement->m_PostureAnims[i].m_Anims[0], &movement->m_StandingAnims[i]);
            EXPECT_EQ(movement->m_PostureAnims[i].m_Anims[1], &movement->m_CrouchingAnims[i < 11 ? i : 1]);
            EXPECT_EQ(movement->m_PostureAnims[i].m_Anims[2], &movement->m_DraggingAnims[i < 11 ? i : 1]);
        }
    }

    TEST_F(RH4PrimaryMovement, TransitionHeadersFollowAllFourteenNativeModes)
    {
        ZAnimVariationDefs* records[] = {&movement->m_StandToCrouch, &movement->m_CrouchToStand,
            &movement->m_RunStopForward, &movement->m_RunStartForward, &movement->m_RunStartBackward,
            &movement->m_RunStartLeft, &movement->m_RunStartRight, &movement->m_SneakStartForward,
            &movement->m_SneakStartBackward, &movement->m_AlignForward, &movement->m_AlignLeft,
            &movement->m_AlignRight, &movement->m_AlignBack, &movement->m_DragStartForward};
        Animation::Header headers[14]{};
        for (int i = 0; i != 14; ++i)
        {
            records[i]->m_pHeader = &headers[i];
            movement->m_eMode = static_cast<ZHM3MovementPrimaryMove::EMovementMode>(i + 1);
            EXPECT_EQ(movement->GetTransitionAnim(), &headers[i]);
        }
    }

    TEST(RH4PrimaryMovementProperties, NativeAnonymousSavedGameChainHasTwentyOneNodes)
    {
        const auto& info = ZHM3MovementPrimaryMove::Info;
        EXPECT_EQ(info.Super, &Hitman::ZHM3MovementBaseMove::Info);
        EXPECT_EQ(info.Name, nullptr);
        uint32_t count = 0;
        for (auto* node = info.First; node; node = node->m_Next)
        {
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 2u);
            ++count;
        }
        EXPECT_EQ(count, 21u);
    }
}
