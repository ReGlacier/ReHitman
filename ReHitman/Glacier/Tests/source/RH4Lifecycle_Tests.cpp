#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/ZClothTracker.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustomTemplate.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlHideout.h>
#include <BloodMoney/Game/OnLevel/ZSecurityZone.h>
#include <BloodMoney/Game/OnLevel/ZZoneControl.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Materials/BS_Runtime.h>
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
    using Hitman::eZoneUNDEFINED;
    using Hitman::eZone1;
    using Hitman::eZone2;
    using Hitman::eZone2B;
    using Hitman::eZone3;
    using Hitman::eZone3A;
    using Hitman::eZone3B;
    using Hitman::eZoneMegaForbidden;
    static_assert(sizeof(ZHitman3) == 0x1478);
    static_assert(sizeof(ZSecurityZone) == 0x44);
    static_assert(std::is_same_v<decltype(&ZHitman3::PostClassInit), void (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::ClassCommand), int32_t (ZHitman3::*)(ZMSGID, void*)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::InitializeLevelLinking), void (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::OnRoomChange), void (ZHitman3::*)(ZROOM*)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::RegisterCombineItemInstance),
        void (ZHitman3::*)(EHM3ItemType, EHM3ItemType, ZGROUP*)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::SendCommandToSpectators), void (ZHitman3::*)(ZMSGID, void*)>);

    template <typename T> struct LifecycleSaved
    {
        T& Value;
        T Previous;
        explicit LifecycleSaved(T& value) : Value(value), Previous(value) {}
        ~LifecycleSaved() { Value = Previous; }
    };

    struct LifecycleMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        LifecycleMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(LifecycleMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(LifecycleMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(LifecycleMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(LifecycleMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(LifecycleMaterials, Data);
        }
    };
    class LifecycleInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };
    class LifecycleHitman final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        void Die(bool animate, bool ragdoll) override
        { ++DeathCalls; Animate = animate; Ragdoll = ragdoll; }
        ZREF AttachRHandItem(ZREF ref) override { ++AttachCalls; AttachedRef = ref; return ref; }
        int AttachCalls = 0;
        ZREF AttachedRef = 0;
        int DeathCalls = 0;
        bool Animate = false;
        bool Ragdoll = true;
    };
    class LifecycleWeaponTemplate final : public ZHM3ItemTemplateWeapon
    {
    public:
        using ZHM3ItemTemplateWeapon::ZHM3ItemTemplateWeapon;
        ZItemTemplateAmmo* GetAmmoTemplate(int) override { return nullptr; }
    };
    class LifecycleWeapon final : public ZHM3ItemWeapon
    {
    public:
        using ZHM3ItemWeapon::ZHM3ItemWeapon;
        ZItemTemplate* GetItemTemplate() override { return Template; }
        ZItemTemplateAmmo* GetAmmoTemplate() override { return nullptr; }
        void Hide(bool hide) override { Hidden = hide; }
        ZItemTemplate* Template = nullptr;
        bool Hidden = false;
    };
    class LifecycleSpectator final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        using ZGROUP::SendCommand;
        void SendCommand(ZMSGID message, void* data, ZGEOM* sender) override
        {
            ++Calls;
            Message = message;
            Data = data;
            Sender = sender;
            ZCheckVisible::m_pCheckVisible->m_iNumSeers = 0;
        }
        int Calls = 0;
        ZMSGID Message = 0;
        void* Data = nullptr;
        ZGEOM* Sender = nullptr;
    };

    class RH4Lifecycle : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().m_bUseGameController = false;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                LifecycleSaved<bool> saved(CConfiguration::m_bInitConfig);
                CConfiguration::m_bInitConfig = false;
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialData));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            Input = ZUniMemory::New<LifecycleInput>();
            SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1);
            Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 128, 0x80000, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = nullptr;
            Game->m_pUsedWeaponPrims = nullptr;
            Game->m_pBigWeaponPrims = nullptr;
            Hero = MakeManual<LifecycleHitman>("lifecycle_hero");
            Hero->ZIKLNKOBJ::CreateActionDispatcher();
            Hero->m_CurrentStatus = 0;
            Hero->m_CurrentStatusExtended = 0;
            Hero->m_pZoneControl = nullptr;
            Hero->m_eCustomZone = eZoneUNDEFINED;
            Hero->m_bRequestZoneValidate = false;
            Visibility = ZUniMemory::New<ZCheckVisible>();
            Visibility->InitBaseConRout(&ZCheckVisible::ZCheckVisible_Producer.m_Data);
            ZCheckVisible::m_pCheckVisible = Visibility;
            Root = MakeGeom<ZROOM>("lifecycle_root");
            EngineData().m_pRoot = Root;
            Hero->BaseGeom()->m_pParent = Root->BaseGeom();
            ZMessageResolver::ResolveAll();
        }
        void TearDown() override
        {
            Hero->m_pAttachedRHandItem = nullptr;
            Hero->m_pInventory = nullptr;
            if (LevelControl)
            {
                LevelControl->End();
                ZUniMemory::Delete(LevelControl);
                Game->m_LevelControl = nullptr;
            }
            for (auto* geom : ManualGeoms)
            {
                auto* base = geom->BaseGeom();
                base->m_pParent = nullptr;
                base->m_lControl |= 0x80000000u;
                auto* hero = dynamic_cast<ZHitman3*>(geom);
                auto* console = hero ? static_cast<ZHitman3ControlConsoleStrafe*>(hero->m_pControlConsoleStrafe) : nullptr;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
                ZUniMemory::Delete(console);
            }
            for (auto* geom : Geoms)
                geom->Delete();
            EngineData().m_pRoot = nullptr;
            ZUniMemory::Delete(Visibility);
            ZUniMemory::Delete(Game);
            ZUniMemory::Delete(Actions);
            ++ZActionManager::m_iSeq;
            ZUniMemory::Delete(Input);
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
        }
        ZHM3LevelControlHideout* MakeLevelControl()
        {
            LevelControl = ZUniMemory::New<ZHM3LevelControlHideout>();
            LevelControl->InitBaseConRout(&ZHM3LevelControlHideout::ZHM3LevelControlHideout_Producer.m_Data);
            return LevelControl;
        }
        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = ZGeomBuffer::Instance().AllocGeom(name, T::m_TypeId, nullptr);
            auto* geom = static_cast<T*>(base->GetGeom());
            Geoms.push_back(geom);
            return geom;
        }
        template <typename T> T* MakeManual(const char* name)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            ManualGeoms.push_back(geom);
            return geom;
        }
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        LifecycleSaved<ZGeomBuffer*> Buffer{ZGeomBuffer::m_Instance};
        LifecycleSaved<ZEventBuffer*> Events{ZEventBuffer::m_Instance};
        LifecycleSaved<ZGeomEventListBuffers*> Lists{ZGeomEventList::m_pGeomEventListBuffers};
        LifecycleSaved<uint32_t> DeleteType{ZGeomBuffer::m_lDeleteGeomType};
        LifecycleSaved<const char*> GeomName{g_pGeomName};
        LifecycleSaved<ZBaseGeom*> Base{g_pBaseGeom};
        LifecycleSaved<ZGameData*> SavedGame{g_pGameData};
        LifecycleSaved<SysInput::ZInterface*> SavedInput{SysInput::instance};
        LifecycleSaved<ZActionManager*> SavedActions{Action::instance};
        LifecycleSaved<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        LifecycleSaved<ZCheckVisible*> SavedVisibility{ZCheckVisible::m_pCheckVisible};
        stlp::vector<SavedResolver> Resolvers;
        stlp::vector<ZGEOM*> ManualGeoms;
        stlp::vector<ZGEOM*> Geoms;
        LifecycleMaterials MaterialData;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        LifecycleInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        ZHM3GameData* Game = nullptr;
        LifecycleHitman* Hero = nullptr;
        ZCheckVisible* Visibility = nullptr;
        ZROOM* Root = nullptr;
        ZHM3LevelControlHideout* LevelControl = nullptr;
    };

    TEST_F(RH4Lifecycle, EmptyLevelLinkingResetsIteratorAndBindingsWithoutAnInventory)
    {
        EngineData().m_FileName = "M12";
        auto& linking = Game->m_LevelLinking;
        linking.m_sProfile = {};
        linking.m_sProfile.m_aDifficulties[0].m_iCurrentLevel = 12;
        for (auto& binding : linking.m_sProfile.m_aBindings)
        {
            binding.iDevice = -1;
            binding.iControl = -1;
        }
        linking.m_iSuitcaseIterator = 47;
        Hero->m_pInventoryEvent = nullptr;
        Hero->m_pInventory = nullptr;
        Hero->m_pWeaponsGroup = nullptr;
        Hero->InitializeLevelLinking();
        EXPECT_EQ(linking.m_iSuitcaseIterator, 0);
        EXPECT_EQ(Hero->m_pInventory, nullptr);
        EXPECT_EQ(linking.m_sProfile.m_aBindings[0].iControl, -1);
    }

    struct LifecycleWeaponSizeCase
    {
        ITEMSIZE Size;
        ITEMHANDS Hands;
        bool Attach;
    };
    class RH4LevelLinkingWeaponSize : public RH4Lifecycle,
        public ::testing::WithParamInterface<LifecycleWeaponSizeCase> {};

    TEST_P(RH4LevelLinkingWeaponSize, SavedWeaponEquipUsesSizeNotHands)
    {
        EngineData().m_FileName = "M12";
        auto& linking = Game->m_LevelLinking;
        linking.m_sProfile = {};
        auto& difficulty = linking.m_sProfile.m_aDifficulties[0];
        difficulty.m_iCurrentLevel = 12; // Native M12 skips default suitcase additions.
        const auto type = EHM3ItemType::eHM3Rifle_SG552_01;
        difficulty.m_iNumAvailableItems = 1;
        difficulty.m_aAvailableItems[0].m_eItemType = static_cast<int>(type);
        difficulty.m_aAvailableItems[0].m_bInSuitcase = true;
        difficulty.m_aAvailableItems[0].m_lNumAmmo = 1;
        linking.m_iSuitcaseIterator = 47;
        auto* itemTemplate = MakeManual<LifecycleWeaponTemplate>(ZHM3ItemTool::GetHM3ItemName(type));
        itemTemplate->m_eHM3ItemType = type;
        itemTemplate->m_eItemSize = GetParam().Size;
        itemTemplate->m_eItemHands = GetParam().Hands;
        auto* weapon = MakeManual<LifecycleWeapon>("saved_weapon");
        weapon->Template = itemTemplate;
        REFTAB32 inventory;
        inventory.Add(weapon->GetRef());
        Hero->m_pInventory = &inventory;
        MakeLevelControl();

        Hero->InitializeLevelLinking();

        EXPECT_EQ(Hero->AttachCalls, GetParam().Attach ? 1 : 0);
        EXPECT_EQ(Hero->AttachedRef, GetParam().Attach ? weapon->GetRef() : 0u);
        EXPECT_EQ(Hero->m_pAttachedRHandItem, GetParam().Attach ? weapon : nullptr);
        EXPECT_EQ(inventory.Count(), 1);
        EXPECT_TRUE(difficulty.m_aAvailableItems[0].m_bInSuitcase);
        EXPECT_EQ(difficulty.m_iNumAvailableItems, 1);
        EXPECT_EQ(linking.m_iSuitcaseIterator, 1);
        Hero->m_pInventory = nullptr;
    }

    INSTANTIATE_TEST_SUITE_P(PCSizePredicate, RH4LevelLinkingWeaponSize,
        ::testing::Values(
            LifecycleWeaponSizeCase{ITEMSIZE_LARGE, IH_ONEHANDED, true},
            LifecycleWeaponSizeCase{ITEMSIZE_LARGE, IH_TWOHANDED, true},
            LifecycleWeaponSizeCase{eITEMSIZE_SMALL, IH_ONEHANDED, false},
            LifecycleWeaponSizeCase{eITEMSIZE_SMALL, IH_TWOHANDED, false}));

    TEST_F(RH4Lifecycle, HideoutUsesAvailableRosterWithoutSelectingWeaponsOrOtherDifficulties)
    {
        auto& linking = Game->m_LevelLinking;
        linking.m_sProfile = {};
        linking.m_sProfile.m_iDifficulty = 1;
        const auto type = EHM3ItemType::eHM3Rifle_SG552_01;
        auto* itemTemplate = MakeManual<LifecycleWeaponTemplate>(ZHM3ItemTool::GetHM3ItemName(type));
        itemTemplate->m_eHM3ItemType = type;
        auto* weapon = MakeManual<LifecycleWeapon>("hideout_saved_weapon");
        weapon->Template = itemTemplate;
        MakeLevelControl();
        LevelControl->m_iNumberOfAmmoTypes = 0;
        auto& otherDifficulty = linking.m_sProfile.m_aDifficulties[0];
        otherDifficulty.m_iNumAvailableItems = 1;
        otherDifficulty.m_aAvailableItems[0].m_eItemType = static_cast<int>(type);
        otherDifficulty.m_aAvailableItems[0].m_bInSuitcase = true;
        EXPECT_FALSE(LevelControl->CheckItem(weapon->GetRef()));
        EXPECT_TRUE(weapon->Hidden);

        auto& selectedDifficulty = linking.m_sProfile.m_aDifficulties[1];
        selectedDifficulty.m_iNumAvailableItems = 1;
        selectedDifficulty.m_aAvailableItems[0].m_eItemType = static_cast<int>(type);
        selectedDifficulty.m_aAvailableItems[0].m_bInSuitcase = false;
        EXPECT_TRUE(LevelControl->CheckItem(weapon->GetRef()));
        EXPECT_FALSE(weapon->Hidden);
        EXPECT_FALSE(selectedDifficulty.m_aAvailableItems[0].m_bInSuitcase);
        EXPECT_EQ(LevelControl->m_iNumberOfAmmoTypes, 0);
    }

    TEST_F(RH4Lifecycle, HideoutCustomWeaponStateRejectsOrdinaryWeaponWithAllUpgradeBits)
    {
        auto& linking = Game->m_LevelLinking;
        linking.m_sProfile = {};
        auto& difficulty = linking.m_sProfile.m_aDifficulties[0];
        const auto type = EHM3ItemType::eHM3Gun_HKusp_01;
        difficulty.m_iNumAvailableItems = 13;
        auto& entry = difficulty.m_aAvailableItems[12];
        entry.m_eItemType = static_cast<int>(type);
        entry.m_lUpgradeMask = 0xFFFFFFFFu;
        entry.m_lNumAmmo = 37;
        entry.m_bInSuitcase = true;
        auto* itemTemplate = MakeGeom<ZHM3ItemTemplateWeapon>("Gun_HKusp_01");
        itemTemplate->m_eHM3ItemType = type;
        auto* weapon = MakeGeom<ZHM3ItemWeapon>("HKusp");
        weapon->m_rItemTemplate = itemTemplate->GetRef();
        MakeLevelControl();

        ASSERT_EQ(weapon->GetObjectId(), ZHM3ItemWeapon::m_Id);
        ASSERT_EQ(itemTemplate->GetObjectId(), ZHM3ItemTemplateWeapon::m_Id);
        ASSERT_EQ(weapon->GetItemTemplate(), itemTemplate);
        ASSERT_EQ(weapon->GetHM3ItemType(), type);
        sSuitcaseItem available{};
        ASSERT_EQ(linking.GetAvailableItem(static_cast<int>(type), available), 12);
        ASSERT_EQ(available.m_lUpgradeMask, uint64_t{0xFFFFFFFFu});
        uint8_t profileBefore[sizeof(linking.m_Profile)];
        std::memcpy(profileBefore, linking.m_Profile, sizeof(profileBefore));

        // PC 0x6B3020 rejects the ordinary object before interpreting this mask as upgrades.
        EXPECT_FALSE(LevelControl->CheckCustomWeaponState(weapon->GetRef()));

        EXPECT_EQ(std::memcmp(profileBefore, linking.m_Profile, sizeof(profileBefore)), 0);
        EXPECT_EQ(weapon->GetItemTemplate(), itemTemplate);
        EXPECT_EQ(weapon->GetHM3ItemType(), type);
    }

    TEST_F(RH4Lifecycle, HideoutCustomWeaponStateRejectsNullAndGroupReferences)
    {
        auto& linking = Game->m_LevelLinking;
        linking.m_sProfile = {};
        auto* group = MakeGeom<ZGROUP>("hideout_non_weapon");
        MakeLevelControl();
        ASSERT_NE(group->GetRef(), 0u);
        ASSERT_EQ(group->GetObjectId(), ZGROUP::m_Id);
        uint8_t profileBefore[sizeof(linking.m_Profile)];
        std::memcpy(profileBefore, linking.m_Profile, sizeof(profileBefore));

        EXPECT_FALSE(LevelControl->CheckCustomWeaponState(0));
        EXPECT_EQ(std::memcmp(profileBefore, linking.m_Profile, sizeof(profileBefore)), 0);
        EXPECT_FALSE(LevelControl->CheckCustomWeaponState(group->GetRef()));
        EXPECT_EQ(std::memcmp(profileBefore, linking.m_Profile, sizeof(profileBefore)), 0);
    }

    TEST_F(RH4Lifecycle, HideoutCustomWeaponStateAcceptsCustomWeaponWithZeroUpgradeMask)
    {
        auto& linking = Game->m_LevelLinking;
        linking.m_sProfile = {};
        auto& difficulty = linking.m_sProfile.m_aDifficulties[0];
        const auto type = EHM3ItemType::eHM3CustomSMG;
        difficulty.m_iNumAvailableItems = 1;
        difficulty.m_aAvailableItems[0].m_eItemType = static_cast<int>(type);
        auto* itemTemplate = MakeGeom<ZHM3ItemWeaponCustomTemplate>(ZHM3ItemTool::GetHM3ItemName(type));
        itemTemplate->m_eHM3ItemType = type;
        auto* weapon = MakeGeom<ZHM3ItemWeaponCustom>("hideout_custom_weapon");
        weapon->m_rItemTemplate = itemTemplate->GetRef();
        Game->m_pWeaponUgradeControl = nullptr;
        MakeLevelControl();
        uint8_t profileBefore[sizeof(linking.m_Profile)];
        std::memcpy(profileBefore, linking.m_Profile, sizeof(profileBefore));
        uint32_t visibleBone = 1;
        weapon->m_VisibleBones.Add(&visibleBone);

        EXPECT_TRUE(LevelControl->CheckCustomWeaponState(weapon->GetRef()));

        EXPECT_EQ(weapon->m_VisibleBones.Find(&visibleBone), -1);
        EXPECT_EQ(std::memcmp(profileBefore, linking.m_Profile, sizeof(profileBefore)), 0);
        EXPECT_EQ(weapon->GetItemTemplate(), itemTemplate);
        // The native template destructor leaves this separately allocated table owned by the scene.
        ZUniMemory::Delete(itemTemplate->m_pUpgrades);
        itemTemplate->m_pUpgrades = nullptr;
    }

    TEST_F(RH4Lifecycle, CombineRegistrationPreservesOrderDuplicatesAndNullGroups)
    {
        Hero->RegisterCombineItemInstance(EHM3ItemType::eHM3RemoteBomb, EHM3ItemType::eHM3RemoteControl, Root);
        Hero->RegisterCombineItemInstance(EHM3ItemType::eHM3RemoteBomb, EHM3ItemType::eHM3RemoteControl, nullptr);
        ASSERT_EQ(Hero->m_CombineItems.Count(), 2u);
        EXPECT_EQ(Hero->m_CombineItems.Get(0)->m_eItemType1, EHM3ItemType::eHM3RemoteBomb);
        EXPECT_EQ(Hero->m_CombineItems.Get(0)->m_eItemType2, EHM3ItemType::eHM3RemoteControl);
        EXPECT_EQ(Hero->m_CombineItems.Get(0)->m_pCombineGroup, Root);
        EXPECT_EQ(Hero->m_CombineItems.Get(1)->m_pCombineGroup, nullptr);
    }
    TEST_F(RH4Lifecycle, CombineRegistrationAssertsAtTheNativeTenEntryLimit)
    {
        for (unsigned i = 0; i < 10; ++i)
            Hero->RegisterCombineItemInstance(EHM3ItemType::eHM3NoType, EHM3ItemType::eHM3NoType, nullptr);
        EXPECT_THROW(Hero->RegisterCombineItemInstance(EHM3ItemType::eHM3NoType,
            EHM3ItemType::eHM3NoType, nullptr), std::runtime_error);
        EXPECT_EQ(Hero->m_CombineItems.Count(), 10u);
    }
    TEST_F(RH4Lifecycle, RoomWithoutSecurityOrControllerResetsZoneAndUsesActualOwnerForOutside)
    {
        Root->m_eLocationState = ZROOM::eOUTSIDE;
        auto* notified = MakeGeom<ZROOM>("notified_room");
        notified->m_eLocationState = ZROOM::eINSIDE;
        Hero->m_eRoomZone = eZone3;
        Hero->OnRoomChange(notified);
        EXPECT_EQ(Hero->m_eRoomZone, eZoneUNDEFINED);
        EXPECT_TRUE(Hero->m_bIsInOutsideLocation);
    }
    TEST_F(RH4Lifecycle, RoomSecurityTakesPrecedenceOverController)
    {
        auto* security = static_cast<ZSecurityZone*>(Root->AddEvent("ZGEOM_SecurityZone"));
        ASSERT_NE(security, nullptr);
        security->m_eZone.SetBitfield(eZone3A);
        auto* control = static_cast<ZZoneControl*>(Root->AddEvent("ZGEOM_ZoneControl"));
        ASSERT_NE(control, nullptr);
        control->m_eZone.SetBitfield(eZone1);
        control->m_Rooms.Add(Root->GetRef());
        Hero->m_pZoneControl = Root;
        Hero->OnRoomChange(Root);
        EXPECT_EQ(Hero->m_eRoomZone, eZone3A);
    }
    TEST_F(RH4Lifecycle, ControllerSelectsFirstMatchingZoneAndRetainsPriorZoneOnMiss)
    {
        auto* controller = MakeGeom<ZGROUP>("zone_controller");
        Hero->m_pZoneControl = controller;
        auto* control = static_cast<ZZoneControl*>(controller->AddEvent("ZGEOM_ZoneControl"));
        control->m_eZone.SetBitfield(eZone2B);
        Hero->m_eRoomZone = eZone3B;
        Hero->OnRoomChange(Root);
        EXPECT_EQ(Hero->m_eRoomZone, eZone3B);
        control->m_Rooms.Add(Root->GetRef());
        Hero->OnRoomChange(Root);
        EXPECT_EQ(Hero->m_eRoomZone, eZone2B);
    }
    TEST_F(RH4Lifecycle, PostInitSkipsInventoryOnSavedGameAndSetsNativeControlBits)
    {
        EngineData().m_LoadingGame = true;
        Hero->m_CurrentStatusExtended = 0x40000u;
        Hero->m_bAutoCrouchWhenTighteningFiberWire = true;
        const uint32_t original = Hero->BaseGeom()->Control();
        Hero->PostClassInit();
        EXPECT_EQ(Hero->BaseGeom()->Control(), original | 0x3000000u);
        EXPECT_TRUE(Hero->m_bAutoCrouchWhenTighteningFiberWire);
        EXPECT_EQ(Visibility->FindSeeableID(Hero), uint8_t{255});
    }
    TEST_F(RH4Lifecycle, SpectatorBroadcastIgnoresAnUnregisteredPlayer)
    {
        auto* spectator = MakeManual<LifecycleSpectator>("unregistered_spectator");
        Visibility->m_iNumSeers = 1;
        Visibility->m_Seers[0].pSeer = spectator;
        Hero->SendCommandToSpectators(123, nullptr);
        EXPECT_EQ(spectator->Calls, 0);
    }

    TEST_F(RH4Lifecycle, SpectatorBroadcastUsesSnapshotAndPreservesPayloadAndSender)
    {
        const auto id = Visibility->AddSeeable(Hero, Hero->BaseGeom()->m_vPos.Get(), 8);
        auto* first = MakeManual<LifecycleSpectator>("first_spectator");
        auto* second = MakeManual<LifecycleSpectator>("second_spectator");
        Visibility->m_iNumSeers = 2;
        Visibility->m_Seers[0].pSeer = first;
        Visibility->m_Seers[1].pSeer = second;
        Visibility->m_Seers[0].Objects[id].SetVisible(true);
        Visibility->m_Seers[1].Objects[id].SetVisible(true);
        int payload = 47;
        Hero->SendCommandToSpectators(123, &payload);
        EXPECT_EQ(first->Calls, 1);
        EXPECT_EQ(second->Calls, 1);
        EXPECT_EQ(second->Message, 123);
        EXPECT_EQ(second->Data, &payload);
        EXPECT_EQ(second->Sender, Hero);
    }
    TEST_F(RH4Lifecycle, SpectatorBroadcastHonorsTheNativeSixtyFourRecipientLimit)
    {
        const auto id = Visibility->AddSeeable(Hero, Hero->BaseGeom()->m_vPos.Get(), 8);
        auto* spectator = MakeManual<LifecycleSpectator>("limited_spectator");
        Visibility->m_iNumSeers = 65;
        for (unsigned i = 0; i < 65; ++i)
        {
            Visibility->m_Seers[i].pSeer = spectator;
            Visibility->m_Seers[i].Objects[id].SetVisible(true);
        }
        Hero->SendCommandToSpectators(123, nullptr);
        EXPECT_EQ(spectator->Calls, 64);
    }

    TEST_F(RH4Lifecycle, ForceDieDispatchUsesVirtualDeathWithNativeArguments)
    {
        Hero->m_msgForceDie = 475;
        EXPECT_EQ(Hero->ClassCommand(475, nullptr), 0);
        EXPECT_EQ(Hero->DeathCalls, 1);
        EXPECT_TRUE(Hero->Animate);
        EXPECT_FALSE(Hero->Ragdoll);
    }
    TEST_F(RH4Lifecycle, InspectionUsesPublishedPlayersSuitEvenWhenCalledOnAnotherPlayer)
    {
        auto* suit = MakeGeom<ZHM3HmAs>("published_suit");
        Hero->m_pCurrentSuit = suit;
        auto* receiver = MakeManual<LifecycleHitman>("other_player");
        receiver->ZIKLNKOBJ::CreateActionDispatcher();
        receiver->m_pCurrentSuit = nullptr;
        Game->m_Hitman3 = Hero;
        auto* tracker = static_cast<ZClothTracker*>(Root->AddEvent("ZGEOM_ClothTracker"));
        Game->m_pClothTracker = tracker;
        tracker->m_Clothes.Resize(1);
        tracker->m_Clothes[0].rHitmanAs = suit->GetRef();
        tracker->m_Inspectors.Resize(1);
        tracker->m_Inspectors[0] = SInspector{};
        tracker->m_Inspectors[0].rSeerActor = 100;
        tracker->m_Inspectors[0].iClothIdx = 0;
        ASSERT_TRUE(receiver->OnStartInspection(100));
        EXPECT_TRUE(tracker->m_Inspectors[0].bInvestigating);
        EXPECT_EQ(tracker->m_Inspectors.Count(), 1u);
        EXPECT_EQ(tracker->m_iCurrInspectCloth, 0);
    }
    TEST_F(RH4Lifecycle, SecurityZoneFactoryAndPatchMatchNativeExtentAndOrdinals)
    {
        auto* zone = static_cast<ZSecurityZone*>(Root->AddEvent("ZGEOM_SecurityZone"));
        ASSERT_NE(zone, nullptr);
        EXPECT_EQ(zone->m_eZone.GetBitfield(), 0u);
        zone->SetSecurityZonePatch(8);
        EXPECT_EQ(zone->m_eZone.GetBitfield(), 128u);
        zone->SetSecurityZonePatch(0);
        EXPECT_EQ(zone->m_eZone.GetBitfield(), 0u);
        EXPECT_THROW({ int value; zone->GetSecurityZonePatch(value); }, std::runtime_error);
        auto* node = zone->GetProperties().First;
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Filter, 2u);
        node = node->m_Next;
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Filter, 2u);
        node = node->m_Next;
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Filter, 3u);
        node = node->m_Next;
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Filter, 1u);
        EXPECT_EQ(node->m_Next, nullptr);
    }
    TEST_F(RH4Lifecycle, SecurityRoomEventDoesNotOverrideCustomZone)
    {
        auto* zone = static_cast<ZSecurityZone*>(Root->AddEvent("ZGEOM_SecurityZone"));
        zone->m_eZone.SetBitfield(eZoneMegaForbidden);
        zone->m_bHitmanInside = false;
        Hero->m_eCustomZone = eZone1;
        zone->FrameUpdate();
        EXPECT_EQ(Hero->m_eCustomZone, eZone1);
        EXPECT_FALSE(Hero->m_bRequestZoneValidate);
        EXPECT_FALSE(zone->m_bHitmanInside);
    }
    TEST_F(RH4Lifecycle, GenericSecurityVolumeEntersRaisesOnlyAndClearsOnExit)
    {
        auto* volume = MakeGeom<ZGROUP>("security_volume");
        volume->BaseGeom()->m_vSize = ZVector3(100, 100, 100);
        auto* zone = static_cast<ZSecurityZone*>(volume->AddEvent("ZGEOM_SecurityZone"));
        zone->m_bHitmanInside = false;
        zone->m_bClearOnExit = true;
        zone->m_eZone.SetBitfield(eZone3);
        zone->FrameUpdate();
        EXPECT_TRUE(zone->m_bHitmanInside);
        EXPECT_EQ(Hero->m_eCustomZone, eZone3);
        EXPECT_TRUE(Hero->m_bRequestZoneValidate);
        Hero->m_bRequestZoneValidate = false;
        zone->m_eZone.SetBitfield(eZone1);
        zone->FrameUpdate();
        EXPECT_EQ(Hero->m_eCustomZone, eZone3);
        EXPECT_FALSE(Hero->m_bRequestZoneValidate);
        Hero->BaseGeom()->m_vPos = ZVector3(500, 0, 0);
        zone->FrameUpdate();
        EXPECT_FALSE(zone->m_bHitmanInside);
        EXPECT_EQ(Hero->m_eCustomZone, eZoneUNDEFINED);
        EXPECT_TRUE(Hero->m_bRequestZoneValidate);
    }
    TEST_F(RH4Lifecycle, GenericSecurityVolumeCanRetainZoneOnExit)
    {
        auto* volume = MakeGeom<ZGROUP>("retained_security");
        volume->BaseGeom()->m_vSize = ZVector3(1, 1, 1);
        auto* zone = static_cast<ZSecurityZone*>(volume->AddEvent("ZGEOM_SecurityZone"));
        zone->m_bHitmanInside = true;
        zone->m_bClearOnExit = false;
        Hero->m_eCustomZone = eZone2;
        Hero->BaseGeom()->m_vPos = ZVector3(500, 0, 0);
        zone->FrameUpdate();
        EXPECT_FALSE(zone->m_bHitmanInside);
        EXPECT_EQ(Hero->m_eCustomZone, eZone2);
        EXPECT_FALSE(Hero->m_bRequestZoneValidate);
    }
}
