#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <BloodMoney/Engine/ZHM3CameraConsole.h>
#include <BloodMoney/Engine/ZHM3Camera1stPerson.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/ZRender.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cmath>
#include <cstddef>
#include <limits>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZHitman3) == 0x1478);
    static_assert(std::is_same_v<decltype(&ZHitman3::WantViewPrimHideUnhideRequest), bool (ZHitman3::*)() const>);
    static_assert(std::is_same_v<decltype(&ZHitman3::Use2Skeletons), bool (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::WantViewPrimHide), bool (ZHitman3::*)(uint8_t, bool) const>);
    static_assert(std::is_same_v<decltype(&ZHitman3::WantViewPrimHideMirrors), bool (ZHitman3::*)(uint8_t) const>);
    static_assert(std::is_same_v<decltype(&ZHitman3::GetLODMaskOverride), uint8_t (ZHitman3::*)() const>);
    static_assert(std::is_same_v<decltype(&ZHitman3::GetSortPriority), uint8_t (ZHitman3::*)() const>);
    static_assert(std::is_same_v<decltype(&ZHitman3::IsRunning), bool (ZHitman3::*)() const>);
    static_assert(std::is_same_v<decltype(&ZHitman3::IsSneaking), bool (ZHitman3::*)() const>);
    static_assert(std::is_same_v<decltype(&ZHitman3::GetVisionPos), void (ZHitman3::*)(ZVector3&)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::PlayFootStep), SREF (ZHitman3::*)(ZLNKWHANDS::EFootSide)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::IsFirstPersonCamera), bool (ZHitman3::*)() const>);
    static_assert(std::is_same_v<decltype(&ZHitman3::GetCombatStrength), float (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::IsWalking), bool (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::IsValidEnemy), bool (ZHitman3::*)(ZGEOM*)>);

    template <typename T> class StateSavedValue
    {
    public:
        explicit StateSavedValue(T& value) : Value(value), Previous(value) {}
        ~StateSavedValue() { Value = Previous; }
    private:
        T& Value;
        T Previous;
    };

    struct StateMaterialStream
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{2};
        BS_Runtime::SMaterialDef MaterialDefinitions[2]{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{2};
        BS_Runtime::SPropertyDef PropertyDefinitions[2]{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        uint32_t StringOffsets[2]{};
        char Unused[7] = "Unused";
        char SoundMaterial[14] = "SoundMaterial";
        int MaterialData[2][2]{{0, 301}, {0, 709}};

        StateMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = offsetof(StateMaterialStream, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(StateMaterialStream, Properties);
            Root.m_EnumDefinition.Offset = offsetof(StateMaterialStream, Enums);
            Root.m_StringDB.Offset = offsetof(StateMaterialStream, Strings);
            Root.m_MaterialData.Offset = offsetof(StateMaterialStream, MaterialData);
            Root.m_MaterialSize = sizeof(MaterialData[0]);
            Strings.StringTable.m_Size = 2;
            StringOffsets[0] = offsetof(StateMaterialStream, Unused);
            StringOffsets[1] = offsetof(StateMaterialStream, SoundMaterial);
            for (int i = 0; i != 2; ++i)
            {
                MaterialDefinitions[i].m_Name.ID = 0;
                MaterialDefinitions[i].m_ID = i + 1;
                PropertyDefinitions[i].m_Name.ID = i;
                PropertyDefinitions[i].m_Type = BS_Runtime::PT_ResID_Audio;
                PropertyDefinitions[i].m_Offset = i * sizeof(int);
                PropertyDefinitions[i].m_EnumIndex = -1;
            }
        }
    };

    class StateInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    class StateHitman final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        bool WantViewPrimHideMirrors(uint8_t lod) const override
        {
            ++MirrorCalls;
            return ZHitman3::WantViewPrimHideMirrors(lod);
        }
        ZItemWeapon* GetRHandWeapon() const override { return RightWeapon; }
        int32_t HeadBoneIndex() const override { return 11; }
        int32_t RToeBoneIndex() const override { return 12; }
        int32_t LToeBoneIndex() const override { return 13; }
        bool GetIKBoneMatPos(int bone, ZMat3x3& matrix, ZVector3& position) const override
        {
            ++PoseCalls;
            LastBone = bone;
            matrix = PoseMatrix;
            position = PosePosition;
            return true;
        }
        void SetRootTMParent(float* matrix, float* position) override
        {
            if (!RecordRootAlignment)
            {
                ZHitman3::SetRootTMParent(matrix, position);
                return;
            }
            ++RootAlignments;
            AlignmentPosition = ZVector3(position);
        }
        bool RecordRootAlignment = false;
        int RootAlignments = 0;
        ZVector3 AlignmentPosition{0.0f};
        mutable int MirrorCalls = 0;
        mutable int PoseCalls = 0;
        mutable int LastBone = -1;
        ZItemWeapon* RightWeapon = nullptr;
        ZMat3x3 PoseMatrix;
        ZVector3 PosePosition{2.0f, 3.0f, 4.0f};
    };

    class StateRoom final : public ZROOM
    {
    public:
        using ZROOM::ZROOM;
        bool ChkLineColi(COLI* collision, eGlobalTreeType tree, int32_t mask, int32_t type,
            bool checkStatic, bool checkDynamic) override
        {
            ++Probes;
            Origin = collision->lp;
            Direction = collision->ln;
            EXPECT_EQ(tree, GT_StdObjs);
            EXPECT_EQ(mask, 7);
            EXPECT_EQ(type, -1);
            EXPECT_TRUE(checkStatic);
            EXPECT_FALSE(checkDynamic);
            EXPECT_FALSE(collision->m_bBothSides);
            collision->m_iColiMaterialDescId = HitMaterial;
            return Hit;
        }
        int Probes = 0;
        bool Hit = false;
        uint32_t HitMaterial = 2;
        ZVector3 Origin;
        ZVector3 Direction;
    };

    class StateWeaponTemplate final : public ZHM3ItemTemplateWeapon
    {
    public:
        using ZHM3ItemTemplateWeapon::ZHM3ItemTemplateWeapon;
        float GetWeaponStrength() override { ++Queries; return Strength; }
        float Strength = 8.0f;
        int Queries = 0;
    };

    class StateWeapon final : public ZHM3ItemWeapon
    {
    public:
        using ZHM3ItemWeapon::ZHM3ItemWeapon;
        ZItemTemplateWeapon* GetWeaponTemplate() override { return Template; }
        uint32_t GetObjectId() const override { return Identity; }
        uint32_t Identity = ZHM3ItemWeapon::m_Id;
        StateWeaponTemplate* Template = nullptr;
    };

    class StateSound final : public ZDllSound
    {
    public:
        StateSound()
        {
            Packed.m_Type = ZAudioTypes::Sound;
            Packed.m_fMinDist = 12.0f;
            Object.m_rSound = 55;
            Object.m_fMinDistFactor = 1.0f;
            Object.SetVolumeAttenuation(0.8f);
        }
        bool InstallSynthesizer() override { ADD_FAILURE(); return false; }
        void AddSourceCommand(Glacier::ZSoundObject*, SStartSoundBase*) override { ADD_FAILURE(); }
        void AddListenerCommands() override { ADD_FAILURE(); }
        void FreeSynth() override {}
        bool SynthModuleReady() override { return false; }
        void RemovePlayBuffer(ZREF) override {}
        uint32_t GetMapping(uint32_t material, uint32_t soundMaterial) override
        {
            ++Mappings;
            MappingMaterial = material;
            MaterialResource = soundMaterial;
            if (CrouchOnMapping)
                Player->m_CurrentStatus |= 0x400u;
            return MappingResult;
        }
        ZREF AddSound3d(ZGEOM* owner, int index, float* direction, float* position) override
        {
            ++Creates;
            Owner = owner;
            Index = index;
            Position = ZVector3(position);
            FirstAxis = ZVector3(direction);
            if (CrouchOnCreation)
                Player->m_CurrentStatus |= 0x400u;
            return CreationResult;
        }
        bool AddEvent(ZGROUP*, float*, int event, uint32_t sound, uint32_t actor, uint32_t extra) override
        {
            ++Events;
            Event = event;
            EventSound = sound;
            EXPECT_EQ(actor, Player->GetRef());
            EXPECT_EQ(extra, 0u);
            return true;
        }
        Glacier::ZSoundObject* SRefToPtr(ZREF ref) override
        {
            return ref == Reference && !MissingObject ? &Object : nullptr;
        }
        ZAudioTypeBase::ZPackedBase* GetPackedObject(int index) override
        {
            return index == 55 ? &Packed : nullptr;
        }
        static constexpr ZREF Reference = 0x700u;
        ZREF CreationResult = Reference;
        uint32_t MappingResult = 55;
        bool MissingObject = false;
        bool CrouchOnMapping = false;
        bool CrouchOnCreation = false;
        StateHitman* Player = nullptr;
        int Mappings = 0;
        uint32_t MappingMaterial = 0;
        uint32_t MaterialResource = 0;
        int Creates = 0;
        int Index = 0;
        int Events = 0;
        int Event = 0;
        uint32_t EventSound = 0;
        ZGEOM* Owner = nullptr;
        ZVector3 Position;
        ZVector3 FirstAxis;
        SSound Packed{};
        Glacier::ZSoundObject Object;
    };

    class ZHitman3StateTest : public Tests::EngineFixture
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
                StateSavedValue<bool> defaults(CConfiguration::m_bInitConfig);
                CConfiguration::m_bInitConfig = false;
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            Input = ZUniMemory::New<StateInput>();
            SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1);
            Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 0x20000, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Game->m_LevelControl = nullptr;
            Root = Geom<StateRoom>("Root");
            EngineData().m_pRoot = Root;
            Player = Geom<StateHitman>("Ground");
            Player->ZIKLNKOBJ::CreateActionDispatcher();
            Player->BaseGeom()->SetParent(Root->BaseGeom());
            Player->BaseGeom()->m_lControl &= ~0x1000u;
            Player->m_CurrentStatus = 1;
            Player->m_CurrentStatusExtended = 0;
            Player->m_rNearestFrontEnemy = 0;
            Player->m_pCameraControl = nullptr;
            Player->m_fMovementSpeedPrc = 0.8f;
            for (int i = 0; i != 9; ++i)
                Player->PoseMatrix.data[i] = static_cast<float>(i + 1);
            Player->m_SoundMappingMaterial = 0x1234u;
            Player->m_ContactMaterialDescID.m_Value = 1;
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial.m_Value = 1;
            Sound = ZUniMemory::New<StateSound>();
            Sound->Player = Player;
            SysInterface().m_pSoundDll = Sound;
        }

        void TearDown() override
        {
            auto* consoleStrafe = Player ? static_cast<ZHitman3ControlConsoleStrafe*>(Player->m_pControlConsoleStrafe) : nullptr;
            for (int i = GeomCount - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(consoleStrafe);
            EngineData().m_pRoot = nullptr;
            ZUniMemory::Delete(Sound);
            SysInterface().m_pSoundDll = nullptr;
            ZUniMemory::Delete(Game);
            ZUniMemory::Delete(Actions);
            ZUniMemory::Delete(Input);
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
        }

        template <typename T> T* Geom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(0.0f);
            Geoms[GeomCount++] = geom;
            return geom;
        }

        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<SavedResolver> Resolvers;
        StateSavedValue<ZGeomBuffer*> SavedBuffer{ZGeomBuffer::m_Instance};
        StateSavedValue<ZEventBuffer*> SavedEvents{ZEventBuffer::m_Instance};
        StateSavedValue<ZGeomEventListBuffers*> SavedLists{ZGeomEventList::m_pGeomEventListBuffers};
        StateSavedValue<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        StateSavedValue<const char*> SavedName{g_pGeomName};
        StateSavedValue<ZBaseGeom*> SavedBase{g_pBaseGeom};
        StateSavedValue<ZGameData*> SavedGame{g_pGameData};
        StateSavedValue<SysInput::ZInterface*> SavedInput{SysInput::instance};
        StateSavedValue<ZActionManager*> SavedActions{Action::instance};
        StateSavedValue<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        StateSavedValue<TScenePropertyID> SavedDust{ZIKLNKOBJ::ContactDepris};
        StateSavedValue<TAudioPropertyID> SavedContact{ZLNKWHANDS::m_MaterialProperty_SoundContact};
        StateSavedValue<TAudioPropertyID> SavedMaterial{ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        StateSavedValue<ZMSGID> SavedCutSequence{ZLNKWHANDS::s_msgCutSequenceEnd};
        StateSavedValue<bool> SavedStaticAnims{ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        StateMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        CConfiguration* PreviousConfiguration = nullptr;
        CConfiguration* Configuration = nullptr;
        StateInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        ZHM3GameData* Game = nullptr;
        StateRoom* Root = nullptr;
        StateHitman* Player = nullptr;
        StateSound* Sound = nullptr;
        ZGEOM* Geoms[16]{};
        int GeomCount = 0;
    };

    class FpsTransitionRoom final : public ZROOM
    {
    public:
        using ZROOM::ZROOM;
        bool ChkLineColi(COLI* coli, eGlobalTreeType tree, int32_t mask, int32_t type,
            bool checkStatic, bool checkDynamic) override
        {
            Origin = coli->lp;
            Direction = coli->ln;
            EXPECT_EQ(tree, GT_StdObjs);
            EXPECT_EQ(mask, 255);
            EXPECT_EQ(type, -1);
            EXPECT_TRUE(checkStatic);
            if (CheckDynamic) EXPECT_TRUE(checkDynamic);
            coli->cp = Impact;
            return Hit;
        }
        bool Hit = false;
        bool CheckDynamic = false;
        ZVector3 Origin{0.0f};
        ZVector3 Direction{0.0f};
        ZVector3 Impact{901.0f, 802.0f, 703.0f};
    };

    class FpsTransitionConsole final : public ZHM3CameraConsole
    {
    public:
        using ZHM3CameraConsole::ZHM3CameraConsole;
        void Activate() override {}
        void Deactivate() override {}
        void Update() override {}
        void UpdateCameraPosition(ZMat3x3& matrix, ZVector3& position) override
        {
            ++Placements;
            matrix.Reset();
            position = ZVector3(321.0f, 432.0f, 543.0f);
        }
        int Placements = 0;
    };

    class FpsTransitionDraw final : public ZRenderDraw
    {
    public:
        IView* FindView(uint32_t) override { return nullptr; }
        void RemoveBaseGeom(ZBaseGeom*, bool) override {}
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override {}
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override { return nullptr; }
        uint32_t GetVisibleBoneObjects(ZBaseGeom**, int) override { return 0; }
    };

    class FpsTransitionWindow final : public ZRender
    {
    public:
        FpsTransitionWindow() : ZRender(0, nullptr) {}
        ZRenderDrawBase* GetDrawBase() override { return Draw; }
        void Flip() override {}
        void DrawMouse(int) override {}
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
        ZRenderDrawBase* Draw = nullptr;
    };

    class FpsCameraTransitionTest : public ZHitman3StateTest
    {
    protected:
        void SetUp() override
        {
            ZHitman3StateTest::SetUp();
            Game->m_Hitman3 = Player;
            Game->m_OSD = nullptr;
            SysInterface().WindowFirst = nullptr;
            Player->m_lHighestMovementType = 0;
            Player->m_CurrentStatus = 0;
            SysInterface().DeltaFrameTime = 0.0f;
            World = Geom<FpsTransitionRoom>("CameraTransitionWorld");
            EngineData().m_pRoot = World;
            CameraGeom = Geom<ZGROUP>("TransitionCamera");
            CameraGeom->BaseGeom()->SetParent(Root->BaseGeom());
            CameraGeom->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
            Player->BaseGeom()->m_vPos = ZVector3(-4000.0f, -5000.0f, -6000.0f);
            Camera = ZUniMemory::New<ZHM3Camera>();
            Camera->InitBaseConRout(&ZHM3Camera::ZHM3Camera_Producer.m_Data);
            Camera->m_pBaseGeom = CameraGeom;
            Camera->m_rFollowGeom = Player->GetRef();
            Player->m_pCameraControl = Camera;
        }
        void TearDown() override
        {
            Player->m_pCameraControl = nullptr;
            Camera->m_pActiveSubCamera = nullptr;
            Camera->m_pCameraConsole = nullptr;
            Camera->m_pCamera1stPerson = nullptr;
            Camera->m_pBaseGeom = nullptr;
            ZUniMemory::Delete(Camera);
            ZHitman3StateTest::TearDown();
        }
        void CheckPop(uint32_t sequence, bool preserveGeom)
        {
            StateSavedValue<ZHM3Camera*> savedMain(ZHM3CameraBase::m_pMainCamera);
            FpsTransitionConsole sub(Camera);
            auto* draw = ZUniMemory::New<FpsTransitionDraw>();
            auto* window = ZUniMemory::New<FpsTransitionWindow>();
            window->Draw = draw;
            auto* previousWindow = SysInterface().WindowFirst;
            SysInterface().WindowFirst = window;
            Camera->m_pActiveSubCamera = &sub;
            Camera->m_pCameraConsole = &sub;
            Camera->m_eActiveMode = eCameraMode_Bullet;
            Camera->m_aModeStack[0] = eCameraMode_Console;
            Camera->m_bIsActive = true;
            Camera->m_bOverlayDisabled = preserveGeom;
            Camera->m_dwSnapFlags = sequence;
            Camera->PopCameraMode(eCameraMode_None);
            EXPECT_EQ(Camera->m_eActiveMode, eCameraMode_Console);
            EXPECT_EQ(sub.Placements, preserveGeom ? 1 : 2);
            EXPECT_EQ(CameraGeom->BaseGeom()->m_vPos, ZVector3(321.0f, 432.0f, 543.0f));
            EXPECT_EQ(Camera->m_dwSnapFlags, sequence);
            SysInterface().WindowFirst = previousWindow;
            ZUniMemory::Delete(window);
            ZUniMemory::Delete(draw);
        }
        void PrepareRealFirstPersonRoot()
        {
            // Keep the engine's parentless root as the identity sentinel. Put the
            // translated player on a real parent so GetLocalPoint/SetRootTM traverse it.
            World->BaseGeom()->SetParent(Root->BaseGeom());
            World->BaseGeom()->m_vPos = ZVector3(-4000.0f, -5000.0f, -6000.0f);
            Player->BaseGeom()->SetParent(World->BaseGeom());
            Player->BaseGeom()->m_vPos.Reset();
            Player->m_fHeadHeight = 180.0f;
            Camera->m_eActiveMode = eCameraMode_1stPerson;
        }
        StateSavedValue<ZHM3Camera*> SavedMain{ZHM3CameraBase::m_pMainCamera};
        FpsTransitionRoom* World = nullptr;
        ZGROUP* CameraGeom = nullptr;
        ZHM3Camera* Camera = nullptr;
    };

    TEST_F(FpsCameraTransitionTest, PopWithZeroSequenceRecalculatesActiveCameraInsteadOfPlantingOrigin)
    {
        CheckPop(0, false);
    }

    TEST_F(FpsCameraTransitionTest, PopIgnoresSequenceBytesWhenChoosingRecalculation)
    {
        CheckPop(0x101u, false);
    }

    TEST_F(FpsCameraTransitionTest, PopUsesOverlayByteToPreserveActivatedGeomWithZeroSequence)
    {
        CheckPop(0, true);
    }

    TEST_F(FpsCameraTransitionTest, LookAtMissUsesOutgoingCameraRootRayNotFollowedPlayer)
    {
        World->CheckDynamic = true;
        const uint32_t control = Player->BaseGeom()->m_lControl;
        Camera->ApplyCameraTransform();
        EXPECT_EQ(World->Origin, ZVector3(100.0f, 200.0f, 300.0f));
        EXPECT_EQ(World->Direction, ZVector3(0.0f, 0.0f, 10000.0f));
        EXPECT_EQ(Camera->m_vCurrentLookAtPoint, ZVector3(100.0f, 200.0f, 10300.0f));
        EXPECT_EQ(Player->BaseGeom()->m_lControl, control);
    }

    TEST_F(FpsCameraTransitionTest, LookAtHitStoresImpactAndRestoresPlayerCollisionControl)
    {
        World->Hit = true;
        World->CheckDynamic = true;
        const uint32_t control = Player->BaseGeom()->m_lControl;
        Camera->ApplyCameraTransform();
        EXPECT_EQ(World->Origin, ZVector3(100.0f, 200.0f, 300.0f));
        EXPECT_EQ(Camera->m_vCurrentLookAtPoint, World->Impact);
        EXPECT_EQ(Player->BaseGeom()->m_lControl, control);
    }

    TEST_F(FpsCameraTransitionTest, ConsoleLookAtAlignsPlayerParentWithoutReplantingCamera)
    {
        const ZVector3 playerPosition = Player->BaseGeom()->m_vPos;
        const ZVector3 cameraPosition = CameraGeom->BaseGeom()->m_vPos;
        const ZMat3x3 cameraMatrix = CameraGeom->BaseGeom()->m_mMat;
        Player->RecordRootAlignment = true;
        Camera->AlignToLookAtPoint(ZVector3(700.0f, 800.0f, 900.0f));
        EXPECT_EQ(Player->RootAlignments, 1);
        EXPECT_EQ(Player->AlignmentPosition, playerPosition);
        EXPECT_EQ(CameraGeom->BaseGeom()->m_vPos, cameraPosition);
        EXPECT_EQ(CameraGeom->BaseGeom()->m_mMat, cameraMatrix);
    }

    TEST_F(FpsCameraTransitionTest, RealFirstPersonPositionKeepsTranslatedPlayerRootAndHeadHeight)
    {
        PrepareRealFirstPersonRoot();
        ZHM3Camera1stPerson sub(Camera);
        ZMat3x3 matrix;
        ZVector3 position(111.0f, 222.0f, 333.0f);
        sub.UpdateCameraPosition(matrix, position);
        // PC: head 180 + body (42 - 15 - 80) + focus 15 = root Y + 142.
        EXPECT_EQ(position, ZVector3(-4000.0f, -4858.0f, -6000.0f));
        EXPECT_NE(position, ZVector3(0.0f));
        ZVector3 focal;
        sub.GetCameraFocalPoint(focal, false);
        EXPECT_EQ(focal, ZVector3(-4000.0f, -4820.0f, -6000.0f));
    }

    TEST_F(FpsCameraTransitionTest, RealFirstPersonPitchedPositionAppliesLocalOffsetsBeforeRootTranslation)
    {
        PrepareRealFirstPersonRoot();
        ZHM3Camera1stPerson sub(Camera);
        sub.m_fAnglePitch = 0.5235987756f;
        ZMat3x3 matrix;
        ZVector3 position(111.0f, 222.0f, 333.0f);
        sub.UpdateCameraPosition(matrix, position);
        // PC: root + (0, 180 - 53 + cos(30deg)*15 - sin(30deg)*20, -sin(30deg)*15).
        EXPECT_NEAR(position.x, -4000.0f, 0.001f);
        EXPECT_NEAR(position.y, -4870.009619f, 0.001f);
        EXPECT_NEAR(position.z, -6007.5f, 0.001f);
        EXPECT_NE(position, ZVector3(0.0f));
    }

    TEST_F(FpsCameraTransitionTest, RealFirstPersonActivationAndUpdatePlantCalculatedPositionAwayFromOrigin)
    {
        PrepareRealFirstPersonRoot();
        const ZVector3 root(-4000.0f, -5000.0f, -6000.0f);
        Player->m_vTurn = ZVector2(0.0f, 0.0f);
        auto* cameraGeom = Geom<ZCAMERA>("RealFirstPersonCamera");
        cameraGeom->BaseGeom()->SetParent(Root->BaseGeom());
        cameraGeom->SetFOV(70.0f);
        cameraGeom->BaseGeom()->m_vPos = root + ZVector3(0.0f, 142.0f, 250.0f);
        Camera->m_pBaseGeom = cameraGeom;
        Camera->m_eCameraMode = eCameraMode_Console;
        Camera->m_eActiveMode = eCameraMode_1stPerson;
        Camera->m_vPos = cameraGeom->BaseGeom()->m_vPos;
        Camera->m_vCurrentLookAtPoint = root + ZVector3(0.0f, 142.0f, -10000.0f);
        ZHM3Camera1stPerson sub(Camera);
        Camera->m_pCamera1stPerson = &sub;
        Camera->m_pActiveSubCamera = &sub;
        // Use the real camera-side entry sequence from PC 0x5E0260, not the placement probe.
        sub.Activate();
        EXPECT_TRUE(sub.m_bActive);
        EXPECT_NEAR(cameraGeom->GetFOV(), 80.0f, 0.001f);
        EXPECT_EQ(World->BaseGeom()->m_vPos, root);
        EXPECT_NEAR(sub.m_fAnglePitch, 0.0f, 0.00001f);
        const ZVector3 beforeUpdate = cameraGeom->BaseGeom()->m_vPos;
        sub.Update();
        // PC 0x594FD0 only dispatches UpdateInput; planting belongs to the controller.
        EXPECT_EQ(cameraGeom->BaseGeom()->m_vPos, beforeUpdate);
        ZMat3x3 matrix;
        ZVector3 position(111.0f, 222.0f, 333.0f);
        sub.UpdateCameraPosition(matrix, position);
        cameraGeom->SetRootTM(matrix, position);
        ZMat3x3 plantedMatrix;
        ZVector3 plantedPosition;
        cameraGeom->GetRootTM(plantedMatrix, plantedPosition);
        EXPECT_NEAR(plantedPosition.x, -4000.0f, 0.001f);
        EXPECT_NEAR(plantedPosition.y, -4858.0f, 0.001f);
        EXPECT_NEAR(plantedPosition.z, -6000.0f, 0.001f);
        EXPECT_NE(plantedPosition, ZVector3(0.0f));
        sub.Deactivate();
        EXPECT_NEAR(cameraGeom->GetFOV(), 70.0f, 0.001f);
        EXPECT_EQ(Camera->m_CameraFovStack.m_nCount, 0u);
    }

    TEST_F(FpsCameraTransitionTest, ReturningFromFirstPersonModesRestoresLocalPoseNotWorldLookAt)
    {
        for (const auto mode : {eCameraMode_1stPerson, eCameraMode_Scope, eCameraMode_Binocular})
            for (bool crouching : {false, true})
            {
                SCOPED_TRACE(static_cast<int>(mode));
                SCOPED_TRACE(crouching);
                ZHM3CameraConsole sub(Camera);
                // Exercise pose adoption independently of the angle-activation branch.
                sub.m_bActive = true;
                sub.m_vFocalPoint.Reset();
                sub.m_vShoulderTarget.Reset();
                Camera->m_eCameraMode = mode;
                Camera->m_eActiveMode = eCameraMode_Console;
                Camera->m_vPoseOffset = ZVector3(2.0f, crouching ? -55.0f : -12.0f, 3.0f);
                Camera->m_vCurrentLookAtPoint = ZVector3(-9000.0f, 8000.0f, 7000.0f);
                Player->m_CurrentStatusExtended = crouching ? 0x20u : 0u;
                // A non-linked follow geom isolates pose transfer from bone/focal-point work.
                Camera->m_rFollowGeom = CameraGeom->GetRef();
                sub.Activate();
                EXPECT_EQ(sub.m_vPoseOffset, ZVector3(2.0f, crouching ? -32.0f : -12.0f, 3.0f));
                EXPECT_EQ(sub.m_Spring.m_vCurrent, sub.m_vFocalPoint);
            }
    }

    TEST_F(ZHitman3StateTest, ViewHideUnhideRequestAlwaysTrueThroughConstGeomDispatch)
    {
        const ZGEOM* geom = Player;
        ASSERT_EQ(Player->BaseGeom()->ParentGroup(), Root);
        ASSERT_EQ(Player->m_pCameraControl, nullptr);
        for (bool visible : {false, true})
            for (bool bones : {false, true})
                for (uint32_t status : {0u, 0x40000u, 0xFFFFFFFFu})
                {
                    Player->m_bVisibleToCameraUpdate = visible;
                    Player->m_bFirstPersonModeBones = bones;
                    Player->m_CurrentStatusExtended = status;
                    EXPECT_TRUE(geom->WantViewPrimHideUnhideRequest());
                }
    }

    TEST_F(ZHitman3StateTest, TwoSkeletonsAlwaysTrueThroughLinkedObjectDispatch)
    {
        ZLNKOBJ* linked = Player;
        ASSERT_EQ(Player->m_pCameraControl, nullptr);
        for (bool visible : {false, true})
            for (bool bones : {false, true})
                for (uint32_t status : {0u, 0x40000u, 0xFFFFFFFFu})
                {
                    Player->m_bVisibleToCameraUpdate = visible;
                    Player->m_bFirstPersonModeBones = bones;
                    Player->m_CurrentStatusExtended = status;
                    EXPECT_TRUE(linked->Use2Skeletons());
                }
    }

    TEST_F(ZHitman3StateTest, VisibilityExhaustivelyMatchesAllLODBytesAndStateCombinations)
    {
        const ZGEOM* geom = Player;
        for (bool visible : {false, true})
            for (bool bones : {false, true})
                for (bool firstPerson : {false, true})
                    for (bool hiddenStatus : {false, true})
                        for (int lod = 0; lod != 256; ++lod)
                        {
                            Player->m_bVisibleToCameraUpdate = visible;
                            Player->m_bFirstPersonModeBones = bones;
                            Player->m_CurrentStatusExtended = hiddenStatus ? 0x40000u : 0;
                            const bool mirrorHidden = hiddenStatus || (lod & 1) == 0;
                            const bool hidden = !visible || (!bones ? (lod & 1) == 0
                                : firstPerson ? (lod & 0x80) == 0 : mirrorHidden);
                            EXPECT_EQ(geom->WantViewPrimHide(static_cast<uint8_t>(lod), firstPerson), hidden);
                            EXPECT_EQ(geom->WantViewPrimHideMirrors(static_cast<uint8_t>(lod)), mirrorHidden);
                            EXPECT_EQ(geom->GetSortPriority(), bones ? 9 : 7);
                            EXPECT_EQ(geom->GetLODMaskOverride(), 0xFF);
                        }
    }

    TEST_F(ZHitman3StateTest, ThirdPersonBoneVisibilityDispatchesMirrorVirtual)
    {
        Player->m_bFirstPersonModeBones = true;
        EXPECT_FALSE(Player->WantViewPrimHide(1, false));
        EXPECT_EQ(Player->MirrorCalls, 1);
        EXPECT_FALSE(Player->WantViewPrimHide(0x80, true));
        EXPECT_EQ(Player->MirrorCalls, 1);
        Player->m_bVisibleToCameraUpdate = false;
        EXPECT_TRUE(Player->WantViewPrimHide(1, false));
        EXPECT_EQ(Player->MirrorCalls, 1);
    }

    TEST_F(ZHitman3StateTest, RunningAndWalkingShareInclusiveFloatThresholdAndNativeStatusBits)
    {
        ZPlayer* player = Player;
        for (uint32_t bit = 1; bit; bit <<= 1)
        {
            Player->m_CurrentStatus = bit;
            Player->m_fMovementSpeedPrc = 0.8f;
            const bool moving = (bit & 0x19u) != 0;
            EXPECT_EQ(player->IsRunning(), moving);
            EXPECT_EQ(player->IsWalking(), moving);
        }
        Player->m_CurrentStatus = 1;
        Player->m_fMovementSpeedPrc = std::nextafter(0.8f, 0.0f);
        EXPECT_FALSE(player->IsRunning());
        EXPECT_TRUE(player->IsWalking());
        Player->m_fMovementSpeedPrc = std::nextafter(0.8f, 1.0f);
        EXPECT_TRUE(player->IsRunning());
        EXPECT_FALSE(player->IsWalking());
        Player->m_fMovementSpeedPrc = std::numeric_limits<float>::quiet_NaN();
        EXPECT_FALSE(player->IsRunning());
        EXPECT_FALSE(player->IsWalking());
    }

    TEST_F(ZHitman3StateTest, MovementPredicatesUseEffectiveSpeedRatherThanRawStoredSpeed)
    {
        Player->m_CurrentStatus = 0x801u;
        Player->m_fMovementSpeedPrc = 1.0f;
        EXPECT_FALSE(Player->IsRunning());
        EXPECT_TRUE(Player->IsWalking());
        Player->m_CurrentStatus = 1;
        Player->m_CurrentStatusExtended = 0x80000u;
        EXPECT_FALSE(Player->IsRunning());
        EXPECT_TRUE(Player->IsWalking());
        auto* target = Geom<ZGROUP>("NearEnemy");
        Player->m_CurrentStatus = 0x401u;
        Player->m_CurrentStatusExtended = 0;
        Player->m_rNearestFrontEnemy = target->GetRef();
        ASSERT_NE(Player->m_rNearestFrontEnemy, 0u);
        Player->m_fMovementSpeedPrc = 0.0f;
        EXPECT_TRUE(Player->IsRunning());
        EXPECT_FALSE(Player->IsWalking());
    }

    TEST_F(ZHitman3StateTest, SneakingRequiresBothMasksAndDoesNotUseActionFlag)
    {
        const ZCTRLIKLNKOBJ* player = Player;
        Player->m_Actions.m_bSneaking = true;
        Player->m_CurrentStatusExtended = 0;
        EXPECT_FALSE(player->IsSneaking());
        Player->m_Actions.m_bSneaking = false;
        for (uint32_t extended = 1; extended; extended <<= 1)
            for (uint32_t status = 1; status; status <<= 1)
            {
                Player->m_CurrentStatusExtended = extended;
                Player->m_CurrentStatus = status;
                EXPECT_EQ(player->IsSneaking(), (extended & 0x180800u) != 0 && (status & 0x1E01Fu) != 0);
            }
    }

    TEST_F(ZHitman3StateTest, FirstPersonReadsActiveModeNotCameraSelectorOrBoneFlag)
    {
        const ZLNKWHANDS* player = Player;
        Player->m_bFirstPersonModeBones = true;
        EXPECT_FALSE(player->IsFirstPersonCamera());
        auto* camera = ZUniMemory::New<ZHM3Camera>();
        camera->InitBaseConRout(&ZHM3Camera::ZHM3Camera_Producer.m_Data);
        Player->m_pCameraControl = camera;
        for (int mode = -1; mode <= 10; ++mode)
        {
            camera->m_eActiveMode = static_cast<ECameraMode>(mode);
            camera->m_eCameraMode = mode == 2 ? 1 : 2;
            EXPECT_EQ(player->IsFirstPersonCamera(), mode == 2 || mode == 3 || mode == 9);
        }
        Player->m_pCameraControl = nullptr;
        ZUniMemory::Delete(camera);
    }

    TEST_F(ZHitman3StateTest, VisionHeightUsesExtendedStatusPriorityAndResetsOutput)
    {
        Player->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
        ZCTRLIKLNKOBJ* player = Player;
        for (uint32_t extended : {0u, 0x20u, 0x80000u, 0x100000u, 0x100020u, 0x180000u})
            for (uint32_t status : {0u, 0x400u})
            {
                Player->m_CurrentStatusExtended = extended;
                Player->m_CurrentStatus = status;
                ZVector3 position(900.0f);
                player->GetVisionPos(position);
                const float height = (extended & 0x80020u) ? 100.0f
                    : (status & 0x400u) || (extended & 0x100000u) ? 130.0f : 160.0f;
                EXPECT_EQ(position, ZVector3(10.0f, 20.0f + height, 30.0f));
            }
        EXPECT_EQ(Player->PoseCalls, 0);
    }

    TEST_F(ZHitman3StateTest, InViewVisionUsesRealInheritedHeadBonePath)
    {
        Player->BaseGeom()->m_lControl |= 0x1000u;
        Player->m_CurrentStatusExtended = 0x20u;
        Player->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
        ZVector3 position(900.0f);
        Player->GetVisionPos(position);
        EXPECT_EQ(Player->LastBone, 11);
        EXPECT_EQ(Player->PoseCalls, 1);
        EXPECT_EQ(position, ZVector3(12.0f, 23.0f, 34.0f));
    }

    TEST_F(ZHitman3StateTest, CombatStrengthUsesOnlyHM3RightWeaponAndUnclampedHealthRatio)
    {
        ZLNKWHANDS* player = Player;
        EXPECT_FLOAT_EQ(player->GetCombatStrength(), 0.0f);
        auto* weapon = Geom<StateWeapon>("CombatWeapon");
        auto* weaponTemplate = Geom<StateWeaponTemplate>("CombatTemplate");
        weapon->Template = weaponTemplate;
        Player->RightWeapon = weapon;
        weapon->Identity = ZGROUP::m_Id;
        EXPECT_FLOAT_EQ(player->GetCombatStrength(), 0.0f);
        EXPECT_EQ(weaponTemplate->Queries, 0);
        weapon->Identity = ZHM3ItemWeapon::m_Id;
        Player->m_fHitpointsMax = 60.0f;
        for (float health : {0.0f, 15.0f, 60.0f, 120.0f, -30.0f})
        {
            Player->m_fHitpoints = health;
            EXPECT_FLOAT_EQ(player->GetCombatStrength(), 8.0f * health / 60.0f);
        }
        Player->RightWeapon = nullptr;
    }

    TEST_F(ZHitman3StateTest, EnemyValidityUsesFullSpeciesDwordNotHealthOrActorState)
    {
        ZPlayer* player = Player;
        EXPECT_FALSE(player->IsValidEnemy(nullptr));
        EXPECT_FALSE(player->IsValidEnemy(Root));
        auto* actor = Geom<ZHM3Actor>("Enemy");
        actor->ZIKLNKOBJ::CreateActionDispatcher();
        actor->m_ActorSpeciesValue = 0;
        actor->m_ActorState = ZActor::ACTORSTATE_DEAD;
        EXPECT_TRUE(player->IsValidEnemy(actor));
        for (uint32_t species : {1u, 2u, 3u, 4u, 0x100u, 0xFFFFFFFFu})
        {
            actor->m_ActorSpeciesValue = species;
            EXPECT_FALSE(player->IsValidEnemy(actor));
        }
    }

    TEST_F(ZHitman3StateTest, FootstepsSuppressAllNativeQuietStatusesBeforePoseCollisionOrMapping)
    {
        for (uint32_t extended : {0x20u, 0x800u, 0x80000u, 0x100000u})
        {
            Player->m_CurrentStatusExtended = extended;
            EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::eRIGHT), 0u);
        }
        Player->m_CurrentStatusExtended = 0;
        Player->m_CurrentStatus = 0x400u;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::eRIGHT), 0u);
        EXPECT_EQ(Player->PoseCalls, 0);
        EXPECT_EQ(Root->Probes, 0);
        EXPECT_EQ(Sound->Mappings, 0);
    }

    TEST_F(ZHitman3StateTest, FootstepsWithNoAudioReturnBeforeReadingSkeletonOrRoot)
    {
        SysInterface().m_pSoundDll = nullptr;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::eRIGHT), 0u);
        EXPECT_EQ(Player->PoseCalls, 0);
        EXPECT_EQ(Root->Probes, 0);
        SysInterface().m_pSoundDll = Sound;
    }

    TEST_F(ZHitman3StateTest, FootstepToePoseFirstAxisProbeAndCollisionMaterialAreNative)
    {
        ZLNKWHANDS* player = Player;
        Root->Hit = true;
        Player->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
        EXPECT_EQ(player->PlayFootStep(ZLNKWHANDS::eRIGHT), StateSound::Reference);
        EXPECT_EQ(Player->LastBone, 12);
        EXPECT_EQ(Root->Origin, ZVector3(22.0f, 63.0f, 64.0f));
        EXPECT_EQ(Root->Direction, ZVector3(0.0f, -50.0f, 0.0f));
        EXPECT_EQ(Sound->MappingMaterial, 0x1234u);
        EXPECT_EQ(Sound->MaterialResource, 709u);
        EXPECT_EQ(Sound->Position, ZVector3(12.0f, 23.0f, 34.0f));
        EXPECT_EQ(Sound->FirstAxis, Player->PoseMatrix.ZAxis());
        EXPECT_EQ(Sound->Owner, Root);
        EXPECT_EQ(Sound->Creates, 1);
        EXPECT_EQ(player->PlayFootStep(ZLNKWHANDS::LEFT), StateSound::Reference);
        EXPECT_EQ(Player->LastBone, 13);
    }

    TEST_F(ZHitman3StateTest, FootstepMissUsesCachedContactMaterialAndCenterUsesGeometryPose)
    {
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), StateSound::Reference);
        EXPECT_EQ(Player->PoseCalls, 0);
        EXPECT_EQ(Sound->MaterialResource, 301u);
        const auto firstAxis = Player->BaseGeom()->m_mMat.ZAxis();
                EXPECT_EQ(Sound->Position, firstAxis * 10.0f);
        EXPECT_EQ(Sound->Object.GetVolumeAttenuation(), 0.8f);
    }

    TEST_F(ZHitman3StateTest, FootstepZeroMaterialBypassesDatabaseLookup)
    {
        Player->m_ContactMaterialDescID.m_Value = 0;
        Materials.m_MaterialData = nullptr;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), StateSound::Reference);
        EXPECT_EQ(Sound->MaterialResource, 0u);
    }

    TEST_F(ZHitman3StateTest, FootstepHitRequiresMappingAndPropertyButMissPreservesZeroMappingCall)
    {
        Root->Hit = true;
        Player->m_SoundMappingMaterial = 0;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), 0u);
        EXPECT_EQ(Sound->Mappings, 0);
        Player->m_SoundMappingMaterial = 0x1234u;
        ZLNKWHANDS::m_MaterialProperty_SoundMaterial.m_Value = 0;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), 0u);
        EXPECT_EQ(Sound->Mappings, 0);
        Root->Hit = false;
        Player->m_SoundMappingMaterial = 0;
        Player->m_ContactMaterialDescID.m_Value = 0;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), StateSound::Reference);
        EXPECT_EQ(Sound->Mappings, 1);
        EXPECT_EQ(Sound->MappingMaterial, 0u);
    }

    TEST_F(ZHitman3StateTest, FootstepMissingMappingDoesNotCreateSoundOrEvent)
    {
        Sound->MappingResult = 0;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), 0u);
        EXPECT_EQ(Sound->Mappings, 1);
        EXPECT_EQ(Sound->Creates, 0);
        EXPECT_EQ(Sound->Events, 0);
    }

    TEST_F(ZHitman3StateTest, FootstepFlagsIndependentlyControlSoundAndEventAfterMapping)
    {
        Player->m_bFootStepSoundsEnabled = false;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), 0u);
        EXPECT_EQ(Sound->Mappings, 1);
        EXPECT_EQ(Sound->Creates, 0);
        EXPECT_EQ(Sound->Events, 1);
        EXPECT_EQ(Sound->Event, 8);
        EXPECT_EQ(Sound->EventSound, 0u);
        Player->m_bFootStepSoundsEnabled = true;
        Player->m_bFootStepEventsEnabled = false;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), StateSound::Reference);
        EXPECT_EQ(Sound->Creates, 1);
        EXPECT_EQ(Sound->Events, 1);
    }

    TEST_F(ZHitman3StateTest, FootstepRechecksCrouchAfterMappingAndSoundCreation)
    {
        Sound->CrouchOnMapping = true;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), StateSound::Reference);
        EXPECT_EQ(Sound->Events, 0);
        EXPECT_FLOAT_EQ(Sound->Object.GetVolumeAttenuation(), 0.1f);
        Sound->CrouchOnMapping = false;
        Sound->CrouchOnCreation = true;
        Sound->Object.SetVolumeAttenuation(0.8f);
        Player->m_CurrentStatus = 1;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), StateSound::Reference);
        EXPECT_EQ(Sound->Events, 1);
        EXPECT_FLOAT_EQ(Sound->Object.GetVolumeAttenuation(), 0.1f);
    }

    TEST_F(ZHitman3StateTest, FootstepPropagatesSoundCreationAndResolutionFailure)
    {
        Sound->CreationResult = 0;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), 0u);
        Sound->CreationResult = StateSound::Reference;
        Sound->MissingObject = true;
        EXPECT_EQ(Player->PlayFootStep(ZLNKWHANDS::CENTER), 0u);
    }
}
