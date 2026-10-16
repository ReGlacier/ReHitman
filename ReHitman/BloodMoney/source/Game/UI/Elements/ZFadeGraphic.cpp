#include <BloodMoney/Game/UI/Elements/ZFadeGraphic.h>

#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    ZFadeGraphic::ZFadeGraphic()
        : m_fFadeUpTime(3.0f)
        , m_fOnScreenTime(2.0f)
        , m_fFadeDownTime(3.0f)
        , m_fElapsedTime(0.0f)
    {
    }

    void ZFadeGraphic::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        ZGraphic::readParams(ppParams, pElems);
        Glacier::GuiOption::readInt2(m_fFadeUpTime, ppParams, "FadeUpTime");
        Glacier::GuiOption::readInt2(m_fOnScreenTime, ppParams, "OnScreenTime");
        Glacier::GuiOption::readInt2(m_fFadeDownTime, ppParams, "FadeDownTime");
    }

    Glacier::ZGUIElementLink ZFadeGraphic::Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager,
        Glacier::ZWINGROUP* pGroup)
    {
        const auto link = ZGraphic::Setup(pfPos, pResourceManager, pGroup);
        Fade(m_pGraphicGroup, 0);
        m_fElapsedTime = 0.0f;
        return link;
    }

    void ZFadeGraphic::Update(bool)
    {
        uint8_t alpha = 254;
        if (m_fElapsedTime < m_fFadeUpTime)
        {
            alpha = static_cast<uint8_t>(m_fElapsedTime / m_fFadeUpTime * 254.0);
        }
        else
        {
            if (m_fOnScreenTime < 0.0f)
                return;

            const float fadeDownStart = m_fFadeUpTime + m_fOnScreenTime;
            if (m_fElapsedTime > fadeDownStart
                && m_fFadeDownTime + m_fFadeUpTime + m_fOnScreenTime > m_fElapsedTime)
            {
                alpha = static_cast<uint8_t>((1.0 - (m_fElapsedTime - fadeDownStart) / m_fFadeDownTime) * 254.0);
            }
            if (m_fFadeDownTime + m_fFadeUpTime + m_fOnScreenTime < m_fElapsedTime)
                alpha = 0;
        }

        Fade(m_pGraphicGroup, alpha);
        m_fElapsedTime += Glacier::g_pSysInterface->m_fActualTimeDelta;
    }
}
