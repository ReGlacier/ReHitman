#include <BloodMoney/Game/ZHM3BriefingControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/GUI/XMLInterface/System/ZAddResourcesBriefing.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;
    using Bytes = std::vector<uint8_t>;

    static_assert(sizeof(ZHM3BriefingControl) == 0x74);
    static_assert(!std::has_virtual_destructor_v<ZHM3BriefingControl>);
    static_assert(sizeof(ZAddResourcesBriefing) == sizeof(CBaseEvent<ZGROUP>));
    static_assert(std::is_same_v<decltype(&ZHM3BriefingControl::Update), void (ZHM3BriefingControl::*)()>);

    struct Entry { const char* Name; uint8_t Flags; Bytes Data; };

    void AppendString(Bytes& bytes, const char* text)
    {
        bytes.insert(bytes.end(), text, text + std::strlen(text) + 1);
    }

    Bytes Text(const char* text, uint32_t sound = 0)
    {
        Bytes bytes;
        AppendString(bytes, text);
        if (sound)
            for (int shift = 0; shift < 32; shift += 8) bytes.push_back(static_cast<uint8_t>(sound >> shift));
        return bytes;
    }

    Bytes Table(std::initializer_list<Entry> entries)
    {
        const size_t header = entries.size() ? entries.size() * 4 - 3 : 1;
        Bytes bytes(header, 0);
        bytes[0] = static_cast<uint8_t>(entries.size());
        size_t index = 0;
        for (const auto& entry : entries)
        {
            if (index)
            {
                const auto offset = static_cast<uint32_t>(bytes.size() - header);
                for (int byte = 0; byte < 4; ++byte) bytes[index * 4 - 3 + byte] = static_cast<uint8_t>(offset >> (byte * 8));
            }
            AppendString(bytes, entry.Name);
            bytes.push_back(entry.Flags);
            bytes.insert(bytes.end(), entry.Data.begin(), entry.Data.end());
            ++index;
        }
        return bytes;
    }

    Bytes Locale()
    {
        const auto target = Table({{"Type", 1, Text("Target")}});
        const auto escape = Table({{"Type", 1, Text("Escape")}});
        const auto objectives = Table({
            {"1", 0, target}, {"2", 0, escape}, {"3", 0, target},
            {"4", 0, target}, {"5", 0, target}, {"6", 0, target},
            {"Hints", 0, Table({{"Hint1", 1, Text("Hint")}})}
        });
        return Table({
            {"M04", 0, Table({{"MissionObjectives", 0, objectives}})},
            {"M06", 0, Table({{"MissionObjectives", 0, objectives}})},
            {"M11", 0, Table({{"MissionObjectives", 0, objectives}})},
            {"M13", 0, Table({
                {"MissionBriefing", 0, Table({
                    {"M13_MB_01D", 0x21, Text("First speech", 0x1111)},
                    {"M13_MB_02D", 0x21, Text("Second speech", 0x2222)},
                    {"M13_MB_10D", 0x21, Text("Tenth speech", 0xAAAA)}
                })},
                {"MissionObjectives", 0, objectives}
            })}
        });
    }

    // Same zeroed union construction and menu cleanup as ZStartMission_Tests.
    class BriefingGame
    {
    public:
        BriefingGame() : Storage{} { znew_placement(&Game); }
        ~BriefingGame()
        {
            auto* menus = static_cast<ZHM3MenuElements*>(Game.m_pMenuElements);
            if (menus->m_pHM3MenuFactory)
            {
                auto*& stats = menus->m_pHM3MenuFactory->m_pOnlineLevelStats;
                ZUniMemory::Delete(static_cast<ZOnlineLevelStats*>(stats));
                stats = nullptr;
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
            Game.~ZHM3GameData();
        }
        union { uint8_t Storage[sizeof(ZHM3GameData)]; ZHM3GameData Game; };
    };

    class BriefingStream final : public ISerializerStream
    {
    public:
        BriefingStream() : ISerializerStream(TYPE_Tags, CONTENT_SavedGame) {}
        ~BriefingStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { Names.emplace_back(name); return ZToken::Void; }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void* data, unsigned int size) override
        {
            if (Saving) Raw.emplace_back(static_cast<uint8_t*>(data), static_cast<uint8_t*>(data) + size);
            else
            {
                const auto& bytes = Raw.at(RawCursor++);
                ASSERT_EQ(bytes.size(), size);
                std::memcpy(data, bytes.data(), size);
            }
        }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t& value) override { Number(value); }
        void ExchangeData(int8_t& value) override { Number(value); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool& value) override { Number(value); }
        template <typename T> void Number(T& value)
        {
            if (Saving) Numbers.push_back(static_cast<uint32_t>(value));
            else value = static_cast<T>(Numbers.at(NumberCursor++));
        }
        bool Saving = true;
        size_t NumberCursor = 0, RawCursor = 0;
        std::vector<uint32_t> Numbers;
        std::vector<Bytes> Raw;
        std::vector<std::string> Names;
        std::vector<EPropertyType> Types;
    };

    class BriefingSound final : public ZDllSoundWintel
    {
    public:
        ZREF AddSound2d(int index) override
        {
            Created.push_back(index);
            return FailCreation ? 0u : 0x100u + static_cast<uint32_t>(Created.size());
        }
        ZSoundObject* SRefToPtr(ZREF ref) override { return Live && ref == LiveRef ? Object : nullptr; }
        std::vector<int> Created;
        ZSoundObject* Object = nullptr;
        ZREF LiveRef = 0x101;
        bool Live = true;
        bool FailCreation = false;
    };

    class BriefingLeaf final : public ZGEOM
    {
    public:
        using ZGEOM::ZGEOM;
        void CalcCenSize() override {}
    };

    class BriefingResourceGroup final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        ZGEOM* FindGeom(const char* name, ZBaseGeom* continuation) override
        {
            EXPECT_EQ(continuation, nullptr);
            Searches.emplace_back(name);
            return std::strcmp(name, "matching") == 0 || std::strcmp(name, "<NONAME>") == 0 ? Destination : nullptr;
        }
        ZGROUP* Destination = nullptr;
        std::vector<std::string> Searches;
    };

    class BriefingDestinationGroup final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void AttachGeom(ZGEOM* geom, bool calculateBounds) override
        {
            EXPECT_TRUE(calculateBounds);
            Attached.push_back(geom);
            auto* source = geom->BaseGeom()->ParentGroup();
            ASSERT_NE(source, nullptr);
            ASSERT_EQ(source->m_pGroupFirst, geom->BaseGeom());
            source->m_pGroupFirst = geom->BaseGeom()->Next();
            geom->BaseGeom()->SetParent(nullptr);
            geom->BaseGeom()->SetNext(nullptr);
        }
        std::vector<ZGEOM*> Attached;
    };

    // Only the destination transport is observed; Init2 performs real group/name/ref traversal.
    class BriefingGeometry
    {
    public:
        explicit BriefingGeometry(ZEngineDataBase& engine)
            : Engine(engine), PreviousEngineBuffer(engine.m_pGeomBuffer), PreviousBuffer(ZGeomBuffer::m_Instance),
              PreviousEvents(ZEventBuffer::m_Instance), PreviousLists(ZGeomEventList::m_pGeomEventListBuffers),
              PreviousDeleteType(ZGeomBuffer::m_lDeleteGeomType), PreviousName(g_pGeomName), PreviousBase(g_pBaseGeom),
              PreviousDirectRef(ZEventBase::m_DirectRef), PreviousLock(ZEventBase::m_LockCreation),
              PreviousStatus(ZEventBase::m_DefaultStatus)
        {
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            Engine.m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 16384, 4096, 8192);
        }
        ~BriefingGeometry()
        {
            for (auto it = Events.rbegin(); it != Events.rend(); ++it)
            {
                (*it)->m_pBaseGeom = nullptr;
                (*it)->Delete();
            }
            for (auto* geom : Geoms)
            {
                geom->BaseGeom()->SetParent(nullptr);
                geom->BaseGeom()->SetPrev(nullptr);
                geom->BaseGeom()->SetNext(nullptr);
                if (geom->IsDerivedFrom<ZGROUP>())
                {
                    auto* group = static_cast<ZGROUP*>(geom);
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
            }
            for (auto it = Geoms.rbegin(); it != Geoms.rend(); ++it)
            {
                auto* base = (*it)->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(*it);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Engine.m_pGeomBuffer);
            Engine.m_pGeomBuffer = PreviousEngineBuffer;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZEventBase::m_DefaultStatus = PreviousStatus;
        }
        template <typename T> T* Make(const char* name)
        {
            auto* base = znew_placement(Engine.m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name ? name : "", base);
            if (!name)
            {
                // SetName requires a string; exercise the native unnamed state only after construction.
                Engine.DeleteCheck(const_cast<char*>(base->m_Name));
                base->m_Name = nullptr;
            }
            Geoms.push_back(geom);
            return geom;
        }
        ZAddResourcesBriefing* MakeEvent()
        {
            auto* event = static_cast<ZAddResourcesBriefing*>(ZBaseConRout::GetFactory().Create("ZAddResourcesBriefing"));
            if (event) Events.push_back(event);
            return event;
        }
        ZEngineDataBase& Engine;
        ZGeomBuffer* PreviousEngineBuffer;
        ZGeomBuffer* PreviousBuffer;
        ZEventBuffer* PreviousEvents;
        ZGeomEventListBuffers* PreviousLists;
        uint32_t PreviousDeleteType;
        const char* PreviousName;
        ZBaseGeom* PreviousBase;
        uint32_t PreviousDirectRef;
        bool PreviousLock;
        ZEventBase::EStatus PreviousStatus;
        std::vector<ZGEOM*> Geoms;
        std::vector<ZAddResourcesBriefing*> Events;
    };

    class BriefingControlTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            FrameReady = g_hFrameReady;
            EngineReady = g_hSoundEngineReady;
            Processed = g_hCmdFrameProcessed;
            g_hFrameReady = g_hSoundEngineReady = g_hCmdFrameProcessed = nullptr;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            const bool init = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = init;
            SysInterface().m_pConfiguration = Configuration;
            SysInterface().m_pSoundDll = nullptr;
            Owner = ZUniMemory::New<BriefingGame>();
            Owner->Game.m_LevelLinking.m_sProfile = {};
            SetLevel("M13");
            Data = Locale();
            Resources.m_pBuffer = Data.data();
            PreviousResources = EngineData().m_pLocaleResources;
            EngineData().m_pLocaleResources = &Resources;
        }
        void TearDown() override
        {
            SysInterface().m_pSoundDll = nullptr;
            ZUniMemory::Delete(Owner);
            g_pGameData = PreviousGame;
            EngineData().m_pLocaleResources = PreviousResources;
            Resources.m_pBuffer = nullptr;
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            if (g_hFrameReady) CloseHandle(g_hFrameReady);
            if (g_hSoundEngineReady) CloseHandle(g_hSoundEngineReady);
            if (g_hCmdFrameProcessed) CloseHandle(g_hCmdFrameProcessed);
            g_hFrameReady = FrameReady;
            g_hSoundEngineReady = EngineReady;
            g_hCmdFrameProcessed = Processed;
        }
        void SetLevel(const char* level)
        {
            auto& linking = Owner->Game.m_LevelLinking;
            for (int i = 0; i < 13; ++i)
                if (std::strcmp(ZLevelLinking::LevelNumToName(i), level) == 0)
                    linking.m_sProfile.m_aDifficulties[linking.m_sProfile.m_iDifficulty].m_iCurrentLevel = i;
        }
        ZHM3BriefingControl& Control() { return Owner->Game.m_BriefingControl; }
        BriefingGame* Owner = nullptr;
        ZGameData* PreviousGame = nullptr;
        CConfiguration* Configuration = nullptr;
        ResourceCollection Resources;
        ResourceCollection* PreviousResources = nullptr;
        Bytes Data;
        HANDLE FrameReady = nullptr, EngineReady = nullptr, Processed = nullptr;
    };
}

TEST(BriefingControlLayout, ConstructorInitializesOnlyNativeSoundTail)
{
    union Storage
    {
        Storage() { std::memset(Bytes, 0x5A, sizeof(Bytes)); }
        ~Storage() {}
        uint8_t Bytes[sizeof(ZHM3BriefingControl)];
        ZHM3BriefingControl Control;
    } storage;
    auto* control = znew_placement(&storage.Control);
    EXPECT_EQ(control->m_iSpeaking, 0);
    EXPECT_FALSE(control->m_bSpoken);
    EXPECT_EQ(control->m_lObjectiveHiddenFlags, 0);
    EXPECT_EQ(control->m_lObjectiveCompletedFlags, 0);
    for (int i = 0; i < 6; ++i)
    {
        EXPECT_STREQ(control->m_aszChangedObjectiveTexts[i], "");
        EXPECT_STREQ(control->m_aszChangedObjectivePaths[i], "");
        EXPECT_EQ(control->m_aiSoundRefs[i], 0x5A5A5A5Au);
    }
    for (int i = 6; i < 11; ++i) EXPECT_EQ(control->m_aiSoundRefs[i], 0u);
    EXPECT_EQ(control->m_aiSoundRefs[11], 0x5A5A5A5Au);
    control->~ZHM3BriefingControl();
}

TEST_F(BriefingControlTest, GameDataPreFrameHookAdvancesBriefingWithoutMenuOrAudioGates)
{
    auto& control = Control();
    control.m_iSpeaking = 3;
    Glacier::ZGameData* game = &Owner->Game;
    game->PreFrameUpdate();
    EXPECT_EQ(control.m_iSpeaking, 2);
    control.m_aiSoundRefs[0] = 0;
    game->PreFrameUpdate();
    EXPECT_EQ(control.m_iSpeaking, 0);
}

TEST_F(BriefingControlTest, ObjectiveFlagsRetainExistenceAndHiddenSemantics)
{
    auto& control = Control();
    EXPECT_TRUE(control.ObjectiveExists(1, false));
    EXPECT_FALSE(control.ObjectiveExists(7, true));
    control.HideObjective(1);
    EXPECT_FALSE(control.ObjectiveExists(1, false));
    EXPECT_TRUE(control.ObjectiveExists(1, true));
    control.CompleteObjective(1, false);
    EXPECT_TRUE(control.IsObjectiveCompleted(1));
    control.UnCompleteObjective(1);
    EXPECT_FALSE(control.IsObjectiveCompleted(1));
    control.UnHideObjective(1);
    EXPECT_TRUE(control.ObjectiveExists(1, false));
    control.HideObjective(7);
    control.CompleteObjective(7, false);
    EXPECT_EQ(control.m_lObjectiveHiddenFlags, 0);
    EXPECT_EQ(control.m_lObjectiveCompletedFlags, 0);
}

TEST_F(BriefingControlTest, TargetCountStopsAtFirstHiddenOrMissingObjective)
{
    auto& control = Control();
    const int level = Owner->Game.m_LevelLinking.GetCurrentLevelNum();
    EXPECT_EQ(control.GetNumberOfTargetObjectives(level), 5);
    control.HideObjective(2);
    EXPECT_EQ(control.GetNumberOfTargetObjectives(level), 1);
    control.UnHideObjective(2);
    control.HideObjective(1);
    EXPECT_EQ(control.GetNumberOfTargetObjectives(level), 0);
    EXPECT_EQ(control.GetNumberOfTargetObjectives(0), 0);
}

TEST_F(BriefingControlTest, ChangedTextAndPathsUseHiddenObjectivesButRejectMissingOnes)
{
    auto& control = Control();
    control.HideObjective(1);
    control.ChangeObjectiveText(1, "M13/MissionObjectives/1/Type");
    control.ChangeObjectivePath(1, "/objectives/alternate");
    EXPECT_STREQ(control.GetChangedObjectiveText(1), "Target");
    EXPECT_STREQ(control.GetChangedObjectivePath(1), "/objectives/alternate");
    EXPECT_EQ(control.GetChangedObjectiveText(7), nullptr);
    EXPECT_EQ(control.GetChangedObjectivePath(7), nullptr);
    control.ClearChangedObjectiveText(1);
    control.ClearChangedObjectivePath(1);
    EXPECT_STREQ(control.GetChangedObjectiveText(1), "");
    EXPECT_STREQ(control.GetChangedObjectivePath(1), "");
}

TEST_F(BriefingControlTest, HintsAndSpeechTextUseNativeKeyFormatting)
{
    EXPECT_TRUE(Control().HintExists(1));
    EXPECT_FALSE(Control().HintExists(2));
    EXPECT_STREQ(Control().GetBriefingSpeechText(1), "First speech");
    EXPECT_STREQ(Control().GetBriefingSpeechText(10), "Tenth speech");
    EXPECT_EQ(Control().GetBriefingSpeechText(3), nullptr);
}

TEST_F(BriefingControlTest, InitialHiddenObjectiveTableMatchesThreePcRowsAndGameGate)
{
    for (const auto& entry : {std::pair{"M04", 0x30}, {"M06", 0x20}, {"M11", 0x18}, {"M13", 0}})
    {
        SetLevel(entry.first);
        Control().m_lObjectiveHiddenFlags = 1;
        Control().HideInitialObjectives();
        EXPECT_EQ(Control().m_lObjectiveHiddenFlags, entry.second | 1);
    }
    SetLevel("M04");
    std::strcpy(Owner->Game.m_LevelLinking.m_sProfile.m_szName, "SingleSceneRun");
    Control().m_lObjectiveHiddenFlags = 0;
    Control().HideInitialObjectives();
    EXPECT_EQ(Control().m_lObjectiveHiddenFlags, 0);
}

TEST_F(BriefingControlTest, LoadSavePreservesNativeTypesOrderingAndZeroLengthLoadBehavior)
{
    auto& control = Control();
    control.m_lObjectiveHiddenFlags = 0x12;
    control.m_lObjectiveCompletedFlags = 0x21;
    control.m_bSpoken = true;
    std::strcpy(control.m_aszChangedObjectiveTexts[0], "Text");
    std::strcpy(control.m_aszChangedObjectivePaths[0], "Path");
    BriefingStream stream;
    control.LoadSave(stream, true);
    ASSERT_EQ(stream.Numbers.size(), 15u);
    EXPECT_EQ(stream.Types[0], ISerializerStream::PT_Char);
    EXPECT_EQ(stream.Types[1], ISerializerStream::PT_Char);
    EXPECT_EQ(stream.Types[2], ISerializerStream::PT_Bool);
    EXPECT_EQ(stream.Types[3], ISerializerStream::PT_UInt32);
    ASSERT_EQ(stream.Raw.size(), 2u);
    EXPECT_EQ(stream.Raw[0].size(), 5u);
    EXPECT_EQ(stream.Names[0], "m_lObjectiveHiddenFlags");
    EXPECT_EQ(stream.Names[3], "length");
    EXPECT_EQ(stream.Names[4], "str");
    control.m_lObjectiveHiddenFlags = 0;
    control.m_lObjectiveCompletedFlags = 0;
    control.m_bSpoken = false;
    std::strcpy(control.m_aszChangedObjectiveTexts[0], "Overwritten");
    std::strcpy(control.m_aszChangedObjectiveTexts[1], "Retained");
    control.m_iSpeaking = 2;
    stream.Saving = false;
    control.LoadSave(stream, false);
    EXPECT_EQ(control.m_lObjectiveHiddenFlags, 0x12);
    EXPECT_EQ(control.m_lObjectiveCompletedFlags, 0x21);
    EXPECT_TRUE(control.m_bSpoken);
    EXPECT_STREQ(control.m_aszChangedObjectiveTexts[0], "Text");
    EXPECT_STREQ(control.m_aszChangedObjectivePaths[0], "Path");
    EXPECT_STREQ(control.m_aszChangedObjectiveTexts[1], "Retained");
    EXPECT_EQ(control.m_iSpeaking, 2);
}

TEST_F(BriefingControlTest, PlaySpeechWithoutDllAndAlreadySpeakingRetainNativeGates)
{
    auto& control = Control();
    control.PlaySpeech(false);
    EXPECT_TRUE(control.m_bSpoken);
    EXPECT_EQ(control.m_iSpeaking, 0);
    for (int i = 0; i < 11; ++i) EXPECT_EQ(control.m_aiSoundRefs[i], 0u);
    control.m_aiSoundRefs[0] = 123;
    control.PlaySpeech(false);
    EXPECT_EQ(control.m_aiSoundRefs[0], 123u);
    control.PlaySpeech(true);
    EXPECT_EQ(control.m_aiSoundRefs[0], 0u);
    control.m_iSpeaking = 2;
    control.m_aiSoundRefs[0] = 456;
    control.PlaySpeech(true);
    EXPECT_EQ(control.m_aiSoundRefs[0], 456u);
    EXPECT_EQ(control.m_iSpeaking, 2);
    EXPECT_TRUE(control.m_bSpoken);
}

TEST_F(BriefingControlTest, SpeechWaitsTwoUpdatesAndAdvancesOnMissingSoundReference)
{
    BriefingSound sound;
    ZSoundObject object;
    sound.Object = &object;
    SysInterface().m_pSoundDll = &sound;
    SysInterface().m_fActualTime.secs = 4096;
    auto& control = Control();
    control.PlaySpeech(true);
    ASSERT_EQ(control.m_iSpeaking, 3);
    EXPECT_FLOAT_EQ(control.m_fStartTime, 4.0f);
    EXPECT_EQ(control.m_aiSoundRefs[0], 0x1111u);
    EXPECT_EQ(control.m_aiSoundRefs[1], 0x2222u);
    EXPECT_EQ(control.m_aiSoundRefs[2], 0u);
    control.Update();
    EXPECT_EQ(control.m_iSpeaking, 2);
    EXPECT_TRUE(sound.Created.empty());
    control.Update();
    ASSERT_EQ(sound.Created.size(), 1u);
    EXPECT_EQ(sound.Created[0], 0x1111);
    EXPECT_EQ(control.m_iSpeaking, 1);
    EXPECT_EQ(object.GetPriority(), 8u);
    EXPECT_FLOAT_EQ(object.m_fVolumeAttenuation[0], 1.0f);
    int ref = 0;
    EngineData().GetSceneCom()->GetVal("MissionBriefing", &ref);
    EXPECT_EQ(ref, 0x101);
    control.Update();
    EXPECT_EQ(sound.Created.size(), 1u);
    sound.Live = false;
    SysInterface().m_fActualTime.secs = 8192;
    control.Update();
    ASSERT_EQ(sound.Created.size(), 2u);
    EXPECT_EQ(sound.Created[1], 0x2222);
    EXPECT_EQ(control.m_iCurrentSpeechIdx, 1);
    EXPECT_FLOAT_EQ(control.m_fStartTime, 8.0f);
    control.Update();
    EXPECT_EQ(control.m_iCurrentSpeechIdx, 2);
    EXPECT_EQ(control.m_iSpeaking, 1);
    control.Update();
    EXPECT_EQ(control.m_iSpeaking, 0);
    SysInterface().m_pSoundDll = nullptr;
}

TEST_F(BriefingControlTest, SpeechCreationFailureStopsOnThatUpdate)
{
    BriefingSound sound;
    sound.FailCreation = true;
    SysInterface().m_pSoundDll = &sound;
    Control().PlaySpeech(true);
    Control().Update();
    Control().Update();
    EXPECT_EQ(Control().m_iSpeaking, 0);
    EXPECT_EQ(Control().m_aiSoundRefs[0], 0u);
    EXPECT_EQ(sound.Created.size(), 1u);
    SysInterface().m_pSoundDll = nullptr;
}

TEST_F(BriefingControlTest, StopSpeechClearsStalePrefixAndStopsAtFirstZero)
{
    auto& control = Control();
    control.m_iSpeaking = 3;
    control.m_aiSoundRefs[0] = 123;
    control.m_aiSoundRefs[1] = 456;
    control.m_aiSoundRefs[2] = 0;
    control.m_aiSoundRefs[3] = 789;
    control.StopSpeech();
    EXPECT_EQ(control.m_iSpeaking, 0);
    EXPECT_EQ(control.m_aiSoundRefs[0], 0u);
    EXPECT_EQ(control.m_aiSoundRefs[1], 0u);
    EXPECT_EQ(control.m_aiSoundRefs[3], 789u);
}

TEST_F(BriefingControlTest, ResourceEventTransfersFirstChildrenSkipsMissingNamesAndStopsAtNonGroup)
{
    BriefingGeometry geometry(EngineData());
    auto* root = geometry.Make<BriefingResourceGroup>("resources");
    auto* destination = geometry.Make<BriefingDestinationGroup>("destination");
    root->Destination = destination;
    auto* owner = geometry.Make<ZGROUP>("briefing");
    auto* missing = geometry.Make<ZGROUP>("missing");
    auto* matching = geometry.Make<ZGROUP>("matching");
    auto* unnamed = geometry.Make<ZGROUP>(nullptr);
    auto* end = geometry.Make<BriefingLeaf>("not a group");
    auto* afterEnd = geometry.Make<ZGROUP>("matching");
    owner->m_pGroupFirst = missing->BaseGeom();
    missing->BaseGeom()->SetNext(matching->BaseGeom());
    matching->BaseGeom()->SetNext(unnamed->BaseGeom());
    unnamed->BaseGeom()->SetNext(end->BaseGeom());
    end->BaseGeom()->SetNext(afterEnd->BaseGeom());
    auto* first = geometry.Make<BriefingLeaf>("first");
    auto* second = geometry.Make<BriefingLeaf>("second");
    auto* third = geometry.Make<BriefingLeaf>("third");
    first->BaseGeom()->SetParent(matching->BaseGeom());
    second->BaseGeom()->SetParent(matching->BaseGeom());
    first->BaseGeom()->SetNext(second->BaseGeom());
    matching->m_pGroupFirst = first->BaseGeom();
    third->BaseGeom()->SetParent(unnamed->BaseGeom());
    unnamed->m_pGroupFirst = third->BaseGeom();
    EngineData().GetSceneCom()->SetVal("rResourceGroup", static_cast<int>(root->GetRef()));
    auto* event = geometry.MakeEvent();
    ASSERT_NE(event, nullptr);
    event->m_pBaseGeom = owner;
    event->Init2();
    event->m_pBaseGeom = nullptr;
    EXPECT_EQ(root->Searches, (std::vector<std::string>{"missing", "matching", "<NONAME>"}));
    EXPECT_EQ(destination->Attached, (std::vector<ZGEOM*>{first, second, third}));
    EXPECT_EQ(matching->m_pGroupFirst, nullptr);
    EXPECT_EQ(unnamed->m_pGroupFirst, nullptr);
}

TEST_F(BriefingControlTest, ResourceEventMatchesPcMetadataAndNoResourceEarlyExit)
{
    BriefingGeometry geometry(EngineData());
    auto* event = geometry.MakeEvent();
    ASSERT_NE(event, nullptr);
    EXPECT_EQ(&event->GetProperties(), &ZAddResourcesBriefing::Info);
    EXPECT_EQ(ZAddResourcesBriefing::Info.First, nullptr);
    EXPECT_EQ(ZAddResourcesBriefing::Info.Super, &ZEventBase::Info);
    EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_AboveNormal);
    EXPECT_EQ(ZBaseConRout::GetFactory().Find("ZAddResourcesBriefing"),
              &ZAddResourcesBriefing::ZAddResourcesBriefing_Producer2.m_Data);
    EXPECT_EQ(ZBaseConRout::GetFactory().Find("ZGROUP_ZAddResourcesBriefing"),
              &ZAddResourcesBriefing::ZAddResourcesBriefing_Producer.m_Data);
    EngineData().GetSceneCom()->SetVal("rResourceGroup", 0);
    event->m_pBaseGeom = nullptr;
    EXPECT_NO_FATAL_FAILURE(event->Init2());
}
