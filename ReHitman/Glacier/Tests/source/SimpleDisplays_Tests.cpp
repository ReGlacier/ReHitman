#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Tests/EngineFixture.h>


namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZSimpleDisplay) == 0x80);
    static_assert(sizeof(ZWeaponDisplay) == 0xA8);
    static_assert(sizeof(ZInfoDisplay) == 0x3F24);
    static_assert(sizeof(SInfoRecord) == 0x210);

    class DisplayPropertyInput final : public ISerializerStream
    {
    public:
        DisplayPropertyInput() : ISerializerStream(TYPE_DataOnly, CONTENT_SavedGame) {}
        ~DisplayPropertyInput() override { End(); }
        void Skip() override { ADD_FAILURE(); }
        bool IsSaving() const override { return false; }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override
        {
            EXPECT_EQ(name, nullptr);
            return ZToken::Void;
        }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType type) override { LastType = type; }
        void ExchangeFooter(EPropertyType type) override { EXPECT_EQ(type, LastType); }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float& value) override { value = FloatValue; }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override { value = ReferenceValue; }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool& value) override { value = BoolValue; }

        uint32_t ReferenceValue = 0;
        float FloatValue = 0.0f;
        bool BoolValue = false;
        EPropertyType LastType = PT_RawData;
    };

    template <typename T>
    void ExpectDataProperty(RTP::cNode*& node, T* offset,
        RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, uint32_t filter)
    {
        ASSERT_NE(node, nullptr);
        const auto* property = reinterpret_cast<const RTP::ZDataProperty<T>*>(node);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, filter);
        EXPECT_EQ(property->m_Offset, offset);
        EXPECT_EQ(property->m_VirtualTable, table);
        node = node->m_Next;
    }

    void ExpectTextProperties(RTP::cNode*& node, ZSimpleDisplay& display)
    {
        using Property = RTP::ZVirtualProperty<ZGEOMREF>;
        const Property::GetPMF getter(&ZSimpleDisplay::RejectTextReferenceRead);
        const Property::SetPMF setters[] = {
            &ZSimpleDisplay::SetTextReference, &ZSimpleDisplay::SetTextOutlineReference};
        DisplayPropertyInput stream;
        stream.ReferenceValue = 0x1234;
        for (const auto& setter : setters)
        {
            ASSERT_NE(node, nullptr);
            auto* property = reinterpret_cast<Property*>(node);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 1u);
            ASSERT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_ZGEOMREF);
            EXPECT_EQ(property->m_Get.__pfn, getter.__pfn);
            EXPECT_EQ(property->m_Get.__delta, getter.__delta);
            EXPECT_EQ(property->m_Set.__pfn, setter.__pfn);
            EXPECT_EQ(property->m_Set.__delta, setter.__delta);
            property->m_VirtualTable->Load(property, stream, display);
            EXPECT_EQ(stream.LastType, ISerializerStream::PT_UInt32);
            node = node->m_Next;
        }
        EXPECT_EQ(display.m_rText, stream.ReferenceValue);
        EXPECT_EQ(display.m_rTextOutline, stream.ReferenceValue);
        EXPECT_EQ(node, nullptr);
    }

    const ZROUTCLASSINFO TestDisplayClass("TestDisplay", sizeof(ZInfoDisplay), nullptr,
        "TestDisplay", "ZWINGROUP", 0, 0, nullptr);

    class SimpleDisplaysTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZEventBuffer::m_Instance;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            Buffer = ZUniMemory::New<ZEventBuffer>(0x10000);
            PreviousResources = EngineData().m_pLocaleResources;
            EngineData().m_pLocaleResources = &Resources;
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fActualTime.secs = 0;
            SysInterface().m_fActualTimeDelta = 0.0f;
        }

        void TearDown() override
        {
            EngineData().m_pLocaleResources = PreviousResources;
            ZUniMemory::Delete(Buffer);
            EngineFixture::TearDown();
            ZEventBuffer::m_Instance = PreviousBuffer;
        }

        static void Initialize(ZSimpleDisplay& display)
        {
            display.InitBaseConRout(&TestDisplayClass);
        }

        ResourceCollection Resources;
        ResourceCollection* PreviousResources = nullptr;
        ZEventBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* Buffer = nullptr;
    };

    TEST_F(SimpleDisplaysTest, ConstructorsMatchPcState)
    {
        ZSimpleDisplay simple;
        ZWeaponDisplay weapon;
        ZInfoDisplay info;
        Initialize(simple);
        Initialize(weapon);
        Initialize(info);
        EXPECT_TRUE(simple.m_bAutoFadeout);
        EXPECT_TRUE(simple.AllClear());
        EXPECT_FALSE(simple.m_bShow);
        EXPECT_FALSE(simple.m_bFadingIn);
        EXPECT_FALSE(simple.m_bFadingOut);
        EXPECT_FALSE(simple.m_bClearing);
        EXPECT_EQ(weapon.m_lNumBullets, -1);
        EXPECT_EQ(weapon.m_lNumSpareBullets, -1);
        EXPECT_FALSE(weapon.m_bShowWeapon);
        EXPECT_FALSE(weapon.m_bShowBulletInfo);
        EXPECT_FLOAT_EQ(weapon.m_fItemTextOffset, 0.0f);
        EXPECT_TRUE(info.m_bAddToQueue);
        EXPECT_FALSE(info.m_bIsShowingText);
        EXPECT_TRUE(info.AllClear());
        EXPECT_EQ(info.m_InfoHistory.Count(), 0u);
        for (const auto& time : info.m_InfoHistory.m_SortValues)
            EXPECT_EQ(time.secs, 0);
        EXPECT_EQ(&simple.GetProperties(), &ZSimpleDisplay::Info);
        EXPECT_EQ(simple.GetProperties().First, nullptr);
        EXPECT_EQ(simple.GetProperties().Super, &ZEventBase::Info);
    }

    TEST_F(SimpleDisplaysTest, CopyDataCopiesOnlyPcReferenceSubset)
    {
        ZWeaponDisplay source;
        ZWeaponDisplay destination;
        Initialize(source);
        Initialize(destination);
        source.m_rText = 11;
        source.m_rTextOutline = 12;
        source.m_rSymbol = 13;
        source.m_rBulletInfo = 14;
        source.m_rBulletInfoOutline = 15;
        source.m_rItemFrameLarge = 16;
        destination.m_rSymbol = 91;
        destination.m_lNumBullets = 92;
        destination.CopyData(&source);
        EXPECT_EQ(destination.m_rText, 11u);
        EXPECT_EQ(destination.m_rTextOutline, 12u);
        EXPECT_EQ(destination.m_rBulletInfo, 14u);
        EXPECT_EQ(destination.m_rBulletInfoOutline, 15u);
        EXPECT_EQ(destination.m_rItemFrameLarge, 16u);
        EXPECT_EQ(destination.m_rSymbol, 91u);
        EXPECT_EQ(destination.m_lNumBullets, 92);
        destination.Init();
        EXPECT_EQ(destination.m_rSymbol, 0u);
        EXPECT_EQ(destination.m_rText, 11u);
    }

    TEST_F(SimpleDisplaysTest, ClearWeaponDoesNotErasePendingTextOrActivateUpdates)
    {
        ZWeaponDisplay display;
        Initialize(display);
        display.m_szTargetText = zstring("pending");
        display.m_bShowWeapon = true;
        display.m_bShowBulletInfo = true;
        display.m_fTargetVisibility = 1.0f;
        display.m_fDisplayTime = 9.0f;
        display.m_fShowTime = 7.0f;
        const uint32_t routCases = display.m_lRoutCases;
        display.ClearWeapon();
        EXPECT_TRUE(display.m_bClearing);
        EXPECT_TRUE(display.m_bFadingOut);
        EXPECT_FALSE(display.m_bShowWeapon);
        EXPECT_FALSE(display.m_bShowBulletInfo);
        EXPECT_FLOAT_EQ(display.m_fTargetVisibility, 0.0f);
        EXPECT_FLOAT_EQ(display.m_fShowTime, 0.0f);
        EXPECT_FLOAT_EQ(display.m_fDisplayTime, 9.0f);
        EXPECT_STREQ(display.m_szTargetText.c_str(), "pending");
        EXPECT_EQ(display.m_lRoutCases, routCases);
    }

    TEST_F(SimpleDisplaysTest, FadeOutWaitsUntilStrictlyAfterTwoSeconds)
    {
        ZSimpleDisplay display;
        Initialize(display);
        bool fadingIn = false;
        bool fadingOut = true;
        float duration = 0.0f;
        float startTime = 4.0f;
        float target = 0.0f;
        float visibility = 0.5f;
        SysInterface().m_fActualTimeDelta = 0.1f;
        SysInterface().FrameTime.secs = 6 * 1024;
        EXPECT_TRUE(display.UpdateFades(fadingIn, fadingOut, duration, startTime, target, visibility));
        EXPECT_FLOAT_EQ(visibility, 0.5f);
        EXPECT_TRUE(fadingOut);
        ++SysInterface().FrameTime.secs;
        EXPECT_FALSE(display.UpdateFades(fadingIn, fadingOut, duration, startTime, target, visibility));
        EXPECT_FLOAT_EQ(visibility, 0.0f);
        EXPECT_FALSE(fadingOut);
    }

    TEST_F(SimpleDisplaysTest, DisplayTimeoutUsesFrameClockAndExpiresAtEquality)
    {
        ZSimpleDisplay display;
        Initialize(display);
        bool fadingIn = true;
        bool fadingOut = false;
        float duration = 1.0f;
        float startTime = 4.0f;
        float target = 1.0f;
        float visibility = 0.5f;
        SysInterface().FrameTime.secs = 5 * 1024;
        SysInterface().m_fActualTime.secs = 0;
        EXPECT_TRUE(display.UpdateFades(fadingIn, fadingOut, duration, startTime, target, visibility));
        EXPECT_FLOAT_EQ(duration, 0.0f);
        EXPECT_FALSE(fadingIn);
        EXPECT_TRUE(fadingOut);
        EXPECT_FLOAT_EQ(target, 0.0f);
        EXPECT_FLOAT_EQ(visibility, 0.5f);
    }

    TEST_F(SimpleDisplaysTest, FadeInClampsThenClearsFlagOnFollowingUpdate)
    {
        ZSimpleDisplay display;
        Initialize(display);
        bool fadingIn = true;
        bool fadingOut = false;
        float duration = 0.0f;
        float startTime = 0.0f;
        float target = 1.0f;
        float visibility = 0.9f;
        SysInterface().m_fActualTimeDelta = 0.25f;
        EXPECT_TRUE(display.UpdateFades(fadingIn, fadingOut, duration, startTime, target, visibility));
        EXPECT_FLOAT_EQ(visibility, 1.0f);
        EXPECT_TRUE(fadingIn);
        EXPECT_TRUE(display.UpdateFades(fadingIn, fadingOut, duration, startTime, target, visibility));
        EXPECT_FALSE(fadingIn);
        EXPECT_FALSE(fadingOut);
    }

    TEST_F(SimpleDisplaysTest, InfoAllClearIncludesBothIconsAndPendingText)
    {
        ZInfoDisplay display;
        Initialize(display);
        display.m_fTickOffVisibility = 0.01f;
        EXPECT_FALSE(display.AllClear());
        display.m_fTickOffVisibility = 0.0f;
        display.m_fExclamationVisibility = 0.01f;
        EXPECT_FALSE(display.AllClear());
        display.ShowExclamationMark(false, 0.0f, false);
        EXPECT_TRUE(display.AllClear());
        display.m_szTargetText = zstring("pending");
        EXPECT_FALSE(display.AllClear());
        display.m_szTargetText.clear();
        display.m_fTickOffVisibility = 0.5f;
        display.m_bTickOffFadingOut = true;
        display.ShowTickoffMark(false, 0.0f);
        EXPECT_TRUE(display.m_bTickOffFadingOut);
        EXPECT_TRUE(display.AllClear());
    }

    TEST_F(SimpleDisplaysTest, QueueDeduplicatesTextAndKeepsNewestFirst)
    {
        ZInfoDisplay display;
        Initialize(display);
        SysInterface().m_fActualTime.secs = 1024;
        display.Add("", "first", 0.0f, ZInfoDisplay::INFO, 6, false, nullptr);
        SysInterface().m_fActualTime.secs = 2048;
        display.Add("", "second", 0.0f, ZInfoDisplay::WARNING, 6, false, nullptr);
        SysInterface().m_fActualTime.secs = 3072;
        display.Add("", "first", 0.0f, ZInfoDisplay::HINT, 4, false, nullptr);
        ASSERT_EQ(display.m_InfoHistory.Count(), 2u);
        const auto* newest = display.m_InfoHistory.Get(0);
        EXPECT_STREQ(newest->m_pText, "first");
        EXPECT_EQ(newest->m_eType, ZInfoDisplay::HINT);
        EXPECT_EQ(newest->m_eActiveOsdElement, 4);
        EXPECT_EQ(newest->m_iSRef, 0u);
        EXPECT_FLOAT_EQ(newest->m_fSavedTime, 3.0f);
        EXPECT_EQ(display.m_InfoHistory.GetSortValue(0).secs, 3072);
        EXPECT_STREQ(display.m_InfoHistory.Get(1)->m_pText, "second");
        EXPECT_EQ(display.m_InfoHistory.GetSortValue(1).secs, 2048);
    }

    TEST_F(SimpleDisplaysTest, QueueDropsOldestAtCapacity)
    {
        ZInfoDisplay display;
        Initialize(display);
        for (int index = 0; index < 31; ++index)
        {
            zstring message;
            message.format("message %d", index);
            SysInterface().m_fActualTime.secs = (index + 1) * 1024;
            display.Add("", message.c_str(), 0.0f, ZInfoDisplay::INFO, 6, false, nullptr);
        }
        ASSERT_EQ(display.m_InfoHistory.Count(), 30u);
        EXPECT_STREQ(display.m_InfoHistory.Get(0)->m_pText, "message 30");
        EXPECT_STREQ(display.m_InfoHistory.Get(29)->m_pText, "message 1");
    }

    TEST_F(SimpleDisplaysTest, BothFactoryAliasesCreateDisplaysWithPcDescriptors)
    {
        struct Registration
        {
            const char* Qualified;
            const char* Short;
            uint32_t Size;
            const RTP::ZPropertyInfo* Properties;
        };
        const Registration registrations[] = {
            {"ZWINGROUP_WeaponDisplay", "WeaponDisplay", 0xA8, &ZWeaponDisplay::Info},
            {"ZWINGROUP_InfoDisplay", "InfoDisplay", 0x3F24, &ZInfoDisplay::Info}};
        auto& factory = ZBaseConRout::GetFactory();
        for (const auto& registration : registrations)
        {
            SCOPED_TRACE(registration.Short);
            const auto* qualified = factory.Find(registration.Qualified);
            const auto* plain = factory.Find(registration.Short);
            ASSERT_NE(qualified, nullptr);
            ASSERT_NE(plain, nullptr);
            EXPECT_EQ(qualified->m_pCreator, plain->m_pCreator);
            const char* aliases[] = {registration.Qualified, registration.Short};
            for (const char* alias : aliases)
            {
                struct EventLifetime
                {
                    ZBaseConRout* Event;
                    ~EventLifetime() { if (Event) Event->Delete(); }
                } lifetime{factory.Create(alias)};
                auto* event = lifetime.Event;
                ASSERT_NE(event, nullptr);
                EXPECT_EQ(&event->GetProperties(), registration.Properties);
                EXPECT_EQ(event->GetProperties().Name, nullptr);
                EXPECT_EQ(event->GetProperties().Super, &ZSimpleDisplay::Info);
                EXPECT_STREQ(event->EventName(), registration.Short);
                EXPECT_EQ(event->m_lRoutCases, 0x100u);
                EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
                const auto* descriptor = event->GetRoutClassInfo();
                ASSERT_NE(descriptor, nullptr);
                EXPECT_STREQ(descriptor->ClassInfoName(), registration.Qualified);
                EXPECT_STREQ(descriptor->m_szGeomName, "ZWINGROUP");
                EXPECT_EQ(descriptor->Size(), registration.Size);
                EXPECT_EQ(descriptor->m_lPrio, 0);
                EXPECT_EQ(descriptor->RoutCases(), 0x100u);
            }
        }
    }

    TEST_F(SimpleDisplaysTest, WeaponPropertyChainMatchesPcOrderTypesFiltersAndCallbacks)
    {
        ZWeaponDisplay display;
        Initialize(display);
        auto* node = display.GetProperties().First;
        ExpectDataProperty(node, reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZWeaponDisplay, m_rBulletInfo)), &RTP::VirtualTables::Data_ZGEOMREF, 1);
        ExpectDataProperty(node, reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZWeaponDisplay, m_rBulletInfoOutline)), &RTP::VirtualTables::Data_ZGEOMREF, 1);
        ExpectDataProperty(node, reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZWeaponDisplay, m_rItemFrameLarge)), &RTP::VirtualTables::Data_ZGEOMREF, 1);
        ExpectDataProperty(node, CLASS_PROPERTY(ZWeaponDisplay, m_bShowWeapon), &RTP::VirtualTables::Data_bool, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZWeaponDisplay, m_bShowBulletInfo), &RTP::VirtualTables::Data_bool, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZWeaponDisplay, m_fItemTextOffset), &RTP::VirtualTables::Data_float, 2);
        ExpectTextProperties(node, display);
    }

    TEST_F(SimpleDisplaysTest, InfoPropertyChainMatchesPcOrderTypesFiltersAndCallbacks)
    {
        ZInfoDisplay display;
        Initialize(display);
        auto* node = display.GetProperties().First;
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_bAddToQueue), &RTP::VirtualTables::Data_bool, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_fTickOffTargetVisibility), &RTP::VirtualTables::Data_float, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_fTickOffVisibility), &RTP::VirtualTables::Data_float, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_fTickOffDisplayTime), &RTP::VirtualTables::Data_float, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_fTickOffShowTime), &RTP::VirtualTables::Data_float, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_fExclamationTargetVisibility), &RTP::VirtualTables::Data_float, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_fExclamationVisibility), &RTP::VirtualTables::Data_float, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_fExclamationDisplayTime), &RTP::VirtualTables::Data_float, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_fExclamationShowTime), &RTP::VirtualTables::Data_float, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_bTickOffFadingIn), &RTP::VirtualTables::Data_bool, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_bTickOffFadingOut), &RTP::VirtualTables::Data_bool, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_bExclamationFadingIn), &RTP::VirtualTables::Data_bool, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_bExclamationFadingOut), &RTP::VirtualTables::Data_bool, 2);
        ExpectDataProperty(node, CLASS_PROPERTY(ZInfoDisplay, m_bIsShowingText), &RTP::VirtualTables::Data_bool, 2);
        ExpectDataProperty(node, reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZInfoDisplay, m_rSymbol)), &RTP::VirtualTables::Data_ZGEOMREF, 1);
        ExpectDataProperty(node, reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZInfoDisplay, m_rTickoffMark)), &RTP::VirtualTables::Data_ZGEOMREF, 1);
        ExpectTextProperties(node, display);
    }

    TEST_F(SimpleDisplaysTest, AnonymousDataCallbacksLoadTypedFieldsWithoutTouchingBaseSymbol)
    {
        ZInfoDisplay display;
        Initialize(display);
        DisplayPropertyInput stream;
        stream.BoolValue = false;
        auto* queue = reinterpret_cast<RTP::ZDataProperty<bool>*>(display.GetProperties().First);
        queue->m_VirtualTable->Load(queue, stream, display);
        EXPECT_FALSE(display.m_bAddToQueue);
        EXPECT_EQ(stream.LastType, ISerializerStream::PT_Bool);
        auto* visibility = reinterpret_cast<RTP::ZDataProperty<float>*>(queue->m_Node.m_Next);
        stream.FloatValue = 0.75f;
        visibility->m_VirtualTable->Load(visibility, stream, display);
        EXPECT_FLOAT_EQ(display.m_fTickOffTargetVisibility, 0.75f);
        EXPECT_EQ(stream.LastType, ISerializerStream::PT_Float32);
        auto* node = display.GetProperties().First;
        for (int index = 0; index < 14; ++index)
        {
            ASSERT_NE(node, nullptr);
            node = node->m_Next;
        }
        auto* symbol = reinterpret_cast<RTP::ZDataProperty<ZGEOMREF>*>(node);
        ASSERT_NE(symbol, nullptr);
        display.ZSimpleDisplay::m_rSymbol = 0x4321;
        stream.ReferenceValue = 0x5678;
        symbol->m_VirtualTable->Load(symbol, stream, display);
        EXPECT_EQ(display.m_rSymbol, 0x5678u);
        EXPECT_EQ(display.ZSimpleDisplay::m_rSymbol, 0x4321u);
        EXPECT_EQ(stream.LastType, ISerializerStream::PT_UInt32);
    }
}
