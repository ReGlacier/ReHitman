#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/UI/ZActionMenu.h>
#include <BloodMoney/Game/UI/ZDropDisplay.h>
#include <BloodMoney/Engine/ZHM3CameraClass.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cstdint>

namespace Hitman
{
    void ZOSD::UpdateSubtitles()
    {
        if (!m_bSubtitlesActive)
            return;
        auto* system = Glacier::g_pSysInterface;
        if (m_fSubtitleDuration > 0.0f &&
            static_cast<int32_t>(system->m_fActualTime.secs -
                static_cast<int64_t>(static_cast<double>(m_fSubtitleStartTime) * 1024.0)) >
            static_cast<int32_t>(static_cast<int64_t>(static_cast<double>(m_fSubtitleDuration) * 1024.0)) &&
            m_bSubtitleAutoClear)
            ClearSubtitle();
        if (m_fSubtitleFade == 1.0f)
            return;
        const double step = static_cast<double>(system->m_fActualTimeDelta) * 15.0;
        if (m_bSubtitleFadingIn)
        {
            const double fade = m_fSubtitleFade + step;
            m_fSubtitleFade = static_cast<float>(fade);
            if (fade >= 1.0)
            {
                m_bSubtitleFadingIn = false;
                m_fSubtitleFade = 1.0f;
            }
        }
        else
        {
            const double fade = m_fSubtitleFade - step;
            m_fSubtitleFade = static_cast<float>(fade);
            if (fade <= 0.0)
            {
                m_fSubtitleFade = 0.0f;
                m_pSubtitles->Clear();
                m_pSubtitleOutline->Clear();
                m_bSubtitlesActive = false;
            }
        }
        const auto alpha = static_cast<uint8_t>(static_cast<int64_t>(static_cast<double>(m_fSubtitleFade) * 254.0));
        m_pSubtitles->SetAlpha(alpha);
        m_pSubtitleOutline->SetAlpha(alpha);
    }

    void ZOSD::ClassFrameUpdate()
    {
        UpdateSubtitles();
        UpdateTension();
        UpdateCompass();
        UpdateCrosshair();
        UpdateDisguiseBar();
        UpdateVisibilityBar();
        if (m_bRefreshActionPrompts)
        {
            m_bRefreshActionPrompts = false;
            m_pActionMenu->UpdateButtonSymbols();
            m_pPickupMenu->UpdateButtonSymbols();
            m_pDropDisplay->UpdateButtonSymbols();
        }
    }

    void ZOSD::UpdateDisguiseBar()
    {
        double disguise = m_fDisplayedTension;
        if (m_bDisguiseTensionCapped && !(disguise < 60.0))
            disguise = 60.0;
        if (!(disguise > m_fDisplayedDisguise))
            disguise = m_fDisplayedDisguise;
        m_fDisplayedDisguise = static_cast<float>(disguise);
        if (!(m_fTargetDisguise > 1.0f))
            m_fTargetDisguise = 0.0f;
        else
            m_fTargetDisguise *= 0.99800003f;
        if (std::fabs(disguise - m_fTargetDisguise) < 0.5)
            return;

        // PC 0x66025C..0x6602F8: FSTSW branches compare the live x87 value, not a stale flag.
        if (disguise < m_fTargetDisguise)
        {
            disguise += 0.5;
            if (disguise > 100.0)
                disguise = 100.0;
            m_fDisplayedDisguise = static_cast<float>(disguise);
            if (disguise > m_fTargetDisguise)
                m_fDisplayedDisguise = m_fTargetDisguise;
        }
        else if (disguise > m_fTargetDisguise)
        {
            disguise -= 0.5;
            if (!(disguise >= 0.0))
                disguise = 0.0;
            m_fDisplayedDisguise = static_cast<float>(disguise);
            if (disguise < m_fTargetDisguise)
                m_fDisplayedDisguise = m_fTargetDisguise;
        }
        uint32_t color = 0xFF00AE09u;
        if (m_fDisplayedDisguise > 75.0f)
            color = 0xFFDA0000u;
        else if (m_fDisplayedDisguise > 50.0f)
            color = 0xFFE9C616u;
        for (auto& vertexColor : m_DisguiseSpriteArray.pSpritesRaw->lColor)
            vertexColor = color;
    }

    void ZOSD::UpdateVisibilityBar()
    {
        if (!(m_fTargetVisibility > 1.0f))
            m_fTargetVisibility = 0.0f;
        else
            m_fTargetVisibility *= 0.99000001f;
        if (std::fabs(static_cast<double>(m_fDisplayedVisibility) - m_fTargetVisibility) < 2.0)
            return;
        if (m_fDisplayedVisibility < m_fTargetVisibility)
        {
            const double visibility = static_cast<double>(m_fDisplayedVisibility) + 2.0;
            m_fDisplayedVisibility = static_cast<float>(visibility <= 100.0 ? visibility : 100.0);
        }
        else if (m_fDisplayedVisibility > m_fTargetVisibility)
        {
            const double visibility = static_cast<double>(m_fDisplayedVisibility) - 2.0;
            m_fDisplayedVisibility = static_cast<float>(visibility >= 0.0 ? visibility : 0.0);
        }
    }

    void ZOSD::UpdateCrosshair()
    {
        auto* camera = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pMainCamera;
        ZASSERT(camera);
        const auto* viewport = camera->m_vViewPort;
        m_vCrosshairPosition.x = static_cast<float>(static_cast<double>(viewport[2] - viewport[0]) * 0.5 + viewport[0] - 16.0);
        m_vCrosshairPosition.y = static_cast<float>(static_cast<double>(viewport[3] - viewport[1]) * 0.5 + viewport[1] + 16.0);
        m_vCrosshairPosition.z = 0.0f;
    }

    void ZOSD::UpdateCompass()
    {
        Glacier::ZMat3x3 transform;
        Glacier::ZVector3 position;
        m_pCompassCamera->GetRootTM(transform, position);
        Glacier::ZVector3 direction(-transform.data[6], 0.0f, -transform.data[8]);
        Glacier::vnorm(direction.Get());
        const double angle = std::acos(static_cast<double>(direction.x)) * 0.31830987f;
        // PC 0x661A69 compares Z to zero before loading X for acos.
        m_fCompassTextureOffset = static_cast<float>(direction.z > 0.0f ? 1.0 - angle : angle);
        const float pixelOffset = static_cast<float>(static_cast<double>(m_fCompassTextureOffset) * 64.0);
        const int scroll = static_cast<int32_t>(static_cast<int64_t>(
            static_cast<double>(pixelOffset) + (direction.z > 0.0f ? 64.0 : 0.0)));
        m_fCompassTextureOffset = static_cast<float>(static_cast<int32_t>(static_cast<int64_t>(pixelOffset)) * 0.015625);
        m_CompassSprite.uv[0] = m_CompassSprite.uv[6] = m_fCompassTextureOffset;
        m_CompassSprite.uv[2] = m_CompassSprite.uv[4] = static_cast<float>(static_cast<double>(m_fCompassTextureOffset) + 1.015625);
        for (int index = 0; index < 4; ++index)
        {
            if (!m_apCompassLabels[index])
                continue;
            auto& labelPosition = m_avCompassLabelPositions[index];
            labelPosition.x = static_cast<float>(index * 32.0 - scroll + m_fCompassCenterX);
            if (m_fCompassCenterX - 64.0 > labelPosition.x)
                labelPosition.x += 128.0f;
            else if (m_fCompassCenterX + 64.0 < labelPosition.x)
                labelPosition.x -= 128.0f;
            uint8_t alpha = 254;
            if (m_fCompassCenterX - 32.0 > labelPosition.x)
                alpha = static_cast<uint8_t>(static_cast<int64_t>((labelPosition.x - (m_fCompassCenterX - 32.0)) * 7.9375));
            else if (m_fCompassCenterX + 32.0 < labelPosition.x)
                alpha = static_cast<uint8_t>(static_cast<int64_t>(((m_fCompassCenterX - 32.0) - labelPosition.x) * 7.9375));
            m_apCompassLabels[index]->SetAlpha(alpha);
            m_apCompassOutlines[index]->SetAlpha(alpha);
        }
    }
}
