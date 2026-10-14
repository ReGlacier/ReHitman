#pragma once
#include <BloodMoney/Game/UI/ZSimpleDisplay.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>

namespace Glacier { class ZCHAROBJ; class ZWINPIC; }
namespace Hitman
{
    class ZWeaponDisplay : public ZSimpleDisplay
    {
    public:
        void UpdateWeaponBullets(int bullets, int spareBullets);
        void SetCurrentItem(EHM3ItemType itemType, bool largeSprite);
                void ClearWeapon(); // PC 0x66E970

        Glacier::ZREF m_rBulletInfo;
        Glacier::ZREF m_rBulletInfoOutline;
        Glacier::ZREF m_rItemFrameLarge;
        Glacier::ZCHAROBJ* m_pBulletInfoFront;
        Glacier::ZCHAROBJ* m_pBulletInfoOutline;
        Glacier::ZWINPIC* m_pItemFrameLarge;
        int32_t m_lNumBullets;
        int32_t m_lNumSpareBullets;
        bool m_bShowWeapon;
        bool m_bShowBulletInfo;
        RE_ADD_PADDING(2);
        float m_fUpgradeDisplayTime;
    };
    RE_VERIFY_SIZE(ZWeaponDisplay, 0xA8); // PC factory 0x670300, not PS2 0xA4
    RE_VERIFY_OFFSET(ZWeaponDisplay, m_pBulletInfoFront, 0x8C);
    RE_VERIFY_OFFSET(ZWeaponDisplay, m_pBulletInfoOutline, 0x90);
    RE_VERIFY_OFFSET(ZWeaponDisplay, m_lNumBullets, 0x98);
    RE_VERIFY_OFFSET(ZWeaponDisplay, m_lNumSpareBullets, 0x9C);
    RE_VERIFY_OFFSET(ZWeaponDisplay, m_bShowBulletInfo, 0xA1);
}
