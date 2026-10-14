#include <Glacier/Render/Video/ZWintelVideoBink.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Render/ZRenderWintelD3D.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Glacier
{
    namespace
    {
        void NormalizeBinkName(char* pszName, size_t lCapacity)
        {
            for (size_t i = 0; i < lCapacity && pszName[i]; ++i)
                if (pszName[i] == '\\')
                    pszName[i] = '/';
        }
    }

    ZWintelVideoBink::ZWintelVideoBink()
        : ZBaseVideo()
        , m_pBink(nullptr)
        , m_lPlaybackStartTime(0)
    {
    }

    ZWintelVideoBink::~ZWintelVideoBink()
    {
        OnEndPlay();
        if (m_pBink)
            BinkVideoInterface::Interface::Instance().Close(m_pBink);
        m_pBink = nullptr;

        if (auto* pRender = dynamic_cast<ZRenderWintelD3D*>(g_pSysInterface->WindowFirst))
        {
            pRender->DestroyOffscreenSurface();
            pRender->ClearViewport(1, 0);
        }
    }

    ZWintelVideoBink* ZWintelVideoBink::BuildInstance()
    {
        return ZUniMemory::New<ZWintelVideoBink>();
    }

    void ZWintelVideoBink::SetFileName(const char* pszFileName)
    {
        memset(m_szFileName, 0, sizeof(m_szFileName));
        if (!pszFileName)
            return;
        strncpy(m_szFileName, pszFileName, sizeof(m_szFileName) - 1);
        NormalizeBinkName(m_szFileName, sizeof(m_szFileName));
        if (!strchr(m_szFileName, '.'))
            strncat(m_szFileName, ".bik", sizeof(m_szFileName) - strlen(m_szFileName) - 1);
    }

    void ZWintelVideoBink::Init()
    {
        auto& bink = BinkVideoInterface::Interface::Instance();
        if (!bink.IsAvailable())
        {
            std::fprintf(stderr, "ZWintelVideoBink: binkw32.dll unavailable, skipping video '%s'\n", m_szFileName);
            m_bEOF = true;
            return;
        }

        // PC 0x59A680 registers the DLL export itself as Bink's sound callback.
        if (g_pSysInterface->m_pSoundDll)
            bink.SetDirectSound(static_cast<ZDllSoundWintel*>(g_pSysInterface->m_pSoundDll)->GetDirectSound());

        m_pBink = bink.Open(m_szFileName, 0);
        BinkVideoInterface::VideoInfo info {};
        if (!m_pBink || !bink.GetInfo(m_pBink, info))
        {
            std::fprintf(stderr, "ZWintelVideoBink: failed to open '%s'\n", m_szFileName);
            m_bEOF = true;
            return;
        }

        m_lVideoSize[0] = static_cast<int>(info.lWidth);
        m_lVideoSize[1] = static_cast<int>(info.lHeight);
        SetSize(info.lWidth, info.lHeight);
        if (auto* pRender = dynamic_cast<ZRenderWintelD3D*>(g_pSysInterface->WindowFirst))
            pRender->CreateOffscreenSurface(static_cast<int>(info.lWidth), static_cast<int>(info.lHeight));
        float fMovieVolume = 100.0f;
        char* pszMovieVolume = nullptr;
        if (g_pSysInterface->GetOption("Audio_Volume_Movie", &pszMovieVolume))
            fMovieVolume = static_cast<float>(std::atof(pszMovieVolume));

        // PC 0x59A752 applies the movie attenuation before converting to Bink's volume scale.
        double fAdjustedVolume = fMovieVolume - static_cast<uint8_t>(std::pow(10.0, -0.65) * 100.0);
        if (fAdjustedVolume < 0.0)
            fAdjustedVolume = 0.0;
        bink.SetVolume(m_pBink, 0, static_cast<uint32_t>(fAdjustedVolume * 327.67999f));

        ZBaseVideo::Init();
        m_bInitialized = true;
    }

    void ZWintelVideoBink::OnBeginPlay()
    {
        ZBaseVideo::OnBeginPlay();
        if (m_bInitialized)
            m_lPlaybackStartTime = 0;
    }

    void ZWintelVideoBink::OnEndPlay()
    {
        if (m_bInitialized)
            ZBaseVideo::OnEndPlay();
        m_bInitialized = false;
    }

    void ZWintelVideoBink::ShowNextFrame()
    {
        if (!m_bInitialized || !m_pBink || g_bd3dDeviceLost)
            return;

        auto& bink = BinkVideoInterface::Interface::Instance();
        if (!m_lPlaybackStartTime)
            m_lPlaybackStartTime = g_pSysInterface->m_fRealTime.secs;

        while (bink.Wait(m_pBink))
            g_pSysInterface->Sleep(0.0f);

        bink.DoFrame(m_pBink);
        auto* pRender = dynamic_cast<ZRenderWintelD3D*>(g_pSysInterface->WindowFirst);
        if (!pRender)
            return;

        int lPitch = 0;
        unsigned int lWidth = 0;
        int lHeight = 0;
        void* pSurface = pRender->LockOffscreenSurface(&lPitch, &lWidth, &lHeight, nullptr);
        int lOffsetX = 0;
        int lOffsetY = 0;
        if (pSurface)
        {
            lOffsetX = (static_cast<int>(lWidth) - m_lVideoSize[0]) >> 1;
            lOffsetY = (lHeight - m_lVideoSize[1]) >> 1;
            bink.CopyToBuffer(m_pBink, pSurface, lPitch, lHeight, lOffsetX, lOffsetY, 0x80000005u);
            pRender->UnlockOffscreenSurface(pSurface);
        }


        if (pRender->BeginScene())
        {
            pRender->ClearViewport(1, 0);
            pRender->BlitOffscreenSurface();

            TIMETYPE playbackTime;
            playbackTime.secs = g_pSysInterface->m_fRealTime.secs - m_lPlaybackStartTime;
            UpdateSubtitles(playbackTime);

            pRender->EndScene();
            pRender->Update();
            pRender->Flip();
        }

        bink.NextFrame(m_pBink);
        BinkVideoInterface::VideoInfo info {};
        if (!bink.GetInfo(m_pBink, info) || info.lFrameNumber >= info.lFrameCount)
            m_bEOF = true;
    }

    void ZWintelVideoBink::SetSize(uint32_t lWidth, uint32_t lHeight)
    {
        m_lResolution[0] = static_cast<int>(lWidth);
        m_lResolution[1] = static_cast<int>(lHeight);
    }

    bool ZWintelVideoBink::IsLastFrame()
    {
        if (!m_pBink)
            return true;
        const auto& bink = BinkVideoInterface::Interface::Instance();
        BinkVideoInterface::VideoInfo info {};
        return !bink.GetInfo(m_pBink, info) || info.lFrameNumber >= info.lFrameCount;
    }
}
