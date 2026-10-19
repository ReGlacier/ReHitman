#include <Glacier/ScriptEngine/ZScriptC.h>
#include <Glacier/ScriptEngine/Globals.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/EventBase/ZScheduledScript.h>
#include <Glacier/EventBase/ZScheduledUpdate.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/ZMessageResolver.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>
#include <type_traits>
#include <vector>

using namespace Glacier;

namespace
{
    static_assert(sizeof(ZScriptC) == 0x38);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZScriptC>);
    static_assert(!std::is_abstract_v<ZScriptC>);

    template <typename T>
    struct RegistrationSavedGlobal
    {
        explicit RegistrationSavedGlobal(T& slot) : Slot(slot), Previous(slot) {}
        ~RegistrationSavedGlobal() { Slot = Previous; }
        T& Slot;
        T Previous;
    };

    void ExpectPcScriptMetadata(const ZROUTCLASSINFO& info)
    {
        // PC metadata init 0x740370; alias registrations 0x7403B0 / 0x7403D0.
        EXPECT_EQ(info.Size(), 0x38u);
        EXPECT_EQ(info.RoutCases(), 0x1230u);
        EXPECT_EQ(info.m_lPrio, 0);
        EXPECT_STREQ(info.ClassInfoName(), "ZGEOM_ScriptC");
        EXPECT_STREQ(info.RoutName(), "ScriptC");
        EXPECT_STREQ(info.m_szGeomName, "ZGEOM");
    }

    class ScriptCRegistrationTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            lScriptLoadedCount = 0;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DirectRef = 0;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 16384, 4096, 8192);
            EngineData().GetEventScheduler();
            BaselineEventRefs = ZEventBuffer::Instance().m_EventRefs->Count();
            BaselineEventCount = EngineData().m_EventList.m_NumberOfEvents;
        }

        void TearDown() override
        {
            for (auto* event : Events)
            {
                // Registered cases include both frame and scheduler activity.
                event->m_lRoutCases &= ~0x1018u;
                event->ChangeEventActivity();
                event->Delete();
            }
            if (Owner)
            {
                EXPECT_EQ(Owner->FindEvent("ScriptC"), nullptr);
                auto* base = Owner->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Owner);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), BaselineEventRefs);
            EXPECT_EQ(EngineData().m_EventList.m_NumberOfEvents, BaselineEventCount);
            EngineFixture::TearDown();
            for (const auto& saved : ResolverIds)
                saved.Resolver->m_MessageID = saved.Id;
        }

        ZBaseConRout* Create(const char* alias)
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (event)
                Events.push_back(event);
            return event;
        }

        ZGEOM* MakeOwner()
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            Owner = ZUniMemory::New<ZGROUP>("ScriptC registration owner", base);
            Owner->m_pGroupFirst = nullptr;
            Owner->m_pGroupLast = nullptr;
            Owner->m_NrAttachGeom = 0;
            return Owner;
        }

        RegistrationSavedGlobal<ZGeomBuffer*> SavedGeomBuffer{ZGeomBuffer::m_Instance};
        RegistrationSavedGlobal<ZEventBuffer*> SavedEventBuffer{ZEventBuffer::m_Instance};
        RegistrationSavedGlobal<ZGeomEventListBuffers*> SavedGeomLists{ZGeomEventList::m_pGeomEventListBuffers};
        RegistrationSavedGlobal<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        RegistrationSavedGlobal<const char*> SavedGeomName{g_pGeomName};
        RegistrationSavedGlobal<ZBaseGeom*> SavedBaseGeom{g_pBaseGeom};
        RegistrationSavedGlobal<ZScheduledUpdate*> SavedScheduler{ZScheduledUpdate::s_pScheduler};
        RegistrationSavedGlobal<uint32_t> SavedLoadCount{lScriptLoadedCount};
        RegistrationSavedGlobal<ZEventBase::EStatus> SavedStatus{ZEventBase::m_DefaultStatus};
        RegistrationSavedGlobal<bool> SavedCreationLock{ZEventBase::m_LockCreation};
        RegistrationSavedGlobal<uint32_t> SavedDirectRef{ZEventBase::m_DirectRef};
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
        std::vector<ZBaseConRout*> Events;
        ZGROUP* Owner = nullptr;
        uint32_t BaselineEventRefs = 0;
        uint32_t BaselineEventCount = 0;
    };
}

TEST(ScriptCRegistration, BothAliasesHaveExactPcMetadataAndTheSameCreator)
{
    auto& factory = ZBaseConRout::GetFactory();
    const auto* qualified = factory.Find("ZGEOM_ScriptC");
    const auto* plain = factory.Find("ScriptC");
    ASSERT_NE(qualified, nullptr);
    ASSERT_NE(plain, nullptr);
    EXPECT_EQ(qualified, &ZScriptC::ZScriptC_Producer.m_Data);
    EXPECT_EQ(plain, &ZScriptC::ZScriptC_Producer2.m_Data);
    EXPECT_NE(qualified, plain);
    ASSERT_NE(qualified->m_pCreator, nullptr);
    EXPECT_EQ(qualified->m_pCreator, plain->m_pCreator);
    EXPECT_STREQ(qualified->m_ProducerId, "ZGEOM_ScriptC");
    EXPECT_STREQ(plain->m_ProducerId, "ScriptC");
    ExpectPcScriptMetadata(*qualified);
    ExpectPcScriptMetadata(*plain);
    EXPECT_STREQ(ZScriptC::Name, "ScriptC");
    EXPECT_STREQ(ZScriptC::Info.Name, "ScriptC");
    EXPECT_EQ(ZScriptC::Info.Super, &ZEventBase::Info);
}

TEST_F(ScriptCRegistrationTest, BothFactoryAliasesConstructRealScriptCEvents)
{
    const char* aliases[] = {"ZGEOM_ScriptC", "ScriptC"};
    for (const char* alias : aliases)
    {
        SCOPED_TRACE(alias);
        auto* event = Create(alias);
        ASSERT_NE(event, nullptr);
        auto* script = dynamic_cast<ZScriptC*>(event);
        ASSERT_NE(script, nullptr);
        ASSERT_NE(script->GetRoutClassInfo(), nullptr);
        EXPECT_EQ(script->GetRoutClassInfo(), ZBaseConRout::GetFactory().Find(alias));
        ExpectPcScriptMetadata(*script->GetRoutClassInfo());
        EXPECT_STREQ(script->EventName(), "ScriptC");
        EXPECT_EQ(script->m_lRoutCases, 0x1230u);
        EXPECT_EQ(&script->GetProperties(), &ZScriptC::Info);
        EXPECT_EQ(script->m_pScriptCreator, nullptr);
        EXPECT_EQ(script->m_pStoredDataBlock, nullptr);
        EXPECT_EQ(script->m_pBaseGeom, nullptr);
        EXPECT_EQ(script->m_pScheduleEvent, nullptr);
        EXPECT_NE(script->GetRef(), 0u);
        EXPECT_EQ(ZEventBase::RefToPtr(script->GetRef()), script);
    }
}

TEST_F(ScriptCRegistrationTest, GeomAddEventAttachesScriptCAndCreatesScriptSchedulerNode)
{
    auto* owner = MakeOwner();
    ASSERT_NE(owner, nullptr);
    ASSERT_TRUE(owner->BaseGeom()->Active());
    EXPECT_EQ(owner->FindEvent("ScriptC"), nullptr);
    // Advance through Init, but not Init2, which removes a script with no loaded state.
    ZEventBase::m_DefaultStatus = ZEventBase::STATUS_Init;
    auto* event = owner->AddEvent("ScriptC");
    if (event)
        Events.push_back(event);
    ASSERT_NE(event, nullptr);
    auto* script = dynamic_cast<ZScriptC*>(event);
    ASSERT_NE(script, nullptr);
    EXPECT_EQ(owner->FindEvent("ScriptC"), script);
    EXPECT_EQ(script->m_pBaseGeom, owner);
    EXPECT_EQ(script->m_Status, ZEventBase::STATUS_Init);
    EXPECT_EQ(script->m_lRoutCases, 0x1230u);
    EXPECT_EQ(script->m_lEventLists & 0x1018u, 0x1010u);
    ASSERT_NE(script->GetRoutClassInfo(), nullptr);
    EXPECT_EQ(script->GetRoutClassInfo(), ZBaseConRout::GetFactory().Find("ScriptC"));
    ExpectPcScriptMetadata(*script->GetRoutClassInfo());
    EXPECT_EQ(&script->GetProperties(), &ZScriptC::Info);
    EXPECT_EQ(ZEventBase::RefToPtr(script->GetRef()), script);
    EXPECT_EQ(EngineData().m_EventList.m_NumberOfEvents, BaselineEventCount + 1);
    auto* thread = dynamic_cast<ZScheduledScript*>(script->m_pScheduleEvent);
    ASSERT_NE(thread, nullptr);
    EXPECT_EQ(thread->m_rEvent, script->GetRef());
    EXPECT_EQ(thread->GetUserData(), nullptr);
    EXPECT_EQ(thread->GetPriority(), 0u);
    ASSERT_NE(EngineData().m_pScheduledUpdate, nullptr);
    EXPECT_EQ(ZScheduledUpdate::s_pScheduler, EngineData().m_pScheduledUpdate);
    EXPECT_EQ(EngineData().m_pScheduledUpdate->m_pRunningThreads[0].Exists(thread), 1u);
}
