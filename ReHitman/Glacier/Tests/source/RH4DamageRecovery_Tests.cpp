#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/UI/ZActionMenu.h>
#include <BloodMoney/Game/UI/ZDropDisplay.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/GameBase/ZFightController.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/CRagdoll2.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/PostFilter/ZPostFilter.h>
#include <Glacier/Render/View/ZRenderViewBase.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cstddef>
#include <cstring>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZHitman3) == 0x1478);
    static_assert(sizeof(ZHM3Damage) == 0x90);
    static_assert(sizeof(SHitInfo) == 0x18);
    static_assert(sizeof(COLI) == 0x68);
    static_assert(std::is_same_v<decltype(&ZHitman3::OnProjectileHit), void (ZHitman3::*)(ZHM3Damage*)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::TakeDamage),
        uint8_t (ZHitman3::*)(float, const ZVector3*, const ZVector3*, uint16_t, bool)>);
    RE_VERIFY_OFFSET(ZHM3Damage, HitInfo, 0x00);
    RE_VERIFY_OFFSET(ZHM3Damage, m_Coli, 0x18);
    RE_VERIFY_OFFSET(ZHM3Damage, m_eDamageType, 0x80);
    RE_VERIFY_OFFSET(ZHM3Damage, m_bBigForce, 0x84);
    RE_VERIFY_OFFSET(ZHM3Damage, m_fBaseDamage, 0x88);
    RE_VERIFY_OFFSET(ZHM3Damage, m_BodyPart, 0x8C);
    RE_VERIFY_OFFSET(SHitInfo, pColi, 0x00);
    RE_VERIFY_OFFSET(SHitInfo, rShot, 0x04);
    RE_VERIFY_OFFSET(SHitInfo, rWeapon, 0x08);
    RE_VERIFY_OFFSET(SHitInfo, rWeaponOwner, 0x0C);
    RE_VERIFY_OFFSET(SHitInfo, rWeaponTemplate, 0x10);
    RE_VERIFY_OFFSET(SHitInfo, fRange, 0x14);
    static_assert(std::is_same_v<decltype(&ZHitman3::GiveHealth), void (ZHitman3::*)(float, bool)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::AbortDeathSequence), void (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::UpdateDeathSequence), void (ZHitman3::*)()>);
    RE_VERIFY_OFFSET(ZHitman3, m_bDeathSequenceActive, 0x13F4);
    RE_VERIFY_OFFSET(ZHitman3, m_ttDeathSequenceStartTime, 0x13F8);
    RE_VERIFY_OFFSET(ZHitman3, m_fDeathSequenceTimeToDie, 0x1408);
    RE_VERIFY_OFFSET(ZHitman3, m_iDeathSequenceNrKills, 0x140C);
    RE_VERIFY_OFFSET(ZHitman3, m_fDeathSequenceNrKillsAbortSequence, 0x1410);
    RE_VERIFY_OFFSET(ZHitman3, m_pPostFilterAnimDeathSequence, 0x1414);
    RE_VERIFY_OFFSET(ZHitman3, m_bDiePostfilterEnabled, 0x1418);
    RE_VERIFY_OFFSET(ZHitman3, m_fHitpoints, 0xFA4);
    RE_VERIFY_OFFSET(ZHitman3, m_fHitpointsMax, 0xFA8);
    RE_VERIFY_OFFSET(ZHitman3, m_fAdrenalineHitpoints, 0xFAC);
    RE_VERIFY_OFFSET(ZHitman3, m_fAdrenalineTimer, 0xFB0);

    void ExpectEmptyRagdollCollisionInfo(const SRagdollCollisionInfo& info)
    {
        const auto* bytes = reinterpret_cast<const unsigned char*>(&info);
        EXPECT_EQ(bytes[offsetof(SRagdollCollisionInfo, bCollision)], 0u);
        EXPECT_EQ(bytes[offsetof(SRagdollCollisionInfo, bInWater)], 0u);
        EXPECT_EQ(info.rWaterBox, 0u);
        EXPECT_EQ(bytes[offsetof(SRagdollCollisionInfo, bWaterImpact)], 0u);
        EXPECT_EQ(info.nCollides, 0u);
        for (const auto& part : info.sPartColi)
        {
            const auto* partBytes = reinterpret_cast<const unsigned char*>(&part);
            EXPECT_EQ(partBytes[offsetof(SRagdollCollisionInfo::SPartColi, bCollision)], 0u);
            EXPECT_EQ(partBytes[offsetof(SRagdollCollisionInfo::SPartColi, bImpact)], 0u);
            EXPECT_EQ(part.rGeom, 0u);
        }
    }

    TEST(RagdollCollisionInitialization, DefaultConstructionClearsPCFlagsAndReferencesOnReusedStorage)
    {
        // PC 0x5708D0; do not rely on value-initialization or zero-filled pages.
        struct DefaultHistory
        {
            DefaultHistory() {}
            SRagdollCollisionInfo Info;
        };
        alignas(DefaultHistory) unsigned char storage[sizeof(DefaultHistory)];
        std::memset(storage, 0xA5, sizeof(storage));
        auto* history = znew_placement(reinterpret_cast<DefaultHistory*>(storage));
        ExpectEmptyRagdollCollisionInfo(history->Info);
        history->~DefaultHistory();
    }

    TEST(RagdollCollisionInitialization, BothRagdollModesInitializeEmbeddedCollisionHistory)
    {
        // Captured M13 old water REF 0x6F6C6609 was read before the first Move.
        for (const bool ragdollMode : {false, true})
        {
            alignas(CRagdoll2) unsigned char storage[sizeof(CRagdoll2)];
            std::memset(storage, 0xA5, sizeof(storage));
            auto* ragdoll = znew_placement(reinterpret_cast<CRagdoll2*>(storage), ragdollMode);
            ExpectEmptyRagdollCollisionInfo(ragdoll->m_ColiInfo);
            EXPECT_FALSE(ragdoll->IsActive());
            EXPECT_EQ(ragdoll->IsRagdoll(), ragdollMode);
            ragdoll->~CRagdoll2();
        }
    }

    template <typename T>
    struct RecoverySavedValue
    {
        T& Value;
        T Previous;
        explicit RecoverySavedValue(T& value) : Value(value), Previous(value) {}
        ~RecoverySavedValue() { Value = Previous; }
    };

    struct RecoveryMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        RecoveryMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(RecoveryMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(RecoveryMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(RecoveryMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(RecoveryMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(RecoveryMaterials, Data);
        }
    };

    class RecoveryInput final : public ZSysInput
    {
    public:
        void SetActiveController(int controller) override { Controller = controller; ++Calls; }
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
        int Controller = -1;
        int Calls = 0;
    };

    class RecoveryHitman final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        void Die(bool animate, bool ragdoll) override
        {
            ++DeathCalls;
            AnimateDeath = animate;
            ForceRagdoll = ragdoll;
        }
        ZItemWeapon* GetRHandWeapon() const override { return Right; }
        ZItemWeapon* GetLHandWeapon() const override { return Left; }
        bool GodMode() override { return Invulnerable; }
        SREF PlaySpeech(uint32_t, int, bool) override { return 0; }
        SIKBoneCollision GetBoneCollision(const ZVector3& position, const ZVector3& normal) override
        {
            ++CollisionCalls;
            CollisionPosition = position;
            CollisionNormal = normal;
            return Collision;
        }
        void SetHitAnimHandle(ZAnimVariationHandle& handle) override
        {
            ++HitHandleCalls;
            SelectedHandle = handle.iIndex;
            ZLNKWHANDS::SetHitAnimHandle(handle);
        }
        void DragBody(ZGEOM* body) override
        {
            ++DragCalls;
            EXPECT_EQ(body, nullptr);
            EXPECT_FALSE(m_Actions.m_bSneaking);
        }
        bool Invulnerable = false;
        SIKBoneCollision Collision{1, true};
        ZVector3 CollisionPosition{};
        ZVector3 CollisionNormal{};
        int CollisionCalls = 0;
        int HitHandleCalls = 0;
        int SelectedHandle = -1;
        int DragCalls = 0;
        ZItemWeapon* Right = nullptr;
        ZItemWeapon* Left = nullptr;
        int DeathCalls = 0;
        bool AnimateDeath = false;
        bool ForceRagdoll = true;
    };

    class DamageTemplate final : public ZItemTemplateWeapon
    {
    public:
        using ZItemTemplateWeapon::ZItemTemplateWeapon;
        double CalcDamage(const ZItemWeapon* weapon, float distance) override
        {
            ++DamageCalls;
            Weapon = weapon;
            Distance = distance;
            Order.push_back(1);
            return Amount;
        }
        int GetWeaponType() override
        {
            Order.push_back(2);
            return WT_PISTOL;
        }
        double Amount = 10.0;
        float Distance = -1.0f;
        const ZItemWeapon* Weapon = nullptr;
        int DamageCalls = 0;
        stlp::vector<int> Order;
    };

    class DamageWeapon final : public ZItemWeapon
    {
    public:
        DamageWeapon(const char* name, ZBaseGeom* base) : ZItemWeapon(name, base)
        { m_rMuzzleLight = 0; }
        ZItemTemplateWeapon* GetWeaponTemplate() override { ++TemplateCalls; return Template; }
        DamageTemplate* Template = nullptr;
        int TemplateCalls = 0;
    };

    class ActorImpactTemplate final : public ZHM3ItemTemplateWeapon
    {
    public:
        using ZHM3ItemTemplateWeapon::ZHM3ItemTemplateWeapon;
        ZItemTemplateAmmo* GetAmmoTemplate(int) override { return nullptr; }
        double CalcImpact(const ZItemWeapon* weapon, float distance) override
        {
            ++ImpactCalls;
            EXPECT_EQ(weapon, nullptr);
            Distance = distance;
            return 17.0;
        }
        int ImpactCalls = 0;
        float Distance = -1.0f;
    };

    class ActorDamageReceiver final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        bool ActivateRagdoll(bool, bool, bool) override { ++RagdollCalls; return false; }
        void OnCameraEnter() override { ++CameraEnterCalls; }
        void SendCommand(ZMSGID message, void*, ZGEOM*) override
        {
            ++Commands;
            LastCommand = message;
        }
        float GetWeaponStrength() override
        {
            if (!ProbeCombatStrength)
                return ZHM3Actor::GetWeaponStrength();
            CombatCalls.push_back(1);
            return CombatWeaponStrength;
        }
        float GetHealth() const override
        {
            if (ProbeCombatStrength)
                CombatCalls.push_back(2);
            return ZHM3Actor::GetHealth();
        }
        bool ProbeCombatStrength = false;
        float CombatWeaponStrength = 0;
        mutable stlp::vector<int> CombatCalls;
        int RagdollCalls = 0;
        int CameraEnterCalls = 0;
        int Commands = 0;
        ZMSGID LastCommand = 0;
    };

    class DamageWindows final : public ZWINDOWS
    {
    public:
        using ZWINDOWS::ZWINDOWS;
        void PopWindow() override
        {
            ++Pops;
            EXPECT_TRUE(Hero->m_Actions.m_bSneaking);
        }
        RecoveryHitman* Hero = nullptr;
        int Pops = 0;
    };

    class RecoveryFilter final : public ZPostFilter
    {
    public:
        uint32_t* GetRedPalette(uint32_t) override { ADD_FAILURE(); return nullptr; }
        uint32_t* GetGreenPalette(uint32_t) override { ADD_FAILURE(); return nullptr; }
        uint32_t* GetBluePalette(uint32_t) override { ADD_FAILURE(); return nullptr; }
        uint8_t* GetZBufferPalette() override { ADD_FAILURE(); return nullptr; }
        void UpdateCurvePalettes() override { ADD_FAILURE(); }
    };

    class RecoverySound final : public ZDllSound
    {
    public:
        bool InstallSynthesizer() override { ADD_FAILURE(); return false; }
        void AddSourceCommand(Glacier::ZSoundObject*, SStartSoundBase*) override { ADD_FAILURE(); }
        void AddListenerCommands() override { ADD_FAILURE(); }
        void FreeSynth() override {}
        bool SynthModuleReady() override { return false; }
        void RemovePlayBuffer(ZREF) override {}
        Glacier::ZSoundObject* SRefToPtr(ZREF reference) override
        {
            ++Lookups;
            return reference == Reference && !Missing ? &Object : nullptr;
        }
        static constexpr ZREF Reference = 0x700u;
        Glacier::ZSoundObject Object;
        int Lookups = 0;
        bool Missing = false;
    };

    class RecoveryDraw final : public ZRenderDraw
    {
    public:
        IView* FindView(uint32_t id) override { EXPECT_EQ(id, 0u); return View; }
        void RemoveBaseGeom(ZBaseGeom* geom, bool decals) override
        {
            Removed = geom;
            RemoveDecals = decals;
            ++Removals;
        }
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override
        { ADD_FAILURE(); return nullptr; }
        ZRenderViewBase* View = nullptr;
        ZBaseGeom* Removed = nullptr;
        bool RemoveDecals = false;
        int Removals = 0;
    };

    class RecoveryWindow final : public ZRender
    {
    public:
        RecoveryWindow() : ZRender(0, nullptr) {}
        ZRenderDrawBase* GetDrawBase() override { return Draw; }
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
        RecoveryDraw* Draw = nullptr;
    };

    class RH4DamageRecovery : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fActualTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().m_bUseGameController = false;
            SysInterface().m_pSoundDll = nullptr;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                RecoverySavedValue<bool> init(CConfiguration::m_bInitConfig);
                CConfiguration::m_bInitConfig = false;
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialData));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            Input = ZUniMemory::New<RecoveryInput>();
            SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1);
            Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 32, 0x40000, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = nullptr;
            Game->m_pUsedWeaponPrims = nullptr;
            Game->m_pBigWeaponPrims = nullptr;
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            Hero = ZUniMemory::New<RecoveryHitman>("recovery", base);
            Hero->ZIKLNKOBJ::CreateActionDispatcher();
            Hero->m_bDeathSequenceActive = false;
            Hero->m_bDiePostfilterEnabled = false;
            Hero->m_pPostFilterAnimDeathSequence = nullptr;
            Hero->m_AudioEffect_Dying = 0;
            Hero->m_CurrentStatus = 0;
            Hero->m_CurrentStatusExtended = 0;
            Hero->m_fHitpoints = 40.0f;
            Hero->m_fHitpointsMax = 100.0f;
            Hero->m_fAdrenalineHitpoints = 3.0f;
            Hero->m_fAdrenalineTimer = 7.0f;
            Hero->m_iDeathSequenceNrKills = 0;
            Hero->m_fDeathSequenceNrKillsAbortSequence = 2.0f;
            Hero->m_ttDeathSequenceStartTime.secs = 1024;
            Hero->m_fDeathSequenceTimeToDie = 2.0f;
            Draw = ZUniMemory::New<RecoveryDraw>();
            Window = ZUniMemory::New<RecoveryWindow>();
            Window->Draw = Draw;
            PreviousWindow = SysInterface().WindowFirst;
            SysInterface().WindowFirst = Window;
        }

        void TearDown() override
        {
            if (Hero)
            {
                auto* base = Hero->BaseGeom();
                auto* console = static_cast<ZHitman3ControlConsoleStrafe*>(Hero->m_pControlConsoleStrafe);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Hero);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
                ZUniMemory::Delete(console);
            }
            for (auto* geom : DirectGeoms)
            {
                auto* base = geom->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            for (auto* geom : Geoms) geom->Delete();
            for (auto* event : Events) ZUniMemory::Delete(event);
            if (View) { View->m_pPostFilter = nullptr; ZUniMemory::Delete(View); }
            ZUniMemory::Delete(Filter);
            SysInterface().WindowFirst = PreviousWindow;
            ZUniMemory::Delete(Window);
            ZUniMemory::Delete(Draw);
            ZUniMemory::Delete(Game);
            SysInterface().m_pSoundDll = nullptr;
            ZUniMemory::Delete(Sound);
            ZUniMemory::Delete(Actions);
            ++ZActionManager::m_iSeq;
            ZUniMemory::Delete(Input);
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
        }

        template <typename T>
        T* MakeGeom(const char* name)
        {
            auto* base = ZGeomBuffer::Instance().AllocGeom(name, T::m_TypeId, nullptr);
            auto* geom = static_cast<T*>(base->GetGeom());
            Geoms.push_back(geom);
            return geom;
        }

        template <typename T>
        T* MakeDirectGeom(const char* name)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(0.0f);
            DirectGeoms.push_back(geom);
            return geom;
        }

        void PrepareDamage()
        {
            Gui = MakeGeom<ZGui>("damage_gui");
            Gui->m_MenuOpenFlags = 0;
            Hero->m_fHitpoints = Hero->m_fHitpointsMax = 1000.0f;
            Hero->m_bAllowHeadShotsAgainstHitman = true;
            ZLNKWHANDS::m_fDmgMultTorso = 1.0f;
            Hero->m_rSpeechSound = 0;
            Hero->m_ttLastHitAnimTime.secs = 0;
            Hero->m_ttDamageGraceTime.secs = 0;
            Hero->BaseGeom()->m_mMat.Reset();
            Hero->BaseGeom()->m_vPos = ZVector3(0.0f);
            auto& profile = Game->m_LevelLinking.m_sProfile;
            profile.m_iDifficulty = 0;
            profile.m_aDifficulties[0].m_iCurrentLevel = 9;
            profile.m_aDifficulties[0].m_iNumAvailableItems = 0;
            for (int i = 0; i < 11; ++i)
                ZHitman3::m_HitAnimHandles[i].iIndex = static_cast<int16_t>(100 + i);
            Owner = MakeGeom<ZSTDOBJ>("damage_owner");
            Owner->BaseGeom()->m_mMat.Reset();
            Owner->BaseGeom()->m_vPos = ZVector3(3.0f, 4.0f, 0.0f);
        }

        void InstallDamageWeapon()
        {
            Weapon = MakeDirectGeom<DamageWeapon>("damage_weapon");
            Template = MakeDirectGeom<DamageTemplate>("damage_template");
            Weapon->Template = Template;
        }

        ActorDamageReceiver* MakeDamageActor()
        {
            // ClassCommand normally runs after scene-wide message resolution.
            ZMessageResolver::ResolveAll();
            auto* actor = MakeDirectGeom<ActorDamageReceiver>("damage_actor");
            actor->ZIKLNKOBJ::CreateActionDispatcher();
            actor->m_bCutSequence = true;
            actor->m_ActorState = ZActor::ACTORSTATE_DEAD;
            actor->m_ExtraFlags.loadSaveMask2 = 0;
            actor->m_LoadSaveMask = 0;
            actor->m_rSpeechSound = 0;
            actor->m_vLastHitPos = ZVector3(-1.0f);
            actor->m_vLastHitDir = ZVector3(-2.0f);
            actor->m_fLastHitForce = -3.0f;
            return actor;
        }

        void InitDamage(ZHM3Damage& damage, bool explosive)
        {
            damage.HitInfo.pColi = &damage.m_Coli;
            damage.HitInfo.rWeaponOwner = Owner->GetRef();
            damage.HitInfo.rWeapon = Weapon ? Weapon->GetRef() : 0;
            damage.m_eDamageType = explosive ? EXPLOSIVE : PROJECTILE;
            damage.m_fBaseDamage = 20.0f;
            damage.m_Coli.cp = ZVector3(9.0f, 8.0f, 7.0f);
            damage.m_Coli.ln = ZVector3(0.0f, 0.0f, -1.0f);
        }

        void InstallVest(uint64_t upgrades, bool inSuitcase = true)
        {
            auto& difficulty = Game->m_LevelLinking.m_sProfile.m_aDifficulties[0];
            difficulty.m_iNumAvailableItems = 1;
            difficulty.m_aAvailableItems[0] = {};
            auto& vest = difficulty.m_aAvailableItems[0];
            vest.m_eItemType = static_cast<int>(EHM3ItemType::eHM3ItemVestKevlar);
            vest.m_bInSuitcase = inSuitcase;
            vest.m_lUpgradeMask = upgrades;
        }

        void InstallOSD()
        {
            OSD = MakeGeom<ZOSD>("recovery_osd");
            OSD->m_fCurrentHitpointsFactor = 0.25f;
            OSD->m_fHealthBarScaleX = OSD->m_fHealthBarScaleY = 1.0f;
            OSD->m_HealthSprite.uv[1] = 100.0f;
        }

        void PrepareAbort()
        {
            InstallOSD();
            Gui = MakeGeom<ZGui>("recovery_gui");
            Game->m_Gui = Gui;
            Gui->m_bDisabled = true;
            auto* pickup = ZUniMemory::New<ZActionMenu>();
            pickup->InitBaseConRout(&ZActionMenu::ZActionMenu_Producer.m_Data);
            auto* action = ZUniMemory::New<ZActionMenu>();
            action->InitBaseConRout(&ZActionMenu::ZActionMenu_Producer.m_Data);
            auto* drop = ZUniMemory::New<ZDropDisplay>();
            drop->InitBaseConRout(&ZDropDisplay::ZDropDisplay_Producer.m_Data);
            Events.push_back(pickup);
            Events.push_back(action);
            Events.push_back(drop);
            OSD->m_pPickupMenu = pickup;
            OSD->m_pActionMenu = action;
            OSD->m_pDropDisplay = drop;
            EventCamera = MakeGeom<ZHM3CameraEventCameraClass>("recovery_event_camera");
            Game->m_pEventCamera = EventCamera;
            EventCamera->m_lHiddenCounter = -1;
            EventCamera->m_bHidden = true;
            EventCamera->m_bEventCameraActive = false;
            EventCamera->m_pOverlayCamera = nullptr;
            Hero->m_bDeathSequenceActive = true;
            Hero->m_bDiePostfilterEnabled = true;
            Hero->m_fHitpoints = 0.0f;
            SysInterface().Set_TimeMultiplier(0.2f);
            SysInterface().Lock_TimeMultiplier();
            SysInterface().FrameTime.secs = 7000;
        }

        void InstallFilter(bool camera, bool filter)
        {
            View = ZUniMemory::New<ZRenderViewBase>(Window, Draw, 0u, 0u);
            Draw->View = View;
            View->m_Cameras.m_lNrEntries = 1;
            View->m_Cameras.m_Array[0] = camera ? MakeGeom<ZCAMERA>("recovery_camera") : nullptr;
            if (filter)
            {
                Filter = ZUniMemory::New<RecoveryFilter>();
                Filter->m_bFirstPersonOnlyInBuffer1 = true;
                View->m_pPostFilter = Filter;
            }
        }

        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        RecoverySavedValue<ZGeomBuffer*> Buffer{ZGeomBuffer::m_Instance};
        RecoverySavedValue<ZEventBuffer*> EventBuffer{ZEventBuffer::m_Instance};
        RecoverySavedValue<ZGeomEventListBuffers*> EventLists{ZGeomEventList::m_pGeomEventListBuffers};
        RecoverySavedValue<uint32_t> DeleteType{ZGeomBuffer::m_lDeleteGeomType};
        RecoverySavedValue<const char*> GeomName{g_pGeomName};
        RecoverySavedValue<ZBaseGeom*> BaseGeom{g_pBaseGeom};
        RecoverySavedValue<ZGameData*> GameData{g_pGameData};
        RecoverySavedValue<SysInput::ZInterface*> SavedInput{SysInput::instance};
        RecoverySavedValue<ZActionManager*> SavedActions{Action::instance};
        RecoverySavedValue<BS_Runtime::ZMaterialDescriptionDB*> MaterialInstance{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        // Restore after TearDown has destroyed every actor, since the native destructor clears the cache.
        RecoverySavedValue<bool> ActorStaticAnimations{ZHM3Actor::bInitializedStaticAnimsZHM3Actor};
        RecoverySavedValue<float> ActorSpeechTime{ZHM3Actor::m_TimeOfLastAnyActorSpeech};
        stlp::vector<SavedResolver> Resolvers;
        stlp::vector<ZGEOM*> Geoms;
        stlp::vector<ZGEOM*> DirectGeoms;
        RecoverySavedValue<float> DefaultDamage{ZLNKWHANDS::m_fDmgMultDefault};
        RecoverySavedValue<float> TorsoDamage{ZLNKWHANDS::m_fDmgMultTorso};
        RecoverySavedValue<float> HeadDamage{ZLNKWHANDS::m_fDmgMultHead};
        RecoverySavedValue<float> FaceDamage{ZLNKWHANDS::m_fDmgMultFace};
        RecoverySavedValue<ZAnimVariationHandle> HitHandles[11]{
            RecoverySavedValue<ZAnimVariationHandle>(ZHitman3::m_HitAnimHandles[0]),
            RecoverySavedValue<ZAnimVariationHandle>(ZHitman3::m_HitAnimHandles[1]),
            RecoverySavedValue<ZAnimVariationHandle>(ZHitman3::m_HitAnimHandles[2]),
            RecoverySavedValue<ZAnimVariationHandle>(ZHitman3::m_HitAnimHandles[3]),
            RecoverySavedValue<ZAnimVariationHandle>(ZHitman3::m_HitAnimHandles[4]),
            RecoverySavedValue<ZAnimVariationHandle>(ZHitman3::m_HitAnimHandles[5]),
            RecoverySavedValue<ZAnimVariationHandle>(ZHitman3::m_HitAnimHandles[6]),
            RecoverySavedValue<ZAnimVariationHandle>(ZHitman3::m_HitAnimHandles[7]),
            RecoverySavedValue<ZAnimVariationHandle>(ZHitman3::m_HitAnimHandles[8]),
            RecoverySavedValue<ZAnimVariationHandle>(ZHitman3::m_HitAnimHandles[9]),
            RecoverySavedValue<ZAnimVariationHandle>(ZHitman3::m_HitAnimHandles[10])};
        stlp::vector<ZEventBase*> Events;
        RecoveryMaterials MaterialData;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        RecoveryInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        ZHM3GameData* Game = nullptr;
        RecoveryHitman* Hero = nullptr;
        ZSTDOBJ* Owner = nullptr;
        DamageWeapon* Weapon = nullptr;
        DamageTemplate* Template = nullptr;
        RecoveryDraw* Draw = nullptr;
        RecoveryWindow* Window = nullptr;
        ZRender* PreviousWindow = nullptr;
        ZRenderViewBase* View = nullptr;
        RecoveryFilter* Filter = nullptr;
        RecoverySound* Sound = nullptr;
        ZOSD* OSD = nullptr;
        ZGui* Gui = nullptr;
        ZHM3CameraEventCameraClass* EventCamera = nullptr;
    };

    TEST_F(RH4DamageRecovery, DamageSelectsEveryNativeBodyPartAndFrontBackHandle)
    {
        PrepareDamage();
        Hero->m_bDeathSequenceActive = true;
        const int front[] = {101, 101, 100, 102, 102, 103, 107, 102, 105, 109};
        const int back[] = {102, 102, 102, 102, 102, 104, 108, 102, 106, 110};
        const ZVector3 position(1.0f, 2.0f, 3.0f), normal(0.0f, 0.0f, -1.0f);
        for (uint8_t part = 0; part < 10; ++part)
        {
            for (bool facing : {false, true})
            {
                Hero->Collision = {part, facing};
                EXPECT_EQ(Hero->TakeDamage(5.0f, &position, &normal, 0, false), 1u);
                EXPECT_EQ(Hero->SelectedHandle, facing ? front[part] : back[part]);
            }
        }
        EXPECT_EQ(Hero->CollisionCalls, 20);
        EXPECT_FLOAT_EQ(Hero->CollisionPosition.x, 1.0f);
        EXPECT_FLOAT_EQ(Hero->CollisionNormal.z, -1.0f);
    }

    TEST_F(RH4DamageRecovery, ExplicitBodyPartForcesFrontAndSkipsCollisionQuery)
    {
        PrepareDamage();
        Hero->m_bDeathSequenceActive = true;
        Hero->Collision = {9, false};
        EXPECT_EQ(Hero->TakeDamage(5.0f, nullptr, nullptr, 2, false), 1u);
        EXPECT_EQ(Hero->SelectedHandle, 100);
        EXPECT_EQ(Hero->CollisionCalls, 0);
        Hero->TakeDamage(5.0f, nullptr, nullptr, 0x105u, true);
        EXPECT_EQ(Hero->SelectedHandle, 103);
        EXPECT_EQ(Hero->CollisionCalls, 0);
    }

    TEST_F(RH4DamageRecovery, LegHitsChooseTorsoFrontOnlyForNativePostureAndStatusMasks)
    {
        PrepareDamage();
        Hero->m_bDeathSequenceActive = true;
        const ZVector3 position{}, normal{};
        for (uint8_t part : {uint8_t{6}, uint8_t{9}})
        {
            Hero->Collision = {part, false};
            for (uint32_t posture : {0x800u, 0x80000u, 0x100000u})
            {
                Hero->m_CurrentStatus = 0;
                Hero->m_CurrentStatusExtended = posture;
                Hero->TakeDamage(5.0f, &position, &normal, 0, false);
                EXPECT_EQ(Hero->SelectedHandle, 101);
                for (uint32_t blocked : {1u, 2u, 4u, 8u, 0x10u, 0x2000u, 0x4000u, 0x8000u, 0x10000u})
                {
                    Hero->m_CurrentStatus = blocked;
                    Hero->TakeDamage(5.0f, &position, &normal, 0, false);
                    EXPECT_EQ(Hero->SelectedHandle, part == 6 ? 108 : 110);
                }
            }
        }
    }

    TEST_F(RH4DamageRecovery, DamageMapsHeadAndFaceToTorsoAfterAnimationSelection)
    {
        PrepareDamage();
        ZLNKWHANDS::m_fDmgMultTorso = 2.0f;
        ZLNKWHANDS::m_fDmgMultHead = 8.0f;
        ZLNKWHANDS::m_fDmgMultFace = 6.0f;
        for (uint16_t part : {uint16_t{2}, uint16_t{3}})
        {
            Hero->m_bAllowHeadShotsAgainstHitman = false;
            Hero->m_fHitpoints = 1000.0f;
            Hero->TakeDamage(5.0f, nullptr, nullptr, part, false);
            EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 990.0f);
            EXPECT_EQ(Hero->SelectedHandle, part == 2 ? 100 : 102);
            Hero->m_bAllowHeadShotsAgainstHitman = true;
            Hero->m_fHitpoints = 1000.0f;
            Hero->TakeDamage(5.0f, nullptr, nullptr, part, true);
            EXPECT_FLOAT_EQ(Hero->m_fHitpoints, part == 2 ? 960.0f : 970.0f);
        }
    }

    TEST_F(RH4DamageRecovery, DamageClosesMapBeforeSneakAndDragSideEffects)
    {
        PrepareDamage();
        InstallOSD();
        auto* windows = MakeDirectGeom<DamageWindows>("damage_windows");
        windows->Hero = Hero;
        EngineData().GetSceneCom()->SetVal("rWindows", windows->GetRef(), CCOM_TYPE_REF);
        Gui->m_MenuOpenFlags = 8;
        Hero->m_bDeathSequenceActive = true;
        Hero->m_Actions.m_bSneaking = true;
        Hero->m_CurrentStatus = 0xC00u;
        EXPECT_EQ(Hero->TakeDamage(5.0f, nullptr, nullptr, 1, false), 1u);
        EXPECT_EQ(windows->Pops, 1);
        EXPECT_FALSE(Hero->m_Actions.m_bSneaking);
        EXPECT_EQ(Hero->m_CurrentStatus & 0x400u, 0u);
        EXPECT_EQ(Hero->DragCalls, 1);
    }

    TEST_F(RH4DamageRecovery, DamageDoesNotClearSneakStatusWhenSneakActionIsInactive)
    {
        PrepareDamage();
        Hero->m_bDeathSequenceActive = true;
        Hero->m_Actions.m_bSneaking = false;
        Hero->m_CurrentStatus = 0x400u;
        Hero->TakeDamage(5.0f, nullptr, nullptr, 1, false);
        EXPECT_EQ(Hero->m_CurrentStatus & 0x400u, 0x400u);
        EXPECT_EQ(Hero->DragCalls, 0);
    }

    TEST_F(RH4DamageRecovery, ActorCombatStrengthClampsHealthRatherThanWeaponAndQueriesWeaponFirst)
    {
        auto* actor = MakeDamageActor();
        actor->ProbeCombatStrength = true;
        actor->CombatWeaponStrength = 30;
        actor->InitializeHitpoints(100);
        struct Case { float Hitpoints; float Strength; };
        for (const auto test : {Case{-1300, 0}, Case{-1, 0}, Case{0, 0},
             Case{50, 15}, Case{100, 30}, Case{200, 60}})
        {
            actor->SetHitpoints(test.Hitpoints);
            actor->CombatCalls.clear();
            EXPECT_FLOAT_EQ(actor->GetCombatStrength(), test.Strength);
            ASSERT_EQ(actor->CombatCalls.size(), 2u);
            EXPECT_EQ(actor->CombatCalls[0], 1);
            EXPECT_EQ(actor->CombatCalls[1], 2);
            EXPECT_FLOAT_EQ(actor->GetHitpoints(), test.Hitpoints);
        }
        actor->SetHitpoints(50);
        actor->CombatWeaponStrength = -30;
        EXPECT_FLOAT_EQ(actor->GetCombatStrength(), -15);
        actor->CombatWeaponStrength = 30;
        actor->SetHitpoints(std::numeric_limits<float>::quiet_NaN());
        EXPECT_TRUE(std::isnan(actor->GetCombatStrength()));
        actor->InitializeHitpoints(std::numeric_limits<float>::quiet_NaN());
        EXPECT_TRUE(std::isnan(actor->GetHealth()));
        EXPECT_TRUE(std::isnan(actor->GetCombatStrength()));
    }

    TEST_F(RH4DamageRecovery, FightBalanceAcceptsLiveM13ActorWhoseHitpointsDroppedBelowZero)
    {
        struct ScopedFight
        {
            ScopedFight() : Controller(ZUniMemory::New<ZFightController>())
            {
                Controller->InitBaseConRout(&ZFightController::ZFightController_Producer.m_Data);
            }
            ~ScopedFight() { ZUniMemory::Delete(Controller); }
            ZFightController* Controller;
        } fight;
        auto* first = MakeDamageActor();
        auto* overkilled = MakeDamageActor();
        auto* third = MakeDamageActor();
        auto* target = MakeDamageActor();
        struct Case { ActorDamageReceiver* Actor; float StartingHP; float HP; float WeaponStrength; };
        const Case cases[]{{first, 20, 20, 8.333333f}, {overkilled, 20, -980, 8.333333f},
            {third, 80, 80, 10}, {target, 100, 100, 10}};
        for (const auto test : cases)
        {
            test.Actor->InitializeHitpoints(test.StartingHP);
            test.Actor->SetHitpoints(test.HP);
            test.Actor->m_ActorState = ZActor::ACTORSTATE_AWAKE;
            test.Actor->ProbeCombatStrength = true;
            test.Actor->CombatWeaponStrength = test.WeaponStrength;
        }
        for (auto* actor : {first, overkilled, third})
            fight.Controller->AddActor(actor->GetRef(), 1, ZFightController::ENGAGED, target->GetRef());
        fight.Controller->m_eCurrentAttackStyle = eAttackStyle_NORMAL;
        SysInterface().FrameTime.secs = 0; // Keep the assistance timer out of this regression.
        EXPECT_FLOAT_EQ(overkilled->GetCombatStrength(), 0);
        EXPECT_FLOAT_EQ(fight.Controller->GetAttackerStrength(target->GetRef()), 18.333333f);
        EXPECT_FLOAT_EQ(fight.Controller->GetTotalStrength(target->GetRef()), 18.333333f);
        eAttackStyle result = eAttackStyle_RETREAT;
        ASSERT_NO_THROW(result = fight.Controller->BalanceCombatStrength(first->GetRef(), 1, target->GetRef()));
        EXPECT_EQ(result, eAttackStyle_NORMAL);
        EXPECT_FLOAT_EQ(overkilled->GetHitpoints(), -980);
        EXPECT_EQ(overkilled->m_ActorState, ZActor::ACTORSTATE_AWAKE);
    }

    TEST_F(RH4DamageRecovery, ActorScriptDeathFlagUsesFrameUpdateStorageNotDoorFlags)
    {
        // PC 0x6A5010 writes +0x9D8; 0x63E1C0 consumes bit 2 there.
        auto* actor = MakeDamageActor();
        const uint32_t doorDirection = 0x12345679u;
        actor->m_DoorDirectionFlags = doorDirection;
        actor->m_LoadSaveMask = 0xA501u;
        actor->m_HitmanInfo.m_bPreFrameUpdateDie = true;
        EXPECT_EQ(actor->m_LoadSaveMask, 0xA505u);
        EXPECT_EQ(actor->m_DoorDirectionFlags, doorDirection);

        actor->m_LoadSaveMask &= ~4u;
        EXPECT_FALSE(actor->m_HitmanInfo.m_bPreFrameUpdateDie);
        EXPECT_EQ(actor->m_LoadSaveMask, 0xA501u);
        EXPECT_EQ(actor->m_DoorDirectionFlags, doorDirection);
    }

    TEST_F(RH4DamageRecovery, ActorHitpointsInitSetAndTakeMatchPC)
    {
        // PC 0x6322E0/0x632300/0x633680: the virtuals used by the SI wrappers.
        auto* actor = MakeDamageActor();
        const auto state = actor->m_ActorState;
        actor->InitializeHitpoints(100.0f);
        EXPECT_FLOAT_EQ(actor->m_fStartingHitpoints, 100.0f);
        EXPECT_FLOAT_EQ(actor->GetHitpoints(), 100.0f);
        actor->SetHitpoints(12.5f);
        EXPECT_FLOAT_EQ(actor->m_fStartingHitpoints, 100.0f);
        EXPECT_FLOAT_EQ(actor->GetHealth(), 0.125f);
        EXPECT_FLOAT_EQ(actor->TakeDamage(20.0f), -7.5f);
        EXPECT_FLOAT_EQ(actor->GetHitpoints(), -7.5f);
        // Native TakeDamage only subtracts: no clamp or direct death transition.
        EXPECT_EQ(actor->m_ActorState, state);
        EXPECT_FLOAT_EQ(actor->TakeDamage(-10.0f), 2.5f);
        EXPECT_FLOAT_EQ(actor->m_fStartingHitpoints, 100.0f);
    }

    TEST_F(RH4DamageRecovery, ActorConstructorAppliesPCInitializeDefaults)
    {
        // PC 0x63C2F0 calls 0x638720; these are constructor defaults, not ClassInit defaults.
        ZHM3Actor::m_TimeOfLastAnyActorSpeech = 42.0f;
        ZHM3Actor::bInitializedStaticAnimsZHM3Actor = true;
        auto* actor = MakeDirectGeom<ActorDamageReceiver>("actor_pc_defaults");
        actor->ZIKLNKOBJ::CreateActionDispatcher();

        EXPECT_EQ(actor->m_Flags.m_LoadSaveMask, 0xC0E200E0u);
        EXPECT_EQ(actor->m_ExtraFlags.loadSaveMask2 & ~0xFFu, 0x01000800u);
        EXPECT_TRUE(actor->m_ExtraFlags.m_bUpdateElevatorState);
        EXPECT_TRUE(actor->m_ExtraFlags.m_bWantBloodOnHit);
        EXPECT_TRUE(actor->m_bUBHoldAnimsEnabled);
        EXPECT_TRUE(actor->m_bOnScreenLastFrame);
        EXPECT_FALSE(actor->m_bBlinkingDisabled);
        EXPECT_FALSE(actor->m_bIsInWater);
        EXPECT_FALSE(actor->m_bIsInOutsideLocation);
        EXPECT_FLOAT_EQ(actor->m_BlinkCycle, 1.0f);
        EXPECT_FLOAT_EQ(actor->m_fBaseForce, 1.0f);
        EXPECT_FLOAT_EQ(actor->m_fLastHitForce, 1.0f);
        // The PC immediate 0xC479C000 is -999.0f, not a fixed-point time conversion.
        EXPECT_FLOAT_EQ(actor->m_fTimeSinceLastOneliner, -999.0f);
        EXPECT_FLOAT_EQ(ZHM3Actor::m_TimeOfLastAnyActorSpeech, -999.0f);
        EXPECT_TRUE(ZHM3Actor::bInitializedStaticAnimsZHM3Actor);
        EXPECT_EQ(actor->m_ActorSpeciesValue, static_cast<uint32_t>(eHuman));
        EXPECT_EQ(actor->m_pPutBodyOnTable.iIndex, -1);
        EXPECT_EQ(actor->m_sActorElevatorInfo.eAEState, AE_NONE);
        EXPECT_EQ(actor->m_sActorElevatorInfo.nCellIdx, -1);
        EXPECT_EQ(actor->m_sActorElevatorInfo.rElevator, 0u);
        EXPECT_FALSE(actor->m_sActorElevatorInfo.bMoving);
        EXPECT_EQ(actor->m_DoorOpenStateFlags & 3u, 2u);
        EXPECT_EQ(actor->m_pBreathEmitter, nullptr);
        EXPECT_EQ(actor->m_pMouthEmitters, nullptr);
        EXPECT_EQ(actor->m_pLastDamageFromWeapon, nullptr);
        EXPECT_FLOAT_EQ(actor->m_PushAnnoyance.value, 0.0f);
        EXPECT_FLOAT_EQ(actor->m_PushAnnoyance.m_fTim, 5.0f);
        EXPECT_FLOAT_EQ(actor->m_PushAnnoyance.m_fMax, 100.0f);
        const float needs[] = {actor->m_fHunger, actor->m_fThirst, actor->m_fToilet, actor->m_fInterest};
        for (float need : needs)
        {
            EXPECT_GE(need, 0.0f);
            EXPECT_LE(need, 100.0f);
        }
    }

    TEST_F(RH4DamageRecovery, ActorInitializeResetsRuntimeStateWithoutReinitializingBase)
    {
        auto* actor = MakeDamageActor();
        auto* boid = actor->m_pkBoid;
        actor->m_MoveSetBindings.m_PreferredSpeed = 237.5f;
        actor->m_Locomotion.m_MoveSetNr = 7;
        actor->m_fHungerTime = 12.5f;
        actor->m_LoadSaveMask = 0xFFFFu;
        actor->m_Flags.m_LoadSaveMask = 0xFFFFFFFFu;
        actor->m_ExtraFlags.loadSaveMask2 = 0xFFFFFFFFu;
        actor->m_ActorSpeciesValue = 0xFFFFFF02u;
        actor->m_iDragBone = 11;
        actor->m_iDragParticle = 7;
        actor->m_bBlinkingDisabled = true;
        actor->m_bUBHoldAnimsEnabled = false;
        actor->m_bOnScreenLastFrame = false;
        actor->m_bIsInWater = actor->m_bIsInOutsideLocation = true;
        actor->m_sActorElevatorInfo.eAEState = AE_MOVE_OUTSIDEELEVATOR;
        actor->m_sActorElevatorInfo.nCellIdx = 4;
        actor->m_sActorElevatorInfo.bMoving = true;
        actor->m_rContainingElevator = actor->m_rOldParent = 123u;
        actor->m_DoorMovementFlags = 0xFFFFFFFFu;
        actor->m_DoorOpenStateFlags = 0xFFFFFFFFu;
        actor->m_fLastHitForce = 99.0f;
        actor->m_tFriskBoxIntrusionStartTime.secs = 1234;

        actor->Initialize("actor_pc_reinitialize", actor->BaseGeom());

        EXPECT_EQ(actor->m_pkBoid, boid);
        EXPECT_FLOAT_EQ(actor->m_MoveSetBindings.m_PreferredSpeed, 237.5f);
        EXPECT_EQ(actor->m_Locomotion.m_MoveSetNr, 7);
        EXPECT_FLOAT_EQ(actor->m_fHungerTime, 12.5f);
        EXPECT_EQ(actor->m_LoadSaveMask, 0xE084u);
        EXPECT_EQ(actor->m_Flags.m_LoadSaveMask, (0xFFFFFFFFu & 0x3800401Cu) | 0xC0E200E0u);
        EXPECT_EQ(actor->m_ActorSpeciesValue, static_cast<uint32_t>(eHuman));
        EXPECT_EQ(actor->m_iDragBone, 11);
        EXPECT_EQ(actor->m_iDragParticle, 0);
        EXPECT_FALSE(actor->m_bBlinkingDisabled);
        EXPECT_TRUE(actor->m_bUBHoldAnimsEnabled);
        EXPECT_TRUE(actor->m_bOnScreenLastFrame);
        EXPECT_TRUE(actor->m_ExtraFlags.m_bUpdateElevatorState);
        EXPECT_TRUE(actor->m_ExtraFlags.m_bWantBloodOnHit);
        EXPECT_FALSE(actor->m_ExtraFlags.m_bRigidBodyInUse);
        EXPECT_FALSE(actor->m_ExtraFlags.m_bDisableRagdollForShots);
        EXPECT_FALSE(actor->m_ExtraFlags.m_bIsHoldingShootableItemL);
        EXPECT_FALSE(actor->m_ExtraFlags.m_bIsHoldingShootableItemR);
        EXPECT_FALSE(actor->m_bIsInWater);
        EXPECT_FALSE(actor->m_bIsInOutsideLocation);
        EXPECT_EQ(actor->m_sActorElevatorInfo.eAEState, AE_NONE);
        EXPECT_EQ(actor->m_sActorElevatorInfo.nCellIdx, -1);
        EXPECT_FALSE(actor->m_sActorElevatorInfo.bMoving);
        EXPECT_EQ(actor->m_rContainingElevator, 0u);
        EXPECT_EQ(actor->m_rOldParent, 0u);
        EXPECT_EQ(actor->m_DoorMovementFlags, 0xFFFFFFFEu);
        EXPECT_EQ(actor->m_DoorOpenStateFlags, 0xFFFFFFFEu);
        EXPECT_EQ(actor->m_tFriskBoxIntrusionStartTime.secs, 0);
        EXPECT_FLOAT_EQ(actor->m_vLastHitPos.x, 0.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitPos.y, 0.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitPos.z, 0.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitDir.x, 0.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitDir.y, 0.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitDir.z, 0.0f);
        EXPECT_FLOAT_EQ(actor->m_fLastHitForce, 1.0f);
    }

    TEST_F(RH4DamageRecovery, ActorDestructorResetsStaticAnimationCache)
    {
        auto* actor = MakeDamageActor();
        auto* base = actor->BaseGeom();
        ZHM3Actor::bInitializedStaticAnimsZHM3Actor = true;
        DirectGeoms.pop_back();
        base->m_lControl |= 0x80000000u;
        ZUniMemory::Delete(actor);
        base->m_pExtraGeom = nullptr;
        base->~ZBaseGeom();

        // PC 0x6322A0 invalidates this cache even without ClassInit/animation lookup.
        EXPECT_FALSE(ZHM3Actor::bInitializedStaticAnimsZHM3Actor);
    }

    TEST_F(RH4DamageRecovery, ActorWaterBoxMessagesUseNativeNamesAndForwardToBase)
    {
        auto* actor = MakeDamageActor();
        actor->m_bIsInOutsideLocation = true;
        const auto enter = EngineData().RegisterZMsg("WaterBoxEnter", 0, __FILE__, __LINE__);
        const auto leave = EngineData().RegisterZMsg("WaterBoxLeave", 0, __FILE__, __LINE__);
        ASSERT_NE(enter, leave);
        RecoverySavedValue<uint32_t> cameraMessage(ZActor::m_msgEnterCamera.m_MessageID);

        // PC resolver constructors 0x746270/0x746290; both actor branches then call 0x502700.
        ZActor::m_msgEnterCamera.m_MessageID = enter;
        EXPECT_EQ(actor->ClassCommand(enter, nullptr), 0);
        EXPECT_TRUE(actor->m_bIsInWater);
        EXPECT_EQ(actor->CameraEnterCalls, 1);
        EXPECT_EQ(actor->ClassCommand(enter, nullptr), 0);
        EXPECT_TRUE(actor->m_bIsInWater);
        EXPECT_EQ(actor->CameraEnterCalls, 2);
        ZActor::m_msgEnterCamera.m_MessageID = leave;
        EXPECT_EQ(actor->ClassCommand(leave, nullptr), 0);
        EXPECT_FALSE(actor->m_bIsInWater);
        EXPECT_EQ(actor->CameraEnterCalls, 3);
        EXPECT_EQ(actor->ClassCommand(leave, nullptr), 0);
        EXPECT_FALSE(actor->m_bIsInWater);
        EXPECT_EQ(actor->CameraEnterCalls, 4);

        actor->ClassCommand(EngineData().RegisterZMsg("WaterEnter", 0, __FILE__, __LINE__), nullptr);
        EXPECT_FALSE(actor->m_bIsInWater);
        actor->m_bIsInWater = true;
        actor->ClassCommand(EngineData().RegisterZMsg("WaterExit", 0, __FILE__, __LINE__), nullptr);
        EXPECT_TRUE(actor->m_bIsInWater);
        EXPECT_TRUE(actor->m_bIsInOutsideLocation);
        EXPECT_EQ(actor->CameraEnterCalls, 4);
        EXPECT_EQ(actor->RagdollCalls, 0);
        EXPECT_EQ(actor->Commands, 0);
    }

    TEST_F(RH4DamageRecovery, ActorHitObjectSkipsActorPenetrationAliasButStillCallsBase)
    {
        auto* actor = MakeDamageActor();
        const auto hitObject = EngineData().RegisterZMsg("HitObject", 0, __FILE__, __LINE__);
        RecoverySavedValue<uint32_t> cameraMessage(ZActor::m_msgEnterCamera.m_MessageID);
        RecoverySavedValue<uint32_t> penetrationMessage(ZActor::m_msgCanPenetrate.m_MessageID);
        ZActor::m_msgEnterCamera.m_MessageID = hitObject;
        ZActor::m_msgCanPenetrate.m_MessageID = hitObject;
        SDoorPenetrationRequest request{};
        request.bCanPenetrate = true;
        request.iPenetrationCount = 7;

        // PC 0x63F1C6 skips later actor branches, but not ZActor::ClassCommand.
        EXPECT_EQ(actor->ClassCommand(hitObject, &request), 0);
        EXPECT_EQ(actor->CameraEnterCalls, 1);
        EXPECT_EQ(actor->m_LoadSaveMask & 0x800u, 0u);
        EXPECT_TRUE(request.bCanPenetrate);
        EXPECT_EQ(request.iPenetrationCount, 7);
        EXPECT_FLOAT_EQ(actor->m_vLastHitPos.x, -1.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitDir.z, -2.0f);
        EXPECT_FLOAT_EQ(actor->m_fLastHitForce, -3.0f);
        EXPECT_EQ(actor->RagdollCalls, 0);
        EXPECT_EQ(actor->Commands, 0);
    }

    TEST_F(RH4DamageRecovery, ActorProjectileHitDispatchesNative24ByteHitInfo)
    {
        PrepareDamage();
        auto* actor = MakeDamageActor();
        auto* impact = MakeDirectGeom<ActorImpactTemplate>("actor_impact");
        COLI collision{};
        collision.cp = ZVector3(9.0f, 8.0f, 7.0f);
        collision.ln = ZVector3(0.0f, 0.0f, -1.0f);
        SHitInfo hit{};
        hit.pColi = &collision;
        hit.rShot = Owner->GetRef();
        hit.rWeaponOwner = Owner->GetRef();
        hit.rWeaponTemplate = impact->GetRef();
        hit.fRange = 123.0f;

        actor->ClassCommand(EngineData().RegisterZMsg("ProjectileHit", 0, __FILE__, __LINE__), &hit);

        EXPECT_EQ(impact->ImpactCalls, 1);
        EXPECT_FLOAT_EQ(impact->Distance, 123.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitPos.x, 9.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitPos.y, 8.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitPos.z, 7.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitDir.z, -1.0f);
        EXPECT_FLOAT_EQ(actor->m_fLastHitForce, 17.0f);
        EXPECT_EQ(actor->RagdollCalls, 1);
        EXPECT_EQ(actor->Commands, 0);
    }

    TEST_F(RH4DamageRecovery, ActorProjectileHitWithZeroShotDispatchesDamagePacket)
    {
        PrepareDamage();
        auto* actor = MakeDamageActor();
        actor->m_fStartingHitpoints = 10.0f;
        ZHM3Damage damage{};
        InitDamage(damage, true);
        ASSERT_EQ(damage.HitInfo.rShot, 0u);

        actor->ClassCommand(EngineData().RegisterZMsg("ProjectileHit", 0, __FILE__, __LINE__), &damage);

        EXPECT_FLOAT_EQ(actor->m_vLastHitPos.x, 9.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitDir.z, -1.0f);
        EXPECT_FLOAT_EQ(actor->m_fLastHitForce, 1.0f);
        EXPECT_EQ(actor->RagdollCalls, 1);
        EXPECT_EQ(actor->Commands, 1);
        EXPECT_EQ(actor->LastCommand, static_cast<ZMSGID>(2350));
    }

    TEST_F(RH4DamageRecovery, ActorCanPenetrateUses20ByteRequestWithoutDispatchingDamage)
    {
        auto* actor = MakeDamageActor();
        SDoorPenetrationRequest request{};
        request.bCanPenetrate = true;
        request.iPenetrationCount = 2;
        actor->ClassCommand(EngineData().RegisterZMsg("CanPenetrate", 0, __FILE__, __LINE__), &request);
        EXPECT_TRUE(request.bCanPenetrate);
        EXPECT_EQ(request.iPenetrationCount, 2);
        EXPECT_EQ(actor->m_LoadSaveMask & 0x800u, 0x800u);
        request.bCanPenetrate = false;
        actor->ClassCommand(EngineData().RegisterZMsg("CanPenetrate", 0, __FILE__, __LINE__), &request);
        EXPECT_EQ(actor->m_LoadSaveMask & 0x800u, 0u);
        EXPECT_FLOAT_EQ(actor->m_vLastHitPos.x, -1.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitDir.z, -2.0f);
        EXPECT_FLOAT_EQ(actor->m_fLastHitForce, -3.0f);
        EXPECT_EQ(actor->RagdollCalls, 0);
        EXPECT_EQ(actor->Commands, 0);
    }

    TEST_F(RH4DamageRecovery, ActorHitObjectDoesNotInterpretPayloadAsHitInfoOrDamage)
    {
        auto* actor = MakeDamageActor();
        uint32_t payload = 0xDEADBEEFu;
        actor->ClassCommand(EngineData().RegisterZMsg("HitObject", 0, __FILE__, __LINE__), &payload);
        EXPECT_EQ(payload, 0xDEADBEEFu);
        EXPECT_FLOAT_EQ(actor->m_vLastHitPos.x, -1.0f);
        EXPECT_FLOAT_EQ(actor->m_vLastHitDir.z, -2.0f);
        EXPECT_FLOAT_EQ(actor->m_fLastHitForce, -3.0f);
        EXPECT_EQ(actor->RagdollCalls, 0);
        EXPECT_EQ(actor->Commands, 0);
    }

    TEST_F(RH4DamageRecovery, ProjectileRejectsDeadMissingOwnerSelfAndUnexpiredGrace)
    {
        PrepareDamage();
        InstallDamageWeapon();
        ZHM3Damage damage{};
        InitDamage(damage, false);
        Hero->m_Actions.m_bSneaking = true;
        Hero->m_CurrentStatus = 0x40000u;
        Hero->OnProjectileHit(&damage);
        Hero->m_CurrentStatus = 0;
        damage.HitInfo.rWeaponOwner = 0;
        Hero->OnProjectileHit(&damage);
        damage.HitInfo.rWeaponOwner = Hero->GetRef();
        Hero->OnProjectileHit(&damage);
        damage.HitInfo.rWeaponOwner = Owner->GetRef();
        SysInterface().FrameTime.secs = -1;
        Hero->OnProjectileHit(&damage);
        EXPECT_EQ(Weapon->TemplateCalls, 0);
        EXPECT_EQ(Hero->HitHandleCalls, 0);
        EXPECT_TRUE(Hero->m_Actions.m_bSneaking);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 1000.0f);
    }

    TEST_F(RH4DamageRecovery, ProjectileRejectsMissingWeaponAndMissingWeaponTemplate)
    {
        PrepareDamage();
        InstallDamageWeapon();
        ZHM3Damage damage{};
        InitDamage(damage, false);
        damage.HitInfo.rWeapon = 0;
        Hero->OnProjectileHit(&damage);
        damage.HitInfo.rWeapon = Weapon->GetRef();
        Weapon->Template = nullptr;
        Hero->OnProjectileHit(&damage);
        EXPECT_EQ(Weapon->TemplateCalls, 1);
        EXPECT_EQ(Hero->CollisionCalls, 0);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 1000.0f);
    }

    TEST_F(RH4DamageRecovery, ProjectileUsesRootDistanceAndVirtualTemplateCallsAtGraceEquality)
    {
        PrepareDamage();
        InstallDamageWeapon();
        ZHM3Damage damage{};
        InitDamage(damage, false);
        damage.HitInfo.fRange = 999.0f;
        damage.m_fBaseDamage = 500.0f;
        damage.m_BodyPart = 2;
        Hero->m_CurrentStatusExtended = 0x40000u;
        Hero->OnProjectileHit(&damage);
        EXPECT_EQ(Weapon->TemplateCalls, 1);
        EXPECT_EQ(Template->DamageCalls, 1);
        EXPECT_EQ(Template->Weapon, Weapon);
        EXPECT_FLOAT_EQ(Template->Distance, 5.0f);
        ASSERT_EQ(Template->Order.size(), 2u);
        EXPECT_EQ(Template->Order[0], 1);
        EXPECT_EQ(Template->Order[1], 2);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 990.0f);
        EXPECT_EQ(Hero->CollisionCalls, 1);
        EXPECT_FLOAT_EQ(Hero->CollisionPosition.x, 9.0f);
        EXPECT_FLOAT_EQ(Hero->CollisionPosition.y, 8.0f);
        EXPECT_FLOAT_EQ(Hero->CollisionNormal.z, -1.0f);
    }

    TEST_F(RH4DamageRecovery, ExplosiveDamageDoesNotRequireOrResolveAWeapon)
    {
        PrepareDamage();
        ZHM3Damage damage{};
        InitDamage(damage, true);
        Hero->OnProjectileHit(&damage);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 980.0f);
        EXPECT_EQ(Hero->HitHandleCalls, 1);
    }

    TEST_F(RH4DamageRecovery, VestMitigationUsesSuitAndBothNativeUpgradeBits)
    {
        PrepareDamage();
        auto* suit = MakeGeom<ZHM3HmAs>("damage_suit");
        ZHM3Damage damage{};
        InitDamage(damage, true);
        Hero->m_pHMAsHM = suit;
        for (bool disguised : {false, true})
        {
            Hero->m_pCurrentSuit = disguised ? nullptr : suit;
            for (uint64_t upgrades : {uint64_t{0}, uint64_t{0x80}, uint64_t{0x400}, uint64_t{0x480}})
            {
                InstallVest(upgrades);
                Hero->m_fHitpoints = 1000.0f;
                Hero->OnProjectileHit(&damage);
                const float expected = (upgrades & 0x400u) || (!disguised && (upgrades & 0x80u))
                    ? 987.0f : disguised ? 980.0f : 983.0f;
                EXPECT_FLOAT_EQ(Hero->m_fHitpoints, expected);
            }
        }
    }

    TEST_F(RH4DamageRecovery, VestOutsideSuitcaseDoesNotMitigate)
    {
        PrepareDamage();
        InstallVest(0x400, false);
        ZHM3Damage damage{};
        InitDamage(damage, true);
        Hero->OnProjectileHit(&damage);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 980.0f);
    }

    TEST_F(RH4DamageRecovery, NonpositiveHealthDoesNotAbortOrTouchRecoveryState)
    {
        Hero->m_bDeathSequenceActive = true;
        Hero->GiveHealth(0.0f, true);
        Hero->GiveHealth(-5.0f, true);
        EXPECT_TRUE(Hero->m_bDeathSequenceActive);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 40.0f);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineTimer, 7.0f);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineHitpoints, 3.0f);
    }

    TEST_F(RH4DamageRecovery, HealthClampsAndAdrenalineTracksOnlyAppliedHealth)
    {
        Hero->GiveHealth(80.0f, true);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 100.0f);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineTimer, 120.0f);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineHitpoints, 63.0f);
        Hero->m_fAdrenalineTimer = 9.0f;
        Hero->GiveHealth(10.0f, true);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineTimer, 9.0f);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineHitpoints, 63.0f);
    }

    TEST_F(RH4DamageRecovery, OrdinaryRecoveryUpdatesTruncatedOSDPercentage)
    {
        InstallOSD();
        Hero->m_fHitpointsMax = 120.0f;
        Hero->GiveHealth(10.0f, false);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 50.0f);
        EXPECT_FLOAT_EQ(OSD->m_fCurrentHitpointsFactor, 0.41f);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineTimer, 7.0f);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineHitpoints, 3.0f);
    }

    TEST_F(RH4DamageRecovery, UnorderedHealthReachesNativeAssertion)
    {
        EXPECT_THROW(Hero->GiveHealth(std::numeric_limits<float>::quiet_NaN(), false), std::runtime_error);
    }

    TEST_F(RH4DamageRecovery, AtOrAboveMaximumDoesNotRefreshOSDOrAdrenaline)
    {
        InstallOSD();
        for (float health : {100.0f, 110.0f})
        {
            Hero->m_fHitpoints = health;
            Hero->GiveHealth(5.0f, true);
            EXPECT_FLOAT_EQ(Hero->m_fHitpoints, health);
            EXPECT_FLOAT_EQ(OSD->m_fCurrentHitpointsFactor, 0.25f);
            EXPECT_FLOAT_EQ(Hero->m_fAdrenalineTimer, 7.0f);
        }
    }

    TEST_F(RH4DamageRecovery, InactiveAbortAndUpdateHaveNoSideEffects)
    {
        Hero->AbortDeathSequence();
        Hero->UpdateDeathSequence();
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 40.0f);
        EXPECT_EQ(Hero->DeathCalls, 0);
        EXPECT_EQ(Input->Calls, 0);
        EXPECT_EQ(Draw->Removals, 0);
    }

    TEST_F(RH4DamageRecovery, AbortRestoresHealthClockGUIEventCameraAndBothMagazines)
    {
        PrepareAbort();
        Hero->Right = MakeGeom<ZItemWeapon>("recovery_right");
        Hero->Left = MakeGeom<ZItemWeapon>("recovery_left");
        Hero->Right->SetUseBulletsFromMagazine(false);
        Hero->Left->SetUseBulletsFromMagazine(false);
        Hero->AbortDeathSequence();
        EXPECT_FALSE(Hero->m_bDeathSequenceActive);
        EXPECT_FALSE(Hero->m_bDiePostfilterEnabled);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 1.0f);
        EXPECT_EQ(Hero->m_ttDamageGraceTime.secs, 9048);
        EXPECT_FLOAT_EQ(SysInterface().Get_TimeMultiplier(), 1.0f);
        EXPECT_TRUE(Hero->Right->m_useBulletsFromMagazine);
        EXPECT_TRUE(Hero->Left->m_useBulletsFromMagazine);
        EXPECT_EQ(Hero->m_AudioEffect_Dying, 0u);
        EXPECT_FALSE(Gui->m_bDisabled);
        EXPECT_EQ(Input->Controller, 0);
        EXPECT_EQ(EventCamera->m_lHiddenCounter, 0);
        EXPECT_FALSE(EventCamera->m_bHidden);
        EXPECT_EQ(Draw->Removals, 0);
        Hero->AbortDeathSequence();
        EXPECT_EQ(Input->Calls, 1);
        EXPECT_EQ(EventCamera->m_lHiddenCounter, 0);
    }

    TEST_F(RH4DamageRecovery, RecoveryAbortsBeforeClampingAgainstRevivedOneHitpoint)
    {
        PrepareAbort();
        Hero->GiveHealth(150.0f, true);
        EXPECT_FALSE(Hero->m_bDeathSequenceActive);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 100.0f);
        EXPECT_FLOAT_EQ(Hero->m_fAdrenalineHitpoints, 102.0f);
        EXPECT_FLOAT_EQ(OSD->m_fCurrentHitpointsFactor, 1.0f);
        EXPECT_EQ(Hero->m_ttDamageGraceTime.secs, 9048);
    }

    TEST_F(RH4DamageRecovery, AbortClearsFilterAndInvalidatesGeomIncludingDecals)
    {
        PrepareAbort();
        InstallFilter(true, true);
        Hero->AbortDeathSequence();
        EXPECT_FALSE(Filter->m_bFirstPersonOnlyInBuffer1);
        EXPECT_EQ(Draw->Removals, 1);
        EXPECT_EQ(Draw->Removed, Hero->BaseGeom());
        EXPECT_TRUE(Draw->RemoveDecals);
    }

    TEST_F(RH4DamageRecovery, AbortWithoutFirstCameraDoesNotInvalidateGeom)
    {
        PrepareAbort();
        InstallFilter(false, true);
        Hero->AbortDeathSequence();
        EXPECT_TRUE(Filter->m_bFirstPersonOnlyInBuffer1);
        EXPECT_EQ(Draw->Removals, 0);
        EXPECT_FALSE(Hero->m_bDeathSequenceActive);
    }

    TEST_F(RH4DamageRecovery, AbortWithoutPostFilterDoesNotInvalidateGeom)
    {
        PrepareAbort();
        InstallFilter(true, false);
        Hero->AbortDeathSequence();
        EXPECT_EQ(Draw->Removals, 0);
        EXPECT_FALSE(Hero->m_bDeathSequenceActive);
    }

    TEST_F(RH4DamageRecovery, EmptyCameraListRetainsNativeAssertion)
    {
        PrepareAbort();
        InstallFilter(false, false);
        View->m_Cameras.m_lNrEntries = 0;
        EXPECT_THROW(Hero->AbortDeathSequence(), std::runtime_error);
        EXPECT_TRUE(Hero->m_bDeathSequenceActive);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 0.0f);
    }

    TEST_F(RH4DamageRecovery, AbortStopsPostFilterAnimationFrameUpdates)
    {
        PrepareAbort();
        auto* animation = ZUniMemory::New<ZPostFilterAnimEvent>();
        animation->InitBaseConRout(&ZPostFilterAnimEvent::ZPostFilterAnimEvent_Producer.m_Data);
        Events.push_back(animation);
        animation->m_rPostFilter = 0;
        animation->ActivateFrameUpdate(false);
        Hero->m_pPostFilterAnimDeathSequence = animation;
        EXPECT_NE(animation->m_lRoutCases & 0x10u, 0u);
        Hero->AbortDeathSequence();
        EXPECT_EQ(animation->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(Hero->m_pPostFilterAnimDeathSequence, animation);
    }

    TEST_F(RH4DamageRecovery, AbortStopsDyingSoundAndClearsItsHandle)
    {
        PrepareAbort();
        Sound = ZUniMemory::New<RecoverySound>();
        SysInterface().m_pSoundDll = Sound;
        Sound->Object.m_fTimeLeft = 4.0f;
        Sound->Object.m_fFadeInterval = 2.0f;
        Sound->Object.m_lSoundFlags |= 0x180000u;
        Hero->m_AudioEffect_Dying = RecoverySound::Reference;
        Hero->AbortDeathSequence();
        EXPECT_EQ(Sound->Lookups, 1);
        EXPECT_EQ(Hero->m_AudioEffect_Dying, 0u);
        EXPECT_FLOAT_EQ(Sound->Object.m_fTimeLeft, 0.0f);
        EXPECT_FLOAT_EQ(Sound->Object.m_fFadeInterval, 0.0f);
        EXPECT_EQ(Sound->Object.m_lSoundFlags & 0x180000u, 0u);
    }

    TEST_F(RH4DamageRecovery, AbortClearsUnresolvedDyingSoundHandle)
    {
        PrepareAbort();
        Sound = ZUniMemory::New<RecoverySound>();
        SysInterface().m_pSoundDll = Sound;
        Sound->Missing = true;
        Hero->m_AudioEffect_Dying = RecoverySound::Reference;
        Hero->AbortDeathSequence();
        EXPECT_EQ(Sound->Lookups, 1);
        EXPECT_EQ(Hero->m_AudioEffect_Dying, 0u);
    }

    TEST_F(RH4DamageRecovery, NestedTimeMultiplierLockStillPreventsClockChanges)
    {
        PrepareAbort();
        SysInterface().Lock_TimeMultiplier();
        Hero->AbortDeathSequence();
        EXPECT_FLOAT_EQ(SysInterface().Get_TimeMultiplier(), 0.2f);
        SysInterface().Unlock_TimeMultiplier();
        SysInterface().Set_TimeMultiplier(1.0f);
        EXPECT_FLOAT_EQ(SysInterface().Get_TimeMultiplier(), 1.0f);
    }

    TEST_F(RH4DamageRecovery, KillThresholdAbortsBeforeDeadStatusAndTiming)
    {
        PrepareAbort();
        Hero->m_iDeathSequenceNrKills = 2;
        Hero->m_CurrentStatus = 0x40000u;
        Hero->UpdateDeathSequence();
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 1.0f);
        EXPECT_FALSE(Hero->m_bDeathSequenceActive);
        EXPECT_EQ(Input->Calls, 1);
        EXPECT_EQ(Hero->DeathCalls, 0);
    }

    TEST_F(RH4DamageRecovery, DeadPlayerOnlyClearsActiveFlagWithoutRunningAbort)
    {
        Hero->m_bDeathSequenceActive = true;
        Hero->m_bDiePostfilterEnabled = true;
        Hero->m_CurrentStatus = 0x40000u;
        Hero->UpdateDeathSequence();
        EXPECT_FALSE(Hero->m_bDeathSequenceActive);
        EXPECT_TRUE(Hero->m_bDiePostfilterEnabled);
        EXPECT_FLOAT_EQ(Hero->m_fHitpoints, 40.0f);
        EXPECT_EQ(Input->Calls, 0);
        EXPECT_EQ(Hero->DeathCalls, 0);
    }

    TEST_F(RH4DamageRecovery, PostFilterAndDeathUseStrictTickBoundariesAndVirtualDeath)
    {
        Hero->m_bDeathSequenceActive = true;
        Hero->m_CurrentStatusExtended = 0x40000u;
        SysInterface().FrameTime.secs = 1536;
        Hero->UpdateDeathSequence();
        EXPECT_FALSE(Hero->m_bDiePostfilterEnabled);
        SysInterface().FrameTime.secs = 1537;
        Hero->UpdateDeathSequence();
        EXPECT_TRUE(Hero->m_bDiePostfilterEnabled);
        EXPECT_EQ(Hero->DeathCalls, 0);
        SysInterface().FrameTime.secs = 3072;
        Hero->UpdateDeathSequence();
        EXPECT_EQ(Hero->DeathCalls, 0);
        SysInterface().FrameTime.secs = 3073;
        Hero->UpdateDeathSequence();
        EXPECT_EQ(Hero->DeathCalls, 1);
        EXPECT_TRUE(Hero->AnimateDeath);
        EXPECT_FALSE(Hero->ForceRagdoll);
        EXPECT_TRUE(Hero->m_bDeathSequenceActive);
    }

    TEST_F(RH4DamageRecovery, UnorderedKillThresholdContinuesTimedSequence)
    {
        Hero->m_bDeathSequenceActive = true;
        Hero->m_fDeathSequenceNrKillsAbortSequence = std::numeric_limits<float>::quiet_NaN();
        SysInterface().FrameTime.secs = 3073;
        Hero->UpdateDeathSequence();
        EXPECT_EQ(Hero->DeathCalls, 1);
        EXPECT_TRUE(Hero->m_bDiePostfilterEnabled);
        EXPECT_EQ(Input->Calls, 0);
    }

    TEST_F(RH4DamageRecovery, DeadlineRetainsNativeFloatRoundingAtLargeTickCounts)
    {
        Hero->m_bDeathSequenceActive = true;
        Hero->m_bDiePostfilterEnabled = true;
        Hero->m_ttDeathSequenceStartTime.secs = 16777216;
        Hero->m_fDeathSequenceTimeToDie = 1.0f / 1024.0f;
        SysInterface().FrameTime.secs = 16777217;
        Hero->UpdateDeathSequence();
        // start + 1 rounds back to start when stored as float seconds.
        EXPECT_EQ(Hero->DeathCalls, 1);
    }

    TEST_F(RH4DamageRecovery, FractionalDurationTruncatesNegativeTicksBeforeAddingStart)
    {
        Hero->m_bDeathSequenceActive = true;
        Hero->m_bDiePostfilterEnabled = true;
        Hero->m_fDeathSequenceTimeToDie = 0.0015f;
        SysInterface().FrameTime.secs = 1025;
        Hero->UpdateDeathSequence();
        EXPECT_EQ(Hero->DeathCalls, 0);
        SysInterface().FrameTime.secs = 1026;
        Hero->UpdateDeathSequence();
        EXPECT_EQ(Hero->DeathCalls, 1);
    }
}
