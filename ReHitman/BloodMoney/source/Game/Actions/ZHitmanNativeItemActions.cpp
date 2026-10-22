#include <BloodMoney/Game/Actions/ZHitmanNativeItemActions.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/IK/ZIKHAND.h>
#include <Glacier/Items/ZItemAmmo.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWatch.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        const auto BoneCallback = static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(&Glacier::ZIKLNKOBJ::CallBackLnkActionBone);
        void __fastcall PickupTargetReady(Glacier::ZGEOM* geom, void*)
        { static_cast<Glacier::ZIKLNKOBJ*>(geom)->CallBackLnkActionTarget(); }
        Glacier::ZIKCALLBACK NoCallback()
        { Glacier::ZIKCALLBACK callback{}; callback.lCallBackId = -1; return callback; }
        ZHM3GameData* Game() { return static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
        // PC 0x5FB720, reached only when pickup attached the item to the selected hand.
        void NotifyPickup(ZHitman3& hitman, Glacier::ZItem* item)
        {
            if (item->IsDerivedFrom<ZHM3ItemWeapon>())
            {
                if (static_cast<ZHM3ItemWeapon*>(item)->GetHM3ItemType() == EHM3ItemType::eHM3RemoteBomb)
                {
                    auto* bomb = static_cast<ZHM3ItemBomb*>(item);
                    for (uint32_t i = 0; i < hitman.m_PlantedBombs.Count(); ++i)
                        if (*hitman.m_PlantedBombs.Get(i) == bomb) { hitman.m_PlantedBombs.Remove(i); break; }
                    if (bomb->m_pPlaceBombActionGeom)
                    {
                        bomb->m_pPlaceBombActionGeom->SendCommand(Glacier::g_pEngineData->RegisterZMsg("ShowPlaceBombAction", 0, __FILE__, __LINE__), nullptr, nullptr);
                        bomb->m_pPlaceBombActionGeom = nullptr;
                    }
                    bomb->SendCommand(Glacier::g_pEngineData->RegisterZMsg("RemoveTriggerLine", 0, __FILE__, __LINE__), nullptr, nullptr);
                }
            }
            else if (hitman.IsItemSuitcase(item, false)) hitman.SendObjectVisibleUpdate();
            if (Game()->m_LevelControl) Game()->m_LevelControl->OnHitmanPickupItem(item);
            if (auto* watch = static_cast<Glacier::ZItemWatch*>(item->FindEvent("ItemWatch"))) watch->OnPickup();
            hitman.m_bRequestZoneValidate = true;
        }
    }

    const char* ZHitmanActionPickupItem::Name() const { return "ZHitmanActionPickupItem"; }
    bool ZHitmanActionPickupItem::SupportsLoadSave()
    { return (GetActionId() == 3 || GetActionId() == 4) && std::strcmp(Name(), "ZHitmanActionPickupItem") == 0; }
    // PC 0x520C40. Reproduce the full native inherited body, not the incomplete engine implementation.
    bool ZHitmanActionPickupItem::Execute()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pItem->GetMainMatPos(matrix, position, 25);
        m_pItem->GetRootMatPos(matrix, position);
        m_pActor->GetLocalMatPos(matrix, position);
        Glacier::ZIKCALLBACK callback{};
        callback.m_pCallback = reinterpret_cast<Glacier::IKCallBack_t>(&PickupTargetReady);
        m_pHand->SetTarget(m_pActor, matrix, position, 0.8399999737739563f, callback);
        Glacier::ZVector3 pelvis;
        m_pActor->GetIKBonePos(m_pActor->PelvisBoneIndex(), pelvis);
        const float height = pelvis.y - position.y;
        float first, last;
        if (height < -15.0f) { first = 135.0f; last = 180.0f; }
        else if (height < 5.0f) { first = 90.0f; last = 135.0f; }
        else if (height < 30.0f) { first = 45.0f; last = 90.0f; }
        else { first = 0.0f; last = 45.0f; }
        m_pActor->ActivateAnimSegment(m_pAnimPickupItem, 1, first, last, 1.0f);
        return true;
    }
    // PC 0x610B20 plus native base callback 0x520D70.
    bool ZHitmanActionPickupItem::CallBack()
    {
        if (!m_pItem->GetItemOwner())
        {
            m_pItem->FreeEvent("QRigidBody");
            m_pHand->Remove(m_pActor, 0.30000001f, NoCallback());
            m_pItem->OnMoving();
            if (m_pItem->IsDerivedFrom<Glacier::ZItemAmmo>())
            {
                m_pItem->SetState(Glacier::IS_HIDE, nullptr);
                m_pItem->SetItemOwner(m_pActor->GetRef(), nullptr, true, true);
            }
            else
            {
                m_pActor->AttachItemToHand(m_pHand, m_pItem->GetRef());
                m_pItem->SetState(Glacier::eIS_NORMAL, nullptr);
            }
        }
        auto* attached = GetActionId() == 3 ? m_pActor->GetLHandItem() : m_pActor->GetRHandItem();
        if (m_pItem == attached)
        {
            if (Game()->m_OSD && GetActionId() == 4) Game()->m_OSD->ActionGetItem(m_pItem);
            if (m_pActor->IsDerivedFrom<ZHitman3>()) NotifyPickup(*static_cast<ZHitman3*>(m_pActor), m_pItem);
            if (m_pActor->IsFirstPersonCamera())
            {
                Glacier::Animation::ActiveAnimation* active = nullptr;
                for (auto& animation : m_pActor->Model()->m_ActiveAnims)
                    if ((animation.mode & 7) != 0 && (animation.mode & 7) != 2 && animation.header == m_pAnimPickupItem)
                    { active = &animation; break; }
                m_pActor->StopAnim(active);
            }
        }
        return false;
    }

    const char* ZHitmanActionGetItem::Name() const { return "ZHitmanActionGetItem"; }
    bool ZHitmanActionGetItem::SupportsLoadSave()
    { return (GetActionId() == 7 || GetActionId() == 8) && std::strcmp(Name(), "ZHitmanActionGetItem") == 0; }
    // PC 0x5208D0. Keep the existing pointer-valued animation adapter used by base LoadSave.
    bool ZHitmanActionGetItem::Execute()
    {
        auto* animation = m_pItem->GetItemTemplate()->IsDerivedFrom<Glacier::ZItemTemplateWeapon>() ? m_pAnimGetWeapon : m_pAnimGetItem;
        if (auto* old = m_pHand->GetItem())
            if (static_cast<int>(old->GetItemTemplate()->GetItemSize()) == 1)
            {
                m_pActor->AttachItemToHand(m_pHand, 0);
                old->SetState(Glacier::eIS_NORMAL, nullptr);
                m_pActor->PerformDrop(old, true, false);
            }
        if (!animation) { CallBack(); return false; }
        const int flags = m_pHand == m_pActor->GetLHand() && m_bMirrorLHandAnims ? 32769 : 1;
        m_pActiveAnim = m_pActor->ActivateAnimSegment(animation, flags, 0.0f, -1.0f, m_pActor->GetDrawWeaponSpeed());
        if (m_pActiveAnim)
        {
            int frame = Glacier::Animation::instance->GetFrameFromMetaValue(animation->m_MetaDataOffset, 12, nullptr);
            if (frame == -1) frame = 12;
            m_pActiveAnim->AddCallBack(static_cast<float>(frame), BoneCallback, 0, 0, 0);
        }
        else m_pActiveAnim = reinterpret_cast<Glacier::Animation::ActiveAnimation*>(-1);
        return true;
    }
    // PC 0x520080 compares sequence identity, not pointer identity.
    bool ZHitmanActionGetItem::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    {
        if (m_pActiveAnim == reinterpret_cast<Glacier::Animation::ActiveAnimation*>(-1)) return animation->sequenceId == -1;
        return m_pActiveAnim->sequenceId == animation->sequenceId;
    }
    // PC 0x609A20 / 0x5200F0.
    bool ZHitmanActionGetItem::CallBack()
    {
        if (Game()->m_OSD && m_pItem)
            if (auto* itemTemplate = m_pItem->GetItemTemplate())
                Game()->m_OSD->ActionGetItem(ZHM3ItemTool::GetHM3Type(itemTemplate->Name()));
        const auto reference = m_pItem->GetRef();
        m_pHand->Remove(m_pActor, 0.0f, NoCallback());
        if (auto* old = m_pHand->GetItem())
        {
            // This is annoying assert: yep IOI wants prohibit to take huge weapons from inventory, but cheats allows to do it lol
            if (old->GetItemTemplate()->GetItemSize() != Glacier::ITEMSIZE::eITEMSIZE_SMALL)
            {
                using namespace Glacier;

                ZWARN2("ZHitmanActionGetItem::CallBack: Your pocket is too small for gun %s\n", old->GetItemTemplate()->Name());
                // ZASSERT(old->GetItemTemplate()->GetItemSize() == Glacier::ITEMSIZE::eITEMSIZE_SMALL);
            }

            m_pActor->AttachItemToHand(m_pHand, 0);
            old->SetState(Glacier::IS_HIDE, nullptr);
        }
        m_pActor->AttachItemToHand(m_pHand, reference);
        m_pItem->SetState(Glacier::IS_SHOW, nullptr);
        m_pItem->SetState(Glacier::eIS_NORMAL, nullptr);
        return true;
    }

    const char* ZHitmanActionDropItem::Name() const { return "ZHitmanActionDropItem"; }
    bool ZHitmanActionDropItem::SupportsLoadSave()
    { return (GetActionId() == 9 || GetActionId() == 10) && std::strcmp(Name(), "ZHitmanActionDropItem") == 0; }
    // PC 0x520E50.
    bool ZHitmanActionDropItem::Execute()
    {
        auto* item = m_pHand->GetItem();
        ZASSERT(item && item->IsDerivedFrom<Glacier::ZItem>());
        if (!m_pAnimDropItem) return CallBack();
        auto* animation = m_pActor->ActivateAnim(m_pAnimDropItem, 1);
        animation->AddCallBack(10.0f, BoneCallback, 0, 0, 0);
        return true;
    }
    // PC 0x610C50.
    bool ZHitmanActionDropItem::CallBack()
    {
        auto* item = m_pHand->GetItem();
        ZASSERT(item && item->IsDerivedFrom<Glacier::ZItem>());
        if (Game()->m_OSD) Game()->m_OSD->ActionDropItem(item);
        const bool result = Glacier::ZActionDropItem::CallBack();
        if (auto* watch = static_cast<Glacier::ZItemWatch*>(item->FindEvent("ItemWatch"))) watch->OnPutdown();
        return result;
    }

    const char* ZHitmanActionSwapItems::Name() const { return "ZHitmanActionSwapItems"; }
    bool ZHitmanActionSwapItems::SupportsLoadSave()
    { return GetActionId() == 11 && std::strcmp(Name(), "ZHitmanActionSwapItems") == 0; }
    // PC 0x520F50.
    bool ZHitmanActionSwapItems::Execute()
    {
        if (!m_pAnimSwapItems) return CallBack();
        auto* animation = m_pActor->ActivateAnim(m_pAnimSwapItems, 1);
        animation->AddCallBack(12.5f, BoneCallback, 0, 0, 0);
        return true;
    }
    // PC 0x609AC0 / 0x520420: clear attachments without dropping either item.
    bool ZHitmanActionSwapItems::CallBack()
    {
        if (Game()->m_OSD)
        {
            auto* item = m_pLHand->GetItem();
            if (!item) Game()->m_OSD->ActionPutItem(nullptr);
            else if (auto* itemTemplate = item->GetItemTemplate())
                Game()->m_OSD->ActionGetItem(ZHM3ItemTool::GetHM3Type(itemTemplate->Name()));
        }
        m_pRHand->Remove(m_pActor, 0.0f, NoCallback());
        m_pLHand->Remove(m_pActor, 0.0f, NoCallback());
        auto* right = m_pRHand->GetItem();
        m_pActor->AttachRHandItem(0);
        auto* left = m_pLHand->GetItem();
        m_pActor->AttachLHandItem(0);
        if (right) m_pActor->AttachLHandItem(right->GetRef());
        if (left) m_pActor->AttachRHandItem(left->GetRef());
        return false;
    }
}
