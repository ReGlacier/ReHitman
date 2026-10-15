#include <BloodMoney/Background/ZLightFlicker.h>
#include <BloodMoney/Game/CExplosionController.h>
#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <BloodMoney/Game/OnLevel/CKeycardReader.h>
#include <BloodMoney/Game/ZClothTracker.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/PC/ZHM3SaveBase.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

#include <bit>
#include <initializer_list>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    // Same recording-stream pattern as SerializerHelpers_Tests; actual RTP callbacks do the work.
    class EventOutputStream final : public IOutputSerializerStream
    {
    public:
        explicit EventOutputStream(EContent content) : IOutputSerializerStream(TYPE_TagsAndDictionary, content) {}
        ~EventOutputStream() override { End(); }
        void Skip() override { ++UnexpectedCalls; }
        void ExchangeContainer(ZToken, unsigned int*) override { ++UnexpectedCalls; }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ++UnexpectedCalls; }
        ZToken GetToken(const char* name) override
        {
            LastName = name;
            ++TokenCalls;
            return ZToken(static_cast<int32_t>(TokenCalls));
        }
        void BeginArray(ZToken, unsigned int count) override { ArrayCounts.push_back(count); }
        void EndArray() override {}
        void ExchangeHeader(ZToken, EPropertyType type) override
        {
            if (!LastName) AnonymousTypes.push_back(type);
        }
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override { ++UnexpectedCalls; }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ++UnexpectedCalls; }
        void ExchangeData(void*, const ZEnumInfo*) override { ++UnexpectedCalls; }
        void ExchangeData(zstring&) override { ++UnexpectedCalls; }
        void ExchangeData(const char*&) override { ++UnexpectedCalls; }
        void ExchangeData(double&) override { ++UnexpectedCalls; }
        void ExchangeData(float& value) override { if (!LastName) AnonymousFloats.push_back(value); }
        void ExchangeData(uint8_t& value) override { Number(value); }
        void ExchangeData(int8_t& value) override { Number(value); }
        void ExchangeData(uint16_t& value) override { Number(value); }
        void ExchangeData(int16_t& value) override { Number(value); }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t& value) override { Number(value); }
        void ExchangeData(bool& value) override { Number(value); }

        std::vector<EPropertyType> AnonymousTypes;
        std::vector<float> AnonymousFloats;
        std::vector<int64_t> AnonymousNumbers;
        std::vector<uint32_t> ArrayCounts;
        uint32_t TokenCalls = 0;
        int UnexpectedCalls = 0;

    private:
        template <typename T> void Number(T value)
        {
            if (!LastName) AnonymousNumbers.push_back(static_cast<int64_t>(value));
        }
        const char* LastName = "not a property";
    };

    class DoorInfoReply final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        int32_t ClassCommand(ZMSGID command, void* data) override
        {
            if (command == RequestDoorInfo)
            {
                ++Replies;
                static_cast<SDoorInfoRequest*>(data)->vReferenceNormal = ZVector3(0.0f, 0.0f, 1.0f);
            }
            return 0;
        }
        ZMSGID RequestDoorInfo = 0;
        int Replies = 0;
    };

    class ExplosionResetProbe final : public CExplosionController
    {
    public:
        void Reset() override { ++ResetCalls; }
        int ResetCalls = 0;
    };

    class KeycardResetProbe final : public CKeycardReader
    {
    public:
        void Reset() override { ++ResetCalls; }
        int ResetCalls = 0;
    };

    class GameEventsRTTITest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 16384, 4096, 8192);
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.emplace_back(&resolver, resolver.m_MessageID);
            ZMessageResolver::ResolveAll();
        }
        void TearDown() override
        {
            for (int i = NumEvents - 1; i >= 0; --i)
            {
                Events[i]->m_pBaseGeom = nullptr;
                Events[i]->Delete();
            }
            // Extra geometries are separately allocated, as in InventoryCommandsTest.
            for (int i = NumGeoms - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            for (const auto& saved : ResolverIds)
                saved.first->m_MessageID = saved.second;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }
        template <typename T> T* MakeEvent(const char* name)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event) return nullptr;
            Events[NumEvents++] = event;
            return dynamic_cast<T*>(event);
        }
        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms[NumGeoms++] = geom;
            return geom;
        }
        ZMSGID Message(const char* name) { return EngineData().RegisterZMsg(name, 0, __FILE__, __LINE__); }

    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        std::vector<std::pair<ZMessageResolver*, uint32_t>> ResolverIds;
        ZBaseConRout* Events[16]{};
        ZGEOM* Geoms[8]{};
        int NumEvents = 0;
        int NumGeoms = 0;
    };

    void ExpectAnonymousChain(const RTP::ZPropertyInfo& info, std::initializer_list<uint32_t> filters)
    {
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        auto* node = info.First;
        for (auto filter : filters)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, filter);
            const auto* property = reinterpret_cast<const RTP::cProperty*>(node);
            ASSERT_NE(property->m_VirtualTable, nullptr);
            EXPECT_NE(property->m_VirtualTable->Load, nullptr);
            EXPECT_NE(property->m_VirtualTable->Save, nullptr);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    template <typename T> void ExpectInheritedPcSlots()
    {
        // All four 36-slot PC tables inherit slots 6..8 and slot 35; no serializer overrides.
        EXPECT_TRUE((std::is_same_v<decltype(&T::LoadSave), decltype(&ZBaseConRout::LoadSave)>));
        EXPECT_TRUE((std::is_same_v<decltype(&T::LoadObject), decltype(&ZBaseConRout::LoadObject)>));
        EXPECT_TRUE((std::is_same_v<decltype(&T::SaveObject), decltype(&ZBaseConRout::SaveObject)>));
        EXPECT_TRUE((std::is_same_v<decltype(&T::UnknownCommand), decltype(&ZBaseConRout::UnknownCommand)>));
        EXPECT_TRUE((std::is_same_v<decltype(&T::EventName), decltype(&ZBaseConRout::EventName)>));
        EXPECT_TRUE((std::is_same_v<decltype(&T::DoEvent), decltype(&ZBaseConRout::DoEvent)>));
    }

    // MenuLists_Tests' typed-union fixture calls the real constructor. Zero backing storage is
    // needed before it publishes itself to menu/save constructors; no unconstructed game is used.
    class ConstructedProfileGame
    {
    public:
        ConstructedProfileGame() : Storage{} { znew_placement(&Data); }
        ~ConstructedProfileGame()
        {
            auto* menus = static_cast<ZHM3MenuElements*>(Data.m_pMenuElements);
            if (menus)
            {
                if (menus->m_pHM3MenuFactory)
                {
                    auto*& online = menus->m_pHM3MenuFactory->m_pOnlineLevelStats;
                    ZUniMemory::Delete(static_cast<ZOnlineLevelStats*>(online));
                    online = nullptr;
                }
                for (int i = 0; i < menus->m_iNumOfMenuFactories; ++i)
                {
                    auto*& factory = menus->m_apMenuFactory[i];
                    if (factory != menus->m_pStandardFactory && factory != menus->m_pHM3MenuFactory)
                    {
                        ZUniMemory::Delete(static_cast<ZOnlineElements*>(factory));
                        factory = nullptr;
                    }
                }
            }
            Data.~ZHM3GameData();
        }
        union
        {
            uint8_t Storage[sizeof(ZHM3GameData)];
            ZHM3GameData Data;
        };
    };

    class GameEventsProfileTest : public GameEventsRTTITest
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousKeep = ZHM3SaveBase::s_bKeepSave;
            PreviousLoading = ZHM3SaveBase::s_bLoadingSaveGame;
            PreviousNumSaves = ZHM3SaveBase::s_iNumOfSaves;
            for (int i = 0; i < 3; ++i) PreviousSaveInfo[i] = ZHM3SaveBase::s_aGameInfo[i];
            GameEventsRTTITest::SetUp();
            const bool initConfig = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = initConfig;
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<ConstructedProfileGame>();
            Game->Data.m_LevelLinking.m_sProfile = {};
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            ZHM3SaveBase::s_bKeepSave = PreviousKeep;
            ZHM3SaveBase::s_bLoadingSaveGame = PreviousLoading;
            ZHM3SaveBase::s_iNumOfSaves = PreviousNumSaves;
            for (int i = 0; i < 3; ++i) ZHM3SaveBase::s_aGameInfo[i] = PreviousSaveInfo[i];
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            GameEventsRTTITest::TearDown();
        }
        ZHM3GameData& ProfileGame() { return Game->Data; }

    private:
        ConstructedProfileGame* Game = nullptr;
        CConfiguration* Configuration = nullptr;
        ZGameData* PreviousGame = nullptr;
        bool PreviousKeep = false;
        bool PreviousLoading = false;
        int PreviousNumSaves = 0;
        SGameInfo PreviousSaveInfo[3];
    };
}

TEST_F(GameEventsRTTITest, BothFactoryNamesCreateRealEventsWithPcMetadataAndVirtualIdentity)
{
    struct Registration
    {
        const char* Qualified;
        const char* Short;
        uint32_t Size;
        uint32_t Cases;
        const RTP::ZPropertyInfo* Properties;
    };
    const Registration registrations[] = {
        {"ZGEOM_LightFlicker", "LightFlicker", 0x88, 0, &ZLightFlicker::Info},
        {"ZGEOM_ClothTracker", "ClothTracker", 0x88, 48, &ZClothTracker::Info},
        {"ZGEOM_KeycardReader", "KeycardReader", 0x8C, 48, &CKeycardReader::Info},
        {"ZGEOM_ExplosionController", "ExplosionController", 0x104, 48, &CExplosionController::Info},
    };
    auto& factory = ZBaseConRout::GetFactory();
    for (const auto& registration : registrations)
    {
        SCOPED_TRACE(registration.Short);
        const auto* qualified = factory.Find(registration.Qualified);
        const auto* plain = factory.Find(registration.Short);
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(plain, nullptr);
        EXPECT_EQ(qualified->m_pCreator, plain->m_pCreator);
        for (const char* name : {registration.Qualified, registration.Short})
        {
            auto* event = MakeEvent<ZBaseConRout>(name);
            ASSERT_NE(event, nullptr);
            ZEventBase* base = event;
            EXPECT_STREQ(base->EventName(), registration.Short);
            EXPECT_EQ(&base->GetProperties(), registration.Properties);
            EXPECT_EQ(base->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(base->m_lRoutCases, registration.Cases);
            const auto* metadata = event->GetRoutClassInfo();
            ASSERT_NE(metadata, nullptr);
            EXPECT_STREQ(metadata->ClassInfoName(), registration.Qualified);
            EXPECT_STREQ(metadata->m_szGeomName, "ZGEOM");
            EXPECT_EQ(metadata->Size(), registration.Size);
            EXPECT_EQ(metadata->m_lPrio, 0);
            EXPECT_EQ(metadata->RoutCases(), registration.Cases);
            EXPECT_EQ(event->UnknownCommand(Message("GameEvents.Unhandled"), nullptr), 0);
        }
    }
}

TEST_F(GameEventsRTTITest, PcVirtualSurfaceRetainsInheritedSerializerAndRoutingSlots)
{
    ExpectInheritedPcSlots<ZLightFlicker>();
    ExpectInheritedPcSlots<ZClothTracker>();
    ExpectInheritedPcSlots<CKeycardReader>();
    ExpectInheritedPcSlots<CExplosionController>();
    EXPECT_TRUE((std::is_same_v<decltype(&ZLightFlicker::Command), decltype(&ZEventBase::Command)>));
    EXPECT_TRUE((std::is_same_v<decltype(&ZClothTracker::Command), decltype(&ZEventBase::Command)>));
    EXPECT_TRUE((std::is_same_v<decltype(&CKeycardReader::Command), int (CKeycardReader::*)(ZMSGID, ZDATA)>));
    EXPECT_TRUE((std::is_same_v<decltype(&CExplosionController::Command), int (CExplosionController::*)(ZMSGID, ZDATA)>));
}

TEST_F(GameEventsRTTITest, AnonymousPropertyChainsRetainPcOrderFiltersAndCallbacks)
{
    ExpectAnonymousChain(ZLightFlicker::Info, {1, 1, 1, 1, 1, 1, 2, 2, 2});
    ExpectAnonymousChain(ZClothTracker::Info, {2, 2, 2});
    ExpectAnonymousChain(CKeycardReader::Info, {2, 3, 1, 1, 1, 1, 1, 2, 2, 2, 1, 2});
    ExpectAnonymousChain(CExplosionController::Info, {1, 1, 1, 1, 1, 1, 1, 3, 1});
    const auto* counter = reinterpret_cast<const RTP::ZDataProperty<float>*>(ZClothTracker::Info.First);
    EXPECT_EQ(counter->m_Offset, CLASS_PROPERTY(ZClothTracker, m_fInspectTime));
    EXPECT_EQ(counter->m_VirtualTable, &RTP::VirtualTables::Data_float);
    const auto* speed = reinterpret_cast<const RTP::ZDataProperty<float>*>(counter->m_Node.m_Next);
    EXPECT_EQ(speed->m_Offset, CLASS_PROPERTY(ZClothTracker, m_fDiffSpeedMult));
    const auto* cloth = reinterpret_cast<const RTP::ZDataProperty<int>*>(speed->m_Node.m_Next);
    EXPECT_EQ(cloth->m_Offset, CLASS_PROPERTY(ZClothTracker, m_iCurrInspectCloth));
    EXPECT_EQ(cloth->m_VirtualTable, &RTP::VirtualTables::Data_int);
}

TEST_F(GameEventsRTTITest, LightFlickerConstructorHasPcSentinelAndEmptyTables)
{
    auto* flicker = MakeEvent<ZLightFlicker>("LightFlicker");
    ASSERT_NE(flicker, nullptr);
    EXPECT_TRUE(flicker->m_bState);
    EXPECT_FLOAT_EQ(flicker->m_fDelay, 0.0f);
    EXPECT_EQ(std::bit_cast<uint32_t>(flicker->m_fTimeCounter), 0x7E958599u);
    EXPECT_EQ(flicker->m_OnGeoms.Count(), 0u);
    EXPECT_EQ(flicker->m_OffGeoms.Count(), 0u);
    // PC leaves the configuration scalars and affected-switch pointer to loading/Init.
}

TEST_F(GameEventsRTTITest, LightFlickerVirtualFrameUpdateHonorsDelayWithoutToggling)
{
    auto* flicker = MakeEvent<ZLightFlicker>("LightFlicker");
    ASSERT_NE(flicker, nullptr);
    flicker->m_pAffectedByLightSwitch = nullptr;
    flicker->m_iFlickerTime = 0;
    flicker->m_fDelay = 1.0f;
    SysInterface().m_fActualTimeDelta = 0.25f;
    ZEventBase* event = flicker;
    event->FrameUpdate();
    EXPECT_FLOAT_EQ(flicker->m_fDelay, 0.75f);
    EXPECT_TRUE(flicker->m_bState);
    EXPECT_EQ(std::bit_cast<uint32_t>(flicker->m_fTimeCounter), 0x7E958599u);
}

TEST_F(GameEventsRTTITest, LightFlickerSavedGameSerializationExcludesConfiguration)
{
    auto* flicker = MakeEvent<ZLightFlicker>("LightFlicker");
    ASSERT_NE(flicker, nullptr);
    flicker->m_bState = false;
    flicker->m_fDelay = 2.5f;
    flicker->m_fTimeCounter = 9.0f;
    EventOutputStream stream(ISerializerStream::CONTENT_SavedGame);
    ZEventBase* event = flicker;
    event->SaveObject(stream);
    EXPECT_EQ(stream.AnonymousTypes, (std::vector<ISerializerStream::EPropertyType>{
        ISerializerStream::PT_Bool, ISerializerStream::PT_Float32, ISerializerStream::PT_Float32}));
    EXPECT_EQ(stream.AnonymousFloats, (std::vector<float>{2.5f, 9.0f}));
    EXPECT_EQ(stream.AnonymousNumbers, (std::vector<int64_t>{0}));
    EXPECT_EQ(stream.UnexpectedCalls, 0);
}

TEST_F(GameEventsRTTITest, ClothTrackerConstructorBuildsPcArraysAndZeroInspectionTimer)
{
    auto* tracker = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(tracker, nullptr);
    EXPECT_FLOAT_EQ(tracker->m_fInspectTime, 0.0f);
    EXPECT_EQ(tracker->m_Clothes.Count(), 0u);
    EXPECT_EQ(tracker->m_Inspectors.Count(), 0u);
    EXPECT_EQ(tracker->m_Clothes.m_ItemSize, 0xCu);
    EXPECT_EQ(tracker->m_Inspectors.m_ItemSize, 0x10u);
    EXPECT_EQ(tracker->m_Clothes.m_BlockSizeExhibitor, 5u);
    EXPECT_EQ(tracker->m_Inspectors.m_BlockSizeExhibitor, 5u);
    EXPECT_EQ(tracker->GetClothInfoIndex(101), static_cast<uint32_t>(-1));
    EXPECT_EQ(tracker->GetInspectorIndex(101, 202), -1);
}

TEST_F(GameEventsRTTITest, ClothTrackerLookupsUseSuitAndInspectorTogetherWithoutChangingQuality)
{
    auto* tracker = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(tracker, nullptr);
    tracker->m_Clothes.Add(SClothInfo{101, 0.7f, false, {}});
    tracker->m_Clothes.Add(SClothInfo{102, 0.5f, true, {}});
    SInspector first{};
    first.rSeerActor = 201;
    first.fQuality = 0.25f;
    first.iClothIdx = 1;
    tracker->m_Inspectors.Add(first);
    first.iClothIdx = 0;
    first.fQuality = 0.75f;
    tracker->m_Inspectors.Add(first);
    EXPECT_EQ(tracker->GetClothInfoIndex(101), 0u);
    EXPECT_EQ(tracker->GetClothInfoIndex(102), 1u);
    EXPECT_EQ(tracker->GetClothInfoIndex(103), static_cast<uint32_t>(-1));
    EXPECT_EQ(tracker->GetInspectorIndex(102, 201), 0);
    EXPECT_EQ(tracker->GetInspectorIndex(101, 201), 1);
    EXPECT_EQ(tracker->GetInspectorIndex(101, 202), -1);
    EXPECT_EQ(tracker->GetInspectorIndex(103, 201), -1);
    EXPECT_FLOAT_EQ(tracker->m_Clothes[0].fDisguiseQuality, 0.7f);
    EXPECT_FLOAT_EQ(tracker->m_Clothes[1].fDisguiseQuality, 0.5f);
    EXPECT_FLOAT_EQ(tracker->m_Inspectors[0].fQuality, 0.25f);
    EXPECT_FLOAT_EQ(tracker->m_Inspectors[1].fQuality, 0.75f);
}

TEST_F(GameEventsRTTITest, ClothTrackerVirtualCopyDoesNotCopyQualityArraysOrScalars)
{
    // PC 0x5C91C0 copies only the vptr. Same-class source keeps both real objects valid.
    auto* source = MakeEvent<ZClothTracker>("ClothTracker");
    auto* destination = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(source, nullptr);
    ASSERT_NE(destination, nullptr);
    source->m_Clothes.Add(SClothInfo{101, 0.7f, false, {}});
    source->m_fInspectTime = 8.0f;
    destination->m_Clothes.Add(SClothInfo{202, 0.25f, true, {}});
    destination->m_fInspectTime = 2.0f;
    ZEventBase* event = destination;
    event->CopyData(source);
    ASSERT_EQ(destination->m_Clothes.Count(), 1u);
    EXPECT_EQ(destination->m_Clothes[0].rHitmanAs, 202u);
    EXPECT_FLOAT_EQ(destination->m_Clothes[0].fDisguiseQuality, 0.25f);
    EXPECT_TRUE(destination->m_Clothes[0].bDisguiseBlown);
    EXPECT_FLOAT_EQ(destination->m_fInspectTime, 2.0f);
    EXPECT_EQ(&event->GetProperties(), &ZClothTracker::Info);
}

TEST_F(GameEventsRTTITest, ClothTrackerInheritedSerializationUsesOnlyThreeSavedGameFields)
{
    auto* tracker = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(tracker, nullptr);
    tracker->m_fInspectTime = 0.25f;
    tracker->m_fDiffSpeedMult = 1.75f;
    tracker->m_iCurrInspectCloth = -1;
    tracker->m_Clothes.Add(SClothInfo{101, 0.7f, false, {}});
    ZEventBase* event = tracker;
    EventOutputStream level(ISerializerStream::CONTENT_LevelFile);
    event->SaveObject(level);
    EXPECT_EQ(level.TokenCalls, 0u);
    EventOutputStream saved(ISerializerStream::CONTENT_SavedGame);
    event->SaveObject(saved);
    EXPECT_EQ(saved.AnonymousTypes, (std::vector<ISerializerStream::EPropertyType>{
        ISerializerStream::PT_Float32, ISerializerStream::PT_Float32, ISerializerStream::PT_Int32}));
    EXPECT_EQ(saved.AnonymousFloats, (std::vector<float>{0.25f, 1.75f}));
    EXPECT_EQ(saved.AnonymousNumbers, (std::vector<int64_t>{-1}));
    EXPECT_TRUE(saved.ArrayCounts.empty());
    EXPECT_EQ(saved.UnexpectedCalls, 0);
}

TEST_F(GameEventsProfileTest, ClothNotorietyModifiersMatchPcThresholdsAndResetBetweenCalls)
{
    auto* tracker = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(tracker, nullptr);
    auto& profile = ProfileGame().m_LevelLinking.m_sProfile;
    profile.m_iDifficulty = 2;
    profile.m_aDifficulties[0].m_iNotoriety = 100;
    struct Case { uint32_t Notoriety; float Speed; float Distance; };
    const Case cases[] = {{0, 1, 1}, {29, 1, 1}, {30, 1.1f, 1}, {39, 1.1f, 1},
        {40, 1.15f, 1}, {49, 1.15f, 1}, {50, 1.2f, 1}, {59, 1.2f, 1},
        {60, 1.2f, 1.1f}, {69, 1.2f, 1.1f}, {70, 1.25f, 1.2f}, {79, 1.25f, 1.2f},
        {80, 1.25f, 1.3f}, {89, 1.25f, 1.3f}, {90, 1.4f, 1.5f}, {100, 1.4f, 1.5f},
        {101, 1, 1}, {0, 1, 1}};
    for (const auto& test : cases)
    {
        SCOPED_TRACE(test.Notoriety);
        profile.m_aDifficulties[2].m_iNotoriety = test.Notoriety;
        tracker->CalculateNotorietyModifiers();
        EXPECT_EQ(tracker->m_iNotoriety, static_cast<int>(test.Notoriety));
        EXPECT_FLOAT_EQ(tracker->m_fNotorietySpeedMult, test.Speed);
        EXPECT_FLOAT_EQ(tracker->m_fNotorietyDistMult, test.Distance);
    }
}

TEST_F(GameEventsProfileTest, ClothVirtualInit2ReadsCurrentDifficultySettingsAndProfileNotoriety)
{
    auto* tracker = MakeEvent<ZClothTracker>("ClothTracker");
    ASSERT_NE(tracker, nullptr);
    ZDifficultySettings settings{};
    auto& profile = ProfileGame().m_LevelLinking.m_sProfile;
    profile.m_iDifficulty = 1;
    profile.m_aDifficulties[1].m_iNotoriety = 65;
    settings.aSettings[1].fseethroughdisguisespeed = 2.25f;
    settings.aSettings[1].fforgetdisguisespeed = 3.5f;
    settings.aSettings[1].fseethroughdisguisedistance = 450.0f;
    ProfileGame().m_pDifficultySettings = &settings;
    ZEventBase* event = tracker;
    event->Init2();
    EXPECT_FLOAT_EQ(tracker->m_fDiffSpeedMult, 2.25f);
    EXPECT_FLOAT_EQ(tracker->m_fDiffForgetMult, 3.5f);
    EXPECT_FLOAT_EQ(tracker->m_fDiffSeeThroughDisguiseDistance, 450.0f);
    EXPECT_EQ(tracker->m_iNotoriety, 65);
    EXPECT_FLOAT_EQ(tracker->m_fNotorietySpeedMult, 1.2f);
    EXPECT_FLOAT_EQ(tracker->m_fNotorietyDistMult, 1.1f);
    ProfileGame().m_pDifficultySettings = nullptr;
}

TEST_F(GameEventsRTTITest, KeycardReaderConstructorInitializesPcConfigurationAndTables)
{
    auto* reader = MakeEvent<CKeycardReader>("KeycardReader");
    ASSERT_NE(reader, nullptr);
    EXPECT_EQ(reader->m_pAction, nullptr);
    EXPECT_EQ(reader->m_rControlledObject.GetRef(), 0u);
    EXPECT_STREQ(reader->m_szKeyCardTemplates.c_str(), "");
    EXPECT_EQ(reader->m_szKeyCard.m_StringObject, nullptr);
    EXPECT_EQ(reader->m_msgObjectActivator.m_Value, 0);
    EXPECT_EQ(reader->m_sValidCardSound, 0u);
    EXPECT_EQ(reader->m_sInvalidCardSound, 0u);
    EXPECT_EQ(reader->m_rValidKeyCardTemplate.Count(), 0u);
    EXPECT_EQ(reader->m_rValidKeycardItems.Count(), 0u);
    EXPECT_FALSE(reader->m_bElevRequested);
    EXPECT_FALSE(reader->m_bUseLnkAction);
    EXPECT_EQ(reader->m_eObjectType, eDoor);
}

TEST_F(GameEventsRTTITest, KeycardPropertyTypesAndControlledObjectEnumMatchPcMetadata)
{
    auto* node = CKeycardReader::Info.First;
    ASSERT_NE(node, nullptr);
    const auto* action = reinterpret_cast<const RTP::ZDataProperty<ZAction*>*>(node);
    EXPECT_EQ(action->m_Offset, CLASS_PROPERTY(CKeycardReader, m_pAction));
    EXPECT_EQ(action->m_VirtualTable, &RTP::VirtualTables::Data_ZAction_ptr);
    node = node->m_Next;
    ASSERT_NE(node, nullptr);
    const auto* controlled = reinterpret_cast<const RTP::ZDataProperty<ZGEOMREF>*>(node);
    EXPECT_EQ(controlled->m_Offset, CLASS_PROPERTY(CKeycardReader, m_rControlledObject));
    EXPECT_EQ(controlled->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
    while (node->m_Next) node = node->m_Next;
    const auto* objectType = reinterpret_cast<const RTP::ZEnumProperty*>(node);
    EXPECT_EQ(objectType->m_Offset, CLASS_PROPERTY(CKeycardReader, m_eObjectType));
    EXPECT_EQ(objectType->m_VirtualTable, &RTP::VirtualTables::Enum);
    ASSERT_NE(objectType->m_Info, nullptr);
    EXPECT_STREQ(objectType->m_Info->m_Name, "eControlledObjecttype");
    EXPECT_EQ(objectType->m_Info->GetSize(), 4u);
    EXPECT_STREQ(objectType->m_Info->FindItem(uint32_t{0}), "eDoor");
    EXPECT_STREQ(objectType->m_Info->FindItem(uint32_t{1}), "eElevator");
    EXPECT_EQ(objectType->m_Info->FindItem(uint32_t{2}), nullptr);
}

TEST_F(GameEventsRTTITest, KeycardLocationCommandClearsReplyForMissingLinkedOrControlledGeometry)
{
    auto* reader = MakeEvent<CKeycardReader>("KeycardReader");
    ASSERT_NE(reader, nullptr);
    ZEventBase* event = reader;
    sQueryLnkObjLocation request{0, true};
    EXPECT_EQ(event->Command(Message("MSG_DETERMINELNKOBJLOC"), &request), 0);
    EXPECT_FALSE(request.m_bLocatedNearToKeycardReader);
    auto* linked = MakeGeom<ZLNKOBJ>("linked");
    request.m_geomToDetermineREF = linked->GetRef();
    request.m_bLocatedNearToKeycardReader = true;
    EXPECT_EQ(event->Command(Message("MSG_DETERMINELNKOBJLOC"), &request), 0);
    EXPECT_FALSE(request.m_bLocatedNearToKeycardReader);
}

TEST_F(GameEventsRTTITest, KeycardLocationCommandRepliesFromDoorNormalOnBothSidesAndPlane)
{
    auto* reader = MakeEvent<CKeycardReader>("KeycardReader");
    ASSERT_NE(reader, nullptr);
    auto* readerGeom = MakeGeom<ZSTDOBJ>("reader");
    auto* door = MakeGeom<DoorInfoReply>("door");
    auto* linked = MakeGeom<ZLNKOBJ>("linked");
    reader->m_pBaseGeom = readerGeom;
    reader->m_rControlledObject.m_Value = door->GetRef();
    door->RequestDoorInfo = Message("RequestDoorInfo");
    door->BaseGeom()->m_vPos = ZVector3(0.0f, 100.0f, 100.0f);
    struct Case { float ReaderZ; float LinkedZ; bool Near; };
    const Case cases[] = {{110, 105, true}, {110, 95, false}, {90, 95, true},
        {90, 105, false}, {110, 100, false}};
    ZEventBase* event = reader;
    for (const auto& test : cases)
    {
        SCOPED_TRACE(test.LinkedZ);
        readerGeom->BaseGeom()->m_vPos = ZVector3(0.0f, -300.0f, test.ReaderZ);
        linked->BaseGeom()->m_vPos = ZVector3(0.0f, 700.0f, test.LinkedZ);
        sQueryLnkObjLocation request{linked->GetRef(), !test.Near};
        EXPECT_EQ(event->Command(Message("MSG_DETERMINELNKOBJLOC"), &request), 0);
        EXPECT_EQ(request.m_bLocatedNearToKeycardReader, test.Near);
    }
    EXPECT_EQ(door->Replies, 5);
}

TEST_F(GameEventsRTTITest, KeycardPostLoadDispatchesResetOnlyForSavedGame)
{
    KeycardResetProbe reader;
    reader.InitBaseConRout(&CKeycardReader::CKeycardReader_Producer.m_Data);
    ZEventBase* event = &reader;
    EventOutputStream level(ISerializerStream::CONTENT_LevelFile);
    EventOutputStream saved(ISerializerStream::CONTENT_SavedGame);
    EXPECT_TRUE(event->PostLoad(level));
    EXPECT_EQ(reader.ResetCalls, 0);
    EXPECT_TRUE(event->PostLoad(saved));
    EXPECT_EQ(reader.ResetCalls, 1);
    EXPECT_EQ(level.TokenCalls, 0u);
    EXPECT_EQ(saved.TokenCalls, 0u);
}

TEST_F(GameEventsRTTITest, ExplosionConstructorAndIdleVirtualDispatchLeaveStateUnchanged)
{
    auto* explosion = MakeEvent<CExplosionController>("ExplosionController");
    ASSERT_NE(explosion, nullptr);
    EXPECT_FALSE(explosion->m_bExploded);
    EXPECT_FALSE(explosion->m_bExploding);
    EXPECT_EQ(explosion->m_rAfterEffectGeomsToActivate.Count(), 0u);
    EXPECT_EQ(explosion->m_rAfterEffectGeomsToInactivate.Count(), 0u);
    explosion->m_fHitPoints = 42.0f;
    explosion->m_iNumberOfTargets = 7;
    explosion->m_iTargetCheck = 3;
    ZEventBase* event = explosion;
    EXPECT_EQ(event->Command(Message("GameEvents.Unhandled"), nullptr), 0);
    event->FrameUpdate();
    EXPECT_FALSE(explosion->m_bExploded);
    EXPECT_FALSE(explosion->m_bExploding);
    EXPECT_FLOAT_EQ(explosion->m_fHitPoints, 42.0f);
    EXPECT_EQ(explosion->m_iNumberOfTargets, 7u);
    EXPECT_EQ(explosion->m_iTargetCheck, 3u);
}

TEST_F(GameEventsRTTITest, ExplosionInit2CallsVirtualResetRatherThanQualifiedReset)
{
    ExplosionResetProbe explosion;
    explosion.InitBaseConRout(&CExplosionController::CExplosionController_Producer.m_Data);
    ZEventBase* event = &explosion;
    event->Init2();
    EXPECT_EQ(explosion.ResetCalls, 1);
    EXPECT_FALSE(explosion.m_bExploded);
    EXPECT_FALSE(explosion.m_bExploding);
}

TEST_F(GameEventsRTTITest, ExplosionInheritedSavedGameSerializationIncludesOnlyHitPoints)
{
    auto* explosion = MakeEvent<CExplosionController>("ExplosionController");
    ASSERT_NE(explosion, nullptr);
    explosion->m_fHitPoints = 37.5f;
    EventOutputStream stream(ISerializerStream::CONTENT_SavedGame);
    ZEventBase* event = explosion;
    event->SaveObject(stream);
    EXPECT_EQ(stream.AnonymousTypes, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_Float32}));
    EXPECT_EQ(stream.AnonymousFloats, (std::vector<float>{37.5f}));
    EXPECT_TRUE(stream.AnonymousNumbers.empty());
    EXPECT_TRUE(stream.ArrayCounts.empty());
    EXPECT_EQ(stream.UnexpectedCalls, 0);
}
