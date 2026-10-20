#include <BloodMoney/Game/Actions/ZHitmanActionStealTape.h>

#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_pPickupItemLeft, 0x250);
    RE_VERIFY_OFFSET(ZHitman3, m_SoundDef, 0x20C);
    RE_VERIFY_OFFSET(ZHitman3, m_MaterialDef, 0x21C);
    RE_VERIFY_OFFSET(ZHitman3, m_Actions, 0x102C);
    RE_VERIFY_OFFSET(ZHitman3::Actions, m_bInjecting, 0x4);
    RE_VERIFY_OFFSET(ZHitman3::Actions, m_fInjectingTime, 0x8);
    RE_VERIFY_OFFSET(Glacier::ZSoundObject, m_fDelay, 0xE0);

    // PC 0x60D630; the base constructor binds the canonical game-data Hitman.
    ZHitmanActionStealTape::ZHitmanActionStealTape(uint32_t actionId)
        : ZHitmanAction(actionId), m_pTarget(nullptr), m_pAnimation(nullptr)
    {
    }

    // PC 0x60D660.
    bool ZHitmanActionStealTape::Execute()
    {
        ZASSERT(m_pTarget);
        m_pHitman->DisableControls(false);

        Glacier::ZMat3x3 matrix;
        Glacier::mreset(matrix);
        m_pTarget->BaseGeom()->GetRootMat(matrix);
        Glacier::ZMat3x3 rotation;
        Glacier::mrotaxis(rotation, 180.0f, 0.0f, 1.0f, 0.0f);
        Glacier::mmmul(matrix, rotation);

        Glacier::ZVector3 position(0.0f, 0.0f, -60.0f);
        m_pTarget->GetRootPoint(position);
        Glacier::ZVector3 hitmanPosition(0.0f);
        m_pHitman->GetRootPoint(hitmanPosition);
        position.y = hitmanPosition.y;

        m_pBoneAnim = m_pHitman->ActivateAnimSegment(m_pAnimation, 1, 90.0f, 135.0f, 1.0f);
        m_pHitman->SetActiveAnimDestination(matrix, position, 5.0f);
        m_pHitman->m_Actions.m_bInjecting = true;
        m_pHitman->m_Actions.m_fInjectingTime = 0.0f;

        Glacier::ZVector3 soundPosition(0.0f);
        const int soundIndex = m_pHitman->m_SoundDef.GetSoundFromEnumIndex(2);
        auto* base = m_pHitman->BaseGeom();
        auto* parent = base->ParentGroup();
        const auto soundRef = parent->AddSound3d(base->m_mMat, soundPosition,
            soundIndex, 0, m_pHitman->GetRef(), 0);
        if (auto* sound = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(soundRef))
            sound->SetDelay(1.0f);
        return true;
    }

    // PC 0x60D800.
    void ZHitmanActionStealTape::Terminate()
    {
        m_pHitman->EnableControls();
        m_pHitman->m_Actions.m_bInjecting = false;
        m_pHitman->m_Actions.m_fInjectingTime = 0.0f;
    }

    // PC 0x60D020, shared by actions whose animation lives at +0x08.
    bool ZHitmanActionStealTape::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    {
        return m_pBoneAnim == animation;
    }

    // PC 0x603340: a busy action returns its low id byte, not a success bool.
    uint8_t ZHitman3::StartActionStealTape(Glacier::ZGEOM* target)
    {
        const uint32_t currentAction = CurrentLnkActionId();
        if (currentAction)
            return static_cast<uint8_t>(currentAction);

        m_CurrentStatus &= 0x800u;
        if (m_CurrentStatus)
            ControlDrop(nullptr);

        auto* left = GetLHandItem();
        const float random = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        auto* animation = GetAnimHeaderFromVariation(m_pPickupItemLeft,
            static_cast<uint8_t>(m_iAnimVariationFlags), random);
        if (left && !EmptyLHand(false, false))
            return 0;

        auto* action = static_cast<ZHitmanActionStealTape*>(CreateLnkAction(ZHitmanActionStealTape::ActionId));
        ZASSERT(action);
        action->m_pTarget = target;
        action->m_pAnimation = animation;
        return static_cast<uint8_t>(RunLnkAction(action));
    }
}
