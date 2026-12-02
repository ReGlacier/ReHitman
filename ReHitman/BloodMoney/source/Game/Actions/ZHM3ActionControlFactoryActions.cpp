#include <BloodMoney/Game/Actions/ZHM3ActionControlActions.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/IK/ZIKHAND.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        const auto ActionCallback = static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(
            &Glacier::ZIKLNKOBJ::CallBackLnkActionBone);
    }

    ZHitmanActionHideWeapon::ZHitmanActionHideWeapon(ZHitman3* hitman)
        : Glacier::ZLnkAction(0x1000000Du), m_pHitman(hitman)
    {
        ZASSERT(hitman);
    }

    const char* ZHitmanActionHideWeapon::Name() const { return "ZHitmanActionHideWeapon"; }

    // PC 0x611080. The five segments are selected by pelvis height in container-local space.
    bool ZHitmanActionHideWeapon::Execute()
    {
        ZASSERT(m_pContainer);
        ZASSERT(m_pItem);
        ZASSERT(m_pAnimation);
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position, pelvis;
        m_pContainer->GetMainMatPos(matrix, position, 25);
        m_pContainer->GetRootMatPos(matrix, position);
        m_pHitman->GetLocalMatPos(matrix, position);
        m_pHitman->GetIKBonePos(m_pHitman->PelvisBoneIndex(), pelvis);
        const float height = pelvis.y - position.y;
        float first, last;
        if (height > 80.0f) { first = 0.0f; last = 31.0f; }
        else if (height > 50.0f) { first = 46.0f; last = 76.0f; }
        else if (height > 20.0f) { first = 91.0f; last = 121.0f; }
        else if (height > -60.0f) { first = 136.0f; last = 166.0f; }
        else { first = 181.0f; last = 228.0f; }
        auto* animation = m_pHitman->ActivateAnimSegment(m_pAnimation, 1, first, last, 1.0f);
        animation->AddCallBack(5.0f, ActionCallback, 0, Glacier::Animation::ActiveAnimation::CALL_ALWAYS, 0);
        return true;
    }

    // PC 0x6111C0. These are left-hand operations, independently of the entrypoint's right-hand lookup.
    bool ZHitmanActionHideWeapon::CallBack()
    {
        if (!m_pContainer->GetItemOwner() && m_pContainer->IsDerivedFrom<ZHM3ItemContainer>())
        {
            Glacier::ZIKCALLBACK callback{};
            callback.lCallBackId = -1;
            m_pHitman->GetLHand()->Remove(m_pHitman, 0.0f, callback);
            m_pHitman->GetLHand()->AttachItem(m_pHitman, 0);
            m_pItem->SetItemOwner(0, nullptr, true, true);
            m_pContainer->InsertItem(m_pItem->GetRef(), false);
            m_pContainer->FreeEvent("QRigidBody");
            m_pHitman->GetLHand()->Remove(m_pHitman, 0.3f, callback);
            m_pHitman->GetLHand()->AttachItem(m_pHitman, m_pContainer->GetRef());
        }
        return false;
    }

    ZHitmanActionStartDragBody::ZHitmanActionStartDragBody(ZHitman3* hitman)
        : ZHitmanAction(0x10000033u), m_pActionHitman(hitman)
    {
        ZASSERT(hitman);
    }

    const char* ZHitmanActionStartDragBody::Name() const { return "ZHitmanActionStartDragBody"; }

    // PC 0x613970. Native code does not assign the inherited m_pBoneAnim here.
    bool ZHitmanActionStartDragBody::Execute()
    {
        ZASSERT(m_pTarget);
        ZASSERT(m_pAnimation);
        auto* animation = m_pActionHitman->ActivateAnim(m_pAnimation, 1);
        ZASSERT(m_pHitman);
        const int first = Glacier::Animation::instance->GetFrameFromMetaValue(m_pAnimation->m_MetaDataOffset, 1, nullptr);
        ZASSERT(m_pHitman);
        const int last = Glacier::Animation::instance->GetFrameFromMetaValue(m_pAnimation->m_MetaDataOffset, 5, nullptr);
        float callback = static_cast<float>(last - first);
        if (callback <= 0.0f)
            callback = static_cast<float>((static_cast<double>(m_pAnimation->m_Frames) - 1.0) * 0.5);
        animation->AddCallBack(callback, ActionCallback, 0, Glacier::Animation::ActiveAnimation::CALL_ALWAYS, 0);
        m_pActionHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        return true;
    }

    // PC 0x60C580. Terminate is the genuine inherited no-op, not a camera restore.
    bool ZHitmanActionStartDragBody::CallBack()
    {
        m_pActionHitman->DragBody(m_pTarget);
        return false;
    }

    ZHitmanUnlockDoor::ZHitmanUnlockDoor(uint32_t id)
        : ZHitmanAction(id), m_pAnimation(nullptr), m_pDoor(nullptr), m_Flags(0)
    {
    }

    const char* ZHitmanUnlockDoor::Name() const { return "ZHitmanUnlockDoor"; }

    // PC 0x60BF20. GetRootPoint transforms the supplied local point in place.
    void ZHitmanUnlockDoor::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        RE_VERIFY_OFFSET(ZHitman3, m_msgRequestKeyholePos, 0xF76);
        Glacier::ZMat3x3 hitmanMatrix;
        Glacier::ZVector3 hitmanPosition;
        m_pHitman->GetRootTM(hitmanMatrix, hitmanPosition);
        const float height = hitmanPosition.y;
        Glacier::ZVector3 keyhole;
        m_pHitman->SendCommand(m_pDoor, m_pHitman->m_msgRequestKeyholePos, &keyhole);
        auto anchor = keyhole;
        m_pDoor->GetRootPoint(anchor);
        auto side = keyhole + Glacier::ZVector3(0.0f, 0.0f, -100.0f);
        m_pDoor->GetRootPoint(side);
        side.y = anchor.y;
        hitmanPosition.y = anchor.y;
        auto doorDirection = anchor - side;
        auto hitmanDirection = anchor - hitmanPosition;
        Glacier::vnorm(doorDirection);
        Glacier::vnorm(hitmanDirection);
        if (Glacier::vdot(hitmanDirection, doorDirection) < 0.0f)
        {
            side = keyhole + Glacier::ZVector3(0.0f, 0.0f, 100.0f);
            m_pDoor->GetRootPoint(side);
            side.y = anchor.y;
        }
        auto offset = side - anchor;
        Glacier::vnorm(offset);
        Glacier::vscalar(offset, 55.0f);
        position = anchor + offset;
        position.y = height;
        anchor.y = height;
        auto facing = anchor - position;
        Glacier::vnorm(facing);
        Glacier::vscalar(facing, -1.0f);
        Glacier::createmat(matrix, facing, nullptr);
    }

    // PC 0x613590.
    bool ZHitmanUnlockDoor::Execute()
    {
        ZASSERT(m_pAnimation);
        ZASSERT(m_pDoor);
        bool canUnlock;
        m_pDoor->SendCommand(Glacier::g_pEngineData->RegisterZMsg("CanHMUnlockDoor", 0, __FILE__, __LINE__),
            &canUnlock, nullptr);
        m_Flags = static_cast<uint8_t>((m_Flags & ~1u) | (canUnlock ? 1u : 0u));
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        CalculateDestination(matrix, position);
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1);
        AddCallBack(static_cast<float>(m_pAnimation->m_Frames - 1), 1);
        m_pHitman->SetActiveAnimDestination(matrix, position, 2.0f);
        m_pHitman->DisableControls(false);
        return true;
    }

    // PC 0x60BEB0.
    bool ZHitmanUnlockDoor::CallBack()
    {
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (m_Flags & 1u)
        {
            auto ref = game->m_rPlayer;
            m_pDoor->SendCommand(2095, &ref, nullptr);
        }
        else if (game->m_OSD)
        {
            const char* text = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText(
                "AllLevels/Info", "NeedKeyToUnlockDoor");
            game->m_OSD->AddInfo(text, true);
        }
        return false;
    }

    void ZHitmanUnlockDoor::Terminate() { m_pHitman->EnableControls(); } // PC 0x60E120

    ZHitmanBoxToElevator::ZHitmanBoxToElevator(uint32_t id)
        : ZHitmanAction(id), m_pAnimation(nullptr)
    {
    }

    const char* ZHitmanBoxToElevator::Name() const { return "ZHitmanBoxToElevator"; }

    // PC 0x60D310. Missing ItemPos deliberately leaves both outputs untouched.
    void ZHitmanBoxToElevator::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        if (m_pItem && m_pElevator)
        {
            if (auto* itemPosition = m_pElevator->FindGeom("ItemPos", nullptr))
            {
                Glacier::ZMat3x3 itemMatrix;
                Glacier::ZVector3 itemPoint, hitmanPoint{};
                itemPosition->GetRootTM(itemMatrix, itemPoint);
                m_pHitman->GetRootPoint(hitmanPoint);
                auto direction = itemMatrix.ZAxis(); // Native first stored row, not the X-axis.
                Glacier::vscalar(direction, -1.0f);
                Glacier::createmat(matrix, direction, nullptr);
                Glacier::vscalar(direction, 86.800003f);
                position = itemPoint + direction;
                position.y = hitmanPoint.y;
            }
        }
    }

    // PC 0x6141D0.
    bool ZHitmanBoxToElevator::Execute()
    {
        m_pHitman->DisableControls(false);
        RE_VERIFY_OFFSET(ZHitman3, m_bUseItemUBAnim, 0x1029);
        m_pHitman->m_bUseItemUBAnim = false;
        m_pItem = m_pHitman->GetRHandItem();
        if (!m_pItem)
            return false;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        CalculateDestination(matrix, position);
        ZASSERT(m_pHitman);
        const int frame = Glacier::Animation::instance->GetFrameFromMetaValue(m_pAnimation->m_MetaDataOffset, 18, nullptr);
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1);
        AddCallBack(static_cast<float>(frame), 1);
        m_pHitman->SetActiveAnimDestination(matrix, position, 10.0f);
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        return true;
    }

    // PC 0x60D230.
    bool ZHitmanBoxToElevator::CallBack()
    {
        m_pHitman->DetachItemFromRightHand(m_pItem);
        m_pItem->MakeDynamic(false);
        m_pItem->EnablePickup(true);
        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        m_pElevator->BaseGeom()->GetRootMat(matrix);
        m_pElevator->AttachGeom(m_pItem, true);
        Glacier::ZVector3 position{};
        if (auto* itemPosition = m_pElevator->FindGeom("ItemPos", nullptr))
            itemPosition->GetRootTM(matrix, position);
        m_pItem->SetRootTM(matrix, position);
        return true;
    }

    // PC 0x60D2E0.
    void ZHitmanBoxToElevator::Terminate()
    {
        m_pHitman->m_bUseItemUBAnim = true;
        m_pHitman->EnableControls();
        m_pHitman->OnFirstPersonModeForceThirdPersonModeLeave();
    }

    bool ZHitmanBoxToElevator::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    {
        return m_pBoneAnim == animation; // PC 0x60D020
    }
}
