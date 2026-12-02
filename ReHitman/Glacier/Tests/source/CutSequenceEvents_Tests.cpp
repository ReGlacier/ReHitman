#include <Glacier/EventBase/CutSequenceEvents.h>
#include <Glacier/EventBase/CCutSequenceList.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <stdexcept>
#include <type_traits>

namespace
{
    using namespace Glacier;

    struct CutSequenceEventsTest : Tests::EngineFixture
    {
        ZEventBuffer EventBuffer{512};
    };

    struct CutSequenceResolverTest : Tests::EngineFixture
    {
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 12, 4096, 1024, 4096);
        }
        void TearDown() override
        {
            while (Count)
                Objects[--Count]->GetGeom()->Delete();
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }
        ZBaseGeom* Object(const char* name)
        {
            auto* object = EngineData().m_pGeomBuffer->AllocGeom(name, ZSTDOBJ::m_TypeId, nullptr);
            Objects[Count++] = object;
            return object;
        }
        ZBaseGeom* Objects[12]{};
        unsigned Count = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };

    template <class T>
    struct EventScope
    {
        explicit EventScope(const char* factoryName)
        {
            Value = ZUniMemory::New<T>();
            Value->InitBaseConRout(ZBaseConRout::GetFactory().Find(factoryName));
        }
        ~EventScope() { ZUniMemory::Delete(Value); }
        T* operator->() const { return Value; }
        T* Value;
    };

    struct CommandProbe : CCutSequenceCommand
    {
        ZBaseGeom* FindObjectByName(REFTAB* objects, REFTAB* secondary, const char* name) override
        {
            ++NameLookups;
            Objects = objects;
            Secondary = secondary;
            Name = name;
            return nullptr;
        }
        ZBaseGeom* FindObjectByRef(REFTAB* objects, ZREF reference) override
        {
            ++ReferenceLookups;
            Objects = objects;
            Reference = reference;
            return nullptr;
        }
        int NameLookups = 0;
        int ReferenceLookups = 0;
        REFTAB* Objects = nullptr;
        REFTAB* Secondary = nullptr;
        const char* Name = nullptr;
        ZREF Reference = 0;
    };

    struct HideProbe : CCutSequenceShowHide
    {
        ZBaseGeom* FindObjectByName(REFTAB*, REFTAB*, const char* name) override
        {
            ++NameLookups;
            Name = name;
            return nullptr;
        }
        ZBaseGeom* FindObjectByRef(REFTAB*, ZREF reference) override
        {
            ++ReferenceLookups;
            Reference = reference;
            return nullptr;
        }
        int NameLookups = 0;
        int ReferenceLookups = 0;
        const char* Name = nullptr;
        ZREF Reference = 0;
    };

    unsigned Count(const RTP::ZPropertyInfo& info)
    {
        unsigned count = 0;
        for (auto* node = info.First; node; node = node->m_Next)
        {
            EXPECT_EQ(node->m_Name, nullptr);
            ++count;
        }
        return count;
    }
}

static_assert(std::is_base_of_v<CCutSequenceCommand, CExternCutSequenceCommand>);
static_assert(std::is_base_of_v<CCutSequenceEvent, CCutsequenceShowSubtitle>);
static_assert(std::is_base_of_v<CCutSequenceEvent, CCutSequenceShowHide>);

TEST(CutSequenceEventProperties, PcChainsAndInheritance)
{
    EXPECT_EQ(CCutSequenceEvent::Info.Super, &ZEventBase::Info);
    EXPECT_EQ(CCutSequenceCommand::Info.Super, &CCutSequenceEvent::Info);
    EXPECT_EQ(CCutSequenceShowHide::Info.Super, &CCutSequenceEvent::Info);
    EXPECT_EQ(CCutsequenceShowSubtitle::Info.Super, &CCutSequenceEvent::Info);
    // PC flattens this derived class's property chain, omitting the time field.
    EXPECT_EQ(CExternCutSequenceCommand::Info.Super, &ZEventBase::Info);
    EXPECT_EQ(Count(CCutSequenceEvent::Info), 1u);
    EXPECT_EQ(Count(CCutSequenceCommand::Info), 5u);
    EXPECT_EQ(Count(CCutSequenceShowHide::Info), 3u);
    EXPECT_EQ(Count(CCutsequenceShowSubtitle::Info), 2u);
    EXPECT_EQ(Count(CExternCutSequenceCommand::Info), 6u);
    EXPECT_EQ(Count(ZCutSeqDeleteObj::Info), 1u);
    EXPECT_EQ(Count(ZCutSeqBlood::Info), 0u);
    EXPECT_EQ(Count(ZCutPushSceneOnKeyStart::Info), 1u);
    EXPECT_EQ(CCutSequenceEvent::Info.First->m_Filter, 3u);
}

TEST(CutSequenceEventProperties, CommandFieldOrderMatchesPc)
{
    auto* message = reinterpret_cast<RTP::ZDataProperty<ZMsg>*>(CCutSequenceCommand::Info.First);
    EXPECT_EQ(message->m_VirtualTable, &RTP::VirtualTables::Data_ZMsg);
    EXPECT_EQ(message->m_Offset, CLASS_PROPERTY(CCutSequenceCommand, m_Command));
    auto* object = reinterpret_cast<RTP::ZDataProperty<ZGEOMREF>*>(message->m_Node.m_Next);
    EXPECT_EQ(object->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
    EXPECT_EQ(object->m_Offset, CLASS_PROPERTY(CCutSequenceCommand, m_rObject));
    auto* name = reinterpret_cast<RTP::ZDataProperty<ZRTString>*>(object->m_Node.m_Next);
    EXPECT_EQ(name->m_Offset, CLASS_PROPERTY(CCutSequenceCommand, m_sObject));
    auto* variable = reinterpret_cast<RTP::ZDataProperty<ZRTString>*>(name->m_Node.m_Next);
    EXPECT_EQ(variable->m_Offset, CLASS_PROPERTY(CCutSequenceCommand, m_sSceneVariable));
    auto* data = reinterpret_cast<RTP::ZDataProperty<int32_t>*>(variable->m_Node.m_Next);
    EXPECT_EQ(data->m_Offset, CLASS_PROPERTY(CCutSequenceCommand, m_iData));
    EXPECT_EQ(data->m_Node.m_Next, nullptr);
}

TEST(CutSequenceEventFactories, AliasesAndPcScheduling)
{
    const char* names[]{"CutSequenceCommand", "ExternCutSequenceCommand", "CutSequenceShowHide",
        "CutsequenceShowSubtitle", "CutSeqDeleteObject", "CutSeqBlood", "PushSceneOnKeyStart"};
    const char* aliases[]{"ZLIST_CutSequenceCommand", "ZLIST_ExternCutSequenceCommand", "ZLIST_CutSequenceShowHide",
        "ZLIST_CutsequenceShowSubtitle", "ZGEOM_CutSeqDeleteObject", "ZGEOM_CutSeqBlood", "ZGEOM_PushSceneOnKeyStart"};
    const uint32_t cases[]{0, 0, 0, 0, 0x20, 0x220, 0x10};
    const uint32_t sizes[]{0x4C, 0x50, 0x44, 0x40, 0x34, 0x30, 0x34};
    for (unsigned i = 0; i < 7; ++i)
    {
        auto* info = ZBaseConRout::GetFactory().Find(names[i]);
        auto* alias = ZBaseConRout::GetFactory().Find(aliases[i]);
        ASSERT_NE(info, nullptr);
        ASSERT_NE(alias, nullptr);
        EXPECT_EQ(info->RoutCases(), cases[i]);
        EXPECT_EQ(info->m_lPrio, i < 4 ? 1 : 0);
        EXPECT_EQ(info->Size(), sizes[i]);
        EXPECT_EQ(alias->RoutCases(), cases[i]);
        EXPECT_EQ(alias->Size(), sizes[i]);
    }
}

TEST_F(CutSequenceEventsTest, EditorCommandAlwaysAssertsThroughBaseInterface)
{
    EventScope<CCutSequenceCommand> event("CutSequenceCommand");
    ZEventBase* base = event.Value;
    EXPECT_THROW(base->EditorCommand(0, nullptr), std::runtime_error);
    int payload = 17;
    EXPECT_THROW(base->EditorCommand(0xFFFF, &payload), std::runtime_error);
    EXPECT_EQ(payload, 17);
}

TEST_F(CutSequenceEventsTest, TimeAndPriorityUsePcValues)
{
    EventScope<CCutSequenceCommand> event("CutSequenceCommand");
    event->SetTime(-1);
    EXPECT_EQ(event->GetTime(), -1);
    event->SetTime(175);
    EXPECT_EQ(event->GetTime(), 175);
    EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_AboveNormal);
}

TEST_F(CutSequenceEventsTest, CommandReferenceTakesPrecedenceOverName)
{
    EventScope<CommandProbe> event("CutSequenceCommand");
    REFTAB objects(4, 4);
    REFTAB secondary(4, 0);
    event->m_rObject.m_Value = 42;
    event->m_sObject = "ignored";
    event->m_sSceneVariable = "ignored";
    event->Run(&objects, &secondary);
    EXPECT_EQ(event->ReferenceLookups, 1);
    EXPECT_EQ(event->Reference, 42u);
    EXPECT_EQ(event->Objects, &objects);
    EXPECT_EQ(event->NameLookups, 0);
}

TEST_F(CutSequenceEventsTest, CommandNameUsesBothObjectTables)
{
    EventScope<CommandProbe> event("CutSequenceCommand");
    REFTAB objects(4, 4);
    REFTAB secondary(4, 0);
    event->m_rObject.m_Value = 0;
    event->m_sObject = "Guard";
    event->m_sSceneVariable = "ignored";
    event->Run(&objects, &secondary);
    EXPECT_EQ(event->ReferenceLookups, 0);
    EXPECT_EQ(event->NameLookups, 1);
    EXPECT_EQ(event->Objects, &objects);
    EXPECT_EQ(event->Secondary, &secondary);
    EXPECT_STREQ(event->Name, "Guard");
}

TEST_F(CutSequenceEventsTest, ShowHideDistinguishesNullFromEmptyName)
{
    EventScope<HideProbe> event("CutSequenceShowHide");
    event->m_rObject.m_Value = 0;
    event->Run(nullptr, nullptr);
    EXPECT_EQ(event->NameLookups, 0);
    event->m_sObject = "";
    event->Run(nullptr, nullptr);
    EXPECT_EQ(event->NameLookups, 1);
    EXPECT_STREQ(event->Name, "");
    event->m_rObject.m_Value = 19;
    event->Run(nullptr, nullptr);
    EXPECT_EQ(event->ReferenceLookups, 1);
    EXPECT_EQ(event->Reference, 19u);
    EXPECT_EQ(event->NameLookups, 1);
}

TEST_F(CutSequenceResolverTest, NameLookupKeepsLastPrimaryMatchAndIgnoresSecondary)
{
    auto* first = Object("Guard");
    auto* last = Object("GUARD");
    auto* secondary = Object("guard");
    ASSERT_NE(first, nullptr);
    ASSERT_NE(last, nullptr);
    ASSERT_NE(secondary, nullptr);
    REFTAB primaryTable(4, 4);
    REFTAB secondaryTable(4, 4);
    primaryTable.Add(first->GetRef());
    primaryTable.Add(last->GetRef());
    secondaryTable.Add(secondary->GetRef());
    EventScope<CCutSequenceCommand> event("CutSequenceCommand");
    event->m_pCutSequenceObjects = nullptr;
    EXPECT_EQ(event->FindObjectByName(&primaryTable, &secondaryTable, "gUaRd"), last);
}

TEST_F(CutSequenceResolverTest, SecondaryNameLookupRejectsTemplates)
{
    auto* visible = Object("Guard");
    auto* objectTemplate = Object("Guard");
    ASSERT_NE(visible, nullptr);
    ASSERT_NE(objectTemplate, nullptr);
    objectTemplate->SetControlDirect(0x400, 0);
    REFTAB secondary(4, 4);
    secondary.Add(visible->GetRef());
    secondary.Add(objectTemplate->GetRef());
    EventScope<CCutSequenceCommand> event("CutSequenceCommand");
    event->m_pCutSequenceObjects = nullptr;
    EXPECT_EQ(event->FindObjectByName(nullptr, &secondary, "Guard"), visible);
    EXPECT_EQ(event->FindObjectByName(nullptr, &secondary, "Missing"), nullptr);
}

TEST_F(CutSequenceResolverTest, ReferenceLookupMapsOriginalToCloneAndFallsBackToOriginal)
{
    auto* original = Object("Original");
    auto* clone = Object("Clone");
    ASSERT_NE(original, nullptr);
    ASSERT_NE(clone, nullptr);
    REFTAB mappings(4, 4);
    auto* mapping = reinterpret_cast<CCutSequenceList::ObjectData*>(mappings.Add(clone->GetRef()));
    constexpr ZREF sentinelRef = 0x12345678;
    auto* sentinel = reinterpret_cast<CCutSequenceList::ObjectData*>(mappings.Add(sentinelRef));
    *sentinel = {2, 3, 4, 5};
    *mapping = {0, 1, original->GetRef(), 0};
    auto* record = reinterpret_cast<CCutSequenceList::ObjectRecord*>(mappings.Find(clone->GetRef()));
    ASSERT_NE(record, nullptr);
    EXPECT_EQ(record->m_Ref, clone->GetRef());
    EXPECT_EQ(record->m_Data.m_Original, original->GetRef());
    EXPECT_EQ(record->m_Data.m_Users, 1u);
    auto* nextRecord = reinterpret_cast<CCutSequenceList::ObjectRecord*>(mappings.Find(sentinelRef));
    ASSERT_NE(nextRecord, nullptr);
    EXPECT_EQ(nextRecord->m_Ref, sentinelRef);
    EXPECT_EQ(nextRecord->m_Data.m_KeepEndPosition, 2u);
    EXPECT_EQ(nextRecord->m_Data.m_WasInactive, 5u);
    EventScope<CCutSequenceCommand> event("CutSequenceCommand");
    event->m_pCutSequenceObjects = nullptr;
    EXPECT_EQ(event->FindObjectByRef(&mappings, original->GetRef()), clone);
    EXPECT_EQ(event->FindObjectByRef(nullptr, original->GetRef()), original);
}

TEST_F(CutSequenceEventsTest, DeleteObjectCommandOnlyWritesMatchingMessage)
{
    EventScope<ZCutSeqDeleteObj> event("CutSeqDeleteObject");
    event->m_msgDeleteObject = 123;
    event->m_bDeleteObject = true;
    bool value = false;
    EXPECT_EQ(event->Command(122, &value), 0);
    EXPECT_FALSE(value);
    EXPECT_EQ(event->Command(123, &value), 0);
    EXPECT_TRUE(value);
    event->m_bDeleteObject = false;
    EXPECT_EQ(event->Command(123, &value), 0);
    EXPECT_FALSE(value);
}
