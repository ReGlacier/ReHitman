#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZGraphic.h>

namespace Hitman
{
    class ZFadeGraphic : public Glacier::ZGraphic
    {
    public:
        ZFadeGraphic();

        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;
        void Update(bool bForce) override;
        Glacier::ZGUIElementLink Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager,
            Glacier::ZWINGROUP* pGroup) override;

        float m_fFadeUpTime; // +0x84
        float m_fOnScreenTime; // +0x88
        float m_fFadeDownTime; // +0x8C
        float m_fElapsedTime; // +0x90
    };

    RE_VERIFY_SIZE(ZFadeGraphic, 0x94);
    RE_VERIFY_OFFSET(ZFadeGraphic, m_fFadeUpTime, 0x84);
    RE_VERIFY_OFFSET(ZFadeGraphic, m_fOnScreenTime, 0x88);
    RE_VERIFY_OFFSET(ZFadeGraphic, m_fFadeDownTime, 0x8C);
    RE_VERIFY_OFFSET(ZFadeGraphic, m_fElapsedTime, 0x90);
}
