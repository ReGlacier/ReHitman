#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/EventBase/ZCutSequenceCamera.h>

namespace Glacier
{
    struct SSpriteArray;
    struct SSpriteArrayElement;

    class ZFadeFullScreen : public ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZFadeFullScreen, 0x200114u);
        ZFadeFullScreen(const char* name, ZBaseGeom* base);
        ~ZFadeFullScreen() override = default;
        const RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        bool RequestCustomDraw() override;
        bool DrawBufferViewUpdate(ZDrawBuffer* buffer, ZCameraSpace* space) override;
        void ClassInit() override;

        uint32_t* m_Prims;
        SSpriteArray* m_Sprites;
        SSpriteArrayElement* m_Sprite;
        float m_StartFrame;
        SCutSequenceCameraScene m_Scene;
    };
    RE_VERIFY_SIZE(ZFadeFullScreen, 0x54);
    RE_VERIFY_OFFSET(ZFadeFullScreen, m_Prims, 0x10);
    RE_VERIFY_OFFSET(ZFadeFullScreen, m_StartFrame, 0x1C);
    RE_VERIFY_OFFSET(ZFadeFullScreen, m_Scene, 0x20);
}
