#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <BloodMoney/Engine/ZHM3CameraPositional.h>
#include <BloodMoney/Engine/ZHM3Camera1stPerson.h>
#include <BloodMoney/Engine/ZHM3CameraScope.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZLnkActionQueue.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Animation/EBoneID.h>
#include <Glacier/Render/Entry/ZRenderEntryBones.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Tests/EngineFixture.h>
#include <cstddef>
#include <cstring>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    class CameraAnimationRoom final : public ZROOM
    {
    public:
        using ZROOM::ZROOM;
        bool ChkLineColi(COLI*, eGlobalTreeType, int32_t, int32_t, bool, bool) override { return false; }
    };

    static_assert(sizeof(ZHitman3) == 0x1478);
    static_assert(sizeof(ZIKCALLBACK) == 0x10);
    static_assert(sizeof(ZIKLNKOBJ) == 0x190);
    static_assert(sizeof(ZPlayer) == 0x768);
    static_assert(sizeof(ZTARGET) == 0x60);
    static_assert(std::is_same_v<decltype(&ZIKLNKOBJ::IKCallBackToId), int32_t (ZIKLNKOBJ::*)(ZIKCALLBACK)>);
    static_assert(std::is_same_v<decltype(&ZIKLNKOBJ::IKCallBackFromId), ZIKCALLBACK (ZIKLNKOBJ::*)(int)>);
    static_assert(std::is_same_v<decltype(&ZPlayer::HumanShieldLockSpineToHero), bool (ZPlayer::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::LocalStateIK), void (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::GetAttachedGeomMatPos), bool (ZHitman3::*)(const ZBaseGeom*, float*, float*) const>);
    static_assert(std::is_same_v<decltype(&ZHitman3::AnimEnd), void (ZHitman3::*)(Animation::ActiveAnimation*, int)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::WantBloodOnHit), bool (ZHitman3::*)() const>);
    static_assert(std::is_same_v<decltype(&ZHitman3::CalcAnimRemapNames), void (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::IKCallBackToId), int32_t (ZHitman3::*)(ZIKCALLBACK)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::IKCallBackFromId), ZIKCALLBACK (ZHitman3::*)(int)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::HumanShieldLockSpineToHero), bool (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::CalcBonesFromMotion), void (ZHitman3::*)(const float*, const float*, const float*, const float*)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::GetCameraOrientation), void (ZHitman3::*)(float*, float*)>);
    RE_VERIFY_OFFSET(ZHM3Camera, m_dwSnapFlags, 0xC8);
    RE_VERIFY_OFFSET(Animation::ActiveAnimation, sequenceId, 0x1C);
    RE_VERIFY_OFFSET(ZHitman3, m_fPelvisUpDown, 0xB90);
    RE_VERIFY_OFFSET(ZHitman3, m_pLastUseAnims, 0x1300);
    RE_VERIFY_OFFSET(ZHitman3, m_bPlayedReverse, 0x1308);
    RE_VERIFY_OFFSET(ZHitman3, m_bAnimSoundStartet, 0x1309);
    RE_VERIFY_OFFSET(Animation::Model, m_PelvisPlacement, 0x260);
    RE_VERIFY_OFFSET(Animation::Model, m_PelvisPlacementWeight, 0x27C);
    RE_VERIFY_OFFSET(ZHumanState, m_Floats, 0xA0);
    RE_VERIFY_OFFSET(ZHM3ItemTemplateWeapon, m_PelvisUpDown, 0x190);

    template <typename T> struct CameraSavedValue
    {
        T& Value;
        T Previous;
        explicit CameraSavedValue(T& value) : Value(value), Previous(value) {}
        ~CameraSavedValue() { Value = Previous; }
    };

    struct CameraMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        CameraMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(CameraMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(CameraMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(CameraMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(CameraMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(CameraMaterials, Data);
        }
    };

    class CameraInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    class CameraMovement final : public ZMovementBase
    {
    public:
        using ZMovementBase::ZMovementBase;
        float GetActiveAnim(Animation::Header** headers, const float* matrix, const float* position,
            const float* newMatrix, const float* newPosition, int& mode) override
        {
            ++Queries;
            OldMatrix = matrix; OldPosition = position; NewMatrix = newMatrix; NewPosition = newPosition;
            headers[0] = Headers[0]; headers[1] = Headers[1]; mode = Mode;
            return Frame;
        }
        float BlendInSpeed(const Animation::Header* header) override { Blended = header; return Blend; }
        bool DisableUpperBody() override { return BlockUpperBody; }
        void GetAnims() override { ++Remaps; }
        void AnimEnd(Animation::ActiveAnimation*) override { ++Ends; }
        Animation::Header* Headers[2]{};
        const Animation::Header* Blended = nullptr;
        int Mode = 17;
        float Frame = 0.25f;
        float Blend = 0.2f;
        bool BlockUpperBody = false;
        int Queries = 0;
        int Remaps = 0;
        int Ends = 0;
        const float* OldMatrix = nullptr;
        const float* OldPosition = nullptr;
        const float* NewMatrix = nullptr;
        const float* NewPosition = nullptr;
    };

    class CameraPlayer final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        bool IsFirstPersonCamera() const override { ++FirstPersonCameraQueries; return FirstPerson; }
        void RemoveAimTarget(float time, ZIKCALLBACK callback) override
        {
            if (RecordAimRemoval)
                ++AimRemovals;
            else
                ZHitman3::RemoveAimTarget(time, callback);
        }
        bool RecordAimRemoval = false;
        int AimRemovals = 0;
        ZItemWeapon* GetRHandWeapon() const override { return Weapon; }
        ZMovementBase* GetActiveMovement() override { return Movement; }
        int32_t GetBoneControl(int) const override { return BoneControl; }
        Animation::ActiveAnimation* SetBoneFrameBlend(Animation::Header* header, float frame, float blend,
            bool reversed, unsigned int mode) override
        {
            ++SingleFrames; Header = header; Frame = frame; Blend = blend; Reverse = reversed; Mode = mode;
            return nullptr;
        }
        void SetDualFrame(Animation::Header* first, float firstFrame, Animation::Header* second,
            float secondFrame, float speed, float blend) override
        {
            ++DualFrames; Header = first; OtherHeader = second; Frame = firstFrame; OtherFrame = secondFrame;
            Speed = speed; Blend = blend;
        }
        void SetActiveUpperBody(float frame) override { ++UpperBodies; UpperFrame = frame; }
        bool StopAnimSound(bool fullBody, int sequence, bool force) override
        {
            ++SoundStops; SoundFullBody = fullBody; SoundSequence = sequence; ForceSoundStop = force;
            return true;
        }
        bool ControlsEnabled() override { return ControlsActive; }
        void UpdateCurrentLnkAction() override
        {
            ++DispatcherUpdates;
            if (DisableControlsDuringAction) ControlsActive = false;
        }
        void GetAnims() override { ++Remaps; }
        void CallBackAimInPosition() override
        {
            ++AimCallbacks;
            AimScheduledAtCallback = (m_Model->m_ActiveAnims[0].mode & 0x10802) == 0x10802;
        }
        void CallBackLnkActionTarget() override { ++LinkCallbacks; }
        Animation::Header* GetAimAnim(Animation::Header** recoil, uint32_t& flags) const override
        {
            if (!UseAimHeaders)
                return ZHitman3::GetAimAnim(recoil, flags);
            *recoil = AimRecoil;
            flags = AimFlags;
            return AimHold;
        }
        bool UseAimHeaders = false;
        Animation::Header* AimHold = nullptr;
        Animation::Header* AimRecoil = nullptr;
        uint32_t AimFlags = 0;
        bool FirstPerson = false;
        mutable int FirstPersonCameraQueries = 0;
        ZItemWeapon* Weapon = nullptr;
        CameraMovement* Movement = nullptr;
        int BoneControl = 0;
        int SingleFrames = 0;
        int DualFrames = 0;
        Animation::Header* Header = nullptr;
        Animation::Header* OtherHeader = nullptr;
        float Frame = 0.0f;
        float OtherFrame = 0.0f;
        float Blend = 0.0f;
        float Speed = 0.0f;
        bool Reverse = false;
        unsigned int Mode = 0;
        int UpperBodies = 0;
        float UpperFrame = 0.0f;
        int SoundStops = 0;
        bool SoundFullBody = false;
        int SoundSequence = -1;
        bool ForceSoundStop = false;
        bool ControlsActive = true;
        bool DisableControlsDuringAction = false;
        int DispatcherUpdates = 0;
        int Remaps = 0;
        int AimCallbacks = 0;
        bool AimScheduledAtCallback = false;
        int LinkCallbacks = 0;
    };

    class CameraQueue final : public ZLnkActionQueue
    {
    public:
        using ZLnkActionQueue::ZLnkActionQueue;
        bool CheckActionQueueForId(uint32_t id) override { ++Queries; return id == Blocked; }
        void AnimEnd(Animation::ActiveAnimation*) override { ++Ends; }
        uint32_t Blocked = 0;
        int Queries = 0;
        int Ends = 0;
    };

    class CameraMode final : public ZHM3CameraBase
    {
    public:
        using ZHM3CameraBase::ZHM3CameraBase;
        ZGEOM* CameraGeom() override { ++Queries; return Geom; }
        void Update() override {}
        void Deactivate() override { ++Deactivations; }
        void UpdateCameraPosition(ZMat3x3& matrix, ZVector3& position) override { Geom->GetRootTM(matrix, position); }
        ZGEOM* Geom = nullptr;
        int Queries = 0;
        int Deactivations = 0;
    };

    class TransitionFirstPerson final : public ZHM3Camera1stPerson
    {
    public:
        using ZHM3Camera1stPerson::ZHM3Camera1stPerson;
        void Activate() override
        {
            EXPECT_FALSE(m_bActive);
            m_pMainCamera->PushFOV(80.0f);
            m_bActive = true;
            ++Activations;
        }
        void Update() override {}
        void UpdateCameraPosition(ZMat3x3& matrix, ZVector3& position) override
        { matrix.Reset(); position.Reset(); }
        int Activations = 0;
    };

    class TransitionDraw final : public ZRenderDraw
    {
    public:
        IView* FindView(uint32_t) override { return nullptr; }
        void RemoveBaseGeom(ZBaseGeom*, bool) override {}
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override {}
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override { return nullptr; }
    };

    class TransitionWindow final : public ZRender
    {
    public:
        TransitionWindow() : ZRender(0, nullptr) {}
        ZRenderDrawBase* GetDrawBase() override { return Draw; }
        void Flip() override {}
        void DrawMouse(int) override {}
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
        ZRenderDrawBase* Draw = nullptr;
    };

    class CameraWeapon final : public ZItemWeapon
    {
    public:
        using ZItemWeapon::ZItemWeapon;
        ZItemTemplate* GetItemTemplate() override { return Template; }
        ZItemTemplate* Template = nullptr;
    };

    class AimTrackedGeom final : public ZIKLNKOBJ
    {
    public:
        using ZIKLNKOBJ::ZIKLNKOBJ;
        int32_t GetBoneNrFromId(uint8_t id) const override
        {
            EXPECT_EQ(id, 4);
            return 7;
        }
        bool GetIKBoneMatPos(int bone, ZMat3x3& matrix, ZVector3& position) const override
        {
            EXPECT_EQ(bone, 7);
            matrix.Reset();
            position = ZVector3(1.0f, 2.0f, 3.0f);
            return HaveBone;
        }
        void GetFocusMatPos(float* matrix, float* position) const override
        {
            mreset(matrix);
            vset(position, 10.0f, 20.0f, 30.0f);
        }
        bool HaveBone = true;
    };

    class AimRecoilTemplate final : public ZHM3ItemTemplateWeapon
    {
    public:
        using ZHM3ItemTemplateWeapon::ZHM3ItemTemplateWeapon;
        float GetRecoil() override { return 3.0f; }
    };

    class SequenceCameraGeom final : public ZCAMERA
    {
    public:
        using ZCAMERA::ZCAMERA;
        void AddAlwaysDrawGeom(const ZBaseGeom* geom) override { Added = geom; }
        bool RemoveAlwaysDrawGeom(const ZBaseGeom* geom) override { Removed = geom; return true; }
        const ZBaseGeom* Added = nullptr;
        const ZBaseGeom* Removed = nullptr;
    };

    class SequencePositionalCamera final : public ZHM3CameraPositional
    {
    public:
        using ZHM3CameraPositional::ZHM3CameraPositional;
        void Activate() override { ++Activations; SequenceAtActivation = m_pMainCamera->m_dwSnapFlags; }
        void Deactivate() override {}
        void UpdateCameraPosition(ZMat3x3& matrix, ZVector3& position) override { matrix.Reset(); position.Reset(); }
        int Activations = 0;
        uint32_t SequenceAtActivation = 0;
    };

    class CameraTargetStream final : public ISerializerStream
    {
    public:
        explicit CameraTargetStream(bool saving) : ISerializerStream(TYPE_Tags, CONTENT_SavedGame), Saving(saving) {}
        ~CameraTargetStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int* count) override { Transfer(*count); }
        void ExchangeRaw(ZToken, void* data, unsigned int size) override { TransferBytes(data, size); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override
        {
            CallbackProperty = name && std::strcmp(name, "lCallBackId") == 0;
            return ZToken::Void;
        }
        void BeginArray(ZToken, unsigned int) override {}
        void EndArray() override {}
        void ExchangeHeader(ZToken, EPropertyType) override {}
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double& value) override { Transfer(value); }
        void ExchangeData(float& value) override { Transfer(value); }
        void ExchangeData(uint8_t& value) override { Transfer(value); }
        void ExchangeData(int8_t& value) override { Transfer(value); }
        void ExchangeData(uint16_t& value) override { Transfer(value); }
        void ExchangeData(int16_t& value) override { Transfer(value); }
        void ExchangeData(uint32_t& value) override { Transfer(value); }
        void ExchangeData(int32_t& value) override
        {
            Transfer(value);
            if (CallbackProperty) { CallbackId = value; ++CallbackProperties; }
        }
        void ExchangeData(bool& value) override { Transfer(value); }
        template <typename T> void Transfer(T& value) { TransferBytes(&value, sizeof(value)); }
        void TransferBytes(void* data, size_t size)
        {
            if (Saving)
            {
                const auto* bytes = static_cast<const uint8_t*>(data);
                Bytes.insert(Bytes.end(), bytes, bytes + size);
            }
            else
            {
                ASSERT_LE(Offset + size, Bytes.size());
                std::memcpy(data, &Bytes[Offset], size);
                Offset += size;
            }
        }
        bool Saving;
        bool CallbackProperty = false;
        int32_t CallbackId = -1;
        int CallbackProperties = 0;
        stlp::vector<uint8_t> Bytes;
        size_t Offset = 0;
    };

    class ZHitman3CameraAnimationTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDelete = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName; PreviousBase = g_pBaseGeom;
            PreviousGame = g_pGameData; PreviousInput = SysInput::instance; PreviousActions = Action::instance;
            for (auto& resolver : ZMessageResolver::GetResolvers()) Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 3072;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().DeltaFrameTime = 0.25f;
            SysInterface().m_bUseGameController = false;
            SysInterface().m_pSoundDll = nullptr;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                CameraSavedValue<bool> saved(CConfiguration::m_bInitConfig);
                CConfiguration::m_bInitConfig = false;
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            Input = ZUniMemory::New<CameraInput>(); SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1); Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 0x20000, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Game->m_OSD = nullptr;
            Player = Geom<CameraPlayer>("Ground");
            OriginalModel = Player->m_Model;
            Player->m_pBoneModify = ZUniMemory::New<ZBoneModifyBase>(1);
            Queue = ZUniMemory::New<CameraQueue>(Player);
            Player->m_pActionDispatcher = Queue;
            Movement = ZUniMemory::New<CameraMovement>(Player, 3);
            Player->Movement = Movement;
            Player->m_pActiveMovement = Movement;
            Player->m_CurrentStatus = 0;
            Player->m_CurrentStatusExtended = 0;
            Player->m_lHighestMovementType = 0;
            Player->m_fMovementSpeedPrc = 0.6f;
            Player->m_pRemLastAnim = nullptr;
            Player->m_fLastAnimPrc = 0.0f;
            Player->m_pLastUseAnims[0] = Player->m_pLastUseAnims[1] = nullptr;
            Player->m_bPlayedReverse = false;
            Player->m_bAnimSoundStartet = false;
            Player->m_bControlGotDisabled = false;
            Player->m_fPelvisBobPhase = 0.0f;
            Player->m_fPelvisBobAmplitude = 0.0f;
            Player->m_fPelvisUpDown = ZVector3(-35.0f, -10.0f, 4.0f);
            EngineData().m_pRoot = Geom<CameraAnimationRoom>("CameraTestRoot");
            Camera = ZUniMemory::New<ZHM3Camera>();
            Camera->InitBaseConRout(&ZHM3Camera::ZHM3Camera_Producer.m_Data);
            Camera->m_pBaseGeom = Geom<ZGROUP>("Camera");
            Player->m_pCameraControl = Camera;
            SubCamera = ZUniMemory::New<CameraMode>(Camera);
            SubCamera->Geom = Camera->m_pBaseGeom;
            Camera->m_pActiveSubCamera = SubCamera;
            Matrix.Reset(); NewMatrix.Reset();
            Header.m_Frames = 101;
            Header.m_BlendFrames = 5.0f;
            Header.m_Mask = 0;
            Movement->Headers[0] = &Header;
        }

        void TearDown() override
        {
            Player->m_Model = OriginalModel;
            Player->m_pActiveMovement = nullptr;
            Player->m_lHighestMovementType = 0;
            ZUniMemory::Delete(Movement);
            ZUniMemory::Delete(SubCamera);
            Camera->m_pBaseGeom = nullptr;
            ZUniMemory::Delete(Camera);
            auto* consoleStrafe = static_cast<ZHitman3ControlConsoleStrafe*>(Player->m_pControlConsoleStrafe);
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
            EngineData().m_pRoot = nullptr;
            ZUniMemory::Delete(Game); g_pGameData = PreviousGame;
            ZUniMemory::Delete(Actions); Action::instance = PreviousActions;
            ZUniMemory::Delete(Input); SysInput::instance = PreviousInput;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDelete;
            g_pGeomName = PreviousName; g_pBaseGeom = PreviousBase;
        }

        template <typename T> T* Geom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset(); base->m_vPos.Reset();
            Geoms[GeomCount++] = geom;
            return geom;
        }
        void Calculate()
        {
            Player->CalcBonesFromMotion(Matrix, Position, NewMatrix, NewPosition);
        }
        void RememberHeaders()
        {
            Player->m_pLastUseAnims[0] = reinterpret_cast<int*>(Movement->Headers[0]);
            Player->m_pLastUseAnims[1] = reinterpret_cast<int*>(Movement->Headers[1]);
        }
        void InstallModel(Animation::Model& model, ZBone* bones, ZHumanState& state)
        {
            Player->m_Model = &model;
            model.m_Bones = bones;
            model.m_State = &state;
            model.m_ScaleInfo.m_HipScale = 2.0f;
            bones[0]._Mat.Reset(); bones[0]._Pos = ZVector3(10.0f, 20.0f, 30.0f);
            Camera->m_pBaseGeom->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
            Player->FirstPerson = true;
        }

        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDelete = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
        SysInput::ZInterface* PreviousInput = nullptr;
        ZActionManager* PreviousActions = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        CConfiguration* Configuration = nullptr;
        CameraInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        ZHM3GameData* Game = nullptr;
        CameraPlayer* Player = nullptr;
        Animation::Model* OriginalModel = nullptr;
        CameraQueue* Queue = nullptr;
        CameraMovement* Movement = nullptr;
        ZHM3Camera* Camera = nullptr;
        CameraMode* SubCamera = nullptr;
        ZGEOM* Geoms[16]{};
        int GeomCount = 0;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<SavedResolver> Resolvers;
        CameraMaterials MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        CameraSavedValue<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        CameraSavedValue<int32_t> SavedDecalLookup{lDecalLookup};
                CameraSavedValue<TScenePropertyID> SavedContact{ZIKLNKOBJ::ContactDepris};
        CameraSavedValue<TAudioPropertyID> SavedContactSound{ZLNKWHANDS::m_MaterialProperty_SoundContact};
        CameraSavedValue<TAudioPropertyID> SavedSoundMaterial{ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        CameraSavedValue<ZMSGID> SavedCutSequenceEnd{ZLNKWHANDS::s_msgCutSequenceEnd};
        CameraSavedValue<bool> SavedStaticAnims{ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        CameraSavedValue<ZHM3Camera*> SavedMainCamera{ZHM3CameraBase::m_pMainCamera};
        ZMat3x3 Matrix;
        ZMat3x3 NewMatrix;
        ZVector3 Position;
        ZVector3 NewPosition;
        Animation::Header Header{};
    };

    class FirstPersonBonePrims final : public ZPrimControlWintel
    {
    public:
        FirstPersonBonePrims() : ZPrimControlWintel(false)
        {
            std::memset(Lookup, 0xFF, sizeof(Lookup));
            for (int i = 0; i < 8; ++i)
            {
                Bind[i]._Mat.Reset();
                Bind[i]._Pos.Reset();
                Conversion[i].Reset();
            }
            Lookup[Pelvis] = 1; Lookup[Spine0] = 2;
            Lookup[Spine1] = 3; Lookup[Spine2] = 4; Lookup[Neck] = 5;
        }
        const float* GetGlobalPrimBones(uint32_t prim) override
        { EXPECT_EQ(prim, 0x41u); ++BindQueries; return Bind[0]._Mat; }
        const float* GetLocalPrimBonesQuats(uint32_t) override { return nullptr; }
        const ZBoneConstraintsHeader* GetBoneConstraints(uint32_t) override { return nullptr; }
        const float* GetConvBones(uint32_t) override { return Conversion[0]; }
        const uint8_t* GetBoneIdToIndexLookup(uint32_t) override { return Lookup; }
        const SBoneDefinition* GetBoneDefinitions(uint32_t) override { return Definitions; }
        ZBone Bind[8]{};
        ZMat3x3 Conversion[8];
        uint8_t Lookup[256];
        SBoneDefinition Definitions[8]{};
        int BindQueries = 0;
    };

    class FirstPersonBoneLeafEntry final : public ZRenderEntryGeom
    {
    public:
        FirstPersonBoneLeafEntry() : ZRenderEntryGeom({nullptr, nullptr, 0}) {}
        void Update() override
        {
            ++Updates;
            PackedTranslationAtUpdate = ZVector3(Packet[63], Packet[67], Packet[71]);
        }
        const float* Packet = nullptr;
        int Updates = 0;
        ZVector3 PackedTranslationAtUpdate{0.0f};
    };

    class FirstPersonBoneLifecycleTest : public ZHitman3CameraAnimationTest
    {
    protected:
        void SetUp() override
        {
            ZHitman3CameraAnimationTest::SetUp();
            SysInterface().WindowFirst = nullptr;
            Game->m_apPlayerIndex[0] = Player;
            Player->FirstPerson = false;
            ZBoneModifyBase::AnimDone();
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Prims = ZUniMemory::New<FirstPersonBonePrims>();
            Render->m_pPrimControl = Prims;
            g_pRenderDll = Render;
            Draw = ZUniMemory::New<TransitionDraw>();
            Window = ZUniMemory::New<TransitionWindow>();
            Window->Draw = Draw;
            SysInterface().WindowFirst = Window;
            Entry = ZUniMemory::New<ZRenderEntryBones>(ZRenderEntryGeomCreateInfo{nullptr, nullptr, 0});
            Entry->m_pBaseGeom = Player->BaseGeom();
            Entry->m_lPrimId = 0x41;
            Entry->m_lNumAllocatedBones = 8;
            Entry->m_pBoneData = static_cast<char*>(ZUniMemory::Allocate(144 + 96 * 8, RENDERCPU_MEM));
            std::memset(Entry->m_pBoneData, 0, 144 + 96 * 8);
            Entry->m_ObjectToWorldMatrix.m0.Reset();
            Entry->m_ObjectToWorldMatrix.p0 = ZVector3(1000.0f, 2000.0f, 3000.0f);
            Player->BaseGeom()->m_lPrim = 0x41;
            Player->BaseGeom()->m_lDrawId = 1;
            Player->m_pBoneModify->m_lNumActiveBones = 8;
            Draw->m_apRenderEntryLookup[1] = Entry;
            Player->m_Model = &Model;
            Model.m_Bones = const_cast<ZBone*>(Entry->GetBones());
            Model.m_BoneCount = 8;
            Model.m_Parent = Parents;
            Model.m_BoneIdToIndexLookup = Prims->Lookup;
            Model.m_State = &State;
            Model.m_Poses.m_PoseIdx = 0;
            Model.m_FaceAnimated = false;
            Model.m_Valid = true;
            Bones = Model.m_Bones;
            FreshAnimation();
        }
        void TearDown() override
        {
            Player->FirstPerson = false;
            ZBoneModifyBase::AnimDone();
            Game->m_apPlayerIndex[0] = nullptr;
            Player->BaseGeom()->m_lDrawId = 0;
            Draw->m_apRenderEntryLookup[1] = Draw->m_apRenderEntryLookup[2] = nullptr;
            if (LeafEntry) ZUniMemory::Delete(LeafEntry);
            Entry->m_pBaseGeom = nullptr;
            ZUniMemory::Delete(Entry);
            Model.m_Bones = nullptr;
            Player->m_Model = OriginalModel;
            SysInterface().WindowFirst = nullptr;
            ZUniMemory::Delete(Window);
            ZUniMemory::Delete(Draw);
            Render->m_pPrimControl = nullptr;
            ZUniMemory::Delete(Prims);
            ZUniMemory::Delete(Render);
            g_pRenderDll = SavedRender.Previous;
            ZHitman3CameraAnimationTest::TearDown();
        }
        void FreshAnimation(float pelvisX = 10.0f, const ZQuat& pelvisRotation = ZQuat{},
            const ZQuat& spineRotation = ZQuat{})
        {
            for (int i = 0; i < 8; ++i)
            {
                Bones[i]._Mat.Reset();
                Bones[i]._Pos.Reset();
                if (i) Bones[i]._Quat = ZQuat{0.0f, 0.0f, 0.0f, 1.0f};
            }
            Bones[1]._Quat = pelvisRotation;
            Bones[4]._Quat = spineRotation;
            Bones[1]._Pos = ZVector3(pelvisX, 20.0f, 30.0f);
            Bones[2]._Pos = Bones[3]._Pos = Bones[4]._Pos = ZVector3(0.0f, 10.0f, 0.0f);
            Bones[5]._Pos = ZVector3(2.0f, 4.0f, 6.0f);
            Bones[6]._Pos = ZVector3(-2.0f, -4.0f, -6.0f);
            Bones[7]._Pos = ZVector3(3.0f, 1.0f, 2.0f);
            Model.ModelSpaceBones();
            State.m_Floats[3] = 100.0f;
            State.m_Floats[4] = 200.0f;
            State.m_Floats[5] = 300.0f;
            Model.m_PelvisPlacement.m_Pos = Bones[4]._Pos;
        }
        void ExpectPosition(int bone, const ZVector3& expected)
        {
            SCOPED_TRACE(bone);
            EXPECT_NEAR(Bones[bone]._Pos.x, expected.x, 0.0001f);
            EXPECT_NEAR(Bones[bone]._Pos.y, expected.y, 0.0001f);
            EXPECT_NEAR(Bones[bone]._Pos.z, expected.z, 0.0001f);
        }
        void ExpectSkeleton(const ZBone* expected)
        {
            for (int i = 0; i < 8; ++i)
            {
                ExpectPosition(i, expected[i]._Pos);
                for (int j = 0; j < 9; ++j)
                    EXPECT_NEAR(Bones[i]._Mat.data[j], expected[i]._Mat.data[j], 0.0001f);
            }
        }
        void AttachLeaf()
        {
            auto* leaf = Geom<ZSTDOBJ>("FirstPersonBoneAttachment");
            leaf->BaseGeom()->m_lControl = 0;
            leaf->BaseGeom()->m_lPrim = 0x42;
            leaf->BaseGeom()->m_lDrawId = 2;
            LeafEntry = ZUniMemory::New<FirstPersonBoneLeafEntry>();
            LeafEntry->m_pBaseGeom = leaf->BaseGeom();
            LeafEntry->Packet = reinterpret_cast<const float*>(Entry->m_pBoneData + 144);
            Draw->m_apRenderEntryLookup[2] = LeafEntry;
            ZMat3x3 offset;
            offset.Reset();
            ZVector3 position(0.0f);
            ASSERT_TRUE(Player->m_pBoneModify->AttachBaseGeomToBone(leaf->BaseGeom(), Neck, offset, position));
        }
        CameraSavedValue<ZRenderBaseDll*> SavedRender{g_pRenderDll};
        Animation::Model Model;
        ZHumanState State;
        uint8_t Parents[8]{0, 0, 1, 2, 3, 4, 1, 5};
        ZBone* Bones = nullptr;
        ZRenderBaseDll* Render = nullptr;
        FirstPersonBonePrims* Prims = nullptr;
        TransitionDraw* Draw = nullptr;
        TransitionWindow* Window = nullptr;
        ZRenderEntryBones* Entry = nullptr;
        FirstPersonBoneLeafEntry* LeafEntry = nullptr;
    };

    TEST_F(FirstPersonBoneLifecycleTest, InactiveStateRejectsBothConversionsWithoutMutatingNonFpsSkeleton)
    {
        ZBone before[8];
        std::memcpy(before, Bones, sizeof(before));
        ZBoneModifyBase::UpdateFirstPersonBones(Window, true);
        ZBoneModifyBase::UpdateFirstPersonBones(Window, false);
        EXPECT_EQ(std::memcmp(before, Bones, sizeof(before)), 0);
        EXPECT_EQ(Prims->BindQueries, 0);
    }

    TEST_F(FirstPersonBoneLifecycleTest, PrepareUsesNativePelvisAnchorSpineWeightsAndDescendantTranslation)
    {
        Player->FirstPerson = true;
        ZBoneModifyBase::AnimDone();
        ExpectPosition(1, ZVector3(10.0f, 20.0f, 30.0f));
        ExpectPosition(2, ZVector3(10.0f, 26.0f, 30.0f));
        ExpectPosition(3, ZVector3(110.0f, 220.0f, 330.0f));
        ExpectPosition(4, ZVector3(110.0f, 220.0f, 330.0f));
        ExpectPosition(5, ZVector3(112.0f, 224.0f, 336.0f));
        ExpectPosition(6, ZVector3(8.0f, 16.0f, 24.0f));
        ExpectPosition(7, ZVector3(115.0f, 225.0f, 338.0f));
    }

    TEST_F(FirstPersonBoneLifecycleTest, PelvisAnchorIsProjectedThroughItsNonidentityModelRotation)
    {
        FreshAnimation(10.0f, ZQuat{0.0f, 0.7071067812f, 0.0f, 0.7071067812f});
        Player->FirstPerson = true;
        ZBoneModifyBase::AnimDone();
        ExpectPosition(4, ZVector3(310.0f, 220.0f, -70.0f));
        ExpectPosition(5, ZVector3(316.0f, 224.0f, -72.0f));
        ExpectPosition(6, ZVector3(4.0f, 16.0f, 32.0f));
    }

    TEST_F(FirstPersonBoneLifecycleTest, AttachedPoseQueryRestoresTiltedFpsSkeletonBeforeReadingBone)
    {
        AttachLeaf();
        auto* attached = LeafEntry->m_pBaseGeom;
        FreshAnimation(10.0f, ZQuat{}, ZQuat{0.0f, 0.7071067812f, 0.0f, 0.7071067812f});
        ZBone original[8];
        std::memcpy(original, Bones, sizeof(original));
        ZMat3x3 expectedMatrix;
        ZVector3 expectedPosition;
        Player->m_pBoneModify->GetBoneMatPos(expectedMatrix, expectedPosition, Neck, Player);
        Player->FirstPerson = true;
        ZBoneModifyBase::AnimDone();
        ZMat3x3 preparedMatrix;
        ZVector3 preparedPosition;
        Player->m_pBoneModify->GetBoneMatPos(preparedMatrix, preparedPosition, Neck, Player);
        EXPECT_NE(preparedPosition, expectedPosition);
        EXPECT_NE(preparedMatrix, expectedMatrix);

        ZMat3x3 matrix;
        ZVector3 position;
        ASSERT_TRUE(Player->m_pBoneModify->FindAttachedGeomMatPos(matrix, position, attached, Player));

        ExpectSkeleton(original);
        for (int i = 0; i < 9; ++i)
            EXPECT_NEAR(matrix.data[i], expectedMatrix.data[i], 0.0001f);
        EXPECT_NEAR(position.x, expectedPosition.x, 0.0001f);
        EXPECT_NEAR(position.y, expectedPosition.y, 0.0001f);
        EXPECT_NEAR(position.z, expectedPosition.z, 0.0001f);
        const int updates = LeafEntry->Updates;
        ASSERT_TRUE(Player->m_pBoneModify->FindAttachedGeomMatPos(matrix, position, attached, Player));
        EXPECT_EQ(LeafEntry->Updates, updates);
    }

    TEST_F(FirstPersonBoneLifecycleTest, UnmatchedAndNonFpsAttachmentQueriesDoNotRestorePreparedSkeleton)
    {
        AttachLeaf();
        FreshAnimation(10.0f, ZQuat{}, ZQuat{0.0f, 0.7071067812f, 0.0f, 0.7071067812f});
        Player->FirstPerson = true;
        ZBoneModifyBase::AnimDone();
        ZBone prepared[8];
        std::memcpy(prepared, Bones, sizeof(prepared));
        ZMat3x3 matrix;
        ZVector3 position;
        auto* unrelated = Geom<ZSTDOBJ>("UnattachedFpsQuery");
        EXPECT_FALSE(Player->m_pBoneModify->FindAttachedGeomMatPos(matrix, position, unrelated->BaseGeom(), Player));
        ExpectSkeleton(prepared);
        Player->FirstPerson = false;
        EXPECT_TRUE(Player->m_pBoneModify->FindAttachedGeomMatPos(matrix, position, LeafEntry->m_pBaseGeom, Player));
        ExpectSkeleton(prepared);
    }

    TEST_F(FirstPersonBoneLifecycleTest, SpineQuaternionOutsideNativeBandIsFlattenedThenRestored)
    {
        FreshAnimation(10.0f, ZQuat{}, ZQuat{0.0f, 0.7071067812f, 0.0f, 0.7071067812f});
        ZBone original[8];
        std::memcpy(original, Bones, sizeof(original));
        Player->FirstPerson = true;
        ZBoneModifyBase::AnimDone();
        ZMat3x3 identity;
        identity.Reset();
        for (int i = 0; i < 9; ++i)
            EXPECT_NEAR(Bones[4]._Mat.data[i], identity.data[i], 0.0001f);
        ZBoneModifyBase::UpdateFirstPersonBones(Window, true);
        ExpectSkeleton(original);
    }

    TEST_F(FirstPersonBoneLifecycleTest, SpineQuaternionInsideNativeBandIsSoftenedRatherThanFlattened)
    {
        FreshAnimation(10.0f, ZQuat{}, ZQuat{0.0f, 0.0998749218f, 0.0f, 0.995f});
        ZBone original[8];
        std::memcpy(original, Bones, sizeof(original));
        Player->FirstPerson = true;
        ZBoneModifyBase::AnimDone();
        // At w=.995 the native weight is .5: the prepared matrix has half the rotation.
        EXPECT_NEAR(Bones[4]._Mat.data[0], 0.0998749218f, 0.0001f);
        EXPECT_NEAR(Bones[4]._Mat.data[2], 0.995f, 0.0001f);
        EXPECT_NEAR(Bones[4]._Mat.data[6], 0.995f, 0.0001f);
        EXPECT_NEAR(Bones[4]._Mat.data[8], -0.0998749218f, 0.0001f);
        ZBoneModifyBase::UpdateFirstPersonBones(Window, true);
        ExpectSkeleton(original);
    }

    TEST_F(FirstPersonBoneLifecycleTest, RestoreReturnsFullSkeletonAndRepeatedRequestsAreIdempotent)
    {
        ZBone original[8];
        std::memcpy(original, Bones, sizeof(original));
        Player->FirstPerson = true;
        ZBoneModifyBase::AnimDone();
        ZBone prepared[8];
        std::memcpy(prepared, Bones, sizeof(prepared));
        ZBoneModifyBase::UpdateFirstPersonBones(Window, false);
        EXPECT_EQ(std::memcmp(prepared, Bones, sizeof(prepared)), 0);
        ZBoneModifyBase::UpdateFirstPersonBones(Window, true);
        ExpectSkeleton(original);
        const int queries = Prims->BindQueries;
        ZBoneModifyBase::UpdateFirstPersonBones(Window, true);
        ExpectSkeleton(original);
        EXPECT_EQ(Prims->BindQueries, queries);
    }

    TEST_F(FirstPersonBoneLifecycleTest, NewAnimationFrameReplacesSavedPositionsAndNonFpsFrameInvalidatesCache)
    {
        Player->FirstPerson = true;
        ZBoneModifyBase::AnimDone();
        FreshAnimation(40.0f);
        ZBone secondFrame[8];
        std::memcpy(secondFrame, Bones, sizeof(secondFrame));
        ZBoneModifyBase::AnimDone();
        ExpectPosition(4, ZVector3(140.0f, 220.0f, 330.0f));
        ZBoneModifyBase::UpdateFirstPersonBones(Window, true);
        ExpectSkeleton(secondFrame);
        Player->FirstPerson = false;
        ZBoneModifyBase::AnimDone();
        ZBoneModifyBase::UpdateFirstPersonBones(Window, false);
        ZBoneModifyBase::UpdateFirstPersonBones(Window, true);
        ExpectSkeleton(secondFrame);
    }

    TEST_F(FirstPersonBoneLifecycleTest, PacksDeformationsBeforeUpdatingAttachmentThroughRenderedOwner)
    {
        Prims->Bind[5]._Pos = ZVector3(2.0f, 3.0f, 4.0f);
        AttachLeaf();
        Player->FirstPerson = true;
        ZBoneModifyBase::AnimDone();
        const float* packet = reinterpret_cast<const float*>(Entry->m_pBoneData + 144) + 12 * 5;
        const float expected[12]{1, 0, 0, 110, 0, 1, 0, 221, 0, 0, 1, 332};
        for (int i = 0; i < 12; ++i) EXPECT_NEAR(packet[i], expected[i], 0.0001f);
        EXPECT_EQ(LeafEntry->Updates, 1);
        EXPECT_EQ(LeafEntry->PackedTranslationAtUpdate, ZVector3(110.0f, 221.0f, 332.0f));
        EXPECT_EQ(LeafEntry->m_ObjectToWorldMatrix.p0, ZVector3(1112.0f, 2224.0f, 3336.0f));
        ZBoneModifyBase::UpdateFirstPersonBones(Window, true);
        EXPECT_EQ(LeafEntry->Updates, 2);
        EXPECT_EQ(LeafEntry->m_ObjectToWorldMatrix.p0, ZVector3(1012.0f, 2054.0f, 3036.0f));
    }

    TEST_F(FirstPersonBoneLifecycleTest, DeformationPackingPreservesLogicalRowsAndRotatedBindTranslation)
    {
        Prims->Bind[5]._Mat = ZMat3x3(1, 0, 0, 0, 1, 0, 0, 0, -1);
        Prims->Bind[5]._Pos = ZVector3(2.0f, 3.0f, 4.0f);
        Player->FirstPerson = true;
        ZBoneModifyBase::AnimDone();
        const float* packet = reinterpret_cast<const float*>(Entry->m_pBoneData + 144) + 12 * 5;
        const float expected[12]{0, 0, -1, 116, 0, 1, 0, 221, 1, 0, 0, 334};
        for (int i = 0; i < 12; ++i) EXPECT_NEAR(packet[i], expected[i], 0.0001f);
    }

    TEST_F(FirstPersonBoneLifecycleTest, RendererCompletionInvalidatesCacheOnlyAfterActualAnimation)
    {
        Player->FirstPerson = true;
        ZBoneModifyBase::AnimDone();
        FreshAnimation();
        Player->FirstPerson = false;
        Model.m_State = nullptr;
        Model.m_Animated = true;
        Animation::ZBlendBone blend[8]{};
        for (int i = 0; i < 8; ++i)
        {
            blend[i].m_Quat = ZQuat{};
            blend[i].m_Pos = ZVector3(0.0f);
            blend[i].m_Blend = 0.0f;
            blend[i].m_MagicNr = 0;
        }
        Model.m_BlendBones = blend;
        ZRenderEntryGeom* item = Entry;
        ZStackArray<ELEMENTS_IN_RENDER_ENTRY_LIST_COUNT, ZRenderEntryGeom*>::iterator it{&item};
        const int queries = Player->FirstPersonCameraQueries;
        Draw->UpdateBoneModifiersListIK_IMPL(&it);
        EXPECT_EQ(Player->FirstPersonCameraQueries, queries + 1);
        ZBone completed[8];
        std::memcpy(completed, Bones, sizeof(completed));
        ZBoneModifyBase::UpdateFirstPersonBones(Window, true);
        EXPECT_EQ(std::memcmp(completed, Bones, sizeof(completed)), 0);
        Model.m_Animated = false;
        Draw->UpdateBoneModifiersListIK_IMPL(&it);
        EXPECT_EQ(Player->FirstPersonCameraQueries, queries + 1);
        Model.m_BlendBones = nullptr;
        Model.m_State = &State;
    }

    TEST_F(ZHitman3CameraAnimationTest, AimUpdateUsesStoredWorldPointOnceAndSchedulesHoldBeforeCallback)
    {
        Animation::Header hold{};
        hold.m_Frames = 2;
        Player->UseAimHeaders = true;
        Player->AimHold = &hold;
        // PC GetLocalPoint intentionally skips parentless roots; exercise a placed child.
        Player->BaseGeom()->SetParent(EngineData().m_pRoot->BaseGeom());
        Player->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, -50.0f);
        Player->m_Model->m_Targets[3].m_Data[4] = 9.0f;
        Player->m_Model->m_Targets[1].m_Data[5] = 7.0f;
        Player->SetAimTarget(ZVector3(10.0f, 20.0f, 300.0f), 0.25f,
            ZHM3WeaponsControl::GetAimCallback());
        SysInterface().FrameTime.secs += 256;

        EXPECT_TRUE(Player->UpdateAimTarget());

        EXPECT_EQ(Player->m_AimTarget.m_vTarget, ZVector3(110.0f, 220.0f, 250.0f));
        EXPECT_EQ(Player->m_Model->m_Targets[1].m_Pos2, Player->m_AimTarget.m_vTarget);
        EXPECT_EQ(Player->m_pBoneModify->m_vAimTarget, ZVector3(10.0f, 20.0f, 300.0f));
        EXPECT_FLOAT_EQ(Player->m_pBoneModify->m_fAimTimePrc, 1.0f);
        const auto& animation = Player->m_Model->m_ActiveAnims[0];
        EXPECT_EQ(animation.header, &hold);
        EXPECT_EQ(animation.mode, 0x10802);
        EXPECT_FLOAT_EQ(animation.frame, 0.0f);
        EXPECT_FLOAT_EQ(animation.blend, 6.25f);
        EXPECT_FLOAT_EQ(Player->m_Model->m_Targets[3].m_Data[4], 0.0f);
        EXPECT_FLOAT_EQ(Player->m_Model->m_Targets[1].m_Data[5], 0.0f);
        EXPECT_EQ(Player->m_Model->m_AimDir, ZVector3(0.0f, 0.0f, -1.0f));
        EXPECT_EQ(Player->AimCallbacks, 1);
        EXPECT_TRUE(Player->AimScheduledAtCallback);
        EXPECT_EQ(Player->m_AimTarget.GetCallBack(), nullptr);
        Player->UpdateAimTarget();
        EXPECT_EQ(Player->AimCallbacks, 1);
    }

    TEST_F(ZHitman3CameraAnimationTest, AimUpdateDecaysRecoilAndSamplesItsAnimationBackToHold)
    {
        Animation::Header hold{}, recoil{};
        hold.m_Frames = 2;
        recoil.m_Frames = 6;
        auto* itemTemplate = Geom<AimRecoilTemplate>("AimRecoilTemplate");
        auto* weapon = Geom<CameraWeapon>("AimWeapon");
        weapon->Template = itemTemplate;
        Player->Weapon = weapon;
        Player->UseAimHeaders = true;
        Player->AimHold = &hold;
        Player->AimRecoil = &recoil;
        Player->AimFlags = 0x800000u;
        Player->m_fRecoil = 1.0f;
        Player->SetAimTarget(ZVector3(0.0f, 100.0f, 500.0f), 0.2f, ZIKCALLBACK{});
        SysInterface().DeltaFrameTime = 0.04f;

        Player->UpdateAimTarget();

        auto& animation = Player->m_Model->m_ActiveAnims[0];
        EXPECT_FLOAT_EQ(Player->m_fRecoil, 0.8f);
        EXPECT_EQ(animation.header, &recoil);
        EXPECT_NEAR(animation.frame, 1.0f, 0.00001f);
        EXPECT_EQ(animation.mode, 0x810802);
        EXPECT_NEAR(Player->m_Model->m_Targets[1].m_Data[4], 0.3f, 0.00001f);
        EXPECT_EQ(weapon->m_vTarget, Player->m_AimTarget.m_vTarget);
        // The old recoil header occupies slot zero: PC selects the first free/hold slot.
        Player->UpdateAimTarget();
        EXPECT_EQ(Player->m_Model->m_ActiveAnims[1].header, &recoil);
        EXPECT_NEAR(Player->m_Model->m_ActiveAnims[1].frame, 2.0f, 0.00001f);
        SysInterface().DeltaFrameTime = 1.0f;
        Player->UpdateAimTarget();
        EXPECT_FLOAT_EQ(Player->m_fRecoil, 0.0f);
        EXPECT_EQ(Player->m_Model->m_ActiveAnims[2].header, &hold);
        EXPECT_FLOAT_EQ(Player->m_Model->m_ActiveAnims[2].frame, 0.0f);
    }

    TEST_F(ZHitman3CameraAnimationTest, AimUpdateTracksBoneOrFocusAndAppliesNativeParentSpaceSway)
    {
        auto* parent = Geom<ZGROUP>("AimTargetParent");
        parent->BaseGeom()->m_vPos = ZVector3(100.0f, 0.0f, 0.0f);
        auto* target = Geom<AimTrackedGeom>("AimTarget");
        target->BaseGeom()->SetParent(parent->BaseGeom());
        target->BaseGeom()->m_vPos = ZVector3(4.0f, 5.0f, 6.0f);
        Player->m_AimTarget.SetBoneId(4);
        Player->m_AimTarget.SetMatPosGeom(nullptr, nullptr, target->GetRef());
        Player->m_AimTarget.Enable(true);
        SysInterface().FrameTime.secs = 0;
        Player->UpdateAimTarget();
        EXPECT_EQ(Player->m_pBoneModify->m_vAimTarget, ZVector3(115.0f, 17.0f, 9.0f));
        target->HaveBone = false;
        Player->UpdateAimTarget();
        EXPECT_EQ(Player->m_pBoneModify->m_vAimTarget, ZVector3(124.0f, 65.0f, 36.0f));
    }

    TEST_F(ZHitman3CameraAnimationTest, AimUpdateWithoutRecoilHeaderDecaysAndClampsBelowPointOne)
    {
        Animation::Header hold{};
        hold.m_Frames = 2;
        Player->UseAimHeaders = true;
        Player->AimHold = &hold;
        Player->m_fRecoil = 1.0f;
        Player->SetAimTarget(ZVector3(0.0f, 100.0f, 500.0f), 0.2f, ZIKCALLBACK{});
        SysInterface().DeltaFrameTime = 0.01f;
        Player->UpdateAimTarget();
        EXPECT_NEAR(Player->m_fRecoil, 0.76f, 0.00001f);
        EXPECT_EQ(Player->m_Model->m_ActiveAnims[0].header, &hold);
        Player->m_fRecoil = 0.11f;
        Player->UpdateAimTarget();
        EXPECT_FLOAT_EQ(Player->m_fRecoil, 0.0f);
    }

    TEST_F(ZHitman3CameraAnimationTest, AimUpdatePublishesRawFirstPersonModeAndHonoursCameraDirectionFlag)
    {
        Animation::Header hold{};
        hold.m_Frames = 2;
        Player->UseAimHeaders = true;
        Player->AimHold = &hold;
        Player->AimFlags = 0x2000000u;
        Player->FirstPerson = true;
        Player->m_Model->m_AimDir = ZVector3(4.0f, 5.0f, 6.0f);
        Player->SetAimTarget(ZVector3(0.0f, 100.0f, 500.0f), 0.2f, ZIKCALLBACK{});
        Player->UpdateAimTarget();
        uint32_t mode = 0;
        std::memcpy(&mode, &Player->m_Model->m_Targets[1].m_Data[3], sizeof(mode));
        EXPECT_EQ(mode, 2u);
        EXPECT_EQ(Player->m_Model->m_AimDir, ZVector3(4.0f, 5.0f, 6.0f));
        Player->FirstPerson = false;
        Player->UpdateAimTarget();
        std::memcpy(&mode, &Player->m_Model->m_Targets[1].m_Data[3], sizeof(mode));
        EXPECT_EQ(mode, 0u);
    }

    TEST_F(ZHitman3CameraAnimationTest, FrozenAndDisabledAimDoNotScheduleAnimationsOrDispatchCallback)
    {
        Player->SetAimTarget(ZVector3(0.0f, 100.0f, 500.0f), 0.2f,
            ZHM3WeaponsControl::GetAimCallback());
        Player->m_bAimInPosition = true;
        Player->m_Active |= 0x400000u;
        Player->m_fRecoil = 1.0f;
        EXPECT_TRUE(Player->UpdateAimTarget());
        EXPECT_FLOAT_EQ(Player->m_fRecoil, 0.0f);
        EXPECT_EQ(Player->AimCallbacks, 0);
        Player->m_AimTarget.Enable(false);
        Player->m_fRecoil = 1.0f;
        EXPECT_FALSE(Player->UpdateAimTarget());
        EXPECT_FALSE(Player->m_bAimInPosition);
        EXPECT_FLOAT_EQ(Player->m_fRecoil, 0.0f);
        EXPECT_EQ(Player->AimCallbacks, 0);
    }

    TEST_F(ZHitman3CameraAnimationTest, CameraOrientationCombinesLocalMatrixWithRootPosition)
    {
        auto* parent = Geom<ZGROUP>("CameraParent");
        parent->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
        auto* base = Camera->m_pBaseGeom->BaseGeom();
        base->SetParent(parent->BaseGeom());
        base->m_vPos = ZVector3(1.0f, 2.0f, 3.0f);
        mrotaxis(base->m_mMat, 90.0f, 0.0f, 0.0f, 1.0f);
        ZMat3x3 result;
        ZVector3 position;
        ZPlayer* player = Player;
        player->GetCameraOrientation(result, position);
        EXPECT_EQ(result, base->m_mMat);
        EXPECT_EQ(position, ZVector3(101.0f, 202.0f, 303.0f));
        EXPECT_EQ(SubCamera->Queries, 2);
    }

    TEST_F(ZHitman3CameraAnimationTest, ScopeAndBinocularAttachmentsUseCameraRootInPlayerSpace)
    {
        auto* parent = Geom<ZGROUP>("PlayerParent");
        Player->BaseGeom()->SetParent(parent->BaseGeom());
        Player->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
        Camera->m_pBaseGeom->BaseGeom()->m_vPos = ZVector3(40.0f, 60.0f, 80.0f);
        for (auto mode : {eCameraMode_Scope, eCameraMode_Binocular})
        {
            Camera->m_eActiveMode = mode;
            ZMat3x3 result;
            ZVector3 position;
            EXPECT_TRUE(Player->GetAttachedGeomMatPos(nullptr, result, position));
            EXPECT_EQ(result, Matrix);
            EXPECT_EQ(position, ZVector3(30.0f, 40.0f, 50.0f));
        }
        Camera->m_eActiveMode = eCameraMode_Console;
        ZMat3x3 actual = Matrix, expected = Matrix;
        ZVector3 actualPosition(19.0f), expectedPosition(19.0f);
        const auto* attachment = Camera->m_pBaseGeom->BaseGeom();
        const bool baseResult = Player->ZLNKOBJ::GetAttachedGeomMatPos(attachment, expected, expectedPosition);
        EXPECT_EQ(Player->GetAttachedGeomMatPos(attachment, actual, actualPosition), baseResult);
        EXPECT_EQ(actual, expected);
        EXPECT_EQ(actualPosition, expectedPosition);
    }

    TEST_F(ZHitman3CameraAnimationTest, ThirdPersonOnlyClearsPlacementSentinelAndWeight)
    {
        Animation::Model model;
        Player->m_Model = &model;
        model.m_PelvisPlacement.m_Quat = ZQuat{0.2f, 0.3f, 0.4f, 0.5f};
        model.m_PelvisPlacement.m_Pos = ZVector3(1.0f, 2.0f, 3.0f);
        model.m_PelvisPlacementWeight = 1.0f;
        Player->LocalStateIK();
        EXPECT_FLOAT_EQ(model.m_PelvisPlacement.m_Quat.i, -2.0f);
        EXPECT_FLOAT_EQ(model.m_PelvisPlacement.m_Quat.j, 0.3f);
        EXPECT_FLOAT_EQ(model.m_PelvisPlacement.m_Quat.k, 0.4f);
        EXPECT_FLOAT_EQ(model.m_PelvisPlacement.m_Quat.w, 0.5f);
        EXPECT_EQ(model.m_PelvisPlacement.m_Pos, ZVector3(1.0f, 2.0f, 3.0f));
        EXPECT_FLOAT_EQ(model.m_PelvisPlacementWeight, 0.0f);
        EXPECT_EQ(SubCamera->Queries, 0);
    }

    TEST_F(ZHitman3CameraAnimationTest, FirstPersonPlacesPelvisAndAdjustsOnlyNativeStateChannels)
    {
        Animation::Model model;
        ZHumanState state;
        ZBone bone;
        InstallModel(model, &bone, state);
        float previous[64];
        std::memcpy(previous, state.m_Floats, sizeof(previous));
        Player->LocalStateIK();
        EXPECT_EQ(model.m_PelvisPlacement.m_Pos, ZVector3(86.0f, 145.0f, 260.0f));
        EXPECT_FLOAT_EQ(model.m_PelvisPlacementWeight, 1.0f);
        EXPECT_EQ(Queue->Queries, 0);
        for (int i = 0; i != 64; ++i)
            EXPECT_FLOAT_EQ(state.m_Floats[i], previous[i] + (i == 2 ? 9.0f : (i == 7 || i == 12 ? 18.0f : 0.0f)));
    }

    TEST_F(ZHitman3CameraAnimationTest, PelvisBobUsesHalfFrequencyAndComposesHumanStateRotation)
    {
        Animation::Model model;
        ZHumanState state;
        ZBone bone;
        InstallModel(model, &bone, state);
        state.m_Quats[1] = ZQuat{1.0f, 0.0f, 0.0f, 0.0f};
        Player->m_fPelvisBobPhase = 3.14159265358979323846f;
        Player->m_fPelvisBobAmplitude = 2.0f;
        Player->LocalStateIK();
        EXPECT_NEAR(model.m_PelvisPlacement.m_Pos.x, 84.0f, 0.00001f);
        EXPECT_NEAR(model.m_PelvisPlacement.m_Pos.y, 145.0f, 0.00001f);
        EXPECT_NEAR(model.m_PelvisPlacement.m_Pos.z, 260.0f, 0.00001f);
        EXPECT_NEAR(model.m_PelvisPlacement.m_Quat.i, 0.70710678f, 0.000001f);
        EXPECT_NEAR(model.m_PelvisPlacement.m_Quat.j, 0.70710678f, 0.000001f);
        EXPECT_NEAR(model.m_PelvisPlacement.m_Quat.k, 0.0f, 0.000001f);
        EXPECT_NEAR(model.m_PelvisPlacement.m_Quat.w, 0.0f, 0.000001f);
    }

    TEST_F(ZHitman3CameraAnimationTest, PelvisInterpolationLimitsDistanceAndSnapsWithoutOvershoot)
    {
        Animation::Model model;
        ZHumanState state;
        ZBone bone;
        InstallModel(model, &bone, state);
        Player->m_fPelvisUpDown = ZVector3(-65.0f, -10.0f, 4.0f);
        Player->LocalStateIK();
        EXPECT_EQ(Player->m_fPelvisUpDown, ZVector3(-50.0f, -10.0f, 4.0f));
        Player->LocalStateIK();
        EXPECT_EQ(Player->m_fPelvisUpDown, ZVector3(-35.0f, -10.0f, 4.0f));
        Player->m_fPelvisUpDown.x = -40.0f;
        Player->LocalStateIK();
        EXPECT_EQ(Player->m_fPelvisUpDown, ZVector3(-35.0f, -10.0f, 4.0f));
    }

    TEST_F(ZHitman3CameraAnimationTest, WeaponPelvisUsesTemplateUnlessEitherQueuedActionBlocksIt)
    {
        auto* itemTemplate = Geom<ZHM3ItemTemplateWeapon>("WeaponTemplate");
        itemTemplate->m_PelvisUpDown = -20.0f;
        itemTemplate->m_PelvisFrontBack = -5.0f;
        itemTemplate->m_PelvisLeftRight = 2.0f;
        auto* weapon = Geom<CameraWeapon>("Weapon");
        weapon->Template = itemTemplate;
        Player->Weapon = weapon;
        Animation::Model model;
        ZHumanState state;
        ZBone bone;
        InstallModel(model, &bone, state);
        SysInterface().DeltaFrameTime = 1.0f;
        Player->LocalStateIK();
        EXPECT_EQ(Player->m_fPelvisUpDown, ZVector3(-20.0f, -5.0f, 2.0f));
        EXPECT_EQ(Queue->Queries, 2);
        for (uint32_t id : {12u, 13u})
        {
            Queue->Blocked = id; Queue->Queries = 0;
            Player->LocalStateIK();
            EXPECT_EQ(Player->m_fPelvisUpDown, ZVector3(-35.0f, -10.0f, 4.0f));
            EXPECT_EQ(Queue->Queries, id == 12 ? 1 : 2);
        }
    }

    TEST_F(ZHitman3CameraAnimationTest, BloodAndSpineLockRespectVirtualCameraAndWeaponControlBits)
    {
        ZLNKOBJ* base = Player;
        EXPECT_TRUE(base->WantBloodOnHit());
        Player->FirstPerson = true;
        EXPECT_FALSE(base->WantBloodOnHit());
        auto* target = Geom<ZHM3Actor>("HumanShield");
        target->ZIKLNKOBJ::CreateActionDispatcher();
        for (bool hasTarget : {false, true})
            for (bool aim : {false, true})
            {
                Player->m_pHumanShieldTarget = hasTarget ? target : nullptr;
                Player->ZHM3WeaponsControl::m_Flags.m_bHumanShieldAimModeActive = aim;
                ZPlayer* playerBase = Player;
                EXPECT_EQ(playerBase->HumanShieldLockSpineToHero(), hasTarget && aim);
                EXPECT_FALSE(Player->ZPlayer::HumanShieldLockSpineToHero());
            }
        Player->m_pHumanShieldTarget = nullptr;
    }

    TEST_F(ZHitman3CameraAnimationTest, CallbackIdTwoUsesVirtualAimThunkAndRejectsAlteredWords)
    {
        ZIKLNKOBJ* base = Player;
        auto callback = base->IKCallBackFromId(2);
        const auto producedByWeaponControl = ZHM3WeaponsControl::GetAimCallback();
        EXPECT_EQ(std::memcmp(&callback, &producedByWeaponControl, sizeof(callback)), 0);
        EXPECT_EQ(base->IKCallBackToId(producedByWeaponControl), 2);
        EXPECT_EQ(base->IKCallBackToId(callback), 2);
        EXPECT_EQ(callback.m_delta, 0);
        EXPECT_EQ(callback.m_vbtableOffset, 0);
        EXPECT_EQ(callback.lCallBackId, 0);
        callback.m_pCallback(Player);
        EXPECT_EQ(Player->AimCallbacks, 1);
        for (int word = 1; word != 4; ++word)
        {
            auto altered = callback;
            altered.p[word] = 1;
            EXPECT_NE(base->IKCallBackToId(altered), 2);
        }
        for (int id : {-1, 0, 1, 3, 99})
        {
            const auto actual = base->IKCallBackFromId(id);
            const auto expected = Player->ZIKLNKOBJ::IKCallBackFromId(id);
            EXPECT_EQ(std::memcmp(&actual, &expected, sizeof(actual)), 0);
            EXPECT_EQ(base->IKCallBackToId(actual), Player->ZIKLNKOBJ::IKCallBackToId(actual));
        }
    }

    TEST_F(ZHitman3CameraAnimationTest, BaseCallbackIdOneReturnsIndependentValuesAndDispatchesVirtually)
    {
        const auto callback = Player->ZIKLNKOBJ::IKCallBackFromId(1);
        EXPECT_NE(callback.m_pCallback, nullptr);
        EXPECT_EQ(callback.m_delta, 0);
        EXPECT_EQ(callback.m_vbtableOffset, 0);
        EXPECT_EQ(callback.lCallBackId, 0);
        EXPECT_EQ(Player->ZIKLNKOBJ::IKCallBackToId(callback), 1);
        EXPECT_EQ(Player->IKCallBackToId(callback), 1);
        callback.m_pCallback(Player);
        EXPECT_EQ(Player->LinkCallbacks, 1);
        for (int word = 0; word != 4; ++word)
        {
            auto changed = callback;
            changed.p[word] ^= 1u;
            EXPECT_EQ(Player->ZIKLNKOBJ::IKCallBackToId(changed), -1);
        }
        const auto fresh = Player->ZIKLNKOBJ::IKCallBackFromId(1);
        EXPECT_EQ(std::memcmp(&callback, &fresh, sizeof(callback)), 0);
        for (int id : {-1, 0, 2, 99})
        {
            const auto invalid = Player->ZIKLNKOBJ::IKCallBackFromId(id);
            EXPECT_EQ(invalid.m_pCallback, nullptr);
            EXPECT_EQ(invalid.m_delta, 0);
            EXPECT_EQ(invalid.m_vbtableOffset, 0);
            EXPECT_EQ(invalid.lCallBackId, -1);
            EXPECT_EQ(Player->ZIKLNKOBJ::IKCallBackToId(invalid), -1);
        }
    }

    TEST_F(ZHitman3CameraAnimationTest, TargetSerializationRoundTripsBothCallbackIdsAndNullByValue)
    {
        for (int id : {0, 1, 2})
        {
            SCOPED_TRACE(id);
            ZTARGET target;
            target.m_bEnabled = true;
            mrotaxis(target.m_mTarget, 90.0f, 0.0f, 0.0f, 1.0f);
            target.m_vTarget = ZVector3(1.0f, 2.0f, 3.0f);
            target.m_fTime = 0.75f;
            target.m_fStartTime = 1.5f;
            target.m_rGeom = Player->GetRef();
            target.m_lBoneId = 57;
            if (id)
                target.SetCallBack(Player->IKCallBackFromId(id));
            CameraTargetStream output(true);
            target.LoadSave(Player, output, true);
            EXPECT_EQ(output.CallbackProperties, 1);
            EXPECT_EQ(output.CallbackId, id);
            ZTARGET restored;
            restored.SetCallBack(ZHM3WeaponsControl::GetAimCallback());
            CameraTargetStream input(false);
            input.Bytes = output.Bytes;
            restored.LoadSave(Player, input, false);
            EXPECT_EQ(input.CallbackProperties, 1);
            EXPECT_EQ(input.CallbackId, id);
            EXPECT_EQ(input.Offset, input.Bytes.size());
            EXPECT_EQ(restored.m_bEnabled, target.m_bEnabled);
            EXPECT_EQ(restored.m_mTarget, target.m_mTarget);
            EXPECT_EQ(restored.m_vTarget, target.m_vTarget);
            EXPECT_FLOAT_EQ(restored.m_fTime, target.m_fTime);
            EXPECT_FLOAT_EQ(restored.m_fStartTime, target.m_fStartTime);
            EXPECT_EQ(restored.m_rGeom, target.m_rGeom);
            EXPECT_EQ(restored.m_lBoneId, target.m_lBoneId);
            EXPECT_EQ(std::memcmp(&restored.m_CallBack, &target.m_CallBack, sizeof(ZIKCALLBACK)), 0);
        }
    }

    TEST_F(ZHitman3CameraAnimationTest, AnimationRemapRunsMovementRemapsBeforeHitmanRemap)
    {
        ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS = true;
        Player->m_lHighestMovementType = 3;
        Player->ZPlayer::m_Movements[1] = nullptr;
        Player->ZPlayer::m_Movements[2] = nullptr;
        Player->ZPlayer::m_Movements[3] = Movement;
        ZIKLNKOBJ* base = Player;
        base->CalcAnimRemapNames();
        EXPECT_EQ(Movement->Remaps, 1);
        EXPECT_EQ(Player->Remaps, 1);
        Player->ZPlayer::m_Movements[3] = nullptr;
    }

    TEST_F(ZHitman3CameraAnimationTest, FollowFocalPointIncludesHeadHeightAndUsesPublishedPlayerFallback)
    {
        Player->BaseGeom()->SetParent(EngineData().m_pRoot->BaseGeom());
        Player->BaseGeom()->m_vPos = ZVector3(10.0f, -538.8811f, 30.0f);
        Player->m_fHeadHeight = 201.8103f;
        for (ZREF reference : {Player->GetRef(), 0u})
            for (bool applyOffset : {false, true})
            {
                Camera->m_rFollowGeom = reference;
                ZVector3 focal(999.0f);
                Camera->GetFollowGeomRootPoint(focal, applyOffset);
                EXPECT_FLOAT_EQ(focal.x, 10.0f);
                EXPECT_NEAR(focal.y, -337.0708f, 0.0001f);
                EXPECT_FLOAT_EQ(focal.z, 30.0f);
            }
    }

    TEST_F(ZHitman3CameraAnimationTest, ConsoleBaseFocalStartsAtHeadRatherThanBelowTheFeet)
    {
        Player->BaseGeom()->SetParent(EngineData().m_pRoot->BaseGeom());
        Player->BaseGeom()->m_vPos = ZVector3(10.0f, -538.8811f, 30.0f);
        Player->m_fHeadHeight = 201.8103f;
        Camera->m_rFollowGeom = Player->GetRef();
        Camera->m_eActiveMode = eCameraMode_Console;
        SubCamera->m_vPoseOffset.Reset();
        ZVector3 focal(999.0f);
        SubCamera->GetCameraFocalPoint(focal, false);
        EXPECT_FLOAT_EQ(focal.x, 10.0f);
        EXPECT_NEAR(focal.y, -352.0708f, 0.0001f);
        EXPECT_GT(focal.y, Player->BaseGeom()->m_vPos.y);
        EXPECT_FLOAT_EQ(focal.z, 30.0f);
    }

    TEST_F(ZHitman3CameraAnimationTest, EnterFirstPersonDeactivatesCurrentCameraNotInactiveScopeAndBalancesFov)
    {
        TransitionDraw draw;
        TransitionWindow window;
        window.Draw = &draw;
        CameraSavedValue<ZRender*> savedWindow(SysInterface().WindowFirst);
        SysInterface().WindowFirst = &window;
        TransitionFirstPerson firstPerson(Camera);
        ZHM3CameraScope inactiveScope(Camera);
        CameraSavedValue<ZHM3Camera1stPerson*> savedFirstPerson(Camera->m_pCamera1stPerson);
        CameraSavedValue<ZHM3CameraScope*> savedScope(Camera->m_pCameraScope);
        CameraSavedValue<ZHM3CameraConsole*> savedConsole(Camera->m_pCameraConsole);
        CameraSavedValue<ZGEOM*> savedGeom(Camera->m_pBaseGeom);
        CameraSavedValue<ZHM3CameraBase*> savedSubCamera(Camera->m_pActiveSubCamera);
        auto* cameraGeom = Geom<SequenceCameraGeom>("ModeSwitchCamera");
        cameraGeom->SetFOV(67.5f);
        Camera->m_pBaseGeom = cameraGeom;
        Camera->m_pCamera1stPerson = &firstPerson;
        Camera->m_pCameraScope = &inactiveScope;
        Camera->m_pCameraConsole = nullptr;
        Camera->m_pActiveSubCamera = SubCamera;
        Camera->m_eActiveMode = eCameraMode_Console;
        Camera->m_CameraFovStack.m_nCount = 0;
        Camera->m_dwSnapFlags = 0x40;
        Camera->m_bIsActive = false;
        Camera->m_pModeExitDispatcher = nullptr;
        Player->m_iNumAccessoryGeoms = 0;
        // Bone/hand IK is outside this mode-lifecycle regression.
        Player->RecordAimRemoval = true;
        EXPECT_NO_THROW(Camera->SetCameraMode(eCameraMode_1stPerson));
        EXPECT_EQ(SubCamera->Deactivations, 1);
        EXPECT_EQ(Camera->m_pActiveSubCamera, &firstPerson);
        EXPECT_EQ(firstPerson.Activations, 1);
        EXPECT_EQ(Camera->m_CameraFovStack.m_nCount, 1);
        EXPECT_EQ(Camera->m_eCameraMode, eCameraMode_Console);
        EXPECT_EQ(Camera->m_dwSnapFlags, 0x40u);
        EXPECT_TRUE(Camera->m_bIsActive);
        EXPECT_FALSE(inactiveScope.m_bActive);
        EXPECT_NO_THROW(Camera->SetCameraMode(eCameraMode_Console));
        EXPECT_EQ(Camera->m_CameraFovStack.m_nCount, 0);
        EXPECT_EQ(Camera->m_eCameraMode, eCameraMode_1stPerson);
        EXPECT_EQ(Camera->m_dwSnapFlags, 0x40u);
        EXPECT_FALSE(firstPerson.m_bActive);
        EXPECT_EQ(Player->AimRemovals, 1);
        EXPECT_NEAR(cameraGeom->GetFOV(), 67.5f, 0.0001f);
    }

    TEST_F(ZHitman3CameraAnimationTest, AnimEndUsesC8SequenceAndForwardsOnlyWhileAlive)
    {
        Animation::ActiveAnimation animation;
        animation.sequenceId = 27;
        animation.mode = 0x08000000;
        Camera->m_eActiveMode = eCameraMode_None;
        Camera->m_aModeStack[0] = eCameraMode_Console;
        Camera->m_dwSnapFlags = 28;
        Player->AnimEnd(&animation, 4);
        EXPECT_EQ(Camera->m_eActiveMode, eCameraMode_None);
        EXPECT_EQ(Queue->Ends, 1);
        EXPECT_EQ(Movement->Ends, 1);
        Camera->m_dwSnapFlags = 27;
        Player->m_CurrentStatus = 0x40000;
        Player->AnimEnd(&animation, 4);
        EXPECT_EQ(Camera->m_eActiveMode, eCameraMode_None);
        EXPECT_EQ(Queue->Ends, 1);
        Player->m_CurrentStatus = 0;
        Player->AnimEnd(&animation, 4);
        EXPECT_EQ(Camera->m_eActiveMode, eCameraMode_Console);
        EXPECT_EQ(Queue->Ends, 2);
        EXPECT_EQ(Movement->Ends, 2);
    }

    TEST_F(ZHitman3CameraAnimationTest, CameraBoneFollowStoresSequenceAtC8AndAnimEndRestoresMode)
    {
        CameraSavedValue<Animation::Manager*> savedGlobalManager(Animation::instance);
        CameraSavedValue<Animation::Manager*> savedEngineManager(EngineData().m_AnimationManager);
        Animation::Manager manager;
        uint32_t emptyMetaKeyData[4]{};
        manager.m_pMetaKeyData = reinterpret_cast<char*>(emptyMetaKeyData);
        EngineData().m_AnimationManager = &manager;
        CameraSavedValue<ZHM3CameraPositional*> savedPositional(Camera->m_pCameraPositional);
        CameraSavedValue<ZHM3CameraBase*> savedActive(Camera->m_pActiveSubCamera);
        CameraSavedValue<ZGEOM*> savedCameraGeom(Camera->m_pBaseGeom);
        SequencePositionalCamera positional(Camera);
        auto* geom = Geom<SequenceCameraGeom>("SequenceCamera");
        Camera->m_pCameraPositional = &positional;
        Camera->m_pBaseGeom = geom;
        Camera->m_eActiveMode = eCameraMode_Console;
        Camera->m_dwSnapFlags = 123;
        const char* tag = "UntouchedCameraTag";
        Camera->m_pszTag = tag;
        Header.m_MetaDataOffset = 0;
        Animation::ActiveAnimation animation;
        animation.header = &Header;
        animation.sequenceId = 27;
        Camera->SetAndActivatePositionalCameraFollowCameraBone(Player, &animation);
        EXPECT_EQ(positional.Activations, 1);
        EXPECT_EQ(positional.SequenceAtActivation, 0u);
        EXPECT_EQ(Camera->m_eActiveMode, eCameraMode_Positional);
        EXPECT_EQ(Camera->m_dwSnapFlags, 27u);
        EXPECT_EQ(Camera->m_pszTag, tag);
        EXPECT_EQ(positional.m_pModeAnimation, &animation);
        EXPECT_EQ(positional.m_pCameraCuts, &Camera->m_CameraCuts);
        EXPECT_EQ(positional.m_nNodeIndex, 57);
        EXPECT_EQ(geom->Added, Player->BaseGeom());
        Player->AnimEnd(&animation, 0);
        EXPECT_EQ(Camera->m_eActiveMode, eCameraMode_Console);
        EXPECT_EQ(geom->Removed, Player->BaseGeom());
        EXPECT_EQ(Camera->m_pAlwaysDrawGeom, nullptr);
    }

    TEST_F(ZHitman3CameraAnimationTest, SingleHeaderUsesActualHeaderModeAndFirstPersonBlendMultiplier)
    {
        Player->FirstPerson = true;
        Calculate();
        EXPECT_EQ(Player->SingleFrames, 1);
        EXPECT_EQ(Player->Header, &Header);
        EXPECT_EQ(Movement->Blended, &Header);
        EXPECT_FLOAT_EQ(Player->Frame, 0.25f);
        EXPECT_NEAR(Player->Blend, 0.3f, 0.000001f);
        EXPECT_EQ(Player->Mode, 17u);
        EXPECT_FALSE(Player->Reverse);
        EXPECT_FLOAT_EQ(Player->m_fRemLastAnimStartTime, -1000.0f);
        EXPECT_EQ(Player->UpperBodies, 1);
        EXPECT_FLOAT_EQ(Player->UpperFrame, 0.25f);
        EXPECT_EQ(Movement->OldMatrix, Matrix.Get());
        EXPECT_EQ(Movement->OldPosition, Position.Get());
        EXPECT_EQ(Movement->NewMatrix, NewMatrix.Get());
        EXPECT_EQ(Movement->NewPosition, NewPosition.Get());
    }

    TEST_F(ZHitman3CameraAnimationTest, DualHeaderUsesSpeedAndHeaderBlendTimeInNativeArgumentOrder)
    {
        Animation::Header other{};
        Movement->Headers[1] = &other;
        Calculate();
        EXPECT_EQ(Player->DualFrames, 1);
        EXPECT_EQ(Player->SingleFrames, 0);
        EXPECT_EQ(Player->Header, &Header);
        EXPECT_EQ(Player->OtherHeader, &other);
        EXPECT_FLOAT_EQ(Player->Frame, Player->OtherFrame);
        EXPECT_FLOAT_EQ(Player->Speed, 0.6f);
        EXPECT_FLOAT_EQ(Player->Blend, 0.2f);
    }

    TEST_F(ZHitman3CameraAnimationTest, MotionWrapRetainsDirectionAndRestartsSoundWithoutSettingStartedFlag)
    {
        RememberHeaders();
        Player->m_fLastAnimPrc = 0.9f;
        Movement->Frame = 0.1f;
        Player->m_bPlayedReverse = true;
        Player->m_bAnimSoundStartet = true;
        Calculate();
        EXPECT_TRUE(Player->m_bPlayedReverse);
        EXPECT_FALSE(Player->m_bAnimSoundStartet);
        EXPECT_EQ(Player->SoundStops, 1);
        EXPECT_TRUE(Player->ForceSoundStop);
    }

    TEST_F(ZHitman3CameraAnimationTest, MotionDirectionChangesRestartSoundButContinuousFramesDoNot)
    {
        RememberHeaders();
        Player->m_fLastAnimPrc = 0.5f;
        Movement->Frame = 0.25f;
        Player->m_bAnimSoundStartet = true;
        Calculate();
        EXPECT_TRUE(Player->m_bPlayedReverse);
        EXPECT_TRUE(Player->m_bAnimSoundStartet);
        EXPECT_EQ(Player->SoundStops, 1);
        Movement->Frame = 0.2f;
        Calculate();
        EXPECT_EQ(Player->SoundStops, 1);
        Movement->Frame = 0.3f;
        Calculate();
        EXPECT_FALSE(Player->m_bPlayedReverse);
        EXPECT_EQ(Player->SoundStops, 2);
    }

    TEST_F(ZHitman3CameraAnimationTest, StationarySoundStopsAndHalfCycleBoundaryIsNotWrap)
    {
        RememberHeaders();
        Player->m_fLastAnimPrc = Movement->Frame;
        Player->m_bAnimSoundStartet = true;
        Header.m_Mask = 8;
        Calculate();
        EXPECT_FALSE(Player->m_bAnimSoundStartet);
        EXPECT_EQ(Player->SoundStops, 1);
        EXPECT_FALSE(Player->ForceSoundStop);
        EXPECT_FALSE(Player->SoundFullBody);
        EXPECT_EQ(Player->SoundSequence, 0);
        Movement->Frame += 0.5f;
        Calculate();
        EXPECT_TRUE(Player->m_bAnimSoundStartet);
        EXPECT_FALSE(Player->m_bPlayedReverse);
    }

    TEST_F(ZHitman3CameraAnimationTest, NullHeaderReusesLastHeaderAndReplacementRecordsFrameTime)
    {
        Player->m_pRemLastAnim = &Header;
        Movement->Headers[0] = nullptr;
        Movement->BlockUpperBody = true;
        Calculate();
        EXPECT_EQ(Player->Header, &Header);
        EXPECT_EQ(Player->UpperBodies, 0);
        Animation::Header replacement{};
        Movement->Headers[0] = &replacement;
        Calculate();
        EXPECT_EQ(Player->Header, &replacement);
        EXPECT_FLOAT_EQ(Player->m_fRemLastAnimStartTime, 3.0f);
    }

    TEST_F(ZHitman3CameraAnimationTest, GroundAnimationGatesMotionButNeverSkipsControlTransition)
    {
        Animation::Model model;
        Header.m_Mask = 0x40;
        model.m_ActiveAnims[0].header = &Header;
        model.m_ActiveAnims[0].mode = 0x8001;
        Player->m_Model = &model;
        Player->ControlsActive = true;
        Player->DisableControlsDuringAction = true;
        Calculate();
        EXPECT_EQ(Movement->Queries, 0);
        EXPECT_EQ(Player->DispatcherUpdates, 1);
        EXPECT_TRUE(Player->m_bControlGotDisabled);
        Player->BoneControl = 0x20;
        Calculate();
        EXPECT_EQ(Movement->Queries, 1);
        EXPECT_EQ(Player->DispatcherUpdates, 2);
        EXPECT_FALSE(Player->m_bControlGotDisabled);
    }

    TEST_F(ZHitman3CameraAnimationTest, MissingCurrentAndRememberedHeadersStillAdvanceDispatcherAndFrame)
    {
        Movement->Headers[0] = nullptr;
        Calculate();
        EXPECT_FLOAT_EQ(Player->m_fLastAnimPrc, 0.25f);
        EXPECT_EQ(Player->m_pRemLastAnim, nullptr);
        EXPECT_EQ(Player->SingleFrames, 0);
        EXPECT_EQ(Player->DualFrames, 0);
        EXPECT_EQ(Player->DispatcherUpdates, 1);
        EXPECT_FALSE(Player->m_bAnimSoundStartet);
    }

    TEST_F(ZHitman3CameraAnimationTest, DeadMotionStillUpdatesSoundHistoryAndDispatcherWithoutPosing)
    {
        Player->m_CurrentStatus = 0x40000;
        Calculate();
        EXPECT_FLOAT_EQ(Player->m_fLastAnimPrc, 0.25f);
        EXPECT_TRUE(Player->m_bAnimSoundStartet);
        EXPECT_EQ(Player->SingleFrames, 0);
        EXPECT_EQ(Player->UpperBodies, 0);
        EXPECT_EQ(Player->DispatcherUpdates, 1);
    }
}
