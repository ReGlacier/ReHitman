#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Engine/ZSpriteCreator.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Sprite/SPRITETYPE.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZTextureBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <utility>

namespace Hitman
{
    void ZOSD::InitElementPositions()
    {
        m_pSubtitles->SetAlignment(17);
        m_pSubtitleOutline->SetAlignment(17);
        const double width = Glacier::g_pSysInterface->m_lResolution[0];
        const double height = Glacier::g_pSysInterface->m_lResolution[1];
        m_vSubtitlePosition = Glacier::ZVector3(48.0f, static_cast<float>(height - 100.0), 0.0f);
        m_pSubtitles->SetWidth(static_cast<int>(static_cast<int64_t>(width - 144.0)));
        m_pSubtitleOutline->SetWidth(static_cast<int>(static_cast<int64_t>(width - 144.0)));
        m_pSubtitles->m_iLineSpacing = -5;
        m_pSubtitleOutline->m_iLineSpacing = -5;
        m_vCrosshairPosition = Glacier::ZVector3(static_cast<float>(width * 0.5 - 16.0), static_cast<float>(height * 0.5 - 16.0), 0.0f);
        m_vHealthFramePosition = Glacier::ZVector3(48.0f, static_cast<float>(height - 101.0), 0.0f);
        m_vHealthPosition = Glacier::ZVector3(61.0f, static_cast<float>(height - 101.0 + 42.0), 0.0f);
        m_vDisguisePosition = Glacier::ZVector3(86.0f, static_cast<float>(height - 101.0 + 42.0), 0.0f);
        m_HealthSprite.fScale = {m_fHealthBarScaleX * 8.0f, m_fHealthBarScaleY * 38.0f};
        m_DisguiseSprite.fScale = m_HealthSprite.fScale;
        m_pInfoPos = Glacier::ZVector3(
            static_cast<float>(width * 0.5 - 17.0 + (m_bHideCompass ? 38.0 : 0.0)),
            static_cast<float>(m_fTopOffset + (m_bHideCompass ? 9.0 : 25.0)), 0.0f);
        m_vWeaponDisplayPosition = Glacier::ZVector3(static_cast<float>(width - 48.0 - 164.0), static_cast<float>(height - 38.0 - 61.0), 0.0f);
        m_vWeaponSpritePosition = Glacier::ZVector3(static_cast<float>(width - 48.0 - 164.0 + 104.0), static_cast<float>(height - 38.0 - 61.0), 0.0f);
        m_vCompassPosition = Glacier::ZVector3(static_cast<float>(width - 128.0 - 2.0 + 0.5), static_cast<float>(m_fTopOffset + 35.5), 0.0f);
        m_vCompassFramePosition = Glacier::ZVector3(static_cast<float>(width - 96.0 - 4.0), static_cast<float>(m_fTopOffset + 35.0), 0.0f);
        m_fCompassCenterX = static_cast<float>(m_vCompassPosition.x + 34.0 - 0.5);
        for (int index = 0; index < 4; ++index)
            m_avCompassLabelPositions[index] = Glacier::ZVector3(
                static_cast<float>(m_fCompassCenterX + index * 32.0),
                static_cast<float>(m_vCompassPosition.y - 0.5 - 18.0), m_vCompassPosition.z);
        m_pPickupMenuPos = m_pActionMenuPos = m_pContainerMenuPos = m_pDropDisplayPos = Glacier::ZVector3(-200.0f, -100.0f, 0.0f);
        m_pCheatsPos = Glacier::ZVector3(200.0f, 100.0f, 0.0f);
        std::swap(m_apCompassLabels[0], m_apCompassLabels[2]);
        std::swap(m_apCompassLabels[1], m_apCompassLabels[3]);
        std::swap(m_apCompassOutlines[0], m_apCompassOutlines[2]);
        std::swap(m_apCompassOutlines[1], m_apCompassOutlines[3]);
    }

    void ZOSD::CreateSprite(int spriteId, Glacier::SSpriteArray& array,
        Glacier::SSpriteArrayElementRaw& sprite, float width, float height, char count)
    {
        array.lNumSprites = count;
        array.pSpritesRaw = &sprite;
        sprite.p = Glacier::ZVector3(0.0f, 0.0f, 0.0f);
        // PC 0x46D890 is a screen-plane unit quad (not VerticesAlignLeftBottom's XZ quad).
        sprite.vertex[0] = Glacier::ZVector3(0.0f, 0.0f, 0.0f);
        sprite.vertex[1] = Glacier::ZVector3(1.0f, 0.0f, 0.0f);
        sprite.vertex[2] = Glacier::ZVector3(1.0f, 1.0f, 0.0f);
        sprite.vertex[3] = Glacier::ZVector3(0.0f, 1.0f, 0.0f);
        const auto& resource = m_pSpriteResources[spriteId];
        const float u = resource.m_iWidth ? static_cast<float>(static_cast<double>(width) / resource.m_iWidth) : width;
        const float v = resource.m_iHeight ? static_cast<float>(static_cast<double>(height) / resource.m_iHeight) : height;
        sprite.uv[0] = sprite.uv[6] = 0.0f;
        sprite.uv[2] = sprite.uv[4] = u;
        sprite.uv[1] = sprite.uv[3] = v;
        sprite.uv[5] = sprite.uv[7] = 0.0f;
        for (auto& color : sprite.lColor)
            color = 0xFFFFFFFFu;
    }

    void ZOSD::CreateSprites()
    {
        int creatorRef = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rSpriteCreator", &creatorRef);
        auto* creator = Glacier::ZGEOM::RefToPtr(creatorRef);
        if (creator && creator->IsDerivedFrom<ZSpriteCreator>())
            m_pSpriteResources = static_cast<ZSpriteCreator*>(creator)->GetSpriteResources();
        else
        {
            // PC 0x806210: only these 16 IDs have descriptors; ID 7 uses the native defaults.
            constexpr int spriteIds[16] = {0, 1, 2, 3, 4, 5, 6, 8, 11, 12, 13, 10, 9, 14, 15, 16};
            constexpr uint32_t flags[16] = {
                0x60200, 0x60200, 0x60200, 0x60200, 0x60200, 0x60200, 0x60200, 0x60200,
                0x1060000, 0x1060000, 0x1060000, 0x60200, 0x60200, 0x60200, 0x60200, 0x60200};
            constexpr Glacier::SPRITETYPE types[16] = {
                static_cast<Glacier::SPRITETYPE>(5), static_cast<Glacier::SPRITETYPE>(5),
                static_cast<Glacier::SPRITETYPE>(5), static_cast<Glacier::SPRITETYPE>(5),
                static_cast<Glacier::SPRITETYPE>(5), static_cast<Glacier::SPRITETYPE>(6),
                static_cast<Glacier::SPRITETYPE>(6), static_cast<Glacier::SPRITETYPE>(6),
                static_cast<Glacier::SPRITETYPE>(6), static_cast<Glacier::SPRITETYPE>(6),
                static_cast<Glacier::SPRITETYPE>(6), static_cast<Glacier::SPRITETYPE>(5),
                static_cast<Glacier::SPRITETYPE>(5), static_cast<Glacier::SPRITETYPE>(6),
                static_cast<Glacier::SPRITETYPE>(5), static_cast<Glacier::SPRITETYPE>(5)};
            for (int spriteId = 0; spriteId < 17; ++spriteId)
            {
                const uint32_t textureId = m_aSpriteTextures[spriteId];
                if (!textureId)
                    continue;
                uint32_t drawFlags = 0;
                auto type = static_cast<Glacier::SPRITETYPE>(5);
                for (int descriptor = 0; descriptor < 16; ++descriptor)
                {
                    if (spriteIds[descriptor] == spriteId)
                    {
                        drawFlags = flags[descriptor];
                        type = types[descriptor];
                        break;
                    }
                }
                auto& resource = m_aSpriteResources[spriteId];
                resource.m_lPrimitive = Glacier::g_pRenderDll->m_pPrimControl->CreateSpriteArray(textureId, drawFlags | 0x10u, type, false);
                auto* texture = Glacier::g_pRenderDll->GetTexture(textureId);
                resource.m_iWidth = texture->m_usSize[0];
                resource.m_iHeight = texture->m_usSize[1];
            }
            m_pSpriteResources = m_aSpriteResources;
        }
        m_WeaponSpriteArray.pSpritesUV = &m_WeaponSprite;
        m_WeaponSpriteArray.lNumSprites = 1;
        m_WeaponSprite.p = Glacier::ZVector3(0.0f, 0.0f, 0.0f);
        m_WeaponSprite.ResetTextureCoordinates();
        m_WeaponSprite.lColor = 0xFFFFFFFFu;
        CreateSprite(5, m_HealthSpriteArray, m_HealthSprite, 8.0f, 38.0f, 1);
        CreateSprite(6, m_DisguiseSpriteArray, m_DisguiseSprite, 8.0f, 38.0f, 1);
        CreateSprite(8, m_CompassSpriteArray, m_CompassSprite, 64.0f, 64.0f, 1);
        CreateSprite(11, m_SecOverlaySpriteArray, m_SecOverlaySprite, 64.0f, 64.0f, 1);
        CreateSprite(12, m_StatusSpriteArray, m_StatusSprite, 64.0f, 64.0f, 1);
        CreateSprite(13, m_VisibilitySpriteArray, m_VisibilitySprite, 64.0f, 64.0f, 1);
        CreateSprite(14, m_CrosshairSpriteArray, m_CrosshairSprite, 64.0f, 64.0f, 1);
    }
}
