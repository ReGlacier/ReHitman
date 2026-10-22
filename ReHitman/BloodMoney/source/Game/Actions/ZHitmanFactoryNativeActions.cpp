#include <BloodMoney/Game/Actions/ZHitmanFactoryNativeActions.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        const auto BoneCallback = static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(&Glacier::ZIKLNKOBJ::CallBackLnkActionBone);
        void Callback(Glacier::Animation::ActiveAnimation* animation, float frame)
        { animation->AddCallBack(frame, BoneCallback, 0, 0, 0); }
        void Injecting(ZHitman3* hitman, bool active)
        { hitman->m_Actions.m_bInjecting = active; hitman->m_Actions.m_fInjectingTime = 0.0f; }
        // PC 0x60C120 shared by pour-fluid and poison-bottle.
        void OffsetTarget(ZHitman3* hitman, Glacier::ZGEOM* target, Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
        {
            Glacier::ZMat3x3 targetMatrix;
            Glacier::ZVector3 targetPosition, hitmanPosition(0.0f);
            target->GetRootTM(targetMatrix, targetPosition);
            hitman->GetRootPoint(hitmanPosition);
            auto direction = targetMatrix.XAxis();
            Glacier::vscalar(direction, -1.0f);
            Glacier::createmat(matrix, direction, nullptr);
            Glacier::vscalar(direction, 45.0f);
            position = targetPosition + direction; position.y = hitmanPosition.y;
        }
    }
    // PC 0x60B340 / 0x2C.
    ZHitmanActionPlaceBomb::ZHitmanActionPlaceBomb(uint32_t id)
        : ZHitmanAction(id), m_pItem(nullptr), m_pAnimation(nullptr), m_pActionHitman(m_pHitman),
          m_pHitmanPosition(nullptr), m_pItemPosition(nullptr), m_iCallbackFrame(0), m_bMirror(false) {}
    bool ZHitmanActionPlaceBomb::Execute() // 0x612000
    {
        m_pActionHitman->DisableControls(false);
        auto* animation = m_pActionHitman->ActivateAnim(m_pAnimation, m_bMirror ? 32769 : 1);
        Callback(animation, static_cast<float>(m_iCallbackFrame));
        if (m_pHitmanPosition)
        {
            Glacier::ZVector3 position(0.0f); m_pHitmanPosition->GetRootPoint(position);
            m_pActionHitman->SetActiveAnimDestination(m_pHitmanPosition->Mat(), position, 20.0f);
        }
        return true;
    }
    bool ZHitmanActionPlaceBomb::CallBack() // 0x6120B0
    {
        ZASSERT(m_pItem);
        if (m_pActionHitman->GetRHandItem() == m_pItem) m_pActionHitman->SlipRHandItem();
        else m_pActionHitman->SlipLHandItem();
        m_pActionHitman->PerformDrop(m_pItem, false, false);
        m_pActionHitman->OnReleaseItemFromHands(m_pItem);
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game->m_LevelControl) game->m_LevelControl->OnBombPlaced(static_cast<ZHM3ItemBomb*>(m_pItem));
        if (game->m_OSD)
        { ZASSERT(m_pItem->IsDerivedFrom<Glacier::ZItem>()); game->m_OSD->ActionDropItem(m_pItem); }
        if (game->m_LevelControl) game->m_LevelControl->OnHitmanPlacedBomb();
        if (m_pItemPosition)
        {
            Glacier::ZVector3 position(0.0f); m_pItemPosition->GetRootPoint(position);
            m_pItem->SetRootTM(m_pItemPosition->Mat(), position);
        }
        m_pItem->EnablePickup(m_bEnablePickup);
        m_pItem = nullptr;
        return false;
    }
    void ZHitmanActionPlaceBomb::Terminate() // 0x60B390 -> shared tail 0x5ED9F0
    {
        m_pActionHitman->EnableControls();
        if (m_pActionHitman->GetLHandWeapon() && !m_pActionHitman->GetRHandItem() && m_pActionHitman->bSwapBack)
        {
            ZASSERT(m_pActionHitman->m_pActionDispatcher);
            if (!m_pActionHitman->CheckActionQueueForId(11)) m_pActionHitman->AddAction(11, 0);
        }
        m_pActionHitman->bSwapBack = false;
    }

    ZHitmanDropWeight::ZHitmanDropWeight(uint32_t id) // 0x60B980
        : ZHitmanAction(id), m_pAnimation(nullptr), m_pTarget(nullptr), m_pItem(nullptr), m_iStep(0) {}
    const char* ZHitmanDropWeight::Name() const { return "ZHitmanDropWeight"; }
    void ZHitmanDropWeight::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position) // 0x60BA50
    {
        Glacier::ZVector3 target(0.0f), hitmanPosition(0.0f);
        m_pTarget->GetRootPoint(target); position = target; position.z -= 168.0f;
        m_pHitman->GetRootPoint(hitmanPosition);
        auto direction = target - hitmanPosition;
        Glacier::vnorm(direction); Glacier::vscalar(direction, -1.0f);
        Glacier::createmat(matrix, direction, nullptr);
        // PC mrot 0x4371C0 applies vrot 0x437080 to each row; only Y is nonzero here.
        const float sine = std::sin(0.27925268f), cosine = std::cos(0.27925268f);
        for (auto* row : {&matrix.ZAxis(), &matrix.YAxis(), &matrix.XAxis()})
        {
            const float x = row->x, z = row->z;
            row->z = z * cosine - sine * x;
            row->x = z * sine + cosine * x;
        }
    }
    bool ZHitmanDropWeight::Execute() // 0x612E90
    {
        m_pHitman->DisableControls(false); m_pHitman->DisableCollision();
        Glacier::ZMat3x3 matrix; Glacier::ZVector3 position;
        CalculateDestination(matrix, position);
        auto* animation = m_pHitman->ActivateAnim(m_pAnimation, 1);
        Callback(animation, 15.0f); Callback(animation, 125.0f);
        m_pHitman->SetActiveAnimDestination(matrix, position, 1.0f);
        Injecting(m_pHitman, true); m_iStep = 0;
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        return true;
    }
    bool ZHitmanDropWeight::CallBack() // 0x60B9D0
    {
        if (!m_iStep) { m_pHitman->AttachRHandItem(m_pItem->GetRef()); ++m_iStep; return true; }
        m_pHitman->DetachItemFromRightHand(m_pItem); m_pHitman->AttachRHandItem(0);
        m_pHitman->EnableControls(); m_pHitman->EnableCollision();
        return false;
    }
    void ZHitmanDropWeight::Terminate() // 0x60BA30
    { Injecting(m_pHitman, false); m_pHitman->OnFirstPersonModeForceThirdPersonModeLeave(); }

    ZHitmanActionPourFluidOverDevice::ZHitmanActionPourFluidOverDevice(uint32_t id) // 0x60C0F0
        : ZHitmanAction(id), m_pAnimation(nullptr), m_pTarget(nullptr) {}
    void ZHitmanActionPourFluidOverDevice::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    { OffsetTarget(m_pHitman, m_pTarget, matrix, position); }
    bool ZHitmanActionPourFluidOverDevice::Execute() // 0x613670
    {
        ZASSERT(m_pAnimation); ZASSERT(m_pDevice); ZASSERT(m_pTarget);
        m_pHitman->DisableControls(false);
        Glacier::ZMat3x3 matrix; Glacier::ZVector3 position; CalculateDestination(matrix, position);
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 32769); ZASSERT(m_pBoneAnim);
        m_pHitman->SetActiveAnimDestination(matrix, position, 5.0f); return true;
    }
    void ZHitmanActionPourFluidOverDevice::Terminate() { m_pHitman->EnableControls(); }
    bool ZHitmanActionPourFluidOverDevice::AnimEnd(Glacier::Animation::ActiveAnimation* animation) { return m_pBoneAnim == animation; }

    ZHitmanActionKnockOnDoor::ZHitmanActionKnockOnDoor(uint32_t id) // 0x60C1C0
        : ZHitmanAction(id), m_pAnimation(nullptr), m_pTarget(nullptr) {}
    const char* ZHitmanActionKnockOnDoor::Name() const { return "ZHitmanActionKnockOnDoor"; }
    void ZHitmanActionKnockOnDoor::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position) // 0x60C200
    {
        Glacier::ZMat3x3 targetMatrix; Glacier::ZVector3 targetPosition, hitmanPosition(0.0f);
        m_pTarget->GetRootTM(targetMatrix, targetPosition); m_pHitman->GetRootPoint(hitmanPosition);
        const auto direction = targetMatrix.XAxis(); Glacier::createmat(matrix, direction, nullptr);
        position = targetPosition + direction; position.y = hitmanPosition.y;
    }
    bool ZHitmanActionKnockOnDoor::Execute() // 0x6136F0
    {
        ZASSERT(m_pAnimation); ZASSERT(m_pTarget); m_pHitman->DisableControls(false);
        Glacier::ZMat3x3 matrix; Glacier::ZVector3 position; CalculateDestination(matrix, position);
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1); ZASSERT(m_pBoneAnim);
        m_pHitman->SetActiveAnimDestination(matrix, position, 25.0f); return true;
    }
    void ZHitmanActionKnockOnDoor::Terminate() { m_pHitman->EnableControls(); }
    bool ZHitmanActionKnockOnDoor::AnimEnd(Glacier::Animation::ActiveAnimation* animation) { return m_pBoneAnim == animation; }

    ZHitmanUsePhone::ZHitmanUsePhone(ZHitman3* hitman) // 0x60C6A0
        : ZHitmanAction(0x10000034u), m_pAnimation(nullptr), m_lState(0), m_pActionHitman(hitman) {}
    bool ZHitmanUsePhone::Execute() // 0x60C6E0
    {
        ZASSERT(m_pAnimation); m_pActionHitman->DisableControls(false); m_pActionHitman->DisableCollision();
        if (m_pActionHitman->GetRHandItem() == m_pItem)
        { m_pReceiver->SendCommand(2173, nullptr, nullptr); m_pBoneAnim = m_pActionHitman->ActivateAnim(m_pAnimation, 1); }
        return true;
    }
    bool ZHitmanUsePhone::CallBack() { return false; } // native slot 3, 0x69D5C0
    void ZHitmanUsePhone::Terminate() // 0x60C740
    { m_pActionHitman->EnableCollision(); m_pActionHitman->EnableControls(); }
    bool ZHitmanUsePhone::AnimEnd(Glacier::Animation::ActiveAnimation* animation) { return m_pBoneAnim == animation; }

    ZHitmanOpenGas::ZHitmanOpenGas(uint32_t id) // 0x60C760
        : ZHitmanAction(id), m_pAnimation(nullptr), m_pTarget(nullptr), m_pReceiver(nullptr), m_Message(0), m_rSound(0), m_bActivateSound(false) {}
    const char* ZHitmanOpenGas::Name() const { return "ZHitmanOpenGas"; }
    void ZHitmanOpenGas::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position) // 0x60C860
    {
        Glacier::ZVector3 target(0.0f), hitmanPosition; Glacier::ZMat3x3 hitmanMatrix;
        m_pTarget->GetRootPoint(target); m_pHitman->GetRootTM(hitmanMatrix, hitmanPosition); target.y = hitmanPosition.y;
        auto direction = hitmanPosition - target; Glacier::vnorm(direction); Glacier::createmat(matrix, direction, nullptr);
        position = direction; Glacier::vscalar(position, 63.0f); position = position + target; position.y = hitmanPosition.y;
        Glacier::ZVector3 side; const Glacier::ZVector3 up(0.0f, 1.0f, 0.0f);
        Glacier::vcross(side, direction, up); Glacier::vnorm(side); Glacier::vscalar(side, -5.0f); position = position + side;
    }
    bool ZHitmanOpenGas::Execute() // 0x613E20
    {
        ZASSERT(m_pAnimation); ZASSERT(m_pTarget); ZASSERT(m_pReceiver); ZASSERT(m_Message);
        m_pHitman->DisableControls(false); Glacier::ZMat3x3 matrix; Glacier::ZVector3 position; CalculateDestination(matrix, position);
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1); ZASSERT(m_pBoneAnim);
        m_pHitman->SetActiveAnimDestination(matrix, position, 5.0f); Injecting(m_pHitman, true);
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter(); return true;
    }
    void ZHitmanOpenGas::Terminate() // 0x60C7B0
    {
        if (m_rSound)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(m_rSound);
            geom->SendCommand(Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(m_bActivateSound ? "ActivateSound" : "DeactivateSound", 0, __FILE__, __LINE__), nullptr, nullptr);
        }
        m_pReceiver->SendCommand(m_Message, nullptr, nullptr); Injecting(m_pHitman, false);
        m_pHitman->EnableControls(); m_pHitman->OnFirstPersonModeForceThirdPersonModeLeave();
    }
    bool ZHitmanOpenGas::AnimEnd(Glacier::Animation::ActiveAnimation* animation) { return m_pBoneAnim == animation; }

    ZHitmanPutDownBurgers::ZHitmanPutDownBurgers(uint32_t id) : ZHitmanAction(id), m_pAnimation(nullptr) {} // 0x60DA00
    void ZHitmanPutDownBurgers::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position) // 0x60DA30
    {
        Glacier::ZMat3x3 targetMatrix; Glacier::ZVector3 targetPosition, hitmanPosition(0.0f);
        m_pTarget->GetRootTM(targetMatrix, targetPosition); m_pHitman->GetRootPoint(hitmanPosition);
        auto direction = targetPosition - hitmanPosition; Glacier::vnorm(direction);
        auto forward = targetMatrix.XAxis(); if (Glacier::vdot(direction, forward) >= 0.0f) Glacier::vscalar(forward, -1.0f);
        Glacier::createmat(matrix, forward, nullptr); Glacier::vscalar(forward, 59.0f);
        position = targetPosition + forward; position.y = hitmanPosition.y;
    }
    bool ZHitmanPutDownBurgers::Execute() // 0x614580
    {
        m_pHitman->DisableControls(false); m_fOldMoveWeight = m_pHitman->GetMovePoolWeight(); m_pHitman->SetMovePoolWeight(2.0f);
        m_pHitman->m_bUseItemUBAnim = false; m_pItem = m_pHitman->GetLHandItem(); if (!m_pItem) return false;
        Glacier::ZMat3x3 matrix; Glacier::ZVector3 position; CalculateDestination(matrix, position);
        ZASSERT(m_pHitman); const float frame = static_cast<float>(Glacier::Animation::instance->GetFrameFromMetaValue(m_pAnimation->m_MetaDataOffset, 18, nullptr));
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1); m_pHitman->SetActiveAnimDestination(matrix, position, 5.0f);
        Callback(m_pBoneAnim, frame); return true;
    }
    bool ZHitmanPutDownBurgers::CallBack() // 0x60DB20
    {
        m_pHitman->DetachItemFromLeftHand(m_pItem); Glacier::ZVector3 position(0.0f); m_pTarget->GetRootPoint(position);
        m_pItem->SetRootTM(m_pTarget->Mat(), position); return true;
    }
    void ZHitmanPutDownBurgers::Terminate() // 0x60DB90
    { m_pHitman->m_bUseItemUBAnim = true; m_pHitman->SetMovePoolWeight(m_fOldMoveWeight); m_pHitman->EnableControls(); }
    bool ZHitmanPutDownBurgers::AnimEnd(Glacier::Animation::ActiveAnimation* animation) { return m_pBoneAnim == animation; }

    ZHitmanActionPoisonBottle::ZHitmanActionPoisonBottle(uint32_t id) : ZHitmanAction(id), m_pAnimation(nullptr), m_pTarget(nullptr) {} // 0x60E0F0
    void ZHitmanActionPoisonBottle::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position) { OffsetTarget(m_pHitman, m_pTarget, matrix, position); }
    bool ZHitmanActionPoisonBottle::Execute() // 0x614930
    {
        ZASSERT(m_pAnimation); ZASSERT(m_pTarget); m_pHitman->DisableControls(false);
        Glacier::ZMat3x3 matrix; Glacier::ZVector3 position; CalculateDestination(matrix, position);
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 32769); ZASSERT(m_pBoneAnim);
        m_pHitman->SetActiveAnimDestination(matrix, position, 5.0f); return true;
    }
    void ZHitmanActionPoisonBottle::Terminate() { m_pHitman->EnableControls(); }
    bool ZHitmanActionPoisonBottle::AnimEnd(Glacier::Animation::ActiveAnimation* animation) { return m_pBoneAnim == animation; }
}
