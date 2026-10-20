#include <BloodMoney/Game/OnLevel/ZVCR.h>
#include <BloodMoney/Game/ZTriggerLine.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/PF4/ZData.h>
#include <Glacier/PF4/ZMetaNode.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstdint>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZVCR) == 0x34);
    static_assert(sizeof(ZTriggerLine) == 0x10C);
    static_assert(sizeof(ZTriggerLine::SActor) == 8);
    static_assert(std::is_same_v<decltype(&ZVCR::PostInit2), void (ZVCR::*)()>);
    static_assert(std::is_same_v<decltype(&ZTriggerLine::FrameUpdate), void (ZTriggerLine::*)()>);

    class LineGeom final : public ZGEOM
    {
    public:
        using ZGEOM::ZGEOM;
        void CalcCenSize() override {}
        using ZGEOM::SendCommand;
        void SendCommand(ZREF target, ZMSGID message, ZDATA data) override
        {
            ++Commands;
            Target = target;
            Message = message;
            Data = data;
        }
        int Commands = 0;
        ZREF Target = 0;
        ZMSGID Message = 0;
        ZDATA Data = nullptr;
    };

    class LineRoot final : public ZROOM
    {
    public:
        using ZROOM::ZROOM;
        using ZROOM::ChkLineColi;
        bool ChkLineColi(COLI* coli, eGlobalTreeType tree, int32_t mask, int32_t type,
            bool checkStatic, bool checkDynamic) override
        {
            ++Traces;
            Start = coli->lp;
            Direction = coli->ln;
            Tree = tree;
            Mask = mask;
            Type = type;
            Static = checkStatic;
            Dynamic = checkDynamic;
            coli->cp = Contact;
            return Hit;
        }
        int Traces = 0;
        bool Hit = false;
        ZVector3 Contact{0.0f};
        ZVector3 Start{0.0f};
        ZVector3 Direction{0.0f};
        eGlobalTreeType Tree = GT_StdObjs;
        int32_t Mask = 0;
        int32_t Type = 0;
        bool Static = false;
        bool Dynamic = true;
    };

    class LinePathfinder final : public PF4::ZData
    {
    public:
        int GetMetaId() override { return NextType++; }
        bool MapLocation(const ZVector3& position, PF4::ZLocation& location) override
        {
            ++Maps;
            Mapped = position;
            location.Set(position, 2, 3, true);
            return true;
        }
        int FindNodes(const PF4::ZLocation& location, PF4::ZInterface::ZResult* results,
            int capacity, float distance, int type) override
        {
            ++Queries;
            Source = &location;
            Capacity = capacity;
            Distance = distance;
            Type = type;
            for (int i = 0; i < ResultCount && i < capacity; ++i)
                results[i] = Results[i];
            return ResultCount;
        }
        int NextType = 10;
        int Maps = 0;
        ZVector3 Mapped{0.0f};
        int Queries = 0;
        const PF4::ZLocation* Source = nullptr;
        int Capacity = 0;
        float Distance = 0.0f;
        int Type = 0;
        PF4::ZInterface::ZResult Results[50]{};
        int ResultCount = 0;
    };

    class VCRTriggerLineTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 32, 65536, 4096, 16384);
            Pathfinder = ZUniMemory::New<LinePathfinder>();
            EngineData().m_pPathfinder4Data = Pathfinder;
            EngineData().m_pEntityTracker = ZUniMemory::New<ZEntityTracker>(Pathfinder);
            Root = Geom<LineRoot>("LineRoot");
            EngineData().m_pRoot = Root;
            Owner = Geom<LineGeom>("LineOwner");

            ZTriggerLine::m_RemoveMessage.m_MessageID = EngineData().RegisterZMsg(
                "RemoveTriggerLine", 0, __FILE__, __LINE__);
            ZVCR::m_StealTapeMessage.m_MessageID = EngineData().RegisterZMsg(
                "StealTape", 0, __FILE__, __LINE__);
        }
        void TearDown() override
        {
            for (int i = EventCount - 1; i >= 0; --i)
            {
                Events[i]->m_pBaseGeom = nullptr;
                Events[i]->Delete();
            }
            EngineData().m_pRoot = nullptr;
            for (int i = GeomCount - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(EngineData().m_pEntityTracker);
            EngineData().m_pEntityTracker = nullptr;
            ZUniMemory::Delete(Pathfinder);
            EngineData().m_pPathfinder4Data = nullptr;
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
        }
        template <typename T> T* Event(const char* name)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event)
                return nullptr;
            Events[EventCount++] = event;
            return dynamic_cast<T*>(event);
        }
        template <typename T> T* Geom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(0.0f);
            Geoms[GeomCount++] = geom;
            return geom;
        }
        ZTriggerLine* Box()
        {
            auto* line = Event<ZTriggerLine>("TriggerLine");
            if (line)
            {
                line->m_mBox.Reset();
                line->m_vCenter = ZVector3(0.0f);
                line->m_vSize = ZVector3(10.0f, 20.0f, 30.0f);
                line->m_bArmed = true;
                line->m_pBaseGeom = Owner;
                line->m_rTarget.m_Value = 0x12345678u;
                line->m_Message = 0x321;
            }
            return line;
        }
        template <typename T> const RTP::cNode* Property(const RTP::cNode* node,
            RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, uintptr_t offset, uint32_t filter)
        {
            EXPECT_NE(node, nullptr);
            if (!node)
                return nullptr;
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, filter);
            const auto* property = reinterpret_cast<const RTP::ZDataProperty<T>*>(node);
            EXPECT_EQ(property->m_VirtualTable, table);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), offset);
            return node->m_Next;
        }
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> Resolvers;
        LinePathfinder* Pathfinder = nullptr;
        LineRoot* Root = nullptr;
        LineGeom* Owner = nullptr;
        ZGEOM* Geoms[32]{};
        ZBaseConRout* Events[8]{};
        int GeomCount = 0;
        int EventCount = 0;
    };

    TEST_F(VCRTriggerLineTest, VCRFactoryAliasesConstructorAndNativeRegistration)
    {
        auto* full = Event<ZVCR>("ZGEOM_VCR");
        auto* shortName = Event<ZVCR>("VCR");
        ASSERT_NE(full, nullptr);
        ASSERT_NE(shortName, nullptr);
        auto* fullProducer = ZBaseConRout::GetFactory().Find("ZGEOM_VCR");
        auto* aliasProducer = ZBaseConRout::GetFactory().Find("VCR");
        ASSERT_NE(fullProducer, nullptr);
        ASSERT_NE(aliasProducer, nullptr);
        EXPECT_EQ(fullProducer, &ZVCR::ZVCR_Producer.m_Data);
        EXPECT_EQ(aliasProducer, &ZVCR::ZVCR_Producer2.m_Data);
        EXPECT_NE(fullProducer->m_pCreator, nullptr);
        EXPECT_EQ(fullProducer->m_pCreator, aliasProducer->m_pCreator);
        EXPECT_EQ(full->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(fullProducer));
        EXPECT_EQ(shortName->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(aliasProducer));
        for (const auto* event : {full, shortName})
        {
            EXPECT_EQ(event->m_pAction, nullptr);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_EQ(info->Size(), 0x34u);
            EXPECT_EQ(info->RoutCases(), 32u);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_VCR");
            EXPECT_STREQ(info->RoutName(), "VCR");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
        }
    }

    TEST_F(VCRTriggerLineTest, VCRInfoHasOneAnonymousSavedActionAndNullTerminator)
    {
        auto* vcr = Event<ZVCR>("VCR");
        ASSERT_NE(vcr, nullptr);
        const auto& info = vcr->GetProperties();
        EXPECT_EQ(&info, &ZVCR::Info);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(Property(info.First, &RTP::VirtualTables::Data_ZAction_ptr, 0x2C, 2), nullptr);
    }

    TEST_F(VCRTriggerLineTest, VCRPostInitPreservesRestoredActionWithoutTouchingGeometry)
    {
        auto* vcr = Event<ZVCR>("VCR");
        auto* action = Event<ZAction>("ZGEOM_Action");
        ASSERT_NE(vcr, nullptr);
        ASSERT_NE(action, nullptr);
        vcr->m_pAction = action;
        vcr->PostInit2();
        EXPECT_EQ(vcr->m_pAction, action);
        EXPECT_EQ(vcr->m_pBaseGeom, nullptr);
    }

    TEST_F(VCRTriggerLineTest, VCRUnrelatedCommandDoesNotRequireGameOrAction)
    {
        auto* vcr = Event<ZVCR>("VCR");
        ASSERT_NE(vcr, nullptr);
        EXPECT_EQ(vcr->Command(0, nullptr), 0);
        EXPECT_EQ(vcr->m_pAction, nullptr);
    }

    TEST_F(VCRTriggerLineTest, TriggerFactoryAliasesAndAllInitializedConstructorFields)
    {
        auto* line = Event<ZTriggerLine>("ZGEOM_TriggerLine");
        auto* alias = Event<ZTriggerLine>("TriggerLine");
        ASSERT_NE(line, nullptr);
        ASSERT_NE(alias, nullptr);
        auto* fullProducer = ZBaseConRout::GetFactory().Find("ZGEOM_TriggerLine");
        auto* aliasProducer = ZBaseConRout::GetFactory().Find("TriggerLine");
        ASSERT_NE(fullProducer, nullptr);
        ASSERT_NE(aliasProducer, nullptr);
        EXPECT_EQ(fullProducer, &ZTriggerLine::ZTriggerLine_Producer.m_Data);
        EXPECT_EQ(aliasProducer, &ZTriggerLine::ZTriggerLine_Producer2.m_Data);
        EXPECT_NE(fullProducer->m_pCreator, nullptr);
        EXPECT_EQ(fullProducer->m_pCreator, aliasProducer->m_pCreator);
        EXPECT_EQ(line->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(fullProducer));
        EXPECT_EQ(alias->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(aliasProducer));
        for (const auto* event : {line, alias})
        {
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_EQ(info->Size(), 0x10Cu);
            EXPECT_EQ(info->RoutCases(), 48u);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_TriggerLine");
            EXPECT_STREQ(info->RoutName(), "TriggerLine");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_FLOAT_EQ(event->m_fLength, 0.0f);
            EXPECT_EQ(event->m_vStart, ZVector3(0.0f));
            EXPECT_EQ(event->m_vDirection, ZVector3(0.0f));
            EXPECT_EQ(event->m_lActorCount, 0u);
            EXPECT_EQ(event->m_lActorIndex, 0u);
            EXPECT_EQ(event->m_lActorType, 0);
            EXPECT_EQ(event->m_lHeroType, 0);
            EXPECT_EQ(event->m_Location.m_Component, -1);
            EXPECT_EQ(event->m_Location.m_Graph, -1);
            EXPECT_EQ(event->m_Location.m_Inside, 0);
            EXPECT_EQ(event->m_Location.PADDING, 0);
        }
    }

    TEST_F(VCRTriggerLineTest, TriggerInfoPreservesEveryTypeOffsetFilterAndBothTerminators)
    {
        auto* line = Event<ZTriggerLine>("TriggerLine");
        ASSERT_NE(line, nullptr);
        const auto& info = line->GetProperties();
        EXPECT_EQ(&info, &ZTriggerLine::Info);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
        auto* node = Property(info.First, &RTP::VirtualTables::Data_ZGEOMREF, 0x2C, 1);
        node = Property(node, &RTP::VirtualTables::Data_ZMsg, 0x30, 1);
        node = Property(node, &RTP::VirtualTables::Data_float, 0x34, 1);
        node = Property(node, &RTP::VirtualTables::Data_float_3, 0x38, 2);
        node = Property(node, &RTP::VirtualTables::Data_float_3, 0x44, 2);
        node = Property(node, &RTP::VirtualTables::Data_float, 0x8C, 2);
        node = Property(node, &RTP::VirtualTables::Data_bool, 0x90, 2);
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(VCRTriggerLineTest, SideUsesLocalBoxCoordinatesAndStrictBoundaryExclusion)
    {
        auto* line = Box();
        ASSERT_NE(line, nullptr);
        auto* actor = Geom<LineGeom>("Actor");
        struct Case { ZVector3 Position; int Side; };
        const Case cases[] = {
            {{1, 0, 0}, 1}, {{-1, 0, 0}, 2}, {{0, 0, 0}, 2},
            {{10, 0, 0}, 0}, {{-10, 0, 0}, 0},
            {{0, 20, 0}, 0}, {{0, -20, 0}, 0},
            {{0, 0, 30}, 0}, {{0, 0, -30}, 0}, {{9, 19, 29}, 1}};
        for (const auto& test : cases)
        {
            actor->BaseGeom()->m_vPos = test.Position;
            EXPECT_EQ(line->Side(actor), test.Side);
        }
        line->m_vCenter = ZVector3(100, 200, 300);
        actor->BaseGeom()->m_vPos = ZVector3(101, 200, 300);
        EXPECT_EQ(line->Side(actor), 1);
        line->m_mBox.XAxis() = ZVector3(0, 0, 1);
        line->m_mBox.YAxis() = ZVector3(0, 1, 0);
        line->m_mBox.ZAxis() = ZVector3(-1, 0, 0);
        actor->BaseGeom()->m_vPos = ZVector3(100, 200, 301);
        EXPECT_EQ(line->Side(actor), 1);
        actor->BaseGeom()->m_vPos.z = 299;
        EXPECT_EQ(line->Side(actor), 2);
    }

    TEST_F(VCRTriggerLineTest, ActorInsertionRejectsDuplicatesAndCapacityOverflow)
    {
        auto* line = Box();
        ASSERT_NE(line, nullptr);
        LineGeom* actors[11]{};
        for (auto& actor : actors)
            actor = Geom<LineGeom>("Actor");
        line->AddActor(actors[0], 1);
        line->AddActor(actors[0], 2);
        EXPECT_EQ(line->m_lActorCount, 1u);
        EXPECT_EQ(line->m_Actors[0].Side, 1);
        for (int i = 1; i < 11; ++i)
            line->AddActor(actors[i], 2);
        EXPECT_EQ(line->m_lActorCount, 10u);
        for (int i = 0; i < 10; ++i)
            EXPECT_EQ(line->m_Actors[i].Actor, actors[i]);
    }

    TEST_F(VCRTriggerLineTest, ActorRemovalSwapErasesAndClearsOnlyVacatedRecord)
    {
        auto* line = Box();
        ASSERT_NE(line, nullptr);
        auto* first = Geom<LineGeom>("First");
        auto* middle = Geom<LineGeom>("Middle");
        auto* last = Geom<LineGeom>("Last");
        line->AddActor(first, 1);
        line->AddActor(middle, 2);
        line->AddActor(last, 1);
        line->m_lActorIndex = 1;
        line->RemoveActor(middle);
        EXPECT_EQ(line->m_lActorCount, 2u);
        EXPECT_EQ(line->m_lActorIndex, 1u);
        EXPECT_EQ(line->m_Actors[0].Actor, first);
        EXPECT_EQ(line->m_Actors[1].Actor, last);
        EXPECT_EQ(line->m_Actors[1].Side, 1);
        EXPECT_EQ(line->m_Actors[2].Actor, nullptr);
        EXPECT_EQ(line->m_Actors[2].Side, 0);
        line->RemoveActor(middle);
        EXPECT_EQ(line->m_lActorCount, 2u);
        line->RemoveActor(last);
        line->RemoveActor(first);
        line->RemoveActor(first);
        EXPECT_EQ(line->m_lActorCount, 0u);
        EXPECT_EQ(line->m_Actors[0].Actor, nullptr);
        EXPECT_EQ(line->m_Actors[0].Side, 0);
    }

    TEST_F(VCRTriggerLineTest, SetLineNormalizesMapsAndUsesNativeStaticTraceParameters)
    {
        auto* line = Box();
        ASSERT_NE(line, nullptr);
        SysInterface().FrameTime.secs = 512;
        line->m_lActorCount = line->m_lActorIndex = 4;
        line->SetLine(ZVector3(10, 80, 20), ZVector3(0, 0, 400));
        EXPECT_EQ(line->m_vStart, ZVector3(10, 80, 20));
        EXPECT_EQ(line->m_vDirection, ZVector3(0, 0, 1));
        EXPECT_FLOAT_EQ(line->m_fLength, 400);
        EXPECT_EQ(line->m_vCenter, ZVector3(10, 80, 220));
        EXPECT_EQ(line->m_vSize, ZVector3(150, 130, 200));
        EXPECT_EQ(Pathfinder->Maps, 1);
        EXPECT_EQ(Pathfinder->Mapped, line->m_vCenter);
        EXPECT_EQ(line->m_Location.m_Component, 3);
        EXPECT_EQ(line->m_Location.m_Graph, 2);
        EXPECT_EQ(line->m_lActorType, 10);
        EXPECT_EQ(line->m_lHeroType, 11);
        EXPECT_EQ(line->m_lActorCount, 0u);
        EXPECT_EQ(line->m_lActorIndex, 0u);
        EXPECT_FLOAT_EQ(line->m_fArmTime, 3.5f);
        EXPECT_FALSE(line->m_bArmed);
        EXPECT_EQ(Root->Traces, 1);
        EXPECT_EQ(Root->Start, line->m_vCenter);
        EXPECT_EQ(Root->Direction, ZVector3(0, -200, 0));
        EXPECT_EQ(Root->Tree, GT_StdObjs);
        EXPECT_EQ(Root->Mask, 2);
        EXPECT_EQ(Root->Type, 0x200002);
        EXPECT_TRUE(Root->Static);
        EXPECT_FALSE(Root->Dynamic);
    }

    TEST_F(VCRTriggerLineTest, SetLineUsesGroundContactAndRearmsExistingLine)
    {
        auto* line = Box();
        ASSERT_NE(line, nullptr);
        Root->Hit = true;
        Root->Contact = ZVector3(0, 25, 0);
        line->SetLine(ZVector3(10, 80, 20), ZVector3(0, 0, -200));
        EXPECT_EQ(line->m_vSize, ZVector3(150, 65, 100));
        EXPECT_EQ(line->m_vCenter, ZVector3(10, 80, -80));
        EXPECT_EQ(line->m_vDirection, ZVector3(0, 0, -1));
        EXPECT_FALSE(line->m_bArmed);
    }

    TEST_F(VCRTriggerLineTest, InitUsesOwnerRootPositionAndNegativeFirstStoredMatrixAxis)
    {
        auto* line = Box();
        ASSERT_NE(line, nullptr);
        Owner->BaseGeom()->m_vPos = ZVector3(20, 40, 60);
        line->Init();
        EXPECT_EQ(line->m_vStart, ZVector3(20, 40, 60));
        ZVector3 direction;
        vscalar(direction, Owner->BaseGeom()->m_mMat.ZAxis(), -1.0f);
        EXPECT_EQ(line->m_vDirection, direction);
        EXPECT_FLOAT_EQ(line->m_fLength, 500);
    }

    TEST_F(VCRTriggerLineTest, PollActorsFiltersTypesRejectsOutsideAndDeduplicates)
    {
        auto* line = Box();
        ASSERT_NE(line, nullptr);
        line->m_fLength = 200;
        line->m_lActorType = 10;
        line->m_lHeroType = 11;
        PF4::ZMetaNode nodes[5];
        LineGeom* actors[4]{};
        for (auto& actor : actors)
            actor = Geom<LineGeom>("Actor");
        actors[0]->BaseGeom()->m_vPos.x = 1;
        actors[1]->BaseGeom()->m_vPos.x = -1;
        actors[2]->BaseGeom()->m_vPos.x = 1;
        actors[3]->BaseGeom()->m_vPos.x = 10;
        const int types[] = {10, 11, 12, 10, 10};
        for (int i = 0; i < 5; ++i)
        {
            nodes[i].m_Type = types[i];
            nodes[i].m_Data = actors[i < 4 ? i : 0];
            Pathfinder->Results[i] = {0.0f, &nodes[i]};
        }
        Pathfinder->ResultCount = 5;
        line->m_lActorIndex = 7;
        line->PollActors();
        EXPECT_EQ(Pathfinder->Queries, 1);
        EXPECT_EQ(Pathfinder->Source, &line->m_Location);
        EXPECT_EQ(Pathfinder->Capacity, 50);
        EXPECT_FLOAT_EQ(Pathfinder->Distance, 200);
        EXPECT_EQ(Pathfinder->Type, -1);
        EXPECT_EQ(line->m_lActorIndex, 0u);
        ASSERT_EQ(line->m_lActorCount, 2u);
        EXPECT_EQ(line->m_Actors[0].Actor, actors[0]);
        EXPECT_EQ(line->m_Actors[0].Side, 1);
        EXPECT_EQ(line->m_Actors[1].Actor, actors[1]);
        EXPECT_EQ(line->m_Actors[1].Side, 2);
    }

    TEST_F(VCRTriggerLineTest, FrameUpdateArmsAtExactTickAndPollsOnlyWhenScanFinishes)
    {
        auto* line = Box();
        ASSERT_NE(line, nullptr);
        line->m_bArmed = false;
        line->m_fArmTime = 3.5f;
        SysInterface().FrameTime.secs = 3583;
        line->FrameUpdate();
        EXPECT_FALSE(line->m_bArmed);
        EXPECT_EQ(Pathfinder->Queries, 0);
        SysInterface().FrameTime.secs = 3584;
        line->FrameUpdate();
        EXPECT_TRUE(line->m_bArmed);
        EXPECT_EQ(Pathfinder->Queries, 1);
        SysInterface().FrameTime.secs = 0;
        line->FrameUpdate();
        EXPECT_TRUE(line->m_bArmed);
        EXPECT_EQ(Pathfinder->Queries, 2);
    }

    TEST_F(VCRTriggerLineTest, FrameUpdateProcessesOneActorAndSendsOnlyOnSideChanges)
    {
        auto* line = Box();
        ASSERT_NE(line, nullptr);
        auto* first = Geom<LineGeom>("First");
        auto* second = Geom<LineGeom>("Second");
        first->BaseGeom()->m_vPos.x = -1;
        second->BaseGeom()->m_vPos.x = 1;
        line->AddActor(first, 1);
        line->AddActor(second, 1);
        line->FrameUpdate();
        EXPECT_EQ(Owner->Commands, 1);
        EXPECT_EQ(Owner->Target, 0x12345678u);
        EXPECT_EQ(Owner->Message, 0x321);
        EXPECT_EQ(Owner->Data, nullptr);
        EXPECT_EQ(line->m_Actors[0].Side, 2);
        EXPECT_EQ(line->m_lActorIndex, 1u);
        EXPECT_EQ(Pathfinder->Queries, 0);
        line->FrameUpdate();
        EXPECT_EQ(Owner->Commands, 1);
        EXPECT_EQ(line->m_lActorIndex, 2u);
        line->FrameUpdate();
        EXPECT_EQ(Pathfinder->Queries, 1);
        EXPECT_EQ(line->m_lActorIndex, 0u);
    }

    TEST_F(VCRTriggerLineTest, FrameUpdateRetainsCursorWhenOutsideActorIsSwapRemoved)
    {
        auto* line = Box();
        ASSERT_NE(line, nullptr);
        auto* outside = Geom<LineGeom>("Outside");
        auto* crossing = Geom<LineGeom>("Crossing");
        outside->BaseGeom()->m_vPos.x = 10;
        crossing->BaseGeom()->m_vPos.x = -1;
        line->AddActor(outside, 1);
        line->AddActor(crossing, 1);
        line->FrameUpdate();
        EXPECT_EQ(line->m_lActorCount, 1u);
        EXPECT_EQ(line->m_lActorIndex, 0u);
        EXPECT_EQ(line->m_Actors[0].Actor, crossing);
        EXPECT_EQ(Owner->Commands, 0);
        line->FrameUpdate();
        EXPECT_EQ(Owner->Commands, 1);
        EXPECT_EQ(line->m_lActorIndex, 1u);
    }

    TEST_F(VCRTriggerLineTest, CommandIgnoresOtherMessagesAndDefersNativeRemoval)
    {
        auto* line = Event<ZTriggerLine>("TriggerLine");
        ASSERT_NE(line, nullptr);
        line->m_Status = ZEventBase::STATUS_OK;
        EXPECT_EQ(line->Command(0, nullptr), 0);
        EXPECT_EQ(line->m_Status, ZEventBase::STATUS_OK);
        EXPECT_EQ(line->Command(static_cast<ZMSGID>(ZTriggerLine::m_RemoveMessage), nullptr), 0);
        EXPECT_EQ(line->m_Status, ZEventBase::STATUS_Remove);
    }
}
