#pragma once

#include <cstdint>

#if defined(_WIN32)
#   define BINK_VIDEO_CALL __stdcall
#else
#   define BINK_VIDEO_CALL
#endif

namespace BinkVideoInterface
{
    struct BinkHandle;
    using HBINK = BinkHandle*;

    struct VideoInfo
    {
        uint32_t lWidth;
        uint32_t lHeight;
        uint32_t lFrameNumber;
        uint32_t lFrameCount;
    };

    class Interface final
    {
    public:
        static Interface& Instance();

        bool IsAvailable() const;
        HBINK Open(const char* pszFileName, uint32_t lFlags);
        bool GetInfo(HBINK pVideo, VideoInfo& rInfo) const;
        void Close(HBINK pVideo);
        bool Wait(HBINK pVideo);
        void DoFrame(HBINK pVideo);
        void CopyToBuffer(HBINK pVideo, void* pBuffer, int lPitch, int lHeight,
            int lDestX, int lDestY, uint32_t lFlags);
        void NextFrame(HBINK pVideo);
        void SetSoundSystem(void* pOpenDirectSound, void* pSoundSystem);
        void* OpenDirectSound(uintptr_t lParam);
        void SetVolume(HBINK pVideo, uint32_t lTrack, uint32_t lVolume);

    private:
        Interface();
        ~Interface();
        Interface(const Interface&) = delete;
        Interface& operator=(const Interface&) = delete;

        using OpenFn = HBINK (BINK_VIDEO_CALL*)(const char*, uint32_t);
        using CloseFn = void (BINK_VIDEO_CALL*)(HBINK);
        using WaitFn = int (BINK_VIDEO_CALL*)(HBINK);
        using DoFrameFn = void (BINK_VIDEO_CALL*)(HBINK);
        using CopyToBufferFn = void (BINK_VIDEO_CALL*)(HBINK, void*, int, int, int, int, uint32_t);
        using NextFrameFn = void (BINK_VIDEO_CALL*)(HBINK);
        using SetSoundSystemFn = void (BINK_VIDEO_CALL*)(void*, void*);
        using OpenDirectSoundFn = void* (BINK_VIDEO_CALL*)(uintptr_t);
        using SetVolumeFn = void (BINK_VIDEO_CALL*)(HBINK, uint32_t, uint32_t);

        void* m_hModule;
        OpenFn m_pOpen;
        CloseFn m_pClose;
        WaitFn m_pWait;
        DoFrameFn m_pDoFrame;
        CopyToBufferFn m_pCopyToBuffer;
        NextFrameFn m_pNextFrame;
        SetSoundSystemFn m_pSetSoundSystem;
        OpenDirectSoundFn m_pOpenDirectSound;
        SetVolumeFn m_pSetVolume;
    };
}

#undef BINK_VIDEO_CALL
