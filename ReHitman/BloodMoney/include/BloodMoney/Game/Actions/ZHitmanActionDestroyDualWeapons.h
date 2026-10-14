#pragma once

#include <BloodMoney/Game/Actions/ZHitmanAction.h>

namespace Hitman
{
    class ZHM3ItemTemplateWeapon;

    class ZHitmanActionDestroyDualWeapons : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionDestroyDualWeapons(ZHitman3* hitman);
        bool Execute() override;
        const char* Name() const override;
        void SetWeaponTemplate(ZHM3ItemTemplateWeapon* weaponTemplate) { m_pWeaponTemplate = weaponTemplate; }

        ZHM3ItemTemplateWeapon* m_pWeaponTemplate;
        ZHitman3* m_pDestroyHitman;
        bool m_bKeepRight;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZHitmanActionDestroyDualWeapons, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionDestroyDualWeapons, m_pWeaponTemplate, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionDestroyDualWeapons, m_pDestroyHitman, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionDestroyDualWeapons, m_bKeepRight, 0x18);
}
