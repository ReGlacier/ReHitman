#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/UI/ZActionMenu.h>
#include <BloodMoney/Game/UI/ZContainerMenu.h>
#include <BloodMoney/Game/UI/ZDropDisplay.h>
#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <BloodMoney/Game/ZCheatMenu.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Camera/ZCameraSpace.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/Render/Draw/ZDrawBuffer.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Hitman
{
    STATIC_CLASS_VAR_IMPL(ZOSD, int32_t, m_lShowCrosshair, 0x8041CC, 1);


    Glacier::ZVector3 ZOSD::ProjectOSDPosition(const Glacier::ZVector3& position) const
    {
        return Glacier::ZVector3(position.x * m_fPixelScaleX + m_vProjectionOrigin.x,
            position.y * m_fPixelScaleY + m_vProjectionOrigin.y, m_vProjectionOrigin.z);
    }

    void ZOSD::DrawHealthBar(Glacier::ZDrawBuffer* drawBuffer)
    {
        Glacier::ZMat3x3 transform;
        Glacier::mreset(transform.data);
        const auto position = ProjectOSDPosition(Glacier::ZVector3(m_vHealthPosition.x + 0.5f, m_vHealthPosition.y + 0.5f, 0.0f));
        drawBuffer->DrawSpriteArray(m_pSpriteResources[5].m_lPrimitive, &m_HealthSpriteArray,
            transform.data, position.Get(), 11, true, 0);
    }

    void ZOSD::DrawDisguiseBar(Glacier::ZDrawBuffer* drawBuffer)
    {
        const double factor = static_cast<double>(m_fDisplayedDisguise) * 0.0099999998f;
        m_DisguiseSprite.uv[5] = static_cast<float>(m_DisguiseSprite.uv[1] - factor * m_fHealthBarScaleY * 38.0);
        m_DisguiseSprite.uv[7] = m_DisguiseSprite.uv[5];
        m_DisguiseSprite.fScale.x = m_fHealthBarScaleX * 8.0f;
        m_DisguiseSprite.fScale.y = static_cast<float>(factor * m_fHealthBarScaleY * 38.0);
        Glacier::ZMat3x3 transform;
        Glacier::mreset(transform.data);
        const auto position = ProjectOSDPosition(Glacier::ZVector3(m_vDisguisePosition.x + 0.5f, m_vDisguisePosition.y + 0.5f, 0.0f));
        drawBuffer->DrawSpriteArray(m_pSpriteResources[6].m_lPrimitive, &m_DisguiseSpriteArray,
            transform.data, position.Get(), 14, true, 0);
    }

    void ZOSD::DrawWeaponSprite(Glacier::ZDrawBuffer* drawBuffer, int spriteId)
    {
        Glacier::ZMat3x3 transform;
        Glacier::mreset(transform.data);
        const auto position = ProjectOSDPosition(m_vWeaponSpritePosition);
        const auto& resource = m_pSpriteResources[spriteId];
        m_WeaponSprite.fScale.x = static_cast<float>(static_cast<double>(resource.m_iWidth) * m_fHealthBarScaleX);
        m_WeaponSprite.fScale.y = static_cast<float>(static_cast<double>(resource.m_iHeight) * m_fHealthBarScaleY);
        drawBuffer->DrawSpriteArray(resource.m_lPrimitive, &m_WeaponSpriteArray,
            transform.data, position.Get(), 13, true, 0);
    }

    void ZOSD::DrawCompass(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace)
    {
        Glacier::ZMat3x3 transform;
        Glacier::mreset(transform.data);
        const auto position = ProjectOSDPosition(m_vCompassPosition);
        drawBuffer->DrawSpriteArray(m_pSpriteResources[8].m_lPrimitive, &m_CompassSpriteArray,
            transform.data, position.Get(), 11, true, 0);
        m_pCompassFrame->Draw(drawBuffer, cameraSpace, transform, m_vCompassFramePosition);
        for (int index = 0; index < 4; ++index)
        {
            const auto& labelPosition = m_avCompassLabelPositions[index];
            m_apCompassLabels[index]->Draw(drawBuffer, cameraSpace, transform, labelPosition);
            const Glacier::ZVector3 outlinePosition(labelPosition.x + 1.0f, labelPosition.y + 1.0f, 0.0f);
            m_apCompassOutlines[index]->Draw(drawBuffer, cameraSpace, transform, outlinePosition);
        }
    }

    void ZOSD::SetSecOverlay(float left, float top, float right, float bottom)
    {
        m_fSecOverlayLeft = left;
        m_fSecOverlayTop = top;
        m_fSecOverlayRight = right;
        m_fSecOverlayBottom = bottom;
    }

    void ZOSD::UpdateSecOverlay(Glacier::ZDrawBuffer* drawBuffer)
    {
        if (m_fSecOverlayLeft == -1.0f)
            return;
        const float width = m_fSecOverlayRight - m_fSecOverlayLeft;
        const float height = m_fSecOverlayBottom - m_fSecOverlayTop;
        for (auto& color : m_SecOverlaySprite.lColor)
            color = 0xFF808080u;
        m_SecOverlaySprite.fScale.x = width * m_fHealthBarScaleX;
        m_SecOverlaySprite.fScale.y = height * m_fHealthBarScaleY;
        const float u = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        const float v = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        const float right = static_cast<float>(static_cast<double>(width) / m_pSpriteResources[11].m_iWidth + u);
        const float bottom = static_cast<float>(static_cast<double>(height) / m_pSpriteResources[11].m_iHeight + v);
        m_SecOverlaySprite.uv[0] = m_SecOverlaySprite.uv[6] = u;
        m_SecOverlaySprite.uv[2] = m_SecOverlaySprite.uv[4] = right;
        m_SecOverlaySprite.uv[1] = m_SecOverlaySprite.uv[3] = bottom;
        m_SecOverlaySprite.uv[5] = m_SecOverlaySprite.uv[7] = v;
        Glacier::ZMat3x3 transform;
        Glacier::mreset(transform.data);
        // PC uses rectangle height here, not the stored top coordinate.
        const auto position = ProjectOSDPosition(Glacier::ZVector3(m_fSecOverlayLeft, height, 0.0f));
        drawBuffer->DrawSpriteArray(m_pSpriteResources[11].m_lPrimitive, &m_SecOverlaySpriteArray,
            transform.data, position.Get(), 7, true, 0xFF00FF00u);
    }

    void ZOSD::DrawActionMenus(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
        const Glacier::ZMat3x3& transform)
    {
        m_pPickupMenu->Draw(drawBuffer, cameraSpace, transform.data, m_pPickupMenuPos.Get());
        m_pActionMenu->Draw(drawBuffer, cameraSpace, transform.data, m_pActionMenuPos.Get());
        m_pDropDisplay->Draw(drawBuffer, cameraSpace, transform, m_pDropDisplayPos);
    }

    bool ZOSD::DrawBufferViewUpdate(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace)
    {
        Glacier::ZMat3x3 transform;
        Glacier::mreset(transform.data);
        if (m_bInitProjection)
        {
            m_fDrawBufferWidth = static_cast<float>(drawBuffer->GetSizeX());
            m_fDrawBufferHeight = static_cast<float>(drawBuffer->GetSizeY());
            const Glacier::ZVector2 corner{-0.5f, -0.5f};
            m_vProjectionOrigin = Glacier::ZVector3(0.0f, 0.0f, 10.0f);
            cameraSpace->Proj3D(&m_vProjectionOrigin, &corner);
            m_fHealthBarScaleX = static_cast<float>(10.0 / (static_cast<double>(cameraSpace->m_fPers) * m_fDrawBufferWidth));
            m_fPixelScaleX = m_fHealthBarScaleX;
            const double verticalExtent = std::fabs(static_cast<double>(m_vProjectionOrigin.y));
            m_fHealthBarScaleY = static_cast<float>((verticalExtent + verticalExtent) / m_fDrawBufferHeight);
            m_fPixelScaleY = -m_fHealthBarScaleY;
            m_HealthSprite.fScale.x = m_fHealthBarScaleX * 8.0f;
            m_HealthSprite.fScale.y = static_cast<float>(static_cast<double>(m_fHealthBarScaleY) * m_fCurrentHitpointsFactor * 38.0);
            const double disguiseFactor = m_fDisplayedDisguise <= 100.0f ? m_fDisplayedDisguise * 0.0089999996f : 0.89999998f;
            m_DisguiseSprite.fScale.x = m_HealthSprite.fScale.x;
            m_DisguiseSprite.fScale.y = static_cast<float>(static_cast<double>(m_fHealthBarScaleY) * disguiseFactor * 38.0);
            m_CompassSprite.fScale = {m_fHealthBarScaleX * 65.0f, m_fHealthBarScaleY * 64.0f};
            m_CrosshairSprite.fScale = {m_fHealthBarScaleX * 32.0f, m_fHealthBarScaleY * 32.0f};
            const double healthHeight = static_cast<double>(m_fHealthBarScaleY) * m_fCurrentHitpointsFactor * 38.0;
            m_HealthSprite.uv[5] = static_cast<float>(m_HealthSprite.uv[1] - healthHeight);
            m_HealthSprite.uv[7] = m_HealthSprite.uv[5];
            m_HealthSprite.fScale.x = m_fHealthBarScaleX * 8.0f;
            m_HealthSprite.fScale.y = static_cast<float>(static_cast<double>(m_fCurrentHitpointsFactor) * m_fHealthBarScaleY * 38.0);
            m_bInitProjection = false;
        }
        if (m_bDrawCheatMenu)
            m_pCheatsMenu->Draw(drawBuffer, cameraSpace, transform, m_pCheatsPos);
        if (!g_lShowOsd)
            return true;
        if (m_bDrawOSD)
        {
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            if (hitman->IsDead())
            {
                m_bDrawOSD = false;
                return false;
            }
            const bool cutsequence = hitman->IsInCutsequence();
            const char* subtitle = m_bSubtitlesActive ? m_pSubtitles->GetText() : nullptr;
            if (subtitle && *subtitle)
            {
                m_bDrawStatus = false;
                m_pSubtitles->Draw(drawBuffer, cameraSpace, transform, m_vSubtitlePosition);
                const Glacier::ZVector3 outline(m_vSubtitlePosition.x + 1.0f, m_vSubtitlePosition.y + 1.0f, m_vSubtitlePosition.z);
                m_pSubtitleOutline->Draw(drawBuffer, cameraSpace, transform, outline);
            }
            else
                m_bDrawStatus = !cutsequence;
            if (m_bDrawStatus)
            {
                m_pHealthFrame->Draw(drawBuffer, cameraSpace, transform, m_vHealthFramePosition);
                if (m_bShowWeaponDisplay)
                    m_pWeaponDisplay->Draw(drawBuffer, cameraSpace, transform, m_vWeaponDisplayPosition);
            }
            if (!cutsequence)
            {
                DrawActionMenus(drawBuffer, cameraSpace, transform);
                m_pInfoDisplay->Draw(drawBuffer, cameraSpace, transform, m_pInfoPos, 0);
                if (m_bDrawStatus)
                {
                    DrawHealthBar(drawBuffer);
                    if (m_fDisplayedDisguise > 0.0f)
                        DrawDisguiseBar(drawBuffer);
                    if (m_bShowWeaponDisplay && m_iWeaponSprite != 18)
                        DrawWeaponSprite(drawBuffer, m_iWeaponSprite);
                }
                if (!m_bHideCompass)
                    DrawCompass(drawBuffer, cameraSpace);
                if (m_bDrawContainerMenu)
                    m_pContainerMenu->Draw(drawBuffer, cameraSpace, transform, m_pContainerMenuPos);
                UpdateSecOverlay(drawBuffer);
                if (m_bCrosshairVisible && m_lShowCrosshair && !m_bForceHideCrosshair)
                {
                    const auto position = ProjectOSDPosition(Glacier::ZVector3(m_vCrosshairPosition.x + 0.5f, m_vCrosshairPosition.y + 0.5f, 0.0f));
                    drawBuffer->DrawSpriteArray(m_pSpriteResources[14].m_lPrimitive, &m_CrosshairSpriteArray,
                        transform.data, position.Get(), 11, true, 0);
                }
            }
        }
        if (m_iTutorialHighlightType == NONE)
        {
            if (m_bClearTutorialHint)
            {
                m_pInfoDisplay->AddHint("", 0.0f, false, NONE, true, nullptr);
                m_bClearTutorialHint = false;
            }
        }
        else
        {
            auto* system = Glacier::g_pSysInterface;
            if (static_cast<int32_t>(static_cast<int64_t>((m_fTutorialBlinkTime + 0.2) * 1024.0)) < system->m_fActualTime.secs)
            {
                m_bTutorialBlinkOn = !m_bTutorialBlinkOn;
                m_fTutorialBlinkTime = static_cast<float>(static_cast<double>(system->m_fActualTime.secs) / 1024.0);
            }
            if (m_bTutorialBlinkOn)
            {
                switch (m_iTutorialHighlightType)
                {
                case ACTION_MENU:
                    DrawActionMenus(drawBuffer, cameraSpace, transform);
                    break;
                case COMPASS:
                    DrawCompass(drawBuffer, cameraSpace);
                    break;
                case WEAPON_DISPLAY:
                    m_pWeaponDisplay->Draw(drawBuffer, cameraSpace, transform, m_vWeaponDisplayPosition);
                    DrawWeaponSprite(drawBuffer, m_iWeaponSprite == 18 ? 2 : m_iWeaponSprite);
                    break;
                case HEALTH_BAR:
                    m_pHealthFrame->Draw(drawBuffer, cameraSpace, transform, m_vHealthFramePosition);
                    DrawHealthBar(drawBuffer);
                    DrawDisguiseBar(drawBuffer);
                    break;
                case INFO_DISPLAY:
                    m_pInfoDisplay->Draw(drawBuffer, cameraSpace, transform, m_pInfoPos, 1);
                    [[fallthrough]];
                case TICKOFF_MARK:
                    m_pInfoDisplay->Draw(drawBuffer, cameraSpace, transform, m_pInfoPos, 2);
                    break;
                default:
                    break;
                }
            }
        }
        if (!m_bDrawOSD && m_bDrawingLocked)
            DrawHealthBar(drawBuffer);
        return true;
    }
}
