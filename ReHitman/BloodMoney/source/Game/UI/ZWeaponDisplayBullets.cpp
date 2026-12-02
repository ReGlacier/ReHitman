#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/ZSTL/zstring.h>

namespace Hitman
{
    void ZWeaponDisplay::UpdateWeaponBullets(int bullets, int spareBullets)
    {
        m_bShowBulletInfo = true;
        if (m_lNumBullets == bullets && m_lNumSpareBullets == spareBullets) return;
        Glacier::zstring text;
        text.format("%d/%d", bullets, spareBullets);
        m_pBulletInfoFront->SetText(text.c_str());
        m_pBulletInfoOutline->SetText(text.c_str());
        m_lNumBullets = bullets;
        m_lNumSpareBullets = spareBullets;
    }
}
