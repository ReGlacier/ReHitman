#include <BloodMoney/Game/ZHM3WeaponScope.h>
#include <BloodMoney/Game/ZHM3WeaponUpgrade.h>
#include <BloodMoney/Game/ZHM3WeaponUpgradeControl.h>
#include <BloodMoney/Game/ZHM3WeaponUpgradeGeom.h>
#include <BloodMoney/Game/ZHM3WeaponUpgradeProperty.h>
#include <BloodMoney/Game/ZHM3WeaponUpgradeWeapon.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHitman3AutoAim.h>
#include <BloodMoney/Game/ZLaserAim.h>
#include <BloodMoney/Game/ZTriggerLine.h>
#include <BloodMoney/Game/Actions/ZHitmanActionChargeHit.h>
#include <BloodMoney/Game/Actions/ZHitmanActionStrangulate.h>
#include <BloodMoney/Game/Actions/ZHitmanActionSyringe.h>
#include <BloodMoney/Game/Actions/ZHitmanWeaponReloadActions.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Tests/EngineFixture.h>
#include <initializer_list>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZHM3WeaponsControl) == 0x50);
    static_assert(!std::has_virtual_destructor_v<ZHM3WeaponsControl>);
    static_assert(sizeof(ZHM3SegmentedLineColi) == 0x4C);
    static_assert(sizeof(ZHM3WeaponScope) == 0x40);
    static_assert(sizeof(ZHM3WeaponUpgrade) == 0x2C);
    static_assert(sizeof(ZHM3WeaponUpgradeGeom) == 0x14);
    static_assert(sizeof(ZHM3WeaponUpgradeWeapon) == 0x50);
    static_assert(sizeof(ZHM3WeaponUpgradeControl) == 0x60);
    static_assert(sizeof(ZHM3WeaponUpgradeProperty) == 0x3C);
    static_assert(sizeof(ZHitman3AutoAim) == 0x144);
    static_assert(sizeof(ZLaserAim) == 0xB8);
    static_assert(sizeof(ZTriggerLine) == 0x10C);
    static_assert(sizeof(ZHitmanActionChargeHit) == 0x9C);
    static_assert(sizeof(ZHitmanActionStrangulate) == 0x48);
    static_assert(sizeof(ZHitmanActionSyringe) == 0x58);
    static_assert(sizeof(ZHitmanActionReloadItem) == 0x44);
    static_assert(sizeof(ZHitmanActionChamberItem) == 0x18);
    static_assert(!std::is_abstract_v<ZHitmanActionChargeHit>);
    static_assert(!std::is_abstract_v<ZHitmanActionStrangulate>);
    static_assert(!std::is_abstract_v<ZHitmanActionSyringe>);

    class WeaponStateOutput final : public IOutputSerializerStream
    {
    public:
        explicit WeaponStateOutput(EContent content) : IOutputSerializerStream(TYPE_TagsAndDictionary, content) {}
        ~WeaponStateOutput() override { End(); }
        void Skip() override { ++Unexpected; }
        void ExchangeContainer(ZToken, unsigned int*) override { ++Unexpected; }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ++Unexpected; }
        ZToken GetToken(const char* name) override
        {
            EXPECT_LT(Count, 16u);
            Names[Count++] = name;
            return ZToken(static_cast<int32_t>(Count));
        }
        void BeginArray(ZToken, unsigned int) override { ++Unexpected; }
        void EndArray() override { ++Unexpected; }
        void ExchangeHeader(ZToken, EPropertyType type) override { Types[Count - 1] = type; }
        void ExchangeFooter(EPropertyType) override { ++Footers; }
        void ExchangeData(ZSerializable*) override { ++Unexpected; }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ++Unexpected; }
        void ExchangeData(void*, const ZEnumInfo*) override { ++Unexpected; }
        void ExchangeData(zstring&) override { ++Unexpected; }
        void ExchangeData(const char*&) override { ++Unexpected; }
        void ExchangeData(double& value) override { Number(value); }
        void ExchangeData(float& value) override { Number(value); }
        void ExchangeData(uint8_t& value) override { Number(value); }
        void ExchangeData(int8_t& value) override { Number(value); }
        void ExchangeData(uint16_t& value) override { Number(value); }
        void ExchangeData(int16_t& value) override { Number(value); }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t& value) override { Number(value); }
        void ExchangeData(bool& value) override { Number(value); }
        template <typename T> void Number(T value) { Values[Count - 1] = static_cast<double>(value); }
        const char* Names[16]{};
        EPropertyType Types[16]{};
        double Values[16]{};
        uint32_t Count = 0;
        int Footers = 0;
        int Unexpected = 0;
    };

    class RH2WeaponsTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousEvents = ZEventBuffer::m_Instance;
            EngineFixture::SetUp();
            Events = ZUniMemory::New<ZEventBuffer>(8192);
        }
        void TearDown() override
        {
            for (int i = Count - 1; i >= 0; --i)
                Created[i]->Delete();
            ZUniMemory::Delete(Events);
            ZEventBuffer::m_Instance = PreviousEvents;
            EngineFixture::TearDown();
        }
        template <typename T> T* Event(const char* name)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event)
                return nullptr;
            Created[Count++] = event;
            return dynamic_cast<T*>(event);
        }
        ZEventBuffer* PreviousEvents = nullptr;
        ZEventBuffer* Events = nullptr;
        ZBaseConRout* Created[8]{};
        int Count = 0;
    };

    TEST_F(RH2WeaponsTest, PropertyFunctionsPreservePcOperandOrderAndClampRules)
    {
        using P = ZHM3WeaponUpgradeProperty;
        auto* property = Event<P>("WeaponUpgradeProperty");
        ASSERT_NE(property, nullptr);
        struct Case { P::EPropertyFunc Function; float Input; float Delta; float Expected; };
        const Case cases[] = {
            {P::ePFSetValue, 7, 3, 3},
            {P::ePFAddValue, 7, 3, 10},
            {P::ePFSubValue, 7, 3, 4},
            {P::ePFMultValue, 7, 3, 21},
            {P::ePFDivValue, 2, 8, 4},
            {P::ePFDivValue, 0, 8, 0},
            {P::ePFMaxValue, 7, 3, 3},
            {P::ePFMaxValue, 2, 3, 2},
            {P::ePFMinValue, 7, 3, 7},
            {P::ePFMinValue, 2, 3, 3},
            {P::ePFIncAbsValue, -7, -3, -10},
            {P::ePFIncAbsValue, 7, -3, 10},
            {P::ePFDecAbsValue, -7, -3, -4},
            {P::ePFDecAbsValue, 7, -3, 4},
            {P::ePFDecAbsValue, -2, 3, 0},
            {P::ePFDecAbsValue, 2, 3, 0},
        };
        for (const auto& test : cases)
        {
            property->m_ePropertyFunc = test.Function;
            property->m_fValue = test.Delta;
            EXPECT_FLOAT_EQ(property->ProcessValue(nullptr, test.Input), test.Expected);
        }
    }

    TEST_F(RH2WeaponsTest, PropertyCopyCopiesExactlyItsThreeOwnFields)
    {
        using P = ZHM3WeaponUpgradeProperty;
        auto* source = Event<P>("WeaponUpgradeProperty");
        auto* target = Event<P>("ZGEOM_WeaponUpgradeProperty");
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        const auto reference = target->m_Ref;
        source->m_eProperty = P::ePTRecoilXY;
        source->m_ePropertyFunc = P::ePFAddValue;
        source->m_fValue = 12.5f;
        target->CopyData(source);
        EXPECT_EQ(target->m_eProperty, P::ePTRecoilXY);
        EXPECT_EQ(target->m_ePropertyFunc, P::ePFAddValue);
        EXPECT_FLOAT_EQ(target->m_fValue, 12.5f);
        EXPECT_EQ(target->m_Ref, reference);
        EXPECT_EQ(target->GetEventPriority(), ZEventBase::PRIORITY_SuperHigh);
    }

    TEST_F(RH2WeaponsTest, ScopeFactoryInitializesFourBorrowedPointers)
    {
        auto* scope = Event<ZHM3WeaponScope>("ZHM3WeaponScope");
        ASSERT_NE(scope, nullptr);
        EXPECT_EQ(scope->m_pScopeOverlay, nullptr);
        EXPECT_EQ(scope->m_pUpgradeScopeOverlay1, nullptr);
        EXPECT_EQ(scope->m_pUpgradeScopeOverlay2, nullptr);
        EXPECT_EQ(scope->m_pRedDotSightScopeOverlay, nullptr);
        EXPECT_EQ(&scope->GetProperties(), &ZHM3WeaponScope::Info);
        EXPECT_EQ(scope->GetRoutClassInfo()->RoutCases(), 32u);
        EXPECT_NE(ZBaseConRout::GetFactory().Find("ZGEOM_ZHM3WeaponScope"), nullptr);
    }

    TEST_F(RH2WeaponsTest, WeaponsConstructorInitializesOwnedCollisionAndSelectedFlags)
    {
        ZHM3WeaponsControl control;
        ASSERT_NE(control.m_pSegAimColi, nullptr);
        EXPECT_EQ(control.m_ttLastAttackTime.secs, 0);
        EXPECT_EQ(control.m_pAimLastTarget, nullptr);
        EXPECT_FLOAT_EQ(control.m_fTargetDistance, 0.0f);
        EXPECT_NE(control.m_msgGetInventoryListPtr, 0);
        EXPECT_EQ(control.m_Flags.m_bFireWeapon, 0);
        EXPECT_EQ(control.m_Flags.m_bFireWeapon2, 0);
        EXPECT_EQ(control.m_Flags.m_bEnableWeaponUse, 1);
        EXPECT_FALSE(control.m_pSegAimColi->m_bAlternateDynamicStatic);
        EXPECT_TRUE(control.m_pSegAimColi->m_bWorkColiStatic);
        EXPECT_TRUE(control.m_pSegAimColi->m_bWorkColiDynamic);
    }

    TEST(RH2Weapons, SegmentedCollisionConstructorMatchesPcConstants)
    {
        ZHM3SegmentedLineColi coli;
        EXPECT_FLOAT_EQ(coli.m_fDynamicTestDistance, 4000.0f);
        EXPECT_FLOAT_EQ(coli.m_fColiLength, 1.0e38f);
        EXPECT_EQ(coli.m_lTryingToHitCount, 0);
        EXPECT_EQ(coli.m_pColiGeom, nullptr);
        EXPECT_EQ(coli.m_pWorkColiGeom, nullptr);
        EXPECT_FALSE(coli.m_bWorkColiStatic);
        EXPECT_TRUE(coli.m_bWorkColiDynamic);
        EXPECT_TRUE(coli.m_bAlternateDynamicStatic);
    }

    TEST(RH2Weapons, EventRegistrationAndAnonymousScopePropertyChainMatchPc)
    {
        const auto& info = ZHM3WeaponUpgradeProperty::ZHM3WeaponUpgradeProperty_Producer.m_Data;
        EXPECT_EQ(info.m_lPrio, 1000);
        EXPECT_EQ(info.RoutCases(), 32u);
        EXPECT_EQ(ZHM3WeaponUpgradeProperty::Info.Name, nullptr);
        EXPECT_EQ(ZHM3WeaponScope::Info.Name, nullptr);
        EXPECT_EQ(ZHM3WeaponScope::Info.Super, &ZEventBase::Info);
        const RTP::cNode* node = ZHM3WeaponScope::Info.First;
        for (int i = 0; i < 4; ++i)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 1u);
            auto* property = reinterpret_cast<const RTP::ZVirtualProperty<ZGEOMREF>*>(node);
            EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_ZGEOMREF);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST(RH2Weapons, GeomFactoriesHavePcParentsAndSizes)
    {
        const struct { uint32_t Id; uint32_t Size; const char* Parent; } cases[] = {
            {ZHM3WeaponUpgrade::m_TypeId, 0x2C, "ZSTDOBJ"},
            {ZHM3WeaponUpgradeGeom::m_TypeId, 0x14, "ZSTDOBJ"},
            {ZHM3WeaponUpgradeWeapon::m_TypeId, 0x50, "ZGROUP"},
            {ZHM3WeaponUpgradeControl::m_TypeId, 0x60, "ZGROUP"},
        };
        for (const auto& test : cases)
        {
            auto* producer = ZGEOM::GetFactory().Find(test.Id);
            ASSERT_NE(producer, nullptr);
            EXPECT_EQ(producer->Size(), test.Size);
            EXPECT_STREQ(producer->ParentClass(), test.Parent);
        }
        EXPECT_EQ(ZHM3WeaponUpgrade::Info.Name, nullptr);
        EXPECT_EQ(ZHM3WeaponUpgradeGeom::Info.Name, nullptr);
        EXPECT_EQ(ZHM3WeaponUpgradeWeapon::Info.Name, nullptr);
        EXPECT_EQ(ZHM3WeaponUpgradeControl::Info.Name, nullptr);
    }

    TEST_F(RH2WeaponsTest, WeaponSaveStateUsesPcOrderTypesAndTickConversion)
    {
        ZHM3WeaponsControl control;
        control.m_ttLastAttackTime.secs = 1536;
        control.m_Flags = {};
        control.m_Flags.m_bFireLock = true;
        control.m_Flags.m_bHumanShieldAimModeActive = true;
        control.m_DualFlags.m_bDualActionEnabled = true;
        control.m_iNumberOfAmmoClips = 3;
        control.m_iProjectilesInMagazine = 17;
        control.m_iPrevProjectilesInMagazine = 16;
        control.m_iNrAmmoProjectiles = 29;
        control.m_pAimLastTarget = nullptr;
        control.m_fTargetDistance = 2.5f;
        WeaponStateOutput stream(ISerializerStream::CONTENT_SavedGame);
        control.SaveObject(stream);
        ASSERT_EQ(stream.Count, 11u);
        const char* names[] = {"m_ttLastAttackTime", "m_bFireLock", "m_bFireTargetCallBackWait",
            "m_bHumanShieldAimModeActive", "m_bDualActionEnabled", "m_iNumberOfAmmoClips",
            "m_iProjectilesInMagazine", "m_iPrevProjectilesInMagazine", "m_iNrAmmoProjectiles",
            "m_pAimLastTarget", "m_fTargetDistance"};
        const double values[] = {1.5, 1, 0, 1, 1, 3, 17, 16, 29, 0, 2.5};
        for (uint32_t i = 0; i < 11; ++i)
        {
            EXPECT_STREQ(stream.Names[i], names[i]);
            EXPECT_DOUBLE_EQ(stream.Values[i], values[i]);
        }
        EXPECT_EQ(stream.Types[0], ISerializerStream::PT_Float32);
        EXPECT_EQ(stream.Types[1], ISerializerStream::PT_Bool);
        EXPECT_EQ(stream.Types[5], ISerializerStream::PT_Int32);
        EXPECT_EQ(stream.Types[9], ISerializerStream::PT_UInt32);
        EXPECT_EQ(stream.Types[10], ISerializerStream::PT_Float32);
        EXPECT_EQ(stream.Footers, 11);
        EXPECT_EQ(stream.Unexpected, 0);
    }

    TEST_F(RH2WeaponsTest, WeaponSaveStateSkipsLevelFileFilter)
    {
        ZHM3WeaponsControl control;
        WeaponStateOutput stream(ISerializerStream::CONTENT_LevelFile);
        control.SaveObject(stream);
        EXPECT_EQ(stream.Count, 0u);
        EXPECT_EQ(stream.Unexpected, 0);
    }

    TEST_F(RH2WeaponsTest, DisabledWeaponUsePreservesSecondaryEdgesAndHighFlags)
    {
        ZHM3WeaponsControl control;
        control.m_pHitman = nullptr;
        control.m_Flags = {};
        control.m_Flags.m_bFireWeapon = true;
        control.m_Flags.m_bFireWeapon2 = true;
        control.m_Flags.m_bLastFireWeapon = true;
        control.m_Flags.m_bLastFireWeapon2 = true;
        control.m_Flags.m_bFireWeaponRelease = true;
        control.m_Flags.m_bFireWeapon2Release = true;
        control.m_Flags.m_bFireWeaponTap = true;
        control.m_Flags.m_bFireWeapon2Tap = true;
        control.m_Flags.m_bReloadWeapon = true;
        control.m_Flags.m_bFireLock = true;
        control.m_Flags.m_bFireTargetCallBackWait = true;
        control.m_Flags.m_bReloadCausedByEmptyWeapon = true;
        control.m_Flags.m_bHumanShieldAimModeActive = true;
        control.ControlWeaponUse();
        EXPECT_EQ(control.m_Flags.m_bFireWeapon, 0);
        EXPECT_EQ(control.m_Flags.m_bFireWeapon2, 0);
        EXPECT_EQ(control.m_Flags.m_bLastFireWeapon, 0);
        EXPECT_EQ(control.m_Flags.m_bFireWeaponRelease, 0);
        EXPECT_EQ(control.m_Flags.m_bFireWeaponTap, 0);
        EXPECT_EQ(control.m_Flags.m_bReloadWeapon, 0);
        EXPECT_EQ(control.m_Flags.m_bLastFireWeapon2, 1);
        EXPECT_EQ(control.m_Flags.m_bFireWeapon2Release, 1);
        EXPECT_EQ(control.m_Flags.m_bFireWeapon2Tap, 1);
        EXPECT_EQ(control.m_Flags.m_bFireLock, 1);
        EXPECT_EQ(control.m_Flags.m_bFireTargetCallBackWait, 1);
        EXPECT_EQ(control.m_Flags.m_bReloadCausedByEmptyWeapon, 1);
        EXPECT_EQ(control.m_Flags.m_bHumanShieldAimModeActive, 1);
    }

    TEST(RH2Weapons, AutoAimBoundsAndInitialTargetMatchPc)
    {
        ZHitman3AutoAim aim;
        EXPECT_EQ(aim.m_pTrackObjects, nullptr);
        EXPECT_EQ(aim.GetTarget(), nullptr);
        EXPECT_EQ(aim.m_Excluded.Count(), 0u);
        EXPECT_EQ(aim.m_Candidates.Count(), 0u);
        aim.Update();
        EXPECT_TRUE(aim.IsCoordInBounds(ZVector3(-40.0f, -80.0f, 1.0f)));
        EXPECT_TRUE(aim.IsCoordInBounds(ZVector3(40.0f, 80.0f, 1.0f)));
        EXPECT_FALSE(aim.IsCoordInBounds(ZVector3(40.01f, 0.0f, 1.0f)));
        EXPECT_FALSE(aim.IsCoordInBounds(ZVector3(0.0f, -80.01f, 1.0f)));
    }

    TEST(RH2Weapons, ChamberConstructorHasNoAnimationUntilExecuteOrLoad)
    {
        // PC 0x609F30 leaves +0x14 unwritten. The rebuilt action must not
        // expose an indeterminate pointer before Execute/LoadSave supplies it.
        for (uint32_t id : {14u, 15u})
        {
            ZHitmanActionChamberItem action(id, nullptr, nullptr);
            EXPECT_EQ(action.m_pActor, nullptr);
            EXPECT_EQ(action.m_pHand, nullptr);
            EXPECT_EQ(action.m_pItem, nullptr);
            EXPECT_EQ(action.m_pAnimation, nullptr);
            EXPECT_TRUE(action.SupportsLoadSave());
        }
    }

    TEST(RH2Weapons, AimCallbackHasThePcZeroAdjustmentContract)
    {
        const auto callback = ZHM3WeaponsControl::GetAimCallback();
        EXPECT_NE(callback.m_pCallback, nullptr);
        EXPECT_EQ(callback.m_delta, 0);
        EXPECT_EQ(callback.m_vbtableOffset, 0);
        EXPECT_EQ(callback.lCallBackId, 0);
    }

    TEST_F(RH2WeaponsTest, TimeControlConstructorAndSavedPropertyFiltersMatchPc)
    {
        SysInterface().m_fRealTime.secs = 1536;
        ZTimeMultEffectControl control;
        EXPECT_FALSE(control.m_bActive);
        EXPECT_FLOAT_EQ(control.m_fCurrentTimeMult, 1.0f);
        EXPECT_EQ(control.m_ttEaseInStartTime.secs, 1536);
        EXPECT_EQ(control.m_ttEaseInEndTime.secs, 1536);
        EXPECT_EQ(control.m_ttEaseOutEndTime.secs, 1536);
        auto* node = control.GetProperties().First;
        for (int i = 0; i < 7; ++i)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 2u);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(RH2WeaponsTest, TriggerLineFactoryAndSerializationChainMatchPc)
    {
        auto* line = Event<ZTriggerLine>("ZGEOM_TriggerLine");
        ASSERT_NE(line, nullptr);
        EXPECT_EQ(line->m_lActorCount, 0u);
        EXPECT_EQ(line->m_lActorIndex, 0u);
        EXPECT_EQ(line->m_Location.m_Component, -1);
        EXPECT_EQ(line->m_Location.m_Graph, -1);
        EXPECT_EQ(line->GetRoutClassInfo()->RoutCases(), 48u);
        EXPECT_NE(ZBaseConRout::GetFactory().Find("TriggerLine"), nullptr);
        auto* node = line->GetProperties().First;
        for (int i = 0; i < 7; ++i)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, i < 3 ? 1u : 2u);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST(RH2Weapons, UpgradeWeaponNameMappingIsCaseInsensitive)
    {
        EXPECT_EQ(ZHM3WeaponUpgradeControl::GetWeaponType("custom_assaultrifle"), EWeaponType::EW_ASSAULT_RIFLE);
        EXPECT_EQ(ZHM3WeaponUpgradeControl::GetWeaponType("CUSTOM_PISTOL_PICKUP"), EWeaponType::EW_PISTOL);
        EXPECT_EQ(ZHM3WeaponUpgradeControl::GetWeaponType("Custom_Pistol"), EWeaponType::EW_PISTOL);
        EXPECT_EQ(ZHM3WeaponUpgradeControl::GetWeaponType("Custom_ShotGun"), EWeaponType::EW_SHOTGUN);
        EXPECT_EQ(ZHM3WeaponUpgradeControl::GetWeaponType("Custom_SubMachineGun"), EWeaponType::EW_SUB_MACHINE_GUN);
        EXPECT_EQ(ZHM3WeaponUpgradeControl::GetWeaponType("Custom_Sniper"), EWeaponType::EW_UNKNOWN);
    }
}
