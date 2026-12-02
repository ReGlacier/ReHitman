#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZBloodTrails.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/ZActionController.h>
#include <Glacier/IK/ZLnkActionQueue.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>

namespace Hitman
{
    // PC 0x604D00 frame body lives in ZHitman3Frame.cpp.
    void UpdateHitmanFrame(ZHitman3& hitman);

    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatus, 0x3D8);
    RE_VERIFY_OFFSET(ZHitman3, m_pMovementGuideList, 0xB60);
    RE_VERIFY_OFFSET(ZHitman3, m_pDualWeaponsPickupItem, 0x113C);

    Glacier::RTP::cNode* GetHitmanPropertyHead();
    // PC 0x604CB0 constructs the concrete player through the geometry factory.
    DECLARE_GEOM_CLASS_IMPL(ZHitman3, ZPlayer, 0x9B0EE8, "ZHitman3", 0x790E8C,
        GetHitmanPropertyHead(), 0x811348, 0x9B0E80, 0x9B0E84);

    // PC 0x600D60: the time controller is released before the guide cache and auto-aim.
    ZHitman3::~ZHitman3()
    {
        ZUniMemory::Delete(m_pTimeMultEffectControl);
        ZUniMemory::Delete(m_pMovementGuideList);
        ZUniMemory::Delete(m_pAutoAim);
    }

    // PC 0x5EB5A0.
    void ZHitman3::ClassInit2()
    {
        Glacier::ZPlayer::ClassInit2();
        m_rThis = GetRef();
        Glacier::ZActionController::GetCurrentController(true)->AddEvaluator(GetRef());
        if (m_pCameraControl)
            m_pCameraControl->SetFollowGeom(GetRef());

        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        m_pZoneControl = engine->m_pRoot->FindGeom("ZoneControl", nullptr);
        m_bPostInit = true;

        const auto difficulty = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->GetDifficultySettings();
        m_fHitpointsMax = static_cast<float>(difficulty.ihitmanhitpoints);
        m_iHitmanHitpoints = difficulty.ihitmanhitpoints;
        m_fHitpoints = static_cast<float>(difficulty.ihitmanhitpoints);
        m_fFallingDamageMultiplier = difficulty.ffallingdamagemultiplier;
        m_bAllowHeadShotsAgainstHitman = difficulty.bheadshotsagainsthitman;
        m_fLockPickTimeMultiplier = difficulty.flockpicktimemultiplier;
        m_fAdrenalineHitpoints = 0.0f;
        m_fAdrenalineTimer = 0.0f;

        InitInventory();
        m_pMovementGuideList->Init2();
        m_BoneGrabIndex = HeadBoneIndex();
        m_GrabData.radius = 50.0f;

        m_pBloodTrails = static_cast<ZBloodTrails*>(Glacier::ZGEOM::RefToPtr(engine->GetSceneVar("rBloodTrails")));
        // Only cache the opaque reference; no ZFootPrints layout is needed here.
        m_pFootPrints = reinterpret_cast<ZFootPrints*>(Glacier::ZGEOM::RefToPtr(engine->GetSceneVar("rFootPrints")));
        m_pSuitcaseUnpackSniper = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(engine->GetSceneVar("HitmanUnpackSniper")));
        m_pSuitcasePackSniper = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(engine->GetSceneVar("HitmanPackSniper")));
        m_pPackFlightCase = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(engine->GetSceneVar("PackFlightCase")));
        m_pUnPackFlightCase = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(engine->GetSceneVar("UnPackFlightCase")));
        m_pHitmanDeathSequenceIngame = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(engine->GetSceneVar("HeroDieSequenceIngame")));
        m_pPostFilterAnimDeathSequence = static_cast<Glacier::ZPostFilterAnimEvent*>(FindEvent("PostFilterAnim"));
        if (m_pPostFilterAnimDeathSequence)
            m_fDeathSequencePostFilterNrFrames = m_pPostFilterAnimDeathSequence->FindLength();
        m_fMapClosedTime = 0.0f;
    }

    void ZHitman3::ClassFrameUpdate()
    {
        UpdateHitmanFrame(*this);
    }

        uint32_t ZHitman3::GetObjectId() const
    {
        return m_Id;
    }

    void ZHitman3::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }

    Glacier::ZGEOMCLASSINFO* ZHitman3::GetOldClassInfo() const
    {
        return m_OldClassInfo;
    }

    // PC 0x5EC2A0. The queue's extra virtual is required by the predicates below.
    void ZHitman3::CreateActionDispatcher()
    {
        m_pActionDispatcher = ZUniMemory::New<Glacier::ZLnkActionQueue>(this);
    }

    void ZHitman3::SetHumanShieldTarget(ZHM3Actor* target)
        {
            if (!target && m_pHumanShieldTarget)
                m_pHumanShieldTarget->m_LoadSaveMask &= ~0x400u;
            m_pHumanShieldTarget = target;
            if (target) target->m_LoadSaveMask |= 0x400u;
        }

        bool ZHitman3::OnFirstPersonModeForceThirdPersonModeEnter()
        {
            m_bCameraToggleAllowed = false;
            if (!IsFirstPersonCamera()) return false;
            ++m_iOnFirstPersonModeForceThirdPersonModeCount;
            ZASSERT(m_iOnFirstPersonModeForceThirdPersonModeCount == 1);
            m_pCameraControl->PushCameraMode(eCameraMode_Console);
            return true;
        }

        void ZHitman3::OnFirstPersonModeForceThirdPersonModeLeave()
        {
            m_bCameraToggleAllowed = true;
            if (m_iOnFirstPersonModeForceThirdPersonModeCount)
            {
                ZASSERT(m_iOnFirstPersonModeForceThirdPersonModeCount == 1);
                --m_iOnFirstPersonModeForceThirdPersonModeCount;
                m_pCameraControl->PopCameraMode(eCameraMode_None);
            }
        }

        // PC 0x5ECE50. Fake scope mode is deliberately not part of this test.
    bool ZHitman3::CanUseMovementGuides() const
    {
        return !m_pHumanShieldTarget
            && (m_CurrentStatus & 0x800u) == 0
            && (!m_pCameraControl
                || (m_pCameraControl->m_eActiveMode != eCameraMode_Scope
                    && m_pCameraControl->m_eActiveMode != eCameraMode_Binocular))
            && (m_CurrentStatusExtended & 0x400u) == 0;
    }

    bool ZHitman3::HasBlockedMovementAction() const
    {
        return CurrentLnkActionId() == 13 || CurrentLnkActionId() == 12 || m_bReloadIng;
    }

    // PC 0x5EC300. Hitman's CreateActionDispatcher installs this concrete queue.
    bool ZHitman3::CheckActionQueueForId(uint32_t actionId) const
    {
        ZASSERT(m_pActionDispatcher);
        return static_cast<Glacier::ZLnkActionQueue*>(m_pActionDispatcher)->CheckActionQueueForId(actionId);
    }

    bool ZHitman3::IsDoingItemActions() const
    {
        for (uint32_t id = 3; id <= 11; ++id)
            if (CheckActionQueueForId(id))
                return true;
        for (uint32_t id = 0x1000001Eu; id <= 0x10000021u; ++id)
            if (CheckActionQueueForId(id))
                return true;
        return CheckActionQueueForId(0x1000000Fu);
    }

    bool ZHitman3::IsDoingLinkActions()
        {
            switch (GetActiveMovementType())
            {
            case 10: case 11: case 12: case 13: case 14: case 15:
            case 17: case 18: case 19: case 20: case 23:
                return true;
            default:
                return m_bMountingWallFromBelow || CurrentLnkActionId() != 0;
            }
        }

        bool ZHitman3::IsDualWeaponInBothHands()
    {
        return m_pDualWeaponsPickupItem && GetRHandWeapon() && GetLHandWeapon()
            && GetItemType(GetRHandWeapon()) == EHM3ItemType::eHM3CustomHardballer
            && GetItemType(GetLHandWeapon()) == EHM3ItemType::eHM3CustomHardballer;
    }

    bool ZHitman3::IsCarryingSuitcase(bool suitcase) const
    {
        auto* item = GetLHandItem();
        return item && IsItemSuitcase(item, suitcase);
    }

    bool ZHitman3::DisableDualWeaponAttachAnimation()
    {
        const bool dual = IsDualWeaponInBothHands();
        if (dual)
            m_DontAnimateAttachers = 1;
        return dual;
    }

    ZHM3MovementHugWall* ZHitman3::GetMovementHugWall()
    {
        return static_cast<ZHM3MovementHugWall*>(GetMovement(Glacier::HM3MC_WALLHUG));
    }

    bool ZHitman3::RestoreDualWeaponAttachAnimation()
    {
        const bool dual = IsDualWeaponInBothHands();
        if (dual)
            m_DontAnimateAttachers = 0;
        return dual;
    }
}
