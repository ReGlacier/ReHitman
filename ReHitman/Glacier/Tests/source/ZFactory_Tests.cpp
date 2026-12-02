#include <Glacier/Runtime/ZFactory.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/EventBase/ZBaseConRout.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/EventBase/ZRelayMessageList.h>
#include <Glacier/EventBase/ZSelectNotify.h>
#include <Glacier/GUI/XMLInterface/System/ZAddResourcesBriefing.h>
#include <Glacier/GUI/XMLInterface/System/ZAddResourcesFrontend.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Filesystem/ZSysFileWintel.h>
#include <Glacier/ZSetZDefine.h>
#include <Glacier/ZStartAnim.h>
#include <Glacier/ZParamAnim.h>
#include <Glacier/Animation/ZVertAnim.h>
#include <Glacier/Geom/ZVideoPlayer.h>
#include <Glacier/ZSTL/CHUNK.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <iterator>
#include <type_traits>

using namespace Glacier;

namespace
{
    struct TestClassInfo
    {
        int Value{};
    };

    struct PlacementCreator
    {
        struct Create
        {
            template <typename TDerived>
            static TDerived* Do(const TestClassInfo& classInfo)
            {
                auto* instance = new TDerived();
                instance->CreatedFromValue = classInfo.Value;
                return instance;
            }
        };
    };

    struct UIntFactoryBase
    {
        DECLARE_FACTORY(TestClassInfo, uint32_t, PlacementCreator);

        virtual ~UIntFactoryBase() = default;

        static ZFactory<UIntFactoryBase>& GetFactory()
        {
            return Factory;
        }

        static ZFactory<UIntFactoryBase> Factory;
        int CreatedFromValue{};
    };

    ZFactory<UIntFactoryBase> UIntFactoryBase::Factory{};

    struct UIntFactoryDerived final : UIntFactoryBase
    {
    };

    struct ScopedUIntFactoryProducer final : ZFactoryProducer<UIntFactoryBase, UIntFactoryDerived>
    {
        using ZFactoryProducer<UIntFactoryBase, UIntFactoryDerived>::ZFactoryProducer;

        ~ScopedUIntFactoryProducer()
        {
            // Native producers live for the process; this test-owned producer must unlink before destruction.
            auto** entry = &UIntFactoryBase::GetFactory().GetData(m_Data.m_ProducerId);
            while (*entry && *entry != &m_Data)
                entry = &(*entry)->m_pNext;
            if (*entry)
                *entry = m_Data.m_pNext;
        }
    };

    struct StringFactoryBase
    {
        DECLARE_FACTORY(TestClassInfo, const char*, PlacementCreator);

        virtual ~StringFactoryBase() = default;

        static ZFactory<StringFactoryBase>& GetFactory()
        {
            return Factory;
        }

        static ZFactory<StringFactoryBase> Factory;
        int CreatedFromValue{};
    };

    ZFactory<StringFactoryBase> StringFactoryBase::Factory{};

    struct StringFactoryDerived final : StringFactoryBase
    {
    };
}

TEST(ZFactory, ProducerRegistersDataAndCreatesByUIntId)
{
    auto& factory = UIntFactoryBase::GetFactory();
    ASSERT_EQ(factory.Find(0x1234), nullptr);

    {
        TestClassInfo classInfo{ 42 };
        ScopedUIntFactoryProducer producer(0x1234, classInfo);

        auto* found = factory.Find(0x1234);
        ASSERT_NE(found, nullptr);
        EXPECT_EQ(found, &producer.m_Data);
        EXPECT_EQ(found->m_ProducerId, 0x1234u);
        EXPECT_EQ(found->Value, 42);

        UIntFactoryBase* created = factory.Create(0x1234);

        ASSERT_NE(created, nullptr);
        EXPECT_EQ(created->CreatedFromValue, 42);
        EXPECT_NE(dynamic_cast<UIntFactoryDerived*>(created), nullptr);

        delete created;
    }

    EXPECT_EQ(factory.Find(0x1234), nullptr);
}

TEST(ZFactory, ReturnsNullForUnknownProducer)
{
    ZFactory<UIntFactoryBase> factory;

    EXPECT_EQ(factory.Find(0xFFFF), nullptr);
    EXPECT_EQ(factory.Create(0xFFFF), nullptr);
}

TEST(ZFactory, RegistersAddResourcesFrontendUnderBothOriginalNames)
{
    auto& factory = ZBaseConRout::GetFactory();
    auto* qualified = factory.Find("ZGROUP_ZAddResourcesFrontend");
    auto* shortName = factory.Find("ZAddResourcesFrontend");

    ASSERT_NE(qualified, nullptr);
    ASSERT_NE(shortName, nullptr);
    EXPECT_STREQ(qualified->ClassInfoName(), "ZGROUP_ZAddResourcesFrontend");
    EXPECT_STREQ(qualified->RoutName(), "ZAddResourcesFrontend");
    EXPECT_STREQ(qualified->m_szGeomName, "ZGROUP");
    EXPECT_EQ(qualified->Size(), 0x30u);
    EXPECT_EQ(qualified->m_lPrio, 1);
    EXPECT_EQ(qualified->RoutCases(), 0u);
    EXPECT_EQ(shortName->Size(), qualified->Size());
}

using ZAddResourcesFrontendFactoryTest = Tests::EngineFixture;

TEST_F(ZAddResourcesFrontendFactoryTest, LoaderFindsAddResourcesFrontendClassInfoExport)
{
    ZSysFileWintel files;
    CHUNK classInfos(0, nullptr, 0);
    files.LoadDllExports("Glacier.dlc", &classInfos, nullptr);

    bool found = false;
    for (CHUNKDATA* data = classInfos.DataFirst; data; data = data->Next)
    {
        const char* name = reinterpret_cast<const char*>(data->Data);
        const char* at = std::strchr(name, '@');
        ASSERT_NE(at, nullptr);
        ASSERT_GT(at - name, 10);
        EXPECT_EQ(std::strncmp(at - 10, "_ClassInfo", 10), 0);

        if (std::strstr(name, "ZGROUP_ZAddResourcesFrontend_ClassInfo"))
            found = true;
    }

    EXPECT_TRUE(found);
}

TEST_F(ZAddResourcesFrontendFactoryTest, CreatesAddResourcesFrontendWithOriginalProperties)
{
    ZEventBuffer eventBuffer(0x400);
    ZBaseConRout* event = ZBaseConRout::GetFactory().Create("ZAddResourcesFrontend");

    ASSERT_NE(event, nullptr);
    auto* frontend = dynamic_cast<ZAddResourcesFrontend*>(event);
    ASSERT_NE(frontend, nullptr);
    EXPECT_EQ(&frontend->GetProperties(), &ZAddResourcesFrontend::Info);
    EXPECT_EQ(frontend->GetRoutClassInfo()->Size(), sizeof(ZAddResourcesFrontend));

    event->Delete();
}

TEST(ZFactory, RegistersAddResourcesBriefingUnderBothOriginalNames)
{
    auto& factory = ZBaseConRout::GetFactory();
    auto* qualified = factory.Find("ZGROUP_ZAddResourcesBriefing");
    auto* shortName = factory.Find("ZAddResourcesBriefing");

    ASSERT_NE(qualified, nullptr);
    ASSERT_NE(shortName, nullptr);
    EXPECT_STREQ(qualified->ClassInfoName(), "ZGROUP_ZAddResourcesBriefing");
    EXPECT_STREQ(qualified->RoutName(), "ZAddResourcesBriefing");
    EXPECT_STREQ(qualified->m_szGeomName, "ZGROUP");
    EXPECT_EQ(qualified->Size(), 0x30u);
    EXPECT_EQ(qualified->m_lPrio, 1);
    EXPECT_EQ(qualified->RoutCases(), 0u);
    EXPECT_EQ(shortName->Size(), qualified->Size());
}

using ZAddResourcesBriefingFactoryTest = Tests::EngineFixture;

TEST_F(ZAddResourcesBriefingFactoryTest, LoaderFindsAddResourcesBriefingClassInfoExport)
{
    ZSysFileWintel files;
    CHUNK classInfos(0, nullptr, 0);
    files.LoadDllExports("Glacier.dlc", &classInfos, nullptr);

    bool found = false;
    for (CHUNKDATA* data = classInfos.DataFirst; data; data = data->Next)
    {
        const char* name = reinterpret_cast<const char*>(data->Data);
        const char* at = std::strchr(name, '@');
        ASSERT_NE(at, nullptr);
        ASSERT_GT(at - name, 10);
        EXPECT_EQ(std::strncmp(at - 10, "_ClassInfo", 10), 0);

        if (std::strstr(name, "ZGROUP_ZAddResourcesBriefing_ClassInfo"))
            found = true;
    }

    EXPECT_TRUE(found);
}

TEST(ZFactory, RegistersRelayMessageListUnderBothOriginalNames)
{
    auto& factory = ZBaseConRout::GetFactory();
    auto* qualified = factory.Find("ZGEOM_RelayMessageList");
    auto* shortName = factory.Find("RelayMessageList");

    ASSERT_NE(qualified, nullptr);
    ASSERT_NE(shortName, nullptr);
    EXPECT_STREQ(qualified->ClassInfoName(), "ZGEOM_RelayMessageList");
    EXPECT_STREQ(qualified->RoutName(), "RelayMessageList");
    EXPECT_STREQ(qualified->m_szGeomName, "ZGEOM");
    EXPECT_EQ(qualified->Size(), 0x58u);
    EXPECT_EQ(qualified->m_lPrio, 0);
    EXPECT_EQ(qualified->RoutCases(), 32u);
    EXPECT_EQ(shortName->Size(), qualified->Size());
}

using ZRelayMessageListFactoryTest = Tests::EngineFixture;

TEST_F(ZRelayMessageListFactoryTest, CreatesRelayMessageListWithOriginalProperties)
{
    ZEventBuffer eventBuffer(0x400);
    ZBaseConRout* event = ZBaseConRout::GetFactory().Create("RelayMessageList");

    ASSERT_NE(event, nullptr);
    auto* relay = dynamic_cast<ZRelayMessageList*>(event);
    ASSERT_NE(relay, nullptr);
    EXPECT_EQ(&relay->GetProperties(), &ZRelayMessageList::Info);
    EXPECT_EQ(relay->GetRoutClassInfo()->Size(), sizeof(ZRelayMessageList));
    EXPECT_EQ(relay->m_MessageID, 0);
    EXPECT_EQ(relay->m_Message, 0);
    EXPECT_EQ(relay->m_Objects.Count(), 0);
    EXPECT_FLOAT_EQ(relay->m_fDelay, 0.0f);
    EXPECT_FLOAT_EQ(relay->m_fStartTime, 0.0f);

    event->Delete();
}

TEST_F(ZRelayMessageListFactoryTest, InfoMatchesPcRtti)
{
    EXPECT_EQ(ZRelayMessageList::Info.Super, &ZEventBase::Info);
    EXPECT_EQ(ZRelayMessageList::Info.Name, nullptr);

    const RTP::cNode* node = ZRelayMessageList::Info.First;
    const unsigned int expectedFilters[] = {1, 1, 1, 1, 2};
    for (unsigned int filter : expectedFilters)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Filter, filter);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST_F(ZRelayMessageListFactoryTest, CopyDataCopiesMessagesObjectsAndTiming)
{
    ZEventBuffer eventBuffer(0x400);
    ZBaseConRout* sourceEvent = ZBaseConRout::GetFactory().Create("RelayMessageList");
    ZBaseConRout* targetEvent = ZBaseConRout::GetFactory().Create("RelayMessageList");
    ASSERT_NE(sourceEvent, nullptr);
    ASSERT_NE(targetEvent, nullptr);

    auto* source = static_cast<ZRelayMessageList*>(sourceEvent);
    auto* target = static_cast<ZRelayMessageList*>(targetEvent);

    source->m_MessageID = 0x1234;
    source->m_Message = 0x5678;
    source->m_Objects.Add(0x11111111);
    source->m_Objects.Add(0x22222222);
    source->m_fDelay = 1.5f;
    source->m_fStartTime = 2.5f;

    target->CopyData(source);

    EXPECT_EQ(target->m_MessageID, 0x1234);
    EXPECT_EQ(target->m_Message, 0x5678);
    EXPECT_EQ(target->m_Objects.Count(), 2);
    EXPECT_FLOAT_EQ(target->m_fDelay, 1.5f);
    EXPECT_FLOAT_EQ(target->m_fStartTime, 2.5f);

    sourceEvent->Delete();
    targetEvent->Delete();
}

TEST_F(ZRelayMessageListFactoryTest, CommandIgnoresNonMatchingMessage)
{
    ZEventBuffer eventBuffer(0x400);
    ZBaseConRout* event = ZBaseConRout::GetFactory().Create("RelayMessageList");
    ASSERT_NE(event, nullptr);

    auto* relay = static_cast<ZRelayMessageList*>(event);
    relay->m_MessageID = 0x1234;
    relay->m_Message = 0x5678;

    EXPECT_EQ(relay->Command(0x9999, nullptr), 0);
    EXPECT_FLOAT_EQ(relay->m_fStartTime, 0.0f);

    event->Delete();
}

TEST_F(ZRelayMessageListFactoryTest, CommandWithMatchingMessageAndNoDelayRelaysImmediately)
{
    ZEventBuffer eventBuffer(0x400);
    ZBaseConRout* event = ZBaseConRout::GetFactory().Create("RelayMessageList");
    ASSERT_NE(event, nullptr);

    auto* relay = static_cast<ZRelayMessageList*>(event);
    relay->m_MessageID = 0x1234;
    relay->m_Message = 0x5678;
    relay->m_fDelay = 0.0f;

    EXPECT_EQ(relay->Command(0x1234, nullptr), 0);
    EXPECT_FLOAT_EQ(relay->m_fStartTime, 0.0f);

    event->Delete();
}

TEST_F(ZRelayMessageListFactoryTest, CommandWithDelayStartsFrameUpdate)
{
    ZEventBuffer eventBuffer(0x400);
    ZBaseConRout* event = ZBaseConRout::GetFactory().Create("RelayMessageList");
    ASSERT_NE(event, nullptr);

    auto* relay = static_cast<ZRelayMessageList*>(event);
    relay->m_MessageID = 0x1234;
    relay->m_Message = 0x5678;
    relay->m_fDelay = 1.0f;

    EXPECT_EQ(relay->Command(0x1234, nullptr), 0);
    EXPECT_NE(relay->m_lRoutCases & 0x10u, 0u);
    EXPECT_FLOAT_EQ(relay->m_fStartTime, static_cast<float>(g_pSysInterface->FrameTime.secs) / 1024.0f);

    event->Delete();
}

TEST(ZFactory, RegistersSelectNotifyUnderBothOriginalNames)
{
    auto& factory = ZBaseConRout::GetFactory();
    auto* qualified = factory.Find("ZLIST_SelectNotify");
    auto* shortName = factory.Find("SelectNotify");

    ASSERT_NE(qualified, nullptr);
    ASSERT_NE(shortName, nullptr);
    EXPECT_STREQ(qualified->ClassInfoName(), "ZLIST_SelectNotify");
    EXPECT_STREQ(qualified->RoutName(), "SelectNotify");
    EXPECT_STREQ(qualified->m_szGeomName, "ZLIST");
    EXPECT_EQ(qualified->Size(), 0x48u);
    EXPECT_EQ(qualified->m_lPrio, 10);
    EXPECT_EQ(qualified->RoutCases(), 48u);
    EXPECT_EQ(shortName->Size(), qualified->Size());
}

using ZSelectNotifyFactoryTest = Tests::EngineFixture;

TEST_F(ZSelectNotifyFactoryTest, CreatesSelectNotifyWithOriginalProperties)
{
    ZEventBuffer eventBuffer(0x400);
    ZBaseConRout* event = ZBaseConRout::GetFactory().Create("SelectNotify");

    ASSERT_NE(event, nullptr);
    auto* notify = dynamic_cast<ZSelectNotify*>(event);
    ASSERT_NE(notify, nullptr);
    EXPECT_EQ(&notify->GetProperties(), &ZSelectNotify::Info);
    EXPECT_EQ(notify->GetRoutClassInfo()->Size(), sizeof(ZSelectNotify));
    EXPECT_EQ(notify->GetEventPriority(), ZEventBase::PRIORITY_High);
    EXPECT_EQ(notify->m_rCameraControlList, 0u);
    EXPECT_EQ(notify->m_rCameraControl, 0u);
    EXPECT_EQ(notify->m_msgCamFollowGeom, 0);
    EXPECT_EQ(notify->m_iSelectedIndex, 0);
    EXPECT_EQ(notify->m_msgChoiceMade, 0);
    EXPECT_EQ(notify->m_rLastSelected.m_Value, 0u);

    event->Delete();
}

TEST_F(ZSelectNotifyFactoryTest, InfoMatchesPcRtti)
{
    EXPECT_EQ(ZSelectNotify::Info.Super, &ZEventBase::Info);
    EXPECT_EQ(ZSelectNotify::Info.Name, nullptr);

    const RTP::cNode* node = ZSelectNotify::Info.First;
    const unsigned int expectedFilters[] = {2, 2};
    for (unsigned int filter : expectedFilters)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Filter, filter);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST_F(ZSelectNotifyFactoryTest, InitReadsSceneComAndRegistersMessages)
{
    ZEventBuffer eventBuffer(0x400);
    ZBaseConRout* event = ZBaseConRout::GetFactory().Create("SelectNotify");
    ASSERT_NE(event, nullptr);

    auto* notify = static_cast<ZSelectNotify*>(event);
    EngineData().GetSceneCom()->SetVal("CameraControlList", 0x1234);
    EngineData().GetSceneCom()->SetVal("CameraControl", 0x5678);

    notify->Init();

    EXPECT_EQ(notify->m_rCameraControlList, 0x1234u);
    EXPECT_EQ(notify->m_rCameraControl, 0x5678u);
    EXPECT_NE(notify->m_msgCamFollowGeom, 0);
    EXPECT_EQ(notify->m_iSelectedIndex, 100000);
    EXPECT_NE(notify->m_msgChoiceMade, 0);
    EXPECT_EQ(notify->m_rLastSelected.m_Value, 0u);

    event->Delete();
}

TEST_F(ZSelectNotifyFactoryTest, CommandWithChoiceMadeSetsSelectedIndex)
{
    ZEventBuffer eventBuffer(0x400);
    ZBaseConRout* event = ZBaseConRout::GetFactory().Create("SelectNotify");
    ASSERT_NE(event, nullptr);

    auto* notify = static_cast<ZSelectNotify*>(event);
    notify->m_msgChoiceMade = 0x1234;
    notify->m_iSelectedIndex = 0;

    EXPECT_EQ(notify->Command(0x1234, reinterpret_cast<ZDATA>(static_cast<uintptr_t>(7))), 0);
    EXPECT_EQ(notify->m_iSelectedIndex, 7);

    EXPECT_EQ(notify->Command(0x9999, reinterpret_cast<ZDATA>(static_cast<uintptr_t>(9))), 0);
    EXPECT_EQ(notify->m_iSelectedIndex, 7);

    event->Delete();
}

TEST_F(ZAddResourcesBriefingFactoryTest, CreatesAddResourcesBriefingWithOriginalProperties)
{
    ZEventBuffer eventBuffer(0x400);
    ZBaseConRout* event = ZBaseConRout::GetFactory().Create("ZAddResourcesBriefing");

    ASSERT_NE(event, nullptr);
    auto* briefing = dynamic_cast<ZAddResourcesBriefing*>(event);
    ASSERT_NE(briefing, nullptr);
    EXPECT_EQ(&briefing->GetProperties(), &ZAddResourcesBriefing::Info);
    EXPECT_EQ(briefing->GetRoutClassInfo()->Size(), sizeof(ZAddResourcesBriefing));
    EXPECT_EQ(briefing->GetEventPriority(), ZEventBase::PRIORITY_AboveNormal);

    event->Delete();
}

TEST_F(ZAddResourcesFrontendFactoryTest, CreatesSetZDefineWithOriginalMetadataAndProperties)
{
    ZEventBuffer eventBuffer(0x400);
    auto& factory = ZBaseConRout::GetFactory();
    auto* qualified = factory.Find("ZGEOM_ZSetZDefine");
    auto* shortName = factory.Find("ZSetZDefine");

    ASSERT_NE(qualified, nullptr);
    ASSERT_NE(shortName, nullptr);
    EXPECT_STREQ(qualified->ClassInfoName(), "ZGEOM_ZSetZDefine");
    EXPECT_STREQ(qualified->RoutName(), "ZSetZDefine");
    EXPECT_STREQ(qualified->m_szGeomName, "ZGEOM");
    EXPECT_EQ(qualified->Size(), sizeof(ZSetZDefine));
    EXPECT_EQ(qualified->RoutCases(), 0x200u);
    EXPECT_EQ(qualified->m_lPrio, 0);

    ZBaseConRout* event = factory.Create("ZSetZDefine");
    ASSERT_NE(event, nullptr);
    auto* setZDefine = dynamic_cast<ZSetZDefine*>(event);
    ASSERT_NE(setZDefine, nullptr);
    EXPECT_EQ(&setZDefine->GetProperties(), &ZSetZDefine::Properties());
    EXPECT_EQ(ZSetZDefine::Info.Super, &ZEventBase::Info);
    ASSERT_NE(ZSetZDefine::Info.First, nullptr);
    EXPECT_STREQ(ZSetZDefine::Info.First->m_Name, "m_bUseParent");
    ASSERT_NE(ZSetZDefine::Info.First->m_Next, nullptr);
    EXPECT_STREQ(ZSetZDefine::Info.First->m_Next->m_Name, "m_pszOptionalName");
    EXPECT_EQ(ZSetZDefine::Info.First->m_Next->m_Next, nullptr);

    event->Delete();
}

TEST_F(ZAddResourcesFrontendFactoryTest, CreatesStartAnimWithOriginalMetadataAndProperties)
{
    ZEventBuffer eventBuffer(0x400);
    auto& factory = ZBaseConRout::GetFactory();
    auto* qualified = factory.Find("ZLNKOBJ_StartAnim");
    auto* shortName = factory.Find("StartAnim");

    ASSERT_NE(qualified, nullptr);
    ASSERT_NE(shortName, nullptr);
    EXPECT_STREQ(qualified->ClassInfoName(), "ZLNKOBJ_StartAnim");
    EXPECT_STREQ(qualified->RoutName(), "StartAnim");
    EXPECT_STREQ(qualified->m_szGeomName, "ZLNKOBJ");
    EXPECT_EQ(qualified->Size(), 0x40u);
    EXPECT_EQ(qualified->RoutCases(), 0u);
    EXPECT_EQ(qualified->m_lPrio, 0);

    ZBaseConRout* event = factory.Create("StartAnim");
    ASSERT_NE(event, nullptr);
    auto* startAnim = dynamic_cast<ZStartAnim*>(event);
    ASSERT_NE(startAnim, nullptr);
    EXPECT_EQ(&startAnim->GetProperties(), &ZStartAnim::Properties());
    EXPECT_EQ(ZStartAnim::Info.Super, &ZEventBase::Info);

    const char* propertyNames[] = {
        "m_rStartPos", "m_pszName", "m_bUseAnimHandle", "m_fSpeed"};
    const RTP::cNode* property = ZStartAnim::Info.First;
    for (const char* propertyName : propertyNames)
    {
        ASSERT_NE(property, nullptr);
        EXPECT_STREQ(property->m_Name, propertyName);
        EXPECT_EQ(property->m_Filter, 1u);
        property = property->m_Next;
    }
    EXPECT_EQ(property, nullptr);

    event->Delete();
}

TEST(ZFactory, VertAnimPropertiesMatchPcOrder)
{
    EXPECT_EQ(ZVertAnim::Info.Super, &ZEventBase::Info);
    const char* propertyNames[] = {
        "m_msgActivate", "m_fFrameNr", "m_lFrameStart", "m_lFrameEnd", "m_fFPS",
        "m_bRunOffScreen", "m_bForceUpdate", "m_bDelete", "m_bDeleteEmptyParent",
        "m_bDeactivate", "m_bLoop", "m_bAutoStart", "m_Phase"};
    const uint32_t filters[] = {1, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};

    const RTP::cNode* property = ZVertAnim::Info.First;
    const auto* activate = reinterpret_cast<const RTP::ZDataProperty<ZMsg>*>(property);
    ASSERT_NE(activate, nullptr);
    EXPECT_EQ(activate->m_VirtualTable, &RTP::VirtualTables::Data_ZMsg);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(activate->m_Offset), 0x2Cu);

    for (size_t i = 0; i < std::size(propertyNames); ++i)
    {
        ASSERT_NE(property, nullptr);
        EXPECT_STREQ(property->m_Name, propertyNames[i]);
        EXPECT_EQ(property->m_Filter, filters[i]);
        property = property->m_Next;
    }
    EXPECT_EQ(property, nullptr);
}

TEST(ZFactory, VideoPlayerPropertiesMatchPcTypes)
{
    EXPECT_EQ(ZVideoPlayer::Info.Super, &ZEventBase::Info);

    const uintptr_t offsets[] = {
        0xFCu, 0x100u, 0x101u, 0x104u, 0x108u, 0x10Cu,
        0x110u, 0x114u, 0x118u, 0x11Cu, 0x120u, 0x124u};
    const uint32_t filters[] = {1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};

    const RTP::cNode* property = ZVideoPlayer::Info.First;
    for (size_t i = 0; i < std::size(offsets); ++i)
    {
        ASSERT_NE(property, nullptr);
        EXPECT_EQ(property->m_Name, nullptr);
        EXPECT_EQ(property->m_Filter, filters[i]);

        if (i == 8)
        {
            const auto* target = reinterpret_cast<const RTP::ZDataProperty<ZGEOMREF>*>(property);
            EXPECT_EQ(target->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(target->m_Offset), offsets[i]);
        }
        else if (i == 9)
        {
            const auto* message = reinterpret_cast<const RTP::ZDataProperty<ZMsg>*>(property);
            EXPECT_EQ(message->m_VirtualTable, &RTP::VirtualTables::Data_ZMsg);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(message->m_Offset), offsets[i]);
        }

        property = property->m_Next;
    }
    EXPECT_EQ(property, nullptr);
}

TEST(ZFactory, ParamAnimPropertiesMatchPcOrder)
{
    EXPECT_EQ(ZParamAnim::Info.Super, &ZEventBase::Info);
    const char* propertyNames[] = {
        "m_bDelete", "m_dPauseTime", "m_dStartTime", "m_fStartFrameTime",
        "m_fEndFrameTime", "m_msgActivate", "m_bRunOffScreen", "m_bLoop",
        "m_fFPS", "m_Phase"};
    const uint32_t filters[] = {3, 2, 2, 3, 3, 3, 3, 3, 3, 3};

    const RTP::cNode* property = ZParamAnim::Info.First;
    for (size_t i = 0; i < std::size(propertyNames); ++i)
    {
        ASSERT_NE(property, nullptr);
        EXPECT_STREQ(property->m_Name, propertyNames[i]);
        EXPECT_EQ(property->m_Filter, filters[i]);
        property = property->m_Next;
    }
    EXPECT_EQ(property, nullptr);
}

TEST(ZFactory, XMLGUISystemOverridesOriginalProperties)
{
    using GetPropertiesMethod = const RTP::ZPropertyInfo& (ZXMLGUISystem::*)() const;
    static_assert(std::is_same_v<decltype(&ZXMLGUISystem::GetProperties), GetPropertiesMethod>);

    EXPECT_EQ(&ZXMLGUISystem::Properties(), &ZXMLGUISystem::Info);
    EXPECT_EQ(ZXMLGUISystem::Info.Super, &ZEventBase::Info);

    const RTP::cNode* resources = ZXMLGUISystem::Info.First;
    ASSERT_NE(resources, nullptr);
    EXPECT_STREQ(resources->m_Name, "rResources");
    EXPECT_EQ(resources->m_Filter, 1u);

    const RTP::cNode* font = resources->m_Next;
    ASSERT_NE(font, nullptr);
    EXPECT_STREQ(font->m_Name, "rFont");
    EXPECT_EQ(font->m_Filter, 1u);
    EXPECT_EQ(font->m_Next, nullptr);
}

TEST_F(ZAddResourcesFrontendFactoryTest, DoInitKeepsNewEventAliveAtDefaultStatus)
{
    ZEventBuffer eventBuffer(0x400);
    const ZEventBase::EStatus previousStatus = ZEventBase::m_DefaultStatus;
    ZEventBase::SetPreferedStatus(ZEventBase::STATUS_New);

    ZBaseConRout* event = ZBaseConRout::GetFactory().Create("ZAddResourcesFrontend");
    ASSERT_NE(event, nullptr);

    event->DoInit();

    EXPECT_EQ(event->m_Status, ZEventBase::STATUS_New);
    EXPECT_NE(dynamic_cast<ZAddResourcesFrontend*>(event), nullptr);

    event->Delete();
    ZEventBase::SetPreferedStatus(previousStatus);
}

TEST(ZFactory, HandlesUIntHashBucketCollisions)
{
    ZFactory<UIntFactoryBase> factory;
    TestClassInfo firstInfo{ 1 };
    TestClassInfo secondInfo{ 2 };
    ZFactory<UIntFactoryBase>::ProducerData first(1, &ZFactoryProducer<UIntFactoryBase, UIntFactoryDerived>::Create, firstInfo);
    ZFactory<UIntFactoryBase>::ProducerData second(17, &ZFactoryProducer<UIntFactoryBase, UIntFactoryDerived>::Create, secondInfo);

    ASSERT_TRUE(factory.Add(&first));
    ASSERT_TRUE(factory.Add(&second));

    EXPECT_EQ(factory.Hash(1), 1);
    EXPECT_EQ(factory.Hash(17), 17);
    EXPECT_EQ(factory.Find(1), &first);
    EXPECT_EQ(factory.Find(17), &second);
}

TEST(ZFactory, CreatesByStringIdUsingContentComparison)
{
    ZFactory<StringFactoryBase> factory;
    TestClassInfo classInfo{ 77 };
    ZFactory<StringFactoryBase>::ProducerData producer("TestProducer", &ZFactoryProducer<StringFactoryBase, StringFactoryDerived>::Create, classInfo);
    char equivalentId[] = "TestProducer";

    ASSERT_TRUE(factory.Add(&producer));

    auto* found = factory.Find(equivalentId);
    ASSERT_EQ(found, &producer);
    EXPECT_TRUE(factory.Equals(producer.m_ProducerId, equivalentId));

    StringFactoryBase* created = factory.Create(equivalentId);

    ASSERT_NE(created, nullptr);
    EXPECT_EQ(created->CreatedFromValue, 77);
    EXPECT_NE(dynamic_cast<StringFactoryDerived*>(created), nullptr);

    delete created;
}
