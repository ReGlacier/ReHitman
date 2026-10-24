#include <Glacier/Render/Video/ZWintelVideoBink.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Render/ZRenderX86.h>
#include <Glacier/Filesystem/ZSysFile.h>
#include <Glacier/ZUniAssert.h>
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
        if (m_bInitialized)
        {
            BinkVideoInterface::Interface::Instance().Close(m_pBink);
            static_cast<ZRenderX86*>(g_pSysInterface->WindowFirst)->DestroyOffscreenSurface();
        }
        m_bInitialized = false;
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
        if (!g_pSysFile->Exists(m_szFileName, false))
        {
            m_bEOF = true;
            return;
        }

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
        ZASSERT(m_pBink);
        BinkVideoInterface::VideoInfo info {};
        if (!m_pBink || !bink.GetInfo(m_pBink, info))
        {
            m_bEOF = true;
            return;
        }
        m_bInitialized = true;

        m_lVideoSize[0] = static_cast<int>(info.lWidth);
        m_lVideoSize[1] = static_cast<int>(info.lHeight);
        SetSize(info.lWidth, info.lHeight);
        auto* pRender = static_cast<ZRenderX86*>(g_pSysInterface->WindowFirst);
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

        InitializeOffscreenSurface();
    }

    void ZWintelVideoBink::InitializeOffscreenSurface()
    {
        auto* pRender = static_cast<ZRenderX86*>(g_pSysInterface->WindowFirst);
        int lPitch = 0;
        unsigned int lWidth = 0;
        int lHeight = 0;
        void* pSurface = pRender->LockOffscreenSurface(&lPitch, &lWidth, &lHeight, nullptr);
        auto* pRow = static_cast<unsigned char*>(pSurface);
        // PC clears the texels at creation, not the pitch padding.
        for (int i = 0; i < lHeight; ++i, pRow += lPitch)
            memset(pRow, 0, lWidth * 4u);
        pRender->UnlockOffscreenSurface(pSurface);
        m_lPlaybackStartTime = 0;
    }

    void ZWintelVideoBink::OnBeginPlay()
    {
        ZBaseVideo::OnBeginPlay();
        if (m_bInitialized)
            g_pSysInterface->WindowFirst->m_bFlipDisabled = true;
    }

    void ZWintelVideoBink::OnEndPlay()
    {
        ZBaseVideo::OnEndPlay();
        if (!m_bInitialized)
            return;

        auto* pRender = static_cast<ZRenderX86*>(g_pSysInterface->WindowFirst);
        for (int i = 0; i < 2; ++i)
        {
            int lPitch = 0;
            unsigned int lWidth = 0;
            int lHeight = 0;
            void* pSurface = pRender->LockOffscreenSurface(&lPitch, &lWidth, &lHeight, nullptr);
            memset(pSurface, 0, lPitch * lHeight);
            pRender->UnlockOffscreenSurface(pSurface);
            pRender->BeginScene();
            pRender->ClearViewport(1, 0);
            pRender->BlitOffscreenSurface();
            pRender->EndScene();
            g_pSysInterface->WindowFirst->Update();
            pRender->Flip();
        }

        g_pSysInterface->WindowFirst->m_bFlipDisabled = false;
        for (int i = 0; i < 2; ++i)
        {
            pRender->ClearViewport(1, 0);
            pRender->Flip();
        }
    }

    void ZWintelVideoBink::ShowNextFrame()
    {
        if (!m_bInitialized || !m_pBink || g_bd3dDeviceLost)
            return;

        auto& bink = BinkVideoInterface::Interface::Instance();
        if (!m_lPlaybackStartTime)
            m_lPlaybackStartTime = g_pSysInterface->m_fRealTime.secs;

        while (bink.Wait(m_pBink))
        {
        }

        bink.DoFrame(m_pBink);
        auto* pRender = static_cast<ZRenderX86*>(g_pSysInterface->WindowFirst);

        int lPitch = 0;
        unsigned int lWidth = 0;
        int lHeight = 0;
        void* pSurface = pRender->LockOffscreenSurface(&lPitch, &lWidth, &lHeight, nullptr);
        const unsigned int lOffsetX = (lWidth - static_cast<unsigned int>(m_lVideoSize[0])) >> 1;
        const unsigned int lOffsetY = (static_cast<unsigned int>(lHeight) - static_cast<unsigned int>(m_lVideoSize[1])) >> 1;
        bink.CopyToBuffer(m_pBink, pSurface, lPitch, lHeight, lOffsetX, lOffsetY, 0x80000005u);
        pRender->UnlockOffscreenSurface(pSurface);

        pRender->BeginScene();
        pRender->ClearViewport(1, 0);
        pRender->BlitOffscreenSurface();

        TIMETYPE playbackTime;
        playbackTime.secs = g_pSysInterface->m_fRealTime.secs - m_lPlaybackStartTime;
        UpdateSubtitles(playbackTime);

        pRender->EndScene();
        g_pSysInterface->WindowFirst->Update();
        pRender->Flip();

        bink.NextFrame(m_pBink);
        BinkVideoInterface::VideoInfo info {};
        if (bink.GetInfo(m_pBink, info) && info.lFrameNumber == info.lFrameCount)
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
