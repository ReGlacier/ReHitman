#include <Tests/EngineFixture.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZActionController.h>
#include <Glacier/ZDistCheck.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/ZSTL/STLport.h>
#include <Glacier/Data/ZGameData.h>
#include <initializer_list>
#include <stdexcept>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZDistCheck) == 0x1048);

    struct DistCallback
    {
        ZREF Action;
        ZGEOM* Target;
        int Index;
        int Section;
        int Limits[8];
    };

    class DistAction final : public ZAction
    {
    public:
        void ActionFrameUpdate(ZGEOM*) override
        {
            ADD_FAILURE() << "PC Demote calls EnableActions, not ActionFrameUpdate";
        }
    };

    class DistOwner final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        using ZGROUP::SendCommand;
        void SendCommand(ZGEOM* target, ZMSGID message, void* data) override
        {
            EXPECT_EQ(message, g_pSysInterface->m_pEngineData->RegisterZMsg(
                "MSG_LEAVEITEMRANGE", 0, __FILE__, __LINE__));
            EXPECT_EQ(reinterpret_cast<uintptr_t>(data), GetRef());
            for (auto* action : *Actions)
            {
                if (!action->m_NearObjects.Count() && Table->Exists(action->GetRef()))
                {
                    const int index = Table->Find(action->GetRef());
                    DistCallback call{action->GetRef(), target, index, Table->GetSectionNr(index), {}};
                    for (int i = 0; i != 8; ++i)
                        call.Limits[i] = Table->m_aLimits[i];
                    Calls->push_back(call);
                    // Simulate a synchronous re-entry, allowing the Remove chain to
                    // expose every native leave notification through the real handler.
                    action->m_NearObjects.Push(target->GetRef());
                    return;
                }
            }
            ADD_FAILURE() << "No action left its near-object list";
        }
        ZDistCheck* Table = nullptr;
        stlp::vector<DistAction*>* Actions = nullptr;
        stlp::vector<DistCallback>* Calls = nullptr;
    };

    class RH4DistCheck : public Tests::EngineFixture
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
            PreviousGame = g_pGameData;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            g_pGameData = nullptr;
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 0x10000, 4096, 0x10000);
            BaselineEventRefs = ZEventBuffer::Instance().m_EventRefs->Count();
            Owner = MakeGeom<DistOwner>("RH4DistActionOwner");
            Owner->Table = &Table;
            Owner->Actions = &Actions;
            Owner->Calls = &Calls;
            Reference = MakeGeom<ZGROUP>("RH4DistReference");
            Table.SetOtherObj(Reference->GetRef());
            ASSERT_NE(Table.GetOtherObj(), 0u);
        }

        void TearDown() override
        {
            if (Controller)
            {
                Controller->End();
                Controller->m_pBaseGeom = nullptr;
                ZUniMemory::Delete(Controller);
            }
            // The probes use ZUniMemory allocation, not the event-RAM allocator.
            // Their real destructors release their event REFs and global-list entries.
            for (auto* action : Actions)
            {
                action->m_pBaseGeom = nullptr;
                ZUniMemory::Delete(action);
            }
            EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), BaselineEventRefs);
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
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            g_pGameData = PreviousGame;
        }

        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(0.0f);
            Geoms[GeomCount++] = geom;
            return geom;
        }

        void EnsureActions(int count)
        {
            while (static_cast<int>(Actions.size()) < count)
            {
                auto* action = ZUniMemory::New<DistAction>();
                action->InitBaseConRout(&ZAction::ZAction_Producer.m_Data);
                action->m_pBaseGeom = Owner;
                action->m_bIsMaster = true;
                action->m_pActiveActionArray = &action->m_ActionArray;
                action->m_NearObjects.Push(Reference->GetRef());
                Actions.push_back(action);
                ASSERT_NE(action->GetRef(), 0u);
                ASSERT_EQ(ZEventBase::RefToPtr(action->GetRef()), action);
            }
        }

        void Seed(const int (&occupancy)[8])
        {
            int count = 0;
            for (int size : occupancy)
                count += size;
            EnsureActions(count);
            for (auto* action : Actions)
            {
                action->m_NearObjects.Clear();
                action->m_NearObjects.Push(Reference->GetRef());
            }
            int index = 0;
            for (int section = 0; section != 8; ++section)
            {
                for (int i = 0; i < occupancy[section]; ++i)
                {
                    Table.m_pArray[index] = Actions[index]->GetRef();
                    ++index;
                }
                Table.m_aLimits[section] = index - 1;
                Table.m_fPrio[section] = Priority(section);
            }
            Calls.clear();
        }

        static float Priority(int section) { return static_cast<float>(section + 2) * 0.0625f; }

        void ExpectLimits(std::initializer_list<int> limits)
        {
            ASSERT_EQ(limits.size(), 8u);
            int i = 0;
            for (int limit : limits)
                EXPECT_EQ(Table.m_aLimits[i++], limit);
        }

        void ExpectOrder(std::initializer_list<int> actionNumbers)
        {
            ASSERT_EQ(Table.Count(7), static_cast<int>(actionNumbers.size()));
            int index = 0;
            for (int number : actionNumbers)
                EXPECT_EQ(Table.Get(index++), Actions[number]->GetRef());
        }

        void ExpectPriorities(int reset = -1)
        {
            for (int i = 0; i != 8; ++i)
                EXPECT_FLOAT_EQ(Table.m_fPrio[i], i == reset ? 1.0f : Priority(i));
        }

        // Independent oracle: every surviving ref retains its declared band except
        // the one explicitly moved. Histogram prefix sums determine all boundaries;
        // no swaps or native Promote/Demote loops are replicated here.
        void ExpectMembership(const int (&bands)[16], int originalCount)
        {
            int histogram[8]{};
            int expectedCount = 0;
            for (int id = 0; id < originalCount; ++id)
            {
                if (bands[id] >= 0)
                {
                    ++histogram[bands[id]];
                    ++expectedCount;
                }
            }
            ASSERT_EQ(Table.Count(7), expectedCount);
            int cumulative = 0;
            for (int section = 0; section != 8; ++section)
            {
                cumulative += histogram[section];
                ASSERT_EQ(Table.m_aLimits[section], cumulative - 1);
                EXPECT_EQ(Table.Count(section), cumulative);
            }
            bool seen[16]{};
            for (int index = 0; index != expectedCount; ++index)
            {
                int id = -1;
                for (int candidate = 0; candidate < originalCount; ++candidate)
                    if (Table.Get(index) == Actions[candidate]->GetRef())
                        id = candidate;
                ASSERT_GE(id, 0);
                ASSERT_FALSE(seen[id]);
                seen[id] = true;
                ASSERT_GE(bands[id], 0);
                EXPECT_EQ(Table.GetSectionNr(index), bands[id]);
                EXPECT_EQ(Table.Find(Actions[id]->GetRef()), index);
            }
            for (int id = 0; id < originalCount; ++id)
                EXPECT_EQ(seen[id], bands[id] >= 0);
            EXPECT_EQ(Table.GetOtherObj(), Reference->GetRef());
            EXPECT_NO_THROW(Table.Verify());
        }

        void CheckAllOccupancies(int operation)
        {
            EnsureActions(16);
            // All 3^8 occupancies, including every sparse 0/1 mask and every
            // combination of two-entry bands. Test every possible selected ref.
            for (int pattern = 0; pattern != 6561; ++pattern)
            {
                int occupancy[8]{};
                int initialBands[16]{};
                int count = 0;
                int digits = pattern;
                for (int section = 0; section != 8; ++section)
                {
                    occupancy[section] = digits % 3;
                    digits /= 3;
                    for (int i = 0; i != occupancy[section]; ++i)
                        initialBands[count++] = section;
                }
                for (int selected = 0; selected < count; ++selected)
                {
                    const int section = initialBands[selected];
                    if ((operation == 0 && section == 0) || (operation == 1 && section == 7))
                        continue;
                    SCOPED_TRACE(::testing::Message() << "pattern=" << pattern
                        << " selected=" << selected << " band=" << section);
                    Seed(occupancy);
                    int expectedBands[16]{};
                    for (int i = 0; i < count; ++i)
                        expectedBands[i] = initialBands[i];
                    if (operation == 0)
                    {
                        const int target = Table.Count(section - 1);
                        const int result = Table.Promote(selected);
                        ASSERT_EQ(result, target);
                        ASSERT_EQ(Table.Get(result), Actions[selected]->GetRef());
                        expectedBands[selected] = section - 1;
                        EXPECT_TRUE(Calls.empty());
                        ExpectPriorities(section - 1);
                    }
                    else if (operation == 1)
                    {
                        const int target = Table.Count(section) - 1;
                        const int result = Table.Demote(selected);
                        ASSERT_EQ(result, target);
                        ASSERT_EQ(Table.Get(result), Actions[selected]->GetRef());
                        expectedBands[selected] = section + 1;
                        ASSERT_EQ(Calls.size(), 1u);
                        EXPECT_EQ(Calls[0].Action, Actions[selected]->GetRef());
                        EXPECT_EQ(Calls[0].Target, Reference);
                        EXPECT_EQ(Calls[0].Index, result);
                        EXPECT_EQ(Calls[0].Section, section + 1);
                        ExpectPriorities();
                    }
                    else
                    {
                        const int lastBand = Table.GetSectionNr(count - 1);
                        Table.Remove(selected);
                        expectedBands[selected] = -1;
                        EXPECT_FALSE(Table.Exists(Actions[selected]->GetRef()));
                        // Native Remove stops as soon as the moved element reaches
                        // the final occupied slot, even before band seven.
                        const int remainingBands = lastBand - section + 1;
                        const int callbacks = selected == count - 1 ? 0
                            : (remainingBands < 7 - section ? remainingBands : 7 - section);
                        ASSERT_EQ(Calls.size(), static_cast<size_t>(callbacks));
                        for (int i = 0; i != callbacks; ++i)
                        {
                            EXPECT_EQ(Calls[i].Action, Actions[selected]->GetRef());
                            EXPECT_EQ(Calls[i].Target, Reference);
                            EXPECT_EQ(Calls[i].Section, section + i + 1);
                        }
                        ExpectPriorities();
                    }
                    ExpectMembership(expectedBands, count);
                    if (::testing::Test::HasFatalFailure())
                        return;
                }
            }
        }

        ZDistCheck Table;
        stlp::vector<DistAction*> Actions;
        stlp::vector<DistCallback> Calls;
        DistOwner* Owner = nullptr;
        ZGROUP* Reference = nullptr;
        ZActionController* Controller = nullptr;
        ZGEOM* Geoms[4]{};
        int GeomCount = 0;
        uint32_t BaselineEventRefs = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<SavedResolver> Resolvers;
    };

    TEST_F(RH4DistCheck, EmptyTableHasEightMinusOneLimitsAndUnitPriorities)
    {
        ExpectLimits({-1, -1, -1, -1, -1, -1, -1, -1});
        for (int band = 0; band != 8; ++band)
        {
            EXPECT_EQ(Table.Count(band), 0);
            EXPECT_FLOAT_EQ(Table.m_fPrio[band], 1.0f);
        }
        EXPECT_EQ(Table.Find(0), -1);
        EXPECT_FALSE(Table.Exists(0));
        EXPECT_NO_THROW(Table.Verify());
    }

    TEST_F(RH4DistCheck, SingletonPromotesFromBandSevenToZeroWithoutMinusOneIndex)
    {
        const int occupancy[8]{0, 0, 0, 0, 0, 0, 0, 1};
        Seed(occupancy);
        for (int band = 6; band >= 0; --band)
        {
            ASSERT_EQ(Table.Promote(0), 0);
            ASSERT_EQ(Table.Get(0), Actions[0]->GetRef());
            EXPECT_EQ(Table.GetSectionNr(0), band);
            for (int i = 0; i != 8; ++i)
            {
                EXPECT_EQ(Table.m_aLimits[i], i < band ? -1 : 0);
                EXPECT_FLOAT_EQ(Table.m_fPrio[i], i >= band && i < 7 ? 1.0f : Priority(i));
            }
            EXPECT_EQ(Table.Count(7), 1);
            EXPECT_EQ(Table.GetOtherObj(), Reference->GetRef());
        }
        EXPECT_TRUE(Calls.empty());
        EXPECT_THROW(Table.Promote(0), std::runtime_error);
        ExpectOrder({0});
        ExpectLimits({0, 0, 0, 0, 0, 0, 0, 0});
    }

    TEST_F(RH4DistCheck, PromoteUsesSlotAfterPreviousLimitAndResetsOnlyDestinationPriority)
    {
        const int occupancy[8]{2, 0, 1, 0, 2, 0, 1, 2};
        Seed(occupancy);
        ASSERT_EQ(Table.Promote(4), 3);
        ExpectOrder({0, 1, 2, 4, 3, 5, 6, 7});
        ExpectLimits({1, 1, 2, 3, 4, 4, 5, 7});
        ExpectPriorities(3);
        EXPECT_TRUE(Calls.empty());
    }

    TEST_F(RH4DistCheck, DemoteSwapsToCurrentUpperLimitAndCallsMovedActionAfterBoundaryChange)
    {
        const int occupancy[8]{2, 0, 1, 0, 2, 0, 1, 2};
        Seed(occupancy);
        ASSERT_EQ(Table.Demote(3), 4);
        ExpectOrder({0, 1, 2, 4, 3, 5, 6, 7});
        ExpectLimits({1, 1, 2, 2, 3, 4, 5, 7});
        ExpectPriorities();
        ASSERT_EQ(Calls.size(), 1u);
        EXPECT_EQ(Calls[0].Action, Actions[3]->GetRef());
        EXPECT_EQ(Calls[0].Target, Reference);
        EXPECT_EQ(Calls[0].Index, 4);
        EXPECT_EQ(Calls[0].Section, 5);
        for (int i = 0; i != 8; ++i)
            EXPECT_EQ(Calls[0].Limits[i], Table.m_aLimits[i]);
    }

    TEST_F(RH4DistCheck, SingletonDemotesThroughAllEightBandsWithoutTouchingEarlierEmptyBoundaries)
    {
        const int occupancy[8]{1, 0, 0, 0, 0, 0, 0, 0};
        Seed(occupancy);
        for (int band = 1; band != 8; ++band)
        {
            ASSERT_EQ(Table.Demote(0), 0);
            EXPECT_EQ(Table.GetSectionNr(0), band);
            for (int i = 0; i != 8; ++i)
                EXPECT_EQ(Table.m_aLimits[i], i < band ? -1 : 0);
            ASSERT_EQ(Calls.size(), static_cast<size_t>(band));
            EXPECT_EQ(Calls.back().Action, Actions[0]->GetRef());
            EXPECT_EQ(Calls.back().Target, Reference);
            EXPECT_EQ(Calls.back().Section, band);
            ExpectPriorities();
        }
        EXPECT_THROW(Table.Demote(0), std::runtime_error);
        EXPECT_EQ(Calls.size(), 7u);
    }

    TEST_F(RH4DistCheck, RemoveTraversesDemoteChainBeforeLastSwapWithExactSparseResult)
    {
        const int occupancy[8]{2, 0, 1, 0, 2, 0, 1, 2};
        Seed(occupancy);
        Table.Remove(1);
        ExpectOrder({0, 2, 4, 3, 5, 7, 6});
        ExpectLimits({0, 0, 1, 1, 3, 3, 4, 6});
        ExpectPriorities();
        EXPECT_FALSE(Table.Exists(Actions[1]->GetRef()));
        ASSERT_EQ(Calls.size(), 7u);
        const int callbackIndices[7]{1, 1, 2, 2, 4, 4, 5};
        for (int i = 0; i != 7; ++i)
        {
            EXPECT_EQ(Calls[i].Action, Actions[1]->GetRef());
            EXPECT_EQ(Calls[i].Target, Reference);
            EXPECT_EQ(Calls[i].Index, callbackIndices[i]);
            EXPECT_EQ(Calls[i].Section, i + 1);
            EXPECT_EQ(Calls[i].Limits[7], 7);
        }
    }

    TEST_F(RH4DistCheck, RemoveFromLastBandUsesLastEntryAndDoesNotNotifyAnyAction)
    {
        const int occupancy[8]{1, 0, 0, 0, 0, 0, 0, 3};
        Seed(occupancy);
        Table.Remove(1);
        ExpectOrder({0, 3, 2});
        ExpectLimits({0, 0, 0, 0, 0, 0, 0, 2});
        EXPECT_TRUE(Calls.empty());
        ExpectPriorities();
    }

    TEST_F(RH4DistCheck, RemovingOnlyEntryCollapsesEveryTrailingEqualBoundaryWithoutCallbacks)
    {
        for (int band = 0; band != 8; ++band)
        {
            int occupancy[8]{};
            occupancy[band] = 1;
            Seed(occupancy);
            Table.Remove(0);
            ExpectOrder({});
            ExpectLimits({-1, -1, -1, -1, -1, -1, -1, -1});
            EXPECT_TRUE(Calls.empty());
            EXPECT_FALSE(Table.Exists(Actions[0]->GetRef()));
            ExpectPriorities();
        }
    }

    TEST_F(RH4DistCheck, RemoveThenReaddAndPromoteRoundTripPreservesSurvivorBands)
    {
        const int occupancy[8]{1, 1, 1, 1, 1, 1, 1, 1};
        for (int removed = 0; removed != 8; ++removed)
        {
            Seed(occupancy);
            Table.Remove(removed);
            EXPECT_EQ(Calls.size(), static_cast<size_t>(7 - removed));
            ASSERT_EQ(Table.Add(Actions[removed]->GetRef()), 7);
            int index = 7;
            for (int band = 7; band > removed; --band)
                index = Table.Promote(index);
            int bands[16]{0, 1, 2, 3, 4, 5, 6, 7};
            ExpectMembership(bands, 8);
            EXPECT_EQ(Table.GetSectionNr(index), removed);
            EXPECT_EQ(Calls.size(), static_cast<size_t>(7 - removed));
        }
    }

    TEST_F(RH4DistCheck, ExhaustivePromotePreservesMembershipForAllThreeToTheEightOccupancies)
    {
        CheckAllOccupancies(0);
    }

    TEST_F(RH4DistCheck, ExhaustiveDemotePreservesMembershipAndNotifiesExactlyOnce)
    {
        CheckAllOccupancies(1);
    }

    TEST_F(RH4DistCheck, ExhaustiveRemovePreservesAllSurvivorBandsAndExactCallbackChain)
    {
        CheckAllOccupancies(2);
    }

    TEST_F(RH4DistCheck, RemovingAllReferencesInMixedOrderMaintainsBandsUntilAllLimitsCollapse)
    {
        const int occupancy[8]{2, 2, 2, 2, 2, 2, 2, 2};
        Seed(occupancy);
        int bands[16]{0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7};
        for (int step = 0; step != 16; ++step)
        {
            const int selected = (step * 7) % 16;
            const auto ref = Actions[selected]->GetRef();
            const int index = Table.Find(ref);
            ASSERT_GE(index, 0);
            const int lastBand = Table.GetSectionNr(Table.Count(7) - 1);
            const int remainingBands = lastBand - bands[selected] + 1;
            const int expectedCalls = index == Table.Count(7) - 1 ? 0
                : (remainingBands < 7 - bands[selected] ? remainingBands : 7 - bands[selected]);
            Calls.clear();
            Table.Remove(index);
            ASSERT_EQ(Calls.size(), static_cast<size_t>(expectedCalls));
            for (const auto& call : Calls)
                EXPECT_EQ(call.Action, ref);
            bands[selected] = -1;
            ExpectMembership(bands, 16);
            if (::testing::Test::HasFatalFailure())
                return;
        }
        ExpectLimits({-1, -1, -1, -1, -1, -1, -1, -1});
        ExpectPriorities();
    }

    TEST_F(RH4DistCheck, AddAppendsToBandSevenAndResetsOnlyItsPriority)
    {
        const int occupancy[8]{1, 0, 1, 0, 0, 0, 0, 0};
        Seed(occupancy);
        EnsureActions(3);
        ASSERT_EQ(Table.Add(Actions[2]->GetRef()), 2);
        ExpectOrder({0, 1, 2});
        ExpectLimits({0, 0, 1, 1, 1, 1, 1, 2});
        ExpectPriorities(7);
        EXPECT_TRUE(Calls.empty());
    }

    TEST_F(RH4DistCheck, DemoteWithoutReferenceDoesNotIssueLeaveNotification)
    {
        const int occupancy[8]{0, 1, 0, 0, 0, 0, 0, 0};
        Seed(occupancy);
        Table.SetOtherObj(0);
        ASSERT_EQ(Table.Demote(0), 0);
        ExpectLimits({-1, -1, 0, 0, 0, 0, 0, 0});
        EXPECT_TRUE(Calls.empty());
        EXPECT_EQ(Actions[0]->m_NearObjects.Count(), 1u);
        ExpectPriorities();
    }

    TEST_F(RH4DistCheck, DuplicateAddAssertsWithoutChangingLimitsReferencesOrPriorities)
    {
        const int occupancy[8]{0, 1, 0, 0, 1, 0, 0, 1};
        Seed(occupancy);
        EXPECT_THROW(Table.Add(Actions[1]->GetRef()), std::runtime_error);
        ExpectOrder({0, 1, 2});
        ExpectLimits({-1, 0, 0, 0, 1, 1, 1, 2});
        ExpectPriorities();
        EXPECT_TRUE(Calls.empty());
    }

    TEST_F(RH4DistCheck, CapacityAllows1024RealEventReferencesRejectsOverflowAndReusesRemovedSlot)
    {
        EnsureActions(1025);
        for (int i = 0; i != 1024; ++i)
            ASSERT_EQ(Table.Add(Actions[i]->GetRef()), i);
        ExpectLimits({-1, -1, -1, -1, -1, -1, -1, 1023});
        EXPECT_THROW(Table.Add(Actions[1024]->GetRef()), std::runtime_error);
        ASSERT_EQ(Table.Count(7), 1024);
        for (int i = 0; i != 1024; ++i)
        {
            EXPECT_EQ(Table.Get(i), Actions[i]->GetRef());
            EXPECT_EQ(Table.GetSectionNr(i), 7);
        }
        Table.Remove(1023);
        EXPECT_FALSE(Table.Exists(Actions[1023]->GetRef()));
        ASSERT_EQ(Table.Add(Actions[1024]->GetRef()), 1023);
        EXPECT_EQ(Table.Get(1023), Actions[1024]->GetRef());
        EXPECT_TRUE(Calls.empty());
        EXPECT_EQ(Table.Count(7), 1024);
    }

    TEST_F(RH4DistCheck, UpdateSingleObjectPromotesAcrossSparseBandsAtStrictNativeDistanceThresholds)
    {
        const int occupancy[8]{0, 0, 0, 0, 0, 0, 0, 1};
        struct DistanceCase { float Distance; int Band; };
        const DistanceCase cases[]{{0.0f, 0}, {499.0f, 0}, {500.0f, 1}, {999.0f, 1},
            {1000.0f, 2}, {1999.0f, 2}, {2000.0f, 3}, {4000.0f, 4},
            {8000.0f, 5}, {16000.0f, 6}, {32000.0f, 7}, {64000.0f, 7}};
        Reference->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
        for (const auto& sample : cases)
        {
            SCOPED_TRACE(sample.Distance);
            Seed(occupancy);
            Owner->BaseGeom()->m_vPos = ZVector3(100.0f + sample.Distance, 200.0f, 300.0f);
            ASSERT_NO_THROW(Table.UpdateSingleObject(Actions[0]->GetRef()));
            ExpectOrder({0});
            EXPECT_EQ(Table.GetSectionNr(0), sample.Band);
            for (int band = 0; band != 8; ++band)
            {
                EXPECT_EQ(Table.m_aLimits[band], band < sample.Band ? -1 : 0);
                EXPECT_FLOAT_EQ(Table.m_fPrio[band], band >= sample.Band && band < 7 ? 1.0f : Priority(band));
            }
            EXPECT_TRUE(Calls.empty());
        }
    }

    TEST_F(RH4DistCheck, UpdateSingleObjectDoesNotDemoteAnActionThatMovesFartherAway)
    {
        const int occupancy[8]{1, 0, 0, 0, 0, 0, 0, 0};
        Seed(occupancy);
        Owner->BaseGeom()->m_vPos = ZVector3(100000.0f, 0.0f, 0.0f);
        Table.UpdateSingleObject(Actions[0]->GetRef());
        ExpectLimits({0, 0, 0, 0, 0, 0, 0, 0});
        ExpectPriorities();
        EXPECT_TRUE(Calls.empty());
    }

    TEST_F(RH4DistCheck, UpdateSectionDemotesSwappedInEntriesAndDoesNotRepeatDemoteCallbacks)
    {
        const int occupancy[8]{0, 2, 0, 0, 0, 0, 0, 0};
        Seed(occupancy);
        Owner->BaseGeom()->m_vPos = ZVector3(2000.0f, 0.0f, 0.0f);
        float origin[3]{};
        Table.UpdateSection(1, origin);
        ExpectOrder({1, 0});
        ExpectLimits({-1, -1, 1, 1, 1, 1, 1, 1});
        ExpectPriorities();
        ASSERT_EQ(Calls.size(), 2u);
        EXPECT_EQ(Calls[0].Action, Actions[0]->GetRef());
        EXPECT_EQ(Calls[0].Index, 1);
        EXPECT_EQ(Calls[1].Action, Actions[1]->GetRef());
        EXPECT_EQ(Calls[1].Index, 0);
        for (const auto& call : Calls)
        {
            EXPECT_EQ(call.Target, Reference);
            EXPECT_EQ(call.Section, 2);
        }
    }

    TEST_F(RH4DistCheck, UpdateSectionRetainsBothExactDistanceBoundaries)
    {
        const int occupancy[8]{0, 1, 0, 0, 0, 0, 0, 0};
        struct DistanceCase { float Distance; int Band; };
        const DistanceCase cases[]{{499.0f, 0}, {500.0f, 1}, {1000.0f, 1}, {1001.0f, 2}};
        for (const auto& sample : cases)
        {
            SCOPED_TRACE(sample.Distance);
            Seed(occupancy);
            Owner->BaseGeom()->m_vPos = ZVector3(sample.Distance, 0.0f, 0.0f);
            float origin[3]{};
            Table.UpdateSection(1, origin);
            ExpectOrder({0});
            EXPECT_EQ(Table.GetSectionNr(0), sample.Band);
            EXPECT_EQ(Calls.size(), sample.Band == 2 ? 1u : 0u);
            for (int band = 0; band != 8; ++band)
                EXPECT_EQ(Table.m_aLimits[band], band < sample.Band ? -1 : 0);
            ExpectPriorities(sample.Band == 0 ? 0 : -1);
        }
    }

    TEST_F(RH4DistCheck, UpdateSectionPromotesOnlyOneBandWithoutCallingActionFrameUpdate)
    {
        const int occupancy[8]{0, 0, 0, 2, 0, 0, 0, 0};
        Seed(occupancy);
        float origin[3]{};
        Table.UpdateSection(3, origin);
        ExpectOrder({0, 1});
        ExpectLimits({-1, -1, 1, 1, 1, 1, 1, 1});
        ExpectPriorities(2);
        EXPECT_TRUE(Calls.empty());
    }

    TEST_F(RH4DistCheck, ActionShowPromotesRealControllerEvaluatorSingletonFromBandSevenToZero)
    {
        EnsureActions(1);
        auto* controllerOwner = MakeGeom<ZLIST>("RH4DistController");
        Controller = ZUniMemory::New<ZActionController>();
        Controller->InitBaseConRout(&ZActionController::ZActionController_Producer.m_Data);
        Controller->m_pBaseGeom = controllerOwner;
        Controller->Init();
        ASSERT_EQ(ZActionController::GetCurrentController(false), Controller);
        Controller->Add(Actions[0]);
        Controller->AddEvaluator(Reference->GetRef());
        ASSERT_EQ(Controller->m_iEvaluators, 1);
        auto* evaluator = Controller->m_apDistCheck[0];
        ASSERT_NE(evaluator, nullptr);
        ASSERT_EQ(evaluator->GetSectionNr(0), 7);
        Actions[0]->m_bIsMaster = true;
        Actions[0]->m_lActionControl |= 1u;
        ASSERT_NO_THROW(Actions[0]->Show());
        EXPECT_EQ(Actions[0]->m_lActionControl & 1u, 0u);
        EXPECT_EQ(evaluator->Count(7), 1);
        EXPECT_EQ(evaluator->Get(0), Actions[0]->GetRef());
        EXPECT_EQ(evaluator->GetSectionNr(0), 0);
        for (int band = 0; band != 8; ++band)
        {
            EXPECT_EQ(evaluator->m_aLimits[band], 0);
            EXPECT_FLOAT_EQ(evaluator->m_fPrio[band], 1.0f);
        }
        EXPECT_EQ(Controller->m_DistCheck.GetSectionNr(0), 7);
        EXPECT_TRUE(Calls.empty());
        Actions[0]->m_bIsMaster = false;
    }
}
