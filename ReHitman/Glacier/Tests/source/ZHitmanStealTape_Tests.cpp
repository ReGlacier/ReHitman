#include <BloodMoney/Game/Actions/ZHitmanActionStealTape.h>
#include <BloodMoney/Game/Actions/ZLnkActionType.h>
#include <BloodMoney/Game/OnLevel/ZVCR.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZLnkActionQueue.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZAction.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZHitmanActionStealTape) == 0x18);
    static_assert(sizeof(ZHitman3) == 0x1478);
    static_assert(static_cast<uint32_t>(ZLnkActionType::HitmanActionStealTape) == ZHitmanActionStealTape::ActionId);
    static_assert(std::is_same_v<decltype(&ZHitman3::StartActionStealTape), uint8_t (ZHitman3::*)(ZGEOM*)>);
    static_assert(std::is_same_v<decltype(&ZHitmanActionStealTape::Name), decltype(&ZHitmanAction::Name)>);

    template <typename T> class ScopedTapeValue
    {
    public:
        ScopedTapeValue(T& value, T replacement) : Value(value), Previous(value) { Value = replacement; }
        ~ScopedTapeValue() { Value = Previous; }
    private:
        T& Value;
        T Previous;
    };

    struct TapeMaterialStream
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        TapeMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = offsetof(TapeMaterialStream, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(TapeMaterialStream, Properties);
            Root.m_EnumDefinition.Offset = offsetof(TapeMaterialStream, Enums);
            Root.m_StringDB.Offset = offsetof(TapeMaterialStream, Strings);
            Root.m_MaterialData.Offset = offsetof(TapeMaterialStream, Data);
        }
    };

    class TapeInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    class TapeQueue final : public ZLnkActionQueue
    {
    public:
        using ZLnkActionQueue::ZLnkActionQueue;
        bool CheckActionQueueForId(uint32_t id) override
        {
            ++Queries;
            return BlockLeftHand && id == 9;
        }
        bool BlockLeftHand = false;
        int Queries = 0;
    };

    class TapeHitman final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        uint32_t CurrentLnkActionId() const override { return BusyId; }
        ZItem* GetLHandItem() const override { ++LeftQueries; return Left; }
        void ControlDrop(ZItem* item) override { ++Drops; Dropped = item; StatusAtDrop = m_CurrentStatus; }
        ZLnkAction* CreateLnkAction(uint32_t id) override
        {
            ++Creates;
            Created = ZHitman3::CreateLnkAction(id);
            return Created;
        }
        bool RunLnkAction(ZLnkAction* action) override { ++Runs; Ran = action; return RunResult; }
        void DisableControls(bool keepMenu) override { ++Disables; KeepMenu = keepMenu; }
        void EnableControls() override { ++Enables; }
        using ZHitman3::ActivateAnimSegment;
        Animation::ActiveAnimation* ActivateAnimSegment(Animation::Header* header, int mode,
            float first, float last, float speed) override
        {
            ++Activations;
            Header = header; Mode = mode; First = first; Last = last; Speed = speed;
            return &BoneAnimation;
        }
        bool SetActiveAnimDestination(const float* matrix, const float* position, float duration) override
        {
            ++Destinations;
            DestinationMatrix = matrix;
            DestinationPosition = position;
            Duration = duration;
            return DestinationResult;
        }
        uint32_t BusyId = 0;
        mutable int LeftQueries = 0;
        ZItem* Left = nullptr;
        int Drops = 0;
        ZItem* Dropped = nullptr;
        uint32_t StatusAtDrop = 0;
        int Creates = 0;
        ZLnkAction* Created = nullptr;
        int Runs = 0;
        ZLnkAction* Ran = nullptr;
        bool RunResult = true;
        int Disables = 0;
        int Enables = 0;
        bool KeepMenu = true;
        int Activations = 0;
        Animation::Header* Header = nullptr;
        int Mode = 0;
        float First = 0.0f;
        float Last = 0.0f;
        float Speed = 0.0f;
        Animation::ActiveAnimation BoneAnimation{};
        int Destinations = 0;
        ZMat3x3 DestinationMatrix;
        ZVector3 DestinationPosition;
        float Duration = 0.0f;
        bool DestinationResult = true;
    };

    struct TapeSoundBank
    {
        uint32_t Reserved = 0;
        SSoundDef Definition{};
        uint32_t Entries[3]{};
        SSound Sound{};
        TapeSoundBank()
        {
            Definition.m_Type = ZAudioTypes::Def;
            Definition.m_Entries.m_lEntryOffset = Offset(Entries);
            Definition.m_Entries.m_lEntryCount = Definition.m_Entries.m_lEntryCapacity = 3;
            Entries[2] = Offset(&Sound);
            Sound.m_Type = ZAudioTypes::Sound;
            Sound.m_fMinDist = 12.0f;
        }
        uint32_t Offset(const void* pointer) const
        {
            return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer) - reinterpret_cast<uintptr_t>(this));
        }
    };

    class TapeAudioEvents
    {
    public:
        TapeAudioEvents() : Ready(g_hFrameReady), Engine(g_hSoundEngineReady), Processed(g_hCmdFrameProcessed)
        { g_hFrameReady = g_hSoundEngineReady = g_hCmdFrameProcessed = nullptr; }
        ~TapeAudioEvents()
        {
            if (g_hFrameReady) CloseHandle(g_hFrameReady);
            if (g_hSoundEngineReady) CloseHandle(g_hSoundEngineReady);
            if (g_hCmdFrameProcessed) CloseHandle(g_hCmdFrameProcessed);
            g_hFrameReady = Ready; g_hSoundEngineReady = Engine; g_hCmdFrameProcessed = Processed;
        }
    private:
        HANDLE Ready;
        HANDLE Engine;
        HANDLE Processed;
    };

    class TapeSoundDll final : public ZDllSoundWintel
    {
    public:
        TapeSoundDll()
        {
            m_pPackedData = reinterpret_cast<char*>(&Bank);
            Sound = ZUniMemory::New<Glacier::ZSoundObject>();
            Sound->m_rSound = static_cast<int>(Bank.Offset(&Bank.Sound));
            Sound->m_iVolume = 100;
            Sound->m_fMinDistFactor = 1.0f;
        }
        ~TapeSoundDll() override
        {
            ZUniMemory::Delete(Sound);
            m_pPackedData = nullptr;
        }
        ZAudioTypeBase::ZPackedBase* GetPackedObject(int index) override
        {
            if (index == static_cast<int>(Bank.Offset(&Bank.Definition))) return &Bank.Definition;
            if (index == static_cast<int>(Bank.Offset(&Bank.Sound))) return &Bank.Sound;
            return nullptr;
        }
        ZREF AddSound3d(ZGEOM* owner, int index, float* direction, float* position) override
        {
            ++Creates;
            Owner = owner; Index = index; Direction = direction; Position = position;
            return FailCreation ? 0 : Reference;
        }
        Glacier::ZSoundObject* SRefToPtr(ZREF reference) override
        {
            if (reference != Reference) return nullptr;
            ++Lookups;
            return HideFinalLookup && Lookups > 1 ? nullptr : Sound;
        }
        void RemovePlayBuffer(ZREF) override {}
        TapeSoundBank Bank;
        Glacier::ZSoundObject* Sound = nullptr;
        static constexpr ZREF Reference = 0x700u;
        bool FailCreation = false;
        bool HideFinalLookup = false;
        int Creates = 0;
        int Lookups = 0;
        ZGEOM* Owner = nullptr;
        int Index = 0;
        ZVector3 Direction;
        ZVector3 Position;
    };

    class HitmanStealTapeTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousGame = g_pGameData;
            PreviousInput = SysInput::instance;
            PreviousActions = Action::instance;
            for (auto& resolver : ZMessageResolver::GetResolvers()) Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().m_bUseGameController = false;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                ScopedTapeValue<bool> defaults(CConfiguration::m_bInitConfig, false);
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            Input = ZUniMemory::New<TapeInput>();
            SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1);
            Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 0x20000, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Game->m_LevelControl = nullptr;
            Root = Geom<ZROOM>("Root");
            EngineData().m_pRoot = Root;
            Player = Geom<TapeHitman>("Ground");
            Queue = ZUniMemory::New<TapeQueue>(Player);
            Player->m_pActionDispatcher = Queue;
            Player->BaseGeom()->SetParent(Root->BaseGeom());
            Player->m_bLeftDualWeaponUnequipInProgress = false;
            Player->m_SoundDef.m_iSoundDefinitionIndex = 0;
            Player->m_MaterialDef.m_iSoundDefinitionIndex = 0;
            Player->m_iAnimVariationFlags = 0;
            Player->m_pPickupItemLeft.iIndex = -1;
            Player->m_CurrentStatus = 0;
            Target = Geom<ZGROUP>("VCR");
            ZMessageResolver::ResolveAll();
        }
        void TearDown() override
        {
            if (Player && Player->Created) ZUniMemory::Delete(Player->Created);
            for (int i = EventCount - 1; i >= 0; --i)
            {
                Events[i]->m_pBaseGeom = nullptr;
                Events[i]->Delete();
            }
            EngineData().m_pRoot = nullptr;
            auto* consoleStrafe = Player ? static_cast<ZHitman3ControlConsoleStrafe*>(Player->m_pControlConsoleStrafe) : nullptr;
            for (int i = GeomCount - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->SetParent(nullptr); base->SetPrev(nullptr); base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(consoleStrafe);
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            ZUniMemory::Delete(Actions);
            Action::instance = PreviousActions;
            ZUniMemory::Delete(Input);
            SysInput::instance = PreviousInput;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName; g_pBaseGeom = PreviousBase;
        }
        template <typename T> T* Geom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset(); base->m_vPos = ZVector3(0.0f);
            Geoms[GeomCount++] = geom;
            return geom;
        }
        template <typename T> T* Event(const char* name)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event) return nullptr;
            Events[EventCount++] = event;
            return dynamic_cast<T*>(event);
        }
        void CheckExecute(TapeSoundDll* sound = nullptr)
        {
            ZHitmanActionStealTape action(ZHitmanActionStealTape::ActionId);
            action.m_pTarget = Target;
            Animation::Header header{};
            action.m_pAnimation = &header;
            Target->BaseGeom()->m_vPos = ZVector3(10.0f, 200.0f, 30.0f);
            Player->BaseGeom()->m_vPos = ZVector3(100.0f, 45.0f, 300.0f);
            Player->m_Actions.m_bInjecting = false;
            Player->m_Actions.m_fInjectingTime = 19.0f;
            EXPECT_TRUE(action.Execute());
            EXPECT_EQ(Player->Disables, 1);
            EXPECT_FALSE(Player->KeepMenu);
            EXPECT_EQ(Player->Header, &header);
            EXPECT_EQ(Player->Mode, 1);
            EXPECT_FLOAT_EQ(Player->First, 90.0f);
            EXPECT_FLOAT_EQ(Player->Last, 135.0f);
            EXPECT_FLOAT_EQ(Player->Speed, 1.0f);
            EXPECT_EQ(action.m_pBoneAnim, &Player->BoneAnimation);
            EXPECT_EQ(Player->Destinations, 1);
            EXPECT_EQ(Player->DestinationPosition, ZVector3(10.0f, 45.0f, -30.0f));
            EXPECT_FLOAT_EQ(Player->Duration, 5.0f);
            ZMat3x3 expected;
            mrotaxis(expected, 180.0f, 0.0f, 1.0f, 0.0f);
            for (int i = 0; i < 9; ++i) EXPECT_NEAR(Player->DestinationMatrix.data[i], expected.data[i], 0.000001f);
            EXPECT_TRUE(Player->m_Actions.m_bInjecting);
            EXPECT_FLOAT_EQ(Player->m_Actions.m_fInjectingTime, 0.0f);
            if (sound)
            {
                EXPECT_EQ(sound->Creates, 1);
                EXPECT_EQ(sound->Owner, Root);
                EXPECT_EQ(sound->Index, static_cast<int>(sound->Bank.Offset(&sound->Bank.Sound)));
                EXPECT_EQ(sound->Direction, Player->BaseGeom()->m_mMat.ZAxis());
                EXPECT_EQ(sound->Position, ZVector3(0.0f));
            }
        }
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
        SysInput::ZInterface* PreviousInput = nullptr;
        ZActionManager* PreviousActions = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        CConfiguration* Configuration = nullptr;
        TapeInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        ZHM3GameData* Game = nullptr;
        ZROOM* Root = nullptr;
        TapeHitman* Player = nullptr;
        TapeQueue* Queue = nullptr;
        ZGROUP* Target = nullptr;
        ZGEOM* Geoms[16]{};
        int GeomCount = 0;
        ZBaseConRout* Events[8]{};
        int EventCount = 0;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<SavedResolver> Resolvers;
        TapeMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        ScopedTapeValue<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{
            BS_Runtime::ZMaterialDescriptionDB::m_Instance, BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        ScopedTapeValue<TScenePropertyID> ContactDust{ZIKLNKOBJ::ContactDepris, ZIKLNKOBJ::ContactDepris};
        ScopedTapeValue<TAudioPropertyID> ContactSound{ZLNKWHANDS::m_MaterialProperty_SoundContact, ZLNKWHANDS::m_MaterialProperty_SoundContact};
        ScopedTapeValue<TAudioPropertyID> SoundMaterial{ZLNKWHANDS::m_MaterialProperty_SoundMaterial, ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        ScopedTapeValue<ZMSGID> CutSequenceEnd{ZLNKWHANDS::s_msgCutSequenceEnd, ZLNKWHANDS::s_msgCutSequenceEnd};
        ScopedTapeValue<bool> StaticAnims{ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS, ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        ScopedTapeValue<float> TurnX{g_fHitmanControlTurnX, g_fHitmanControlTurnX};
        ScopedTapeValue<float> TurnY{g_fHitmanControlTurnY, g_fHitmanControlTurnY};
        ScopedTapeValue<float> ZoomFactor{g_fHitmanControlZoomTurnFactor, g_fHitmanControlZoomTurnFactor};
    };

    TEST_F(HitmanStealTapeTest, ConcreteFactoryBindsCanonicalPlayerAndPreservesInheritedContracts)
    {
        auto* action = dynamic_cast<ZHitmanActionStealTape*>(Player->CreateLnkAction(ZHitmanActionStealTape::ActionId));
        ASSERT_NE(action, nullptr);
        EXPECT_EQ(action->GetActionId(), 0x1000003Fu);
        EXPECT_EQ(action->m_pHitman, Player);
        EXPECT_EQ(action->m_pTarget, nullptr);
        EXPECT_EQ(action->m_pAnimation, nullptr);
        EXPECT_STREQ(action->Name(), "UNKNOWN(ZHitmanAction)");
        EXPECT_TRUE(action->CallBack());
        EXPECT_TRUE(action->Update());
        EXPECT_TRUE(action->DeleteOnExit());
        EXPECT_FALSE(action->SupportsLoadSave());
        action->m_pBoneAnim = &Player->BoneAnimation;
        Animation::ActiveAnimation other{};
        EXPECT_TRUE(action->AnimEnd(&Player->BoneAnimation));
        EXPECT_FALSE(action->AnimEnd(&other));
        EXPECT_FALSE(action->AnimEnd(nullptr));
        action->m_pBoneAnim = nullptr;
        EXPECT_TRUE(action->AnimEnd(nullptr));
    }

    TEST_F(HitmanStealTapeTest, BusyEntryDoesNotMaskStatusDropQueryHandsOrCreateAction)
    {
        Player->BusyId = 0x10000000u;
        Player->m_CurrentStatus = 0xFFFFFFFFu;
        EXPECT_EQ(Player->StartActionStealTape(Target), 0u);
        Player->BusyId = 0x1234u;
        EXPECT_EQ(Player->StartActionStealTape(Target), 0x34u);
        EXPECT_EQ(Player->m_CurrentStatus, 0xFFFFFFFFu);
        EXPECT_EQ(Player->Drops, 0);
        EXPECT_EQ(Player->LeftQueries, 0);
        EXPECT_EQ(Player->Creates, 0);
        EXPECT_EQ(Player->Runs, 0);
    }

    TEST_F(HitmanStealTapeTest, EmptyLeftEntryMasksStatusAndConfiguresActualFactoryAction)
    {
        Player->m_CurrentStatus = 0x400u;
        Player->RunResult = false;
        EXPECT_EQ(Player->StartActionStealTape(Target), 0u);
        EXPECT_EQ(Player->m_CurrentStatus, 0u);
        EXPECT_EQ(Player->Drops, 0);
        EXPECT_EQ(Player->LeftQueries, 1);
        EXPECT_EQ(Queue->Queries, 0);
        EXPECT_EQ(Player->Creates, 1);
        EXPECT_EQ(Player->Runs, 1);
        auto* action = dynamic_cast<ZHitmanActionStealTape*>(Player->Ran);
        ASSERT_NE(action, nullptr);
        EXPECT_EQ(action->m_pTarget, Target);
        EXPECT_EQ(action->m_pAnimation, nullptr);
        EXPECT_EQ(action->m_pHitman, Player);
    }

    TEST_F(HitmanStealTapeTest, EntrySelectsPickupLeftVariationUsingOnlyLowByteFlags)
    {
        ScopedTapeValue<Animation::Manager*> previous(Animation::instance, Animation::instance);
        Animation::Manager manager;
        Animation::Header headers[2]{};
        manager.m_Headers = headers;
        manager.m_Animcount = 2;
        struct VariationData
        {
            int32_t List[2]{1, 8};
            SFlagOffsetPair Pairs[3];
        } variation;
        EXPECT_EQ(offsetof(VariationData, Pairs), 8u);
        variation.Pairs[0].iFlags = 0x1000;
        variation.Pairs[0].iOffset = 0;
        variation.Pairs[1].iFlags = 8;
        variation.Pairs[1].iOffset = 1;
        variation.Pairs[2].iFlags = 0;
        variation.Pairs[2].iOffset = 0;
        Player->m_AnimVariations.m_pBuffer = reinterpret_cast<const char*>(&variation);
        Player->m_AnimVariations.m_AnimList = variation.List;
        Player->m_pPickupItemLeft.iIndex = 0;
        Player->m_iAnimVariationFlags = 0x1008;
        Player->StartActionStealTape(Target);
        ASSERT_NE(Player->Ran, nullptr);
        EXPECT_EQ(static_cast<ZHitmanActionStealTape*>(Player->Ran)->m_pAnimation, &headers[1]);
        Player->m_AnimVariations.SetBuffer(nullptr);
    }

    TEST_F(HitmanStealTapeTest, DraggingEntryCallsControlDropAfterNativeStatusMask)
    {
        Player->m_CurrentStatus = 0xFFFFFFFFu;
        Player->StartActionStealTape(Target);
        EXPECT_EQ(Player->StatusAtDrop, 0x800u);
        EXPECT_EQ(Player->Drops, 1);
        EXPECT_EQ(Player->Dropped, nullptr);
        EXPECT_EQ(Player->m_CurrentStatus, 0x800u);
        EXPECT_EQ(Player->Runs, 1);
    }

    TEST_F(HitmanStealTapeTest, OccupiedLeftHandHonorsRealEmptyLHandPendingActionGate)
    {
        Player->Left = Geom<ZItem>("HeldItem");
        Queue->BlockLeftHand = true;
        EXPECT_EQ(Player->StartActionStealTape(Target), 0u);
        EXPECT_EQ(Queue->Queries, 1);
        EXPECT_EQ(Player->Creates, 0);
        EXPECT_EQ(Player->Runs, 0);
    }

    TEST_F(HitmanStealTapeTest, OccupiedLeftHandCanProceedWhenUnequipIsAlreadyInProgress)
    {
        Player->Left = Geom<ZItem>("HeldItem");
        Player->m_bLeftDualWeaponUnequipInProgress = true;
        EXPECT_EQ(Player->StartActionStealTape(Target), 1u);
        EXPECT_EQ(Queue->Queries, 0);
        EXPECT_EQ(Player->Creates, 1);
        EXPECT_EQ(Player->Runs, 1);
    }

    TEST_F(HitmanStealTapeTest, ExecuteAlignsTargetAndUsesNativeAnimationSegmentWithoutSoundDll)
    {
        ScopedTapeValue<ZDllBase*> sound(SysInterface().m_pSoundDll, nullptr);
        CheckExecute();
    }

    TEST_F(HitmanStealTapeTest, ExecuteIgnoresDestinationReturnAndStillSetsActionState)
    {
        ScopedTapeValue<ZDllBase*> sound(SysInterface().m_pSoundDll, nullptr);
        Player->DestinationResult = false;
        CheckExecute();
    }

    TEST_F(HitmanStealTapeTest, ExecuteUsesSoundDefNotMaterialDefAndSetsDelayNotAttenuation)
    {
        TapeAudioEvents events;
        TapeSoundDll sound;
        ScopedTapeValue<ZDllBase*> binding(SysInterface().m_pSoundDll, &sound);
        Player->m_SoundDef.m_iSoundDefinitionIndex = sound.Bank.Offset(&sound.Bank.Definition);
        EXPECT_NE(Player->m_SoundDef.m_iSoundDefinitionIndex, Player->m_MaterialDef.m_iSoundDefinitionIndex);
        EXPECT_EQ(Player->m_MaterialDef.m_iSoundDefinitionIndex, 0);
        sound.Sound->m_fVolumeAttenuation[0] = 0.25f;
        CheckExecute(&sound);
        EXPECT_FLOAT_EQ(sound.Sound->GetDelay(), 1.0f);
        EXPECT_FLOAT_EQ(sound.Sound->GetVolumeAttenuation(), 0.25f);
        EXPECT_EQ(sound.Lookups, 2);
    }

    TEST_F(HitmanStealTapeTest, FailedSoundCreationDoesNotAbortActionOrWriteDelay)
    {
        TapeAudioEvents events;
        TapeSoundDll sound;
        ScopedTapeValue<ZDllBase*> binding(SysInterface().m_pSoundDll, &sound);
        Player->m_SoundDef.m_iSoundDefinitionIndex = sound.Bank.Offset(&sound.Bank.Definition);
        sound.FailCreation = true;
        CheckExecute(&sound);
        EXPECT_EQ(sound.Lookups, 0);
        EXPECT_FLOAT_EQ(sound.Sound->GetDelay(), 0.0f);
    }

    TEST_F(HitmanStealTapeTest, FinalSoundLookupFailureSkipsOnlyDelayAssignment)
    {
        TapeAudioEvents events;
        TapeSoundDll sound;
        ScopedTapeValue<ZDllBase*> binding(SysInterface().m_pSoundDll, &sound);
        Player->m_SoundDef.m_iSoundDefinitionIndex = sound.Bank.Offset(&sound.Bank.Definition);
        sound.HideFinalLookup = true;
        CheckExecute(&sound);
        EXPECT_EQ(sound.Lookups, 2);
        EXPECT_FLOAT_EQ(sound.Sound->GetDelay(), 0.0f);
    }

    TEST_F(HitmanStealTapeTest, TerminateEnablesControlsAndClearsInjectingState)
    {
        ZHitmanActionStealTape action(ZHitmanActionStealTape::ActionId);
        Player->m_Actions.m_bInjecting = true;
        Player->m_Actions.m_fInjectingTime = 15.0f;
        action.Terminate();
        EXPECT_EQ(Player->Enables, 1);
        EXPECT_FALSE(Player->m_Actions.m_bInjecting);
        EXPECT_FLOAT_EQ(Player->m_Actions.m_fInjectingTime, 0.0f);
    }

    TEST_F(HitmanStealTapeTest, VCRPostInitCreatesShowsAndReusesActualStealTapeAction)
    {
        ScopedTapeValue<ZEventBase::EStatus> status(ZEventBase::m_DefaultStatus, ZEventBase::STATUS_New);
        auto* vcr = Event<ZVCR>("VCR");
        ASSERT_NE(vcr, nullptr);
        vcr->m_pBaseGeom = Target;
        vcr->PostInit2();
        auto* action = vcr->m_pAction;
        ASSERT_NE(action, nullptr);
        EXPECT_EQ(action->m_pBaseGeom, Target);
        EXPECT_EQ(action->m_eType, AT_STEALTAPE);
        EXPECT_EQ(action->m_msgMessage, static_cast<ZMSGID>(ZVCR::m_StealTapeMessage));
        EXPECT_EQ(action->m_rReceiver, Target->GetRef());
        EXPECT_EQ(action->m_lPriority, 100);
        EXPECT_EQ(action->m_lRange, 0);
        EXPECT_STREQ(action->m_szOriginalString.c_str(), "AllLevels/Actions/StealTape");
        EXPECT_EQ(action->m_lActionControl & 1u, 0u);
        vcr->PostInit2();
        EXPECT_EQ(vcr->m_pAction, action);
    }

    TEST_F(HitmanStealTapeTest, VCRCommandWithoutLevelStillHidesActionAndStartsConcreteTapeAction)
    {
        auto* vcr = Event<ZVCR>("VCR");
        auto* action = Event<ZAction>("Action");
        ASSERT_NE(vcr, nullptr);
        ASSERT_NE(action, nullptr);
        vcr->m_pBaseGeom = Target;
        vcr->m_pAction = action;
        ScopedTapeValue<uint32_t> caught(ZHM3LevelControl::m_stats.m_lCaughtOnTape, 2u);
        EXPECT_EQ(vcr->Command(static_cast<ZMSGID>(ZVCR::m_StealTapeMessage), nullptr), 0);
        EXPECT_EQ(action->m_lActionControl & 1u, 1u);
        EXPECT_EQ(ZHM3LevelControl::m_stats.m_lCaughtOnTape, 2u);
        ASSERT_NE(Player->Ran, nullptr);
        EXPECT_EQ(Player->Ran->GetActionId(), ZHitmanActionStealTape::ActionId);
        EXPECT_EQ(static_cast<ZHitmanActionStealTape*>(Player->Ran)->m_pTarget, Target);
    }

    TEST_F(HitmanStealTapeTest, VCRCommandMarksLevelAndClearsCaughtStatisticBeforeBusyPlayerGate)
    {
        static ZROUTCLASSINFO metadata("TapeTestLevel", sizeof(ZHM3LevelControl), nullptr,
            "TapeTestLevel", "ZBoxPrimitive", 0, 0, nullptr);
        ZHM3LevelControl level;
        level.InitBaseConRout(&metadata);
        struct CleanupLevel
        {
            ZHM3LevelControl& Level;
            ZHM3GameData& Game;
            ~CleanupLevel() { Level.End(); Game.m_LevelControl = nullptr; }
        } cleanup{level, *Game};
        auto* vcr = Event<ZVCR>("VCR");
        auto* action = Event<ZAction>("Action");
        ASSERT_NE(vcr, nullptr);
        ASSERT_NE(action, nullptr);
        vcr->m_pBaseGeom = Target;
        vcr->m_pAction = action;
        ScopedTapeValue<uint32_t> caught(ZHM3LevelControl::m_stats.m_lCaughtOnTape, 2u);
        Player->BusyId = 1;
        EXPECT_EQ(vcr->Command(static_cast<ZMSGID>(ZVCR::m_StealTapeMessage), nullptr), 0);
        EXPECT_TRUE(level.m_bTapeStolen);
        EXPECT_EQ(ZHM3LevelControl::m_stats.m_lCaughtOnTape, 0u);
        EXPECT_EQ(action->m_lActionControl & 1u, 1u);
        EXPECT_EQ(Player->Creates, 0);
    }
}
