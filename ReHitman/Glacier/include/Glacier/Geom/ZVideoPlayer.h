#pragma once

#include <Glacier/Action/ActionInterface.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Render/Video/ZBaseVideo.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/ZSTL/ZRTStringObject.h>

#include <cstdint>

namespace Glacier
{
    class ZVideoPlayer : public CBaseEvent<ZBoxPrimitive>
    {
    public:
        enum eDisplayMode : int32_t
        {
            FULL = 0,
            KEEPASPECT = 1,
            FREE = 2,
        };

        enum EDisableRender : int32_t
        {
            NO = 0,
            BEFORE = 1,
            AFTER = 2,
            BOTH = 3,
        };

        DECLARE_ROUT_CLASS(ZVideoPlayer, ZBOXPRIMITIVE, VideoPlayer, 272, 0);

        STATIC_CLASS_VAR(ZVideoPlayer, ZMessageResolver, m_msgStart);
        STATIC_CLASS_VAR(ZVideoPlayer, ZMessageResolver, m_msgStartScene);
        STATIC_CLASS_VAR(ZVideoPlayer, ZMessageResolver, m_msgEnd);
        STATIC_CLASS_VAR(ZVideoPlayer, ZMessageResolver, m_msgLastFrame);
        STATIC_CLASS_VAR(ZVideoPlayer, ZMessageResolver, m_msgSetDisableRender);

        ZVideoPlayer();
        ~ZVideoPlayer() override;

        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void PostInit() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;

        void PreparePlaying();
        void BeginPlaying();
        void StopPlaying();
        void SetSubtitleFolder(const char* pszSubtitleFolder);

        ZBaseVideo* m_pPlayer;
        REFTAB32 m_rtDisabledCameras;
        Action::ZHandle m_ahCancel;
        Action::ZHandle m_ahCancel2;
        ZREF m_rActivater;
        bool m_bPushSceneAfterEthernetMessage;
        bool m_bStartMovieAfterEthernetMessage;
        bool m_bVideoHasPlayed;
        RE_ADD_PADDING(1);
        ZRTString m_pszFilename;
        bool m_bAutoStart;
        bool m_bLoop;
        RE_ADD_PADDING(2);
        ZRTString m_pszPushSceneOnEnd;
        eDisplayMode DisplayMode;
        float m_fXFactor;
        float m_fYFactor;
        bool m_bMustFinish;
        RE_ADD_PADDING(3);
        ZREF m_rEndMessageTarget;
        ZMSGID m_msgEndMessage;
        RE_ADD_PADDING(2);
        ZRTString m_sSubtitleFolder;
        EDisableRender m_eDisableRender;
        EDisableRender m_eDisableRenderChange;
        bool m_bChangeDisableRender;
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(ZVideoPlayer, 0x134);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_pPlayer, 0x30);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_rtDisabledCameras, 0x34);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_ahCancel, 0xE0);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_ahCancel2, 0xEC);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_rActivater, 0xF8);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_pszFilename, 0x100);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_pszPushSceneOnEnd, 0x108);
    RE_VERIFY_OFFSET(ZVideoPlayer, DisplayMode, 0x10C);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_rEndMessageTarget, 0x11C);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_msgEndMessage, 0x120);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_sSubtitleFolder, 0x124);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_eDisableRender, 0x128);
    RE_VERIFY_OFFSET(ZVideoPlayer, m_bChangeDisableRender, 0x130);
}
