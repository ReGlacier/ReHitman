#include <BloodMoney/Game/ZHitman3.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraScope.h>
#include <BloodMoney/Engine/ZHM3OverlayCameraClass.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>

#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/ZClothTracker.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/System/ZSysInterface.h>

#include <algorithm>
#include <cstring>

namespace Hitman
{
    STATIC_GLOBAL_CLASS_INSTANCE(int32_t, g_iActionTimeEffectsEnabled);
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(int32_t, g_iProjectilesFired, 0x009B3B54, 0);

    // PC 0x62E5D0; camera thunks 0x5DEE80 / 0x5DEE90 and shot statistics helper 0x6AE550.
    void ZHM3WeaponsControl::OnWeaponFired(Glacier::ZItemWeapon* weapon)
    {
        auto* camera = m_pHitman->m_pCameraControl;
        if (camera->m_eActiveMode == eCameraMode_Scope)
        {
            auto* scope = camera->m_pCameraScope;
            scope->m_fSwayScale += 2.0f * scope->m_fSwayAmp;
            // PC 0x5ED070 tests the status word at 0xB64, not IsCrouching's different masks.
            const uint32_t status = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_CurrentStatusExtended;
            const bool reduced = (status & 0x800u) != 0 || (status & 0x180000u) != 0;
            const float minimum = reduced ? 0.75f : 1.0f;
            const float maximum = reduced ? 7.5f : 10.0f;
            if (scope->m_fSwayScale > maximum)
                scope->m_fSwayScale = maximum;
            if (scope->m_fSwayScale <= minimum)
                scope->m_fSwayScale = minimum;
            if (camera->m_pActiveSubCamera != nullptr &&
                !static_cast<ZHM3CameraScope*>(camera->m_pActiveSubCamera)->m_bUseSecondaryCamGeom)
                camera->m_pOverlayCamera->m_fOverlayEaseInDistance = 25.0f;
        }
        auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
        if (level != nullptr)
        {
            auto* baseTemplate = weapon->GetItemTemplate();
            ZASSERT(baseTemplate != nullptr);
            ZASSERT((baseTemplate->GetObjectId() & ZHM3ItemTemplateWeapon::m_Mask) == ZHM3ItemTemplateWeapon::m_Id);
            auto* itemTemplate = static_cast<ZHM3ItemTemplateWeapon*>(weapon->GetItemTemplate());
            const int key = static_cast<int>(itemTemplate->GetRef());
            if (auto* entry = level->m_WeaponsFired.Find(&key))
                ++entry->m_Value;
            else
                level->m_WeaponsFired.Put(&key, 1u, true);
            g_iProjectilesFired += itemTemplate->GetAmmoTemplate(0)->GetProjectilesPerShot();
        }
        m_pHitman->FireShotNotify();
        weapon->GetWeaponTemplate()->GetWeaponType();
    }

    void ZTimeMultEffectControl::Activate(float fWantedTimeMult, float fEaseInSecs, float fEaseOutSecs)
    {
        if (!Hitman::g_iActionTimeEffectsEnabled)
            return;
        m_fOriginalTimeMult = Glacier::g_pSysInterface->GetTimeMultiplier();
        m_fCurrentTimeMult = m_fOriginalTimeMult;
        m_fWantedTimeMult = fWantedTimeMult;
        m_ttEaseInStartTime = Glacier::g_pSysInterface->m_fRealTime;
        m_ttEaseInEndTime.secs = m_ttEaseInStartTime.secs + Glacier::TIMETYPE(fEaseInSecs).secs;
        m_ttEaseOutEndTime.secs = m_ttEaseInEndTime.secs + Glacier::TIMETYPE(fEaseOutSecs).secs;
        m_bActive = true;
    }

    void ZTimeMultEffectControl::Stop()
    {
        m_bActive = false;
        Glacier::g_pSysInterface->Set_TimeMultiplier(m_fOriginalTimeMult);
    }
    void ZHM3MovementControl::SetMovementControlType(Hitman::EMovementType eMovementType)
    {
        // PC 0x62C360.
        ZASSERT(eMovementType == eMovementType_Strafe || eMovementType == eMovementType_Normal);
        const bool bGameController = UseGameController();
        if (eMovementType == eMovementType_Strafe)
        {
            m_pCurrentControl = bGameController ? m_pControlConsoleStrafe : m_pControlMouseStrafe;
        }
        else
        {
            m_pCurrentControl = bGameController ? m_pControlConsole : m_pControlMouse;
        }
        ZASSERT(m_pCurrentControl != nullptr);
        m_pCurrentControl->Activate();
    }

    namespace
    {
        void InvalidateItemTree(Glacier::ZItem* pItem)
        {
            if (!pItem)
            {
                return;
            }

            Glacier::ZBaseGeom* pBaseGeom = pItem->BaseGeom();
            while (pBaseGeom)
            {
                if (pBaseGeom->IsDerivedFrom<Glacier::ZSTDOBJ>())
                {
                    Glacier::IDraw::Instance()->RemoveBaseGeom(pBaseGeom, true);
                }
                pItem->RecurGetNext(&pBaseGeom);
            }
        }
    }

    void ZHitman3::InvalidateAttachedItems()
    {
        // PC 0x5FDEA0.
        for (uint32_t i = 0; i < m_pBoneModify->m_AttachedGeoms.Count(); ++i)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(m_pBoneModify->m_AttachedGeoms.Get(i)->m_rBaseGeom);
            if (geom->IsDerivedFrom<Glacier::ZItem>())
                InvalidateItemTree(static_cast<Glacier::ZItem*>(geom));
        }
        for (int i = 0; i < m_iNumAccessoryGeoms; ++i)
        {
            auto* accessory = Glacier::ZGEOM::RefToPtr(m_aAccessoryGeoms[i].rGeom);
            Glacier::IDraw::Instance()->RemoveBaseGeom(accessory->BaseGeom(), true);
        }
    }

    void ZHitman3::OnFirstPersonModeEnter()
    {
        // PC 0x6007E0.
        SetMovementControlType(eMovementType_Strafe);
        Glacier::IDraw::Instance()->RemoveBaseGeom(BaseGeom(), false);
        InvalidateAttachedItems();
        m_bFirstPersonModeBones = true;
        if (m_pCameraControl)
        {
            ZASSERT(m_pCameraControl->m_pBaseGeom != nullptr);
            static_cast<Glacier::ZCAMERA*>(m_pCameraControl->m_pBaseGeom)->CameraCon |= 0x1000000u;
        }
    }

    void ZHitman3::OnFirstPersonModeLeave()
    {
        // PC 0x600830.
        SetMovementControlType(eMovementType_Normal);
        Glacier::IDraw::Instance()->RemoveBaseGeom(BaseGeom(), false);
        InvalidateAttachedItems();
        m_bFirstPersonModeBones = false;
        RemoveAimTarget(0.0f, Glacier::ZIKCALLBACK{});
        if (m_pCameraControl)
        {
            ZASSERT(m_pCameraControl->m_pBaseGeom != nullptr);
            static_cast<Glacier::ZCAMERA*>(m_pCameraControl->m_pBaseGeom)->CameraCon &= ~0x1000000u;
        }
    }

    void ZHitman3::OnKeyholeLeave()
    {
        // PC 0x5F10B0.
        EnableControls();
        if (ZOSD* pOSD = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
        {
            pOSD->m_bForceHideCrosshair = false;
        }
        m_ForceFlags.m_bForceCrouch = false;
    }

    void ZHitman3::OnHideClosetLeave()
    {
        // PC 0x5F1280.
        ZASSERT(m_pCloset != nullptr);

        Glacier::ZVector3 vSize;
        Glacier::ZVector3 vClosetPos;
        Glacier::ZMat3x3 mCloset;
        m_pCloset->GetSize(vSize);
        m_pCloset->GetRootPoint(vClosetPos);
        m_pCloset->GetRootTM(mCloset, vClosetPos);

        Glacier::ZVector3 vForward(mCloset.data[0], mCloset.data[1], mCloset.data[2]);
        Glacier::vnorm(vForward);
        vForward.x = -vForward.x;
        vForward.y = -vForward.y;
        vForward.z = -vForward.z;

        Glacier::ZMat3x3 mHitman;
        Glacier::ZVector3 vHitmanPos;
        GetRootTM(mHitman, vHitmanPos);
        vClosetPos.y = vHitmanPos.y;
        const float fExtent = std::min(vSize.x, std::min(vSize.y, vSize.z));
        vForward = vForward * (fExtent * 1.5f + m_vCenterSize.z);
        vClosetPos += vForward;
        vClosetPos.y += GetCenterHeight();

        Glacier::ZVector3 vFacing(mCloset.data[0], mCloset.data[1], mCloset.data[2]);
        Glacier::vnorm(vFacing);
        Glacier::createmat(mCloset, vFacing, nullptr);
        m_bMatPosForced = true;
        m_mForceMat = mCloset;
        m_vForcePos = vClosetPos;
        m_vForcePos.y -= GetCenterHeight();
        SetRootTMParent(mCloset.data, m_vForcePos.Get());

        const Glacier::ZMSGID msgActionShow = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "actionshow", 0, __FILE__, __LINE__);
        m_pCloset->SendCommand(msgActionShow, nullptr, nullptr);
        if (Glacier::ZItem* pRight = GetRHandItem())
        {
            pRight->Hide(false);
        }
        if (Glacier::ZItem* pLeft = GetLHandItem())
        {
            pLeft->Hide(false);
        }
        EnableControls();
        m_pCloset->Hide(false);
        m_bVisibleToCameraUpdate = true;
        m_CurrentStatusExtended &= ~0x40000u;
        if (ZOSD* pOSD = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD)
        {
            pOSD->m_bForceHideCrosshair = false;
        }
        m_fLastExitClosetTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625f;
        PlayFootStep(Glacier::ZLNKWHANDS::CENTER);
    }

    // PC 0x6186E0
    EHM3ItemType ZHM3Inventory::GetItemType(Glacier::ZGEOM* pItem)
    {
        if (pItem == nullptr)
            return EHM3ItemType::eHM3NoType;

        // Templates first, then the runtime items; the order mirrors the PC body.
        if ((ZHM3ItemTemplate::m_Mask & pItem->GetObjectId()) == ZHM3ItemTemplate::m_Id)
            return static_cast<ZHM3ItemTemplate*>(pItem)->GetHM3ItemType();

        if ((ZHM3ItemTemplateContainer::m_Mask & pItem->GetObjectId()) == ZHM3ItemTemplateContainer::m_Id)
            return static_cast<ZHM3ItemTemplateContainer*>(pItem)->GetHM3ItemType();

        if ((ZHM3ItemTemplateWeapon::m_Mask & pItem->GetObjectId()) == ZHM3ItemTemplateWeapon::m_Id)
            return static_cast<ZHM3ItemTemplateWeapon*>(pItem)->GetHM3ItemType();

        if ((ZHM3Item::m_Mask & pItem->GetObjectId()) == ZHM3Item::m_Id)
            return static_cast<ZHM3Item*>(pItem)->GetHM3ItemType();

        if ((ZHM3ItemWeapon::m_Mask & pItem->GetObjectId()) == ZHM3ItemWeapon::m_Id)
            return static_cast<ZHM3ItemWeapon*>(pItem)->GetHM3ItemType();

        if ((ZHM3ItemContainer::m_Mask & pItem->GetObjectId()) == ZHM3ItemContainer::m_Id)
            return static_cast<ZHM3ItemContainer*>(pItem)->GetHM3ItemType();

        if ((ZHM3ItemAmmo::m_Mask & pItem->GetObjectId()) == ZHM3ItemAmmo::m_Id)
            return static_cast<ZHM3ItemAmmo*>(pItem)->GetHM3ItemType();

        return EHM3ItemType::eHM3NoType;
    }

    // PC 0x5EC4C0: the instruction bytes compare the inventory classification directly with 2.
    bool ZHitman3::IsDualWeapon(Glacier::ZGEOM* pItem)
    {
        return GetItemType(pItem) == EHM3ItemType::eHM3CustomHardballer;
    }

    // PC 0x5EC270
    bool ZHitman3::CanDropItem(Glacier::ZItem* pItem) const
    {
        // GetItemType is non-const on the PC build; the original const-strips `this` to reach it.
        const EHM3ItemType eType = const_cast<ZHitman3*>(this)->GetItemType(pItem);

        return eType != EHM3ItemType::eHM3CC_FiberWire_01
            && eType != EHM3ItemType::eHM3Binoculars
            && eType != EHM3ItemType::eHM3RemoteControl
            && eType != EHM3ItemType::eHM3NoType;
    }

    // PC 0x5ED450
    bool ZHitman3::IsItemSuitcase(Glacier::ZItem* pItem, bool bSuitcase) const
    {
        // GetItemType is non-const on the PC build; the original const-strips `this` to reach it.
        switch (const_cast<ZHitman3*>(this)->GetItemType(pItem))
        {
        // Only a suitcase while bSuitcase is false.
        case EHM3ItemType::eHM3Suitcase:
        case EHM3ItemType::eHM3M07SuitcaseNegotiator:
        case EHM3ItemType::eHM3ContainerBriefcase:
        case EHM3ItemType::eHM3ContainerBriefcaseAfrikaner:
        case EHM3ItemType::eHM3ContainerBriefcaseDiamonds:
        case EHM3ItemType::eHM3ContainerBriefcaseSheik:
        case EHM3ItemType::eHM3EquipSuitcaseFoilPadded:
        case EHM3ItemType::eHM3ContainerSuitcaseWoman:
            return !bSuitcase;

        // Always a suitcase.
        case EHM3ItemType::eHM3M11FlightcaseRifle:
        case EHM3ItemType::eHM3ContainerRifle:
        case EHM3ItemType::eHM3ContainerSuitcaseSniper01:
            return true;

        default:
            return false;
        }
    }

    // PC 0x6321E0
    Glacier::ZVector3 ZHitman3::GetMovementVector() const
    {
        // PC 0x6321E0 returns the stored movement/aim offset vector at +0x132C.
        return m_ActorAimOffset;
    }

    // PC 0x5EECF0.
    bool ZHitman3::IsHideableWeapon(Glacier::ZItem* item)
    {
        if (static_cast<uint32_t>(item->GetItemTemplate()->GetItemSize()) < 2)
            return true;
        switch (ZHM3ItemTool::GetHM3Type(item))
        {
        case EHM3ItemType::eHM3RemoteBomb:
        case EHM3ItemType::eHM3CC_FiberWire_01:
        case EHM3ItemType::eHM3CC_Knife_Bowie_01:
        case EHM3ItemType::eHM3CC_Knife_Butterfly_01:
        case EHM3ItemType::eHM3CC_Knife_Kitchen_01:
        case EHM3ItemType::eHM3CC_Knife_Throwing_01:
        case EHM3ItemType::eHM3CC_NailFile_01:
        case EHM3ItemType::eHM3CC_Pens_01:
        case EHM3ItemType::eHM3CC_StunGun_01:
        case EHM3ItemType::eHM3CC_Syringe_Anastetic_01:
        case EHM3ItemType::eHM3CC_Syringe_HeartAttack_01:
        case EHM3ItemType::eHM3CC_Syringe_Laxative_01:
        case EHM3ItemType::eHM3CC_Syringe_Poison_01:
        case EHM3ItemType::eHM3CCKnifeStiletto01:
        case EHM3ItemType::eHM3CCSyringeHeartAttack:
        case EHM3ItemType::eHM3CCKnifeMeatCleaver01:
        case EHM3ItemType::eHM3CC_Syringe_Antidote_01:
            return true;
        default:
            return false;
        }
    }

    // PC 0x5F34C0.
    void ZHitman3::DeathSequenceActorHeadShot()
    {
        if (m_bDeathSequenceActive)
            ++m_iDeathSequenceNrKills;
    }

    // PC 0x5F1810
    bool ZHitman3::IsInScopeMode() const
    {
        if (m_pCameraControl == nullptr)
            return false;

        if (m_bFakeScopeMode)
            return true;

        // Camera modes 3 and 9 are the scope / binocular views.
        const int lCameraMode = static_cast<int>(m_pCameraControl->m_eActiveMode);
        return lCameraMode == 3 || lCameraMode == 9;
    }

    // PC 0x5ECFF0.
    bool ZHitman3::IsCrouching(bool bIncludeForced) const
    {
        return (m_CurrentStatusExtended & 0x20u) != 0
            || (bIncludeForced && (m_CurrentStatusExtended & 0x80000u) != 0);
    }

    // PC 0x5ED6A0: left or right hand weapon present.
    bool ZHitman3::HasWeaponInEitherHand() const
    {
        return GetLHandWeapon() != nullptr || GetRHandWeapon() != nullptr;
    }

    // PC 0x5EDBF0.
    bool ZHitman3::IsCameraBoomRestricted() const
    {
        return CurrentLnkActionId() == 0x10000004u;
    }

    bool ZHitman3::HasCameraPoseOverride() const
    {
        return m_pHumanShieldTarget != nullptr;
    }

    Glacier::ZVector2 ZHitman3::GetCameraTurnInput() const
    {
        return static_cast<const ZHM3MovementControl*>(this)->m_vTurn;
    }

    bool ZHitman3::KeepScopeZoomLevel() const
    {
        return m_bFakeScopeMode;
    }

    // PC 0x5EEC00.
    void ZHitman3::ChangeCurrentWeaponToBloody()
    {
        auto* pOldWeapon = static_cast<Glacier::ZItemWeapon*>(GetRHandItem());
        if (pOldWeapon == nullptr)
            return;
        Glacier::ZItem* pBloodyWeapon = static_cast<ZHM3ItemWeapon*>(pOldWeapon)->GetBloodyVersionOfWeapon();
        if (pBloodyWeapon == nullptr)
            return;

        DetachItemFromRightHand(GetRHandItem());
        pOldWeapon->SetState(Glacier::IS_HIDE, nullptr);
        SendCommand(
            Glacier::g_pEngineData->RegisterZMsg("MSG_REMOVEITEMFROMINVENTORY", 0, __FILE__, __LINE__),
            reinterpret_cast<void*>(static_cast<uintptr_t>(pOldWeapon->GetRef())), nullptr);

        pBloodyWeapon->SetItemOwner(GetRef(), BaseGeom()->ParentGroup(), true, true);
        AttachItemToRightHand(pBloodyWeapon);
        pBloodyWeapon->SetState(Glacier::IS_SHOW, nullptr);
        pBloodyWeapon->SetState(Glacier::eIS_NORMAL, nullptr);
    }

    // PC 0x5EC430; the lookup is keyed by the current suit, not the player's ref.
    void ZHitman3::OnActorBlowingHitmansCover(Glacier::ZREF rInspector)
    {
        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* pTracker = pGameData->m_pClothTracker;
        if (pTracker == nullptr)
        {
            if (pGameData->m_LevelControl == nullptr || pGameData->m_LevelControl->m_pBaseGeom == nullptr)
                return;
            pTracker = static_cast<ZClothTracker*>(
                pGameData->m_LevelControl->m_pBaseGeom->AddEvent("ZGEOM_ClothTracker"));
            if (pTracker == nullptr)
                return;
            pGameData->m_pClothTracker = pTracker;
        }
        auto* pSuit = pGameData->m_Hitman3->m_pCurrentSuit;
        const Glacier::ZREF rSuit = pSuit != nullptr ? pSuit->GetRef() : 0;
        if (rSuit == 0 || pSuit->m_eDressQuality == eQualityHitman)
            return;
        const int index = pTracker->GetInspectorIndex(rSuit, rInspector);
        if (index != -1)
            pTracker->m_Inspectors[index].fQuality = 0.000001f;
    }

    // PC 0x5EC390.
    bool ZHitman3::OnStartInspection(uint32_t rInspector)
    {
        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        ZClothTracker* pTracker = pGameData->m_pClothTracker;
        if (pTracker == nullptr)
        {
            if (pGameData->m_LevelControl == nullptr || pGameData->m_LevelControl->m_pBaseGeom == nullptr)
                return false;
            pTracker = static_cast<ZClothTracker*>(
                pGameData->m_LevelControl->m_pBaseGeom->AddEvent("ZGEOM_ClothTracker"));
            if (pTracker == nullptr)
                return false;
            pGameData->m_pClothTracker = pTracker;
        }

        // PC 0x5EC390 uses the published player's current suit, not this player's ref.
        const Glacier::ZREF rHitmanAs = pGameData->m_Hitman3->m_pCurrentSuit->GetRef();
        if (rHitmanAs == 0)
            return false;

        int inspectorIndex = pTracker->GetInspectorIndex(rHitmanAs, rInspector);
        if (inspectorIndex == -1)
        {
            if (!pTracker->AddInspector(rInspector, rHitmanAs))
                return false;
            inspectorIndex = static_cast<int>(pTracker->m_Inspectors.Count()) - 1;
        }
        pTracker->m_Inspectors[inspectorIndex].bInvestigating = true;
        pTracker->m_iCurrInspectCloth = static_cast<int>(pTracker->GetClothInfoIndex(rHitmanAs));
        return true;
    }
}
