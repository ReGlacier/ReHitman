#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <BloodMoney/Game/ZHM3MovementClimbBox.h>
#include <BloodMoney/Game/ZHM3MovementClimbDrainPipe.h>
#include <BloodMoney/Game/ZHM3MovementClimbLadder.h>
#include <BloodMoney/Game/ZHM3MovementClimbThroughWindow.h>
#include <BloodMoney/Game/ZHM3MovementClimbWall.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlHideout.h>
#include <Glacier/GameBase/Movement/ZMovementBaseMove.h>
#include <Glacier/GameBase/Movement/ZMovementAnimation.h>
#include <Glacier/GameBase/Movement/ZMovementGuide.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Debug/ZMemReadOut.h>
#include <Glacier/System/ZSysMem.h>
#include <Glacier/GameBase/Boid/ZBoid.h>
#include <Glacier/GameBase/Boid/ZBoidSystem.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <cmath>
#include <type_traits>

using Hitman::ZHM3MovementGuideList;

// PC 0x5059F0 (slot 356), 0x633380 (slot 414), and 0x63B830.
static_assert(std::is_same_v<decltype(&Glacier::ZActor::MoveToPosition),
    int (Glacier::ZActor::*)(const Glacier::ZVector3*, const Glacier::ZVector3*)>);
static_assert(std::is_same_v<decltype(&Hitman::ZHM3Actor::MoveToPosition),
    decltype(&Glacier::ZActor::MoveToPosition)>);
static_assert(std::is_same_v<decltype(&Hitman::ZHM3Actor::FireWeapon),
    void (Hitman::ZHM3Actor::*)(Glacier::ZREF, bool, float, bool)>);
static_assert(std::is_same_v<decltype(&Hitman::ZHM3Actor::GetBodyCheckPosDir),
    bool (Hitman::ZHM3Actor::*)(Glacier::ZVector3&, Glacier::ZVector3&)>);
static_assert(sizeof(Glacier::ZActor) == 0x900);
static_assert(sizeof(Hitman::ZHM3Actor) == 0xB60);

static_assert(std::is_same_v<decltype(&Glacier::ZMovementBase::WantControl),
    bool (Glacier::ZMovementBase::*)(const float*, const float*, const float*)>);
static_assert(std::is_same_v<decltype(&Glacier::ZMovementBase::TerminateControl),
    bool (Glacier::ZMovementBase::*)(bool)>);
static_assert(std::is_same_v<decltype(&Glacier::ZMovementBaseMove::UpdateAnimPrc),
    float (Glacier::ZMovementBaseMove::*)(Glacier::Animation::Header*, const float*,
        const float*, const float*, const float*, const float*)>);
static_assert(std::is_same_v<decltype(&Glacier::ZMovementBaseMove::SelectDirectionalAnims),
    Glacier::ZMovementBaseMove::SDirectionalAnims* (Glacier::ZMovementBaseMove::*)()>);
static_assert(std::is_same_v<decltype(&Glacier::ZMovementGuide::WantControl),
    bool (Glacier::ZMovementGuide::*)(const float*, const float*, const float*)>);
static_assert(std::is_same_v<decltype(&Glacier::ZMovementAnimation::WantControl),
    bool (Glacier::ZMovementAnimation::*)(const float*, const float*, const float*)>);

namespace
{
    class ActorRuntimeGame final : public Glacier::ZGameData
    {
    public:
        Glacier::TEnumID GetAmmoEnumId(const char*) override { return 0; }
    };

    class ActorRuntimeBoid final : public Glacier::ZBoid
    {
    public:
        ActorRuntimeBoid(int id, int* steps, unsigned& count)
            : ZBoid(id, {}), Steps(steps), Count(count) {}
        void FrameUpdate(const stlp::vector<Glacier::ZBoid*>& boids, float delta) override
        {
            EXPECT_EQ(boids.size(), 2u);
            EXPECT_FLOAT_EQ(delta, 0.25f);
            Steps[Count++] = m_iID + 1;
        }
        void Move(const stlp::vector<Glacier::ZBoid*>& boids, float delta) override
        {
            EXPECT_EQ(boids.size(), 2u);
            EXPECT_FLOAT_EQ(delta, 0.25f);
            Steps[Count++] = m_iID + 3;
        }
        int* Steps;
        unsigned& Count;
    };

    struct ActorFrameMemory
    {
        Glacier::ZSysMem SysMem;
        // ZMemReadOut's constructor does not initialize its bookkeeping fields.
        alignas(Glacier::ZMemReadOut) unsigned char ReadoutStorage[sizeof(Glacier::ZMemReadOut)]{};
        Glacier::ZMemReadOut* Readout{znew_placement(reinterpret_cast<Glacier::ZMemReadOut*>(ReadoutStorage))};
        ~ActorFrameMemory()
        {
            SysMem.RemoveDebugHandler(Readout);
            Readout->~ZMemReadOut();
        }
    };

    class ActorRuntimeTest : public Tests::EngineFixture {};
}

TEST_F(ActorRuntimeTest, GameDataOwnsTheExistingBoidSystemBeforeActorsRegister)
{
    ActorRuntimeGame game;
    ASSERT_NE(game.m_pkBoidSystem, nullptr);
    EXPECT_EQ(game.m_pkBoidSystem->m_pPF4Interface, EngineData().m_pPathfinder4Data);
    EXPECT_TRUE(game.m_pkBoidSystem->m_BoidsPool.empty());
    EXPECT_EQ(game.m_pkBoidSystem->GetNextBoidID(), 0);
    EXPECT_EQ(game.m_pkBoidSystem->GetNextBoidID(), 1);
}

TEST_F(ActorRuntimeTest, EngineFrameDispatchUpdatesAllBoidsBeforeMovingAny)
{
    ASSERT_FALSE(Glacier::ISysMem::Exists());
    ASSERT_FALSE(Glacier::ZMemReadOut::Exists());
    ActorFrameMemory memory;
    ActorRuntimeGame game;
    ASSERT_NE(game.m_pkBoidSystem, nullptr);
    int steps[8]{};
    unsigned count = 0;
    ActorRuntimeBoid first(game.m_pkBoidSystem->GetNextBoidID(), steps, count);
    ActorRuntimeBoid second(game.m_pkBoidSystem->GetNextBoidID(), steps, count);
    EXPECT_EQ(game.m_pkBoidSystem->AddBoid(&first), &first);
    EXPECT_EQ(game.m_pkBoidSystem->AddBoid(&second), &second);
    struct RestoreGame
    {
        Glacier::ZGameData* Previous{Glacier::g_pGameData};
        ~RestoreGame() { Glacier::g_pGameData = Previous; }
    } restore;
    Glacier::g_pGameData = &game;
    SysInterface().DeltaFrameTime = 0.25f;
    EngineData().FrameUpdate();
    ASSERT_EQ(count, 4u);
    for (unsigned i = 0; i < count; ++i)
        EXPECT_EQ(steps[i], static_cast<int>(i + 1));
    SysInterface().DeltaFrameTime = 0.0f;
    EngineData().FrameUpdate();
    EXPECT_EQ(count, 4u);
    SysInterface().DeltaFrameTime = 0.25f;
    EngineData().FrameUpdate();
    ASSERT_EQ(count, 8u);
    for (unsigned i = 4; i < count; ++i)
        EXPECT_EQ(steps[i], static_cast<int>(i - 3));
}

TEST(MovementFoundation, SavedGamePropertyChainsMatchPC)
{
    const auto& base = Glacier::ZMovementBase::Info;
    EXPECT_EQ(base.Super, &Glacier::RTP::cBase::Info);
    EXPECT_EQ(base.Name, nullptr);
    uint32_t count = 0;
    for (auto* property = base.First; property; property = property->m_Next)
    {
        EXPECT_EQ(property->m_Filter, 2u);
        EXPECT_EQ(property->m_Name, nullptr);
        ++count;
    }
    EXPECT_EQ(count, 9u);
    const auto& move = Glacier::ZMovementBaseMove::Info;
    EXPECT_EQ(move.Super, &base);
    ASSERT_NE(move.First, nullptr);
    EXPECT_EQ(move.First->m_Next, nullptr);
    EXPECT_EQ(move.First->m_Filter, 2u);
}

TEST(MovementFoundation, ClimbingPropertyParentsAndAnonymousNamesMatchPC)
{
    struct PropertyChain
    {
        const Glacier::RTP::ZPropertyInfo* info;
        const Glacier::RTP::ZPropertyInfo* parent;
    };
    const PropertyChain chains[] = {
        {&Hitman::ZHM3MovementBaseMove::Info, &Glacier::ZMovementBaseMove::Info},
        {&Hitman::ZHM3MovementClimbBox::Info, &Hitman::ZHM3MovementBaseMove::Info},
        {&Hitman::ZHM3MovementClimbVerticalLine::Info, &Hitman::ZHM3MovementBaseMove::Info},
        {&Hitman::ZHM3MovementClimbDrainPipe::Info, &Hitman::ZHM3MovementClimbVerticalLine::Info},
        {&Hitman::ZHM3MovementClimbLadder::Info, &Hitman::ZHM3MovementClimbVerticalLine::Info},
        {&Hitman::ZHM3MovementClimbThroughWindow::Info, &Hitman::ZHM3MovementBaseMove::Info},
        {&Hitman::ZHM3MovementClimbWall::Info, &Hitman::ZHM3MovementBaseMove::Info},
    };
    for (const auto& chain : chains)
    {
        EXPECT_EQ(chain.info->Super, chain.parent);
        EXPECT_EQ(chain.info->Name, nullptr);
    }
    EXPECT_EQ(Hitman::ZHM3MovementBaseMove::Info.First, nullptr);
    EXPECT_STREQ(Glacier::ZMovementAnimation::Info.Name, "ZMovementAnimation");
    EXPECT_STREQ(Glacier::ZMovementGuide::Info.Name, "ZMovementGuide");
}

TEST(MovementFoundation, EventPropertyParentsDoNotFollowCppInheritance)
{
    EXPECT_EQ(Hitman::ZHM3LevelControl::Info.Super, &Glacier::ZEventBase::Info);
    EXPECT_STREQ(Hitman::ZHM3LevelControl::Info.Name, "ZHM3LevelControl");
    EXPECT_EQ(Hitman::ZHM3LevelControlHideout::Info.Super, &Glacier::ZEventBase::Info);
    EXPECT_STREQ(Hitman::ZHM3LevelControlHideout::Info.Name, "LevelControlHideout");
    uint32_t count = 0;
    for (auto* property = Hitman::ZHM3LevelControlHideout::Info.First; property; property = property->m_Next)
    {
        EXPECT_EQ(property->m_Name, nullptr);
        EXPECT_EQ(property->m_Filter, 1u);
        ++count;
    }
    EXPECT_EQ(count, 6u);
    EXPECT_EQ(Hitman::CInventory::Info.Super, &Glacier::ZEventBase::Info);
    EXPECT_STREQ(Hitman::CInventory::Info.Name, "Inventory");
    ASSERT_NE(Hitman::CInventory::Info.First, nullptr);
    EXPECT_STREQ(Hitman::CInventory::Info.First->m_Name, "m_rCUI");
}

TEST(MovementFoundation, RoutProducersRetainBothNamesAndNativeMetadata)
{
    auto& factory = Glacier::ZBaseConRout::GetFactory();
    struct Registration
    {
        const char* qualifiedName;
        const char* name;
        const char* geom;
        uint32_t size;
        uint32_t cases;
    };
    const Registration registrations[] = {
        {"ZBoxPrimitive_LevelControlHideout", "LevelControlHideout", "ZBoxPrimitive", 0x618, 0x130},
        {"ZGEOM_Inventory", "Inventory", "ZGEOM", 0x1A8, 32},
    };
    for (const auto& registration : registrations)
    {
        auto* qualified = factory.Find(registration.qualifiedName);
        auto* plain = factory.Find(registration.name);
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(plain, nullptr);
        EXPECT_NE(qualified, plain);
        EXPECT_EQ(qualified->m_pCreator, plain->m_pCreator);
        for (auto* producer : {qualified, plain})
        {
            EXPECT_STREQ(producer->m_szRoutName, registration.name);
            EXPECT_STREQ(producer->m_szGeomName, registration.geom);
            EXPECT_EQ(producer->m_lSize, registration.size);
            EXPECT_EQ(producer->m_lPrio, 1);
            EXPECT_EQ(producer->m_lRoutCases, registration.cases);
        }
    }
    EXPECT_EQ(factory.Find("LevelControl"), nullptr);
    EXPECT_EQ(factory.Find("ZBoxPrimitive_LevelControl"), nullptr);
}

TEST(MovementFoundation, VariationPropertiesUsePCCycleDistanceAndFrameCount)
{
    Glacier::Animation::Header header{};
    header.m_Frames = 3;
    header.m_CycleDist[0] = 3.0f;
    header.m_CycleDist[1] = 4.0f;
    Glacier::ZAnimVariationDefs variation{};
    variation.m_pHeader = &header;
    variation.m_lFlags = 0x12345678u;
    variation.SetAnimProperties();
    EXPECT_EQ(variation.m_lFrames, 2);
    EXPECT_FLOAT_EQ(variation.m_vMovement.y, 4.0f);
    EXPECT_FLOAT_EQ(variation.m_fSpeed, 5.0f / (2.0f * 2.4000001f));
    EXPECT_EQ(variation.m_lFlags, 0x12345678u);
    header.m_Frames = 1;
    variation.SetAnimProperties();
    EXPECT_TRUE(std::isinf(variation.m_fSpeed));
    variation.m_pHeader = nullptr;
    variation.SetAnimProperties();
    EXPECT_EQ(variation.m_lFrames, 0);
    EXPECT_FLOAT_EQ(variation.m_fSpeed, 0.0f);
    EXPECT_FLOAT_EQ(variation.m_vMovement.x, 0.0f);
    EXPECT_EQ(variation.m_lFlags, 0x12345678u);
}

TEST(MovementFoundation, GuideListStartsEmpty)
{
    ZHM3MovementGuideList list;
    EXPECT_EQ(list.m_lNrEntries, 0u);
}

TEST(MovementFoundation, GuideListInsertionIsDescendingAndStableForTies)
{
    ZHM3MovementGuideList list;
    ZHM3MovementGuideList::SEntry first{nullptr, 10.0f, 1.0f, {1.0f, 2.0f, 3.0f}, {4.0f, 5.0f, 6.0f}};
    ZHM3MovementGuideList::SEntry second{nullptr, 20.0f, 2.0f, {}, {7.0f, 8.0f, 9.0f}};
    ZHM3MovementGuideList::SEntry tie{nullptr, 20.0f, 3.0f, {}, {10.0f, 11.0f, 12.0f}};
    EXPECT_EQ(list.Insert(first, first.m_fDistance), 0u);
    EXPECT_EQ(list.Insert(second, second.m_fDistance), 0u);
    EXPECT_EQ(list.Insert(tie, tie.m_fDistance), 1u);
    ASSERT_EQ(list.m_lNrEntries, 3u);
    EXPECT_FLOAT_EQ(list.m_aSortDistances[0], 20.0f);
    EXPECT_FLOAT_EQ(list.m_aSortDistances[1], 20.0f);
    EXPECT_FLOAT_EQ(list.m_aSortDistances[2], 10.0f);
    EXPECT_FLOAT_EQ(list.m_aEntries[0].m_fAngle, 2.0f);
    EXPECT_FLOAT_EQ(list.m_aEntries[1].m_fAngle, 3.0f);
    EXPECT_FLOAT_EQ(list.m_aEntries[2].m_vDirection.y, 2.0f);
    EXPECT_FLOAT_EQ(list.m_aEntries[2].m_vNearestPoint.z, 6.0f);
}

TEST(MovementFoundation, GuideListRemovalMovesRecordsAndSortKeysTogether)
{
    ZHM3MovementGuideList list;
    for (int i = 0; i != 8; ++i)
    {
        ZHM3MovementGuideList::SEntry entry{nullptr, static_cast<float>(i),
            static_cast<float>(i + 10), {}, {static_cast<float>(i), 0.0f, 0.0f}};
        list.Insert(entry, entry.m_fDistance);
    }
    list.Remove(0);
    ASSERT_EQ(list.m_lNrEntries, 7u);
    for (uint32_t i = 0; i != list.m_lNrEntries; ++i)
    {
        EXPECT_FLOAT_EQ(list.m_aEntries[i].m_fDistance, static_cast<float>(6 - i));
        EXPECT_FLOAT_EQ(list.m_aSortDistances[i], list.m_aEntries[i].m_fDistance);
        EXPECT_FLOAT_EQ(list.m_aEntries[i].m_fAngle, list.m_aEntries[i].m_fDistance + 10.0f);
    }
    ZHM3MovementGuideList::SEntry replacement{nullptr, 0.5f, 30.0f, {}, {}};
    EXPECT_EQ(list.Insert(replacement, replacement.m_fDistance), 6u);
    ASSERT_EQ(list.m_lNrEntries, 8u);
    EXPECT_FLOAT_EQ(list.m_aSortDistances[6], 0.5f);
    EXPECT_FLOAT_EQ(list.m_aSortDistances[7], 0.0f);
    list.Remove(7);
    EXPECT_EQ(list.m_lNrEntries, 7u);
}
