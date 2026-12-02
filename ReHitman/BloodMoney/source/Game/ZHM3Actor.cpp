#include <BloodMoney/Background/ZLightSwitch.h>
#include <BloodMoney/Game/CIngameMap.h>
#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <BloodMoney/Game/Elevator/CElevatorHouse.h>
#include <Glacier/Animation/Model.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3AccessoryGeom.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <Glacier/EventBase/ZAttachGeomToBone.h>
#include <Glacier/Geom/ExGeomData.h>
#include <BloodMoney/Game/ZHM3HitEvent.h>
#include <BloodMoney/Game/ZHM3MessagePayloads.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZKnifeThrower.h>
#include <BloodMoney/Game/Actions/ZHM3ActorActionPushed.h>
#include <BloodMoney/Game/Actions/ZHM3ActorAttackWithStunGun.h>
#include <BloodMoney/Game/Actions/ZHM3ActorBite.h>
#include <BloodMoney/Game/Actions/ZHM3ActorMoveChair.h>
#include <BloodMoney/Game/Actions/ZHM3ActorPunch.h>
#include <BloodMoney/Game/Actions/ZHM3ActorRepairUtilBox.h>
#include <BloodMoney/Game/Actions/ZHM3ActorStrangleInElevator.h>
#include <BloodMoney/Game/Actions/ZHM3WardenRemovesCIAAgent.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/OnLevel/ZFurniture.h>
#include <BloodMoney/Game/UI/CUIAction.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustomTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <Glacier/Physics/SRigidBodyVelocity.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3DialogControl.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <BloodMoney/Game/ZClothTracker.h>
#include <Glacier/ScriptEngine/ScriptEngine.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZSoundObject.h>

#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZAllocMany.h>
#include <Glacier/Geom/ZBloodStains.h>
#include <Glacier/Geom/ZBloodSplatters.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZParticleEmitter.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/CRagdoll2.h>
#include <Glacier/Physics/Fysix/ConstrainedParticleSystem.h>
#include <Glacier/IK/SRagdollCollisionInfo.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Physics/ZCommonAlgorithms.h>
#include <Glacier/Physics/SHitInfo.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Physics/ZRagdollContainer.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Prim/ZPrimHandle.h>
#include <Glacier/Render/Prim/SPrimObjectHeader.h>
#include <Glacier/Render/Prim/SPrimDrawSetup.h>
#include <Glacier/Render/Prim/SPrimHeaderStrip.h>
#include <Glacier/ZSTL/zstring.h>
#include <Glacier/ZAction.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/System/ZSysInterface.h>

#include <algorithm>
#include <cmath>
#include <cstring>


namespace Hitman
{
    namespace
    {
        Glacier::Animation::Header* ResolveActorAnim(ZHM3Actor* actor, Glacier::ZAnimVariationHandle handle)
        {
            return actor->GetAnimHeaderFromVariation(handle, actor->m_iAnimVariationFlags,
                Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
        }

        float lastSpecialPushTime = 0.0f;
        // PC 0x9B11D4: PostLoad records the scene-wide load mode for PostClassInit.
        bool actorLoadedFromSavedGame = false;


        struct ActorDamagePayload
        {
            ZHM3HitEvent hit;
            int animControl;
        };
        static_assert(sizeof(ActorDamagePayload) == 0x38);

        Glacier::ZGEOM* FindActorFurniture(ZHM3Actor* actor, bool bed, ZFurniture*& furniture)
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            actor->GetRootTM(matrix, position);
            position = actor->BaseGeom()->m_vCen;
            actor->GetRootPoint(position);
            const Glacier::ZVector3 size{1.0f, 1.0f, 1.0f};
            Glacier::ZROOM* rooms[16];
            const uint32_t count = Glacier::ZCollisionBase::s_pCollisionBase->GetInnerRoomsLst(
                rooms, rooms + 16, matrix.data, position.Get(), size.Get(), false);
            float closest = bed ? 400.0f : 300.0f;
            Glacier::ZGEOM* result = nullptr;
            furniture = nullptr;
            for (uint32_t roomIndex = 0; roomIndex < count; ++roomIndex)
            {
                if (rooms[roomIndex] == nullptr)
                    continue;
                auto& list = rooms[roomIndex]->m_FurnitureList;
                for (int i = 0; i < list.Count(); ++i)
                {
                    Glacier::ZGEOM* candidate = Glacier::ZGEOM::RefToPtr(list.GetRefNr(i));
                    ZASSERT(candidate != nullptr);
                    auto* event = static_cast<ZFurniture*>(candidate->FindEvent("Furniture"));
                    ZASSERT(event != nullptr);
                    const uint8_t type = static_cast<uint8_t>(event->m_iType);
                    if (event->IsOccupied() || (bed ? type != BED : type > SOFA_3PERS))
                        continue;
                    Glacier::ZVector3 candidatePosition{};
                    candidate->GetRootPoint(candidatePosition);
                    const float distance = Glacier::vdist(candidatePosition, position);
                    if (distance <= closest)
                    {
                        closest = distance;
                        result = candidate;
                        furniture = event;
                    }
                }
            }
            return result;
        }

        void OrientBloodSpurt(Glacier::ZMat3x3& matrix, const Glacier::ZVector3& direction)
        {
            if (Glacier::vlen2(direction) > 0.0001f)
            {
                Glacier::createmat(matrix, direction, nullptr);
                const Glacier::ZVector3 forward(&matrix.data[0]);
                Glacier::ZVector3 up(&matrix.data[3]);
                Glacier::vneg(up);
                matrix.data[0] = up.x;
                matrix.data[1] = up.y;
                matrix.data[2] = up.z;
                matrix.data[3] = forward.x;
                matrix.data[4] = forward.y;
                matrix.data[5] = forward.z;
            }
        }
    }

    namespace ActorProperties
    {
        using Float3 = float[3];
        using Float4 = float[4];

#define ACTOR_DATA_PROPERTY(Name, Next, Filter, Type, Table, Member) \
        static Glacier::RTP::ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Table, \
            .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZHM3Actor, Member))}

        ACTOR_DATA_PROPERTY(LastDragActionStatusChange, nullptr, 2, float, Data_float, m_fLastDragActionStatusChange);
        ACTOR_DATA_PROPERTY(LastClothActionStatusChange, LastDragActionStatusChange, 2, float, Data_float, m_fLastClothActionStatusChange);
        ACTOR_DATA_PROPERTY(NumVariants, LastClothActionStatusChange, 2, int, Data_int, m_iNumVariants);
        ACTOR_DATA_PROPERTY(OldParent, NumVariants, 2, Glacier::ZGEOMREF, Data_ZGEOMREF, m_rOldParent);
        ACTOR_DATA_PROPERTY(ContainingElevator, OldParent, 2, Glacier::ZGEOMREF, Data_ZGEOMREF, m_rContainingElevator);
        ACTOR_DATA_PROPERTY(UBHoldAnimsEnabled, ContainingElevator, 2, bool, Data_bool, m_bUBHoldAnimsEnabled);
        ACTOR_DATA_PROPERTY(BlinkingDisabled, UBHoldAnimsEnabled, 2, bool, Data_bool, m_bBlinkingDisabled);
        ACTOR_DATA_PROPERTY(TimeSinceLastOneliner, BlinkingDisabled, 2, float, Data_float, m_fTimeSinceLastOneliner);
        ACTOR_DATA_PROPERTY(MouthEmitters, TimeSinceLastOneliner, 2, Glacier::REFTAB*, Data_REFTAB_ptr, m_pMouthEmitters);
        ACTOR_DATA_PROPERTY(BreathEmitter, MouthEmitters, 2, Glacier::ZParticleEmitter*, Data_ZParticleEmitter_ptr, m_pBreathEmitter);
        ACTOR_DATA_PROPERTY(LeaveScreenTime, BreathEmitter, 2, float, Data_float, m_fLeaveScreenTime);
        ACTOR_DATA_PROPERTY(OnScreenLastFrame, LeaveScreenTime, 2, bool, Data_bool, m_bOnScreenLastFrame);
        ACTOR_DATA_PROPERTY(UseFurniturePosition, OnScreenLastFrame, 2, Float3, Data_float_3, m_vUseFurniture);
        ACTOR_DATA_PROPERTY(UseFurnitureRotation, UseFurniturePosition, 2, Float4, Data_float_4, m_qUseFurniture);
        ACTOR_DATA_PROPERTY(Chair, UseFurnitureRotation, 2, Glacier::ZGEOM*, Data_ZGEOM_ptr, m_pChair);
        ACTOR_DATA_PROPERTY(MoodScale, Chair, 2, float, Data_float, m_MoodScale);
        ACTOR_DATA_PROPERTY(Mood, MoodScale, 2, Glacier::uchar, Data_uchar, m_Mood);
        ACTOR_DATA_PROPERTY(CurrentRoom, Mood, 2, Glacier::ZROOM*, Data_ZROOM_ptr, m_pCurrentRoom);
        ACTOR_DATA_PROPERTY(StoreBody, CurrentRoom, 2, Glacier::uchar, Data_uchar, m_iStoreBody);
        ACTOR_DATA_PROPERTY(MaxBody, StoreBody, 2, Glacier::uchar, Data_uchar, m_iMaxBody);
        ACTOR_DATA_PROPERTY(BaseForce, MaxBody, 2, float, Data_float, m_fBaseForce);
        ACTOR_DATA_PROPERTY(SpecialPushAnim, BaseForce, 2, Glacier::Animation::Header*, Data_Animation_Header_ptr, m_pSpecialPushAnim);
        ACTOR_DATA_PROPERTY(ScriptUbAnim, SpecialPushAnim, 2, Glacier::Animation::Header*, Data_Animation_Header_ptr, m_pScriptUbAnim);
        ACTOR_DATA_PROPERTY(ActorProperties, ScriptUbAnim, 1, Glacier::ZGEOMREF, Data_ZGEOMREF, m_rActorProperties);
        ACTOR_DATA_PROPERTY(BeganSeeingHitmanStealthy, ActorProperties, 2, Glacier::TIMETYPE, Data_TIMETYPE, m_tBeganSeeingHitmanStealthy);
        ACTOR_DATA_PROPERTY(FriskBoxIntrusionStartTime, BeganSeeingHitmanStealthy, 2, Glacier::TIMETYPE, Data_TIMETYPE, m_tFriskBoxIntrusionStartTime);
        ACTOR_DATA_PROPERTY(BeganSeeingHitmanRunning, FriskBoxIntrusionStartTime, 2, Glacier::TIMETYPE, Data_TIMETYPE, m_tBeganSeeingHitmanRunning);
        ACTOR_DATA_PROPERTY(BeganSeeingHitman, BeganSeeingHitmanRunning, 2, Glacier::TIMETYPE, Data_TIMETYPE, m_tBeganSeeingHitman);
        ACTOR_DATA_PROPERTY(LastHitForce, BeganSeeingHitman, 2, float, Data_float, m_fLastHitForce);
        ACTOR_DATA_PROPERTY(LastHitDir, LastHitForce, 2, Float3, Data_float_3, m_vLastHitDir);
        ACTOR_DATA_PROPERTY(LastHitPos, LastHitDir, 2, Float3, Data_float_3, m_vLastHitPos);
        ACTOR_DATA_PROPERTY(InterestTime, LastHitPos, 2, float, Data_float, m_fInterestTime);
        ACTOR_DATA_PROPERTY(Interest, InterestTime, 2, float, Data_float, m_fInterest);
        ACTOR_DATA_PROPERTY(ToiletTime, Interest, 2, float, Data_float, m_fToiletTime);
        ACTOR_DATA_PROPERTY(Toilet, ToiletTime, 2, float, Data_float, m_fToilet);
        ACTOR_DATA_PROPERTY(ThirstTime, Toilet, 2, float, Data_float, m_fThirstTime);
        ACTOR_DATA_PROPERTY(Thirst, ThirstTime, 2, float, Data_float, m_fThirst);
        ACTOR_DATA_PROPERTY(HungerTime, Thirst, 2, float, Data_float, m_fHungerTime);
        ACTOR_DATA_PROPERTY(Hunger, HungerTime, 2, float, Data_float, m_fHunger);
        ACTOR_DATA_PROPERTY(OriginalPrim, Hunger, 2, Glacier::uint, Data_uint, m_lOriginalPrim);
        ACTOR_DATA_PROPERTY(OriginalVariantId, OriginalPrim, 2, Glacier::uint, Data_uint, m_lOriginalVariantId);
        ACTOR_DATA_PROPERTY(SuspectedSuit, OriginalVariantId, 2, ZHM3HmAs*, Data_ZHM3HmAs_ptr, m_pSuspectedSuit);
        ACTOR_DATA_PROPERTY(AlertFOV, SuspectedSuit, 2, float, Data_float, m_fAlertFOV);
        ACTOR_DATA_PROPERTY(AlertVisionRange, AlertFOV, 2, float, Data_float, m_fAlertVisionRange);
        ACTOR_DATA_PROPERTY(RelaxedFOV, AlertVisionRange, 2, float, Data_float, m_fRelaxedFOV);
        ACTOR_DATA_PROPERTY(RelaxedVisionRange, RelaxedFOV, 2, float, Data_float, m_fRelaxedVisionRange);
        ACTOR_DATA_PROPERTY(DecayTension, RelaxedVisionRange, 2, bool, Data_bool, m_bDecayTension);
        ACTOR_DATA_PROPERTY(Tension, DecayTension, 2, float, Data_float, m_fTension);

        static Glacier::RTP::ZVirtualProperty<Glacier::uint> OverrideHitpoints{
            .m_Node = {.m_Next = Tension, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_uint,
            .m_Get = &ZHM3Actor::GetOverrideHitpoints,
            .m_Set = &ZHM3Actor::SetOverrideHitpoints};

        ACTOR_DATA_PROPERTY(Hitpoints, OverrideHitpoints, 2, float, Data_float, m_fHitpoints);
        ACTOR_DATA_PROPERTY(StartingHitpoints, Hitpoints, 2, float, Data_float, m_fStartingHitpoints);
        ACTOR_DATA_PROPERTY(DragParticle, StartingHitpoints, 2, char, Data_char, m_iDragParticle);
        ACTOR_DATA_PROPERTY(DragBone, DragParticle, 2, char, Data_char, m_iDragBone);
        ACTOR_DATA_PROPERTY(DragPerson, DragBone, 2, Glacier::ZIKLNKOBJ*, Data_ZIKLNKOBJ_ptr, m_pDragPerson);
        ACTOR_DATA_PROPERTY(DragTarget, DragPerson, 2, Glacier::ZGEOMREF, Data_ZGEOMREF, m_rDragTarget);
        ACTOR_DATA_PROPERTY(LastDamageFromWeapon, DragTarget, 2, ZHM3ItemWeapon*, Data_ZHM3ItemWeapon_ptr, m_pLastDamageFromWeapon);
        ACTOR_DATA_PROPERTY(IsInWater, LastDamageFromWeapon, 2, bool, Data_bool, m_bIsInWater);
        ACTOR_DATA_PROPERTY(IsInOutsideLocation, IsInWater, 2, bool, Data_bool, m_bIsInOutsideLocation);
        ACTOR_DATA_PROPERTY(WeaponTemplate, IsInOutsideLocation, 2, Glacier::ZGEOMREF, Data_ZGEOMREF, m_rWeaponTemplate);
        ACTOR_DATA_PROPERTY(Weapon, WeaponTemplate, 2, Glacier::ZGEOMREF, Data_ZGEOMREF, m_rWeapon);
        ACTOR_DATA_PROPERTY(HitmanAs, Weapon, 3, Glacier::ZGEOMREF, Data_ZGEOMREF, m_rHitmanAs);

#undef ACTOR_DATA_PROPERTY
    }

    ZHM3Actor::ZHM3Actor(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : Glacier::ZActor(psName, pBaseGeom)
        , m_eCharacterType(eCharacterType_Civilian)
        , m_rHitmanAs(0)
        , m_rWeapon(0)
        , m_rWeaponTemplate(0)
        , m_bIsInOutsideLocation(false)
        , m_bIsInWater(false)
        , m_pLastDamageFromWeapon(nullptr)
        , m_rDragTarget(0)
        , m_pDragPerson(nullptr)
        , m_iDragBone(-1)
        , m_iDragParticle(-1)
        , m_fStartingHitpoints(100.0f)
        , m_fHitpoints(100.0f)
        , m_fTension(0.0f)
        , m_bDecayTension(false)
        , m_fRelaxedVisionRange(0.0f)
        , m_fRelaxedFOV(0.0f)
        , m_fAlertVisionRange(0.0f)
        , m_fAlertFOV(0.0f)
        , m_pSuspectedSuit(nullptr)
        , m_lOriginalVariantId(0)
        , m_lOriginalPrim(0)
        , m_fHunger(0.0f)
        , m_fHungerTime(0.0f)
        , m_fThirst(0.0f)
        , m_fThirstTime(0.0f)
        , m_fToilet(0.0f)
        , m_fToiletTime(0.0f)
        , m_fInterest(0.0f)
        , m_fInterestTime(0.0f)
        , m_PushAnnoyance{0.0f, 5.0f, 100.0f, 0.0f}
        , m_vLastHitPos{}
        , m_vLastHitDir{}
        , m_fLastHitForce(0.0f)
        , m_tBeganSeeingHitman(0)
        , m_tBeganSeeingHitmanRunning(0)
        , m_tFriskBoxIntrusionStartTime(0)
        , m_tBeganSeeingHitmanStealthy(0)
        , m_UseDoorInfo{}
        , m_DoorDirectionFlags(0)
        , m_DoorMovementFlags(0)
        , m_DoorOpenStateFlags(0)
        , m_LoadSaveMask(0)
        , m_rActorProperties(0)
        , m_HumanShieldWeight(0.0f)
        , m_pScriptUbAnim(nullptr)
        , m_pSpecialPushAnim(nullptr)
        , m_pPutBodyOnTable{}
        , m_pUB_Hold_Toolbox(nullptr)
        , m_pUB_Hold_Suitcase(nullptr)
        , m_pUB_CarryBox(nullptr)
        , m_pUB_HoldCoffeeCup(nullptr)
        , m_pUB_Hold_Tray(nullptr)
        , m_pUB_Hold_Camera(nullptr)
        , m_pUB_Hold_Glass(nullptr)
        , m_pUB_Hold_Bottle(nullptr)
        , m_pUB_Hold_Crate(nullptr)
        , m_pUB_Carry_Bucket(nullptr)
        , m_pUB_Carry_Bible(nullptr)
        , m_pUB_Hold_Camera_Spec(nullptr)
        , m_pUB_Hold_Cane(nullptr)
        , m_pUB_Hold_Mobile(nullptr)
        , m_pUB_Hold_Miv(nullptr)
        , m_pUB_Hold_Champagne(nullptr)
        , m_unknownAnimA30(nullptr)
        , m_eBodyPosition(eNormal)
        , m_eSittingDetails(ESittingDetails::eNone)
        , m_Flags{}
        , m_fBaseForce(0.0f)
        , m_pDeathAnim(nullptr)
        , m_eActorSpecies(eHuman)
        , m_BodyArray{}
        , m_iMaxBody(0)
        , m_iStoreBody(0)
        , m_pCurrentRoom(nullptr)
        , m_BlinkCycle(0.0f)
        , m_Mood(0)
        , m_MoodScale(0.0f)
        , m_iScriptPriorityUpdate(0)
        , m_pChair(nullptr)
        , m_qUseFurniture{}
        , m_vUseFurniture{}
        , m_bOnScreenLastFrame(false)
        , m_fLeaveScreenTime(0.0f)
        , m_pBreathEmitter(nullptr)
        , m_pMouthEmitters(nullptr)
        , m_fTimeSinceLastOneliner(0.0f)
        , m_bBlinkingDisabled(false)
        , m_bUBHoldAnimsEnabled(false)
        , m_eLastPushedLevel(IL_Neutral)
        , m_sActorElevatorInfo{}
        , m_rContainingElevator(0)
        , m_rOldParent(0)
        , m_ExtraFlags{}
        , m_iNumVariants(0)
        , m_bHidePrimFromCamera(false)
        , m_fLastClothActionStatusChange(0.0f)
        , m_fLastDragActionStatusChange(0.0f)
        , m_fieldB5C(0)
    {
        Initialize(psName, pBaseGeom);
    }

    ZHM3Actor::~ZHM3Actor()
    {
        bInitializedStaticAnimsZHM3Actor = false;
    }

    bool ZHM3Actor::PostLoad(Glacier::ISerializerStream& stream)
    {
        Glacier::ZLNKOBJ::PostLoad(stream);
        actorLoadedFromSavedGame = stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame);
        if (actorLoadedFromSavedGame)
            LoadSaveActor(static_cast<Glacier::ZPackedInput*>(&stream));
        return true;
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3Actor::GetProperties() const { return Info; }
    uint32_t ZHM3Actor::GetObjectId() const { return m_Id; }
    void ZHM3Actor::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = m_Mask; }
    Glacier::ZGEOMCLASSINFO* ZHM3Actor::GetOldClassInfo() const { return m_OldClassInfo; }

    bool ZHM3Actor::WantViewPrimHide(uint8_t lLODControl, bool bFirstPersonCamera) const
    {
        (void)bFirstPersonCamera;
        return m_bHidePrimFromCamera || Glacier::ZLNKOBJ::WantViewPrimHide(lLODControl, false);
    }

    void ZHM3Actor::ClassInit()
    {
        Glacier::ZGROUP* pParent = BaseGeom()->ParentGroup();
        if (pParent != nullptr)
            pParent->MakeDynamic(true);

        Glacier::ZActor::ClassInit();
        m_Flags.m_bWearingClothes = true;
        m_Flags.m_bTakeClothesActionActive = false;
        m_Flags.m_bDrageActionActive = false;
        m_pCurrentRoom = BaseGeom()->GetOwnerRoom();
        OnRoomChange(m_pCurrentRoom);

        m_iNumVariants = static_cast<int>(Glacier::ZPrimControlBase::Instance()->GetNumVariants(BaseGeom()->m_lPrim));
    }

    void ZHM3Actor::ClassInit2()
    {
        Glacier::ZActor::ClassInit2();
        StoreUBHoldAnims();
    }

    void ZHM3Actor::PostClassInit()
    {
        Glacier::ZActor::PostClassInit();
        if (!actorLoadedFromSavedGame)
            Glacier::ZCheckVisible::Instance().AddSeer(this, 0xFFFF);
    }

    void ZHM3Actor::ClassFrameUpdate()
    {
        m_LoadSaveMask &= ~0x1000u;
        if ((BaseGeom()->m_lControl & 0x1000) == 0)
        {
            m_iScriptPriorityUpdate = static_cast<int8_t>(m_iScriptPriorityUpdate +
                static_cast<int>(30.0f / Glacier::g_pSysInterface->m_fFramesPerSecond + 0.5f));
            if (static_cast<uint8_t>(m_iScriptPriorityUpdate) > 100)
            {
                m_iScriptPriorityUpdate = 0;
                SendCommand(static_cast<Glacier::ZMSGID>(0x91E), nullptr, nullptr);
            }
        }

        ZHM3GameData* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if ((m_Mask2 & 1u) != 0 && !m_Flags.m_bAttachToElevator && gameData != nullptr &&
            gameData->m_LevelLinking.GetCurrentLevelNum() == 10)
            return;

        if (m_rActorProperties != 0 && m_Flags.m_bIgnoreDisguise)
            m_Flags.m_bIgnoreDisguise = false;

        if ((m_LoadSaveMask & 4u) != 0)
        {
            m_LoadSaveMask &= ~4u;
            Die();
        }

        UpdateDragCarry();
        if (m_Flags.m_bAttachToElevator && m_rContainingElevator != 0)
        {
            m_Flags.m_bAttachToElevator = false;
            AttachToElevator(m_rContainingElevator);
        }
        else if (m_Flags.m_bDetachFromElevator && m_rContainingElevator == 0)
        {
            m_Flags.m_bDetachFromElevator = false;
            DetachFromElevator();
        }

        UpdateElevatorState(false);
        UpdateCollisionSoundAndEffects();
        if (m_fTension > 1.0f && m_bDecayTension)
        {
            const bool wasAlert = m_fTension >= 30.0f;
            m_fTension *= 0.99980003f;
            if (m_fTension < 30.0f && wasAlert)
                SetVisionRangeAndFOV(m_fRelaxedVisionRange, m_fRelaxedFOV);
        }

        UpdateNeeds();
        m_PushAnnoyance.value -= m_PushAnnoyance.m_fTim * Glacier::g_pSysInterface->DeltaFrameTime;
        if (m_PushAnnoyance.value < m_PushAnnoyance.m_fMin)
            m_PushAnnoyance.value = m_PushAnnoyance.m_fMin;
        if (m_PushAnnoyance.value > m_PushAnnoyance.m_fMax)
            m_PushAnnoyance.value = m_PushAnnoyance.m_fMax;

        HandleClothDragActions();

        if (GetActorState() == ACTORSTATE_AWAKE)
        {
            if (m_Flags.m_bHitmanVisible && gameData != nullptr && gameData->m_OSD != nullptr)
            {
                float& tensionDisplay = gameData->m_OSD->m_fTargetVisibility;
                if (tensionDisplay < 100.0f)
                    tensionDisplay = 100.0f;
            }
            Glacier::ZItemWeapon* weapon = GetRHandWeapon();
            if (weapon != nullptr)
            {
                Glacier::ZItemTemplateWeapon* weaponTemplate = weapon->GetWeaponTemplate();
                if (weaponTemplate != nullptr && weaponTemplate->CanHaveMagazines() && GetCurrentLnkAction() == nullptr)
                {
                    if (weapon->GetProjectilesInMagazine() != 0)
                    {
                        if (!weapon->GetBulletInChamber())
                            Chamber(weapon);
                    }
                    else
                        Reload(weapon);
                }
            }
        }
        else if (GetActorState() == ACTORSTATE_DEAD && !m_Flags.m_bBloodStainDropped && !m_bIsInWater &&
                 (ShouldActorBleed() || m_Flags.m_bLeaveBloodTrail) && !CreateBloodPoolAndCheckRetry())
            m_Flags.m_bBloodStainDropped = true;

        if (m_tBeganSeeingHitman.secs > 0)
        {
            Glacier::ZGEOM* hitman = gameData != nullptr ? gameData->m_Hitman3 : nullptr;
            if (hitman != nullptr)
            {
                const float distance = GetDistanceToObject(hitman);
                UpdateHitmanDistanceState(distance);
                if (m_ExtraFlags.m_iLookAtTime != 0 &&
                    Glacier::g_pSysInterface->FrameTime.secs - m_tBeganSeeingHitman.secs >
                        static_cast<int>(m_ExtraFlags.m_iLookAtTime) * 1024)
                {
                    m_ExtraFlags.m_iLookAtTime = 0;
                    LookAt(0);
                }
                if (m_tBeganSeeingHitmanRunning.secs > 0)
                    CheckHitmanVicinity(distance);
                if (m_tBeganSeeingHitmanStealthy.secs > 0)
                    CheckRunningHitman(distance);
                if ((m_LoadSaveMask & 1u) != 0)
                    CheckArmedHitman(distance);
                if ((m_LoadSaveMask & 0x100u) != 0)
                    CheckLockpickingHitman(distance);
            }
        }

        if (m_tFriskBoxIntrusionStartTime.secs > 0 && gameData != nullptr &&
            gameData->m_pDifficultySettings != nullptr)
        {
            const SDifficultySettings& settings =
                gameData->m_pDifficultySettings->aSettings[gameData->GetDifficulty()];
            if (Glacier::g_pSysInterface->FrameTime.secs > m_tFriskBoxIntrusionStartTime.secs +
                    static_cast<int>(settings.ffriskintrusiondecaytime * 1024.0f))
            {
                m_LoadSaveMask &= ~0x40u;
                m_tFriskBoxIntrusionStartTime = 0;
            }
        }

        Glacier::ZActor::ClassFrameUpdate();

        if (m_Flags.m_iRagdollAtNextFrame == 2)
        {
            if (!m_ExtraFlags.m_bDoNotMoveHipOutOfGeometry)
                MoveHipOutOfGeometry();
            m_ExtraFlags.m_bDoNotMoveHipOutOfGeometry = false;
            if (!ActivateRagdoll(true, true, false))
            {
                const bool useRigidBody = m_Flags.m_bUseRigidBodyOnPush;
                m_Flags.m_bUseRigidBodyOnPush = true;
                ActivateRagdollOrAnim();
                m_Flags.m_bUseRigidBodyOnPush = useRigidBody;
                RemovePath(2, Glacier::ZActor::eREQUEST, false);
            }
            m_Flags.m_iRagdollAtNextFrame = 0;
        }
        else if (m_Flags.m_iRagdollAtNextFrame == 1)
        {
            GetBoneModifier()->InitRagdoll(this);
            m_Flags.m_iRagdollAtNextFrame = 2;
        }

        Glacier::ZROOM* ownerRoom = BaseGeom()->GetOwnerRoom();
        if (ownerRoom != m_pCurrentRoom)
        {
            m_pCurrentRoom = ownerRoom;
            OnRoomChange(ownerRoom);
        }

        const bool onScreen = (BaseGeom()->m_lControl & 0x800) == 0 && (BaseGeom()->m_lControl & 0x1000) != 0;
        if (onScreen)
            m_fLeaveScreenTime = 0.0f;
        else if (m_bOnScreenLastFrame)
            m_fLeaveScreenTime = static_cast<float>(Glacier::g_pSysInterface->m_fRealTime.secs) * (1.0f / 1024.0f);
        m_bOnScreenLastFrame = onScreen;

        if (GetActorState() != ACTORSTATE_DEAD && gameData != nullptr && gameData->m_LevelControl != nullptr &&
            gameData->m_LevelControl->m_rBreathEmitter != 0)
        {
            if (m_bIsInOutsideLocation && onScreen)
            {
                if (m_pBreathEmitter == nullptr)
                    AllocBreathEmitter();
                if (m_pBreathEmitter != nullptr && !m_pBreathEmitter->GetActive())
                    m_pBreathEmitter->SendCommand(
                        Glacier::g_pEngineData->RegisterZMsg("Activate", 0, __FILE__, __LINE__), nullptr, nullptr);
            }
            else if (m_pBreathEmitter != nullptr)
            {
                if (!m_bIsInOutsideLocation)
                    FreeBreathEmitter();
                else
                {
                    const float now = static_cast<float>(Glacier::g_pSysInterface->m_fRealTime.secs) * (1.0f / 1024.0f);
                    if (now - m_fLeaveScreenTime > 2.0f)
                        FreeBreathEmitter();
                }
            }
        }

        UpdateMouthEmitters();
        UpdateDoorUse();

        if (m_ExtraFlags.m_bRigidBodyInUse && ActivateRagdoll(true, true, false))
        {
            m_ExtraFlags.m_bRigidBodyInUse = false;
            m_bUpdatePosition = true;
            Glacier::ZGROUP* parent = BaseGeom()->ParentGroup();
            Glacier::ZEventBase* rigidBody = parent != nullptr ? parent->FindEvent("QRigidBody") : nullptr;
            if (rigidBody != nullptr)
            {
                const Glacier::ZMSGID remove = Glacier::g_pEngineData->RegisterZMsg("Remove", 0, __FILE__, __LINE__);
                rigidBody->Call(32, nullptr, remove);
            }
        }

        if (IsInElevator() && (m_LoadSaveMask & 0x1000u) == 0 && GetActorState() == ACTORSTATE_AWAKE &&
            (m_LoadSaveMask & 0x400u) == 0)
        {
            Glacier::ZVector3 position;
            GetActorWorldPosition(position.Get());
            ShootIntoGround(position.Get(), true, false);
            SetActorWorldPosition(position.Get());
        }
    }

    int32_t ZHM3Actor::ClassCommand(Glacier::ZMSGID msg, void* pData)
    {
        if (msg == static_cast<Glacier::ZMSGID>(2051) && pData != nullptr)
        {
            Glacier::Animation::ActiveAnimation* active = m_pDeathAnim;
            if (active != nullptr && static_cast<uint32_t>(active->sequenceId) == *static_cast<uint32_t*>(pData))
                m_pDeathAnim = nullptr;
        }
        else if (msg == static_cast<Glacier::ZMSGID>(2056) || msg == static_cast<Glacier::ZMSGID>(0x922))
            OnObjectVisible(msg, pData);
        else if (msg == static_cast<Glacier::ZMSGID>(0x809))
            OnObjectInvisible(msg, pData);
        else if (msg == Glacier::g_pEngineData->RegisterZMsg("MSG_InventoryOwner", 0, __FILE__, __LINE__))
        {
            if (FindEvent("Inventory") == nullptr)
                AddEvent("ZGEOM_Inventory");
        }
        else if (msg == Glacier::g_pEngineData->RegisterZMsg("MSG_ChangeNude", 0, __FILE__, __LINE__))
            OnChangeNude();
        else if (msg == Glacier::g_pEngineData->RegisterZMsg("MSG_ChangeNormalCloth", 0, __FILE__, __LINE__))
            OnChangeNormalCloth();
        else if (msg == Glacier::g_pEngineData->RegisterZMsg("MSG_ChangeMesh", 0, __FILE__, __LINE__) && pData != nullptr)
            ChangeMesh(static_cast<Glacier::ZGROUP*>(pData));
        else if (msg == Glacier::g_pEngineData->RegisterZMsg("MSG_DRAGSTART", 0, __FILE__, __LINE__))
            StartDrag(static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(pData)));
        else if (msg == Glacier::g_pEngineData->RegisterZMsg("MSG_DRAGEND", 0, __FILE__, __LINE__))
            EndDrag();
        else if (msg == static_cast<Glacier::ZMSGID>(2339) && pData != nullptr &&
                 (m_ExtraFlags.m_bIsHoldingShootableItemL || m_ExtraFlags.m_bIsHoldingShootableItemR))
        {
            const uint8_t* payload = static_cast<const uint8_t*>(pData);
            Glacier::ZVector3 position(reinterpret_cast<const float*>(payload + 12));
            Glacier::ZVector3 direction(reinterpret_cast<const float*>(payload + 24));
            ProcessProjectileAgainstHeldItems(position, direction,
                *reinterpret_cast<const int*>(payload + 8), *reinterpret_cast<const int*>(payload + 4));
            return 0;
        }
        else if (msg == Glacier::g_pEngineData->RegisterZMsg("ProjectileHit", 0, __FILE__, __LINE__) && pData != nullptr)
        {
            // PC 0x63F173 / resolver ctor 0x746070: ProjectileHit carries SHitInfo,
            // not the 0x14-byte CanPenetrate request sent by PC 0x540C10.
            Glacier::SHitInfo* hitInfo = static_cast<Glacier::SHitInfo*>(pData);
            if (hitInfo->rShot != 0)
            {
                if ((m_ExtraFlags.m_bIsHoldingShootableItemL || m_ExtraFlags.m_bIsHoldingShootableItemR) &&
                    hitInfo->pColi != nullptr)
                    ProcessProjectileAgainstHeldItems(hitInfo->pColi->cp, hitInfo->pColi->ln,
                        static_cast<int>(hitInfo->rWeapon), static_cast<int>(hitInfo->rWeaponOwner));
                OnProjectileDamage(hitInfo);
            }
            else
                HandleDamageMessage(static_cast<ZHM3Damage*>(pData));
        }
        else if (msg == Glacier::g_pEngineData->RegisterZMsg("HitObject", 0, __FILE__, __LINE__))
        {
            // PC 0x63F1C6 bypasses the remaining actor handlers, but still calls the base.
        }
        else if (msg == static_cast<Glacier::ZMSGID>(2085))
        {
            ZHM3GameData* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (gameData != nullptr && gameData->m_pDifficultySettings != nullptr)
            {
                const SDifficultySettings& settings =
                    gameData->m_pDifficultySettings->aSettings[gameData->GetDifficulty()];
                SetOverrideVision(settings.factorrelaxedvisionrange, 500.0f,
                    settings.factoralertvisionrange, 500.0f);
                SetVisionRangeAndFOV(settings.factorrelaxedvisionrange, 360.0f);
            }
        }
        else if (msg == static_cast<Glacier::ZMSGID>(2086))
        {
            ZHM3GameData* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (gameData != nullptr && gameData->m_pDifficultySettings != nullptr)
            {
                const SDifficultySettings& settings =
                    gameData->m_pDifficultySettings->aSettings[gameData->GetDifficulty()];
                SetOverrideVision(settings.factorrelaxedvisionrange, settings.factorrelaxedfov,
                    settings.factoralertvisionrange, settings.factoralertfov);
                SetVisionRangeAndFOV(settings.factorrelaxedvisionrange, settings.factorrelaxedfov);
            }
        }
        else if (Glacier::ZActor::m_msgCanPenetrate == msg && pData != nullptr)
        {
            // PC 0x63F267: continuation byte +8, hit count +12, weapon pointer +16.
            uint8_t* payload = static_cast<uint8_t*>(pData);
            Glacier::ZGEOM* weaponGeom = *reinterpret_cast<Glacier::ZGEOM**>(payload + 16);
            if (weaponGeom == nullptr)
            {
                m_LoadSaveMask = static_cast<uint16_t>((m_LoadSaveMask & ~0x800u) | (payload[8] ? 0x800u : 0u));
                return 0;
            }
            int penetration = 0;
            if (weaponGeom != nullptr && weaponGeom->IsDerivedFrom<ZHM3ItemWeaponCustom>())
            {
                ZHM3ItemWeaponCustom* weapon = static_cast<ZHM3ItemWeaponCustom*>(weaponGeom);
                ZHM3ItemWeaponCustomTemplate* customTemplate = weapon->GetHM3WeaponTemplate();
                ZASSERT(customTemplate != nullptr);
                if (customTemplate != nullptr)
                {
                    if (customTemplate->HasUpgrade(4))
                        penetration = 1;
                    else if (customTemplate->HasUpgrade(2))
                        penetration = 2;
                }
            }
            else if (weaponGeom != nullptr && weaponGeom->IsDerivedFrom<Glacier::ZItemWeapon>())
            {
                Glacier::ZItemTemplateAmmo* ammo = static_cast<Glacier::ZItemWeapon*>(weaponGeom)->GetAmmoTemplate();
                const char* name = ammo != nullptr && ammo->BaseGeom()->m_Name != nullptr
                    ? ammo->BaseGeom()->m_Name : "<NONAME>";
                if (_stricmp(name, "Ammo_Magnum_01") == 0 ||
                    _stricmp(name, "Ammo_Magnum_02") == 0)
                    penetration = 1;
            }

            const int hitCount = *reinterpret_cast<const int*>(payload + 12);
            payload[8] = penetration == 1 ? hitCount < 2 : penetration == 2 ? hitCount < 3 : false;
            m_LoadSaveMask = static_cast<uint16_t>((m_LoadSaveMask & ~0x800u) | (payload[8] ? 0x800u : 0u));
            return 0;
        }
        else if (msg == Glacier::g_pEngineData->RegisterZMsg("WaterBoxEnter", 0, __FILE__, __LINE__))
            m_bIsInWater = true;
        else if (msg == Glacier::g_pEngineData->RegisterZMsg("WaterBoxLeave", 0, __FILE__, __LINE__))
            m_bIsInWater = false;

        Glacier::ZActor::ClassCommand(msg, pData);
        return 0;
    }

    void ZHM3Actor::LocalStateIK()
    {
        // PC 0x63BCC0: this override does not chain to the base IK hook.
        if ((m_LoadSaveMask & 0x400u) == 0)
        {
            m_Model->m_PelvisPlacement.m_Quat.i = -2.0f;
            m_Model->m_PelvisPlacement.m_Pos.x = -2.0f;
            m_HumanShieldWeight = 0.0f;
            return;
        }

        auto* player = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        auto* playerModel = player->m_Model;
        const auto* playerState = playerModel->m_State;
        Glacier::ZQuat pelvisQuaternion;
        Glacier::qmul(pelvisQuaternion, playerState->m_Quats[0], playerState->m_Quats[1]);
        Glacier::ZVector3 position(playerState->m_Floats);
        Glacier::vscalar(position, playerModel->m_ScaleInfo.m_HipScale);
        Glacier::ZVector3 stateOffset;
        Glacier::qtran(stateOffset.Get(), &playerState->m_Quats[0].i, &playerState->m_Floats[3]);
        position += stateOffset;

        Glacier::ZMat3x3 placement, rootMatrix;
        Glacier::quattomat(placement, pelvisQuaternion);
        Glacier::mreset(rootMatrix);
        Glacier::ZVector3 rootPosition{};
        player->GetRootTM(rootMatrix, rootPosition);
        Glacier::mmmul(placement.data, rootMatrix.data);
        Glacier::vmmul(position.Get(), rootMatrix.data);
        position += rootPosition;

        // PC 0x63BDF7..0x63BF3A: authored reference poses, preserving their float bits.
        const Glacier::ZVector3 referencePosition{-1.41174316f, 0.82309866f, 123.606331f};
        const Glacier::ZVector3 shieldPosition{8.99928284f, -26.4767151f, 121.003044f};
        const Glacier::ZMat3x3 referenceMatrix{
            0.893612921f, 0.444842547f, 0.059759248f,
            0.443800092f, -0.895608544f, 0.0304439571f,
            -0.0670636594f, 0.000683952589f, 0.997748435f};
        const Glacier::ZMat3x3 shieldMatrix{
            0.841830194f, 0.530109107f, -0.101519816f,
            0.534585893f, -0.792968631f, 0.292264819f,
            -0.0744302198f, 0.300308406f, 0.950933754f};
        Glacier::ZVector3 offset = shieldPosition - referencePosition;
        Glacier::ZMat3x3 adjustment;
        Glacier::mmtmul(adjustment, shieldMatrix, referenceMatrix);
        Glacier::vmtmul(offset.Get(), referenceMatrix.data);
        std::swap(offset.y, offset.z);

        // PC 0x63BF57..0x63BFF3 swaps the first two stored rows on both sides of tmat.
        Glacier::ZMat3x3 transposed;
        Glacier::tmat(transposed.data, adjustment.data);
        for (int i = 0; i < 3; ++i)
            std::swap(transposed.data[i], transposed.data[i + 3]);
        Glacier::tmat(adjustment.data, transposed.data);
        for (int i = 0; i < 3; ++i)
            std::swap(adjustment.data[i], adjustment.data[i + 3]);
        Glacier::vmmul(offset.Get(), placement.data);
        position += offset;
        const Glacier::ZMat3x3 oldPlacement = placement;
        Glacier::mmmul(placement.data, adjustment.data, oldPlacement.data);

        GetRootTM(rootMatrix, rootPosition);
        for (int row = 2; row >= 0; --row)
            Glacier::vmtmul(&placement.data[row * 3], rootMatrix.data);
        position -= rootPosition;
        Glacier::vmtmul(position.Get(), rootMatrix.data);
        const float target = Glacier::g_pGameData->GetPlayer(0)->HumanShieldLockSpineToHero() ? 1.0f : 0.0f;
        const float step = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->DeltaFrameTime) * 1500.0f);
        Glacier::PullToValue(m_HumanShieldWeight, target, step);
        m_Model->m_PelvisPlacementWeight = m_HumanShieldWeight;
        m_Model->m_PelvisPlacement.m_Pos = position;
        Glacier::mattoquat(m_Model->m_PelvisPlacement.m_Quat, placement);

        Glacier::ZVector3 wanted = position + Glacier::ZVector3{0.0f, -30.0f, 0.0f};
        Glacier::ZVector3 pelvis(m_Model->m_State->m_Floats);
        Glacier::vscalar(pelvis, m_Model->m_ScaleInfo.m_HipScale);
        // PC 0x802CC0 is a read-only 0.8f coefficient (only xref: 0x63C199).
        const float pull = 0.8f * m_HumanShieldWeight;
        Glacier::vscalar(pelvis, 1.0f - pull);
        Glacier::vaddscalar(pelvis.Get(), pelvis.Get(), wanted.Get(), pull);
        Glacier::vscalar(pelvis, 1.0f / m_Model->m_ScaleInfo.m_HipScale);
        m_Model->m_State->m_Floats[0] = pelvis.x;
        m_Model->m_State->m_Floats[1] = pelvis.y;
        m_Model->m_State->m_Floats[2] = pelvis.z;
    }
    void ZHM3Actor::AnimEnd(Glacier::Animation::ActiveAnimation* pAnim, int lControl)
    {
        Glacier::ZActor::AnimEnd(pAnim, lControl);
        auto* camera = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_pCameraControl;
        ZASSERT(camera != nullptr);
        // PC 0x637160: raw MOV EDX,[ECX+0xC8], despite IDA's mislabeled +0xCC field.
        if (camera->m_dwSnapFlags == static_cast<uint32_t>(pAnim->sequenceId))
            camera->PopCameraMode(eCameraMode_None);
    }
    bool ZHM3Actor::IsInElevator() const { return m_rContainingElevator != 0; }

    // PC 0x637FE0, inherited slot 398. Contact lookup must retain virtual dispatch.
    bool ZHM3Actor::IsOnStairs() const
    {
        auto* contact = Glacier::ZGEOM::RefToPtr(const_cast<ZHM3Actor*>(this)->GetContactGeom());
        return contact && (contact->BaseGeom()->m_lControl & 0x100u) != 0;
    }

    float ZHM3Actor::GetElevatorDeltaY() const
    {
        Glacier::ZGEOM* pElevator = Glacier::ZGEOM::RefToPtr(m_rContainingElevator);
        if (pElevator == nullptr)
            return 0.0f;
        // PC 0x6364A0 queries the elevator's per-frame delta, not its absolute height.
        float deltaY = 0.0f;
        pElevator->SendCommand(Glacier::g_pEngineData->RegisterZMsg("RequestDeltaY", 0, __FILE__, __LINE__),
            &deltaY, nullptr);
        return deltaY;
    }

    bool ZHM3Actor::WantBloodOnHit() const { return m_ExtraFlags.m_bWantBloodOnHit; }

    bool ZHM3Actor::ActivateRagdoll(bool bFirst, bool bSecond, bool bThird)
    {
        if (m_eActorSpecies != eHuman || m_ExtraFlags.m_bDieWithoutRagdollOrAnim)
            return false;
        const bool active = Glacier::ZIKLNKOBJ::ActivateRagdoll(bFirst, bSecond, bThird);
        if (m_Flags.m_bUseUBRagdoll && active)
        {
            DisableDrag(false);
            Glacier::ZBoneModifyBase* modifier = GetBoneModifier();
            for (int i = 8; i < 16; ++i)
            {
                if (i == 10 || i == 11)
                    continue;
                Glacier::ZVector3 position;
                if (modifier->GetParticlePos(position, i))
                    modifier->FixParticle(i, position);
            }
            auto* particles = modifier->m_pRagdoll->m_pParticles;
            const auto resetConstraint = [particles](int index, int first, int second, float distance)
            {
                if (index < particles->m_iNumSpecialConstraints)
                {
                    auto& constraint = particles->m_pSpecialConstraints[index];
                    constraint.m_pPar1 = &particles->m_pParticles[first];
                    constraint.m_pPar2 = &particles->m_pParticles[second];
                    constraint.m_fDist = distance;
                }
            };
            resetConstraint(0, 2, 8, 0.0f);
            resetConstraint(1, 3, 9, 0.0f);
            resetConstraint(9, 2, 15, 90.0f);
            resetConstraint(11, 3, 14, 90.0f);
            resetConstraint(12, 3, 15, 30.0f);
        }
        return active;
    }

    void ZHM3Actor::CalcAnimRemapNames()
    {
        // PC 0x633B70: preserve lookup order, including the two Aim_Start bindings.
        Glacier::ZLNKWHANDS::CalcAnimRemapNames();
        if (!bInitializedStaticAnimsZHM3Actor)
        {
            m_pPickupItemLeft = GetAnimVariationHandle("/PickPut/Left");
            m_pPickupItemRight = GetAnimVariationHandle("/PickPut/Right");
            static Glacier::ZAnimVariationHandle remaps[33];
            struct Binding { const char* Name; Glacier::ZAnimVariationHandle* Handle; };
            const Binding bindings[] = {
                {"/CloseCombat/Punch_Hand_Left", &m_pPunchUnarmed},
                {"/CloseCombat/Punch_Gun_01", &m_pPunchOneHanded},
                {"/CloseCombat/Punch_Rifle_01", &m_pPunchTwoHanded},
                {"/CloseCombat/Punch_Rifle_02", &remaps[0]},
                {"/Die/Forward", &remaps[1]}, {"/Die/Backward", &remaps[2]},
                {"/Die/Die_OnSpot", &m_pDieOnSpot},
                {"/Die/Syringe", &m_pSyringeStandingFallback},
                {"/Die/Syringe_Costume", &m_pSyringeSitting},
                {"/Die/Syringe_Sit", &m_pSyringeLying},
                {"/Die/Garotte_01", &remaps[4]}, {"/Die/Garotte_Sit", &remaps[5]},
                {"/Human_Shield/Grab", &remaps[6]}, {"/Human_Shield/Ambient", &remaps[7]},
                {"/Human_Shield/Walk_Forward", &remaps[8]}, {"/Human_Shield/Walk_Backwards", &remaps[9]},
                {"/Human_Shield/Walk_Right", &remaps[10]}, {"/Human_Shield/Walk_Left", &remaps[11]},
                {"/Human_Shield/Turn_Left_90", &remaps[12]}, {"/Human_Shield/Turn_Right_90", &remaps[13]},
                {"/Weapon/UB_Aim_Human_Shield", &remaps[14]}, {"/Weapon/UB_Aim_Human_Shield_Walk", &remaps[15]},
                {"/Human_Shield/Aim_Start", &remaps[16]}, {"/Human_Shield/Aim_Start", &remaps[17]},
                {"/Human_Shield/KnockOut", &remaps[18]},
                {"/Human_Shield/Reload_Down", &remaps[19]}, {"/Human_Shield/Reload_Up", &remaps[20]},
                {"/Die/HedgeCutter", &remaps[21]}, {"/Die/BaseballBat", &remaps[22]},
                {"/Die/FireExtinguisher", &remaps[23]}, {"/Die/Hammer_Behind", &remaps[24]},
                {"/Die/Pickaxe", &remaps[25]}, {"/Die/Pitchfork", &remaps[26]},
                {"/Die/BaseballBat", &remaps[27]}, {"/Die/Sword", &remaps[28]},
                {"/Die/StunGun", &remaps[29]}, {"/Die/Screwdriver", &remaps[30]},
                {"/CloseCombat/Pacify_Front_01", &remaps[31]},
                {"/CloseCombat/Pacify_Front_Take_Gun01", &remaps[32]},
                {"/Throw_Body/Throw_Dumpster", &m_pBodyPlacement},
                {"/Throw_Body/Dump_Truck", &m_pBodyPlacementAlt},
                {"/Ambient_02/Sleep_SitDown", &m_pSleepSitDown}
            };
            for (const auto& binding : bindings) *binding.Handle = GetAnimVariationHandle(binding.Name);
            bInitializedStaticAnimsZHM3Actor = true;
        }
        auto& linking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking.GetCurrentLevelNum() != 12 && linking.IsGameInProgress()) m_pPutBodyOnTable = {};
        else m_pPutBodyOnTable = GetAnimVariationHandle("/Throw_Body/Throw_75cm");
        if (linking.GetCurrentLevelNum() != 3) m_pStunGunAttack = {};
        else m_pStunGunAttack = GetAnimVariationHandle("/CloseCombat/Stab_Stungun");
    }

    Glacier::ZLnkAction* ZHM3Actor::CreateLnkAction(uint32_t lActionId)
    {
        switch (lActionId)
        {
        case 0x20000009: return Glacier::ZLnkAction::s_LinkActionPool.Alloc<ZHM3ActorPunch>(this);
        case 0x2000000A: return Glacier::ZLnkAction::s_LinkActionPool.Alloc<ZHM3ActorActionPushed>(this, nullptr);
        case 0x2000000C: return Glacier::ZLnkAction::s_LinkActionPool.Alloc<ZHM3ActorStrangleInElevator>(this);
        case 0x2000000D: return Glacier::ZLnkAction::s_LinkActionPool.Alloc<ZHM3ActorBite>(this);
        case 0x2000000E: return Glacier::ZLnkAction::s_LinkActionPool.Alloc<ZHM3WardenRemovesCIAAgent>(this);
        case 0x2000000F: return Glacier::ZLnkAction::s_LinkActionPool.Alloc<ZHM3ActorRepairUtilBox>(this);
        case 0x20000010: return Glacier::ZLnkAction::s_LinkActionPool.Alloc<ZHM3ActorMoveChair>(this);
        case 0x20000011: return Glacier::ZLnkAction::s_LinkActionPool.Alloc<ZHM3ActorAttackWithStunGun>(this);
        default: return Glacier::ZLNKWHANDS::CreateLnkAction(lActionId);
        }
    }

    void ZHM3Actor::GetVisionPos(Glacier::ZVector3& vPos)
    {
        if ((BaseGeom()->m_lControl & 0x1000) != 0 || GetActorState() == ACTORSTATE_AWAKE)
        {
            Glacier::ZCTRLIKLNKOBJ::GetVisionPos(vPos);
            return;
        }
        vPos.Reset();
        GetRootPoint(vPos);
        vPos.y += 20.0f;
    }

    Glacier::Animation::Header* ZHM3Actor::GetAimAnim(Glacier::Animation::Header** pRecoil, uint32_t& lExtraFlags) const
    {
        // PC 0x6384F0 selects HM3 first-person hold/recoil resources, not the base hold.
        *pRecoil = nullptr;
        lExtraFlags = 0;
        Glacier::ZItemWeapon* right = GetRHandWeapon();
        if (right == nullptr)
            return nullptr;
        Glacier::ZItemTemplateWeapon* weaponTemplate = right->GetWeaponTemplate();
        const int weaponType = weaponTemplate->GetWeaponType();
        auto* actor = const_cast<ZHM3Actor*>(this);
        switch (weaponType)
        {
        case Glacier::WT_PISTOL:
        case Glacier::WT_REVOLVER:
        {
            Glacier::ZItemWeapon* left = GetLHandWeapon();
            if (left != nullptr && left->GetWeaponTemplate()->GetWeaponType() == weaponType)
                return ResolveActorAnim(actor, m_pAimRHandGuns);
            *pRecoil = ResolveActorAnim(actor, m_pFirstPersonRecoilTaurus);
            return ResolveActorAnim(actor, m_pFirstPersonHoldTaurus);
        }
        case Glacier::WT_SUBMACHINEGUN:
        case Glacier::WT_MACHINEGUN:
        case Glacier::WT_RIFLE:
        case Glacier::WT_PUMPGUN:
        case Glacier::WT_SHOTGUN:
        {
            auto* hm3Template = static_cast<ZHM3ItemTemplateWeapon*>(weaponTemplate);
            const Glacier::ZAnimVariationHandle recoil = hm3Template->Get1stPersonRecoilId();
            if ((recoil.iIndex & 0x8000u) == 0)
                *pRecoil = ResolveActorAnim(actor, recoil);
            const Glacier::ZAnimVariationHandle hold = hm3Template->Get1stPersonAimId();
            return (hold.iIndex & 0x8000u) == 0 ? ResolveActorAnim(actor, hold) : nullptr;
        }
        default:
            return nullptr;
        }
    }

    void ZHM3Actor::GetPoseEffects(float* poseWeights, int16_t* poseIdToIndex)
    {
        // PC 0x636890..0x637032; 0x637034/0x637044 are its two jump tables.
        const auto apply = [poseWeights, poseIdToIndex](int moodPose, float weight)
        {
            const int id = m_MoodPoseIds[moodPose];
            if (id != 127)
            {
                const int index = poseIdToIndex[id];
                if (index != 127)
                    poseWeights[index] = weight;
            }
        };
        if (m_pBoneModify != nullptr && m_pBoneModify->IsRagdollActive())
        {
            if (static_cast<uint8_t>(m_Mood) < 16)
                m_Mood = static_cast<int8_t>((Glacier::g_pSysInterface->Rand(
                    const_cast<char*>(__FILE__), __LINE__) & 3) + 16);
            switch (static_cast<uint8_t>(m_Mood))
            {
            case 16: apply(9, 0.2f); apply(0, 0.3f); apply(10, 0.2f); break;
            case 17: apply(0, 0.4f); apply(11, 0.25f); break;
            case 18: apply(9, 0.15f); apply(12, 0.3f); apply(13, 0.2f); break;
            case 19:
                apply(12, 0.3f); apply(13, 0.2f); apply(11, 0.25f);
                apply(14, 0.25f); apply(15, 0.15f);
                break;
            default: break;
            }
            return;
        }

        Glacier::ZLNKWHANDS::GetPoseEffects(poseWeights, poseIdToIndex);
        if (m_Model->m_FaceAnimated || !m_Model->m_Animated)
            return;
        const int blinkIndex = m_MoodPoseIds[0] == 127 ? -1 : poseIdToIndex[m_MoodPoseIds[0]];
        const double scale = static_cast<double>(Glacier::g_pSysInterface->DeltaFrameTime) * 0.5f + m_MoodScale;
        m_MoodScale = static_cast<float>(scale <= 0.3f ? scale : 0.3f);
        if (!IsDead() && !m_bBlinkingDisabled && blinkIndex > 0)
        {
            m_BlinkCycle -= Glacier::g_pSysInterface->DeltaFrameTime;
            float blink;
            if (m_BlinkCycle < 0.0f)
            {
                m_BlinkCycle = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->FRand(
                    const_cast<char*>(__FILE__), __LINE__)) * 4.0f + 0.7f);
                blink = 0.0f;
            }
            else if (m_BlinkCycle > 0.3f)
                blink = 0.0f;
            else if (m_BlinkCycle > 0.2f)
                blink = static_cast<float>(1.0 - (static_cast<double>(m_BlinkCycle) - 0.2f) * 10.0f);
            else if (m_BlinkCycle > 0.1f)
                blink = 1.0f;
            else
                blink = m_BlinkCycle * 10.0f;
            poseWeights[blinkIndex] = blink * 0.4f;
        }
        if (m_pPoseAnim != nullptr)
            return;

        const auto applyScale = [this, poseWeights, poseIdToIndex](int moodPose)
        {
            const int id = m_MoodPoseIds[moodPose];
            const int index = id == 127 ? -1 : poseIdToIndex[id];
            if (index > 0)
                poseWeights[index] = m_MoodScale;
            // PC checks the existing slot even when the >0 assignment was skipped.
            ZASSERT(poseWeights[index] > -5.0f && poseWeights[index] < 5.0f);
        };
        switch (static_cast<uint8_t>(m_Mood))
        {
        case 1: apply(1, 0.3f); apply(2, 0.2f); break;
        case 2: apply(9, 0.3f); apply(10, 0.4f); apply(15, 0.35f); break;
        case 3: applyScale(5); break;
        case 4: applyScale(4); break;
        case 5: apply(6, 0.25f); apply(4, 0.35f); apply(11, 0.15f); break;
        case 6: apply(9, 0.25f); apply(13, 0.3f); apply(14, 0.35f); break;
        case 7: apply(9, 0.35f); apply(21, 0.25f); apply(10, 0.35f); break;
        case 8: apply(10, 0.5f); apply(15, 0.25f); break;
        case 9: apply(9, 0.25f); apply(20, 0.15f); apply(1, 0.35f); break;
        case 10: apply(22, 0.35f); apply(16, 0.35f); apply(18, 0.35f); break;
        case 11: apply(8, 0.5f); apply(19, 0.25f); break;
        case 12: applyScale(10); break;
        case 13: applyScale(14); break;
        case 14: applyScale(15); break;
        case 15: apply(17, 0.5f); apply(16, 0.25f); apply(18, 0.5f); break;
        default: break;
        }
    }

    float ZHM3Actor::GetDrawWeaponSpeed()
    {
        // PC 0x6360D0 rounds the random factor before applying the difficulty multiplier.
        const float factor = static_cast<float>(
            static_cast<double>(Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)) *
            static_cast<double>(0.40000001f) + static_cast<double>(0.80000001f));
        return factor * static_cast<ZHM3GameData*>(Glacier::g_pGameData)->GetDifficultySettings().fdrawspeedmultiplier;
    }
    void ZHM3Actor::PickupItem(Glacier::ZItem* pItem)
    {
        Glacier::ZLNKWHANDS::PickupItem(pItem);
        // PC 0x6337F0 -> 0x633790 detaches the placed remote bomb's trigger line.
        if (pItem != nullptr && ZHM3ItemTool::GetHM3Type(pItem) == EHM3ItemType::eHM3RemoteBomb)
        {
            static_cast<ZHM3ItemBomb*>(pItem)->SetPlaceBombActionGeom(nullptr);
            pItem->SendCommand(Glacier::g_pEngineData->RegisterZMsg("RemoveTriggerLine", 0, __FILE__, __LINE__),
                nullptr, nullptr);
        }
    }
    int32_t ZHM3Actor::GetAmmoFor(Glacier::ZItemWeapon*) { return 999; }

    Glacier::SREF ZHM3Actor::PlaySpeech(uint32_t lDefinitionIndex, int lSoundEvent, bool bUseFilter)
    {
        // PC 0x63B9F0 resolves the definition enum before either resource path.
        if (Glacier::g_pSysInterface->GetSoundDll() == nullptr)
            return 0;
        const uint32_t soundIndex = m_SoundDef.GetSoundFromEnumIndex(static_cast<uint8_t>(lDefinitionIndex));
        if (bUseFilter)
            return PlaySpeechResource(soundIndex, lSoundEvent);
        const Glacier::SREF soundRef = Glacier::ZLNKWHANDS::PlaySpeechResource(soundIndex, lSoundEvent);
        if (auto* sound = Glacier::g_pEngineData->SRefToPtr(soundRef))
        {
            // PC 0x6373E0: unfiltered actor speech still has a directional cone.
            sound->m_fInnerConeAngle = 120.0f;
            sound->m_fOuterConeAngle = 250.0f;
            sound->m_OuterConeVolume = -5;
            sound->m_fLPCutOffFreq = 0.0f;
        }
        return soundRef;
    }

    Glacier::SREF ZHM3Actor::PlayFootStep(Glacier::ZLNKWHANDS::EFootSide side)
    {
        // PC 0x63DCD0 traces the floor only near the player or in the same room.
        auto* soundDll = Glacier::g_pSysInterface->GetSoundDll();
        if (soundDll == nullptr)
            return 0;
        auto* player = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (player->BaseGeom()->GetOwnerRoom() != BaseGeom()->GetOwnerRoom())
        {
            Glacier::ZVector3 relative{};
            player->GetRootPoint(relative);
            GetLocalPoint(relative);
            if (std::fabs(relative.y) > 200.0f || Glacier::vlen2(relative) > 1000000.0f)
                return Glacier::ZLNKWHANDS::PlayFootStep(side);
        }

        Glacier::ZMat3x3 footMat;
        Glacier::ZVector3 footPos;
        if (side == Glacier::ZLNKWHANDS::CENTER)
        {
            EmitFootDustParticle(static_cast<float>(Glacier::g_pSysInterface->FrameTime), -1);
            GetMatPos(footMat, footPos);
        }
        else
        {
            const int bone = side == Glacier::ZLNKWHANDS::LEFT ? LToeBoneIndex() : RToeBoneIndex();
            GetIKBoneMatPos(bone, footMat, footPos);
            EmitFootDustParticle(static_cast<float>(Glacier::g_pSysInterface->FrameTime), bone);
        }
        Glacier::vaddscalar(footPos.Get(), footPos.Get(), footMat.ZAxis().Get(), 10.0f);
        Glacier::COLI collision;
        collision.lp = footPos;
        GetRootPoint(collision.lp);
        collision.lp.y += 20.0f;
        collision.ln = {0.0f, -50.0f, 0.0f};
        collision.m_bBothSides = false;
        uint32_t material;
        if (Glacier::g_pEngineData->m_pRoot->ChkLineColi(&collision, Glacier::GT_StdObjs, 7, 0xFFFFFFFFu, true, false))
        {
            if (!m_SoundMappingMaterial || m_MaterialProperty_SoundMaterial.m_Value <= 0)
                return 0;
            material = collision.m_iColiMaterialDescId;
        }
        else
            material = m_ContactMaterialDescID.m_Value;
        const int soundMaterial = material
            ? *Glacier::BS_Runtime::ZMaterialDescriptionDB::Instance().GetProperty<int>(
                Glacier::BS_Runtime::PT_ResID_Audio, material, m_MaterialProperty_SoundMaterial.m_Value)
            : 0;
        int soundIndex = static_cast<int>(soundDll->GetMapping(m_SoundMappingMaterial, soundMaterial));
        if (soundIndex == 0)
            return 0;
        int soundEvent = m_lFootStepEvent;
        if (!m_bFootStepSoundsEnabled)
            soundIndex = 0;
        if (!m_bFootStepEventsEnabled)
            soundEvent = 0;
        return BaseGeom()->ParentGroup()->AddSound3d(
            footMat.data, footPos.Get(), soundIndex, soundEvent, GetRef(), 0);
    }

    float ZHM3Actor::GetCombatStrength()
    {
        // PC 0x633720: query weapon first, then clamp health, not weapon strength.
        const float strength = GetWeaponStrength();
        const float health = GetHealth();
        return (health < 0.0f ? 0.0f : health) * strength;
    }

    void ZHM3Actor::SetActorState(Glacier::ZActor::ACTORSTATE state)
    {
        switch (state)
        {
        case ACTORSTATE_DEAD:
            if (GetActorState() == ACTORSTATE_AWAKE)
                SendCommand(static_cast<Glacier::ZMSGID>(2149), nullptr, nullptr);
            FreeBreathEmitter();
            RemoveAllMouthEmitters();
            break;
        case ACTORSTATE_AWAKE:
            m_Flags.m_bLeaveBloodTrail = true;
            DisableDrag(false);
            DisablePickupClothes();
            ActivateRagdoll(false, false, false);
            Glacier::ZCheckVisible::m_pCheckVisible->AddSeer(this, 0xFFFF);
            SendCommand(static_cast<Glacier::ZMSGID>(2150), nullptr, nullptr);
            break;
        case ACTORSTATE_UNCONSCIOUS:
            m_Flags.m_bLeaveBloodTrail = false;
            StopAllAnims(false);
            EnableDrag(false);
            EnablePickupClothes();
            CreateAndHideWeapon();
            DropItemsInHand();
            if (GetActorState() == ACTORSTATE_AWAKE)
                SendCommand(static_cast<Glacier::ZMSGID>(2149), nullptr, nullptr);
            break;
        case ACTORSTATE_SLEEPING:
            SendCommand(static_cast<Glacier::ZMSGID>(2151), nullptr, nullptr);
            break;
        default:
            break;
        }
        Glacier::ZActor::SetActorState(state);
        if (state == ACTORSTATE_UNCONSCIOUS)
            ActivateRagdollOrAnim();
    }

    void ZHM3Actor::ShootIntoGround(float* pPosition, bool bOne, bool bTwo)
    {
        // PC 0x63B510 refreshes elevator ownership before the ground query.
        if (m_sActorElevatorInfo.eAEState != AE_NONE && m_rContainingElevator == 0)
            UpdateElevatorState(true);
        if (!m_bShootIntoGround)
            return;
        m_LoadSaveMask |= 0x1000u;
        Glacier::ZActor::ShootIntoGround(pPosition, bOne, bTwo);

        Glacier::ZREF elevatorRef = m_rContainingElevator;
        if (elevatorRef == 0 &&
            (m_sActorElevatorInfo.eAEState == AE_MOVE_INSIDEELEVATOR ||
             m_sActorElevatorInfo.eAEState == AE_MOVE_OUTSIDEELEVATOR ||
             m_sActorElevatorInfo.eAEState == AE_INSIDE_ELEVATOR))
            elevatorRef = m_sActorElevatorInfo.rElevator;
        if (elevatorRef != 0)
        {
            SElevatorBoundsPayload bounds{};
            SendCommand(elevatorRef,
                Glacier::g_pEngineData->RegisterZMsg("GETELEVBOUND", 0, __FILE__, __LINE__), &bounds);
            Glacier::ZGEOM* geometry = bounds.pBounds != nullptr
                ? bounds.pBounds : Glacier::ZGEOM::RefToPtr(elevatorRef);
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position, size;
            geometry->GetRootTM(matrix, position);
            geometry->GetSize(size);
            if (std::fabs(pPosition[0] - position.x) < size.x &&
                std::fabs(pPosition[2] - position.z) < size.z)
            {
                float deltaY = 0.0f;
                SendCommand(elevatorRef,
                    Glacier::g_pEngineData->RegisterZMsg("RequestDeltaY", 0, __FILE__, __LINE__), &deltaY);
                if (GetActorState() != ACTORSTATE_AWAKE)
                    deltaY += 10.0f;
                pPosition[1] = position.y + deltaY;
            }
        }
        if (m_rContainingElevator != 0 && m_sActorElevatorInfo.eAEState == AE_INSIDE_ELEVATOR)
            m_pkBoid->TeleportPositionBoidOnly(Glacier::ZVector3(pPosition));
    }
    void ZHM3Actor::OnPathRequest(uint32_t pathId) { Glacier::ZActor::OnPathRequest(pathId); PreparePath(); }
    void ZHM3Actor::OnPathFinished(uint32_t pathId) { Glacier::ZActor::OnPathFinished(pathId); PreparePath(); }
    void ZHM3Actor::OnPathCanceled(Glacier::ZActor::PATH_CANCEL_REASONS reason) { Glacier::ZActor::OnPathCanceled(reason); PreparePath(); }
    void ZHM3Actor::OnPathCanceledLockedDoor(uint32_t doorRef) { Glacier::ZActor::OnPathCanceledLockedDoor(doorRef); PreparePath(); }
    void ZHM3Actor::OnPathNotify() { Glacier::ZActor::OnPathNotify(); PreparePath(); }
    void ZHM3Actor::OnSound(Glacier::REFTAB* pRooms)
    {
        if (pRooms == nullptr)
            return;
        Glacier::RefRun run;
        pRooms->RunInitNxtRef(&run);
        for (const uint32_t* sound = pRooms->RunNxtRefPtr(&run); sound != nullptr;
            sound = pRooms->RunNxtRefPtr(&run))
        {
            // PC 0x636120 translates sound kinds into the game's perception events.
            int event;
            switch (sound[3])
            {
            case 1: event = 19; break;
            case 2: case 3: case 21: event = 25; break;
            case 4: event = 20; break;
            case 5: event = 23; break;
            case 6: event = 24; break;
            case 7: event = 26; break;
            case 8: event = 29; break;
            case 10: event = 27; break;
            case 11: event = 21; break;
            case 14: event = 22; break;
            case 15: event = 31; break;
            case 16: event = 32; break;
            case 17: event = 30; break;
            case 18: event = 28; break;
            case 19: event = 33; break;
            case 20: event = 34; break;
            default: continue;
            }
            const float* values = reinterpret_cast<const float*>(sound);
            SClothPerception perception{event, values[4], {values[0], values[1], values[2]},
                sound[5], 0, 0, static_cast<float>(Glacier::g_pSysInterface->FrameTime), 0};
            Glacier::ScriptSendCommand(this, static_cast<Glacier::ZMSGID>(0x91F), &perception);
        }
    }

    void ZHM3Actor::Die()
    {
        if (GetActorState() == ACTORSTATE_DEAD)
            return;
        Glacier::ZGEOM* weaponGeom = Glacier::ZGEOM::RefToPtr(m_rWeapon);
        CreateAndHideWeapon();
        auto* weapon = Glacier::geom_cast<Glacier::ZItemWeapon>(weaponGeom);
        if (weapon != nullptr && weapon->GetItemOwner() == this)
        {
            // PC 0x63CA80 calls weapon+0x2F8 (capacity), then +0x2F4 (set count).
            weapon->SetProjectilesInMagazine(weapon->GetProjectilesPerMagazine());
            weapon->SetBulletInChamber(true);
        }
        DropItemsInHand();
        SetActorState(ACTORSTATE_DEAD);
        const Glacier::ZREF actorRef = GetRef();
        SendCommand(Glacier::ZGEOM::RefToPtr(GetActorList()),
            Glacier::g_pEngineData->RegisterZMsg("Msg_SeerDel", 0, __FILE__, __LINE__),
            reinterpret_cast<void*>(static_cast<uintptr_t>(actorRef)));
        Glacier::ZCheckVisible::m_pCheckVisible->RemoveSeer(this);
        if (!m_ExtraFlags.m_bDoNotAddActorToVisionSystem)
            Glacier::ZCheckVisible::m_pCheckVisible->UpdateSeeableActor(this);
        EnablePickupClothes();
        m_Flags.m_bBodyReported = false;
        EnableDrag(false);
        if (m_ExtraFlags.m_bDieWithoutRagdollOneshot)
            m_ExtraFlags.m_bDieWithoutRagdollOneshot = false;
        else
            ActivateRagdollOrAnim();
        SendCommand(Glacier::g_pEngineData->RegisterZMsg("ActorDead", 0, __FILE__, __LINE__), nullptr, nullptr);
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (gameData->m_LevelControl != nullptr)
            gameData->m_LevelControl->CharacterKilled(actorRef);
    }

    void ZHM3Actor::DieByForce(const float* pPos, const float* pDir, float force, uint32_t flags)
    {
        if (GetActorState() == ACTORSTATE_DEAD)
            return;
        CreateAndHideWeapon();
        Glacier::ZActor::DieByForce(pPos, pDir, std::min(force, 1.0f), flags);
        const Glacier::ZREF actorRef = GetRef();
        SendCommand(Glacier::ZGEOM::RefToPtr(GetActorList()),
            Glacier::g_pEngineData->RegisterZMsg("Msg_SeerDel", 0, __FILE__, __LINE__),
            reinterpret_cast<void*>(static_cast<uintptr_t>(actorRef)));
        DropItemsInHand();
        m_rWeapon = 0;
        ActivateRagdollOrAnim();
    }

    void ZHM3Actor::LookAt(uint32_t ref)
    {
        m_ExtraFlags.m_iLookAtTime = 0;
        Glacier::ZActor::LookAt(ref);
    }
    bool ZHM3Actor::WantToLookAt(Glacier::ZGEOM* pGeom, uint8_t priority) { return Glacier::ZActor::WantToLookAt(pGeom, priority); }
    bool ZHM3Actor::VerifyPlayerVisible()
    {
        // PC 0x632B30: visibility also publishes the maximum partial OSD visibility.
        if (m_Flags.m_bHitmanVisible || m_fTension > 30.0f)
            return true;
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* player = game->m_Hitman3;
        if ((player->m_iObjectVisibleFlags[0] & 0x50A0000u) != 0)
            return true;
        Glacier::ZVector3 relative{};
        player->GetRootPoint(relative);
        GetLocalPoint(relative);
        double distance = std::sqrt(static_cast<double>(relative.x) * relative.x +
            static_cast<double>(relative.y) * relative.y + static_cast<double>(relative.z) * relative.z);
        if (distance <= 1.0)
            distance = 1.0;
        const double visibility = static_cast<double>(player->m_fVisionRangeMultiplier) * m_fRelaxedVisionRange / distance;
        if (visibility >= 1.0)
            return true;
        const float percentage = static_cast<float>(visibility * 100.0);
        if (percentage > game->m_OSD->m_fTargetVisibility)
            game->m_OSD->m_fTargetVisibility = percentage;
        return false;
    }

    void ZHM3Actor::DeterminePathLookAt(Glacier::LocomotionInfo* pInfo, float* pMat, float* pPos, float* pLookMat, float* pLookPos)
    {
        if (m_pChair != nullptr || m_sActorElevatorInfo.eAEState == AE_INSIDE_ELEVATOR ||
            m_sActorElevatorInfo.eAEState == AE_MOVE_INSIDEELEVATOR ||
            m_sActorElevatorInfo.eAEState == AE_MOVE_OUTSIDEELEVATOR)
        {
            m_Locomotion.m_LookMode = 0;
            m_Locomotion.m_LookAtTarget = nullptr;
            return;
        }
        Glacier::ZActor::DeterminePathLookAt(pInfo, pMat, pPos, pLookMat, pLookPos);
    }

    bool ZHM3Actor::CanLookAt(Glacier::ZGEOM* pGeom) const
    {
        if (pGeom == nullptr)
            return false;
        if (pGeom->IsDerivedFrom<Glacier::ZPlayer>())
            return Glacier::ZCheckVisible::m_pCheckVisible->IsObjectVisibleToSeer(
                const_cast<ZHM3Actor*>(this), pGeom);
        if ((ZHM3Actor::m_Mask & pGeom->GetObjectId()) == ZHM3Actor::m_Id)
            return static_cast<const ZHM3Actor*>(pGeom)->m_eActorSpecies != eRat;
        return true;
    }

    void ZHM3Actor::UpdatePosition() { Glacier::ZActor::UpdatePosition(); }

    Glacier::Animation::Header* ZHM3Actor::GetCurrentUBAnim(Glacier::ZItem* pRight, Glacier::ZItem* pLeft, bool& bMirror)
    {
        if (m_rDragTarget || !m_bUBHoldAnimsEnabled)
            return nullptr;
        if (!m_Flags.m_bLockUbAnim)
            return Glacier::ZActor::GetCurrentUBAnim(pRight, pLeft, bMirror);
        if (m_Flags.m_bScriptUbAnimActive)
            return m_pScriptUbAnim;
        if (pLeft)
        {
            if (auto* animation = GetItemAssignedUBAnim(pLeft))
                return animation;
        }
        if (pRight)
        {
            if (auto* animation = GetItemAssignedUBAnim(pRight))
            {
                bMirror = ZHM3ItemTool::GetHM3Type(pRight) != EHM3ItemType::eHM3ItemScopeVideoCamera &&
                    ZHM3ItemTool::GetHM3Type(pRight) != EHM3ItemType::eHM3ItemScopeSLRCamera &&
                    ZHM3ItemTool::GetHM3Type(pRight) != EHM3ItemType::eHM3ItemScopeSLRCameraFlash;
                return animation;
            }
        }
        return Glacier::ZActor::GetCurrentUBAnim(pRight, pLeft, bMirror);
    }

    void ZHM3Actor::ShootIntoGroundCallback(Glacier::SExtendedImpactInfo* pImpact)
    {
        // PC 0x637E50 relays only when requested; there is no base callback here.
        if (m_Flags.m_bRelayShootIntoGroundCB)
        {
            auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
            if (level != nullptr)
                level->SetShootIntoGroundData(pImpact);
        }
    }

    Glacier::Animation::ActiveAnimation* ZHM3Actor::ActivateAnimSegmentWithCameraBone(Glacier::Animation::Header* pHeader, int control, float startFrame, float endFrame, float speed)
    {
        auto* active = Glacier::ZLNKOBJ::ActivateAnimSegment(pHeader, control, startFrame, endFrame, speed);
        auto* camera = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_pCameraControl;
        ZASSERT(camera != nullptr);
        if (pHeader->HasBone(Glacier::g_pEngineData->m_AnimationManager, Glacier::eCamera))
            camera->SetAndActivatePositionalCameraFollowCameraBone(this, active);
        return active;
    }

    Glacier::SREF ZHM3Actor::PlaySpeechResource(uint32_t soundIndex, int soundEvent)
    {
        return PlaySpeechResourceWithFilter(soundIndex, soundEvent, 1.0f, 0.0f, 0.0f);
    }

    Glacier::SREF ZHM3Actor::PlaySpeechResourceWithFilter(uint32_t soundIndex, int soundEvent,
        float actorInterval, float globalInterval, float repeatInterval)
    {
        // PC 0x63BA50: all intervals use FrameTime ticks, not wall-clock time.
        const int nowTicks = Glacier::g_pSysInterface->FrameTime.secs;
        const float now = static_cast<float>(static_cast<double>(nowTicks) / 1024.0);
        const auto ticks = [](float seconds)
        {
            return static_cast<int32_t>(static_cast<int64_t>(static_cast<double>(seconds) * 1024.0));
        };
        const auto elapsed = [](int32_t current, int32_t previous)
        {
            return static_cast<int32_t>(static_cast<uint32_t>(current) - static_cast<uint32_t>(previous));
        };
        if (IsSpeechPlaying() ||
            elapsed(nowTicks, ticks(m_fTimeSinceLastOneliner)) < ticks(actorInterval) ||
            elapsed(nowTicks, ticks(m_TimeOfLastAnyActorSpeech)) < ticks(globalInterval))
            return 0;

        const Glacier::SREF soundRef = Glacier::ZLNKWHANDS::PlaySpeechResource(soundIndex, soundEvent);
        auto* sound = Glacier::g_pEngineData->SRefToPtr(soundRef);
        if (sound == nullptr)
            return 0;
        const uint32_t originalSound = sound->m_rSound;
        auto* packed = Glacier::g_pSysInterface->GetSoundDll()->GetPackedObject(originalSound);
        auto* dialog = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_DialogControl;
        if (packed == nullptr || packed->m_Type != Glacier::ZAudioTypes::Sound || dialog == nullptr)
            return 0;

        const int32_t lastPlayed = dialog->GetLastTimeOfSpeech(originalSound);
        if (lastPlayed == 0 || elapsed(ticks(now), lastPlayed) >= ticks(repeatInterval))
        {
            dialog->SetLastTimeOfSpeech(originalSound, Glacier::g_pSysInterface->FrameTime.secs);
            m_TimeOfLastAnyActorSpeech = now;
            m_fTimeSinceLastOneliner = now;
        }
        else
        {
            Glacier::ZSoundObject::DestroyAndRelease(sound);
        }
        // PC also returns the allocated SREF after a repeat rejection; resolution then fails.
        return soundRef;
    }

    void ZHM3Actor::SetWeapon(Glacier::ZREF rWeapon)
    {
        if (m_rWeapon != 0)
            return;

        Glacier::ZGEOM* pWeaponGeom = Glacier::ZGEOM::RefToPtr(rWeapon);
        if (pWeaponGeom == nullptr ||
            (Glacier::ZItemWeapon::m_Mask & pWeaponGeom->GetObjectId()) != Glacier::ZItemWeapon::m_Id)
        {
            return;
        }

        if ((ZHM3ItemWeapon::m_Mask & pWeaponGeom->GetObjectId()) == ZHM3ItemWeapon::m_Id)
        {
            StoreWeaponAnimHandle(ZHM3ItemTool::GetHM3ItemTemplateWeapon(static_cast<ZHM3ItemWeapon*>(pWeaponGeom)));
        }

        m_rWeapon = rWeapon;
        m_Flags.m_bWeaponCreated = true;
        m_rWeaponTemplate = static_cast<Glacier::ZItemWeapon*>(pWeaponGeom)->GetItemTemplate()->GetRef();
    }

    Glacier::ZREF ZHM3Actor::GetWeapon() const { return m_rWeapon; }
    void ZHM3Actor::SetWeaponTemplate(Glacier::ZREF rTemplate)
    {
        // PC 0x6393E0 refreshes reload handles before storing the reference.
        if (auto* weaponTemplate = Glacier::ZGEOM::RefToPtr(rTemplate))
            StoreWeaponAnimHandle(static_cast<ZHM3ItemTemplateWeapon*>(weaponTemplate));
        m_rWeaponTemplate = rTemplate;
    }
    Glacier::ZREF ZHM3Actor::GetWeaponTemplate() const { return m_rWeaponTemplate; }

    // PC slot 414, 0x633380: FMUL float accuracy at 0x633522; 0x63340C stores wantSoundEvent at weapon+0xD9.
    // SI 0x6A68A0/0x6A6970 forward four stack arguments through +0x678; RET 0x10 at 0x633674.
    void ZHM3Actor::FireWeapon(Glacier::ZREF weapon, bool useAimTarget, float accuracy, bool wantSoundEvent)
    {
        if (Glacier::g_pEngineData->GetSceneCom()->GetSceneRef("HitmanDisabled") != 0 ||
            CurrentLnkActionId() == 12 || CurrentLnkActionId() == 13)
            return;
        auto* pWeapon = static_cast<Glacier::ZItemWeapon*>(Glacier::ZGEOM::RefToPtr(weapon));
        if (pWeapon == nullptr)
            return;
        pWeapon->m_bWantSoundEvent = wantSoundEvent;
        Glacier::ZMat3x3 fireMat, rootMat;
        Glacier::ZVector3 firePos, rootPos;
        pWeapon->GetFirePosition(&fireMat, &firePos);
        pWeapon->GetItemRootTM(rootMat, rootPos);
        Glacier::vmmul(firePos, rootMat);
        Glacier::mmmul(fireMat, rootMat);
        firePos += rootPos;
        Glacier::ZVector3 target{};
        if (useAimTarget)
        {
            if (!GetAimTarget(target))
                return;
        }
        else
            target = firePos - Glacier::ZVector3(&fireMat.data[6]) * 100.0f;

        const float randomX = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * 2.0f - 1.0f;
        Glacier::ZVector3 offset = Glacier::ZVector3(fireMat.data) * randomX;
        const float randomY = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * 2.0f - 1.0f;
        offset += Glacier::ZVector3(&fireMat.data[3]) * randomY;
        const Glacier::ZVector3 delta = target - firePos;
        const double spreadValue = std::sqrt(static_cast<double>(delta.x) * delta.x +
            static_cast<double>(delta.y) * delta.y + static_cast<double>(delta.z) * delta.z) * accuracy * 0.0099999998f;
        float spread = static_cast<float>(spreadValue);
        if (spreadValue > 120.0)
        {
            spread = 120.0f;
            double adjustment = (static_cast<double>(Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)) * 2.0 - 1.0) * 3.0;
            if (adjustment < 0.0)
            {
                adjustment -= 1.0;
                spread = 140.0f;
            }
            offset.y = static_cast<float>(offset.y + adjustment);
        }
        Glacier::vsetlen(offset, spread);
        target += offset;
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        Glacier::ZREF aimTarget = 0;
        if (GetAimTarget(aimTarget) && aimTarget == game->m_rPlayer)
        {
            Glacier::ZVector3 movement = game->m_Hitman3->GetMovementVector();
            Glacier::vscalar(movement, 1.0f - static_cast<float>(game->GetDifficulty()) * 0.25f);
            target += movement;
        }
        pWeapon->SetTarget(&target);
        FireShotNotify();
        pWeapon->SetState(Glacier::IS_ACTIVATE, nullptr);
        pWeapon->SetState(Glacier::eIS_NORMAL, nullptr);
    }

    void ZHM3Actor::Bite(int animIndex, float* pPosition, float* pDirection, float damage, float callbackFrame)
    {
        if (CurrentLnkActionId() != 0)
            return;
        Glacier::ZVector3 direction(pDirection);
        Glacier::vneg(direction);
        pDirection[0] = direction.x;
        pDirection[1] = direction.y;
        pDirection[2] = direction.z;
        Glacier::ZMat3x3 matrix;
        Glacier::createmat(matrix, direction, nullptr);
        auto* action = Glacier::ZLnkAction::s_LinkActionPool.Alloc<ZHM3ActorBite>(this,
            Glacier::g_pEngineData->m_AnimationManager->FromIndex(animIndex), damage, callbackFrame,
            Glacier::ZVector3(pPosition), matrix);
        RunLnkAction(action);
    }

    void ZHM3Actor::Punch(bool rightHand)
    {
        if (CurrentLnkActionId() != 0)
            return;
        Glacier::ZAnimVariationHandle handle = m_pPunchUnarmed;
        int damage = 10;
        Glacier::ZItemWeapon* weapon = GetRHandWeapon();
        if (weapon != nullptr && weapon->GetItemTemplate()->GetItemHands() == Glacier::IH_TWOHANDED)
        {
            handle = m_pPunchTwoHanded;
            damage = 12;
        }
        else if (rightHand && IsRHandWeaponOneHanded())
        {
            handle = m_pPunchOneHanded;
            damage = 7;
        }
        auto* action = Glacier::ZLnkAction::s_LinkActionPool.Alloc<ZHM3ActorPunch>(this, rightHand,
            ResolveActorAnim(this, handle), damage);
        RunLnkAction(action);
    }

    void ZHM3Actor::StunGunAttack()
    {
        if (CurrentLnkActionId() != 0)
            return;
        auto* action = static_cast<ZHM3ActorAttackWithStunGun*>(CreateLnkAction(0x20000011));
        action->m_pAnim = ResolveActorAnim(this, m_pStunGunAttack);
        RunLnkAction(action);
    }

    void ZHM3Actor::ThrowKnifeAtRef(Glacier::ZREF rKnife, Glacier::ZREF rTarget)
    {
        Glacier::ZGEOM* pTarget = Glacier::ZGEOM::RefToPtr(rTarget);
        Glacier::ZGEOM* pKnife = Glacier::ZGEOM::RefToPtr(rKnife);
        ZASSERT(pTarget && pKnife);
        if (!pTarget || !pKnife)
            return;
        Glacier::ZVector3 targetPos{};
        if (pTarget->IsDerivedFrom<Glacier::ZCTRLIKLNKOBJ>())
        {
            Glacier::ZMat3x3 targetMat;
            static_cast<Glacier::ZCTRLIKLNKOBJ*>(pTarget)->GetFocusMatPos(targetMat.data, targetPos.Get());
        }
        pTarget->GetRootPoint(targetPos);
        auto* pThrower = static_cast<ZKnifeThrower*>(pKnife->AddEvent("ZGEOM_KnifeThrower"));
        if (pThrower)
        {
            pThrower->InitializeThrow(targetPos);
            pThrower->m_rOwner = GetRef();
        }
    }

    void ZHM3Actor::ActivateRagdollOrAnim()
    {
        if (m_ExtraFlags.m_bDieWithoutRagdollOrAnim || m_ExtraFlags.m_bDieWithoutRagdollOneshot || m_pDeathAnim != nullptr)
            return;
        if (!m_ExtraFlags.m_bDoNotMoveHipOutOfGeometry)
            MoveHipOutOfGeometry();
        m_ExtraFlags.m_bDoNotMoveHipOutOfGeometry = false;
        const bool rigidBodyFallback = m_Flags.m_bUseRigidBodyOnPush;
        if (!Glacier::ZSysInterface::GetOption("AlwaysUseDieAnims", nullptr) && ActivateRagdoll(true, true, false))
        {
            if (!m_Flags.m_bNearDeath)
                HitRagdoll(m_vLastHitPos, m_vLastHitDir, m_fLastHitForce);
            return;
        }
        const auto resolve = [this](const char* name)
        {
            return ResolveActorAnim(this, GetAnimVariationHandle(name));
        };
        Glacier::Animation::Header* anim = nullptr;
        if (!IsOnStairs() && !IsInElevator())
        {
            const Glacier::ZBone* bones = GetBoneModifier()->GetBones(this);
            const Glacier::ZVector3 headPosition = bones[GetBoneNrFromId(7)]._Pos;
            const Glacier::ZBone& spine = bones[GetBoneNrFromId(2)];
            const Glacier::ZVector3 facing(spine._Mat.data);
            bool forward;
            if (Glacier::vlen2(m_vLastHitDir) > 0.0f)
            {
                Glacier::ZVector3 localDirection = m_vLastHitDir;
                BaseGeom()->GetLocalVect(localDirection);
                forward = Glacier::vdot(localDirection, facing) > 0.0f;
            }
            else
                forward = Glacier::vdot(headPosition - spine._Pos, facing) < 0.0f;
            anim = resolve(forward ? "/Die/Forward" : "/Die/Backward");
            const float slope = std::max(std::fabs(m_ContactNormal.x), std::fabs(m_ContactNormal.z));
            if (anim != nullptr && std::fabs(m_ContactNormal.y) > slope && slope > 0.029999999f)
                anim = nullptr;
        }
        if (anim == nullptr)
            anim = resolve("/Die/Die_OnSpot");
        if (anim != nullptr && !Glacier::ZIKLNKOBJ::CanPlayAnimSegment(anim, 0.0f,
            static_cast<float>(anim->m_Frames - 1), false))
            anim = rigidBodyFallback ? nullptr : resolve("/Die/Die_OnSpot");
        StopAllAnims(false);
        if (anim != nullptr)
            m_pDeathAnim = ActivateAnim(anim, 1);
        else if (rigidBodyFallback)
        {
            Glacier::SRigidBodyVelocity velocity{};
            Glacier::mreset(velocity.m_mOldMat);
            Glacier::mreset(velocity.m_mMat);
            ActivateRigidBody(&velocity);
        }
    }

    void ZHM3Actor::ActivateRagdollNextFrame()
    {
        m_Flags.m_iRagdollAtNextFrame = 1;
    }

    void ZHM3Actor::InitializeHitpoints(float hitpoints)
    {
        m_fStartingHitpoints = hitpoints;
        m_fHitpoints = hitpoints;
    }

    void ZHM3Actor::SetHitpoints(float hitpoints) { m_fHitpoints = hitpoints; }
    float ZHM3Actor::GetHitpoints() const { return m_fHitpoints; }
    float ZHM3Actor::TakeDamage(float damage)
    {
        m_fHitpoints -= damage;
        return m_fHitpoints;
    }

    float ZHM3Actor::GetHealth() const
    {
        return m_fStartingHitpoints <= 0.0f ? 0.0f : m_fHitpoints / m_fStartingHitpoints;
    }

    float ZHM3Actor::GetWeaponStrength()
    {
        Glacier::ZGEOM* pTemplateGeom = Glacier::ZGEOM::RefToPtr(GetWeaponTemplate());
        if (pTemplateGeom == nullptr ||
            (ZHM3ItemTemplateWeapon::m_Mask & pTemplateGeom->GetObjectId()) != ZHM3ItemTemplateWeapon::m_Id)
        {
            return 0.0f;
        }

        return static_cast<ZHM3ItemTemplateWeapon*>(pTemplateGeom)->GetWeaponStrength();
    }

    bool ZHM3Actor::IsDragEnabled() const { return m_Flags.m_bDrageActionActive; }

    Glacier::ZItemTemplate* ZHM3Actor::GetItemTemplate(Glacier::ZREF rTemplate)
    {
        Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(rTemplate);
        if (pGeom == nullptr || (Glacier::ZItemTemplate::m_Mask & pGeom->GetObjectId()) != Glacier::ZItemTemplate::m_Id)
            return nullptr;
        return static_cast<Glacier::ZItemTemplate*>(pGeom);
    }

    Glacier::ZItem* ZHM3Actor::CreateItemFromItemTemplate(Glacier::ZREF rTemplate)
    {
        if (FindEvent("Inventory") == nullptr)
            AddEvent("ZGEOM_Inventory");
        Glacier::ZItemTemplate* pTemplate = GetItemTemplate(rTemplate);
        if (pTemplate == nullptr)
            return nullptr;

        Glacier::ZItem* pItem = pTemplate->CreateItem(
            Glacier::g_pEngineData->m_pRoot,
            Glacier::ZItemTemplate::kItemGroupId,
            false,
            false);
        if (pItem != nullptr)
            pItem->SetItemOwner(GetRef(), BaseGeom()->ParentGroup(), true, true);
        return pItem;
    }

    bool ZHM3Actor::ActivateItem(Glacier::ZREF rItem, int action)
    {
        Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(rItem);
        ZASSERT(action == 7 || action == 8);
        if ((action != 7 && action != 8) || pGeom == nullptr || CurrentLnkActionId() != 0)
            return false;
        AddAction(action, rItem);
        return true;
    }

    bool ZHM3Actor::ConcealItem(Glacier::ZREF rItem, bool rightHand)
    {
        Glacier::ZItem* pItem = Glacier::ZGEOM::RefCast<Glacier::ZItem>(rItem);
        if (pItem == nullptr)
            return false;
        Glacier::ZItem* pExpected = rightHand ? GetRHandItem() : GetLHandItem();
        if (pExpected != pItem)
            return false;

        const uint32_t action = rightHand ? 6u : 5u;
        if (CurrentLnkActionId() != action)
            AddAction(static_cast<int>(action), 0);
        return true;
    }

    void ZHM3Actor::EnablePickupClothes()
    {
        if (!m_Flags.m_bWearingClothes || m_Flags.m_bTakeClothesActionActive)
            return;

        auto* suit = Glacier::ZGEOM::RefCast<ZHM3HmAs>(m_rHitmanAs);
        auto* resources = Glacier::g_pEngineData->m_pLocaleResources;
        const char* actionName = resources->GetResourceText("AllLevels/Actions", "TakeClothes");
        Glacier::zstring localized(actionName);
        if (suit)
        {
            localized.append(" ", 1);
            // PC 0x63F890 reads HmAs +0x9C (ExtraOptionName), not footwear +0x50.
            const char* extra = resources->GetResourceText("AllLevels", suit->ExtraOptionName.c_str());
            localized.append(extra, static_cast<uint32_t>(std::strlen(extra)));
        }
        const auto message = Glacier::g_pEngineData->RegisterZMsg("MSG_CHANGECLOTHES", 0, __FILE__, __LINE__);
        ZASSERT(message != 0);
        Glacier::ZAction::AddAction(this, localized.c_str(), actionName,
            Glacier::AT_CLOTHES, message, GetRef(), 40, 200);
        m_Flags.m_bTakeClothesActionActive = true;
        m_ExtraFlags.m_bClothActionShown = false;
    }

    void ZHM3Actor::DisablePickupClothes()
    {
        if (!m_Flags.m_bTakeClothesActionActive)
            return;

        auto* suit = Glacier::ZGEOM::RefCast<ZHM3HmAs>(m_rHitmanAs);
        auto* resources = Glacier::g_pEngineData->m_pLocaleResources;
        Glacier::zstring localized(resources->GetResourceText("AllLevels/Actions", "TakeClothes"));
        if (suit)
        {
            localized.append(" ", 1);
            const char* extra = resources->GetResourceText("AllLevels", suit->ExtraOptionName.c_str());
            localized.append(extra, static_cast<uint32_t>(std::strlen(extra)));
        }
        RemoveCUIAction(this, localized.c_str());
        m_Flags.m_bTakeClothesActionActive = false;
    }
    bool ZHM3Actor::IsWearingClothes() const { return m_Flags.m_bWearingClothes; }
    void ZHM3Actor::OnHitmanChangedClothes() {}
    Glacier::ZREF ZHM3Actor::GetHitmanAs() const { return m_rHitmanAs; }
    Glacier::ZREF ZHM3Actor::GetActorProperties() const { return m_rActorProperties; }

    void ZHM3Actor::SetScriptUBAnim(Glacier::Animation::Header* pAnim, bool bActive)
    {
        m_Flags.m_bScriptUbAnimActive = bActive;
        if (bActive)
            m_pScriptUbAnim = pAnim;
    }

    uint32_t ZHM3Actor::GetDeadBodyFlags(ZHM3Actor* pActor)
    {
        if (pActor == nullptr)
            return 0x40;

        Glacier::ZVector3 actorPos{};
        pActor->GetRootPoint(actorPos);

        uint32_t flags = m_iMaxBody == 0 ? 0x40u : 0u;
        bool found = false;
        for (uint32_t i = 0; i < static_cast<uint8_t>(m_iMaxBody); ++i)
        {
            if (m_BodyArray[i].pBody != pActor)
                continue;

            found = true;
            if (!m_BodyArray[i].bNude && !pActor->IsWearingClothes())
                flags |= 0x20;

            Glacier::ZVector3 oldPos{
                static_cast<float>(m_BodyArray[i].oldpos[0]),
                static_cast<float>(m_BodyArray[i].oldpos[1]),
                static_cast<float>(m_BodyArray[i].oldpos[2])};
            if (Glacier::vdist(oldPos, actorPos) > 200.0f)
                flags |= 0x80;
            break;
        }

        if (!found)
            flags |= 0x40;
        if (pActor->GetActorState() == ACTORSTATE_UNCONSCIOUS)
            flags |= 0x4000;
        if (!pActor->IsWearingClothes())
            flags |= 0x8000;

        Glacier::ZVector3 hitmanPos{};
        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        Glacier::ZGEOM* pHitman = pGameData != nullptr ? Glacier::ZGEOM::RefToPtr(pGameData->m_rPlayer) : nullptr;
        if (pHitman != nullptr)
        {
            pHitman->GetRootPoint(hitmanPos);
            if (Glacier::vdist(actorPos, hitmanPos) < 500.0f)
                flags |= 0x100;
        }
        return flags;
    }

    void ZHM3Actor::StartDrag(Glacier::ZREF rActor)
    {
        m_iDragParticle = 0;
        m_pDragPerson = Glacier::ZGEOM::RefCast<Glacier::ZIKLNKOBJ>(rActor);
        ZASSERT(m_pDragPerson != nullptr);
        if (m_pDragPerson != nullptr)
        {
            m_iDragBone = m_pDragPerson->IsDerivedFrom<Glacier::ZLNKOBJ>()
                ? static_cast<int8_t>(m_pDragPerson->GetBoneNrFromId(20))
                : -1;
        }
        DisableDrag(true);
    }

    void ZHM3Actor::EndDrag()
    {
        Glacier::ZBoneModifyBase* boneModifier = GetBoneModifier();
        boneModifier->UnfixParticle(1);
        boneModifier->UnfixParticle(10);
        boneModifier->UnfixParticle(11);
        boneModifier->UnfixParticle(14);
        boneModifier->UnfixParticle(15);
        m_iDragParticle = 0;
        ActivateRagdoll(true, true, false);
        m_pDragPerson = nullptr;
        RemoveCUIAction(this, "DropBody");
        EnableDrag(true);
    }

    bool ZHM3Actor::GetAutoAimTarget() const { return m_Flags.m_bIsAutoaimTarget; }
    void ZHM3Actor::SetAutoAimTarget(bool enabled) { m_Flags.m_bIsAutoaimTarget = enabled; }

    void ZHM3Actor::StoreUBHoldAnims()
    {
        m_pUB_Hold_Toolbox = GetAnimHeaderFromHandleName("/UB/UB_Hold_Toolbox");
        m_pUB_Hold_Suitcase = GetAnimHeaderFromHandleName("/UB/UB_Hold_Suitcase");
        m_pUB_CarryBox = GetAnimHeaderFromHandleName("/UpperBody/CarryBox");
        m_pUB_HoldCoffeeCup = GetAnimHeaderFromHandleName("/_Special/HoldCoffeeCup");
        m_pUB_Hold_Tray = GetAnimHeaderFromHandleName("/UB/UB_Hold_Tray");
        m_pUB_Hold_Camera = GetAnimHeaderFromHandleName("/UB/UB_Hold_Camera");
        m_pUB_Hold_Glass = GetAnimHeaderFromHandleName("/UB/UB_Hold_Glass");
        m_pUB_Hold_Bottle = GetAnimHeaderFromHandleName("/UB/UB_Hold_Bottle");
        m_pUB_Hold_Crate = GetAnimHeaderFromHandleName("/UB/UB_Hold_Crate");
        m_pUB_Carry_Bucket = GetAnimHeaderFromHandleName("/_Special/UB_Carry_Bucket");
        m_pUB_Carry_Bible = GetAnimHeaderFromHandleName("/_Special/UB_Carry_Bible");
        m_pUB_Hold_Camera_Spec = GetAnimHeaderFromHandleName("/_Special/UB_Hold_Camera");
        m_pUB_Hold_Cane = GetAnimHeaderFromHandleName("/_Special/UB_Hold_Cane");
        m_pUB_Hold_Mobile = GetAnimHeaderFromHandleName("/UB/UB_Hold_Mobile");
        m_pUB_Hold_Miv = GetAnimHeaderFromHandleName("/_Special/UB_Hold_Miv");
        m_pUB_Hold_Champagne = GetAnimHeaderFromHandleName("/Eat_Drink/UB_Hold_Champagne");
        MapUBHoldAnimsToIdx();
    }

    void ZHM3Actor::MapUBHoldAnimsToIdx()
    {
        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData == nullptr)
            return;

        const int count = pGameData->m_ItemTemplates.Count();
        for (int i = 0; i < count; ++i)
        {
            Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(pGameData->m_ItemTemplates.GetRefNr(i));
            if (pGeom == nullptr)
                continue;

            const uint32_t objectId = pGeom->GetObjectId();
            const char* actorHoldAnimName = nullptr;
            int* pActorHoldAnimIdx = nullptr;
            if ((ZHM3ItemTemplate::m_Mask & objectId) == ZHM3ItemTemplate::m_Id)
            {
                ZHM3ItemTemplate* pTemplate = static_cast<ZHM3ItemTemplate*>(pGeom);
                actorHoldAnimName = pTemplate->m_szActorHoldAnim.c_str();
                pActorHoldAnimIdx = &pTemplate->m_nActorHoldAnimIdx;
            }
            else if ((ZHM3ItemTemplateContainer::m_Mask & objectId) == ZHM3ItemTemplateContainer::m_Id)
            {
                ZHM3ItemTemplateContainer* pTemplate = static_cast<ZHM3ItemTemplateContainer*>(pGeom);
                actorHoldAnimName = pTemplate->m_szActorHoldAnim.c_str();
                pActorHoldAnimIdx = &pTemplate->m_nActorHoldAnimIdx;
            }

            if (pActorHoldAnimIdx == nullptr)
                continue;
            // PC 0x639C10 passes the template handle name, not a resolved header's resource name.
            const int index = GetUBHoldAnimIndex(actorHoldAnimName);
            if (index != -1)
                *pActorHoldAnimIdx = index;
        }
    }

    Glacier::Animation::Header* ZHM3Actor::GetItemAssignedUBAnim(Glacier::ZItem* pItem)
    {
        if (pItem == nullptr)
            return nullptr;
        Glacier::ZItemTemplate* pTemplate = pItem->GetItemTemplate();
        if (pTemplate == nullptr)
            return nullptr;
        int index = -1;
        if (pItem->IsDerivedFrom<ZHM3Item>())
            index = static_cast<ZHM3ItemTemplate*>(pTemplate)->m_nActorHoldAnimIdx;
        else if (pItem->IsDerivedFrom<ZHM3ItemContainer>())
            index = static_cast<ZHM3ItemTemplateContainer*>(pTemplate)->m_nActorHoldAnimIdx;
        Glacier::Animation::Header* const animations[] = {
            m_pUB_Hold_Toolbox, m_pUB_Hold_Suitcase, m_pUB_CarryBox, m_pUB_HoldCoffeeCup,
            m_pUB_Hold_Tray, m_pUB_Hold_Camera, m_pUB_Hold_Glass, m_pUB_Hold_Bottle,
            m_pUB_Hold_Crate, m_pUB_Carry_Bucket, m_pUB_Carry_Bible, m_pUB_Hold_Camera_Spec,
            m_pUB_Hold_Cane, m_pUB_Hold_Mobile, m_pUB_Hold_Miv, m_pUB_Hold_Champagne, m_unknownAnimA30};
        return index >= 0 && index < 17 ? animations[index] : nullptr;
    }

    void ZHM3Actor::LoadSaveActor(Glacier::ZPackedInput* pInput)
    {
        if (pInput == nullptr)
            return;
        // PC 0x63F480, with inline exchanges from 0x63C220/0x63F3B0/0x63E050.
        char characterType = static_cast<char>(m_eCharacterType);
        pInput->Exchange("m_eCharacterType", characterType);
        m_eCharacterType = static_cast<eCharacterType>(characterType);
        pInput->Exchange("value", m_PushAnnoyance.value);
        pInput->Exchange("m_fTime", m_PushAnnoyance.m_fTim);
        pInput->Exchange("m_fMax", m_PushAnnoyance.m_fMax);
        pInput->Exchange("m_fMin", m_PushAnnoyance.m_fMin);
        int16_t loadSaveMask = static_cast<int16_t>(m_LoadSaveMask);
        pInput->Exchange("LoadSaveMask", loadSaveMask);
        m_LoadSaveMask = static_cast<uint16_t>(loadSaveMask);
        char bodyPosition = static_cast<char>(m_eBodyPosition);
        pInput->Exchange("m_eBodyPosition", bodyPosition);
        m_eBodyPosition = static_cast<EActorBodyPosition>(bodyPosition);
        char sittingDetails = static_cast<char>(m_eSittingDetails);
        pInput->Exchange("m_eSittingDetails", sittingDetails);
        m_eSittingDetails = static_cast<ESittingDetails>(sittingDetails);
        int32_t flags = static_cast<int32_t>(m_Flags.m_LoadSaveMask);
        pInput->Exchange("MFlagsLoadSaveMask", flags);
        m_Flags.m_LoadSaveMask = static_cast<uint32_t>(flags);
        char species = static_cast<char>(m_eActorSpecies);
        pInput->Exchange("m_eActorSpecies", species);
        m_ActorSpeciesValue = static_cast<uint32_t>(species);
        for (int i = 0; i < static_cast<uint8_t>(m_iMaxBody); ++i)
        {
            pInput->Exchange("pBody", m_BodyArray[i].pBody);
            pInput->Exchange("oldPos", m_BodyArray[i].oldpos);
            pInput->Exchange("bNude", m_BodyArray[i].bNude);
        }
        char pushedLevel = static_cast<char>(m_eLastPushedLevel);
        pInput->Exchange("m_eLastPushedLevel", pushedLevel);
        m_eLastPushedLevel = static_cast<eInterestLevel>(pushedLevel);
        pInput->Exchange("rFrom", m_sActorElevatorInfo.rFrom);
        pInput->Exchange("rTo", m_sActorElevatorInfo.rTo);
        pInput->Exchange("rElevator", m_sActorElevatorInfo.rElevator);
        char elevatorState = static_cast<char>(m_sActorElevatorInfo.eAEState);
        pInput->Exchange("eAEState", elevatorState);
        m_sActorElevatorInfo.eAEState = static_cast<eActorElevatorState>(elevatorState);
        pInput->ExchangeArray("vLinkEndPos", m_sActorElevatorInfo.vLinkEndPos.Get(), 3);
        pInput->Exchange("secs", m_sActorElevatorInfo.tEndPosReqTime.secs);
        pInput->Exchange("nCellIdx", m_sActorElevatorInfo.nCellIdx);
        pInput->Exchange("bMoving", m_sActorElevatorInfo.bMoving);
        pInput->Exchange("loadSaveMask2", m_ExtraFlags.loadSaveMask2);
        pInput->Exchange("m_CurrentDoorGeom", m_UseDoorInfo.m_CurrentDoorGeom);
        pInput->Exchange("m_LastDoorPing", m_UseDoorInfo.m_LastDoorPing);
        pInput->Exchange("m_LastDirectPathQuery", m_UseDoorInfo.m_LastDirectPathQuery);
        pInput->Exchange("m_HasPausedSecs", m_UseDoorInfo.m_HasPausedSecs);
        pInput->ExchangeArray("m_DoorNormal", &m_UseDoorInfo.m_DoorNormal.x, 3);
        pInput->Exchange("m_LoadSaveMask", m_UseDoorInfo.m_LoadSaveMask);
    }

    void ZHM3Actor::ActivateRigidBody(Glacier::SRigidBodyVelocity const* suppliedVelocity)
    {
        Glacier::ZGROUP* parent = BaseGeom()->ParentGroup();
        Glacier::ZEventBase* rigidBody = parent->AddEvent("ZGEOM_QRigidBody");
        if (rigidBody == nullptr)
            return;
        StopAllAnims(false);
        const Glacier::ZBone* bones = GetBoneModifier()->GetBones(this);
        SetDefaultBones(bones, GetBoneDefinitions());
        GetBoneModifier()->m_bPassive = true;
        m_bUpdatePosition = false;
        m_ExtraFlags.m_bRigidBodyInUse = true;
        Glacier::SRigidBodyVelocity velocity;
        if (suppliedVelocity != nullptr)
            velocity = *suppliedVelocity;
        else
        {
            parent->GetRootTM(velocity.m_mOldMat, velocity.m_vOldPos);
            auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            Glacier::ZMat3x3 hitmanMatrix;
            Glacier::ZVector3 hitmanPosition;
            gameData->m_Hitman3->BaseGeom()->ParentGroup()->GetRootTM(hitmanMatrix, hitmanPosition);
            Glacier::ZVector3 axis;
            const Glacier::ZVector3 up{0.0f, 1.0f, 0.0f};
            Glacier::vcross(axis, Glacier::ZVector3(hitmanMatrix.data), up);
            Glacier::vnorm(axis);
            velocity.m_mMat = velocity.m_mOldMat;
            Glacier::ZMat3x3 rotation;
            Glacier::mrotaxis(rotation.data, 5.0f, axis.x, axis.y, axis.z);
            Glacier::mmmul(velocity.m_mMat.data, rotation.data);
            velocity.m_vPos = velocity.m_vOldPos - Glacier::ZVector3(hitmanMatrix.data) * 40.0f;
            velocity.m_fTime = 0.017999999f;
        }
        rigidBody->Call(32, &velocity,
            Glacier::g_pEngineData->RegisterZMsg("SetVelocity", 0, __FILE__, __LINE__));
    }

    void ZHM3Actor::SetNeedValue(int need, float value)
    {
        switch (need)
        {
        case 1: m_fHunger = value; break;
        case 2: m_fThirst = value; break;
        case 3: m_fToilet = value; break;
        case 4: m_fInterest = value; break;
        default: break;
        }
    }

    float ZHM3Actor::GetNeedValue(int need) const
    {
        switch (need)
        {
        case 1: return m_fHunger;
        case 2: return m_fThirst;
        case 3: return m_fToilet;
        case 4: return m_fInterest;
        default: return 0.0f;
        }
    }

    int ZHM3Actor::GetHighestNeed(float minimum) const
    {
        int result = 1;
        float value = m_fHunger;
        if (value < m_fThirst) { result = 2; value = m_fThirst; }
        if (value < m_fToilet) { result = 3; value = m_fToilet; }
        if (value < m_fInterest) { result = 4; value = m_fInterest; }
        return value >= minimum ? result : 0;
    }

    void ZHM3Actor::SetNeedDuration(int need, float duration)
    {
        const float rate = 100.0f / duration;
        switch (need)
        {
        case 1: m_fHungerTime = rate; break;
        case 2: m_fThirstTime = rate; break;
        case 3: m_fToiletTime = rate; break;
        case 4: m_fInterestTime = rate; break;
        default: break;
        }
    }

    void ZHM3Actor::ForceObjectVisibleUpdate(Glacier::ZREF ref, uint32_t flags, uint32_t extra)
    {
        uint32_t payload[3] = {ref, flags, extra};
        SendCommand(static_cast<Glacier::ZMSGID>(0x922), payload, nullptr);
    }

    void ZHM3Actor::UpdateHitmanDistanceState(float distance)
    {
        const bool changed = distance <= 300.0f ? (m_LoadSaveMask & 0x20u) == 0 : (m_LoadSaveMask & 0x20u) != 0;
        m_LoadSaveMask = static_cast<uint16_t>((m_LoadSaveMask & ~0x20u) | (distance <= 300.0f ? 0x20u : 0u));
        if (changed)
        {
            ZHM3GameData* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            ForceObjectVisibleUpdate(gameData != nullptr ? gameData->m_rPlayer : 0, 0, 0);
        }
    }

    void ZHM3Actor::CheckHitmanVicinity(float distance)
    {
        const int threshold = distance <= 300.0f ? 1536 : 6144;
        if (Glacier::g_pSysInterface->FrameTime.secs - m_tBeganSeeingHitmanRunning.secs > threshold)
        {
            m_LoadSaveMask |= 0x8u;
            ZHM3GameData* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            ForceObjectVisibleUpdate(gameData != nullptr ? gameData->m_rPlayer : 0, 0, 0);
        }
    }

    void ZHM3Actor::CheckRunningHitman(float)
    {
        if (Glacier::g_pSysInterface->FrameTime.secs - m_tBeganSeeingHitmanStealthy.secs > 3072)
        {
            m_LoadSaveMask |= 0x10u;
            ZHM3GameData* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            ForceObjectVisibleUpdate(gameData != nullptr ? gameData->m_rPlayer : 0, 0, 0);
        }
    }

    bool ZHM3Actor::CheckArmedHitman(float distance)
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!gameData || !gameData->m_Hitman3 || !gameData->m_pDifficultySettings)
            return false;
        Glacier::ZItem* items[] = {gameData->m_Hitman3->GetRHandItem(), gameData->m_Hitman3->GetLHandItem()};
        if (items[0] == nullptr && items[1] == nullptr)
            return false;
        const bool guard = m_eCharacterType == eCharacterType_OptionalTarget ||
            m_eCharacterType == eCharacterType_Enemy || m_eCharacterType == eCharacterType_Target ||
            m_eCharacterType == eCharacterType_Policeman;
        const SDifficultySettings& difficulty = gameData->m_pDifficultySettings->aSettings[gameData->GetDifficulty()];
        const float smallRange = (guard ? difficulty.fsmallweaponvisiblemultipliergrd
                                        : difficulty.fsmallweaponvisiblemultiplierciv) * 500.0f;
        bool visiblyArmed = (m_LoadSaveMask & 2u) != 0;
        for (int i = 0; i < 2; ++i)
        {
            Glacier::ZItem* item = items[i];
            if (item == nullptr)
                continue;
            if (ZHM3ItemTool::GetHM3Type(item) == EHM3ItemType::eHM3CC_FiberWire_01 &&
                !gameData->m_Hitman3->IsFiberwireTightened())
                return false;
            float range;
            if (ZHitman3::IsHideableWeapon(item))
                range = i == 0 ? std::min(smallRange, 500.0f) : 500.0f;
            else
                range = item->GetItemTemplate()->GetItemHands() == Glacier::IH_ONEHANDED ? smallRange : 3000.0f;
            visiblyArmed = distance < range;
            m_LoadSaveMask = static_cast<uint16_t>((m_LoadSaveMask & ~2u) | (visiblyArmed ? 2u : 0u));
            if (visiblyArmed)
            {
                ForceObjectVisibleUpdate(gameData->m_rPlayer, 0, 0);
                return true;
            }
        }
        return visiblyArmed;
    }

    void ZHM3Actor::CheckLockpickingHitman(float distance)
    {
        const bool guard = m_eCharacterType == eCharacterType_OptionalTarget ||
            m_eCharacterType == eCharacterType_Enemy || m_eCharacterType == eCharacterType_Target ||
            m_eCharacterType == eCharacterType_Policeman;
        if (distance < (guard ? 3000.0f : 800.0f))
        {
            m_LoadSaveMask |= 0x200u;
            ZHM3GameData* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            ForceObjectVisibleUpdate(gameData != nullptr ? gameData->m_rPlayer : 0, 0, 0);
        }
    }

    void ZHM3Actor::ResetHitmanVisibilityState()
    {
        m_tBeganSeeingHitman = 0;
        m_tBeganSeeingHitmanRunning = 0;
        m_tBeganSeeingHitmanStealthy = 0;
        m_LoadSaveMask &= 0xFCC4u;
    }

    void ZHM3Actor::ClearCreatedWeapon()
    {
        m_rWeapon = 0;
        m_Flags.m_bWeaponCreated = false;
    }

    bool ZHM3Actor::CanPlayAnimSegmentPF(Glacier::Animation::Header* anim, float startFrame, float endFrame, bool mirrored)
    {
        Glacier::ZMat3x3 rootMat;
        Glacier::ZVector3 rootPos;
        GetRootMatPos(rootMat, rootPos);
        Glacier::ZVector3 displacement(anim->m_CycleDist);
        if (mirrored)
            displacement.x = -displacement.x;
        Glacier::ZQuat groundQuat;
        Glacier::ZVector3 groundPos;
        anim->GetGround(Glacier::g_pEngineData->m_AnimationManager, endFrame - startFrame,
            groundQuat, groundPos, mirrored);
        if (Glacier::vlen2(displacement) < Glacier::vlen2(groundPos))
            displacement = groundPos;
        Glacier::TransformRootVector(displacement, rootMat);
        displacement.y = 0.0f;
        const float distance = Glacier::vlen(displacement);
        if (distance < 0.01f)
            return true;
        Glacier::vsetlen(displacement, distance + 30.0f);
        Glacier::ZVector3 destination = rootPos + displacement;
        const float endpoint[2]{destination.x, destination.z};
        float wall[2][3];
        float selectedPoint[3];
        bool hitWall = false;
        // PC 0x633049: XZ endpoint, separate wall/point outputs, null end location, doors=true, ignore=false.
        Glacier::g_pEngineData->m_pPathfinder4Data->FindWallIntersection(
            m_Entity.GetLocation(), endpoint, distance + 30.0f,
            wall, selectedPoint, hitWall, nullptr, true, false);
        return !hitWall;
    }

    void ZHM3Actor::StoreWeaponAnimHandle(ZHM3ItemTemplateWeapon* weaponTemplate)
    {
        if (!weaponTemplate)
            return;
        const Glacier::ZAnimVariationHandle handle = GetAnimVariationHandle(weaponTemplate->GetAnimNameActorReload(0));
        if ((handle.iIndex & 0x8000u) != 0)
            return;
        switch (weaponTemplate->GetWeaponType())
        {
        case Glacier::WT_PISTOL: m_pReloadPistolRight = handle; break;
        case Glacier::WT_REVOLVER: m_pReloadRevolverRight = handle; break;
        case Glacier::WT_SUBMACHINEGUN: m_pReloadSubMachineGunRight = handle; break;
        case Glacier::WT_MACHINEGUN:
        case Glacier::WT_RIFLE: m_pReloadRifle = handle; break;
        case Glacier::WT_SHOTGUN: m_pReloadShotgun = handle; break;
        case Glacier::WT_PUMPGUN: m_pReloadPumpgun = handle; break;
        default: break;
        }
    }

    bool ZHM3Actor::IsRHandWeaponOneHanded() const
    {
        Glacier::ZItemWeapon* weapon = GetRHandWeapon();
        if (weapon == nullptr)
            return false;
        Glacier::ZItemTemplate* baseTemplate = weapon->GetItemTemplate();
        if (baseTemplate == nullptr)
            return false;
        return baseTemplate->GetItemHands() == Glacier::IH_ONEHANDED;
    }

    bool ZHM3Actor::WantBloodStain(bool enabled)
    {
        const bool changed = m_Flags.m_bBloodStainDropped != enabled;
        m_Flags.m_bBloodStainDropped = enabled;
        return changed;
    }

    void ZHM3Actor::OnChangeNormalCloth()
    {
        DisablePickupClothes();
        m_Flags.m_bWearingClothes = true;
        if (!m_Flags.m_bIsBodyBag && m_iNumVariants != 0)
        {
            --m_lVariantId;
            Glacier::IDraw::Instance()->RemoveBaseGeom(BaseGeom(), true);
        }
    }

    void ZHM3Actor::ResolveStaticResourceRefs()
    {
        lastSpecialPushTime = 0.0f;
        Glacier::ZAnimTemplatesNames names;
        names.Init();
        names.FindAnimVariationHandle(m_pFirstPersonHoldTaurus, "/FirstPerson/UB_1P_Hold_Taurus");
        names.FindAnimVariationHandle(m_pFirstPersonRecoilTaurus, "/FirstPerson/UB_1P_Recoil_Taurus");
        static const char* const poseNames[23] = {
            "B_Blink", "B_Sad", "C_Terror", "C_Rage", "C_Smile_O", "C_Smile_C",
            "B_Happy", "C_Yuck", "B_Angry", "A_Mouth_Open", "C_Sneer", "D__Jaw_Open",
            "B_Look_Up", "B_Wide", "B_Surprise", "C_Yell", "B_Frown", "D__Wobble",
            "C_Cry_C", "C_Cry_0", "C_Pain_0", "C_Pain_C", "A_Mouth_PullDown"};
        for (int i = 0; i < 23; ++i)
            m_MoodPoseIds[i] = static_cast<uint8_t>(
                Glacier::g_pEngineData->m_AnimationManager->m_PoseNames.GetId(poseNames[i], 127));
    }

    int ZHM3Actor::GetUBHoldAnimIndex(const char* name)
    {
        if (name == nullptr || *name == '\0')
            return -1;
        Glacier::Animation::Header* requested = GetAnimHeaderFromHandleName(name);
        if (requested == nullptr)
            return -1;
        Glacier::Animation::Header* const animations[] = {
            m_pUB_Hold_Toolbox, m_pUB_Hold_Suitcase, m_pUB_CarryBox, m_pUB_HoldCoffeeCup,
            m_pUB_Hold_Tray, m_pUB_Hold_Camera, m_pUB_Hold_Glass, m_pUB_Hold_Bottle,
            m_pUB_Hold_Crate, m_pUB_Carry_Bucket, m_pUB_Carry_Bible, m_pUB_Hold_Camera_Spec,
            m_pUB_Hold_Cane, m_pUB_Hold_Mobile, m_pUB_Hold_Miv, m_pUB_Hold_Champagne,
            m_unknownAnimA30};
        for (int i = 0; i < 17; ++i)
            if (animations[i] != nullptr && _stricmp(animations[i]->m_Name, requested->m_Name) == 0)
                return i;
        return -1;
    }

    bool ZHM3Actor::CCWeaponTriggersBloodSpray(Glacier::ZItem* item) const
    {
        if (item == nullptr)
            return false;
        const int type = static_cast<int>(ZHM3ItemTool::GetHM3Type(item));
        switch (type)
        {
        case 37: case 39: case 40: case 41: case 42: case 43: case 44:
        case 46: case 48: case 49: case 50: case 55: case 56: case 57:
        case 59: case 60: case 187: case 188: case 200: case 201: case 202:
        case 234: case 235: case 285: case 313: case 314: case 315: case 316:
        case 317: case 318: case 319:
            return true;
        default:
            return false;
        }
    }

    void ZHM3Actor::ProcessProjectileAgainstHeldItems(Glacier::ZVector3& position,
        Glacier::ZVector3& direction, int weaponRef, int weaponOwnerRef)
    {
        const auto processItem = [&](Glacier::ZItem* item, uint32_t bone, bool leftHand)
        {
            if (!item)
                return;

            // PC 0x64B650 uses the main item's primitive bounds, not the item group's size.
            const auto* base = item->GetMain()->BaseGeom();
            auto* primitives = Glacier::ZPrimControlBase::Instance();
            const auto* header = static_cast<const Glacier::SPrimHeader*>(primitives->GetPrimData(base->Prim()));
            ZASSERT(header != nullptr);
            if (!header)
                return;
            Glacier::ZVector3 minimum, maximum;
            if (header->lType == 7)
            {
                const auto* object = static_cast<const Glacier::SPrimObjectHeader*>(primitives->GetPrimData(base->Prim()));
                minimum = object->vMin;
                maximum = object->vMax;
            }
            else
            {
                ZASSERT(header->lType < 2);
                if (header->lType >= 2)
                    return;
                Glacier::ZPrimHandle handle;
                handle.m_lHandleValue = base->Prim();
                const auto* draw = handle.Get<Glacier::SPrimDrawSetup>();
                const auto* strip = static_cast<const Glacier::SPrimHeaderStrip*>(primitives->GetPrimData(draw->lTempHeader));
                minimum = strip->vMin;
                maximum = strip->vMax;
            }
            Glacier::ZVector3 size = (maximum - minimum) * 0.5f;
            size.x = std::fabs(size.x);
            size.y = std::fabs(size.y);
            size.z = std::fabs(size.z);
            size += Glacier::ZVector3(3.0f);
            Glacier::ZVector3 center = (minimum + maximum) * 0.5f;
            if (leftHand)
            {
                const float y = center.y;
                center.y = -center.z;
                center.z = y;
            }

            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 bonePos;
            GetBoneModifier()->GetBoneMatPos(matrix, bonePos, bone, this);
            Glacier::ZVector3 itemPos;
            Glacier::vmmul(itemPos, center, matrix);
            Glacier::vadd(itemPos, bonePos);
            GetRootMatPos(matrix, itemPos);
            // Native processes left then right, modifying the caller's vectors even on a miss.
            position -= itemPos;
            Glacier::vmtmul(position, position, matrix);
            Glacier::vmtmul(direction, direction, matrix);
            Glacier::vscalar(direction, 1000.0f);
            float fraction;
            if (!Glacier::ZCommonAlgorithms::LineVS_AABB(-size.x, -size.y, -size.z,
                    size.x, size.y, size.z, position.x, position.y, position.z,
                    direction.x, direction.y, direction.z, &fraction))
                return;

            // PC passes SHitInfo with null COLI and zero range, not the local held-hit packet.
            Glacier::SHitInfo hit{};
            hit.rShot = item->GetRef();
            hit.rWeapon = static_cast<Glacier::ZREF>(weaponRef);
            hit.rWeaponOwner = static_cast<Glacier::ZREF>(weaponOwnerRef);
            item->SendCommand(Glacier::g_pEngineData->RegisterZMsg("ProjectileHit", 0, __FILE__, __LINE__), &hit, nullptr);
        };
        if (m_ExtraFlags.m_bIsHoldingShootableItemL)
            processItem(GetLHandItem(), 32, true);
        if (m_ExtraFlags.m_bIsHoldingShootableItemR)
            processItem(GetRHandItem(), 31, false);
    }

    float ZHM3Actor::CalcDamage(Glacier::ZIKLNKOBJ::SIKBoneCollision* collision, int damageType, float defaultDamage)
    {
        switch (damageType)
        {
        case 4: return -1.0f;
        case 6: return -2.0f;
        case 11: return 2.0f;
        case 1: case 2: case 5: case 7:
            return collision ? GetDamageMultForBone(collision->cBodyPart) * defaultDamage : defaultDamage;
        default: return defaultDamage;
        }
    }

    int ZHM3Actor::CalcBoneNumber(uint8_t bodyPart)
    {
        switch (bodyPart)
        {
        case 1: return 2; case 2: return 1; case 4: return 17; case 5: return 3;
        case 6: return 5; case 7: return 21; case 8: return 4; case 9: return 6;
        default: return 0;
        }
    }

    const char* ZHM3Actor::GetHM3AnimNameFromCollision(Glacier::ZIKLNKOBJ::SIKBoneCollision* collision, bool bigForce, int& flags)
    {
        flags = 1;
        const bool front = collision->bFront;
        const char* name = nullptr;
        switch (collision->cBodyPart)
        {
        case 0:
            if (!bigForce)
                flags = 0x8001;
            name = front ? "/Hit/LeftShoulderFrontBig" : "/Hit/LeftShoulderBackBig";
            break;
        case 1:
            name = front ? "/Hit/TorsoFront" : "/Hit/TorsoBack";
            break;
        case 2: case 3:
            name = "/Hit/HeadFrontBig";
            break;
        case 4: case 5:
            name = front ? "/Hit/LeftShoulderFrontBig" : "/Hit/LeftShoulderBackBig";
            break;
        case 6:
            name = front ? "/Hit/LeftLegFrontBig" : "/Hit/LeftLegBackBig";
            break;
        case 7: case 8:
            flags = 0x8001;
            name = front ? "/Hit/LeftShoulderFrontBig" : "/Hit/LeftShoulderBackBig";
            break;
        case 9:
            flags = 0x8001;
            name = front ? "/Hit/LefttLegFrontBig" : "/Hit/LeftLegBackBig";
            break;
        default:
            break;
        }
        if (GetAnimHeaderFromHandleName(name) != nullptr)
            return name;
        return front ? "/Hit/TorsoFront" : "/Hit/TorsoBack";
    }

    void ZHM3Actor::OnPushed(float*, bool forceRigidBody, bool special)
    {
        Glacier::ZREF aimTarget = 0;
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!forceRigidBody && GetAimTarget(aimTarget) && aimTarget == gameData->m_rPlayer)
            return;
        LookAt(0);
        if (CurrentLnkActionId() != 0)
        {
            RemoveCurrentLnkAction();
            StopAllAnims(false);
        }
        if (m_Flags.m_bUseRigidBodyOnPush)
        {
            SendCommand(static_cast<Glacier::ZMSGID>(2348), nullptr, nullptr);
            RemovePath(2, Glacier::ZActor::eREQUEST, false);
            SetActorState(ACTORSTATE_DEAD);
            ActivateRigidBody(nullptr);
            m_ExtraFlags.m_bRigidBodyInUse = false;
            return;
        }
        auto* action = Glacier::ZLnkAction::s_LinkActionPool.Alloc<ZHM3ActorActionPushed>(this, m_pSpecialPushAnim);
        ZASSERT(action != nullptr);
        if (action != nullptr)
        {
            action->m_bPushedFromHSMode = special;
            RunLnkAction(action);
            m_pSpecialPushAnim = nullptr;
            SetShootIntoGround(false);
        }
    }

    bool ZHM3Actor::HasSittingSyringeAnim() const
    {
        return (m_pSyringeSitting.iIndex & 0x8000u) == 0 &&
            ResolveActorAnim(const_cast<ZHM3Actor*>(this), m_pSyringeSitting) != nullptr;
    }

    Glacier::Animation::Header* ZHM3Actor::GetSyringeAnim()
    {
        if (m_eBodyPosition != eNormal)
        {
            ZASSERT(m_eBodyPosition >= eSittingDown);
            return m_eBodyPosition >= eSittingDown ? ResolveActorAnim(this, m_pSyringeLying) : nullptr;
        }
        if ((m_pSyringeSitting.iIndex & 0x8000u) == 0)
        {
            Glacier::Animation::Header* anim = ResolveActorAnim(this, m_pSyringeSitting);
            if (anim != nullptr)
                return anim;
        }
        return ResolveActorAnim(this, m_pSyringeStandingFallback);
    }

    bool ZHM3Actor::UpdateWeaponMaintenance(bool force)
    {
        Glacier::ZItemWeapon* weapon = GetRHandWeapon();
        if (weapon == nullptr)
            return false;
        Glacier::ZItemTemplateWeapon* weaponTemplate = weapon->GetWeaponTemplate();
        if (weaponTemplate == nullptr || !weaponTemplate->CanHaveMagazines())
            return false;

        const int projectiles = weapon->GetProjectilesInMagazine();
        bool reload = false;
        if (!force)
        {
            if (3 * projectiles > weapon->GetProjectilesPerMagazine())
                return false;
            reload = true;
        }

        if (GetCurrentLnkAction() != nullptr)
            return false;
        if (reload || force)
        {
            Reload(weapon);
            return true;
        }
        if (!weapon->GetBulletInChamber())
        {
            Chamber(weapon);
            return true;
        }
        return false;
    }

    bool ZHM3Actor::FindFurnitureUse(Glacier::ZVector3& position, Glacier::ZVector3& direction,
        bool& barSeat, int useType, Glacier::ZREF furnitureRef)
    {
        m_pChair = nullptr;
        barSeat = false;
        Glacier::ZGEOM* furnitureGeom = furnitureRef ? Glacier::ZGEOM::RefToPtr(furnitureRef) : nullptr;
        ZFurniture* furniture = nullptr;
        if (furnitureRef == 0)
        {
            furnitureGeom = FindActorFurniture(this, false, furniture);
            if (furnitureGeom == nullptr)
                return false;
        }
        else
        {
            ZASSERT(furnitureGeom != nullptr);
            Glacier::ZMat3x3 furnitureMat;
            furnitureGeom->GetRootTM(furnitureMat, m_vUseFurniture);
            Glacier::mattoquat(m_qUseFurniture, furnitureMat);
            m_eBodyPosition = eUnknown;
        }

        Glacier::ZMat3x3 furnitureMat;
        if (furniture != nullptr)
        {
            furnitureGeom->GetRootTM(furnitureMat, m_vUseFurniture);
            Glacier::ZVector3 userOffset{};
            m_eBodyPosition = static_cast<EActorBodyPosition>(furniture->AddUser(this, userOffset));
            ZASSERT(m_eBodyPosition != eNormal && m_eBodyPosition != eUnknown);
            furnitureGeom->GetRootPoint(userOffset);
            m_vUseFurniture = userOffset;
            Glacier::ZVector3 facing(&furnitureMat.data[0]);
            Glacier::createmat(furnitureMat, facing, nullptr);
            Glacier::mattoquat(m_qUseFurniture, furnitureMat);
            m_pChair = furnitureGeom;
            barSeat = furniture->m_iType == BARCHAIR;
            if (furniture->m_iType == SOFA_2PERS || furniture->m_iType == SOFA_3PERS)
                useType = 0;
        }
        Glacier::quattomat(furnitureMat, m_qUseFurniture);
        if (barSeat)
            useType = 1;

        static const Glacier::ZVector3 localPosition[] = {
            {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f, 1.0f},
            {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}};
        static const Glacier::ZVector3 localDirection[] = {
            {0.0f, 0.0f, -75.0f}, {-75.0f, 0.0f, 0.0f},
            {75.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
        ZASSERT(useType >= 0 && useType < 4);
        position = localDirection[useType];
        direction = localPosition[useType];
        Glacier::TransformRootVector(position, furnitureMat);
        Glacier::TransformRootVector(direction, furnitureMat);
        position += m_vUseFurniture;
        return true;
    }

    int ZHM3Actor::StartFurnitureAnim(Glacier::Animation::Header* anim, bool mirrored)
    {
        ZASSERT(anim != nullptr);
        Glacier::ZMat3x3 matrix;
        Glacier::quattomat(matrix, m_qUseFurniture);
        SetShootIntoGround(false);
        Glacier::Animation::ActiveAnimation* active = ActivateAnim(anim, mirrored ? 0x8021 : 0x21);
        if (active == nullptr)
            return 0;
        SetActiveAnimDestination(matrix.data, &m_vUseFurniture.x, static_cast<float>(anim->m_Frames - 1));
        return active->sequenceId;
    }

    void ZHM3Actor::FinishFurnitureAnim(Glacier::Animation::Header* anim, bool mirrored)
    {
        ZASSERT(anim != nullptr);
        SetShootIntoGround(false);
        m_bPositionLock = true;
        PlayAnimSegment(anim, mirrored ? 0x8002 : 2, 0.0f, 0.0f, 0.0f);
        Glacier::ZMat3x3 matrix;
        Glacier::quattomat(matrix, m_qUseFurniture);
        MoveToMatPos(matrix.data, &m_vUseFurniture.x);
    }

    bool ZHM3Actor::FindBedUse(Glacier::ZVector3& position, Glacier::ZVector3& direction, bool mirrored)
    {
        m_pChair = nullptr;
        ZFurniture* furniture = nullptr;
        Glacier::ZGEOM* bed = FindActorFurniture(this, true, furniture);
        if (!bed)
            return false;

        Glacier::ZMat3x3 matrix;
        bed->GetRootTM(matrix, m_vUseFurniture);
        Glacier::mattoquat(m_qUseFurniture, matrix);
        m_pChair = bed;
        Glacier::ZVector3 userOffset{};
        m_eBodyPosition = static_cast<EActorBodyPosition>(furniture->AddUser(this, userOffset));
        ZASSERT(m_eBodyPosition == eLyingDown);
        bed->GetCen(userOffset);
        userOffset.y = 0.0f;
        bed->GetRootPoint(userOffset);
        m_vUseFurniture = userOffset;
        Glacier::ZVector3 facing(&matrix.data[0]);
        Glacier::ZMat3x3 useMatrix;
        Glacier::createmat(useMatrix, facing, nullptr);
        Glacier::mattoquat(m_qUseFurniture, useMatrix);
        Glacier::ZVector3 size;
        bed->GetSize(size);
        Glacier::ZVector3 edge{size.x, 0.0f, 0.0f};
        Glacier::TransformRootVector(edge, matrix);
        Glacier::COLI coli;
        coli.lp = userOffset + edge;
        coli.ln = userOffset - coli.lp;
        coli.lp.y = userOffset.y + 40.0f;
        const bool bedHit = Glacier::g_pEngineData->m_pRoot->ChkLineColi(
            &coli, Glacier::GT_StdObjs, 32, 0x200002, true, false) &&
            Glacier::ZGEOM::RefToPtr(coli.ColiRef) == bed;
        const float approach = bedHit ? -Glacier::vdist(coli.lp + coli.ln, coli.cp) - 75.0f
                                      : -size.x * 0.5f - 110.0f;
        position = {approach, 0.0f, 0.0f};
        Glacier::ZVector3 animPosition{approach + 80.0f, 0.0f, 0.0f};
        direction = {-1.0f, 0.0f, 0.0f};
        if (!mirrored)
        {
            Glacier::vneg(position);
            Glacier::vneg(direction);
            Glacier::vneg(animPosition);
        }
        Glacier::quattomat(matrix, m_qUseFurniture);
        Glacier::TransformRootVector(position, matrix);
        Glacier::TransformRootVector(direction, matrix);
        position += m_vUseFurniture;
        Glacier::TransformRootVector(animPosition, matrix);
        m_vUseFurniture += animPosition;
        facing = direction;
        Glacier::vneg(facing);
        Glacier::createmat(matrix, facing, nullptr);
        Glacier::mattoquat(m_qUseFurniture, matrix);
        return true;
    }

    int ZHM3Actor::StartSleepAnim(bool mirrored)
    {
        Glacier::ZMat3x3 matrix;
        Glacier::quattomat(matrix, m_qUseFurniture);
        SetShootIntoGround(false);
        Glacier::Animation::Header* anim = ResolveActorAnim(this, m_pSleepSitDown);
        Glacier::Animation::ActiveAnimation* active = ActivateAnim(anim, mirrored ? 0x8021 : 0x21);
        if (!active)
            return 0;
        SetActiveAnimDestination(matrix.data, &m_vUseFurniture.x, static_cast<float>(anim->m_Frames - 1));
        return active->sequenceId;
    }

    Glacier::ZREF ZHM3Actor::FindNearestLightSwitch() const
    {
        Glacier::ZROOM* room = BaseGeom()->GetOwnerRoom();
        if (room == nullptr)
            return 0x7E966199;
        Glacier::ZVector3 actorPos{};
        GetRootPoint(actorPos);
        Glacier::ZREF result = 0x7E966199;
        float bestDistanceSq = 9.9999997e37f;
        for (int i = 0; i < room->m_LightSwitches.Count(); ++i)
        {
            Glacier::ZREF ref = room->m_LightSwitches.GetRefNr(i);
            Glacier::ZGEOM* lightSwitch = Glacier::ZGEOM::RefToPtr(ref);
            if (lightSwitch == nullptr)
                continue;
            Glacier::ZVector3 pos{};
            lightSwitch->GetRootPoint(pos);
            Glacier::vsub(pos, actorPos);
            const float distanceSq = Glacier::vlen2(pos);
            if (distanceSq < bestDistanceSq) { bestDistanceSq = distanceSq; result = ref; }
        }
        return result;
    }

    bool ZHM3Actor::IsActorInShotPath(Glacier::ZVector3& direction, float range) const
    {
        direction.y = 0.0f;
        const float directionLength = Glacier::vnorm(direction);
        Glacier::PF4::ZInterface::ZResult results[32]{};
        const int count = Glacier::g_pEngineData->m_pEntityTracker->GetClosest(
            m_Entity.GetLocation(), results, 32, directionLength,
            Glacier::g_pEngineData->m_pEntityTracker->ActorType());
        const float radius = std::clamp(directionLength * range * 0.01f, 60.0f, 120.0f);
        Glacier::ZVector3 origin;
        GetRootPoint(origin);
        origin.y = 0.0f;
        Glacier::ZVector3 edge = direction;
        edge.y += radius / directionLength;
        Glacier::vnorm(edge);
        const float coneDot = Glacier::vdot(edge, direction);
        const double coneSin = std::sin(std::acos(static_cast<double>(coneDot)));
        const float coneSinSq = static_cast<float>(coneSin * coneSin);
        for (int i = 0; i < count; ++i)
        {
            auto* actor = results[i].pNode ? results[i].pNode->GetOwner<ZHM3Actor>() : nullptr;
            if (!actor || actor == this || actor->GetActorState() != ACTORSTATE_AWAKE)
                continue;
            Glacier::ZVector3 toActor;
            actor->GetRootPoint(toActor);
            toActor.y = 0.0f;
            toActor -= origin;
            const float actorDistance = Glacier::vnorm(toActor);
            const double dot = Glacier::vdot(toActor, direction);
            if (dot <= 0.0)
                continue;
            if (dot > coneDot)
                return true;
            // PC 0x635EA0 also accepts actors within 30 units of the cone edge.
            const double projectedDistance = dot / coneDot * actorDistance;
            if (static_cast<double>(actorDistance) * actorDistance * (1.0 - dot * dot) -
                projectedDistance * projectedDistance * coneSinSq < 900.0)
                return true;
        }
        return false;
    }

    void ZHM3Actor::StartElevatorAction(uint32_t targetRef)
    {
        const uint32_t currentAction = CurrentLnkActionId();
        if (currentAction != 0)
        {
            if (currentAction == 5 || currentAction == 6 || currentAction == 7 || currentAction == 8)
                StopAllAnims(false);
            else
                RemoveCurrentLnkAction();
        }
        LookAt(0);
        StopSpeech(false);
        SendCommand(static_cast<Glacier::ZMSGID>(2355), nullptr, nullptr);
        Glacier::ZLnkAction* action = CreateLnkAction(0x2000000C);
        ZASSERT(action != nullptr);
        if (action == nullptr)
            return;
        static_cast<ZHM3ActorStrangleInElevator*>(action)->m_pHatch =
            reinterpret_cast<Glacier::ZGEOM*>(static_cast<uintptr_t>(targetRef));
        RunLnkAction(action);
        SetShootIntoGround(true);
    }

    void ZHM3Actor::OnRoomChange(Glacier::ZROOM* room)
    {
        if (room == nullptr)
            return;
        m_bIsInOutsideLocation = BaseGeom()->GetOwnerRoom()->m_eLocationState == Glacier::ZROOM::eOUTSIDE;
        if (room->m_iLightState == 1)
            return;

        Glacier::ZGEOM* nearest = nullptr;
        float nearestDistance = 9.9999997e37f;
        Glacier::ZVector3 actorPos{};
        GetRootPoint(actorPos);
        for (int i = 0; i < room->m_LightSwitches.Count(); ++i)
        {
            Glacier::ZGEOM* geom = Glacier::ZGEOM::RefToPtr(room->m_LightSwitches.GetRefNr(i));
            if (geom == nullptr)
                continue;
            ZLightSwitch* lightSwitch = static_cast<ZLightSwitch*>(geom->FindEvent("LightSwitch"));
            if (lightSwitch == nullptr)
                continue;
            if (lightSwitch->m_bState || !lightSwitch->IsSubscribed(this))
                return;
            Glacier::ZVector3 pos{};
            geom->GetRootPoint(pos);
            const float distance = Glacier::vdist(actorPos, pos);
            if (distance < nearestDistance) { nearestDistance = distance; nearest = geom; }
        }
        if (nearest == nullptr)
            return;

        Glacier::ZREF lightRef = nearest->GetRef();
        if (room->m_iLightState == 2)
        {
            if (room->m_pActorsAwareOfBrokenLight != nullptr &&
                room->m_pActorsAwareOfBrokenLight->Find(GetRef()))
                return;
            SendCommand(static_cast<Glacier::ZMSGID>(2139), &lightRef, nullptr);
            room->AddActorAwareOfBrokenLight(GetRef());
        }
        else
            SendCommand(static_cast<Glacier::ZMSGID>(2136), &lightRef, nullptr);
    }

    void ZHM3Actor::SetActorSpecies(int actorSpecies)
    {
        m_ActorSpeciesValue = static_cast<uint32_t>(actorSpecies);
        if (actorSpecies != 0)
            m_Flags.m_bMayBeBodyBagged = false;
    }

    // PC 0x639600; PS2 0x5B3EA0.
    bool ZHM3Actor::GetFlankingPos(Glacier::ZREF target, int direction, Glacier::ZVector3& position)
    {
        Glacier::ZVector3 targetPosition{};
        Glacier::ZGEOM::RefToPtr(target)->GetRootPoint(targetPosition);
        Glacier::ZVector3 actorPosition{};
        GetRootPoint(actorPosition);
        position = actorPosition - targetPosition;
        float distance = Glacier::vlen(position);
        if (distance > 1500.0f)
        {
            distance = 1500.0f;
            Glacier::vsetlen(position, distance);
        }
        const Glacier::ZVector3 rotation{0.0f, direction == 1 ? -0.34906587f : 0.34906587f, 0.0f};
        Glacier::vrot(position, rotation);

        auto* pathfinder = Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
        Glacier::PF4::ZLocation source;
        pathfinder->MapLocation(targetPosition, source);
        const float endpoint[2]{targetPosition.x + position.x, targetPosition.z + position.z};
        float wall[2][3];
        float selectedPoint[3];
        bool hitWall = false;
        // PC 0x639770: separate wall/point outputs, null end location, both flags false.
        const float wallDistance = pathfinder->FindWallIntersection(
            source, endpoint, distance, wall, selectedPoint, hitWall, nullptr, false, false);
        if (hitWall)
            Glacier::vsetlen(position, wallDistance);
        position += targetPosition;
        if (Glacier::vdist(targetPosition, position) >= 200.0f)
            return true;
        position = actorPosition;
        return false;
    }

    // PC 0x6372A0; PS2 0x5C33E4. The ref identifies the actor whose path is sampled.
    void ZHM3Actor::GetPosOnPath(Glacier::ZREF actor, float distance, Glacier::ZVector3& position)
    {
        auto* pActor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(actor));
        ZASSERT(pActor);
        bool extrapolate = pActor->m_Path.m_Size <= 0;
        float progress = 0.0f;
        if (!extrapolate)
        {
            const float cost = pActor->m_Path.m_Cost;
            progress = cost - pActor->m_pkBoid->TotalRemaining();
            extrapolate = distance >= 0.0f ? cost < progress + distance : progress < std::fabs(distance);
        }
        if (!extrapolate)
        {
            pActor->m_Path.PositionAtDistance(progress + distance, position);
            return;
        }
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 origin;
        pActor->GetRootTM(matrix, origin);
        Glacier::ZVector3 direction(matrix.data);
        Glacier::vneg(direction);
        position = origin + direction * distance;
    }

    void ZHM3Actor::SetMood(uint8_t mood, float scale)
    {
        if (static_cast<uint8_t>(m_Mood) < 16)
        {
            m_Mood = static_cast<int8_t>(mood);
            m_MoodScale = scale;
        }
    }

    int ZHM3Actor::PlayCameraBoneAnim(Glacier::Animation::Header* anim, int control, float startFrame, float endFrame, float speed)
    {
        Glacier::Animation::ActiveAnimation* active = anim != nullptr
            ? ActivateAnimSegmentWithCameraBone(anim, control, startFrame, endFrame, speed)
            : nullptr;
        if (active == nullptr)
        {
            uint32_t animId = 0;
            SendCommand(static_cast<Glacier::ZMSGID>(2051), &animId, nullptr);
            return 0;
        }
        return active->sequenceId;
    }

    void ZHM3Actor::SetTensionLevel(int level)
    {
        float tension = 0.0f;
        switch (level) { case 2: tension = 30.0f; break; case 3: tension = 60.0f; break; case 4: case 5: tension = 100.0f; break; default: break; }
        if (tension >= 30.0f && m_fTension < 30.0f && m_Flags.m_bWeaponCreated)
            SetVisionRangeAndFOV(m_fAlertVisionRange, m_fAlertFOV);
        m_bIsScared = tension > 0.0f;
        m_fTension = tension;
        if (tension > 10.0f)
            m_bDecayTension = false;
    }

    void ZHM3Actor::StartRemoveCIAAction(Glacier::ZLNKOBJ* target, int bed, int cellDoor,
        int elevatorDoor, int cameraPos1, int cameraPos2, int bedObstacle)
    {
        if (CurrentLnkActionId() != 0)
            RemoveCurrentLnkAction();
        LookAt(0);
        auto* action = static_cast<ZHM3WardenRemovesCIAAgent*>(CreateLnkAction(0x2000000E));
        ZASSERT(action && target);
        action->m_pWarden = static_cast<ZHM3Actor*>(target);
        // PC 0x6374B0 / 0x6410C0 forwards pointers unchanged; the last argument is the bed obstacle.
        action->m_pBed = reinterpret_cast<Glacier::ZGEOM*>(static_cast<uintptr_t>(bed));
        action->m_pCellDoor = reinterpret_cast<Glacier::ZGEOM*>(static_cast<uintptr_t>(cellDoor));
        action->m_pElevatorDoor = reinterpret_cast<Glacier::ZGEOM*>(static_cast<uintptr_t>(elevatorDoor));
        action->m_pEvCamPos1 = reinterpret_cast<Glacier::ZGEOM*>(static_cast<uintptr_t>(cameraPos1));
        action->m_pEvCamPos2 = reinterpret_cast<Glacier::ZGEOM*>(static_cast<uintptr_t>(cameraPos2));
        action->m_pBedObstacle = reinterpret_cast<Glacier::PF4::ZDynamicObstacle*>(static_cast<uintptr_t>(bedObstacle));
        action->m_pRemoveAgent1 = target->GetAnimHeaderFromHandleName("/_Special/RemoveCIA_01");
        action->m_pRemoveAgent2 = target->GetAnimHeaderFromHandleName("/_Special/RemoveCIA_02");
        action->m_pCIAAnim1 = GetAnimHeaderFromHandleName("/_Special/CIA_Removed");
        action->m_pCIAAnim2 = GetAnimHeaderFromHandleName("/_Special/CIA_Removed_02");
        RunLnkAction(action);
        SetShootIntoGround(false);
    }

    void ZHM3Actor::StartRepairUtilityBoxAction(Glacier::ZREF target)
    {
        if (CurrentLnkActionId() != 0)
            RemoveCurrentLnkAction();
        LookAt(0);
        auto* action = static_cast<ZHM3ActorRepairUtilBox*>(CreateLnkAction(0x2000000F));
        ZASSERT(action);
        action->m_pUtilBox = reinterpret_cast<Glacier::ZGEOM*>(static_cast<uintptr_t>(target));
        action->m_pAnim = GetAnimHeaderFromHandleName("/Hero_Generic/BreakSatBox");
        ZASSERT(action->m_pAnim);
        RunLnkAction(action);
    }

    void ZHM3Actor::StartActionMoveChair(Glacier::Animation::Header* anim, bool pulledOut)
    {
        ZASSERT(anim && m_pChair);
        auto* furniture = static_cast<ZFurniture*>(m_pChair->FindEvent("Furniture"));
        ZASSERT(furniture);
        furniture->SetPulledIn(!pulledOut);
        if (CurrentLnkActionId() != 0)
            RemoveCurrentLnkAction();
        LookAt(0);
        StopAllAnims(false);
        auto* action = static_cast<ZHM3ActorMoveChair*>(CreateLnkAction(0x20000010));
        action->m_pAnim = anim;
        action->m_pChair = m_pChair;
        if (pulledOut)
        {
            action->m_bReset = true;
            action->m_vChairResetPos = furniture->m_vResetPos;
        }
        RunLnkAction(action);
    }

    void ZHM3Actor::MoveHipOutOfGeometry()
    {
        const int pelvis = GetBoneNrFromId(3);
        const Glacier::ZBone* bones = GetBoneModifier()->GetBones(this);
        const Glacier::SBoneDefinition* definitions = GetBoneDefinitions();
        Glacier::ZMat3x3 hipMat = bones[pelvis]._Mat;
        Glacier::ZVector3 hipPos = bones[pelvis]._Pos;
        GetRootMatPos(hipMat, hipPos);
        float radius = std::max(definitions[pelvis].Size.y, 10.0f);
        Glacier::ZVector3 offset{0.0f, radius * -0.8f, 0.0f};
        Glacier::TransformRootVector(offset, hipMat);
        hipPos += offset;
        if (Glacier::g_pEngineData->m_pPathfinder4Data->PositionInside(hipPos))
            return;
        Glacier::COLI coli;
        coli.lp = m_Entity.GetPosition();
        coli.lp.y = hipPos.y;
        coli.ln = hipPos - coli.lp;
        if (!Glacier::g_pEngineData->m_pRoot->ChkLineColi(&coli, Glacier::GT_StdObjs, 32, 0x200002, true, false))
            return;
        Glacier::ZGEOM* hit = Glacier::ZGEOM::RefToPtr(coli.ColiRef);
        const char* name = hit && hit->BaseGeom()->m_Name ? hit->BaseGeom()->m_Name : "<NONAME>";
        if (Glacier::striwcmp(name, "*Rail*") == 0)
            return;
        Glacier::ZMat3x3 actorMat;
        Glacier::ZVector3 actorPos;
        GetActorRootTM(actorMat.data, actorPos.Get());
        SetMovePoolWeigh(0.0f);
        Glacier::ZVector3 correction = coli.cp - hipPos;
        const float length = Glacier::vnorm(correction) + 0.05f;
        Glacier::vscalar(correction, length);
        actorPos += correction;
        MoveToMatPos(actorMat.data, actorPos.Get());
    }

    void ZHM3Actor::DragBody(ZHM3Actor* actor)
    {
        if (m_rDragTarget != 0)
        {
            if (Glacier::ZGEOM* oldActor = Glacier::ZGEOM::RefToPtr(m_rDragTarget))
                oldActor->SendCommand(Glacier::g_pEngineData->RegisterZMsg("MSG_DRAGEND", 0, __FILE__, __LINE__), nullptr, nullptr);
            m_rDragTarget = 0;
        }
        if (actor != nullptr)
        {
            actor->SendCommand(Glacier::g_pEngineData->RegisterZMsg("MSG_DRAGSTART", 0, __FILE__, __LINE__),
                reinterpret_cast<void*>(static_cast<uintptr_t>(GetRef())), nullptr);
            m_rDragTarget = actor->GetRef();
        }
    }

    void ZHM3Actor::RandomizedLookAt(Glacier::ZREF target)
    {
        m_ExtraFlags.m_iLookAtTime = static_cast<uint32_t>(
            Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * 4.0f + 3.0f);
        Glacier::ZActor::LookAt(target);
    }

    void ZHM3Actor::HandleClothDragActions()
    {
        if (!m_Flags.m_bTakeClothesActionActive && !m_Flags.m_bDrageActionActive)
        {
            m_Flags.m_bMovingRagdoll = true;
            return;
        }

        const bool ragdollMoving = GetBoneModifier()->IsRagdollMoving();
        Glacier::ZRagdollContainer* container = Glacier::g_pRenderDll->GetRagdollContainer();
        const bool dragdollAvailable = container != nullptr && container->IsDragdollAvailable();
        const bool unavailable = (!dragdollAvailable && m_pDragPerson != nullptr) ||
            (ragdollMoving && m_Flags.m_bMovingRagdoll);
        m_Flags.m_bMovingRagdoll = ragdollMoving;

        const float now = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f);
        if (m_Flags.m_bTakeClothesActionActive && Glacier::g_pSysInterface->FrameTime.secs >=
            static_cast<int>((m_fLastClothActionStatusChange + 1.0f) * 1024.0f))
        {
            if (unavailable && m_ExtraFlags.m_bClothActionShown)
            {
                m_ExtraFlags.m_bClothActionShown = false;
                m_fLastClothActionStatusChange = now;
            }
            else if (!unavailable && !m_ExtraFlags.m_bClothActionShown)
            {
                m_ExtraFlags.m_bClothActionShown = true;
                m_fLastClothActionStatusChange = now;
            }
        }

        if (m_Flags.m_bDrageActionActive && Glacier::g_pSysInterface->FrameTime.secs >=
            static_cast<int>((m_fLastDragActionStatusChange + 1.0f) * 1024.0f))
        {
            if (unavailable && m_ExtraFlags.m_bDragActionShown)
            {
                m_ExtraFlags.m_bDragActionShown = false;
                m_fLastDragActionStatusChange = now;
            }
            else if (!unavailable && !m_ExtraFlags.m_bDragActionShown)
            {
                m_ExtraFlags.m_bDragActionShown = true;
                m_fLastDragActionStatusChange = now;
            }
        }
    }

    void ZHM3Actor::UpdateDragCarry()
    {
        if (!m_pDragPerson)
            return;
        Glacier::ZVector3 target;
        if (m_iDragBone >= 0)
            m_pDragPerson->GetIKBonePos(m_iDragBone, target);
        else
            target.Reset();
        m_pDragPerson->GetRootPoint(target);
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const bool draggingHitman = gameData && m_pDragPerson == gameData->m_Hitman3;
        if (!ActivateRagdoll(true, true, draggingHitman))
        {
            if (draggingHitman)
                gameData->m_Hitman3->DisableT1();
            return;
        }
        if (draggingHitman && m_iDragParticle == 0)
        {
            static const int particles[] = {10, 11, 14, 15};
            float closest = 1000000.0f;
            for (int particle : particles)
            {
                Glacier::ZVector3 particlePos;
                if (GetBoneModifier()->GetParticlePos(particlePos, particle))
                {
                    const float distance = Glacier::vdist(particlePos, target);
                    if (distance < closest)
                    {
                        closest = distance;
                        m_iDragParticle = static_cast<int8_t>(particle);
                    }
                }
            }
        }
        else if (!draggingHitman)
        {
            m_iDragParticle = 1;
        }
        if (draggingHitman)
        {
            Glacier::ZVector3 position{};
            GetRootPoint(position);
            m_pkBoid->TeleportPositionBoidOnly(position);
            if (gameData->m_Hitman3->m_ForceFlags.m_bDragPosForced)
                target = gameData->m_Hitman3->m_vForceDragpos;
        }
        if (m_iDragParticle == 0 || !GetBoneModifier()->FixParticle(m_iDragParticle, target))
        {
            m_pDragPerson->SendCommand(static_cast<Glacier::ZMSGID>(2133), nullptr, nullptr);
            EndDrag();
            if (m_pDragPerson == gameData->m_Hitman3)
                gameData->m_Hitman3->DisableT1();
        }
        Glacier::ZVector3 particlePos;
        GetBoneModifier()->GetParticlePos(particlePos, m_iDragParticle);
        if (m_pDragPerson != nullptr && m_pDragPerson != gameData->m_Hitman3 && Glacier::vdist(target, particlePos) > 30.0f)
            m_pDragPerson->SendCommand(static_cast<Glacier::ZMSGID>(2134), nullptr, nullptr);
    }

    void ZHM3Actor::OnObjectVisible(Glacier::ZMSGID msg, void* data)
    {
        if (!IsSeeing() || !data)
            return;
        auto& payload = *static_cast<SObjectVisiblePayload*>(data);
        Glacier::ZGEOM* object = Glacier::ZGEOM::RefToPtr(payload.rObject);
        if (!object)
            return;
        if (object->IsDerivedFrom<ZHitman3>())
        {
            m_Flags.m_bHitmanVisible = true;
            auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (gameData->m_OSD != nullptr)
            {
                float& tensionDisplay = gameData->m_OSD->m_fTargetVisibility;
                if (tensionDisplay < 100.0f)
                    tensionDisplay = 100.0f;
            }
            if (!m_Flags.m_bIgnoreDisguise && msg == static_cast<Glacier::ZMSGID>(2056))
                gameData->m_Hitman3->OnStartInspection(GetRef());
            switch (m_eCharacterType)
            {
            case eCharacterType_Enemy:
            case eCharacterType_Target:
            case eCharacterType_Policeman:
            case eCharacterType_OptionalTarget:
                if (gameData->m_LevelControl != nullptr)
                    m_bAnyActorSawHitman = true;
                break;
            default:
                break;
            }
            payload.lFlags = static_cast<ZHitman3*>(object)->m_iObjectVisibleFlags[0];
            payload.lExtra = static_cast<ZHitman3*>(object)->m_iObjectVisibleFlags[1];
            m_tBeganSeeingHitman = Glacier::g_pSysInterface->FrameTime;
            if ((payload.lFlags & 0x20000u) != 0)
            {
                if (m_tBeganSeeingHitmanRunning.secs == 0)
                    m_tBeganSeeingHitmanRunning = Glacier::g_pSysInterface->FrameTime;
            }
            else
            {
                m_LoadSaveMask &= ~0x8u;
                m_tBeganSeeingHitmanRunning = 0;
            }
            if ((m_LoadSaveMask & 0x8u) != 0)
                payload.lFlags |= 0x200u;
            if ((payload.lFlags & 0x100000u) != 0)
                m_LoadSaveMask |= 0x100u;
            else
                m_LoadSaveMask &= ~0x300u;
            if ((m_LoadSaveMask & 0x200u) != 0)
            {
                payload.lFlags |= 1u;
                m_LoadSaveMask &= ~0x100u;
            }
            if ((payload.lFlags & 0x2000000u) != 0)
                m_LoadSaveMask |= 1u;
            else
                m_LoadSaveMask &= ~3u;
            if ((m_LoadSaveMask & 2u) != 0)
            {
                payload.lFlags |= 0x800u;
                m_LoadSaveMask &= ~1u;
            }
            if ((payload.lFlags & 0x800000u) != 0 && m_tBeganSeeingHitmanStealthy.secs == 0)
                m_tBeganSeeingHitmanStealthy = Glacier::g_pSysInterface->FrameTime;
            if ((payload.lFlags & 0x810000u) == 0)
            {
                m_tBeganSeeingHitmanStealthy = 0;
                m_LoadSaveMask &= ~0x10u;
            }
            if ((m_LoadSaveMask & 0x10u) != 0)
                payload.lFlags |= 0x400u;
            if ((m_LoadSaveMask & 0x20u) != 0)
                payload.lFlags |= 0x10u;
            if ((m_LoadSaveMask & 0x40u) != 0)
                payload.lFlags |= 0x200000u;
            if ((payload.lFlags & 0x05180800u) != 0)
            {
                auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
                if (gameData->m_LevelControl)
                    gameData->m_LevelControl->AddWitness(GetRef());
            }
        }
        else if (object->IsDerivedFrom<Glacier::ZLNKOBJ>() &&
            (static_cast<Glacier::ZCTRLIKLNKOBJ*>(object)->IsDead() ||
             static_cast<ZHM3Actor*>(object)->GetKnockedOut() ||
             static_cast<ZHM3Actor*>(object)->m_Flags.m_bIsBeingKilled))
            payload.lFlags = GetDeadBodyFlags(static_cast<ZHM3Actor*>(object)) | 0x20000000u;
        else if (object->IsDerivedFrom<Glacier::ZItemWeapon>())
            payload.lFlags = 0x40000000u;
        else if (object->IsDerivedFrom<Glacier::ZItem>())
            payload.lFlags = 0x80000000u;
    }

    void ZHM3Actor::OnObjectInvisible(Glacier::ZMSGID, void* data)
    {
        if (!data)
            return;
        auto& payload = *static_cast<SObjectVisiblePayload*>(data);
        Glacier::ZGEOM* object = Glacier::ZGEOM::RefToPtr(payload.rObject);
        if (!object || !object->IsDerivedFrom<ZHitman3>())
            return;
        m_Flags.m_bHitmanVisible = false;
        if (!m_Flags.m_bIgnoreDisguise)
        {
            auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            ZClothTracker* tracker = gameData->m_pClothTracker;
            if (tracker == nullptr && gameData->m_LevelControl != nullptr &&
                gameData->m_LevelControl->m_pBaseGeom != nullptr)
            {
                tracker = static_cast<ZClothTracker*>(
                    gameData->m_LevelControl->m_pBaseGeom->AddEvent("ZGEOM_ClothTracker"));
                gameData->m_pClothTracker = tracker;
            }
            if (tracker != nullptr)
            {
                const Glacier::ZREF inspector = GetRef();
                for (uint32_t i = 0; i < tracker->m_Inspectors.Count(); ++i)
                    if (tracker->m_Inspectors[i].rSeerActor == inspector)
                        tracker->m_Inspectors[i].bInvestigating = false;
            }
        }
        payload.lFlags = 0x10000000u;
        ResetHitmanVisibilityState();
    }

    Glacier::ZREF ZHM3Actor::CreateWeapon()
    {
        if (m_Flags.m_bWeaponCreated)
            return m_rWeapon;
        Glacier::ZItem* weapon = CreateItemFromItemTemplate(GetWeaponTemplate());
        m_rWeapon = weapon != nullptr ? weapon->GetRef() : 0;
        m_Flags.m_bWeaponCreated = true;
        auto* firearm = Glacier::geom_cast<Glacier::ZItemWeapon>(weapon);
        if (firearm != nullptr)
        {
            Glacier::ZItemTemplateWeapon* weaponTemplate = firearm->GetWeaponTemplate();
            Glacier::ZItemTemplateAmmo* ammoTemplate = firearm->GetAmmoTemplate();
            firearm->GetProjectilesInMagazine();
            firearm->GetBulletInChamber();
            if (ammoTemplate != nullptr && weaponTemplate != nullptr && weaponTemplate->CanFireProjectiles())
            {
                firearm->SetProjectilesInMagazine(firearm->GetProjectilesPerMagazine());
                firearm->SetBulletInChamber(true);
            }
        }
        return m_rWeapon;
    }

    void ZHM3Actor::OnChangeNude()
    {
        DisablePickupClothes();
        m_Flags.m_bWearingClothes = false;
        if (m_Flags.m_bIsBodyBag)
        {
            CopyGeometryFrom(m_lOriginalPrim);
            m_lVariantId = m_lOriginalVariantId;
            m_Flags.m_bIsBodyBag = false;
            Glacier::ZCheckVisible::m_pCheckVisible->UpdateSeeableActor(this);
            EnableDrag(false);
        }
        if (m_iNumVariants != 0)
        {
            ++m_lVariantId;
            Glacier::IDraw::Instance()->RemoveBaseGeom(BaseGeom(), true);
        }
    }

    void ZHM3Actor::CreateAndHideWeapon()
    {
        if (m_rWeaponTemplate == 0 || m_rWeapon != 0)
            return;
        const Glacier::ZREF weaponRef = CreateWeapon();
        Glacier::ZItem* weapon = Glacier::ZGEOM::RefCast<Glacier::ZItem>(weaponRef);
        if (weapon != nullptr)
            weapon->SetState(Glacier::IS_HIDE, nullptr);
    }

    bool ZHM3Actor::CreateBloodSplatter(Glacier::ZGEOM* splatters, const Glacier::ZVector3& position,
        const Glacier::ZVector3& direction, int bone, Glacier::ZIKLNKOBJ* hitObject, uint32_t prim, bool alternate)
    {
        // PC 0x639D50: a collision miss returns before accessing either object.
        Glacier::COLI coli;
        if (!Glacier::ZBloodSplatters::MakeBloodSplatterColiCheck(position, direction, coli))
            return false;
        const uint8_t boneId = static_cast<uint8_t>(bone);
        float size = hitObject->GetBoneVolume(hitObject->GetBoneNrFromId(boneId)) * (1.0f / 78.0f);
        if (boneId == 7)
            size *= 10.0f;
        size = std::clamp(size, 10.0f, 100.0f);
        const double remaining = 1.0 - coli.t;
        const float impact = static_cast<float>(1.0 - remaining * remaining);
        const float markSize = static_cast<float>((static_cast<double>(size) - 1.0) * impact + 1.0);
        static_cast<Glacier::ZBloodSplatters*>(splatters)->CreateBloodSplatter(
            &coli, prim, markSize, true, alternate, hitObject->IsDerivedFrom<Glacier::ZPlayer>());
        return true;
    }

    Glacier::ZGEOM* ZHM3Actor::GetBloodSpurtAllocator(EBloodSpurtType type)
    {
        static const char* const names[] = {"BloodSpurt", "KnifeSlash", "KnifeSlit", "KnifeImpact", "BluntImpact"};
        if (type < BloodSpurt || type > BluntImpact)
            return nullptr;
        Glacier::ZGEOM* resource = Glacier::ZGEOM::RefToPtr(
            Glacier::g_pEngineData->GetSceneCom()->GetSceneRef(names[type]));
        if (!resource)
            return nullptr;
        auto* group = Glacier::geom_cast<Glacier::ZGROUP>(resource);
        if (!group)
            return nullptr;
        for (Glacier::ZBaseGeom* child = group->FirstChild(); child; child = child->Next())
            if (auto* allocator = Glacier::geom_cast<Glacier::ZAllocMany>(child->GetGeom()))
                return allocator;
        return nullptr;
    }

    bool ZHM3Actor::TriggerWeaponPush(ZHM3ItemTemplateWeapon* weaponTemplate)
    {
        if (m_eActorSpecies != eHuman || weaponTemplate == nullptr)
            return false;
        switch (static_cast<int>(weaponTemplate->GetHM3ItemType()))
        {
        case 7: case 26: case 37: case 39: case 59: case 202: case 313: case 314: case 315:
            if (Glacier::g_pSysInterface->FrameTime.secs >
                static_cast<int>((lastSpecialPushTime + 1.0f) * 1024.0f))
            {
                lastSpecialPushTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f);
                OnPushed(nullptr, true, false);
            }
            return true;
        default:
            return false;
        }
    }

    bool ZHM3Actor::HandleSpecialPush(Glacier::ZItem* item)
    {
        return TriggerWeaponPush(ZHM3ItemTool::GetHM3ItemTemplateWeapon(item));
    }

    void ZHM3Actor::BeginBodyPlacement(const Glacier::ZMat3x3& matrix,
        const Glacier::ZVector3& position, bool removeSeeable)
    {
        m_eBodyPosition = eLyingDown;
        if (removeSeeable)
            Glacier::ZCheckVisible::m_pCheckVisible->RemoveSeeableActor(this);
        DisableDrag(false);
        SetShootIntoGround(false);
        ActivateRagdoll(false, false, false);
        SetActorRootTM(matrix.Get(), position.Get());
        m_pkBoid->m_Tracker = position;
        Glacier::Animation::Header* anim = ResolveActorAnim(this, m_pPutBodyOnTable);
        if (anim != nullptr)
        {
            StopAllAnims(false);
            ActivateAnim(anim, 0x21);
        }
    }

    void ZHM3Actor::PlayBodyPlacementAnim(ZHitman3*, int placementType,
        const Glacier::ZMat3x3& matrix, const Glacier::ZVector3& position)
    {
        SetShootIntoGround(false);
        ActivateRagdoll(false, false, false);
        SetActorRootTM(matrix.Get(), position.Get());
        m_pkBoid->m_Tracker = position;
        Glacier::Animation::Header* anim = nullptr;
        if (placementType == 2 || placementType == 3 || placementType == 4)
        {
            StopAllAnims(false);
            anim = ResolveActorAnim(this, m_pBodyPlacement);
        }
        else if (placementType == 6)
        {
            StopAllAnims(false);
            anim = ResolveActorAnim(this, m_pBodyPlacementAlt);
        }
        if (!anim)
            return;
        if (placementType == 4)
        {
            const int soundIndex = anim->m_SoundIndex;
            anim->m_SoundIndex = 0;
            PlayAnimSegment(anim, 3, 0.0f, static_cast<float>(anim->m_Frames - 6), 1.0f);
            anim->m_SoundIndex = soundIndex;
        }
        else
        {
            PlayAnimSegment(anim, 3, 0.0f, -1.0f, 1.0f);
        }
    }

    bool ZHM3Actor::IsStoredBody(Glacier::ZREF actorRef) const
    {
        Glacier::ZGEOM* actor = Glacier::ZGEOM::RefToPtr(actorRef);
        if (actor == nullptr || !actor->IsDerivedFrom<Glacier::ZLNKOBJ>())
            return false;
        for (uint32_t i = 0; i < static_cast<uint8_t>(m_iMaxBody); ++i)
            if (m_BodyArray[i].pBody == actor)
                return m_BodyArray[i].bNude || static_cast<ZHM3Actor*>(actor)->IsWearingClothes();
        return false;
    }

    void ZHM3Actor::StoreBody(Glacier::ZREF actorRef)
    {
        Glacier::ZGEOM* actor = Glacier::ZGEOM::RefToPtr(actorRef);
        if (actor == nullptr || !actor->IsDerivedFrom<Glacier::ZLNKOBJ>())
            return;
        Glacier::ZVector3 pos{};
        actor->GetRootPoint(pos);
        const bool nude = !static_cast<ZHM3Actor*>(actor)->IsWearingClothes();
        for (uint32_t i = 0; i < static_cast<uint8_t>(m_iMaxBody); ++i)
        {
            SBodyInfo& body = m_BodyArray[i];
            if (body.pBody == actor)
            {
                if (!body.bNude && nude)
                    body.bNude = true;
                body.oldpos[0] = static_cast<int16_t>(pos.x);
                body.oldpos[1] = static_cast<int16_t>(pos.y);
                body.oldpos[2] = static_cast<int16_t>(pos.z);
                return;
            }
        }
        SBodyInfo& body = m_BodyArray[static_cast<uint8_t>(m_iStoreBody)];
        body.pBody = actor;
        body.bNude = nude;
        body.oldpos[0] = static_cast<int16_t>(pos.x);
        body.oldpos[1] = static_cast<int16_t>(pos.y);
        body.oldpos[2] = static_cast<int16_t>(pos.z);
        m_iStoreBody = static_cast<int8_t>((static_cast<uint8_t>(m_iStoreBody) + 1) % 10);
        if (static_cast<uint8_t>(m_iMaxBody) < 10)
            ++m_iMaxBody;
    }

    bool ZHM3Actor::ConcealWeaponInHand()
    {
        Glacier::ZItem* weapon = Glacier::ZGEOM::RefCast<Glacier::ZItem>(GetWeapon());
        if (weapon == nullptr)
            return true;
        RemoveAimTarget(0.0f, Glacier::ZIKCALLBACK{});
        Glacier::ZIKHAND* hand = nullptr;
        if (weapon == GetRHandItem())
            hand = GetRHand();
        else if (weapon == GetLHandItem())
            hand = GetLHand();
        else
            return false;
        auto* weaponTemplate = Glacier::ZGEOM::RefCast<Glacier::ZItemTemplateWeapon>(GetWeaponTemplate());
        if (weaponTemplate != nullptr)
        {
            const int type = weaponTemplate->GetWeaponType();
            if (static_cast<unsigned int>(type) <= 2 || type == 13)
            {
                AttachItemToHand(hand, 0);
                weapon->SetState(Glacier::IS_HIDE, nullptr);
                return true;
            }
        }
        return false;
    }

    bool ZHM3Actor::CheckFireLine(Glacier::ZREF target, float range, Glacier::ZREF& hitRef, Glacier::ZVector3& hitPos)
    {
        auto* weapon = Glacier::ZGEOM::RefCast<Glacier::ZItemWeapon>(GetWeapon());
        Glacier::ZVector3 end{};
        const bool hasAimTarget = GetAimTarget(end);
        end.y += 10.0f;
        if (weapon == nullptr || !hasAimTarget)
            return false;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 start;
        weapon->GetFirePosition(&matrix, &start);
        weapon->GetRootMatPos(matrix, start);
        Glacier::ZVector3 actorPosition{};
        GetRootPoint(actorPosition);
        start += Glacier::ZVector3(&matrix.data[6]) * Glacier::vdist(actorPosition, start);
        Glacier::ZVector3 direction = end - start;
        Glacier::COLI coli;
        coli.lp = start;
        coli.ln = direction * 1.1f;
        const uint32_t control = (BaseGeom()->m_lControl & 1u) | 6u;
        BaseGeom()->SetControl(0, control);
        const bool hit = Glacier::g_pEngineData->m_pRoot->ChkLineColi(&coli, Glacier::GT_StdObjs, 7, -1, true, true);
        BaseGeom()->SetControl(control, 0);
        const bool actorBlocked = IsActorInShotPath(direction, range);
        Glacier::ZGEOM* targetGeom = Glacier::ZGEOM::RefToPtr(target);
        ZASSERT(targetGeom != nullptr);
        if (hit && coli.ColiRef != target)
        {
            hitRef = coli.ColiRef;
            hitPos = coli.cp;
        }
        if (targetGeom->IsDerivedFrom<Glacier::ZLNKOBJ>())
            return hit && coli.ColiRef == target && !actorBlocked;
        return !actorBlocked && coli.t > 0.89999998f;
    }

    bool ZHM3Actor::IsHitmanHidingBehindNextDoor(Glacier::ZREF&, Glacier::ZVector3& position)
    {
        // PC 0x63AC50 / PS2 0x5C0034 leave the door-ref argument untouched.
        // The existing implementation's first (float) argument is likewise unused.
        return GetDoorAvoidancePosition(0.0f, position);
    }

    bool ZHM3Actor::GetDoorAvoidancePosition(float, Glacier::ZVector3& position)
    {
        Glacier::ZGEOM* door = m_UseDoorInfo.m_CurrentDoorGeom;
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!door || !gameData || !gameData->m_Hitman3)
            return false;
        Glacier::ZVector3 hitmanPos, doorPos, size;
        gameData->m_Hitman3->GetRootPoint(hitmanPos);
        Glacier::ZMat3x3 matrix;
        door->GetRootTM(matrix, doorPos);
        door->GetCen(doorPos);
        door->GetRootPoint(doorPos);
        door->GetSize(size);
        Glacier::ZVector3 local = hitmanPos - doorPos;
        Glacier::vmtmul(local, local, matrix);
        if (door->IsDerivedFrom<Glacier::ZGROUP>())
        {
            if (std::fabs(size.z) <= std::fabs(local.z) || std::fabs(local.x) >= 200.0f)
                return false;
        }
        else if (std::fabs(size.x) <= std::fabs(local.x) || std::fabs(local.z) >= 100.0f)
            return false;
        position = {local.x < 0.0f ? -size.x : size.x, 0.0f,
                    local.z < 0.0f ? -size.z : size.z};
        door->GetRootVect(position);
        position += doorPos;
        return true;
    }

    void ZHM3Actor::UpdateDoorUse()
    {
        bool reset = m_Path.m_Size <= 0;
        if (!reset)
        {
            if ((m_DoorMovementFlags & 1u) == 0)
                return;
            reset = m_UseDoorInfo.m_CurrentDoorGeom == nullptr;
        }
        if (!reset)
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            GetActorRootTM(matrix.data, position.Get());
            Glacier::ZVector3 facing(matrix.data);
            Glacier::vneg(facing);
            ZASSERT(m_iQuePos < m_iProgramQueSize);
            Glacier::ZVector3 target;
            m_Path.GetPosition(m_ProgramQue[m_iQuePos].m_StartIndex, target);
            target.y = position.y;
            target -= position;
            const float distance = Glacier::vlen(target);
            reset = (distance > 50.0f && Glacier::vdot(target, facing) < 0.0f) || distance > 300.0f;
        }
        if (reset)
        {
            PreparePath();
            return;
        }
        const int now = Glacier::g_pSysInterface->FrameTime.secs;
        if (now - m_UseDoorInfo.m_LastDoorPing < 1024)
            return;
        SDoorUserInfo payload{};
        payload.pUser = this;
        payload.lDirection = m_DoorDirectionFlags & 1u;
        payload.lKeepDoorOpen = 1u;
        SendCommand(m_UseDoorInfo.m_CurrentDoorGeom,
            Glacier::g_pEngineData->RegisterZMsg("RegisterNearbyUser", 0, __FILE__, __LINE__), &payload);
        m_UseDoorInfo.m_LastDoorPing = now;
    }

    bool ZHM3Actor::MoveActorAroundWall(const Glacier::ZVector3& target, Glacier::ZGEOM* actor)
    {
        Glacier::ZVector3 actorPos;
        actor->GetRootPoint(actorPos);
        Glacier::PF4::ZLocation location;
        Glacier::g_pEngineData->m_pPathfinder4Data->MapLocation(target, location);
        const float endpoint[2]{actorPos.x, actorPos.z};
        float wall[2][3];
        float selectedPoint[3];
        bool hitWall = false;
        const float distance = Glacier::vdist(actorPos, target);
        // PC 0x63B09D: actor XZ endpoint, separate wall/point outputs, null end location, both flags false.
        const float hitDistance = Glacier::g_pEngineData->m_pPathfinder4Data->FindWallIntersection(
            location, endpoint, distance, wall, selectedPoint, hitWall, nullptr, false, false);
        if (!hitWall)
            return false;
        Glacier::ZVector3 move = actorPos - target;
        Glacier::vnorm(move);
        Glacier::vscalar(move, hitDistance * 0.7f);
        static_cast<Glacier::ZActor*>(actor)->m_pkBoid->TeleportPositionBoidOnly(target + move);
        return true;
    }

    void ZHM3Actor::UpdateElevatorState(bool force)
    {
        if (!m_ExtraFlags.m_bUpdateElevatorState)
        {
            if (m_rContainingElevator != 0)
                m_Flags.m_bDetachFromElevator = true;
            m_rContainingElevator = 0;
            return;
        }

        const uint8_t elapsed = static_cast<uint8_t>(
            static_cast<uint32_t>(std::ceil(Glacier::g_pSysInterface->DeltaFrameTime * 128.0f)));
        if (!force && elapsed <= m_ExtraFlags.m_iTimeToNextElevatorUpdate)
        {
            m_ExtraFlags.m_iTimeToNextElevatorUpdate -= elapsed;
            return;
        }

        ZHM3GameData* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const Glacier::ZREF closest = gameData != nullptr ? gameData->FindClosestElevator(GetRef(), 1000.0f) : 0;
        float nextUpdateDistance = 1000.0f;
        bool inside = false;
        Glacier::ZVector3 elevatorPosition{};

        if (closest != 0)
        {
            Glacier::ZGEOM* elevator = Glacier::ZGEOM::RefToPtr(closest);
            Glacier::ZGEOM* bound = nullptr;
            elevator->SendCommand(
                Glacier::g_pEngineData->RegisterZMsg("GETELEVBOUND", 0, __FILE__, __LINE__), &bound, nullptr);
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 center;
            Glacier::ZVector3 size;
            if (bound != nullptr)
            {
                bound->GetSize(size);
                bound->GetRootTM(matrix, center);
                bound->GetCen(center);
                bound->GetRootPoint(center);
                size.y += 50.0f;
            }
            else
            {
                elevator->GetSize(size);
                elevator->GetRootTM(matrix, center);
                center.y += size.y;
            }

            Glacier::ZREF hatch = 0;
            elevator->SendCommand(
                Glacier::g_pEngineData->RegisterZMsg("GetHatchGeom", 0, __FILE__, __LINE__),
                &hatch, nullptr);
            // PC 0x63B2BA..0x63B2D1 extends height only for a hatch without custom bounds.
            if (hatch != 0 && bound == nullptr)
                size.y += 100.0f;

            Glacier::ZMat3x3 actorMatrix;
            Glacier::ZVector3 actorPosition;
            GetRootTM(actorMatrix, actorPosition);
            Glacier::ZVector3 local = actorPosition - center;
            nextUpdateDistance = std::max(1.0f,
                std::sqrt(local.x * local.x + local.z * local.z) -
                std::sqrt(size.x * size.x + size.z * size.z));
            Glacier::vmtmul(local, local, matrix);
            inside = std::fabs(local.x) <= size.x && std::fabs(local.y) <= size.y &&
                std::fabs(local.z) <= size.z;
            elevator->GetRootPoint(elevatorPosition);
        }

        if (inside)
        {
            if (m_rContainingElevator == 0)
            {
                m_Flags.m_bAttachToElevator = true;
                if (m_sActorElevatorInfo.eAEState != AE_MOVE_INSIDEELEVATOR)
                {
                    MoveActorAroundWall(elevatorPosition, this);
                    m_sActorElevatorInfo.eAEState = AE_INSIDE_ELEVATOR;
                    m_sActorElevatorInfo.rElevator = closest;
                }
            }
            m_rContainingElevator = closest;
        }
        else
        {
            if (m_rContainingElevator != 0)
            {
                m_Flags.m_bDetachFromElevator = true;
                if (m_sActorElevatorInfo.eAEState != AE_MOVE_OUTSIDEELEVATOR)
                {
                    Glacier::ZGEOM* oldElevator = Glacier::ZGEOM::RefToPtr(m_rContainingElevator);
                    Glacier::ZVector3 oldPosition;
                    Glacier::ZVector3 actorPosition;
                    oldElevator->GetRootPoint(oldPosition);
                    GetRootPoint(actorPosition);
                    Glacier::ZVector3 move = actorPosition - oldPosition;
                    Glacier::vsetlen(move, 100.0f);
                    MoveActorAroundWall(actorPosition + move, this);
                    m_sActorElevatorInfo.rElevator = 0;
                    m_sActorElevatorInfo.eAEState = AE_NONE;
                }
            }
            m_rContainingElevator = 0;
        }

        m_ExtraFlags.m_iTimeToNextElevatorUpdate = static_cast<uint32_t>(
            std::min(nextUpdateDistance * 0.31999999f, 255.0f));
    }

    // PC 0x638010; PS2 0x5C5D50. A negative result is intentional: it is relative to the path end.
    float ZHM3Actor::CalculateStopDistanceToAvoidObstacle()
    {
        const auto& source = m_Entity.GetLocation();
        const auto& destination = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_Entity.GetLocation();
        Glacier::PF4::ZPath path;
        Glacier::PF4::ZPathRequest request{};
        request.m_Source = &source;
        request.m_Dest = &destination;
        request.m_Path = &path;
        request.m_ActorKeymask = m_iPathfinderDoorKeyMask;
        auto* pathfinder = Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data;
        float endpoint[2]{destination.m_vPos.x, destination.m_vPos.z};
        float wall[2][3];
        float selectedPoint[3];
        bool hitWall = false;
        // PC 0x6380F4: separate wall/point outputs, null end location, both flags false.
        pathfinder->FindWallIntersection(source, endpoint, Glacier::vdist(source.m_vPos, destination.m_vPos),
            wall, selectedPoint, hitWall, nullptr, false, false);
        if (!hitWall)
            return 0.0f;

        pathfinder->FindPath(&request);
        bool found = false;
        int index = 0;
        if (path.m_Size >= 3)
        {
            for (int i = path.m_Size - 2; i > 0; --i)
            {
                Glacier::ZVector3 position;
                path.GetPosition(i, position);
                endpoint[0] = position.x;
                endpoint[1] = position.z;
                // PC 0x638193: destination source, path-point XZ endpoint; same null/false/false tail.
                pathfinder->FindWallIntersection(destination, endpoint, Glacier::vdist(position, destination.m_vPos),
                    wall, selectedPoint, hitWall, nullptr, false, false);
                if (hitWall)
                    break;
                found = true;
                index = i;
                if (path.GetAction(i) == 7)
                    break;
            }
        }
        const float result = found ? path.GetDistanceFromStart(index) - path.m_Cost : 0.0f;
        pathfinder->FreePath(&path);
        return result;
    }

    // PC 0x63B830: XOR AL,AL on failure; MOV AL,1 at 0x63B9E3. SI 0x6A41AD forwards AL (RET 8).
    bool ZHM3Actor::GetBodyCheckPosDir(Glacier::ZVector3& position, Glacier::ZVector3& direction)
    {
        if (GetActorState() == ACTORSTATE_AWAKE)
            return false;
        Glacier::ZMat3x3 boneMat;
        Glacier::ZVector3 bonePos;
        GetIKBoneMatPos(3, boneMat, bonePos);
        GetRootMatPos(boneMat, bonePos);
        Glacier::ZVector3 side;
        Glacier::ZVector3 up{0.0f, 1.0f, 0.0f};
        Glacier::vcross(side, up, Glacier::ZVector3(&boneMat.data[0]));
        side.y = 0.0f;
        Glacier::vnorm(side);
        Glacier::PF4::ZLocation location;
        Glacier::g_pEngineData->m_pPathfinder4Data->MapLocation(bonePos, location);
        for (int i = 0; i < 2; ++i)
        {
            Glacier::vneg(side);
            position = bonePos + side * 100.0f;
            if (!Glacier::g_pEngineData->m_pPathfinder4Data->PositionInside(position))
                continue;
            float wall[2][3];
            float selectedPoint[3];
            bool hit = false;
            const float endpoint[2]{position.x, position.z};
            // PC 0x63B830 passes separate wall/point buffers and a null end location.
            Glacier::g_pEngineData->m_pPathfinder4Data->FindWallIntersection(
                location, endpoint, 100.0f, wall, selectedPoint, hit, nullptr, false, false);
            if (!hit)
            {
                GetIKBoneMatPos(HeadBoneIndex(), boneMat, bonePos);
                GetRootMatPos(boneMat, bonePos);
                direction = bonePos - position;
                direction.y = 0.0f;
                Glacier::vnorm(direction);
                return true;
            }
        }
        return false;
    }

    bool ZHM3Actor::CanMoveChair(Glacier::Animation::Header* anim, bool pulledOut)
    {
        if (m_pChair == nullptr)
            return false;
        auto* furniture = static_cast<ZFurniture*>(m_pChair->FindEvent("Furniture"));
        if (!furniture || furniture->m_iType != MOVEABLECHAIR)
            return false;
        if (pulledOut != furniture->m_Bits.bPulledIn)
            return false;
        StartActionMoveChair(anim, pulledOut);
        return true;
    }

    bool ZHM3Actor::CreateBloodPoolAndCheckRetry()
    {
        auto& materialDb = Glacier::BS_Runtime::ZMaterialDescriptionDB::Instance();
        const int property = materialDb.GetPropertyId("BloodStain");
        if (property == -1)
            return false;
        if (GetBoneModifier()->IsRagdollActive())
            return true;
        auto* bloodStains = Glacier::ZGEOM::RefCast<Glacier::ZBloodStains>(
            Glacier::g_pEngineData->GetSceneCom()->GetSceneRef("rBloodStains"));
        if (!bloodStains)
            return false;
        Glacier::ZVector3 position;
        GetRootPoint(position);
        position.y += 100.0f;
        Glacier::COLI coli;
        coli.lp = position;
        coli.ln = {0.0f, -200.0f, 0.0f};
        if (Glacier::g_pEngineData->m_pRoot->ChkLineColi(&coli, Glacier::GT_StdObjs, 3, -1, true, false))
        {
            const uint32_t material = coli.m_iColiMaterialDescId != 0 ? coli.m_iColiMaterialDescId : 1;
            const Glacier::ZREF templateRef = *materialDb.GetProperty<Glacier::ZREF>(
                Glacier::BS_Runtime::PT_ResID_Scene, material, property);
            if (templateRef != 0)
            {
                Glacier::ZGEOM* bloodTemplate = Glacier::ZGEOM::RefToPtr(templateRef);
                bloodStains->CreateBloodStain(&coli, bloodTemplate->BaseGeom()->m_lPrim, 80.0f, false);
            }
        }
        return false;
    }

    void ZHM3Actor::UpdateCollisionSoundAndEffects()
    {
        const Glacier::SRagdollCollisionInfo* info = GetBoneModifier()->GetCollisionInfo();
        if (!info)
            return;
        Glacier::ZSoundDllBase* soundDll = Glacier::g_pSysInterface->GetSoundDll();
        auto& materialDb = Glacier::BS_Runtime::ZMaterialDescriptionDB::Instance();
        const bool quiet = m_pDragPerson != nullptr &&
            m_pDragPerson != static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (soundDll != nullptr && info->bCollision)
        {
            const uint32_t soundMaterial = m_rMaterial != 0 ? *materialDb.GetProperty<uint32_t>(
                Glacier::BS_Runtime::PT_ResID_Audio, m_rMaterial, m_MaterialProperty_SoundMaterial.m_Value) : 0;
            for (int i = 0; i < 6; ++i)
            {
                const auto& part = info->sPartColi[i];
                if (!part.bImpact || Glacier::vlen2(part.vel) <= 1.0f)
                    continue;
                Glacier::ZMat3x3 matrix = BaseGeom()->m_mMat;
                Glacier::ZVector3 position{};
                const uint32_t sound = soundDll->GetMapping(m_MaterialDef.GetSoundFromEnumIndex(static_cast<uint8_t>(i + 7)), soundMaterial);
                const Glacier::SREF ref = BaseGeom()->ParentGroup()->AddSound3d(matrix.data, position.Get(), sound, 0, 0, 0);
                Glacier::ZSoundObject* object = Glacier::g_pEngineData->SRefToPtr(ref);
                if (object != nullptr)
                {
                    object->SetVolumeAttenuation(std::min(Glacier::vlen(part.vel) * 0.25f, 1.0f));
                    if (quiet || m_Flags.m_bIsBodyBag)
                    {
                        if (object->m_iVolume != 0)
                        {
                            object->m_fMinDist = 50.0f;
                            object->m_fMaxDist = static_cast<float>(object->m_iVolume) * 50.0f * 5.1200657f;
                        }
                        else
                        {
                            object->m_fMinDist = 1.0f;
                            object->m_fMaxDist = 2.0f;
                        }
                        object->m_iMaxDistModel = 10;
                    }
                }
            }
        }
        if (info->bInWater && info->bWaterImpact)
        {
            auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            Glacier::ZGEOM* splash = gameData && gameData->m_LevelControl
                ? Glacier::ZGEOM::RefToPtr(gameData->m_LevelControl->GetWaterSplashParticlesystem()) : nullptr;
            if (splash && (BaseGeom()->m_lControl & 0x800) == 0 &&
                (BaseGeom()->m_lControl & 0x1000) != 0 && Glacier::g_pSysInterface->m_lFrameCount > 10)
            {
                Glacier::ZVector3 velocity{};
                GetBoneModifier()->GetParticleVel(velocity, 5);
                if (velocity.y == 0.0f || velocity.y < -8.0f)
                {
                    Glacier::ZMat3x3 matrix;
                    Glacier::mreset(matrix);
                    Glacier::ZVector3 position{};
                    BaseGeom()->GetRootMatPos(matrix, position);
                    splash->SetRootTM(matrix, position);
                    SendCommandRecursive(splash->GetRef(), Glacier::g_pEngineData->RegisterZMsg("Activate", 0, __FILE__, __LINE__), nullptr);
                }
            }
            if (soundDll != nullptr)
            {
                const Glacier::TMaterialDescID water = materialDb.GetMaterialDescriptionId("Water");
                const uint32_t soundMaterial = water.m_Value != 0 ? *materialDb.GetProperty<uint32_t>(
                    Glacier::BS_Runtime::PT_ResID_Audio, water.m_Value, m_MaterialProperty_SoundMaterial.m_Value) : 0;
                const uint32_t sound = soundDll->GetMapping(m_MaterialDef.GetSoundFromEnumIndex(7), soundMaterial);
                Glacier::ZVector3 position{};
                const Glacier::SREF ref = BaseGeom()->ParentGroup()->AddSound3d(BaseGeom()->m_mMat.data, position.Get(), sound, 0, 0, 0);
                Glacier::ZSoundObject* object = Glacier::g_pEngineData->SRefToPtr(ref);
                if (object != nullptr)
                {
                    Glacier::ZVector3 velocity{};
                    GetBoneModifier()->GetParticleVel(velocity, 5);
                    object->SetVolumeAttenuation(std::min(std::fabs(velocity.y), 1.0f));
                }
            }
        }
    }

    void ZHM3Actor::DropItemsInHand()
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (gameData->m_LevelControl != nullptr)
            gameData->m_LevelControl->OnActorDropItemsInHand(this);
        Glacier::ZItem* right = GetRHandItem();
        if (right != nullptr)
        {
            if (gameData->m_LevelLinking.GetCurrentLevelNum() == 8 &&
                right == Glacier::ZGEOM::RefToPtr(GetWeapon()) &&
                static_cast<ZHM3ItemWeapon*>(right)->GetHM3ItemType() == EHM3ItemType::eHM3Gun_SixShooter_01)
                ConcealWeaponInHand();
            else
            {
                SlipRHandItem();
                PerformDrop(right, true, false);
                auto* weapon = Glacier::geom_cast<ZHM3ItemWeapon>(right);
                if (weapon != nullptr && weapon->m_pGround != nullptr)
                    weapon->m_pGround->StopAllAnims(false);
            }
        }
        Glacier::ZItem* left = GetLHandItem();
        if (left != nullptr)
        {
            SlipLHandItem();
            PerformDrop(left, true, false);
            auto* weapon = Glacier::geom_cast<ZHM3ItemWeapon>(left);
            if (weapon != nullptr && weapon->m_pGround != nullptr)
                weapon->m_pGround->StopAllAnims(false);
        }
    }

    void ZHM3Actor::ActivateBloodSplatter(const Glacier::ZVector3& position, const Glacier::ZVector3& direction, int bone)
    {
        if (!Glacier::g_pSysInterface->m_bWantBlood || !WantBloodOnHit())
            return;
        auto& materialDb = Glacier::BS_Runtime::ZMaterialDescriptionDB::Instance();
        const int property = materialDb.GetPropertyId("BloodSplatter");
        const uint32_t material = Glacier::ZCollisionBase::s_pCollisionBase->FindMaterialDescriptor(BaseGeom()->m_lPrim);
        if (property < 0 || !material)
            return;
        const Glacier::ZREF templateRef = *materialDb.GetProperty<Glacier::ZREF>(
            Glacier::BS_Runtime::PT_ResID_Scene, material, property);
        Glacier::ZGEOM* bloodTemplate = Glacier::ZGEOM::RefToPtr(templateRef);
        auto* group = Glacier::geom_cast<Glacier::ZGROUP>(bloodTemplate);
        bool alternate = true;
        if (group && group->FirstChild())
        {
            uint32_t index = static_cast<uint32_t>(
                static_cast<double>(Glacier::g_pSysInterface->Rand(const_cast<char*>(__FILE__), __LINE__)) *
                group->ChildCount() * (1.0 / 32768.0));
            alternate = (index & 3u) == 0;
            Glacier::ZBaseGeom* child = group->FirstChild();
            while (child && index--)
                child = child->Next();
            if (child && child->IsDerivedFrom<Glacier::ZSTDOBJ>())
                bloodTemplate = child->GetGeom();
        }
        Glacier::ZGEOM* splatters = Glacier::ZGEOM::RefToPtr(
            Glacier::g_pEngineData->GetSceneCom()->GetSceneRef("rBloodSplatters"));
        if (!bloodTemplate || !bloodTemplate->BaseGeom()->m_lPrim || !splatters)
            return;
        Glacier::ZVector3 shotDirection = direction;
        Glacier::vnorm(shotDirection);
        Glacier::vscalar(shotDirection, 350.0f);
        if (!CreateBloodSplatter(splatters, position, shotDirection, bone, this,
                bloodTemplate->BaseGeom()->m_lPrim, alternate))
        {
            shotDirection.y -= 100.0f;
            CreateBloodSplatter(splatters, position, shotDirection, bone, this,
                bloodTemplate->BaseGeom()->m_lPrim, alternate);
        }
        CreateBloodSplatter(splatters, position, {0.0f, -200.0f, 0.0f}, bone, this,
            bloodTemplate->BaseGeom()->m_lPrim, alternate);
    }

    void ZHM3Actor::ActivateBloodSpurt(uint32_t bone, const Glacier::Vector3& direction, EBloodSpurtType type)
    {
        if (!Glacier::g_pSysInterface->m_bWantBlood || !m_ExtraFlags.m_bWantBloodOnHit)
            return;
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        Glacier::ZVector3 position{};
        GetBoneMatPos(&matrix, &position, bone);
        GetRootMatPos(matrix, position);
        OrientBloodSpurt(matrix, direction);
        ActivateBloodSplatter(position, Glacier::ZVector3(&matrix.data[3]), static_cast<int>(bone));
        auto* allocator = Glacier::geom_cast<Glacier::ZAllocMany>(GetBloodSpurtAllocator(type));
        if (!allocator)
            return;
        auto* group = Glacier::geom_cast<Glacier::ZGROUP>(allocator->Duplicate(BaseGeom()->ParentGroup(), "blabla", false));
        if (!group)
            return;
        for (Glacier::ZBaseGeom* child = group->FirstChild(); child; child = child->Next())
            if (auto* emitter = Glacier::geom_cast<Glacier::ZParticleEmitter>(child->GetGeom()))
                emitter->SetRootTM(matrix, position);
    }

    void ZHM3Actor::ManageDamage(ZHM3Damage* damage)
    {
        if (!damage || !damage->HitInfo.pColi)
            return;
        m_Flags.m_bLastDamageWeaponOwnerIsHitman = true;
        Glacier::ZIKLNKOBJ::SIKBoneCollision collision = GetBoneCollision(
            damage->HitInfo.pColi->cp, damage->HitInfo.pColi->ln);
        if (damage->m_eDamageType == CLOSECOMBAT || damage->m_eDamageType == PROJECTILE)
        {
            auto* weapon = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(damage->HitInfo.rWeapon));
            if (weapon && ZHM3ItemTool::GetHM3Type(weapon) == EHM3ItemType::eHM3CC_StunGun_01)
            {
                SendCommand(static_cast<Glacier::ZMSGID>(0x92D), nullptr, nullptr);
                return;
            }
            if (weapon && CCWeaponTriggersBloodSpray(weapon))
            {
                static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->ChangeCurrentWeaponToBloody();
                Glacier::ZVector3 direction = damage->HitInfo.pColi->ln;
                Glacier::vneg(direction);
                ActivateBloodSpurt(damage->HitInfo.pColi->cp, direction, KnifeImpact);
            }
        }
        ActorDamagePayload payload{};
        ZHM3HitEvent& event = payload.hit;
        event.InitFromDamage(damage);
        event.iDamage = static_cast<int>(CalcDamage(&collision, damage->m_eDamageType, damage->m_fBaseDamage));
        int flags = 0;
        event.szAnimName = GetHM3AnimNameFromCollision(&collision, false, flags);
        event.iBoneNum = CalcBoneNumber(collision.cBodyPart);
        payload.animControl = flags;
        SendCommand(static_cast<Glacier::ZMSGID>(0x921), &payload, nullptr);
        if ((damage->m_eDamageType == STRANGULATE || damage->m_eDamageType == FALL || damage->m_eDamageType == POISON) &&
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl)
        {
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl->IncCleanKills(GetRef());
        }
        m_pLastDamageFromWeapon = static_cast<ZHM3ItemWeapon*>(Glacier::ZGEOM::RefToPtr(damage->HitInfo.rWeapon));
    }

    void ZHM3Actor::OnProjectileDamage(Glacier::SHitInfo* hitInfo)
    {
        if (!hitInfo || !hitInfo->pColi)
            return;
        Glacier::ZGEOM* owner = Glacier::ZGEOM::RefToPtr(hitInfo->rWeaponOwner);
        auto* weapon = Glacier::ZGEOM::RefCast<ZHM3ItemWeapon>(hitInfo->rWeapon);
        auto* weaponTemplate = Glacier::ZGEOM::RefCast<ZHM3ItemTemplateWeapon>(hitInfo->rWeaponTemplate);
        if (!owner || !weaponTemplate || m_ExtraFlags.m_bDisableRagdollForShots)
            return;
        Glacier::ZItemTemplateAmmo* ammo = weaponTemplate->GetAmmoTemplate(0);
        m_vLastHitPos = hitInfo->pColi->cp;
        m_Flags.m_bLastDamageWeaponOwnerIsHitman = owner->IsDerivedFrom<ZHitman3>();
        if (m_Flags.m_bLastDamageWeaponOwnerIsHitman)
        {
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            Glacier::ZVector3 cameraDirection{0.0f, 0.0f, 1.0f};
            hitman->m_pCameraControl->m_pActiveSubCamera->CameraGeom()->GetRootVect(cameraDirection);
            Glacier::vnorm(cameraDirection);
            Glacier::ZVector3 hitDirection = hitInfo->pColi->ln;
            Glacier::vnorm(hitDirection);
            if (Glacier::vdot(hitDirection, cameraDirection) < 0.0f)
                Glacier::vneg(hitInfo->pColi->ln);
        }
        m_vLastHitDir = hitInfo->pColi->ln;
        m_fLastHitForce = static_cast<float>(weaponTemplate->CalcImpact(nullptr, hitInfo->fRange));
        if (GetActorState() == ACTORSTATE_DEAD)
        {
            if (!IsInElevator() && ActivateRagdoll(true, true, false))
                HitRagdoll(hitInfo->pColi->cp, hitInfo->pColi->ln, m_fLastHitForce);
            return;
        }
        Glacier::ZIKLNKOBJ::SIKBoneCollision collision = GetBoneCollision(hitInfo->pColi->cp, hitInfo->pColi->ln);
        float damage = CalcDamage(&collision, PROJECTILE,
            static_cast<float>(weaponTemplate->CalcDamage(weapon, hitInfo->fRange)));
        ActorDamagePayload payload{};
        ZHM3HitEvent& event = payload.hit;
        event.InitFromHitInfo(hitInfo);
        event.iDamage = static_cast<int>(damage);
        event.iDamageType = ammo != nullptr && static_cast<int>(ammo->GetDamageType()) == 1 ? ANASTETIC : PROJECTILE;
        if (event.iDamageType == PROJECTILE && damage > 0.1f)
            m_Flags.m_bLeaveBloodTrail = true;
        int flags = 0;
        event.szAnimName = GetHM3AnimNameFromCollision(&collision, false, flags);
        event.iBoneNum = CalcBoneNumber(collision.cBodyPart);
        payload.animControl = flags;
        if ((m_LoadSaveMask & 0x800u) != 0 && (event.iBoneNum == 1 || event.iBoneNum == 2))
        {
            event.iDamage = static_cast<int>(damage + damage);
            m_LoadSaveMask &= ~0x800u;
        }
        if (event.iDamage > 10 && event.iBoneNum == 1)
        {
            Glacier::ZVector3 inverse = hitInfo->pColi->ln;
            Glacier::vneg(inverse);
            ActivateBloodSpurt(7, inverse, BloodSpurt);
        }
        SendCommand(static_cast<Glacier::ZMSGID>(0x921), &payload, nullptr);
        if (m_eActorSpecies == eRat)
            m_ActorState = ACTORSTATE_DEAD;
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (gameData->m_LevelLinking.GetCurrentLevelNum() == 8 && owner == gameData->m_Hitman3)
        {
            gameData->m_Hitman3->m_Actions.m_fInjectingTime = 5.0f;
            gameData->m_Hitman3->UpdateObjectVisibleFlags();
            gameData->m_Hitman3->SendObjectVisibleUpdate();
        }
        if (GetActorState() != ACTORSTATE_DEAD && owner->IsDerivedFrom<ZHitman3>() &&
            m_eActorSpecies == eHuman && gameData->m_LevelControl != nullptr)
        {
            ++ZHM3LevelControl::g_iShotHitsNr;
            if (CalcBoneNumber(collision.cBodyPart) == 1 &&
                Glacier::g_pSysInterface->FrameTime.secs > static_cast<int>(gameData->m_Hitman3->m_fLastHeadShotTime * 1024.0f))
            {
                gameData->m_Hitman3->m_fLastHeadShotTime =
                    static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * (1.0f / 1024.0f);
                if (m_eCharacterType != eCharacterType_Animal)
                    ++ZHM3LevelControl::g_iHeadShotsNr;
                gameData->m_Hitman3->DeathSequenceActorHeadShot();
            }
        }
        m_pLastDamageFromWeapon = weapon;
        ZASSERT(weapon != nullptr && weapon->IsDerivedFrom<Glacier::ZItemWeapon>());
    }

    void ZHM3Actor::AllocBreathEmitter()
    {
        if (GetActorState() == ACTORSTATE_DEAD)
            return;
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!m_pBreathEmitter && gameData && gameData->m_LevelControl)
            m_pBreathEmitter = gameData->m_LevelControl->AllocBreathEmitter(BaseGeom()->ParentGroup());
        if (m_pBreathEmitter)
            AddMouthEmitter(m_pBreathEmitter->GetRef());
    }

    void ZHM3Actor::FreeBreathEmitter()
    {
        if (m_pBreathEmitter == nullptr)
            return;
        RemoveMouthEmitter(m_pBreathEmitter->GetRef());
        auto* allocator = Glacier::geom_cast<Glacier::ZAllocMany>(m_pBreathEmitter->BaseGeom()->ParentGroup());
        ZASSERT(allocator);
        if (allocator)
            allocator->Free(false);
        m_pBreathEmitter = nullptr;
    }

    void ZHM3Actor::HandleDamageMessage(ZHM3Damage* damage)
    {
        if (!damage)
            return;
        m_Flags.m_bLastDamageWeaponOwnerIsHitman = true;
        if (damage->m_eDamageType == LARGEBLUNT)
            m_Flags.m_bLeaveBloodTrail = true;
        if (damage->m_eDamageType == ANASTETIC)
        {
            ManageDamage(damage);
            SendCommand(Glacier::g_pEngineData->RegisterZMsg("ActorInfectedAnastetic", 0, __FILE__, __LINE__), nullptr, nullptr);
            SetActorState(ACTORSTATE_UNCONSCIOUS);
            SetSeeing(false);
            Glacier::ZCheckVisible::m_pCheckVisible->AddSeeableActor(this, 4);
            StopAllAnims(false);
            EnableDrag(false);
            EnablePickupClothes();
            SendCommand(this, Glacier::g_pEngineData->RegisterZMsg("InventoryOwnerUnconsious", 0, __FILE__, __LINE__), nullptr);
            CreateAndHideWeapon();
            ActivateRagdollOrAnim();
            return;
        }
        if (damage->m_eDamageType == LAXATIVE_THISISNOTUSED)
        {
            ZASSERT(false);
            return;
        }
        m_vLastHitPos = *damage->GetHitLocation();
        m_vLastHitDir = *damage->GetHitNormal();
        m_fLastHitForce = std::min(damage->m_fBaseDamage, 1.0f);
        if (damage->m_eDamageType == EXPLOSIVE && !m_ExtraFlags.m_bDisableRagdollForShots &&
            damage->m_fBaseDamage > m_fStartingHitpoints)
        {
            if (ActivateRagdoll(true, true, false))
                HitRagdoll(*damage->GetHitLocation(), *damage->GetHitNormal(), m_fLastHitForce);
            auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (gameData->m_LevelControl)
                gameData->m_LevelControl->WeaponUsed(damage->HitInfo.rWeapon, GetRef());
            StopSpeech(false);
            SendCommand(static_cast<Glacier::ZMSGID>(2350), nullptr, nullptr);
            return;
        }
        ManageDamage(damage);
        if (damage->m_eDamageType == CUTTHROAT)
            m_LoadSaveMask |= 0x80;
    }

    void ZHM3Actor::StaticReset()
    {
        bInitializedStaticAnimsZHM3Actor = false;
    }

    void ZHM3Actor::Initialize(const char*, Glacier::ZBaseGeom*)
    {
        m_LoadSaveMask &= 0xE084u;
        ResetHitmanVisibilityState();
        m_Flags.m_LoadSaveMask = (m_Flags.m_LoadSaveMask & 0x3800401Cu) | 0xC0E200E0u;
        m_ExtraFlags.m_bRigidBodyInUse = false;
        m_ExtraFlags.m_bDieWithoutRagdollOrAnim = false;
        m_ExtraFlags.m_bDieWithoutRagdollOneshot = false;
        m_ExtraFlags.m_bForceDisableDragAction = false;
        m_ExtraFlags.m_bUpdateElevatorState = true;
        m_ExtraFlags.m_bDoNotAddActorToVisionSystem = false;
        m_ExtraFlags.m_bDoNotMoveHipOutOfGeometry = false;
        m_ExtraFlags.m_bDisableRagdollForShots = false;
        m_ExtraFlags.m_bIsHoldingShootableItemL = false;
        m_ExtraFlags.m_bIsHoldingShootableItemR = false;
        m_ExtraFlags.m_bWantBloodOnHit = true;
        m_bUBHoldAnimsEnabled = true;
        m_fHunger = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * 100.0f;
        m_fThirst = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * 100.0f;
        m_fToilet = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * 100.0f;
        m_fInterest = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * 100.0f;
        m_sActorElevatorInfo = {};
        m_sActorElevatorInfo.nCellIdx = -1;
        m_DoorMovementFlags &= ~1u;
        m_DoorOpenStateFlags = (m_DoorOpenStateFlags & ~3u) | 2u;
        m_ExtraFlags.m_iTimeToNextElevatorUpdate = static_cast<uint32_t>(
            Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * 256.0f);
        m_iScriptPriorityUpdate = static_cast<int8_t>(
            Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * 255.0f);
        m_HumanShieldWeight = 0.0f;
        m_BlinkCycle = 1.0f;
        m_Mood = 0;
        m_MoodScale = 0.0f;
        m_eLastPushedLevel = IL_Neutral;
        m_rDragTarget = 0;
        m_pDragPerson = nullptr;
        m_iDragParticle = 0;
        m_eBodyPosition = eNormal;
        m_fBaseForce = 1.0f;
        m_pDeathAnim = nullptr;
        m_pScriptUbAnim = nullptr;
        m_pSpecialPushAnim = nullptr;
        m_ActorSpeciesValue = eHuman;
        m_fTension = 0.0f;
        m_iMaxBody = 0;
        m_iStoreBody = 0;
        m_pCurrentRoom = nullptr;
        m_bOnScreenLastFrame = true;
        m_fLeaveScreenTime = 0.0f;
        m_pBreathEmitter = nullptr;
        m_pMouthEmitters = nullptr;
        m_bIsInOutsideLocation = false;
        m_bIsInWater = false;
        m_iNumVariants = 0;
        m_bHidePrimFromCamera = false;
        m_bFootStepSoundsEnabled = true;
        m_tFriskBoxIntrusionStartTime = 0;
        m_pLastDamageFromWeapon = nullptr;
        m_UseDoorInfo.m_CurrentDoorGeom = nullptr;
        m_UseDoorInfo.m_LastDoorPing = 0;
        m_UseDoorInfo.m_LastDirectPathQuery = 0;
        m_UseDoorInfo.m_HasPausedSecs = 0.0f;
        m_UseDoorInfo.m_DoorNormal.Reset();
        m_UseDoorInfo.m_LoadSaveMask &= ~3u;
        m_rContainingElevator = 0;
        m_rOldParent = 0;
        m_pSuspectedSuit = nullptr;
        m_vLastHitPos = {};
        m_vLastHitDir = {};
        m_fLastHitForce = 1.0f;
        m_fTimeSinceLastOneliner = -999.0f;
        m_TimeOfLastAnyActorSpeech = -999.0f;
        m_bBlinkingDisabled = false;
    }

    void ZHM3Actor::GetOverrideHitpoints(uint32_t& hitpoints)
    {
        hitpoints = static_cast<uint32_t>(m_fHitpoints);
    }

    void ZHM3Actor::SetOverrideHitpoints(const uint32_t& hitpoints)
    {
        InitializeHitpoints(static_cast<float>(hitpoints));
    }

    void ZHM3Actor::UpdateNeeds()
    {
        const float dt = Glacier::g_pSysInterface->DeltaFrameTime;
        if (m_fHunger < 100.0f)
            m_fHunger += m_fHungerTime * dt;
        if (m_fThirst < 100.0f)
            m_fThirst += m_fThirstTime * dt;
        if (m_fToilet < 100.0f)
            m_fToilet += m_fToiletTime * dt;
        if (m_fInterest < 100.0f)
            m_fInterest += m_fInterestTime * dt;
    }

    void ZHM3Actor::SetVisionRangeAndFOV(float range, float fov)
    {
        if (Glacier::ZCheckVisible::m_pCheckVisible != nullptr)
        {
            Glacier::ZCheckVisible::m_pCheckVisible->SetFOV(this, fov);
            Glacier::ZCheckVisible::m_pCheckVisible->SetVisionRange(this, range);
        }
    }

    void ZHM3Actor::EnableDrag(bool)
    {
        if (m_eActorSpecies != eHuman || m_ExtraFlags.m_bForceDisableDragAction ||
            m_Flags.m_bIsBodyBag || m_Flags.m_bDrageActionActive)
        {
            return;
        }

        m_Flags.m_bDrageActionActive = true;
        const char* text = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Actions", "Drag");
        AddCUIAction(this, text, text, 9, 0, 0, 0, 150);
        m_ExtraFlags.m_bDragActionShown = false;
    }

    void ZHM3Actor::DisableDrag(bool bForce)
    {
        if (m_Flags.m_bDrageActionActive)
        {
            m_Flags.m_bDrageActionActive = false;
            const char* text = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Actions", "Drag");
            RemoveCUIAction(this, text);
        }

        if (!bForce)
        {
            auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (gameData && gameData->m_Hitman3 && gameData->m_Hitman3->GetDraggedActorRef() == GetRef())
            {
                gameData->m_Hitman3->DisableT1();
                DisableDrag(true);
            }
        }
    }
    bool ZHM3Actor::IsBeingPushed() const { return CurrentLnkActionId() == 0x2000000A; }
    void ZHM3Actor::AttachToElevator(Glacier::ZREF rElevator)
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        GetRootTM(matrix, position);
        auto* elevator = Glacier::ZGEOM::RefCast<Glacier::ZGROUP>(rElevator);
        Glacier::ZGROUP* parent = BaseGeom()->ParentGroup();
        ZASSERT(elevator != nullptr && parent != nullptr && parent->BaseGeom()->ParentGroup() != nullptr);
        m_rOldParent = parent->BaseGeom()->ParentGroup()->GetRef();
        parent->MakeDynamic(false);
        elevator->AttachGeom(parent, true);
        SetRootTMParent(matrix.data, position.Get());
        m_bShootIntoDynamic = true;
    }

    void ZHM3Actor::DetachFromElevator()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        GetRootTM(matrix, position);
        Glacier::ZGROUP* parent = BaseGeom()->ParentGroup();
        parent->BaseGeom()->ParentGroup()->DetachGeom(parent->BaseGeom(), false);
        auto* oldParent = Glacier::ZGEOM::RefCast<Glacier::ZGROUP>(m_rOldParent);
        ZASSERT(oldParent != nullptr);
        oldParent->AttachGeom(parent, true);
        parent->MakeDynamic(true);
        parent->SetAutoRoomAssign(true);
        m_rOldParent = 0;
        SetActorRootTM(matrix.data, position.Get());
        m_bShootIntoDynamic = false;
    }
    uint32_t ZHM3Actor::GetNormalIcon()
    {
        static const uint32_t icons[] = {12, 11, 23, 13, 15, 20, 28};
        const uint32_t type = static_cast<uint32_t>(m_eCharacterType);
        return type < sizeof(icons) / sizeof(icons[0]) ? icons[type] : 0;
    }

    uint32_t ZHM3Actor::GetDeadIcon()
    {
        static const uint32_t icons[] = {17, 16, 17, 18, 19, 21, 29};
        const uint32_t type = static_cast<uint32_t>(m_eCharacterType);
        return type < sizeof(icons) / sizeof(icons[0]) ? icons[type] : 0;
    }

    void ZHM3Actor::InitMapIcon(bool bForceShow)
    {
        ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData == nullptr || pGameData->m_IngameMap == nullptr)
            return;

        SIconInstance icon{};
        icon.rGeomObj = GetRef();
        icon.bVisible = true;
        icon.iIconIndex = GetNormalIcon();
        pGameData->m_IngameMap->AddIcon(&icon, bForceShow);
    }

    bool ZHM3Actor::ShouldActorBleed() const
    {
        if (GetActorState() != ACTORSTATE_DEAD || m_pLastDamageFromWeapon == nullptr ||
            (ZHM3ItemWeapon::m_Mask & m_pLastDamageFromWeapon->GetObjectId()) != ZHM3ItemWeapon::m_Id)
        {
            return false;
        }

        switch (m_pLastDamageFromWeapon->GetHM3ItemType())
        {
        case EHM3ItemType::eHM3Rifle_Airrifle_Tranquilizer_01:
        case EHM3ItemType::eHM3CC_FiberWire_01:
        case EHM3ItemType::eHM3CC_StunGun_01:
        case EHM3ItemType::eHM3CC_Syringe_HeartAttack_01:
        case EHM3ItemType::eHM3CC_Syringe_Poison_01:
        case EHM3ItemType::eHM3CCSyringeHeartAttack:
        case EHM3ItemType::eHM3CC_Syringe_Antidote_01:
            const_cast<ZHM3Actor*>(this)->m_Flags.m_bLeaveBloodTrail = false;
            return false;
        default:
            return true;
        }
    }

    void ZHM3Actor::SetBodyBag()
    {
        m_Flags.m_bIsBodyBag = true;
        m_lOriginalPrim = BaseGeom()->m_lPrim;
        m_lOriginalVariantId = m_lVariantId;
        m_lVariantId = 0;
        Glacier::ZBaseGeom* accessories[12]{};
        uint32_t accessoryCount = 0;
        if (BaseGeom()->ChkEvents() && reinterpret_cast<intptr_t>(m_pExData) != -2)
        {
            auto& events = m_pExData->_Events;
            Glacier::ZGeomEventListBuffers::ValueRun run{};
            events.InitValueRun(run);
            while (!run.m_bFin)
            {
                auto* event = Glacier::ZEventBase::RefToPtr(events.GetValueFromValueRun(run));
                if (event && event->EventName() && Glacier::strcasecmp(event->EventName(), "AttachGeomToBone") == 0)
                {
                    auto* attachment = static_cast<Glacier::ZAttachGeomToBone*>(event);
                    auto* accessory = Glacier::ZGEOM::RefCast<ZHM3AccessoryGeom>(attachment->m_rGeom);
                    if (accessory)
                    {
                        accessories[accessoryCount++] = accessory->BaseGeom();
                        accessory->Hide(true);
                    }
                }
                events.NextValueRun(run);
            }
        }
        Glacier::ZBaseGeom* attached[12]{};
        const uint32_t count = GetBoneModifier()->GetAttachedBaseGeomsNoGroupTraverse(attached, this);
        for (uint32_t i = 0; i < count; ++i)
        {
            bool accessory = false;
            for (uint32_t j = 0; j < accessoryCount; ++j)
                accessory = accessory || accessories[j] == attached[i];
            if (accessory)
                continue;
            const uint32_t bone = GetBoneModifier()->GetAttachedBaseGeomBoneId(attached[i]);
            GetBoneModifier()->DetachBaseGeomFromBone(attached[i], bone);
            attached[i]->Hide(true);
        }
    }

    void ZHM3Actor::SetOverrideVision(float relaxedRange, float relaxedFov, float alertRange, float alertFov)
    {
        m_fRelaxedVisionRange = relaxedRange;
        m_fRelaxedFOV = relaxedFov;
        m_fAlertVisionRange = alertRange;
        m_fAlertFOV = alertFov;
    }

    bool ZHM3Actor::IsInOrUsingElevator() const { return IsInElevator() || m_sActorElevatorInfo.eAEState != AE_NONE; }

    void ZHM3Actor::AddMouthEmitter(Glacier::ZREF rEmitter)
    {
        ZASSERT(rEmitter != 0);
        if (m_pMouthEmitters == nullptr)
            m_pMouthEmitters = Glacier::REFTAB::MakeReftab(1, 0);
        ZASSERT(m_pMouthEmitters != nullptr);
        m_pMouthEmitters->Add(rEmitter);

        Glacier::ZParticleEmitter* pEmitter = Glacier::ZGEOM::RefCast<Glacier::ZParticleEmitter>(rEmitter);
        ZASSERT(pEmitter != nullptr);
        if (pEmitter != nullptr && pEmitter->GetActive())
            pEmitter->SendCommand(static_cast<Glacier::ZMSGID>(Glacier::ZParticleEmitter::s_msgDeactivate), nullptr, nullptr);
    }

    void ZHM3Actor::RemoveMouthEmitter(Glacier::ZREF rEmitter)
    {
        ZASSERT(rEmitter != 0);
        if (m_pMouthEmitters == nullptr || m_pMouthEmitters->Count() == 0)
            return;

        m_pMouthEmitters->Remove(rEmitter);
        Glacier::ZParticleEmitter* pEmitter = Glacier::ZGEOM::RefCast<Glacier::ZParticleEmitter>(rEmitter);
        ZASSERT(pEmitter != nullptr);
        if (pEmitter != nullptr && pEmitter->GetActive())
            pEmitter->SendCommand(static_cast<Glacier::ZMSGID>(Glacier::ZParticleEmitter::s_msgDeactivate), nullptr, nullptr);
    }

    void ZHM3Actor::RemoveAllMouthEmitters()
    {
        if (m_pMouthEmitters == nullptr || m_pMouthEmitters->Count() == 0)
            return;

        for (int i = 0; i < m_pMouthEmitters->Count(); ++i)
        {
            Glacier::ZParticleEmitter* pEmitter = Glacier::ZGEOM::RefCast<Glacier::ZParticleEmitter>(m_pMouthEmitters->GetRefNr(i));
            ZASSERT(pEmitter != nullptr);
            if (pEmitter != nullptr && pEmitter->GetActive())
                pEmitter->SendCommand(static_cast<Glacier::ZMSGID>(Glacier::ZParticleEmitter::s_msgDeactivate), nullptr, nullptr);
        }
        m_pMouthEmitters->Clear();
    }
    void ZHM3Actor::UpdateMouthEmitters()
    {
        if (m_pMouthEmitters == nullptr || m_pMouthEmitters->Count() == 0)
            return;
        if (GetActorState() == ACTORSTATE_DEAD)
        {
            RemoveAllMouthEmitters();
            return;
        }
        if (Glacier::g_pSysInterface->m_lFrameCount <= 10)
            return;

        for (int i = 0; i < m_pMouthEmitters->Count(); ++i)
        {
            Glacier::ZParticleEmitter* pEmitter = Glacier::ZGEOM::RefCast<Glacier::ZParticleEmitter>(m_pMouthEmitters->GetRefNr(i));
            ZASSERT(pEmitter != nullptr);
            if (pEmitter != nullptr && pEmitter->GetActive())
            {
                Glacier::ZMat3x3 mouthMat;
                Glacier::mreset(mouthMat);
                Glacier::ZVector3 mouthPos{};
                GetBoneMatPos(&mouthMat, &mouthPos, 7);
                Glacier::ZVector3 offset{13.0f, 0.0f, 1.0f};
                Glacier::vmmul(offset, offset, mouthMat);
                Glacier::vadd(mouthPos, offset);
                BaseGeom()->GetRootMatPos(mouthMat, mouthPos);
                Glacier::ZMat3x3 rotation;
                Glacier::mrotaxis(rotation.data, 90.0f, mouthMat.data[3], mouthMat.data[4], mouthMat.data[5]);
                Glacier::mmmul(mouthMat.data, rotation.data);
                pEmitter->SetRootTM(mouthMat, mouthPos);
            }
        }
    }

    void ZHM3Actor::PreparePath()
    {
        if (m_UseDoorInfo.m_CurrentDoorGeom && m_UseDoorInfo.m_LastDoorPing > 0)
        {
            SendCommand(m_UseDoorInfo.m_CurrentDoorGeom,
                Glacier::g_pEngineData->RegisterZMsg("UnregisterNearbyUser", 0, __FILE__, __LINE__), this);
        }
        m_UseDoorInfo.m_CurrentDoorGeom = nullptr;
        m_UseDoorInfo.m_LastDoorPing = 0;
        m_UseDoorInfo.m_LastDirectPathQuery = 0;
        m_UseDoorInfo.m_HasPausedSecs = 0.0f;
        m_UseDoorInfo.m_DoorNormal.Reset();
        m_UseDoorInfo.m_LoadSaveMask &= ~3u;
        m_DoorDirectionFlags &= ~1u;
        m_DoorMovementFlags &= ~1u;
        m_DoorOpenStateFlags = (m_DoorOpenStateFlags & ~3u) | 2u;
        if (m_pkBoid && m_pkBoid->IsMovementPausing())
            m_pkBoid->UnpauseMovement();
    }

    void ZHM3Actor::SetUseElevatorInfo(const sUseElevatorInfo& info)
    {
        m_sActorElevatorInfo = info;
    }

    void ZHM3Actor::UnreserveElevatorCell(Glacier::ZREF elevator)
    {
        SendCommand(elevator,
            Glacier::g_pEngineData->RegisterZMsg("UNRESERVECELL", 0, __FILE__, __LINE__),
            reinterpret_cast<void*>(static_cast<intptr_t>(m_sActorElevatorInfo.nCellIdx)));
        m_sActorElevatorInfo.nCellIdx = -1;
    }

    void ZHM3Actor::UpdateEnteringElevator(float deltaTime)
    {
        const Glacier::ZREF elevator = m_sActorElevatorInfo.rElevator;
        if (!elevator)
            return;
        Glacier::ZGEOM::RefToPtr(elevator);
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        GetRootTM(matrix, position);
        Glacier::ZVector3 target = m_sActorElevatorInfo.vLinkEndPos;
        target.y = position.y;
        Glacier::ZVector3 movement = target - position;
        if (Glacier::vlen(movement) >= 30.0f)
        {
            Glacier::vsetlen(movement, deltaTime * 170.0f);
            Glacier::ZVector3 next = position + movement;
            Glacier::ZVector3 direction(-matrix.data[0], -matrix.data[1], -matrix.data[2]);
            m_MoveSetBindings.m_MoveSpeed = m_MoveSetBindings.m_PreferredSpeed;
            m_pkBoid->TeleportPositionBoidOnly(target);
            LocoFromMotion(position.Get(), direction.Get(), next.Get(), direction.Get(), true, deltaTime);
            m_sActorElevatorInfo.bMoving = true;
        }
        else
        {
            m_pkBoid->TeleportPosition(target);
            m_sActorElevatorInfo.eAEState = AE_INSIDE_ELEVATOR;
            m_sActorElevatorInfo.tEndPosReqTime.secs = 0;
            UnreserveElevatorCell(elevator);
            m_sActorElevatorInfo.bMoving = false;
        }
    }

    void ZHM3Actor::UpdateWaitingForElevator(float deltaTime)
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        GetRootTM(matrix, position);
        Glacier::ZVector3 direction(-matrix.data[0], -matrix.data[1], -matrix.data[2]);
        m_MoveSetBindings.m_MoveSpeed = m_MoveSetBindings.m_PreferredSpeed;
        m_pkBoid->TeleportPositionBoidOnly(position);
        LocoFromMotion(position.Get(), direction.Get(), position.Get(), direction.Get(), true, deltaTime);
    }

    void ZHM3Actor::UpdateExitingElevator(float deltaTime)
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        GetRootTM(matrix, position);
        auto& info = m_sActorElevatorInfo;
        auto* pathfinder = Glacier::g_pEngineData->m_pPathfinder4Data;
        if (!pathfinder->PositionInside(info.vLinkEndPos))
        {
            Glacier::ZVector3 candidate = info.vLinkEndPos;
            candidate.y = position.y;
            for (int extension = 0; extension < 15; ++extension)
            {
                Glacier::ZVector3 direction = candidate - position;
                const float distance = Glacier::vlen(direction);
                Glacier::vnorm(direction);
                Glacier::vscalar(direction, distance + static_cast<float>(extension));
                candidate = position + direction;
                if (pathfinder->PositionInside(candidate))
                {
                    info.vLinkEndPos = candidate;
                    break;
                }
            }
        }
        Glacier::ZVector3 target = info.vLinkEndPos;
        target.y = position.y;
        Glacier::ZVector3 movement = target - position;
        if (Glacier::vlen(movement) >= 10.0f)
        {
            Glacier::vsetlen(movement, deltaTime * 170.0f);
            Glacier::ZVector3 next = position + movement;
            Glacier::vnorm(movement);
            Glacier::ZVector3 direction(-matrix.data[0], -matrix.data[1], -matrix.data[2]);
            m_MoveSetBindings.m_MoveSpeed = m_MoveSetBindings.m_PreferredSpeed;
            m_pkBoid->TeleportPositionBoidOnly(target);
            LocoFromMotion(position.Get(), direction.Get(), next.Get(), direction.Get(), true, deltaTime);
            info.bMoving = true;
        }
        else
        {
            m_pkBoid->TeleportPosition(info.vLinkEndPos);
            SetRootTMParent(matrix.data, position.Get());
            SetUseElevatorInfo(sUseElevatorInfo{});
            m_sActorElevatorInfo.bMoving = false;
        }
    }

    void ZHM3Actor::CalculateDoorDirection()
    {
        m_DoorDirectionFlags &= ~1u;
        if (!m_UseDoorInfo.m_CurrentDoorGeom && m_Path.m_Size > 0)
            return;
        ZASSERT(m_iQuePos < m_iProgramQueSize);
        const int end = m_ProgramQue[m_iQuePos].m_EndIndex;
        ZASSERT(end > 0);
        Glacier::ZVector3 previous, next;
        m_Path.GetPosition(end - 1, previous);
        m_Path.GetPosition(end, next);
        next.y = previous.y;
        if (Glacier::vdot(previous - next, m_UseDoorInfo.m_DoorNormal) < 0.0f)
            m_DoorDirectionFlags |= 1u;
    }

    bool ZHM3Actor::IsOpeningDoorBackwards() const
    {
        if (!m_UseDoorInfo.m_CurrentDoorGeom || m_UseDoorInfo.m_bDoorIsDouble)
            return false;
        ZASSERT(m_iQuePos < m_iProgramQueSize);
        const int end = m_ProgramQue[m_iQuePos].m_EndIndex;
        ZASSERT(end > 0);
        Glacier::ZVector3 previous, next;
        m_Path.GetPosition(end - 1, previous);
        m_Path.GetPosition(end, next);
        next.y = previous.y;
        return Glacier::vdot(next - previous, m_UseDoorInfo.m_DoorNormal) < 0.0f;
    }

    bool ZHM3Actor::IsCurrentDoorOpen()
    {
        const uint32_t cached = m_DoorOpenStateFlags & 3u;
        if (cached < 2u)
            return cached != 0;
        if (!m_UseDoorInfo.m_CurrentDoorGeom)
            return true;
        int state;
        SendCommand(m_UseDoorInfo.m_CurrentDoorGeom,
            Glacier::g_pEngineData->RegisterZMsg("DoorStatus", 0, __FILE__, __LINE__), &state);
        const bool open = state != 1 && state != 3;
        m_DoorOpenStateFlags = (m_DoorOpenStateFlags & ~3u) | static_cast<uint32_t>(open);
        return open;
    }

    void ZHM3Actor::UpdateCurrentDoorInfo()
    {
        if (!m_UseDoorInfo.m_CurrentDoorGeom)
            return;
        SDoorInfoRequest info{};
        SendCommand(m_UseDoorInfo.m_CurrentDoorGeom,
            Glacier::g_pEngineData->RegisterZMsg("RequestDoorInfo", 0, __FILE__, __LINE__), &info);
        m_UseDoorInfo.m_DoorNormal = info.vRootNormal;
        m_UseDoorInfo.m_bDoorIsDouble = m_UseDoorInfo.m_CurrentDoorGeom->FindEvent("SingleDoor") == nullptr;
        CalculateDoorDirection();
    }

    bool ZHM3Actor::ShouldWaitForDoorUser()
    {
        Glacier::ZGEOM* door = m_UseDoorInfo.m_CurrentDoorGeom;
        if (!door || m_UseDoorInfo.m_HasPausedSecs >= 10.0f)
            return false;
        if (m_pkBoid->IsMovementPausing() && m_UseDoorInfo.m_HasPausedSecs < 1.0f)
            return true;
        SDoorUserInfo front{};
        front.pUser = this;
        SendCommand(door, Glacier::g_pEngineData->RegisterZMsg("GetUserInFrontOfMe", 0, __FILE__, __LINE__), &front);
        if (!front.pUser || front.pUser == this)
            return false;
        Glacier::ZVector3 position, doorPosition;
        GetActorWorldPosition(position.Get());
        door->GetWorldPosition(doorPosition);
        const float distance = Glacier::vdist(position, doorPosition);
        front.pUser->IsDerivedFrom<ZHM3Actor>();
        if (distance < front.fDistance)
            return false;
        const float speed = m_MoveSetBindings.m_PreferredSpeed;
        const float sameSideDistance = std::min(speed * 0.4f, 300.0f);
        const float oppositeSideDistance = std::min(speed * 1.5f, 300.0f);
        const bool sameSide = (m_DoorDirectionFlags & 1u) == (front.lDirection & 1u);
        return distance - front.fDistance < (sameSide ? sameSideDistance : oppositeSideDistance);
    }

    bool ZHM3Actor::FindPathDoor(Glacier::ZGEOM*& door)
    {
        if ((door->IsDerivedFrom<Glacier::ZGROUP>() && door->FindEvent("MultiDoor")) ||
            (door->IsDerivedFrom<Glacier::ZGEOM>() && door->FindEvent("SingleDoor")))
            return true;
        const int index = m_ProgramQue[static_cast<int16_t>(m_iQuePos) + 1].m_StartIndex;
        const Glacier::PF4::ZDataRef ref = m_Path.m_pathIdx[index];
        Glacier::ZVector3 position, normal;
        Glacier::PF4::EPathWayActions action;
        unsigned int data;
        static_cast<Glacier::PF4::ZInterface*>(GetPathFinder4())->MapNodeIdx(ref, position.Get(), normal.Get(), action, data);
        position.y += 75.0f;
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        const Glacier::ZVector3 size(50.0f, 50.0f, 50.0f);
        Glacier::ZBaseGeom* geoms[32];
        auto* collision = Glacier::ZCollisionBase::s_pCollisionBase;
        uint32_t count = collision->GetGeomsInBox(geoms, geoms + 32, Glacier::GT_Groups,
            matrix.data, position.Get(), size.Get(), 50, true, true, true);
        for (uint32_t i = 0; i < count; ++i)
        {
            if (geoms[i]->m_pExtraGeom->FindEvent("MultiDoor"))
            {
                door = geoms[i]->m_pExtraGeom;
                return true;
            }
        }
        count = collision->GetGeomsInBox(geoms, geoms + 32, Glacier::GT_StdObjs,
            matrix.data, position.Get(), size.Get(), 50, true, true, true);
        for (uint32_t i = 0; i < count; ++i)
        {
            if (geoms[i]->m_pExtraGeom->FindEvent("SingleDoor"))
            {
                door = geoms[i]->m_pExtraGeom;
                return true;
            }
        }
        return false;
    }

    bool ZHM3Actor::HasDoorBlockingAnimation()
    {
        if (auto* model = Model())
        {
            for (const auto& animation : model->m_ActiveAnims)
            {
                const int mode = animation.mode & 7;
                if ((mode == 3 || mode == 1 || mode == 2) && (animation.mode & 0x8000) == 0)
                    return true;
            }
        }
        return false;
    }

    int ZHM3Actor::StartDoorUpperBodyAnimation(Glacier::Animation::Header* animation, bool mirrored)
    {
        if (!animation || (animation->m_OldControl & 0x10) == 0)
            return 0;
        m_pScriptUBAnimToPlay = animation;
        const int id = static_cast<int>(Glacier::g_pEngineData->GetNextAnimId());
        m_bScriptUBAnimMirrored = mirrored;
        m_nCurrentScriptUBAnimID = id;
        m_fScriptUBAnimToPlayPrct = 0.0f;
        m_fScriptUBAnimPitch = 1.0f;
        return id;
    }

    void ZHM3Actor::ActivateBloodSpurt(const Glacier::Vector3& position, const Glacier::Vector3& direction, EBloodSpurtType type)
    {
        if (!Glacier::g_pSysInterface->m_bWantBlood || !m_ExtraFlags.m_bWantBloodOnHit)
            return;
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        OrientBloodSpurt(matrix, direction);
        Glacier::ZVector3 splatterDirection(&matrix.data[3]);
        Glacier::vneg(splatterDirection);
        ActivateBloodSplatter(position, splatterDirection, 3);
        auto* allocator = Glacier::geom_cast<Glacier::ZAllocMany>(GetBloodSpurtAllocator(type));
        if (!allocator)
            return;
        auto* group = Glacier::geom_cast<Glacier::ZGROUP>(allocator->Duplicate(BaseGeom()->ParentGroup(), "blabla", false));
        if (!group)
            return;
        for (Glacier::ZBaseGeom* child = group->FirstChild(); child; child = child->Next())
            if (auto* emitter = Glacier::geom_cast<Glacier::ZParticleEmitter>(child->GetGeom()))
                emitter->SetRootTM(matrix, position);
    }

    STATIC_CLASS_VAR_IMPL(ZHM3Actor, float, m_TimeOfLastAnyActorSpeech, 0x009B11D0, -975248.0f);
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, bool, bInitializedStaticAnimsZHM3Actor, 0x009B11DC, false);
    STATIC_CLASS_VAR_ARRAY_IMPL(ZHM3Actor, int32_t, m_MoodPoseIds, 23, 0x00802C64);
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pFirstPersonHoldTaurus, 0x00802CC4, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pFirstPersonRecoilTaurus, 0x00802CC6, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pPunchTwoHanded, 0x00802CC8, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pPunchOneHanded, 0x00802CCC, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pPunchUnarmed, 0x00802CC8, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pStunGunAttack, 0x00802D64, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pDieOnSpot, 0x00802D60, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pSyringeStandingFallback, 0x00802CE4, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pSyringeSitting, 0x00802CE8, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pSyringeLying, 0x00802CEC, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pBodyPlacement, 0x00802D68, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pBodyPlacementAlt, 0x00802D6C, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pSleepSitDown, 0x00802D70, {});
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, bool, m_bAnyActorSawHitman, 0x009B3C04, false);

    static_assert(!std::is_abstract<ZHM3Actor>::value);
    STATIC_CLASS_VAR_IMPL(ZHM3Actor, const char*, FactoryName, 0x00797078, "ZHM3Actor");
    STATIC_CLASS_VAR_IMPL(
        ZHM3Actor,
        Glacier::RTP::ZPropertyInfo,
        Info,
        0x0080D1BC,
        (Glacier::RTP::ZPropertyInfo{
            .First = ActorProperties::HitmanAs,
            .Super = &Glacier::ZActor::Info,
            .Name = nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZHM3Actor, 0x009B11E0, 0x009B11E4);
    REGISTER_GLACIER_GEOM_CLASS(ZHM3Actor, Glacier::ZActor, ZHM3Actor::m_TypeId, 0x009B1240);
}
