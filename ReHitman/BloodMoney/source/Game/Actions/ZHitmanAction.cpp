#include <BloodMoney/Game/Actions/ZHitmanAction.h>
#include <BloodMoney/Game/Actions/ZHM3ActionControlActions.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <Glacier/IK/ZIKHAND.h>
#include <Glacier/Items/ZItemWatch.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <BloodMoney/Game/Actions/ZHitmanActionDestroyDualWeapons.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        const auto ActionCallback = static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(
            &Glacier::ZIKLNKOBJ::CallBackLnkActionBone);
    }

    ZHitmanAction::ZHitmanAction(uint32_t actionId)
        : Glacier::ZLnkAction(actionId),
          m_pHitman(static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3)
    {
    }

    const char* ZHitmanAction::Name() const { return "UNKNOWN(ZHitmanAction)"; }

    // PC 0x60E190 / 0x60E160 / 0x60E130.
    void ZHitmanAction::AddCallBack(float frame, int type)
    {
        m_pBoneAnim->AddCallBack(frame, ActionCallback, 0, type, 0);
    }

    void ZHitmanAction::AddCallBack(int value, int type)
    {
        m_pBoneAnim->AddMetaKeyCallBack(static_cast<uint32_t>(value), ActionCallback, 0, type, 0);
    }

    void ZHitmanAction::AddCallBack(const char* value, int type)
    {
        m_pBoneAnim->AddMetaKeyCallBack(value, ActionCallback, 0, type);
    }

    // PC 0x6063C0.
    void ZHitmanAction::PlayAnim(Glacier::Animation::Header* header, float first, float last)
    {
        if (last == -1.0f)
            last = static_cast<float>(header->m_Frames - 1);
        m_pBoneAnim = m_pHitman->ActivateAnimSegment(header, 1, first, last, 1.0f);
    }

    // PC 0x609BC0. PC adds the keep-right byte absent in the PS2 0x18 type.
    ZHitmanActionDestroyDualWeapons::ZHitmanActionDestroyDualWeapons(ZHitman3* hitman)
        : ZHitmanAction(0x10000037u), m_pWeaponTemplate(nullptr),
          m_pDestroyHitman(hitman), m_bKeepRight(false)
    {
    }

    // PC 0x610DC0.
    bool ZHitmanActionDestroyDualWeapons::Execute()
    {
        ZASSERT(m_pWeaponTemplate && m_pWeaponTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
        m_pDestroyHitman->DualWeaponsDestroyWeapons(m_pWeaponTemplate, m_bKeepRight);
        return false;
    }

    const char* ZHitmanActionDestroyDualWeapons::Name() const
    {
        return "ZHitmanActionDestroyDualWeapons";
    }

    ZHitmanActionSuitcase::ZHitmanActionSuitcase(ZHitman3* hitman, Glacier::ZItem* item,
        Glacier::Animation::Header* animation, bool inserting)
        : Glacier::ZLnkAction(0x1000000Cu), m_pHitman(hitman), m_pItem(item), m_pAnimation(animation), m_bInserting(inserting)
    {
        ZASSERT(hitman);
        ZASSERT(item);
        ZASSERT(animation);
    }
    const char* ZHitmanActionSuitcase::Name() const { return "ZHitmanActionSuitcase"; }
    bool ZHitmanActionSuitcase::Execute()
    {
        auto* animation = m_pHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f,
            static_cast<float>(m_pAnimation->m_Frames - 1), 1.0f);
        animation->AddCallBack(10.0f, ActionCallback, 0, Glacier::Animation::ActiveAnimation::CALL_ALWAYS, 0);
        return true;
    }
    bool ZHitmanActionSuitcase::CallBack()
    {
        Glacier::ZIKCALLBACK callback{};
        callback.lCallBackId = -1;
        m_pHitman->GetLHand()->Remove(m_pHitman, 0.0f, callback);
        m_pHitman->GetLHand()->AttachItem(m_pHitman, 0);
        m_pItem->SetState(Glacier::IS_HIDE, nullptr);
        return false;
    }

    ZHitmanActionClimbHatch::ZHitmanActionClimbHatch(uint32_t id, ZHitman3* hitman, Glacier::ZGEOM* hatch)
        : ZHitmanAction(id), m_pHatch(hatch), m_iUpdateCount(0), m_bInitiallyStopped(false)
    {
        m_pHitman = hitman;
        Glacier::ZREF camera = 0;
        hatch->Parent()->SendCommand(Glacier::g_pEngineData->RegisterZMsg("GetHatchCameraGeom", 0, __FILE__, __LINE__), &camera, nullptr);
        m_pCameraGeom = Glacier::ZGEOM::RefToPtr(camera);
    }
    const char* ZHitmanActionClimbHatch::Name() const { return "ZHitmanActionClimbHatch"; }
    bool ZHitmanActionClimbHatch::CallBack() { return false; } // PC slot 3 is the shared constant-false body.
    bool ZHitmanActionClimbHatch::AnimEnd(Glacier::Animation::ActiveAnimation* animation) { return m_pBoneAnim == animation; }

    void ZHitmanActionClimbHatch::CalculatePosition(Glacier::ZMat3x3& matrix)
    {
        Glacier::ZMat3x3 hatchMat;
        Glacier::ZVector3 origin, size;
        m_pHatch->GetRootTM(hatchMat, origin);
        origin.y += 30.0f;
        m_pHatch->GetSize(size);
        float distances[4];
        for (int i = 0; i < 4; ++i)
        {
            const Glacier::ZVector3 directions[4] = {{500.0f, 0.0f, 0.0f}, {-500.0f, 0.0f, 0.0f},
                {0.0f, 0.0f, 500.0f}, {0.0f, 0.0f, -500.0f}};
            Glacier::COLI collision;
            collision.lp = origin;
            collision.ln = directions[i];
            Glacier::TransformRootVector(collision.ln, hatchMat);
            collision.m_bBothSides = true;
            if (Glacier::g_pEngineData->m_pRoot->ChkLineColi(&collision, Glacier::GT_StdObjs, 32, 0, true, true))
                distances[i] = static_cast<float>((collision.cp - origin).Length());
            else
                distances[i] = 1.0e38f;
        }
        origin.y -= 30.0f;
        int direction = 0;
        double maximum = 0.0;
        for (int i = 0; i < 4; ++i)
            if (distances[i] > maximum)
            {
                maximum = distances[i];
                direction = i;
            }
        const Glacier::ZVector3 facing[4] = {{-1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f},
            {0.0f, 0.0f, -1.0f}, {0.0f, 0.0f, 1.0f}};
        const Glacier::ZVector3 up(0.0f, 1.0f, 0.0f);
        Glacier::createmat(matrix, facing[direction], up);
        hatchMat.YAxis() = up;
        Glacier::mmmul(matrix, hatchMat);
        if (m_pCameraGeom)
        {
            Glacier::ZVector3 hatchPos{}, cameraPos{};
            m_pHatch->GetRootPoint(hatchPos);
            m_pCameraGeom->GetRootPoint(cameraPos);
            const auto offset = cameraPos - hatchPos;
            Glacier::vcpy(m_vCameraOffset, offset);
        }
        else
        {
            auto* parent = m_pHatch->Parent();
            Glacier::ZMat3x3 parentMat;
            Glacier::ZVector3 parentPos, parentSize;
            parent->GetRootTM(parentMat, parentPos);
            parent->GetSize(parentSize);
            parentSize.x -= 30.0f;
            parentSize.z -= 30.0f;
            Glacier::ZVector3 corners[4] = {{parentSize.x, 0.0f, parentSize.z}, {-parentSize.x, 0.0f, parentSize.z},
                {parentSize.x, 0.0f, -parentSize.z}, {-parentSize.x, 0.0f, -parentSize.z}};
            for (auto& corner : corners)
                parent->GetRootPoint(corner);
            double farthest = 0.0;
            for (const auto& corner : corners)
            {
                const auto offset = corner - origin;
                const double distance = offset.Length();
                if (distance > farthest)
                {
                    Glacier::vcpy(m_vCameraOffset, offset);
                    m_vCameraOffset[1] = 100.0f;
                    farthest = distance;
                }
            }
        }
    }
    bool ZHitmanActionClimbHatch::Execute()
    {
        m_pHitman->m_Actions.m_bClimbingHatch = true;
        m_pBoneAnim = nullptr;
        m_pHitman->DisableCollision();
        m_pHitman->DisableControls(false);
        Glacier::ZVector3 hatchPos{};
        m_pHatch->GetRootPoint(hatchPos);
        Glacier::ZMat3x3 mat;
        CalculatePosition(mat);
        Glacier::ZVector3 cameraPos;
        Glacier::vadd(cameraPos, hatchPos, m_vCameraOffset);
        m_pHitman->m_pCameraControl->SetAndActivatePositionalCamera(cameraPos, hatchPos);
        hatchPos.y += m_pHitman->GetCenterHeight() - 230.0f;
        m_pHitman->SetMovePoolWeight(0.0f);
        auto facing = mat.ZAxis();
        Glacier::vneg(facing);
        Glacier::vnorm(facing);
        Glacier::vscalar(facing, 10.0f);
        hatchPos = hatchPos + facing;
        m_pHitman->m_bMatPosForced = true;
        m_pHitman->m_mForceMat = mat;
        m_pHitman->m_vForcePos = hatchPos;
        auto* elevator = Glacier::ZGEOM::RefToPtr(m_pHitman->m_rContainingElevator);
        elevator->SendCommand(Glacier::g_pEngineData->RegisterZMsg("PauseElevator", 0, __FILE__, __LINE__), nullptr, nullptr);
        if (m_pHitman->GetElevatorDeltaY() == 0.0f)
            m_bInitiallyStopped = true;
        m_pBoneAnim = m_pHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f,
            static_cast<float>(m_pAnimation->m_Frames - 1), 1.0f);
        return true;
    }
    bool ZHitmanActionClimbHatch::Update()
    {
        if (m_iUpdateCount != -1)
            m_iUpdateCount = static_cast<int8_t>(static_cast<uint8_t>(m_iUpdateCount) + 1u);
        if (m_iUpdateCount > 2 && !m_bInitiallyStopped)
        {
            auto* elevator = Glacier::ZGEOM::RefToPtr(m_pHitman->m_rContainingElevator);
            elevator->SendCommand(Glacier::g_pEngineData->RegisterZMsg("UnPauseElevator", 0, __FILE__, __LINE__), nullptr, nullptr);
            m_iUpdateCount = -1;
        }
        Glacier::ZVector3 hatchPos{}, cameraPos;
        m_pHatch->GetRootPoint(hatchPos);
        Glacier::vadd(cameraPos, hatchPos, m_vCameraOffset);
        m_pHitman->m_pCameraControl->SetPositionalCameraFocusPos(hatchPos);
        m_pHitman->m_pCameraControl->SetPositionalCameraPositionPos(cameraPos);
        return true;
    }
    void ZHitmanActionClimbHatch::Terminate()
    {
        m_pHitman->m_Actions.m_bClimbingHatch = false;
        m_pHitman->SetMovePoolWeight(1.0f);
        if (m_bInitiallyStopped)
        {
            auto* elevator = Glacier::ZGEOM::RefToPtr(m_pHitman->m_rContainingElevator);
            elevator->SendCommand(Glacier::g_pEngineData->RegisterZMsg("UnPauseElevator", 0, __FILE__, __LINE__), nullptr, nullptr);
        }
        m_pHitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
        m_pHitman->EnableCollision();
        m_pHitman->EnableControls();
        m_pHitman->m_DontAnimateAttachers = 0;
    }

    namespace
    {
        // PC 0x6121F0 / 0x612410 have identical animation selection, with different side IDs/callbacks.
        bool ExecuteContainerAction(ZHitmanAction& action, Glacier::ZItem* item, Glacier::ZItemContainer* container,
            Glacier::Animation::Header* animation, Glacier::Animation::Header* heldAnimation, bool& held,
            uint32_t leftId, uint32_t rightId)
        {
            ZASSERT(item);
            ZASSERT(container);
            auto* hitman = action.m_pHitman;
            if ((action.GetActionId() == leftId && hitman->GetLHandItem() == container)
                || (action.GetActionId() == rightId && hitman->GetRHandItem() == container))
                held = true;
            if (held)
            {
                if (!heldAnimation)
                    return action.CallBack();
                action.m_pBoneAnim = hitman->ActivateAnim(heldAnimation, 1);
                action.AddCallBack(5.0f, Glacier::Animation::ActiveAnimation::CALL_ALWAYS);
                return true;
            }
            if (!animation)
                return action.CallBack();
            Glacier::ZMat3x3 mat;
            Glacier::ZVector3 target, pelvis;
            container->GetMainMatPos(mat, target, 25);
            container->GetRootMatPos(mat, target);
            hitman->GetLocalMatPos(mat, target);
            hitman->GetIKBonePos(hitman->PelvisBoneIndex(), pelvis);
            const float height = pelvis.y - target.y;
            float first, last, callback;
            if (height < -15.0f) { first = 135.0f; last = 180.0f; callback = 156.0f; }
            else if (height < 5.0f) { first = 90.0f; last = 135.0f; callback = 113.0f; }
            else if (height < 30.0f) { first = 45.0f; last = 90.0f; callback = 68.0f; }
            else { first = 0.0f; last = 45.0f; callback = 20.0f; }
            action.m_pBoneAnim = hitman->ActivateAnimSegment(animation, 1, first, last, 1.0f);
            action.AddCallBack(callback, Glacier::Animation::ActiveAnimation::CALL_ALWAYS);
            return true;
        }
    }
    ZHM3PlaceAction::ZHM3PlaceAction(uint32_t id)
        : ZHitmanAction(id), m_pItem(nullptr), m_pContainer(nullptr), m_pAnimation(nullptr),
          m_pAlreadyHeldAnimation(nullptr), m_bAlreadyHeld(false)
    { m_pBoneAnim = nullptr; }
    const char* ZHM3PlaceAction::Name() const { return "ZHM3PlaceAction"; }
    bool ZHM3PlaceAction::Execute()
    {
        return ExecuteContainerAction(*this, m_pItem, m_pContainer, m_pAnimation, m_pAlreadyHeldAnimation,
            m_bAlreadyHeld, 0x1000001Eu, 0x1000001Fu);
    }
    bool ZHM3PlaceAction::CallBack() { Place(); return m_pBoneAnim != nullptr; }
    bool ZHM3PlaceAction::AnimEnd(Glacier::Animation::ActiveAnimation* animation) { return m_pBoneAnim == animation; }
    void ZHM3PlaceAction::Place()
    {
        const auto ref = m_pItem->GetRef();
        m_pHitman->SendCommand(Glacier::g_pEngineData->RegisterZMsg("MSG_REMOVEITEMFROMINVENTORY", 0, __FILE__, __LINE__),
            reinterpret_cast<void*>(static_cast<uintptr_t>(ref)), nullptr);
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (m_pHitman->GetRHandItem() == m_pItem)
            game->m_OSD->ActionDropItem(m_pItem);
        m_pItem->SetState(Glacier::eIS_NORMAL, nullptr);
        m_pContainer->InsertItem(ref, false);
        if (game->m_LevelControl)
            game->m_LevelControl->OnHitmanPlaceItemToContainer(m_pContainer, m_pItem);
        if (auto* watch = static_cast<Glacier::ZItemWatch*>(m_pItem->FindEvent("ItemWatch")))
            watch->OnPutdown();
    }
    ZHM3RetrieveAction::ZHM3RetrieveAction(uint32_t id)
        : ZHitmanAction(id), m_pItem(nullptr), m_pContainer(nullptr), m_pAnimation(nullptr),
          m_pAlreadyHeldAnimation(nullptr), m_bAlreadyHeld(false)
    { m_pBoneAnim = nullptr; }
    const char* ZHM3RetrieveAction::Name() const { return "ZHM3RetrieveAction"; }
    bool ZHM3RetrieveAction::Execute()
    {
        return ExecuteContainerAction(*this, m_pItem, m_pContainer, m_pAnimation, m_pAlreadyHeldAnimation,
            m_bAlreadyHeld, 0x10000020u, 0x10000021u);
    }
    bool ZHM3RetrieveAction::CallBack() { Retrieve(); return m_pBoneAnim != nullptr; }
    bool ZHM3RetrieveAction::AnimEnd(Glacier::Animation::ActiveAnimation* animation) { return m_pBoneAnim == animation; }
    void ZHM3RetrieveAction::Retrieve()
    {
        m_pContainer->RemoveItem(m_pItem->GetRef());
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* weapon = Glacier::geom_cast<ZHM3ItemWeapon>(m_pItem);
        ZHM3ItemWeapon* existing = nullptr;
        if (weapon)
        {
            auto* itemTemplate = weapon->GetItemTemplate();
            ZASSERT(itemTemplate->IsDerivedFrom<ZHM3ItemTemplateWeapon>());
            auto* weaponTemplate = static_cast<ZHM3ItemTemplateWeapon*>(itemTemplate);
            auto* inInventory = m_pHitman->GetItemInInventory(weaponTemplate->GetHM3ItemType());
            if (weaponTemplate->CanHaveMagazines() && inInventory)
                existing = static_cast<ZHM3ItemWeapon*>(inInventory);
        }
        if (existing)
        {
            m_pHitman->MergeWeaponAmmo(weapon, existing);
            weapon->EnablePickup(false);
            weapon->SetItemOwner(0, nullptr, true, true);
            weapon->MakeInactive();
            weapon->Hide(true);
            existing->SetItemOwner(game->m_rPlayer, nullptr, true, true);
            if (GetActionId() == 0x10000020u)
                m_pHitman->ForceRHandItem(existing, true);
            else
                m_pHitman->ForceLHandItem(existing, true);
            existing->Hide(false);
            existing->SetState(Glacier::eIS_NORMAL, nullptr);
        }
        else
        {
            m_pHitman->SendCommand(Glacier::g_pEngineData->RegisterZMsg("MSG_ADDITEMTOINVENTORY", 0, __FILE__, __LINE__),
                reinterpret_cast<void*>(static_cast<uintptr_t>(m_pItem->GetRef())), nullptr);
            if (GetActionId() == 0x10000020u)
                m_pHitman->AttachItemToRightHand(m_pItem);
            else
                m_pHitman->AttachItemToLeftHand(m_pItem);
            m_pItem->SetState(Glacier::IS_SHOW, nullptr);
            if (ZHM3ItemTool::GetHM3Type(m_pItem) == EHM3ItemType::eHM3CustomSniper && weapon && weapon->m_pGround)
            {
                const auto handle = weapon->m_pGround->GetAnimVariationHandle("/Movement/Retrive_Sniper");
                if (handle.IsValid())
                {
                    auto* header = weapon->m_pGround->GetAnimHeaderFromVariation(handle,
                        static_cast<uint8_t>(weapon->m_pGround->m_iAnimVariationFlags),
                        Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
                    if (header)
                        weapon->m_pGround->ActivateAnimSegment(header, 1,
                            static_cast<float>(header->m_Frames - 3), static_cast<float>(header->m_Frames - 1), 1.0f);
                }
            }
            game->m_OSD->ActionGetItem(m_pItem);
        }
        if (game->m_LevelControl)
            game->m_LevelControl->OnHitmanRetrieveItemFromContainer(m_pContainer, m_pItem);
        if (auto* watch = static_cast<Glacier::ZItemWatch*>(m_pItem->FindEvent("ItemWatch")))
            watch->OnPickup();
    }
}
