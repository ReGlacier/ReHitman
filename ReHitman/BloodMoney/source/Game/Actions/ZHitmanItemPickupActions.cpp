#include <BloodMoney/Game/Actions/ZHitmanItemPickupActions.h>

#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/IK/ZIKHAND.h>
#include <Glacier/Items/ZItemWatch.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        // PC 0x5FB720; shared pickup notification, including bomb and suitcase bookkeeping.
        void NotifyPickup(ZHitman3& hitman, Glacier::ZItem* item)
        {
            if (item)
            {
                if (item->IsDerivedFrom<ZHM3ItemWeapon>())
                {
                    if (static_cast<ZHM3ItemWeapon*>(item)->GetHM3ItemType() == EHM3ItemType::eHM3RemoteBomb)
                    {
                        auto* bomb = static_cast<ZHM3ItemBomb*>(item);
                        for (uint32_t i = 0; i < hitman.m_PlantedBombs.Count(); ++i)
                        {
                            if (*hitman.m_PlantedBombs.Get(i) == bomb)
                            {
                                hitman.m_PlantedBombs.Remove(i);
                                break;
                            }
                        }
                        if (bomb->m_pPlaceBombActionGeom)
                        {
                            bomb->m_pPlaceBombActionGeom->SendCommand(Glacier::g_pEngineData->RegisterZMsg(
                                "ShowPlaceBombAction", 0, __FILE__, __LINE__), nullptr, nullptr);
                            bomb->m_pPlaceBombActionGeom = nullptr;
                        }
                        bomb->SendCommand(Glacier::g_pEngineData->RegisterZMsg(
                            "RemoveTriggerLine", 0, __FILE__, __LINE__), nullptr, nullptr);
                    }
                }
                else if (hitman.IsItemSuitcase(item, false))
                    hitman.SendObjectVisibleUpdate();
            }
            auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (game->m_LevelControl)
                game->m_LevelControl->OnHitmanPickupItem(item);
            if (auto* watch = static_cast<Glacier::ZItemWatch*>(item->FindEvent("ItemWatch")))
                watch->OnPickup();
            hitman.m_bRequestZoneValidate = true;
        }

        bool PickupIntoHand(ZHitman3& hitman, Glacier::ZItem* item, bool left)
        {
            if (item->GetItemOwner())
                return false;
            item->FreeEvent("QRigidBody");
            Glacier::ZIKCALLBACK callback{};
            callback.lCallBackId = -1;
            auto* hand = left ? hitman.GetLHand() : hitman.GetRHand();
            hand->Remove(&hitman, 0.30000001f, callback);
            item->OnMoving();
            if (left)
                hitman.AttachLHandItem(item->GetRef());
            else
                hitman.AttachRHandItem(item->GetRef());
            item->SetState(Glacier::eIS_NORMAL, nullptr);
            return true;
        }

        // PC 0x60D2E0, shared by pickup/putdown box and both elevator actions.
        void FinishBoxAction(ZHitman3& hitman)
        {
            hitman.m_bUseItemUBAnim = true;
            hitman.EnableControls();
            hitman.OnFirstPersonModeForceThirdPersonModeLeave();
        }
    }

    // PC 0x60B690, allocation 0x20 at 0x5F5D77.
    ZHitmanPickupSuitcase::ZHitmanPickupSuitcase(uint32_t id)
        : ZHitmanAction(id), m_pLeftAnimation(nullptr), m_pRightAnimation(nullptr), m_iStep(0)
    {
    }
    const char* ZHitmanPickupSuitcase::Name() const { return "ZHitmanPickupSuitcase"; }
    bool ZHitmanPickupSuitcase::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    { return m_pBoneAnim == animation; }
    void ZHitmanPickupSuitcase::Terminate() { m_pHitman->EnableControls(); }

    // PC 0x6128A0.
    bool ZHitmanPickupSuitcase::Execute()
    {
        m_pHitman->DisableControls(false);
        if (!m_pItem)
            return false;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 hitmanPosition;
        m_pHitman->GetRootTM(matrix, hitmanPosition);
        Glacier::ZVector3 left(-1.0f, 0.0f, -1.0f);
        Glacier::ZVector3 right(1.0f, 0.0f, -1.0f);
        Glacier::TransformRootVector(left, matrix);
        Glacier::TransformRootVector(right, matrix);
        Glacier::ZVector3 itemPosition;
        m_pItem->GetPos(itemPosition);
        auto direction = hitmanPosition - itemPosition;
        Glacier::vnorm(direction);
        const float rightDot = Glacier::vdot(direction, right);
        Glacier::Animation::Header* animation;
        if (Glacier::vdot(direction, left) < 0.0f && rightDot > 0.0f)
            animation = m_pRightAnimation;
        else if (rightDot < 0.0f)
            animation = m_pLeftAnimation;
        else
            return false;
        m_pBoneAnim = m_pHitman->ActivateAnim(animation, 1);
        AddCallBack(7.0f, 0);
        return true;
    }

    // PC 0x60B6E0.
    bool ZHitmanPickupSuitcase::CallBack()
    {
        if (m_iStep)
            return false;
        if (PickupIntoHand(*m_pHitman, m_pItem, true))
            NotifyPickup(*m_pHitman, m_pItem);
        ++m_iStep;
        return true;
    }

    // PC 0x60CD40, allocation 0x18.
    ZHitmanPickupBox::ZHitmanPickupBox(uint32_t id) : ZHitmanAction(id), m_pAnimation(nullptr) {}
    const char* ZHitmanPickupBox::Name() const { return "ZHitmanPickupBox"; }
    bool ZHitmanPickupBox::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    { return m_pBoneAnim == animation; }
    void ZHitmanPickupBox::Terminate() { FinishBoxAction(*m_pHitman); }

    // PC 0x613FC0.
    bool ZHitmanPickupBox::Execute()
    {
        m_pHitman->DisableControls(false);
        m_pHitman->m_bUseItemUBAnim = false;
        if (!m_pItem)
            return false;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        CalculateDestination(matrix, position);
        ZASSERT(m_pHitman);
        const float frame = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(
            m_pAnimation->m_MetaDataOffset, 0, nullptr));
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1);
        AddCallBack(frame, 0);
        m_pHitman->SetActiveAnimDestination(matrix, position, 10.0f);
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        return true;
    }

    // PC 0x60CD90.
    bool ZHitmanPickupBox::CallBack()
    {
        if (!PickupIntoHand(*m_pHitman, m_pItem, false))
            return false;
        if (auto* watch = static_cast<Glacier::ZItemWatch*>(m_pItem->FindEvent("ItemWatch")))
            watch->OnPickup();
        return true;
    }

    // PC 0x60CE50.
    void ZHitmanPickupBox::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        Glacier::ZMat3x3 itemMatrix;
        Glacier::ZVector3 itemPosition;
        m_pItem->GetRootTM(itemMatrix, itemPosition);
        Glacier::ZVector3 hitmanPosition(0.0f);
        m_pHitman->GetRootPoint(hitmanPosition);
        auto direction = itemPosition - hitmanPosition;
        Glacier::vnorm(direction);
        auto forward = itemMatrix.XAxis();
        if (Glacier::vdot(direction, forward) >= 0.0f)
            Glacier::vscalar(forward, -1.0f);
        Glacier::createmat(matrix, forward, nullptr);
        Glacier::vscalar(forward, 59.0f);
        position = itemPosition + forward;
        position.y = hitmanPosition.y;
    }

    // PC 0x60CF40, allocation 0x18.
    ZHitmanPutDownBox::ZHitmanPutDownBox(uint32_t id) : ZHitmanAction(id), m_pAnimation(nullptr) {}
    const char* ZHitmanPutDownBox::Name() const { return "ZHitmanPutDownBox"; }
    bool ZHitmanPutDownBox::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    { return m_pBoneAnim == animation; }
    void ZHitmanPutDownBox::Terminate() { FinishBoxAction(*m_pHitman); }

    // PC 0x614080.
    bool ZHitmanPutDownBox::Execute()
    {
        m_pHitman->DisableControls(false);
        m_pHitman->m_bUseItemUBAnim = false;
        m_pItem = m_pHitman->GetRHandItem();
        if (!m_pItem)
            return false;
        ZASSERT(m_pHitman);
        const float frame = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(
            m_pAnimation->m_MetaDataOffset, 18, nullptr));
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1);
        AddCallBack(frame, 0);
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        return true;
    }

    // PC 0x60CF80. IsInElevator's native EAX retains the containing elevator ref.
    bool ZHitmanPutDownBox::CallBack()
    {
        m_pHitman->DetachItemFromRightHand(m_pItem);
        if (m_pHitman->IsInElevator())
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            m_pItem->GetRootTM(matrix, position);
            auto* elevator = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(m_pHitman->m_rContainingElevator));
            m_pItem->MakeDynamic(false);
            elevator->AttachGeom(m_pItem, true);
            m_pItem->SetRootTM(matrix, position);
        }
        if (auto* watch = static_cast<Glacier::ZItemWatch*>(m_pItem->FindEvent("ItemWatch")))
            watch->OnPutdown();
        return true;
    }

    // PC 0x60D040, allocation 0x1C; direct ZHitmanAction base (PC RTTI count 3).
    ZHitmanBoxFromElevator::ZHitmanBoxFromElevator(uint32_t id) : ZHitmanAction(id), m_pAnimation(nullptr) {}
    const char* ZHitmanBoxFromElevator::Name() const { return "ZHitmanBoxFromElevator"; }
    bool ZHitmanBoxFromElevator::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    { return m_pBoneAnim == animation; }
    void ZHitmanBoxFromElevator::Terminate() { FinishBoxAction(*m_pHitman); }

    // PC 0x614110.
    bool ZHitmanBoxFromElevator::Execute()
    {
        m_pHitman->DisableControls(false);
        m_pHitman->m_bUseItemUBAnim = false;
        if (!m_pItem)
            return false;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        CalculateDestination(matrix, position);
        ZASSERT(m_pHitman);
        const float frame = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(
            m_pAnimation->m_MetaDataOffset, 0, nullptr));
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1);
        AddCallBack(frame, 0);
        m_pHitman->SetActiveAnimDestination(matrix, position, 10.0f);
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        return true;
    }

    // PC 0x60D080: no ItemWatch notification on this path.
    bool ZHitmanBoxFromElevator::CallBack()
    {
        return PickupIntoHand(*m_pHitman, m_pItem, false);
    }

    // PC 0x60D120. Absent ItemPos deliberately leaves the outputs untouched.
    void ZHitmanBoxFromElevator::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        if (!m_pItem || !m_pElevator)
            return;
        auto* marker = static_cast<Glacier::ZGROUP*>(m_pElevator)->FindGeom("ItemPos", nullptr);
        if (!marker)
            return;
        Glacier::ZMat3x3 markerMatrix;
        Glacier::ZVector3 markerPosition;
        marker->GetRootTM(markerMatrix, markerPosition);
        Glacier::ZVector3 hitmanPosition(0.0f);
        m_pHitman->GetRootPoint(hitmanPosition);
        auto direction = markerMatrix.XAxis();
        Glacier::vscalar(direction, -1.0f);
        Glacier::createmat(matrix, direction, nullptr);
        Glacier::vscalar(direction, 82.0f);
        position = markerPosition + direction;
        position.y = hitmanPosition.y;
    }

    // PC 0x60D830, allocation 0x18; direct ZHitmanAction base, inherited slot-8 name.
    ZHitmanPickupBurgers::ZHitmanPickupBurgers(uint32_t id) : ZHitmanAction(id), m_pAnimation(nullptr) {}
    bool ZHitmanPickupBurgers::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    { return m_pBoneAnim == animation; }
    void ZHitmanPickupBurgers::Terminate()
    {
        m_pHitman->m_bUseItemUBAnim = true;
        m_pHitman->EnableControls();
    }

    // PC 0x6144F0.
    bool ZHitmanPickupBurgers::Execute()
    {
        m_pHitman->DisableControls(false);
        m_pHitman->m_bUseItemUBAnim = false;
        if (!m_pItem)
            return false;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        CalculateDestination(matrix, position);
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1);
        AddCallBack(10.0f, 0);
        m_pHitman->SetActiveAnimDestination(matrix, position, 10.0f);
        return true;
    }

    // PC 0x60D860.
    bool ZHitmanPickupBurgers::CallBack()
    {
        if (!PickupIntoHand(*m_pHitman, m_pItem, true))
            return false;
        if (auto* watch = static_cast<Glacier::ZItemWatch*>(m_pItem->FindEvent("ItemWatch")))
            watch->OnPickup();
        if (auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3)
            NotifyPickup(*hitman, m_pItem);
        return true;
    }

    // PC 0x60D950.
    void ZHitmanPickupBurgers::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        Glacier::ZMat3x3 itemMatrix;
        Glacier::ZVector3 itemPosition;
        m_pItem->GetRootTM(itemMatrix, itemPosition);
        Glacier::ZVector3 hitmanPosition(0.0f);
        m_pHitman->GetRootPoint(hitmanPosition);
        itemPosition.y = hitmanPosition.y;
        auto direction = itemPosition - hitmanPosition;
        Glacier::vnorm(direction);
        Glacier::vscalar(direction, -1.0f);
        Glacier::createmat(matrix, direction, nullptr);
        Glacier::vscalar(direction, 35.0f);
        position = itemPosition + direction;
        position.y = hitmanPosition.y;
    }
}
