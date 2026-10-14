#include <BloodMoney/Game/Actions/ZHitmanAction.h>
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
}
