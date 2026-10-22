#include <BloodMoney/Game/ZHitmanAnim.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(std::is_convertible_v<ZHitmanAnim*, ZSTDOBJ*>);
    static_assert(!std::is_abstract_v<ZHitmanAnim>);
    static_assert(std::is_constructible_v<ZHitmanAnim, const char*, ZBaseGeom*>);
    using TypedCopy = void (ZHitmanAnim::*)(const ZHitmanAnim*);
    static_assert(std::is_same_v<decltype(static_cast<TypedCopy>(&ZHitmanAnim::CopyData)), TypedCopy>);

    template <typename T>
    struct SavedValue
    {
        T& Value;
        T Previous;
        explicit SavedValue(T& value) : Value(value), Previous(value) {}
        ~SavedValue() { Value = Previous; }
    };

    class CopyProbe final : public ZHitmanAnim
    {
    public:
        using ZHitmanAnim::ZHitmanAnim;
        void CopyData(const ZHitmanAnim* source) override
        {
            ++TypedCopies;
            ZHitmanAnim::CopyData(source);
        }
        void CopyData(const ZGEOM*) override { ++GeomCopies; }
        void CopyExData(const ZGEOM* source) override
        {
            ++ExtraCopies;
            CollectionAtBaseCopy = m_AnimCollection;
            ZGEOM::CopyExData(source);
        }
        int TypedCopies = 0;
        int GeomCopies = 0;
        int ExtraCopies = 0;
        ZRTString CollectionAtBaseCopy;
    };

    // A real ZHitmanAnim object with deliberately incompatible engine RTTI avoids
    // passing an unrelated C++ object through a falsely typed source pointer.
    class WrongTypeSource final : public ZHitmanAnim
    {
    public:
        using ZHitmanAnim::ZHitmanAnim;
        uint32_t GetObjectId() const override { return ZSTDOBJ::m_Id; }
    };

    class UntouchedStream final : public ISerializerStream
    {
    public:
        UntouchedStream() : ISerializerStream(TYPE_Tags, CONTENT_LevelFile) {}
        ~UntouchedStream() override { ISerializerStream::End(); }
        void Skip() override { ++Calls; }
        void End() override { ++Calls; ISerializerStream::End(); }
        bool IsSaving() const override { ++Calls; return false; }
        void ExchangeContainer(ZToken, unsigned int*) override { ++Calls; }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ++Calls; }
        void ExchangeREF(ZToken, IREFConverter*) override { ++Calls; }
        void ExchangeReftab(ZToken, REFTAB*) override { ++Calls; }
        ZToken GetToken(const char*) override { ++Calls; return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override { ++Calls; }
        void EndArray() override { ++Calls; }
        void ExchangeHeader(ZToken, EPropertyType) override { ++Calls; }
        void ExchangeFooter(EPropertyType) override { ++Calls; }
        void ExchangeData(ZSerializable*) override { ++Calls; }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ++Calls; }
        void ExchangeData(void*, const ZEnumInfo*) override { ++Calls; }
        void ExchangeData(zstring&) override { ++Calls; }
        void ExchangeData(const char*&) override { ++Calls; }
        void ExchangeData(double&) override { ++Calls; }
        void ExchangeData(float&) override { ++Calls; }
        void ExchangeData(uint8_t&) override { ++Calls; }
        void ExchangeData(int8_t&) override { ++Calls; }
        void ExchangeData(uint16_t&) override { ++Calls; }
        void ExchangeData(int16_t&) override { ++Calls; }
        void ExchangeData(uint32_t&) override { ++Calls; }
        void ExchangeData(int32_t&) override { ++Calls; }
        void ExchangeData(bool&) override { ++Calls; }
        mutable int Calls = 0;
    };

    class ZHitmanAnimTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x20000, 4096, 0x10000);
            BaselineEventRefs = ZEventBuffer::Instance().m_EventRefs->Count();
        }
        void TearDown() override
        {
            DestroyGeoms();
            EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), BaselineEventRefs);
            EngineFixture::TearDown();
        }
        ZGEOM* FromFactory(const char* name)
        {
            auto* base = ZGeomBuffer::Instance().AllocGeom(name, 0x200448u, nullptr);
            if (!base) return nullptr;
            auto* geom = base->GetGeom();
            if (geom) Geoms[NumGeoms++] = {geom, true};
            return geom;
        }
        template <typename T>
        T* Make(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms[NumGeoms++] = {geom, false};
            return geom;
        }
        void DestroyGeoms()
        {
            while (NumGeoms)
            {
                const auto entry = Geoms[--NumGeoms];
                if (entry.Pooled)
                {
                    entry.Geom->Delete();
                }
                else
                {
                    auto* base = entry.Geom->BaseGeom();
                    base->m_lControl |= 0x80000000u;
                    ZUniMemory::Delete(entry.Geom);
                    base->m_pExtraGeom = nullptr;
                    base->~ZBaseGeom();
                }
            }
        }

    private:
        struct GeomEntry { ZGEOM* Geom; bool Pooled; };
        GeomEntry Geoms[16]{};
        int NumGeoms = 0;
        uint32_t BaselineEventRefs = 0;
        SavedValue<ZGeomBuffer*> Buffer{ZGeomBuffer::m_Instance};
        SavedValue<ZEventBuffer*> Events{ZEventBuffer::m_Instance};
        SavedValue<ZGeomEventListBuffers*> Lists{ZGeomEventList::m_pGeomEventListBuffers};
        SavedValue<uint32_t> DeleteType{ZGeomBuffer::m_lDeleteGeomType};
        SavedValue<const char*> Name{g_pGeomName};
        SavedValue<ZBaseGeom*> Base{g_pBaseGeom};
    };

    struct EmptyMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        EmptyMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(EmptyMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(EmptyMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(EmptyMaterials, Data);
        }
    };

    class AnimInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    class ZHitmanAnimPostLoadTest : public ZHitmanAnimTest
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            ZHitmanAnimTest::SetUp();
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().m_bUseGameController = false;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                SavedValue<bool> init(CConfiguration::m_bInitConfig);
                CConfiguration::m_bInitConfig = false;
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
            Input = ZUniMemory::New<AnimInput>();
            SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1);
            Action::instance = Actions;
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Player = Make<ZHitman3>("Ground");
            Player->ZIKLNKOBJ::CreateActionDispatcher();
            Game->m_Hitman3 = Player;
        }
        void TearDown() override
        {
            auto* consoleStrafe = static_cast<ZHitman3ControlConsoleStrafe*>(Player->m_pControlConsoleStrafe);
            Player->m_AnimVariations.SetBuffer(nullptr);
            DestroyGeoms();
            ZUniMemory::Delete(consoleStrafe);
            Game->m_Hitman3 = nullptr;
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame.Previous;
            ZUniMemory::Delete(Actions);
            Action::instance = PreviousActions.Previous;
            ZUniMemory::Delete(Input);
            SysInput::instance = PreviousInput.Previous;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            ZHitmanAnimTest::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
        }
        void SeedPlayerCollection()
        {
            Player->animCollectionName = "previous.anim";
            Player->m_AnimVariations.SetBuffer(reinterpret_cast<const char*>(Variations));
        }
        void ExpectUntouched(const UntouchedStream& stream)
        {
            EXPECT_EQ(stream.Calls, 0);
            EXPECT_FALSE(stream.m_Finished);
        }

        ZHM3GameData* Game = nullptr;
        ZHitman3* Player = nullptr;
        // Same flag/offset-pair format used by the actor PostLoad fixtures.
        int32_t Variations[11] = {1, 0, 0, 0, 6, -1, -1, -1, -1, -1, 4};

    private:
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<SavedResolver> Resolvers;
        EmptyMaterials MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        AnimInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        SavedValue<ZGameData*> PreviousGame{g_pGameData};
        SavedValue<SysInput::ZInterface*> PreviousInput{SysInput::instance};
        SavedValue<ZActionManager*> PreviousActions{Action::instance};
        SavedValue<BS_Runtime::ZMaterialDescriptionDB*> Materials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        SavedValue<TScenePropertyID> ContactDust{ZIKLNKOBJ::ContactDepris};
        SavedValue<TAudioPropertyID> ContactSound{ZLNKWHANDS::m_MaterialProperty_SoundContact};
        SavedValue<TAudioPropertyID> SoundMaterial{ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        SavedValue<ZMSGID> CutSequenceEnd{ZLNKWHANDS::s_msgCutSequenceEnd};
        SavedValue<bool> StaticAnims{ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        SavedValue<float> TurnX{g_fHitmanControlTurnX};
        SavedValue<float> TurnY{g_fHitmanControlTurnY};
        SavedValue<float> ZoomFactor{g_fHitmanControlZoomTurnFactor};
    };
}

TEST(ZHitmanAnimMetadata, PcLayoutAndSingleLevelProperty)
{
    EXPECT_EQ(sizeof(ZHitmanAnim), 0x14u);
    EXPECT_EQ(offsetof(ZHitmanAnim, m_AnimCollection), 0x10u);
    EXPECT_EQ(ZHitmanAnim::m_TypeId, 0x200448u);
    EXPECT_STREQ(ZHitmanAnim::FactoryName, "ZHitmanAnim");
    EXPECT_EQ(ZHitmanAnim::Info.Super, &ZSTDOBJ::Info);
    const auto* property = reinterpret_cast<const RTP::ZDataProperty<ZANIM>*>(ZHitmanAnim::Info.First);
    ASSERT_NE(property, nullptr);
    EXPECT_EQ(property->m_Node.m_Name, nullptr);
    EXPECT_EQ(property->m_Node.m_Filter, 1u);
    EXPECT_EQ(property->m_Node.m_Next, nullptr);
    EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_ZANIM);
    // CLASS_PROPERTY addresses the member relative to ZSerializableBase.
    const auto delta = RTP::SerializableSubobjectDelta<ZHitmanAnim>();
    EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), 0x10u - delta);
}

TEST(ZHitmanAnimMetadata, NativeFactoryResolvesNumericIdAndNameToSameProducer)
{
    auto& factory = ZGEOM::GetFactory();
    const auto* numeric = factory.Find(0x200448u);
    ASSERT_NE(numeric, nullptr) << "Missing native registration for level geometry 0x200448";
    // Geometry producers are keyed by numeric ID; resolve the name through
    // the real registry rather than assuming the event factory's string API.
    const ZGEOMCLASSINFO* named = nullptr;
    unsigned matches = 0;
    for (const auto* producer : factory)
    {
        if (std::strcmp(producer->m_szClassInfoName, "ZHitmanAnim") == 0)
        {
            named = producer;
            ++matches;
        }
    }
    EXPECT_EQ(matches, 1u);
    EXPECT_EQ(named, numeric);
    EXPECT_EQ(numeric, ZHitmanAnim::m_OldClassInfo);
    EXPECT_EQ(numeric->m_lType, 0x200448u);
    EXPECT_EQ(numeric->Size(), 0x14u);
    EXPECT_STREQ(numeric->m_szClassInfoName, "ZHitmanAnim");
    EXPECT_STREQ(numeric->m_szParentClass, "ZSTDOBJ");
}

TEST_F(ZHitmanAnimTest, NativeFactoryConstructsConcreteClassWithNullCollectionAndRtti)
{
    ASSERT_NE(ZGEOM::GetFactory().Find(0x200448u), nullptr);
    auto* geom = FromFactory("animation factory");
    ASSERT_NE(geom, nullptr);
    auto* animation = dynamic_cast<ZHitmanAnim*>(geom);
    ASSERT_NE(animation, nullptr);
    EXPECT_STREQ(animation->Name(), "animation factory");
    EXPECT_EQ(animation->BaseGeom()->GetGeom(), animation);
    EXPECT_EQ(animation->m_AnimCollection.m_StringObject, nullptr);
    EXPECT_EQ(animation->m_AnimCollection.c_str(), nullptr);
    EXPECT_EQ(&animation->GetProperties(), &ZHitmanAnim::Info);
    EXPECT_EQ(animation->GetOldClassInfo(), ZHitmanAnim::m_OldClassInfo);
    EXPECT_EQ(animation->GetObjectId(), ZHitmanAnim::m_Id);

    uint32_t id = 0, mask = 0;
    animation->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, ZHitmanAnim::m_Id);
    EXPECT_EQ(mask, ZHitmanAnim::m_Mask);
    EXPECT_TRUE(animation->IsDerivedFrom<ZHitmanAnim>());
    EXPECT_TRUE(animation->IsDerivedFrom<ZSTDOBJ>());
    EXPECT_TRUE(animation->IsDerivedFrom<ZGEOM>());
}

TEST_F(ZHitmanAnimTest, TypedSlot118CopiesCollectionBeforeQualifiedGeomCopy)
{
    auto* source = Make<ZHitmanAnim>("source");
    auto* target = Make<CopyProbe>("target");
    static_cast<ZRTString&>(source->m_AnimCollection) = "source.anim";
    static_cast<ZRTString&>(target->m_AnimCollection) = "target.anim";
    target->CreateExData();
    ASSERT_NE(target->m_pExData, nullptr);
    ZHitmanAnim* typed = target;

    typed->CopyData(source);

    EXPECT_EQ(target->TypedCopies, 1);
    EXPECT_EQ(target->GeomCopies, 0);
    EXPECT_EQ(target->ExtraCopies, 1);
    EXPECT_STREQ(target->CollectionAtBaseCopy.c_str(), "source.anim");
    EXPECT_EQ(target->m_AnimCollection.m_StringObject, source->m_AnimCollection.m_StringObject);
    EXPECT_EQ(target->m_pExData, nullptr);
    static_cast<ZRTString&>(source->m_AnimCollection) = nullptr;
    EXPECT_STREQ(target->m_AnimCollection.c_str(), "source.anim");
}

TEST_F(ZHitmanAnimTest, TypedCopyRejectsIncompatibleEngineTypeButStillCopiesBaseData)
{
    auto* source = Make<WrongTypeSource>("wrong RTTI");
    auto* target = Make<CopyProbe>("target");
    ASSERT_FALSE(source->IsDerivedFrom<ZHitmanAnim>());
    static_cast<ZRTString&>(source->m_AnimCollection) = "do not copy.anim";
    static_cast<ZRTString&>(target->m_AnimCollection) = "keep.anim";
    target->CreateExData();
    ASSERT_NE(target->m_pExData, nullptr);

    static_cast<ZHitmanAnim*>(target)->CopyData(source);

    EXPECT_STREQ(target->m_AnimCollection.c_str(), "keep.anim");
    EXPECT_STREQ(target->CollectionAtBaseCopy.c_str(), "keep.anim");
    EXPECT_EQ(target->GeomCopies, 0);
    EXPECT_EQ(target->ExtraCopies, 1);
    EXPECT_EQ(target->m_pExData, nullptr);
}

TEST_F(ZHitmanAnimTest, InheritedSlot104CopiesBaseDataWithoutCollection)
{
    auto* source = Make<ZHitmanAnim>("source");
    auto* target = Make<ZHitmanAnim>("target");
    static_cast<ZRTString&>(source->m_AnimCollection) = "source.anim";
    static_cast<ZRTString&>(target->m_AnimCollection) = "keep.anim";
    target->CreateExData();
    ASSERT_NE(target->m_pExData, nullptr);
    ZGEOM* geom = target;

    geom->CopyData(source);

    EXPECT_STREQ(target->m_AnimCollection.c_str(), "keep.anim");
    EXPECT_EQ(target->m_pExData, nullptr);
}

TEST_F(ZHitmanAnimTest, TypedCopyOfNullCollectionReleasesPreviousString)
{
    auto* source = Make<ZHitmanAnim>("null source");
    auto* target = Make<ZHitmanAnim>("target");
    static_cast<ZRTString&>(target->m_AnimCollection) = "previous.anim";

    target->CopyData(source);

    EXPECT_EQ(target->m_AnimCollection.m_StringObject, nullptr);
    EXPECT_EQ(target->m_AnimCollection.c_str(), nullptr);
}

TEST_F(ZHitmanAnimPostLoadTest, NullCollectionLeavesPlayerUntouchedForEveryContent)
{
    auto* animation = Make<ZHitmanAnim>("null collection");
    SeedPlayerCollection();
    const ISerializerStream::EContent contents[]{ISerializerStream::CONTENT_LevelFile,
        ISerializerStream::CONTENT_SavedGame, ISerializerStream::CONTENT_SimpleRepack};
    for (auto content : contents)
    {
        SCOPED_TRACE(content);
        UntouchedStream stream;
        stream.m_Content = content;
        EXPECT_TRUE(animation->PostLoad(stream));
        EXPECT_STREQ(Player->animCollectionName.c_str(), "previous.anim");
        EXPECT_EQ(Player->m_AnimVariations.GetBuffer(), reinterpret_cast<const char*>(Variations));
        EXPECT_EQ(animation->m_AnimCollection.m_StringObject, nullptr);
        ExpectUntouched(stream);
    }
}

TEST_F(ZHitmanAnimPostLoadTest, InternedEmptyCollectionIsClearedWithoutCallingPlayerSetter)
{
    auto* animation = Make<ZHitmanAnim>("empty collection");
    SeedPlayerCollection();
    static_cast<ZRTString&>(animation->m_AnimCollection) = "";
    ZRTString retained(animation->m_AnimCollection);
    ASSERT_NE(animation->m_AnimCollection.m_StringObject, nullptr);
    const auto refs = retained.m_StringObject->m_RefOrSize.GetRefCounter();
    UntouchedStream stream;

    EXPECT_TRUE(animation->PostLoad(stream));

    EXPECT_EQ(animation->m_AnimCollection.m_StringObject, nullptr);
    EXPECT_EQ(retained.m_StringObject->m_RefOrSize.GetRefCounter(), refs - 1);
    EXPECT_STREQ(Player->animCollectionName.c_str(), "previous.anim");
    EXPECT_EQ(Player->m_AnimVariations.GetBuffer(), reinterpret_cast<const char*>(Variations));
    ExpectUntouched(stream);
}

TEST_F(ZHitmanAnimPostLoadTest, MissingPlayerAssertsEvenForEmptyCollection)
{
    auto* animation = Make<ZHitmanAnim>("missing player");
    Game->m_Hitman3 = nullptr;
    const char* collections[]{nullptr, "", "pending.anim"};
    for (const char* collection : collections)
    {
        SCOPED_TRACE(collection ? collection : "<null>");
        static_cast<ZRTString&>(animation->m_AnimCollection) = collection;
        auto* original = animation->m_AnimCollection.m_StringObject;
        UntouchedStream stream;
        try
        {
            animation->PostLoad(stream);
            ADD_FAILURE() << "PostLoad must assert before inspecting the collection";
        }
        catch (const std::runtime_error& error)
        {
            EXPECT_NE(std::strstr(error.what(), "ZASSERT failed:"), nullptr);

        }
        EXPECT_EQ(animation->m_AnimCollection.m_StringObject, original);
        ExpectUntouched(stream);
    }
}

TEST_F(ZHitmanAnimPostLoadTest, NonemptyCollectionReachesRealSetterAndIsConsumedOnlyOnce)
{
    auto* animation = Make<ZHitmanAnim>("nonempty collection");
    SeedPlayerCollection();
    // No animation assets are needed: the real setter still records the name
    // and resets the variation buffer when LoadAnimVariationsBuffer returns null.
    EngineData().m_pPackedAnims = nullptr;
    static_cast<ZRTString&>(animation->m_AnimCollection) = "replacement.anim";
    ZRTString retained(animation->m_AnimCollection);
    const auto refs = retained.m_StringObject->m_RefOrSize.GetRefCounter();
    UntouchedStream stream;

    EXPECT_TRUE(animation->PostLoad(stream));

    EXPECT_EQ(animation->m_AnimCollection.m_StringObject, nullptr);
    EXPECT_EQ(Player->animCollectionName.m_StringObject, retained.m_StringObject);
    EXPECT_STREQ(Player->animCollectionName.c_str(), "replacement.anim");
    EXPECT_EQ(Player->m_AnimVariations.GetBuffer(), nullptr);
    EXPECT_EQ(retained.m_StringObject->m_RefOrSize.GetRefCounter(), refs);
    SeedPlayerCollection();
    EXPECT_TRUE(animation->PostLoad(stream));
    EXPECT_STREQ(Player->animCollectionName.c_str(), "previous.anim");
    EXPECT_EQ(Player->m_AnimVariations.GetBuffer(), reinterpret_cast<const char*>(Variations));
    EXPECT_EQ(retained.m_StringObject->m_RefOrSize.GetRefCounter(), refs - 1);
    ExpectUntouched(stream);
}
