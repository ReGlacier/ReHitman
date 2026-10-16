#include <BloodMoney/Game/Actions/ZHitmanActionPlayAnim.h>
#include <BloodMoney/Game/Actions/ZHitmanUseComputer.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_bDisableMovement, 0x788);

    ZHitmanActionPlayAnim::ZHitmanActionPlayAnim(ZHitman3* hitman)
        : Glacier::ZLnkAction(0x10000028u), m_pHitman(hitman),
          m_pAnimation(nullptr), m_iStartTime(0), m_iAnimationFlags(0)
    {
        ZASSERT(hitman);
    }

    bool ZHitmanActionPlayAnim::Execute()
    {
        ZASSERT(m_pAnimation);
        m_pHitman->m_bDisableMovement = true;
        m_pHitman->ActivateAnimSegment(m_pAnimation, m_iAnimationFlags | 1, 0.0f,
            static_cast<float>(m_pAnimation->m_Frames - 1), 1.0f);
        m_iStartTime = Glacier::g_pSysInterface->FrameTime.secs;
        return true;
    }

    bool ZHitmanActionPlayAnim::Update()
    {
        const double elapsed = static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs - m_iStartTime) / 1024.0;
        const double duration = static_cast<double>(static_cast<uint32_t>(m_pAnimation->m_Frames - 1)) *
            Glacier::Animation::Header::TIME_SCALE;
        if (elapsed / duration < 1.0)
            return true;
        m_pHitman->m_bDisableMovement = false;
        return false;
    }

    const char* ZHitmanActionPlayAnim::Name() const
    {
        return "ZHitmanActionPlayAnim";
    }

    ZHitmanUseComputer::ZHitmanUseComputer(uint32_t actionId)
        : ZHitmanAction(actionId), m_pAnimation(nullptr), m_pComputer(nullptr), m_bFullAnimation(true)
    {
    }

    void ZHitmanUseComputer::CalculatePosition(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        Glacier::ZMat3x3 computerMatrix;
        Glacier::ZVector3 computerPosition;
        Glacier::ZVector3 hitmanPosition{};
        m_pComputer->GetRootTM(computerMatrix, computerPosition);
        m_pHitman->GetRootPoint(hitmanPosition);
        auto direction = computerMatrix.ZAxis();
        Glacier::vneg(direction);
        Glacier::createmat(matrix, direction, nullptr);
        Glacier::vscalar(direction, 45.0f);
        position = computerPosition + direction;
        position.y = hitmanPosition.y;
    }

    bool ZHitmanUseComputer::Execute()
    {
        ZASSERT(m_pAnimation);
        ZASSERT(m_pComputer);
        m_pHitman->DisableControls(false);
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        CalculatePosition(matrix, position);
        const float last = m_bFullAnimation ? static_cast<float>(m_pAnimation->m_Frames - 1) : 69.0f;
        m_pBoneAnim = m_pHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f, last, 1.0f);
        ZASSERT(m_pBoneAnim);
        m_pHitman->SetActiveAnimDestination(matrix.data, position.Get(), 5.0f);
        return true;
    }

    void ZHitmanUseComputer::Terminate()
    {
        m_pHitman->EnableControls();
    }

    bool ZHitmanUseComputer::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    {
        return m_pBoneAnim == animation;
    }

    // PC 0x601EA0.
    bool ZHitman3::StartActionUseComputer(Glacier::ZGEOM* computer, bool fullAnimation)
    {
        const auto currentAction = CurrentLnkActionId();
        if (currentAction)
            return static_cast<uint8_t>(currentAction) != 0;
        if (GetLHandItem() && !EmptyLHand(false, false))
            return false;
        if (GetRHandItem() && !EmptyRHand(false))
            return false;
        ZASSERT(computer);
        auto* action = static_cast<ZHitmanUseComputer*>(CreateLnkAction(0x10000036u));
        ZASSERT(action);
        action->m_pComputer = computer;
        action->m_pAnimation = m_pLaptopAnim;
        action->m_bFullAnimation = fullAnimation;
        return RunLnkAction(action);
    }

    // PC 0x5EE650: direct allocation, not a CreateLnkAction factory case.
    bool ZHitman3::StartActionPlayAnim(Glacier::Animation::Header* animation, int flags)
    {
        auto* action = ZUniMemory::New<ZHitmanActionPlayAnim>(this);
        action->m_pAnimation = animation;
        action->m_iAnimationFlags = flags;
        return RunLnkAction(action);
    }
}
