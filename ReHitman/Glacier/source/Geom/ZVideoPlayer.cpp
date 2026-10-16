#include <Glacier/Geom/ZVideoPlayer.h>

#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Render/Video/ZWintelVideoBink.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>

#include <Windows.h>

#include <cstdio>
#include <cstring>

namespace Glacier
{
    namespace
    {
        ZVideoPlayer* g_pActiveVideoPlayer = nullptr;
        bool g_bBeginPlayingPending = false;
        bool g_bCancelPressed = false;

        constexpr const char* kVideoBindings =
            "Video={DropVideo=hold(kb,esc);DropVideo2=hold(kb,return);};";

        ZEnumEntry g_aDisplayModeEntries[] = {
            {nullptr, ZVideoPlayer::FULL, "FULL"},
            {&g_aDisplayModeEntries[0], ZVideoPlayer::KEEPASPECT, "KEEPASPECT"},
            {&g_aDisplayModeEntries[1], ZVideoPlayer::FREE, "FREE"},
        };
        ZEnumInfo g_DisplayModeInfo{
            &g_aDisplayModeEntries[2],
            "RTP::Type::Enum::ZVideoPlayer::eDisplayMode",
            sizeof(ZVideoPlayer::eDisplayMode),
        };

        ZEnumEntry g_aDisableRenderEntries[] = {
            {nullptr, ZVideoPlayer::NO, "NO"},
            {&g_aDisableRenderEntries[0], ZVideoPlayer::BEFORE, "BEFORE"},
            {&g_aDisableRenderEntries[1], ZVideoPlayer::AFTER, "AFTER"},
            {&g_aDisableRenderEntries[2], ZVideoPlayer::BOTH, "BOTH"},
        };
        ZEnumInfo g_DisableRenderInfo{
            &g_aDisableRenderEntries[3],
            "RTP::Type::Enum::ZVideoPlayer::EDisableRender",
            sizeof(ZVideoPlayer::EDisableRender),
        };

        RTP::ZEnumProperty g_DisableRender{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Enum,
            CLASS_PROPERTY(ZVideoPlayer, m_eDisableRender), &g_DisableRenderInfo};
        RTP::ZDataProperty<ZRTString> g_SubtitleFolder{
            {g_DisableRender, nullptr, 1}, &RTP::VirtualTables::Data_ZRTString,
            CLASS_PROPERTY(ZVideoPlayer, m_sSubtitleFolder)};
        RTP::ZDataProperty<ZMsg> g_EndMessage{
            {g_SubtitleFolder, nullptr, 1}, &RTP::VirtualTables::Data_ZMsg,
            reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZVideoPlayer, m_msgEndMessage))};
        RTP::ZDataProperty<ZGEOMREF> g_EndMessageTarget{
            {g_EndMessage, nullptr, 1}, &RTP::VirtualTables::Data_ZGEOMREF,
            reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZVideoPlayer, m_rEndMessageTarget))};
        RTP::ZDataProperty<bool> g_MustFinish{
            {g_EndMessageTarget, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            CLASS_PROPERTY(ZVideoPlayer, m_bMustFinish)};
        RTP::ZDataProperty<float> g_YFactor{
            {g_MustFinish, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZVideoPlayer, m_fYFactor)};
        RTP::ZDataProperty<float> g_XFactor{
            {g_YFactor, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZVideoPlayer, m_fXFactor)};
        RTP::ZEnumProperty g_DisplayMode{
            {g_XFactor, nullptr, 1}, &RTP::VirtualTables::Enum,
            CLASS_PROPERTY(ZVideoPlayer, DisplayMode), &g_DisplayModeInfo};
        RTP::ZDataProperty<ZRTString> g_PushSceneOnEnd{
            {g_DisplayMode, nullptr, 1}, &RTP::VirtualTables::Data_ZRTString,
            CLASS_PROPERTY(ZVideoPlayer, m_pszPushSceneOnEnd)};
        RTP::ZDataProperty<bool> g_Loop{
            {g_PushSceneOnEnd, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            CLASS_PROPERTY(ZVideoPlayer, m_bLoop)};
        RTP::ZDataProperty<bool> g_AutoStart{
            {g_Loop, nullptr, 3}, &RTP::VirtualTables::Data_bool,
            CLASS_PROPERTY(ZVideoPlayer, m_bAutoStart)};
        RTP::ZDataProperty<ZRTString> g_Filename{
            {g_AutoStart, nullptr, 1}, &RTP::VirtualTables::Data_ZRTString,
            CLASS_PROPERTY(ZVideoPlayer, m_pszFilename)};
    }

    ZVideoPlayer::ZVideoPlayer()
        : CBaseEvent<ZBoxPrimitive>()
        , m_pPlayer(nullptr)
        , m_rtDisabledCameras()
        , m_ahCancel("DropVideo")
        , m_ahCancel2("DropVideo2")
        , m_rActivater(0)
        , m_bPushSceneAfterEthernetMessage(false)
        , m_bStartMovieAfterEthernetMessage(false)
        , m_bVideoHasPlayed(false)
        , m_pszFilename()
        , m_bAutoStart(false)
        , m_bLoop(false)
        , m_pszPushSceneOnEnd()
        , DisplayMode(FULL)
        , m_fXFactor(1.0f)
        , m_fYFactor(1.0f)
        , m_bMustFinish(false)
        , m_rEndMessageTarget(0)
        , m_msgEndMessage(0)
        , m_sSubtitleFolder()
        , m_eDisableRender(NO)
        , m_eDisableRenderChange(NO)
        , m_bChangeDisableRender(false)
    {
    }

    ZVideoPlayer::~ZVideoPlayer()
    {
        if (g_pActiveVideoPlayer == this)
        {
            g_pActiveVideoPlayer = nullptr;
            g_bBeginPlayingPending = false;
        }
        ZUniMemory::Delete(m_pPlayer);
        m_pPlayer = nullptr;
    }

    bool ZVideoPlayer::PostLoad(ISerializerStream& stream)
    {
        const bool bResult = ZEventBase::PostLoad(stream);
        m_pPlayer = nullptr;
        m_rActivater = 0;
        return bResult;
    }

    const RTP::ZPropertyInfo& ZVideoPlayer::GetProperties() const
    {
        return Info;
    }

    void ZVideoPlayer::PostInit()
    {
        if (m_bAutoStart)
            PreparePlaying();
    }

    void ZVideoPlayer::PreparePlaying()
    {
        if (g_pSysInterface->m_bEthernetCableMessageVisible)
        {
            m_bStartMovieAfterEthernetMessage = true;
            return;
        }

        g_pSysInterface->m_bMoviePlaying = true;
        if ((m_eDisableRender & BEFORE) != 0)
            g_pSysInterface->m_pEngineData->m_lDontDrawFrame = 100;

        if (g_pActiveVideoPlayer != this)
        {
            ZASSERT(!g_pActiveVideoPlayer);
            g_pActiveVideoPlayer = this;
            g_bBeginPlayingPending = true;
        }
    }

    void ZVideoPlayer::BeginPlaying()
    {
        if ((m_eDisableRender & BEFORE) != 0)
            g_pSysInterface->m_pEngineData->m_lDontDrawFrame = 0;

        if (Action::instance)
            Action::instance->AddBindings(kVideoBindings);

        m_bAutoStart = m_bLoop;
        if (m_pPlayer)
            StopPlaying();

        if (auto* pCameraList = g_pSysInterface->WindowFirst->GetCameraList())
        {
            RefRun run;
            pCameraList->RunInitNxtRef(&run);
            for (ZREF rCamera = pCameraList->RunNxtRef(&run); run;
                 rCamera = pCameraList->RunNxtRef(&run))
            {
                auto* pCamera = geom_cast<ZCAMERA>(ZGEOM::RefToPtr(rCamera));
                if (pCamera && pCamera->IsActive())
                {
                    m_rtDisabledCameras.Add(rCamera);
                    pCamera->DeactivateCam();
                }
            }
        }

        g_pSysInterface->WindowFirst->SetEditCursor(0);
        g_pSysInterface->m_pEngineData->PauseScene(true);
        OnlyUpdateMe(true);
        m_pPlayer = ZWintelVideoBink::BuildInstance();
        if (!m_pPlayer)
        {
            StopPlaying();
            return;
        }

        const char* pszFilename = m_pszFilename.c_str();
        MYSTR sFullPath = g_pSysInterface->ProjectPath();
        sFullPath += MYSTR(pszFilename ? pszFilename : "");
        m_pPlayer->SetFileName(sFullPath);
        m_pPlayer->SetSubtitleFolder(m_sSubtitleFolder.c_str());
        m_pPlayer->Init();
        if (!m_pPlayer->m_bInitialized)
        {
            StopPlaying();
            return;
        }

        if (DisplayMode == FREE)
        {
            const uint32_t lWidth = static_cast<uint32_t>(m_pPlayer->m_lVideoSize[0] * m_fXFactor);
            const uint32_t lHeight = static_cast<uint32_t>(m_pPlayer->m_lVideoSize[1] * m_fYFactor);
            m_pPlayer->SetSize(lWidth, lHeight);
        }
        else
        {
            m_pPlayer->SetSize(
                static_cast<uint32_t>(g_pSysInterface->m_lResolution[0]),
                static_cast<uint32_t>(g_pSysInterface->m_lResolution[1]));
        }

        m_pPlayer->OnBeginPlay();
        if (m_bChangeDisableRender)
        {
            m_eDisableRender = m_eDisableRenderChange;
            m_bChangeDisableRender = false;
        }
    }

    void ZVideoPlayer::StopPlaying()
    {
        const int lSubtitleCameraCount = m_pPlayer ? m_pPlayer->m_rtDisabledCameras.Count() : 0;
        const int lCustomCameraCount = m_rtDisabledCameras.Count();

        m_bVideoHasPlayed = true;
        g_pSysInterface->m_pEngineData->m_lDontDrawFrame =
            (m_eDisableRender & AFTER) != 0 ? 100 : 0;

        if (m_pPlayer)
        {
            m_pPlayer->OnEndPlay();
            ZUniMemory::Delete(m_pPlayer);
            m_pPlayer = nullptr;
        }

        RefRun run;
        m_rtDisabledCameras.RunInitNxtRef(&run);
        for (ZREF rCamera = m_rtDisabledCameras.RunNxtRef(&run); run;
             rCamera = m_rtDisabledCameras.RunNxtRef(&run))
        {
            if (auto* pCamera = geom_cast<ZCAMERA>(ZGEOM::RefToPtr(rCamera)))
                pCamera->ActivateCam();
        }
        m_rtDisabledCameras.Clear();

        if (g_pActiveVideoPlayer == this)
        {
            g_pActiveVideoPlayer = nullptr;
            g_bBeginPlayingPending = false;
        }

        g_pSysInterface->m_pEngineData->PauseScene(false);
        OnlyUpdateMe(false);

        if (m_rActivater)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(m_rActivater, static_cast<ZMSGID>(m_msgEnd),
                reinterpret_cast<void*>(static_cast<uintptr_t>(m_pBaseGeom->GetRef())));
            m_rActivater = 0;
        }

        if (m_rEndMessageTarget && m_msgEndMessage)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(m_rEndMessageTarget, m_msgEndMessage,
                reinterpret_cast<void*>(static_cast<uintptr_t>(m_pBaseGeom->GetRef())));
        }

        m_bPushSceneAfterEthernetMessage = true;
        g_pSysInterface->m_bMoviePlaying = false;

        char message[512];
        std::snprintf(
            message,
            sizeof(message),
            "[Video] stopped subtitleCameras=%d customCameras=%d disableRender=%d nextScene='%s' paused=%d onlyEvent=%p timeMultiplier=%.4f\n",
            lSubtitleCameraCount,
            lCustomCameraCount,
            static_cast<int>(m_eDisableRender),
            m_pszPushSceneOnEnd.c_str() ? m_pszPushSceneOnEnd.c_str() : "",
            g_pSysInterface->m_pEngineData->IsPaused() ? 1 : 0,
            static_cast<void*>(g_pSysInterface->m_pEngineData->GetOnlyEventUpdate()),
            g_pSysInterface->GetTimeMultiplier());
        OutputDebugStringA(message);
    }

    void ZVideoPlayer::FrameUpdate()
    {
        if (m_bStartMovieAfterEthernetMessage)
        {
            if (!g_pSysInterface->m_bEthernetCableMessageVisible)
            {
                m_bStartMovieAfterEthernetMessage = false;
                PreparePlaying();
            }
            return;
        }

        if (m_bPushSceneAfterEthernetMessage && !g_pSysInterface->m_bEthernetCableMessageVisible)
        {
            m_bPushSceneAfterEthernetMessage = false;
            const char* pszScene = m_pszPushSceneOnEnd.c_str();
            if (pszScene && std::strlen(pszScene))
            {
                g_pSysInterface->m_pEngineData->UnloadScene();
                g_pSysInterface->m_pEngineData->LoadScene(pszScene);
            }
            return;
        }

        if (m_bVideoHasPlayed && (m_eDisableRender & AFTER) != 0)
            g_pSysInterface->m_pEngineData->m_lDontDrawFrame = 100;

        if (g_pActiveVideoPlayer == this && g_bBeginPlayingPending)
        {
            g_bBeginPlayingPending = false;
            BeginPlaying();
        }

        if (!m_pPlayer)
            return;

        g_pSysInterface->m_pEngineData->m_lDontDrawFrame = 100;
        const bool bCancelDown = m_ahCancel.Digital() || m_ahCancel2.Digital();
        const bool bCancelPressed = bCancelDown && !g_bCancelPressed;
        g_bCancelPressed = bCancelDown;
        if (bCancelPressed && Action::instance)
            Action::instance->DisableInputTimer(0.25);

        g_pSysInterface->m_pEngineData->m_lDontDrawFrame = -1;
        m_pPlayer->ShowNextFrame();
        if ((!m_bMustFinish && bCancelPressed) || m_pPlayer->EndOfFile())
            StopPlaying();
    }

    int ZVideoPlayer::Command(ZMSGID command, ZDATA data)
    {
        ZASSERT(m_msgStart);
        ZASSERT(m_msgStartScene);
        ZASSERT(m_msgEnd);
        ZASSERT(m_msgSetDisableRender);

        if (command == static_cast<ZMSGID>(m_msgStart)
            || command == static_cast<ZMSGID>(m_msgStartScene))
        {
            PreparePlaying();
            m_rActivater = static_cast<ZREF>(reinterpret_cast<uintptr_t>(data));
        }
        else if (command == 0x80C)
        {
            PreparePlaying();
            m_rActivater = data ? *static_cast<const ZREF*>(data) : 0;
        }

        if (command == static_cast<ZMSGID>(m_msgEnd) && m_pPlayer)
            StopPlaying();

        if (command == static_cast<ZMSGID>(m_msgSetDisableRender) && data)
        {
            m_bChangeDisableRender = true;
            m_eDisableRenderChange = *static_cast<const EDisableRender*>(data);
        }
        return 0;
    }

    void ZVideoPlayer::SetSubtitleFolder(const char* pszSubtitleFolder)
    {
        m_sSubtitleFolder = pszSubtitleFolder;
    }

    DEFINE_ROUT_CLASS(ZVideoPlayer, ZBOXPRIMITIVE, VideoPlayer, 272, 0,
        0x00807CF0, g_Filename, ZEventBase);

    STATIC_CLASS_VAR_IMPL(ZVideoPlayer, ZMessageResolver, m_msgStart, 0x009AD188,
        {"CutSequence_Start"});
    STATIC_CLASS_VAR_IMPL(ZVideoPlayer, ZMessageResolver, m_msgStartScene, 0x009AD264,
        {"CutSequence_StartScene"});
    STATIC_CLASS_VAR_IMPL(ZVideoPlayer, ZMessageResolver, m_msgEnd, 0x009AD1D8,
        {"CutSequence_End"});
    STATIC_CLASS_VAR_IMPL(ZVideoPlayer, ZMessageResolver, m_msgLastFrame, 0x009AD250,
        {"CutSequence_LastFrame"});
    STATIC_CLASS_VAR_IMPL(ZVideoPlayer, ZMessageResolver, m_msgSetDisableRender, 0x009AD24C,
        {"SetDisableRender"});
}
