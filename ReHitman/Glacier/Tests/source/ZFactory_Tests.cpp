#include <Glacier/Runtime/ZFactory.h>
#include <Glacier/EventBase/ZBaseConRout.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GUI/XMLInterface/System/ZAddResourcesFrontend.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Filesystem/ZSysFileWintel.h>
#include <Glacier/ZSetZDefine.h>
#include <Glacier/ZStartAnim.h>
#include <Glacier/ZSTL/CHUNK.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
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
    TestClassInfo classInfo{ 42 };

    ZFactoryProducer<UIntFactoryBase, UIntFactoryDerived> producer(0x1234, classInfo);

    auto* found = UIntFactoryBase::GetFactory().Find(0x1234);
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->m_ProducerId, 0x1234u);
    EXPECT_EQ(found->Value, 42);

    UIntFactoryBase* created = UIntFactoryBase::GetFactory().Create(0x1234);

    ASSERT_NE(created, nullptr);
    EXPECT_EQ(created->CreatedFromValue, 42);
    EXPECT_NE(dynamic_cast<UIntFactoryDerived*>(created), nullptr);

    delete created;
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
