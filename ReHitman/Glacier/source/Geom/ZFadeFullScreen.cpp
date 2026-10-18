#include <Glacier/Geom/ZFadeFullScreen.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Com/CCOMType.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Render/Draw/ZDrawBuffer.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Sprite/SSpriteArray.h>
#include <Glacier/Render/Sprite/SSpriteArrayElement.h>
#include <Glacier/Render/Sprite/SPRITETYPE.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    ZFadeFullScreen::ZFadeFullScreen(const char* name, ZBaseGeom* base) : ZSTDOBJ(name, base) {}
    const RTP::ZPropertyInfo& ZFadeFullScreen::GetProperties() const { return Info; }
    uint32_t ZFadeFullScreen::GetObjectId() const { return m_Id; }
    void ZFadeFullScreen::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = m_Mask; }
    ZGEOMCLASSINFO* ZFadeFullScreen::GetOldClassInfo() const { return m_OldClassInfo; }
    bool ZFadeFullScreen::RequestCustomDraw() { return true; }

    void ZFadeFullScreen::ClassInit()
    {
        g_pEngineData->GetSceneCom()->SetVal("rFadeFullScreen", static_cast<int>(GetRef()), CCOM_TYPE_REF);
        m_Scene.m_KeyCount = 0;
        ZPrimControlBase* prim = ZPrimControlBase::Instance();
        m_Prims = prim->AllocPrimList(1);
        *m_Prims = prim->CreateSpriteArray(0, 0x60001, SPRITETYPE_ARRAY, false);
        m_Sprites = prim->AllocSpriteArrays(1);
        m_Sprite = static_cast<SSpriteArrayElement*>(prim->AllocSprites(sizeof(SSpriteArrayElement)));
        m_Sprite->fScale = 400.0f;
        m_Sprite->p = ZVector3(-2.0f, -2.0f, 200.0f);
        m_Sprites->lDrawMask = 0;
        m_Sprites->pSprites = m_Sprite;
        m_Sprites->lNumSprites = 1;
    }

    bool ZFadeFullScreen::DrawBufferViewUpdate(ZDrawBuffer* buffer, ZCameraSpace*)
    {
        if (!m_Scene.m_KeyCount)
            return false;
        const double frame = static_cast<double>(g_pSysInterface->FrameTime.secs) * 0.0244140625 - m_StartFrame;
        uint32_t color;
        uint32_t alpha;
        bool draw = false;
        if (m_Scene.m_FadeIn && frame >= 0.0 && frame <= m_Scene.m_FadeIn)
        {
            alpha = static_cast<uint32_t>(static_cast<uint64_t>(255.0 - frame * 255.0 / m_Scene.m_FadeIn));
            color = m_Scene.m_FadeInColor;
            draw = true;
        }
        else if (m_Scene.m_FadeOut)
        {
            const float start = static_cast<float>(m_Scene.m_KeyCount - m_Scene.m_FadeOut);
            if (frame >= start && frame <= m_Scene.m_KeyCount)
            {
                alpha = static_cast<uint32_t>(static_cast<uint64_t>((frame - start) * 256.0 / m_Scene.m_FadeOut));
                color = m_Scene.m_FadeOutColor;
                draw = true;
            }
        }
        if (draw)
        {
            m_Sprite->lColor = (color & 0xFFFFFF) | (alpha << 24);
            ZMat3x3 matrix;
            mreset(matrix);
            ZVector3 position{};
            buffer->DrawSpriteArray(*m_Prims, m_Sprites, matrix, position, 11, true, 0);
        }
        else if (frame > m_Scene.m_KeyCount || (!m_Scene.m_FadeIn && !m_Scene.m_FadeOut))
            m_Scene.m_KeyCount = 0;
        return false;
    }

    STATIC_CLASS_VAR_IMPL(ZFadeFullScreen, const char*, FactoryName, 0, "ZFadeFullScreen");
    STATIC_CLASS_VAR_IMPL(ZFadeFullScreen, RTP::ZPropertyInfo, Info, 0x80E724,
        (RTP::ZPropertyInfo{.First = nullptr, .Super = &ZSTDOBJ::Info, .Name = nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZFadeFullScreen, 0x9A18F4, 0x9A18F8);
    REGISTER_GLACIER_GEOM_CLASS(ZFadeFullScreen, ZSTDOBJ, ZFadeFullScreen::m_TypeId, 0x9A1968);
}
