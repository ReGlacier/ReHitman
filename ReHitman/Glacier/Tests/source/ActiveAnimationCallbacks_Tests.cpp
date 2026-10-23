#include <Tests/EngineFixture.h>

#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/IK/ZIKHAND.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/ZSTL/ZPoolAllocLinkSortRefTab.h>
#include <Glacier/ZUniMemory.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>

namespace
{
    using namespace Glacier;
    using Animation::ActiveAnimation;

    template <typename T>
    class SavedCallbackValue
    {
    public:
        explicit SavedCallbackValue(T& value) : Value(value), Previous(value) {}
        ~SavedCallbackValue() { Value = Previous; }

    private:
        T& Value;
        T Previous;
    };

    class ScopedAnimationCallbackPool
    {
    public:
        ScopedAnimationCallbackPool() : Previous(ActiveAnimation::s_AnimationCallbackAllocator)
        {
            // Keep the registered allocator's identity, but do not reset its original
            // backing store (which may contain another fixture's live allocations).
            ActiveAnimation::s_AnimationCallbackAllocator.Reset(Storage.data(),
                static_cast<unsigned int>(Storage.size()), false);
        }

        ~ScopedAnimationCallbackPool()
        {
            EXPECT_EQ(ActiveAnimation::s_AnimationCallbackAllocator.m_iAllocated, 0u);
            ActiveAnimation::s_AnimationCallbackAllocator = Previous;
        }

    private:
        ZPoolAllocator Previous;
        alignas(4) std::array<char, sizeof(ActiveAnimation::s_AnimationCallbackBuffer)> Storage{};
    };

    uint32_t* FirstCallback(ActiveAnimation& animation)
    {
        if (!animation.m_prtCallBacks)
            return nullptr;
        RefRun run{};
        animation.m_prtCallBacks->RunInitNxtRef(&run);
        return animation.m_prtCallBacks->RunNxtRefPtr(&run);
    }

    struct CallbackObservation
    {
        ActiveAnimation* Animation = nullptr;
        float Frame = 0.0f;
        float Delta = 0.0f;
        unsigned int Ref = 0;
        int Remaining = -1;
        unsigned int FirstRef = 0;
        float FirstSort = 0.0f;
        bool TablePresent = false;
        bool Alternate = false;
    };

    class AnimationCallbackOwner final : public ZLNKOBJ
    {
    public:
        using ZLNKOBJ::ZLNKOBJ;

        enum class Action { Observe, Destroy, DestroyNext, Reenter, AddDue, Reject };

        static ActiveAnimation::CallBack_t Callback()
        {
            return static_cast<ActiveAnimation::CallBack_t>(&AnimationCallbackOwner::Observe);
        }

        static ActiveAnimation::CallBack_t AlternateCallback()
        {
            return static_cast<ActiveAnimation::CallBack_t>(&AnimationCallbackOwner::ObserveAlternate);
        }

        bool Observe(ActiveAnimation* animation, float frame, float delta, unsigned int ref)
        {
            return Record(animation, frame, delta, ref, false);
        }

        bool ObserveAlternate(ActiveAnimation* animation, float frame, float delta, unsigned int ref)
        {
            return Record(animation, frame, delta, ref, true);
        }

        std::array<CallbackObservation, 16> Calls{};
        size_t CallCount = 0;
        Action NextAction = Action::Observe;
        unsigned int AddedRef = 0;
        std::uintptr_t ReusedRecord = 0;
        int CountAfterReentry = -1;
        bool TableDestroyedInCallback = false;

    private:
        bool Record(ActiveAnimation* animation, float frame, float delta, unsigned int ref, bool alternate)
        {
            // Bound regressions such as accidental loop duplication instead of hanging.
            if (CallCount == Calls.size())
            {
                ADD_FAILURE() << "Callback traversal did not terminate";
                animation->Destroy(false);
                return true;
            }

            auto& call = Calls[CallCount++];
            call.Animation = animation;
            call.Frame = frame;
            call.Delta = delta;
            call.Ref = ref;
            call.Alternate = alternate;
            call.TablePresent = animation->m_prtCallBacks != nullptr;
            if (call.TablePresent)
            {
                call.Remaining = animation->m_prtCallBacks->Count();
                if (auto* first = FirstCallback(*animation))
                {
                    call.FirstRef = *first;
                    call.FirstSort = animation->m_prtCallBacks->GetSort(first);
                }
            }

            const auto action = NextAction;
            NextAction = Action::Observe;
            switch (action)
            {
            case Action::Destroy:
                animation->Destroy(false);
                TableDestroyedInCallback = animation->m_prtCallBacks == nullptr;
                break;
            case Action::DestroyNext:
                NextAction = Action::Destroy;
                break;
            case Action::Reenter:
                EXPECT_FLOAT_EQ(animation->m_fRemCallBackFrame, animation->frame);
                animation->UpdateCallBacks();
                CountAfterReentry = static_cast<int>(CallCount);
                break;
            case Action::AddDue:
                EXPECT_EQ(call.Remaining, 0);
                animation->AddCallBack(frame, AlternateCallback(), AddedRef,
                    ActiveAnimation::CALL_ONCE, 0);
                // Capture only the address. Never read a consumed callback record:
                // AddCallBack is allowed to overwrite it from the table's free stack.
                ReusedRecord = reinterpret_cast<std::uintptr_t>(FirstCallback(*animation));
                break;
            case Action::Reject:
                return false;
            case Action::Observe:
                break;
            }
            return true;
        }
    };

    class ActiveAnimationCallbacksTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().m_pSoundDll = nullptr;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 32768, 4096, 8192);
            Owner = MakeOwner("callback owner");
            Header.m_Frames = 41;
            Anim().header = &Header;
            Anim().frame = 13.5986f;
            Anim().deltaframe = 1.5986f;
            Anim().endFrame = 7.0f;
        }

        void TearDown() override
        {
            while (OwnerCount)
            {
                auto* object = Owners[--OwnerCount];
                for (auto& animation : object->m_Model->m_ActiveAnims)
                    animation.Destroy(false);
                auto* base = object->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(object);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EXPECT_EQ(ActiveAnimation::s_AnimationCallbackAllocator.m_iAllocated, 0u);
            EngineFixture::TearDown();
        }

        AnimationCallbackOwner* MakeOwner(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* object = ZUniMemory::New<AnimationCallbackOwner>(name, base);
            Owners[OwnerCount++] = object;
            return object;
        }

        ActiveAnimation& Anim() { return Owner->m_Model->m_ActiveAnims[0]; }

        void Add(float sort, unsigned int ref, long type = ActiveAnimation::CALL_ONCE,
            unsigned int target = 0)
        {
            Anim().AddCallBack(sort, AnimationCallbackOwner::Callback(), ref, type, target);
        }

        void ExpectEmpty()
        {
            EXPECT_EQ(Anim().m_prtCallBacks, nullptr);
            EXPECT_EQ(ActiveAnimation::s_AnimationCallbackAllocator.m_iAllocated, 0u);
        }

        SavedCallbackValue<ZGeomBuffer*> SavedBuffer{ZGeomBuffer::m_Instance};
        SavedCallbackValue<ZEventBuffer*> SavedEvents{ZEventBuffer::m_Instance};
        SavedCallbackValue<ZGeomEventListBuffers*> SavedLists{ZGeomEventList::m_pGeomEventListBuffers};
        SavedCallbackValue<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        SavedCallbackValue<const char*> SavedName{g_pGeomName};
        SavedCallbackValue<ZBaseGeom*> SavedBase{g_pBaseGeom};
        ScopedAnimationCallbackPool Pool;
        Animation::Header Header{};
        std::array<AnimationCallbackOwner*, 4> Owners{};
        size_t OwnerCount = 0;
        AnimationCallbackOwner* Owner = nullptr;
    };

    // PC 0x58C190. The live observation was a type-0 sort-12 record still
    // linked at frame 13.5986, with hand item 0x125c already present. It does
    // not by itself establish the complete cause/timing of repeated callbacks.
    TEST_F(ActiveAnimationCallbacksTest, DueOnceIsUnlinkedBeforeInvocationAndDoesNotRepeatNextFrame)
    {
        Add(12.0f, 0x125c);
        ASSERT_NE(Anim().m_prtCallBacks, nullptr);
        EXPECT_EQ(Anim().m_pLnkObj, Owner);
        EXPECT_EQ(Anim().m_prtCallBacks->m_pAllocator, &ActiveAnimation::s_AnimationCallbackAllocator);
        ASSERT_EQ(Anim().m_prtCallBacks->Count(), 1);
        ASSERT_NE(FirstCallback(Anim()), nullptr);
        EXPECT_FLOAT_EQ(Anim().m_prtCallBacks->GetSort(FirstCallback(Anim())), 12.0f);

        Anim().UpdateCallBacks();

        ASSERT_EQ(Owner->CallCount, 1u);
        const auto& call = Owner->Calls[0];
        EXPECT_EQ(call.Animation, &Anim());
        EXPECT_FLOAT_EQ(call.Frame, 13.5986f);
        EXPECT_FLOAT_EQ(call.Delta, 1.5986f);
        EXPECT_EQ(call.Ref, 0x125cu);
        EXPECT_TRUE(call.TablePresent);
        EXPECT_EQ(call.Remaining, 0);
        ExpectEmpty();
        Anim().frame += 1.0f;
        Anim().UpdateCallBacks();
        EXPECT_EQ(Owner->CallCount, 1u);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, MultipleDueEntriesRunInSortOrderAndFutureEntriesDoNotRunEarly)
    {
        Anim().frame = 12.0f;
        Add(20.0f, 20);
        Add(12.0f, 12);
        Add(4.0f, 4);
        Add(16.0f, 16);
        Add(8.0f, 8);

        Anim().UpdateCallBacks();

        ASSERT_EQ(Owner->CallCount, 3u);
        EXPECT_EQ(Owner->Calls[0].Ref, 4u);
        EXPECT_EQ(Owner->Calls[1].Ref, 8u);
        EXPECT_EQ(Owner->Calls[2].Ref, 12u);
        EXPECT_EQ(Owner->Calls[0].Remaining, 4);
        EXPECT_EQ(Owner->Calls[1].Remaining, 3);
        EXPECT_EQ(Owner->Calls[2].Remaining, 2);
        ASSERT_NE(Anim().m_prtCallBacks, nullptr);
        EXPECT_EQ(Anim().m_prtCallBacks->Count(), 2);
        EXPECT_FLOAT_EQ(Anim().m_prtCallBacks->GetSort(FirstCallback(Anim())), 16.0f);

        Anim().frame = 15.0f;
        Anim().UpdateCallBacks();
        EXPECT_EQ(Owner->CallCount, 3u);
        Anim().frame = 16.0f;
        Anim().UpdateCallBacks();
        ASSERT_EQ(Owner->CallCount, 4u);
        EXPECT_EQ(Owner->Calls[3].Ref, 16u);
        Anim().frame = 20.0f;
        Anim().UpdateCallBacks();
        ASSERT_EQ(Owner->CallCount, 5u);
        EXPECT_EQ(Owner->Calls[4].Ref, 20u);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, FutureOnlyTableIsRetainedWithoutInvokingCallbacks)
    {
        Add(20.0f, 20);
        auto* table = Anim().m_prtCallBacks;
        const auto allocated = ActiveAnimation::s_AnimationCallbackAllocator.m_iAllocated;
        Anim().UpdateCallBacks();
        EXPECT_EQ(Owner->CallCount, 0u);
        EXPECT_EQ(Anim().m_prtCallBacks, table);
        EXPECT_EQ(table->Count(), 1);
        EXPECT_EQ(ActiveAnimation::s_AnimationCallbackAllocator.m_iAllocated, allocated);
        EXPECT_FLOAT_EQ(Anim().m_fRemCallBackFrame, Anim().frame);
    }

    TEST_F(ActiveAnimationCallbacksTest, ResolvedCallReferenceInvokesRedirectedRealGeometry)
    {
        auto* target = MakeOwner("callback target");
        const auto targetRef = target->GetRef();
        ASSERT_NE(targetRef, 0u);
        ASSERT_EQ(ZGEOM::RefToPtr(targetRef), target);
        Add(12.0f, Owner->GetRef(), ActiveAnimation::CALL_ONCE, targetRef);

        Anim().UpdateCallBacks();

        EXPECT_EQ(Owner->CallCount, 0u);
        ASSERT_EQ(target->CallCount, 1u);
        EXPECT_EQ(target->Calls[0].Animation, &Anim());
        EXPECT_EQ(target->Calls[0].Ref, Owner->GetRef());
        EXPECT_FLOAT_EQ(target->Calls[0].Frame, Anim().frame);
        EXPECT_FLOAT_EQ(target->Calls[0].Delta, Anim().deltaframe);
        EXPECT_EQ(target->Calls[0].Remaining, 0);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, UnresolvedNonzeroCallReferenceFallsBackToOwner)
    {
        // Derive a stale ref from a real arena allocation, not an invented object.
        auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
        const auto staleRef = EngineData().m_pGeomBuffer->GeomPtrToRef(base);
        base->~ZBaseGeom();
        ASSERT_NE(staleRef, 0u);
        ASSERT_EQ(ZGEOM::RefToPtr(staleRef), nullptr);
        Add(12.0f, 0x125c, ActiveAnimation::CALL_ONCE, staleRef);

        Anim().UpdateCallBacks();

        ASSERT_EQ(Owner->CallCount, 1u);
        EXPECT_EQ(Owner->Calls[0].Ref, 0x125cu);
        EXPECT_EQ(Owner->Calls[0].Remaining, 0);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, CallbackCanDestroyTableWithoutTraversingFreedStorage)
    {
        Add(12.0f, 12);
        Add(13.0f, 13);
        Add(20.0f, 20);
        Owner->NextAction = AnimationCallbackOwner::Action::Destroy;

        EXPECT_NO_THROW(Anim().UpdateCallBacks());

        ASSERT_EQ(Owner->CallCount, 1u);
        EXPECT_EQ(Owner->Calls[0].Remaining, 2);
        EXPECT_TRUE(Owner->TableDestroyedInCallback);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, ReentrantSameFrameUpdateDoesNotInvokeRemainingDueEntriesTwice)
    {
        Add(12.0f, 12);
        Add(13.0f, 13);
        Owner->NextAction = AnimationCallbackOwner::Action::Reenter;

        Anim().UpdateCallBacks();

        EXPECT_EQ(Owner->CountAfterReentry, 1);
        ASSERT_EQ(Owner->CallCount, 2u);
        EXPECT_EQ(Owner->Calls[0].Remaining, 1);
        EXPECT_EQ(Owner->Calls[1].Remaining, 0);
        EXPECT_EQ(Owner->Calls[0].Ref, 12u);
        EXPECT_EQ(Owner->Calls[1].Ref, 13u);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, SameFrameGuardDefersNewCallbackUntilFrameChanges)
    {
        Add(12.0f, 12);
        Anim().UpdateCallBacks();
        ASSERT_EQ(Owner->CallCount, 1u);
        Add(12.0f, 99);
        Anim().UpdateCallBacks();
        EXPECT_EQ(Owner->CallCount, 1u);
        ASSERT_NE(Anim().m_prtCallBacks, nullptr);
        EXPECT_EQ(Anim().m_prtCallBacks->Count(), 1);
        Anim().frame += 1.0f;
        Anim().UpdateCallBacks();
        ASSERT_EQ(Owner->CallCount, 2u);
        EXPECT_EQ(Owner->Calls[1].Ref, 99u);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, CallbackAddedAtTraversalEndReusesConsumedRecordAndRunsInSameUpdate)
    {
        Add(12.0f, 12);
        const auto originalRecord = reinterpret_cast<std::uintptr_t>(FirstCallback(Anim()));
        Owner->AddedRef = 0x125c;
        Owner->NextAction = AnimationCallbackOwner::Action::AddDue;

        Anim().UpdateCallBacks();

        ASSERT_EQ(Owner->CallCount, 2u);
        EXPECT_EQ(Owner->ReusedRecord, originalRecord);
        EXPECT_EQ(Owner->Calls[0].Remaining, 0);
        EXPECT_EQ(Owner->Calls[0].Ref, 12u);
        EXPECT_FALSE(Owner->Calls[0].Alternate);
        EXPECT_EQ(Owner->Calls[1].Ref, 0x125cu);
        EXPECT_TRUE(Owner->Calls[1].Alternate);
        EXPECT_EQ(Owner->Calls[1].Remaining, 0);
        EXPECT_FLOAT_EQ(Owner->Calls[1].Frame, Anim().frame);
        EXPECT_FLOAT_EQ(Owner->Calls[1].Delta, Anim().deltaframe);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, LoopQueuesHeaderPeriodBeforeInvocationAndRetainsMetadataAcrossCycles)
    {
        auto* target = MakeOwner("loop callback target");
        Anim().AddCallBack(12.0f, AnimationCallbackOwner::AlternateCallback(), 0x125c,
            ActiveAnimation::CALL_LOOP_ALWAYS, target->GetRef());
        const float nextSort = static_cast<float>(Header.m_Frames) + Anim().frame - 1.0f;

        Anim().UpdateCallBacks();

        EXPECT_EQ(Owner->CallCount, 0u);
        ASSERT_EQ(target->CallCount, 1u);
        EXPECT_TRUE(target->Calls[0].Alternate);
        EXPECT_EQ(target->Calls[0].Ref, 0x125cu);
        EXPECT_EQ(target->Calls[0].Remaining, 1);
        EXPECT_EQ(target->Calls[0].FirstRef, 0x125cu);
        EXPECT_FLOAT_EQ(target->Calls[0].FirstSort, nextSort);
        ASSERT_NE(Anim().m_prtCallBacks, nullptr);
        EXPECT_EQ(Anim().m_prtCallBacks->Count(), 1);
        EXPECT_FLOAT_EQ(Anim().m_prtCallBacks->GetSort(FirstCallback(Anim())), nextSort);
        EXPECT_NE(nextSort, Anim().endFrame);

        Anim().frame = nextSort - 0.5f;
        Anim().UpdateCallBacks();
        EXPECT_EQ(target->CallCount, 1u);
        Anim().frame = nextSort;
        Anim().deltaframe = 0.5f;
        Anim().UpdateCallBacks();
        ASSERT_EQ(target->CallCount, 2u);
        EXPECT_EQ(Owner->CallCount, 0u);
        EXPECT_TRUE(target->Calls[1].Alternate);
        EXPECT_EQ(target->Calls[1].Ref, 0x125cu);
        EXPECT_FLOAT_EQ(target->Calls[1].Frame, nextSort);
        EXPECT_FLOAT_EQ(target->Calls[1].Delta, 0.5f);
        EXPECT_EQ(target->Calls[1].Remaining, 1);
        const float thirdSort = static_cast<float>(Header.m_Frames) + nextSort - 1.0f;
        EXPECT_FLOAT_EQ(target->Calls[1].FirstSort, thirdSort);

        // Destroy(true) dispatches only the queued copy, proving the ALWAYS bit
        // survived copying as well as the callback, target, ref and LOOP bit.
        Anim().Destroy(true);
        ASSERT_EQ(target->CallCount, 3u);
        EXPECT_TRUE(target->Calls[2].Alternate);
        EXPECT_FLOAT_EQ(target->Calls[2].Frame, thirdSort);
        EXPECT_FLOAT_EQ(target->Calls[2].Delta, -1.0f);
        EXPECT_EQ(target->Calls[2].Ref, 0u);
        EXPECT_EQ(Owner->CallCount, 0u);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, SignedLoopPeriodRestartsTraversalWhenQueuedCopyIsAlreadyDue)
    {
        Header.m_Frames = -3;
        Add(12.0f, 0x125c, ActiveAnimation::CALL_LOOP);
        Owner->NextAction = AnimationCallbackOwner::Action::DestroyNext;

        // The copy sorts before the original. Removing the original leaves the
        // run at its predecessor; advancing reaches the end despite Count()==1.
        // The second invocation must come from restarting traversal. Destroy on
        // that invocation bounds this deliberately nonpositive loop period.
        Anim().UpdateCallBacks();

        ASSERT_EQ(Owner->CallCount, 2u);
        EXPECT_EQ(Owner->Calls[0].Remaining, 1);
        EXPECT_EQ(Owner->Calls[1].Remaining, 1);
        EXPECT_EQ(Owner->Calls[1].Ref, 0x125cu);
        EXPECT_FLOAT_EQ(Owner->Calls[0].FirstSort, Anim().frame - 4.0f);
        EXPECT_FLOAT_EQ(Owner->Calls[1].FirstSort, Anim().frame - 4.0f);
        EXPECT_TRUE(Owner->TableDestroyedInCallback);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, FiredAlwaysCallbackIsNotInvokedAgainByDestroyTrue)
    {
        Add(12.0f, 12, ActiveAnimation::CALL_ALWAYS);
        Add(20.0f, 20);
        Anim().UpdateCallBacks();
        ASSERT_EQ(Owner->CallCount, 1u);
        EXPECT_EQ(Owner->Calls[0].Remaining, 1);
        ASSERT_NE(Anim().m_prtCallBacks, nullptr);

        Anim().Destroy(true);

        EXPECT_EQ(Owner->CallCount, 1u);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, FalseCallbackResultAssertsAfterRecordWasConsumed)
    {
        Add(12.0f, 12);
        Owner->NextAction = AnimationCallbackOwner::Action::Reject;
        try
        {
            Anim().UpdateCallBacks();
            ADD_FAILURE() << "False callback result must assert";
        }
        catch (const std::runtime_error& error)
        {
            EXPECT_NE(std::string(error.what()).find("ZASSERT failed:"), std::string::npos);
        }
        ASSERT_EQ(Owner->CallCount, 1u);
        EXPECT_EQ(Owner->Calls[0].Remaining, 0);
        ASSERT_NE(Anim().m_prtCallBacks, nullptr);
        EXPECT_EQ(Anim().m_prtCallBacks->Count(), 0);
        Anim().Destroy(false);
        ExpectEmpty();
    }

    TEST_F(ActiveAnimationCallbacksTest, AlreadyEmptyRealTableIsReleasedWithoutInvocation)
    {
        Add(20.0f, 20);
        Anim().m_prtCallBacks->DelRefPtr(FirstCallback(Anim()));
        ASSERT_EQ(Anim().m_prtCallBacks->Count(), 0);
        ASSERT_GT(ActiveAnimation::s_AnimationCallbackAllocator.m_iAllocated, 0u);
        Anim().UpdateCallBacks();
        EXPECT_EQ(Owner->CallCount, 0u);
        ExpectEmpty();
    }

    class ZIKHANDSameItemTest : public Tests::EngineFixture
    {
    protected:
        void CheckSameItem(bool ikEnabled)
        {
            // PC 0x51B430: equal nonzero references return before either lookup
            // or owner dereference. Null is intentional only for this proven path.
            SavedCallbackValue<ZGeomBuffer*> savedBuffer{ZGeomBuffer::m_Instance};
            ZGeomBuffer::m_Instance = nullptr;
            for (const unsigned int item : {1u, 0x125cu, 0xffffffffu})
            {
                SCOPED_TRACE(item);
                ZIKHAND hand(31);
                hand.m_HandInfo.m_rItem = item;
                hand.m_HandInfo.m_bIKItemEnabled = ikEnabled;
                hand.m_bEnabled = true;
                hand.m_fTime = 2.5f;
                hand.m_fStartTime = 1.25f;
                hand.m_rGeom = 0x1234;
                hand.m_vItemOffset = ZVector3(3.0f, 5.0f, 7.0f);
                std::array<unsigned char, sizeof(ZIKHAND)> before{};
                std::memcpy(before.data(), &hand, before.size());
                ZREF oldRef = 0;

                EXPECT_NO_THROW(oldRef = hand.AttachItem(nullptr, item));

                EXPECT_EQ(oldRef, item);
                std::array<unsigned char, sizeof(ZIKHAND)> after{};
                std::memcpy(after.data(), &hand, after.size());
                EXPECT_EQ(after, before) << "Same-item attach must preserve all hand state";
            }
        }
    };

    TEST_F(ZIKHANDSameItemTest, EqualNonzeroReferenceIsSilentAndPreservesIKEnabledHand)
    {
        CheckSameItem(true);
    }

    TEST_F(ZIKHANDSameItemTest, EqualNonzeroReferenceIsSilentAndPreservesIKDisabledHand)
    {
        CheckSameItem(false);
    }
}
