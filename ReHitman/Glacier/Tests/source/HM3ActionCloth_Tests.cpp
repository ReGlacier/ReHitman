#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3ClothBundle.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZScatterObj.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

#include <initializer_list>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    class HM3ActionControlTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousEvents = ZEventBuffer::m_Instance;
            EngineFixture::SetUp();
            Events = ZUniMemory::New<ZEventBuffer>(0x400);
            ASSERT_EQ(ZEventBuffer::m_Instance, Events);
            ConstructorEventRefs = Events->m_EventRefs->Count();
            // Ref zero denotes no event to ZEventBase's destructor. Reserve it before
            // constructing stack actions when the standalone buffer has not done so.
            if (ConstructorEventRefs == 0)
            {
                ReservedNullRef = Events->AllocRef(nullptr);
                OwnsNullRef = true;
                ASSERT_EQ(ReservedNullRef, 0u);
            }
            BaselineEventRefs = Events->m_EventRefs->Count();
        }

        void TearDown() override
        {
            // Test-body stack actions must release their refs before the buffer and engine die.
            EXPECT_EQ(ZEventBuffer::m_Instance, Events);
            EXPECT_EQ(Events->m_EventRefs->Count(), BaselineEventRefs);
            if (OwnsNullRef)
            {
                EXPECT_EQ(Events->ConvEventRefToPtr(ReservedNullRef), nullptr);
                Events->FreeRef(ReservedNullRef);
            }
            EXPECT_EQ(Events->m_EventRefs->Count(), ConstructorEventRefs);
            ZUniMemory::Delete(Events);
            Events = nullptr;
            EXPECT_EQ(ZEventBuffer::m_Instance, nullptr);
            EngineFixture::TearDown();
            ZEventBuffer::m_Instance = PreviousEvents;
        }

        void InitializeAction(ZAction& action)
        {
            // Stack construction bypasses the event factory's InitBaseConRout call.
            static const ZROUTCLASSINFO info{"HM3ActionControlTest_Action", sizeof(ZAction),
                nullptr, "Action", "ZGEOM", 0, 0, nullptr};
            action.InitBaseConRout(&info);
            EXPECT_NE(action.GetRef(), 0u);
            EXPECT_EQ(Events->ConvEventRefToPtr(action.GetRef()), &action);
        }

    private:
        ZEventBuffer* PreviousEvents = nullptr;
        ZEventBuffer* Events = nullptr;
        uint32_t ConstructorEventRefs = 0;
        uint32_t BaselineEventRefs = 0;
        ZREF ReservedNullRef = 0;
        bool OwnsNullRef = false;
    };

    // Both standalone control slots are PC nullsub_4 (0x6F7550), not Hitman serialization thunks.
    template <typename Base>
    class UntouchedSerializer final : public Base
    {
    public:
        UntouchedSerializer()
        {
            this->m_Type = ISerializerStream::TYPE_TagsAndDictionary;
            this->m_Content = ISerializerStream::CONTENT_SavedGame;
        }
        ~UntouchedSerializer() override { this->ISerializerStream::End(); }

        void Skip() override { ++Calls; }
        void End() override { ++Calls; this->ISerializerStream::End(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ++Calls; }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ++Calls; }
        void ExchangeREF(ZToken, ISerializerStream::IREFConverter*) override { ++Calls; }
        void ExchangeReftab(ZToken, REFTAB*) override { ++Calls; }
        ZToken GetToken(const char*) override { ++Calls; return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override { ++Calls; }
        void EndArray() override { ++Calls; }
        void ExchangeHeader(ZToken, ISerializerStream::EPropertyType) override { ++Calls; }
        void ExchangeFooter(ISerializerStream::EPropertyType) override { ++Calls; }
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
        // IInputSerializerStream adds this slot; the output specialization does not need it.
        bool Visit(ISerializerVisitor*) { ++Calls; return false; }

        int Calls = 0;
    };

    class ClothCopyProbe final : public ZHM3ClothBundle
    {
    public:
        using ZHM3ClothBundle::ZHM3ClothBundle;
        using ZHM3ClothBundle::CopyData;
        void CopyData(const ZGEOM*) override { ++InheritedCopyCalls; }
        int InheritedCopyCalls = 0;
    };

    class HM3ActionClothGeomTest : public Tests::EngineFixture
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
                sizeof(ZBaseGeom) * 8, 8192, 1024, 4096);
            BaselineEventRefs = EngineData().m_pGeomBuffer->m_pEventBuffer->m_EventRefs->Count();
        }

        void TearDown() override
        {
            // As in InventoryCommandsTest: extra geoms use ZUniMemory, bases use the real pool.
            for (int i = NumGeoms - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EXPECT_EQ(ZEventBuffer::m_Instance, EngineData().m_pGeomBuffer->m_pEventBuffer);
            EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), BaselineEventRefs);
            EngineFixture::TearDown();
            EXPECT_EQ(ZEventBuffer::m_Instance, nullptr);
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* Make(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms[NumGeoms++] = geom;
            return geom;
        }

    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t BaselineEventRefs = 0;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGEOM* Geoms[8]{};
        int NumGeoms = 0;
    };

    void ExpectAccessory(const SAccessoryGeom& accessory, ZREF ref, uint32_t bone)
    {
        EXPECT_EQ(accessory.rGeom, ref);
        EXPECT_EQ(accessory.iBoneId, bone);
    }
}

TEST_F(HM3ActionControlTest, ConstructorInitializesOnlyDocumentedSelectionStateAndStringStorage)
{
    // PC 0x617820; other scalar fields are deliberately not inspected before initialization.
    ZHM3ActionControl control;
    EXPECT_EQ(sizeof(control), 0x324u);
    EXPECT_EQ(control.m_eCurrentAction, eNone);
    EXPECT_EQ(control.m_pCurrentActionObject, nullptr);
    EXPECT_EQ(control.m_pCombineItem1, nullptr);
    EXPECT_EQ(control.m_pCombineItem2, nullptr);
    EXPECT_EQ(control.m_pCombineMaster, nullptr);
    EXPECT_EQ(control.m_pItemContainer, nullptr);
    EXPECT_EQ(control.m_pPlaceRetrieveItem, nullptr);
    EXPECT_EQ(control.m_LocalizedActionNames.Count(), 0u);
    EXPECT_EQ(control.m_LocalizedActionNames.TotalNrEntries(), 61u);
    for (const auto& name : control.m_LocalizedActionNames.m_Array)
        EXPECT_STREQ(name.c_str(), "");
}

TEST_F(HM3ActionControlTest, StandaloneLoadAndSaveDoNotTouchStreamOrSelection)
{
    ZHM3ActionControl control;
    control.m_eCurrentAction = ePickLock;
    control.m_pCurrentZAction = nullptr;
    zstring name("unchanged");
    control.m_LocalizedActionNames.Add(&name);
    UntouchedSerializer<IInputSerializerStream> input;
    UntouchedSerializer<IOutputSerializerStream> output;

    control.LoadObject(input);
    control.SaveObject(output);

    EXPECT_EQ(input.Calls, 0);
    EXPECT_EQ(output.Calls, 0);
    EXPECT_FALSE(input.m_Finished);
    EXPECT_FALSE(output.m_Finished);
    EXPECT_EQ(control.m_eCurrentAction, ePickLock);
    EXPECT_EQ(control.m_pCurrentZAction, nullptr);
    ASSERT_EQ(control.m_LocalizedActionNames.Count(), 1u);
    EXPECT_STREQ(control.m_LocalizedActionNames.Get(0)->c_str(), "unchanged");
}

TEST_F(HM3ActionControlTest, CachedNamesKeepMissingResourceFallbackAndIgnoreActionObject)
{
    // PC 0x617650 caches resource text; 0x6167E0 selects the cache for ordinary actions.
    // Seed only the cache: Init also needs a constructed live Hitman for GetRef().
    ResourceCollection resources;
    ZHM3ActionControl control;
    control.m_pCurrentZAction = nullptr;
    zstring names[] = {zstring("LocalizedInZAction"),
        zstring(resources.GetResourceText("AllLevels/Actions", "Cancel")), zstring("Localized open")};
    for (auto& name : names)
        control.m_LocalizedActionNames.Add(&name);
    ZAction action;
    InitializeAction(action);
    action.m_szActionName = "object name";

    EXPECT_STREQ(control.GetActionName(eNone, &action), "LocalizedInZAction");
    EXPECT_STREQ(control.GetActionName(eCancel, &action), "Cancel");
    EXPECT_STREQ(control.GetActionName(eOpenDoor, &action), "Localized open");
    control.m_eCurrentAction = eOpenDoor;
    control.m_pCurrentZAction = &action;
    EXPECT_STREQ(control.GetCurrentActionName(), "Localized open");
}

TEST_F(HM3ActionControlTest, ActionNamesPreferExplicitObjectThenCurrentObjectThenPcDiagnostic)
{
    // PC 0x6167E0: these cases use ZAction even with no localized entries installed.
    ZHM3ActionControl control;
    ZAction current;
    InitializeAction(current);
    ZAction explicitAction;
    InitializeAction(explicitAction);
    current.m_szActionName = "current action";
    explicitAction.m_szActionName = "explicit action";
    const EHM3Action actions[] = {eHackSlash, ePushPerson, eReload, eCombine, eHolster,
        eChangeClothes, ePutInSuitcase, eConcealWeapon, eHideWeapon, eGrab, eRelease,
        ePlaceItem, ePlaceBomb, eRetrieveItem, eJumpBalcony, eActionKill, eElevatorButton,
        eUseSwitch, eGeneric, ePlaceItemToPos, eBreakUtilBox, eUseLightSwitch,
        eUseFireAlarm, eSurrendWeapon, eStealTape};
    for (auto action : actions)
    {
        SCOPED_TRACE(static_cast<int>(action));
        control.m_pCurrentZAction = &current;
        EXPECT_STREQ(control.GetActionName(action, &explicitAction), "explicit action");
        EXPECT_STREQ(control.GetActionName(action, nullptr), "current action");
        control.m_eCurrentAction = action;
        EXPECT_STREQ(control.GetCurrentActionName(), "current action");
        control.m_pCurrentZAction = nullptr;
        EXPECT_STREQ(control.GetActionName(action, nullptr), "Bug This To LP!! (Thanks)");
        EXPECT_STREQ(control.GetActionName(action, &explicitAction), "explicit action");
    }
    EXPECT_EQ(control.m_LocalizedActionNames.Count(), 0u);
}

TEST_F(HM3ActionClothGeomTest, ClothConstructorClearsDocumentedFieldsAndRetainsPcSize)
{
    // PC 0x5B4370 does not initialize accessory records; do not read them here.
    auto* cloth = Make<ZHM3ClothBundle>("cloth");
    EXPECT_EQ(sizeof(*cloth), 0x40u);
    EXPECT_EQ(sizeof(SAccessoryGeom), 0x8u);
    EXPECT_STREQ(cloth->Name(), "cloth");
    EXPECT_EQ(cloth->BaseGeom()->GetGeom(), cloth);
    EXPECT_EQ(cloth->m_rHitmanAs, 0u);
    EXPECT_FALSE(cloth->m_bBloody);
    EXPECT_EQ(cloth->m_rOriginalParent, 0u);
    EXPECT_EQ(cloth->m_rContainingElevator, 0u);
    EXPECT_EQ(cloth->m_rAction, 0u);
    EXPECT_EQ(cloth->m_iNumAccessoryGeoms, 0);
    EXPECT_EQ(&cloth->GetProperties(), &ZHM3ClothBundle::Info);
    EXPECT_EQ(ZHM3ClothBundle::Info.Super, &ZSTDOBJ::Info);
}

TEST_F(HM3ActionClothGeomTest, ClothTypedCopyCopiesOnlySuitAndBloodAndQualifiesInheritedCopy)
{
    // PC 0x5B4420 calls ZGEOM::CopyData directly, not virtual slot 104.
    auto* source = Make<ZHM3ClothBundle>("source");
    auto* destination = Make<ClothCopyProbe>("destination");
    source->m_rHitmanAs = 101;
    source->m_bBloody = true;
    source->m_rOriginalParent = 102;
    source->m_rContainingElevator = 103;
    source->m_rAction = 104;
    source->m_iNumAccessoryGeoms = 3;
    destination->m_rOriginalParent = 201;
    destination->m_rContainingElevator = 202;
    destination->m_rAction = 203;
    destination->m_iNumAccessoryGeoms = 1;
    for (uint32_t i = 0; i < 3; ++i)
    {
        source->m_aAccessoryGeoms[i].rGeom = 300 + i;
        source->m_aAccessoryGeoms[i].iBoneId = 400 + i;
        destination->m_aAccessoryGeoms[i].rGeom = 500 + i;
        destination->m_aAccessoryGeoms[i].iBoneId = 600 + i;
    }
    destination->CreateExData();
    ASSERT_NE(destination->m_pExData, nullptr);
    ASSERT_EQ(source->m_pExData, nullptr);

    destination->CopyData(source);

    EXPECT_EQ(destination->m_rHitmanAs, 101u);
    EXPECT_TRUE(destination->m_bBloody);
    EXPECT_EQ(destination->m_rOriginalParent, 201u);
    EXPECT_EQ(destination->m_rContainingElevator, 202u);
    EXPECT_EQ(destination->m_rAction, 203u);
    EXPECT_EQ(destination->m_iNumAccessoryGeoms, 1);
    for (uint32_t i = 0; i < 3; ++i)
        ExpectAccessory(destination->m_aAccessoryGeoms[i], 500 + i, 600 + i);
    EXPECT_EQ(destination->InheritedCopyCalls, 0);
    EXPECT_EQ(destination->m_pExData, nullptr);
}

TEST_F(HM3ActionClothGeomTest, ClothCopyThroughGeomSlotRemainsInheritedAndDoesNotCopySuitOrBlood)
{
    // PC slot 104 is ZGEOM::CopyData (0x4E6570); cloth's typed overload is slot 118.
    auto* source = Make<ZHM3ClothBundle>("source");
    auto* destination = Make<ZHM3ClothBundle>("destination");
    source->m_rHitmanAs = 101;
    source->m_bBloody = true;
    destination->m_rHitmanAs = 202;
    destination->CreateExData();
    ASSERT_NE(destination->m_pExData, nullptr);
    ZGEOM* geom = destination;

    geom->CopyData(source);

    EXPECT_EQ(destination->m_rHitmanAs, 202u);
    EXPECT_FALSE(destination->m_bBloody);
    EXPECT_EQ(destination->m_pExData, nullptr);
}

TEST_F(HM3ActionClothGeomTest, ClothAccessoryCopyCopiesAllThreeRecordsWithoutChangingCount)
{
    // PC 0x5B4300 copies all 0x18 bytes, independently of the signed count byte.
    auto* cloth = Make<ZHM3ClothBundle>("cloth");
    SAccessoryGeom accessories[3];
    for (uint32_t i = 0; i < 3; ++i)
    {
        accessories[i].rGeom = 100 + i;
        accessories[i].iBoneId = 200 + i;
    }
    for (int8_t count : {int8_t{0}, int8_t{1}, int8_t{3}, int8_t{-1}})
    {
        cloth->m_iNumAccessoryGeoms = count;
        for (uint32_t i = 0; i < 3; ++i)
        {
            cloth->m_aAccessoryGeoms[i].rGeom = 500 + i;
            cloth->m_aAccessoryGeoms[i].iBoneId = 600 + i;
        }
        cloth->SetAccessoryGeoms(accessories);
        EXPECT_EQ(cloth->m_iNumAccessoryGeoms, count);
        for (uint32_t i = 0; i < 3; ++i)
            ExpectAccessory(cloth->m_aAccessoryGeoms[i], 100 + i, 200 + i);
        cloth->SetAccessoryGeoms(nullptr);
        EXPECT_EQ(cloth->m_iNumAccessoryGeoms, count);
        for (uint32_t i = 0; i < 3; ++i)
            ExpectAccessory(cloth->m_aAccessoryGeoms[i], 100 + i, 200 + i);
    }
    accessories[2].rGeom = 999;
    ExpectAccessory(cloth->m_aAccessoryGeoms[2], 102, 202);
}

TEST_F(HM3ActionClothGeomTest, ScatterConstructorRetainsBaseOnlyLayoutAndEmptyOwnProperties)
{
    // PC 0x5224D0 chains ZSTDOBJ; factory allocation is exactly 0x10 bytes.
    auto* scatter = Make<ZScatterObj>("scatter");
    EXPECT_EQ(sizeof(*scatter), 0x10u);
    EXPECT_STREQ(scatter->Name(), "scatter");
    EXPECT_EQ(scatter->BaseGeom()->GetGeom(), scatter);
    EXPECT_EQ(&scatter->GetProperties(), &ZScatterObj::Info);
    EXPECT_EQ(ZScatterObj::Info.First, nullptr);
    EXPECT_EQ(ZScatterObj::Info.Super, &ZSTDOBJ::Info);
}

TEST_F(HM3ActionClothGeomTest, ScatterWithoutPrimitiveReplacesStaleBoundsWithPcFallback)
{
    // PC 0x522580: the zero-primitive branch needs neither renderer nor live scene.
    auto* scatter = Make<ZScatterObj>("scatter");
    scatter->BaseGeom()->m_lPrim = 0;
    scatter->SetCen(ZVector3(1.0f, -2.0f, 3.0f));
    scatter->SetSize(ZVector3(4.0f, 5.0f, 6.0f));
    scatter->SetRadius(7.0f);

    scatter->CalcCenSize();

    EXPECT_FLOAT_EQ(scatter->Cen().x, 0.0f);
    EXPECT_FLOAT_EQ(scatter->Cen().y, 0.0f);
    EXPECT_FLOAT_EQ(scatter->Cen().z, 0.0f);
    EXPECT_FLOAT_EQ(scatter->Size().x, 50.0f);
    EXPECT_FLOAT_EQ(scatter->Size().y, 50.0f);
    EXPECT_FLOAT_EQ(scatter->Size().z, 50.0f);
    EXPECT_FLOAT_EQ(scatter->Radius(), 51.0f);
}
