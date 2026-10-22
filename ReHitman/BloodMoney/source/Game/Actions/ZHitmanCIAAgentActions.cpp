#include <BloodMoney/Game/Actions/ZHitmanFactoryNativeActions.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        const auto BoneCallback = static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(&Glacier::ZIKLNKOBJ::CallBackLnkActionBone);
        // PC 0x612DD0 shared by the two CIA-agent action layouts.
        void FindHeartAttackSyringe(ZHitman3* hitman, Glacier::ZItem*& syringe)
        {
            syringe = nullptr;
            if (auto* inventory = hitman->m_pInventory)
            {
                Glacier::RefRun run{}; inventory->RunInitNxtRef(&run);
                while (auto* reference = inventory->RunNxtRefPtr(&run))
                {
                    auto* geom = Glacier::ZGEOM::RefToPtr(*reference);
                    if (!geom || !geom->IsDerivedFrom<ZHM3ItemWeapon>()) continue;
                    auto* item = static_cast<ZHM3ItemWeapon*>(geom);
                    if (auto* itemTemplate = item->GetItemTemplate())
                        if (Glacier::cstrcmp(itemTemplate->Name(), "CC_Syringe_HeartAttack_01")) syringe = item;
                }
            }
            ZASSERT(syringe);
        }
        void FinishSyringe(ZHitman3* hitman, Glacier::ZItem* syringe)
        {
            if (!syringe) return;
            hitman->DetachItemFromRightHand(syringe);
            hitman->AddItemToInventory(syringe->GetRef());
            syringe->SetState(Glacier::IS_HIDE, nullptr);
        }
        void SetInjecting(ZHitman3* hitman, bool active)
        { hitman->m_Actions.m_bInjecting = active; hitman->m_Actions.m_fInjectingTime = 0.0f; }
    }
    ZHitmanSedateCIAAgent::ZHitmanSedateCIAAgent(uint32_t id) // 0x60B3B0
        : ZHitmanAction(id), m_pAnimation(nullptr), m_pActor(nullptr), m_pSyringe(nullptr) {}
    const char* ZHitmanSedateCIAAgent::Name() const { return "ZHitmanSedateCIAAgent"; }
    bool ZHitmanSedateCIAAgent::CallBack() { return false; } // native 0x69D5C0
    void ZHitmanSedateCIAAgent::FindSyringe() { FindHeartAttackSyringe(m_pHitman, m_pSyringe); }
    void ZHitmanSedateCIAAgent::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position) // 0x60B480
    {
        m_pHitman->GetRootTM(matrix, position);
        if (!m_pActor) return;
        Glacier::ZMat3x3 actorMatrix; Glacier::ZVector3 actorPosition;
        m_pActor->GetRootTM(actorMatrix, actorPosition);
        position = Glacier::ZVector3(17.0f, 0.0f, -82.0f); m_pActor->GetRootPoint(position);
        matrix.YAxis() = Glacier::ZVector3(0.0f, 1.0f, 0.0f);
        matrix.XAxis() = actorPosition - position; Glacier::vnorm(matrix.XAxis()); Glacier::vscalar(matrix.XAxis(), -1.0f);
        Glacier::vcross(matrix.ZAxis(), matrix.YAxis(), matrix.XAxis()); Glacier::vnorm(matrix.ZAxis());
    }
    bool ZHitmanSedateCIAAgent::Execute() // 0x614C30
    {
        m_pHitman->DisableControls(false); m_pHitman->DisableCollision();
        if (!m_pSyringe) FindSyringe();
        auto* animation = m_pHitman->ActivateAnim(m_pAnimation, 1);
        animation->AddCallBack(280.0f, BoneCallback, 0, 0, 0);
        if (m_pSyringe) { m_pHitman->AttachItemToRightHand(m_pSyringe); m_pSyringe->SetState(Glacier::IS_SHOW, nullptr); }
        Glacier::ZMat3x3 matrix; Glacier::ZVector3 position; CalculateDestination(matrix, position);
        m_pHitman->SetActiveAnimDestination(matrix, position, 10.0f);
        m_pActor->SendCommand(0x89E, nullptr, nullptr);
        SetInjecting(m_pHitman, true); m_pHitman->SetMovePoolWeight(0.0f); m_pActor->SetMovePoolWeigh(0.0f);
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter(); return true;
    }
    void ZHitmanSedateCIAAgent::Terminate() // 0x60B400
    {
        FinishSyringe(m_pHitman, m_pSyringe); SetInjecting(m_pHitman, false);
        m_pHitman->EnableControls(); m_pHitman->EnableCollision(); m_pHitman->SetMovePoolWeight(1.0f);
        m_pHitman->OnFirstPersonModeForceThirdPersonModeLeave();
    }
    ZHitmanReviveCIAAgent::ZHitmanReviveCIAAgent(uint32_t id) // 0x60B7D0
        : ZHitmanAction(id), m_pAnimation(nullptr), m_pActor(nullptr), m_pSyringe(nullptr) {}
    const char* ZHitmanReviveCIAAgent::Name() const { return "ZHitmanReviveCIAAgent"; }
    bool ZHitmanReviveCIAAgent::CallBack() { return false; } // native 0x69D5C0
    void ZHitmanReviveCIAAgent::FindSyringe() { FindHeartAttackSyringe(m_pHitman, m_pSyringe); }
    void ZHitmanReviveCIAAgent::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position) // 0x60B8B0
    {
        if (!m_pActor) return;
        Glacier::ZMat3x3 actorMatrix; Glacier::ZVector3 actorPosition, unusedPosition;
        m_pHitman->GetRootTM(matrix, unusedPosition); m_pActor->GetRootTM(actorMatrix, actorPosition);
        position = Glacier::ZVector3(70.0f, 0.0f, 40.0f); m_pActor->GetRootPoint(position);
        auto direction = actorPosition - position; Glacier::vnorm(direction); Glacier::vscalar(direction, -1.0f);
        Glacier::createmat(matrix, direction, nullptr);
    }
    bool ZHitmanReviveCIAAgent::Execute() // 0x614D40
    {
        m_pHitman->DisableControls(false); m_pHitman->DisableCollision();
        if (!m_pSyringe) FindSyringe();
        auto* animation = m_pHitman->ActivateAnim(m_pAnimation, 1);
        animation->AddCallBack(210.0f, BoneCallback, 0, 0, 0);
        if (m_pSyringe) { m_pHitman->AttachItemToRightHand(m_pSyringe); m_pSyringe->SetState(Glacier::IS_SHOW, nullptr); }
        Glacier::ZMat3x3 matrix; Glacier::ZVector3 position; CalculateDestination(matrix, position);
        m_pHitman->SetActiveAnimDestination(matrix, position, 10.0f);
        m_pActor->SendCommand(0x8A2, nullptr, nullptr);
        SetInjecting(m_pHitman, true); m_pActor->SetMovePoolWeigh(0.0f); m_pHitman->SetMovePoolWeight(0.0f);
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter(); return true;
    }
    void ZHitmanReviveCIAAgent::Terminate() // 0x60B820
    {
        FinishSyringe(m_pHitman, m_pSyringe); SetInjecting(m_pHitman, false);
        m_pHitman->EnableControls(); m_pHitman->EnableCollision(); m_pActor->SetMovePoolWeigh(1.0f); m_pHitman->SetMovePoolWeight(1.0f);
        m_pHitman->OnFirstPersonModeForceThirdPersonModeLeave();
    }
}
