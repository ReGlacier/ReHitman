#include <Glacier/Audio/ZIOStream.h>
#include <Glacier/Audio/ZIOStreamer.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/Audio/ZSoundGraph.h>
#include <Glacier/Audio/ZSynth.h>
#include <Glacier/Audio/ZSynthDS.h>
#include <Glacier/Audio/ZSoundBufferWintel.h>
#include <Glacier/Audio/ZSoundBufferDS.h>
#include <Glacier/Audio/ZSoundObjectControllers.h>
#include <Glacier/Audio/ZGroupControlledUpdater.h>
#include <Glacier/Audio/IAudioUserOptions.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Audio/ZAudio_Definitions.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/Com/ComValueInfo.h>
#include <BloodMoney/Game/UI/ZHM3OpenMenu.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ZMemoryOutputStream.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/Serializer/ZPackedOutput.h>
#include <Glacier/Audio/SSoundDataInfo.h>
#include <Glacier/Audio/ZUpdaterRegistry.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <Tests/EngineFixture.h>
#include <Glacier/ZSTL/ZBlockAlloc.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>

#include <dsound.h>
#include <cstring>
#include <type_traits>

using namespace Glacier;

namespace
{
    class TestIOStreamer final : public ZIOStreamer
    {
    public:
        uint32_t GetFileHandle(const char*) override
        {
            return 1;
        }

        bool Busy() override
        {
            return false;
        }

        void IssueRead() override
        {
        }
    };

    class TestSoundBuffer final : public _ZSoundBuffer
    {
    public:
        explicit TestSoundBuffer(ZSynth* _synth)
            : _ZSoundBuffer(_synth)
        {
        }

        void Render() override
        {
            m_bRendered = true;
        }

        void Start() override
        {
            m_bStarted = true;
            m_bPlaying = true;
        }

        bool m_bRendered = false;
        bool m_bStarted = false;
    };

    // Borrowed public libvorbis PCM storage: exercise Run's native continuation
    // states without a device, encoded asset, or replacement codec implementation.
    class VorbisPCMProbe
    {
    public:
        VorbisPCMProbe()
        {
            for (int i = 0; i < 12; ++i)
            {
                Left[i] = static_cast<float>(i) / 16.0f;
                Right[i] = -Left[i];
            }
            Decoder.m_pStream = &Input;
            Decoder.m_VorbisInfo.channels = 2;
            Decoder.m_VorbisInfo.rate = 44100;
            auto& dsp = Decoder.m_VorbisDSPState;
            dsp.vi = &Decoder.m_VorbisInfo;
            dsp.pcm = Channels;
            dsp.pcmret = Returned;
            dsp.pcm_current = 12;
            dsp.pcm_returned = 0;
            Decoder.m_iPCMSamples = vorbis_synthesis_pcmout(&dsp, &Decoder.m_ppPCM);
            Decoder.m_iDecodeState = 3;
            Decoder.m_iPCMCount = 4;
            Decoder.m_iPCMOffset = 3;
            ogg_sync_init(&Decoder.m_OggSyncState);
            ogg_stream_init(&Decoder.m_OggStreamState, 73);
        }
        ~VorbisPCMProbe()
        {
            ogg_stream_clear(&Decoder.m_OggStreamState);
            ogg_sync_clear(&Decoder.m_OggSyncState);
            // DSP PCM is borrowed; do not ask vorbis_dsp_clear to free these arrays.
        }

        ZVorbisStream Decoder{};
        ZIOStream Input{};
        float Left[12]{};
        float Right[12]{};
        float* Channels[2]{Left, Right};
        float* Returned[2]{};
    };

    class TestADPCMBuffer final : public ZSoundBufferWintel
    {
    public:
        TestADPCMBuffer(ZSynth* synth, const SWaveHeader* wave, ZIOStream* stream)
            : ZSoundBufferWintel(synth)
        {
            m_rWave = wave;
            m_pStream = stream;
            m_eBufferType = stream ? SBT_DISCSTREAM : SBT_NORMAL;
        }

        void SetOutput(int16_t* output, int firstSamples, int secondSamples = 0)
        {
            m_Output = output;
            m_FirstSize = firstSamples * sizeof(int16_t);
            m_SecondSize = secondSamples * sizeof(int16_t);
            m_lBufferSize = m_FirstSize + m_SecondSize;
        }

        void Update(SStartSound3D*) override {}
        void Update(SStartSound2D*) override {}
        void Update(SStartSound*) override {}
        void UnlockBuffer(void*, int, void*, int) override {}
        bool LockBuffer(int offset, int size, void** first, int* firstSize,
            void** second, int* secondSize) override
        {
            EXPECT_EQ(offset, 0);
            EXPECT_EQ(size, m_lBufferSize);
            *first = m_Output;
            *firstSize = m_FirstSize;
            *second = m_SecondSize ? reinterpret_cast<char*>(m_Output) + m_FirstSize : nullptr;
            *secondSize = m_SecondSize;
            return true;
        }

    private:
        int16_t* m_Output = nullptr;
        int m_FirstSize = 0;
        int m_SecondSize = 0;
    };

    // In-memory COM endpoint: exercise the real DS buffer methods without a device.
    class BriefingDSBuffer final : public IDirectSoundBuffer
    {
    public:
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
        ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
        ULONG STDMETHODCALLTYPE Release() override { return 1; }
        HRESULT STDMETHODCALLTYPE GetCaps(DSBCAPS*) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetCurrentPosition(DWORD* play, DWORD* write) override
        {
            if (play) *play = Cursor;
            if (write) *write = Cursor;
            return DS_OK;
        }
        HRESULT STDMETHODCALLTYPE GetFormat(WAVEFORMATEX*, DWORD, DWORD*) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetVolume(LONG* volume) override { *volume = Volume; return DS_OK; }
        HRESULT STDMETHODCALLTYPE GetPan(LONG*) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetFrequency(DWORD* frequency) override { *frequency = Frequency; return DS_OK; }
        HRESULT STDMETHODCALLTYPE GetStatus(DWORD* status) override { *status = Status; return DS_OK; }
        HRESULT STDMETHODCALLTYPE Initialize(IDirectSound*, const DSBUFFERDESC*) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Lock(DWORD offset, DWORD size, void** first, DWORD* firstSize,
            void** second, DWORD* secondSize, DWORD flags) override
        {
            EXPECT_EQ(flags, 0u);
            EXPECT_LE(offset + size, sizeof(PCM));
            if (offset + size > sizeof(PCM)) return DSERR_INVALIDPARAM;
            ++Locks;
            LastLockOffset = offset;
            LastLockSize = size;
            *first = reinterpret_cast<char*>(PCM) + offset;
            *firstSize = size;
            *second = nullptr;
            *secondSize = 0;
            return DS_OK;
        }
        HRESULT STDMETHODCALLTYPE Play(DWORD reserved, DWORD priority, DWORD flags) override
        {
            EXPECT_EQ(reserved, 0u);
            EXPECT_EQ(priority, 0u);
            ++Plays;
            PlayFlags = flags;
            Status = DSBSTATUS_PLAYING | ((flags & DSBPLAY_LOOPING) ? DSBSTATUS_LOOPING : 0);
            return DS_OK;
        }
        HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD position) override
        {
            ++Positions;
            Cursor = position;
            return DS_OK;
        }
        HRESULT STDMETHODCALLTYPE SetFormat(const WAVEFORMATEX*) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE SetVolume(LONG volume) override { Volume = volume; return DS_OK; }
        HRESULT STDMETHODCALLTYPE SetPan(LONG) override { return DS_OK; }
        HRESULT STDMETHODCALLTYPE SetFrequency(DWORD frequency) override { Frequency = frequency; return DS_OK; }
        HRESULT STDMETHODCALLTYPE Stop() override { Status = 0; return DS_OK; }
        HRESULT STDMETHODCALLTYPE Unlock(void*, DWORD, void*, DWORD) override { ++Unlocks; return DS_OK; }
        HRESULT STDMETHODCALLTYPE Restore() override { return E_NOTIMPL; }

        int16_t PCM[3552]{};
        DWORD Cursor = 0;
        DWORD Frequency = 0;
        DWORD Status = 0;
        DWORD PlayFlags = 0;
        DWORD LastLockOffset = 0;
        DWORD LastLockSize = 0;
        LONG Volume = 0;
        int Locks = 0;
        int Unlocks = 0;
        int Plays = 0;
        int Positions = 0;
    };

    class BriefingIOStreamer final : public ZIOStreamer
    {
    public:
        uint32_t GetFileHandle(const char*) override { return 1; }
        bool Busy() override { return false; }
        void IssueRead() override
        {
            auto& read = m_CurrentStream;
            if (read.m_bMetaData)
            {
                // Deliberately non-audio bytes expose any metadata sent to IMA.
                std::memset(read.m_pLoadBuffer, 0x7F, read.m_lLoadSize);
                std::memcpy(read.m_pLoadBuffer, "LIP ", 4);
                return;
            }
            std::memset(read.m_pLoadBuffer, 0, read.m_lLoadSize);
            const uint32_t relative = read.m_lLoadOffset - 0x3C33EC00u;
            const uint32_t audioOffset = relative / 0x9000 * 0x8000 + relative % 0x9000 - 0x1000;
            for (int offset = 0; offset + 4 <= read.m_lLoadSize; offset += 1024)
            {
                const uint32_t predictor = ((audioOffset + offset) / 1024 % 2) ? 2000 : 1000;
                std::memcpy(static_cast<uint8_t*>(read.m_pLoadBuffer) + offset, &predictor, sizeof(predictor));
            }
        }
    };

    class ProbeSynthDS final : public ZSynthDS
    {
    public:
        ProbeSynthDS() { m_lNumBuffers = 0; }

        SWaveHeader* GetWaveHeader(int offset) override
        {
            ++m_HeaderVisits;
            m_LastHeaderOffset = offset;
            // Exercise command consumption without allocating a real DirectSound buffer.
            return nullptr;
        }

        int m_HeaderVisits = 0;
        int m_LastHeaderOffset = 0;
    };

    class CountedSynthBuffer final : public _ZSoundBuffer
    {
    public:
        CountedSynthBuffer(ZSynth* synth, int* destroyed)
            : _ZSoundBuffer(synth), m_Destroyed(destroyed) {}
        ~CountedSynthBuffer() override { ++*m_Destroyed; }

    private:
        int* m_Destroyed;
    };

    SWaveHeader MakeADPCMWave(int samples, int samplesPerBlock = 9)
    {
        SWaveHeader wave{};
        wave.m_iDataType = 17;
        wave.m_lSampleRate = 22050;
        wave.m_lBitsPerSample = 16;
        wave.m_lNumChannels = 1;
        wave.m_lNumSamples = samples;
        wave.m_lDataSize = samples * sizeof(int16_t);
        wave.m_lSamplesPerBlock = samplesPerBlock;
        wave.m_lBlockAlign = 4 + (samplesPerBlock - 1) / 2;
        wave.m_lPackedSize = (samples + samplesPerBlock - 1) / samplesPerBlock * wave.m_lBlockAlign;
        return wave;
    }

    class ScopedSoundDllBinding
    {
    public:
        ScopedSoundDllBinding(ZSysInterface& sys, ZSoundDllBase* soundDll)
            : m_Sys(sys), m_Previous(sys.m_pSoundDll)
        {
            m_Sys.m_pSoundDll = soundDll;
        }

        ~ScopedSoundDllBinding()
        {
            m_Sys.m_pSoundDll = m_Previous;
        }

    private:
        ZSysInterface& m_Sys;
        ZDllBase* m_Previous;
    };

    class ScopedActiveSoundPlayback
    {
    public:
        ScopedActiveSoundPlayback(ZSysInterface& sys, ZDllSoundWintel& soundDll, HWND foreground)
            : m_Sys(sys), m_SoundDll(soundDll), m_PreviousActive(sys.m_lIsActive)
            , m_PreviousWindow(sys.MainhWnd)
        {
            m_Sys.m_lIsActive = 1;
            m_Sys.MainhWnd = foreground;
        }

        ~ScopedActiveSoundPlayback()
        {
            // Fatal assertions must also stop the worker before bank storage or globals go away.
            m_SoundDll.End();
            m_Sys.MainhWnd = m_PreviousWindow;
            m_Sys.m_lIsActive = m_PreviousActive;
        }

    private:
        ZSysInterface& m_Sys;
        ZDllSoundWintel& m_SoundDll;
        int32_t m_PreviousActive;
        void* m_PreviousWindow;
    };

    class ScopedAudioEvents
    {
    public:
        ScopedAudioEvents()
            : m_FrameReady(g_hFrameReady)
            , m_SoundEngineReady(g_hSoundEngineReady)
            , m_CmdFrameProcessed(g_hCmdFrameProcessed)
        {
            g_hFrameReady = nullptr;
            g_hSoundEngineReady = nullptr;
            g_hCmdFrameProcessed = nullptr;
        }

        ~ScopedAudioEvents()
        {
            if (g_hFrameReady)
                CloseHandle(g_hFrameReady);
            if (g_hSoundEngineReady)
                CloseHandle(g_hSoundEngineReady);
            if (g_hCmdFrameProcessed)
                CloseHandle(g_hCmdFrameProcessed);
            g_hFrameReady = m_FrameReady;
            g_hSoundEngineReady = m_SoundEngineReady;
            g_hCmdFrameProcessed = m_CmdFrameProcessed;
        }

        bool CreateHandshakeEvents()
        {
            g_hFrameReady = CreateEventA(nullptr, false, false, nullptr);
            g_hSoundEngineReady = CreateEventA(nullptr, false, false, nullptr);
            g_hCmdFrameProcessed = CreateEventA(nullptr, true, true, nullptr);
            return g_hFrameReady && g_hSoundEngineReady && g_hCmdFrameProcessed;
        }

    private:
        HANDLE m_FrameReady;
        HANDLE m_SoundEngineReady;
        HANDLE m_CmdFrameProcessed;
    };

    class ScopedSoundConfiguration
    {
    public:
        ScopedSoundConfiguration(ZSysInterface& sys, CConfiguration* configuration)
            : m_Sys(sys), m_Previous(sys.m_pConfiguration)
        {
            m_Sys.m_pConfiguration = configuration;
        }
        ~ScopedSoundConfiguration() { m_Sys.m_pConfiguration = m_Previous; }

    private:
        ZSysInterface& m_Sys;
        CConfiguration* m_Previous;
    };

    class ScopedSoundOption
    {
    public:
        ScopedSoundOption(ZSysInterface& sys, const char* name, const char* value)
            : m_Sys(sys), m_Name(name)
        {
            char* previous = nullptr;
            m_HadPrevious = ZSysInterface::GetOption(m_Name, &previous);
            m_Previous = previous ? previous : "";
            if (value)
                m_Sys.SetOption(m_Name, value);
            else
                m_Sys.RemoveOption(m_Name);
        }
        ~ScopedSoundOption()
        {
            if (m_HadPrevious)
                m_Sys.SetOption(m_Name, static_cast<const char*>(m_Previous));
            else
                m_Sys.RemoveOption(m_Name);
        }

    private:
        ZSysInterface& m_Sys;
        const char* m_Name;
        MYSTR m_Previous;
        bool m_HadPrevious = false;
    };

    class ObservedSoundInitializationDll final : public ZDllSoundWintel
    {
    public:
        bool InstallSynthesizer() override
        {
            ++m_InstallCalls;
            m_ClosingAtInstall = m_bClosing;
            m_ListenerModeAtInstall = m_eListenerMode;
            return m_InstallResult;
        }

        bool m_InstallResult = true;
        int m_InstallCalls = 0;
        bool m_ClosingAtInstall = true;
        EListenerMode m_ListenerModeAtInstall = LISTENER_MODE_DEFAULT;
    };

    class ObservedSoundHandshakeDll final : public ZDllSoundWintel
    {
    public:
        bool ProcessSynthCmd(const char* command) override
        {
            ++m_ResultCalls;
            m_ResultType = reinterpret_cast<const SSynthCmdBase*>(command)->m_lType;
            m_CommandPointerAtResult = m_pSynthCmd;
            m_CommandTypeAtResult = reinterpret_cast<const SSynthCmdBase*>(m_pSynthCmdBuffer)->m_lType;
            return true;
        }

        int m_ResultCalls = 0;
        uint32_t m_ResultType = 0;
        char* m_CommandPointerAtResult = nullptr;
        uint32_t m_CommandTypeAtResult = 0;
    };

    class ScopedDummySynthBinding
    {
    public:
        ScopedDummySynthBinding(ZDllSoundWintel& soundDll, ZSynthDS& synth)
            : m_SoundDll(soundDll), m_Synth(synth), m_Previous(soundDll.m_pSynth)
        {
            std::memcpy(m_PreviousResult, m_Synth.GetResultFrameBuffer(), sizeof(m_PreviousResult));
            m_SoundDll.m_pSynth = &m_Synth;
        }
        ~ScopedDummySynthBinding()
        {
            std::memcpy(m_Synth.GetResultFrameBuffer(), m_PreviousResult, sizeof(m_PreviousResult));
            // The DLL must not FreeSynth/delete the stack synth during teardown, including ASSERT exits.
            m_SoundDll.m_pSynth = m_Previous;
        }

        void QueueResult()
        {
            struct Result
            {
                SSynthCmdBase command;
                uint32_t reference;
            } result{{0x1003, sizeof(Result)}, 0x1234};
            const SSynthCmdBase end{0x10000, sizeof(SSynthCmdBase)};
            char* buffer = m_Synth.GetResultFrameBuffer();
            std::memcpy(buffer, &result, sizeof(result));
            std::memcpy(buffer + sizeof(result), &end, sizeof(end));
        }

    private:
        ZDllSoundWintel& m_SoundDll;
        ZSynthDS& m_Synth;
        ZSynthWintel* m_Previous;
        char m_PreviousResult[3 * sizeof(SSynthCmdBase)];
    };

    class ObservedBankSubmitDll final : public ZDllSoundWintel
    {
    public:
        enum Step { ReadyCheck, Send };

        ObservedBankSubmitDll()
        {
            m_pSynthCmdBuffer = m_Input;
            m_pSynthCmd = m_Input;
            m_lSynthCmdBufferSize = sizeof(m_Input);
            m_bSoundInitialized = true;
        }

        void UseNativeHandshake()
        {
            m_UseNativeHandshake = true;
            m_pSynthCmdBuffer = ZSynth::GetSharedInputFrameBuffer();
            m_pSynthCmd = m_pSynthCmdBuffer;
            m_lSynthCmdBufferSize = 0x10000;
        }

        void ProcessSynthCmdArray() override
        {
            if (m_UseNativeHandshake)
                ZDllSoundWintel::ProcessSynthCmdArray();
        }

        bool SynthModuleReady() override
        {
            if (!m_ReadyChecks)
                m_CommandPointerAtFirstReady = m_pSynthCmd;
            ++m_ReadyChecks;
            Record(ReadyCheck);
            return m_UseNativeHandshake ? ZDllSoundWintel::SynthModuleReady() : true;
        }

        bool SendCmdFrameBuffer() override
        {
            ++m_SendCalls;
            Record(Send);
            m_CommandBytesAtSend = static_cast<int>(m_pSynthCmd - m_pSynthCmdBuffer);
            m_SubmittedSize = m_CommandBytesAtSend + sizeof(SSynthCmdBase);
            EXPECT_GE(m_CommandBytesAtSend, 0);
            EXPECT_LE(m_SubmittedSize, sizeof(m_Submitted));
            if (m_CommandBytesAtSend < 0 || m_SubmittedSize > sizeof(m_Submitted))
                return false;
            std::memcpy(m_Submitted, m_pSynthCmdBuffer, m_SubmittedSize);
            return m_UseNativeHandshake ? ZDllSoundWintel::SendCmdFrameBuffer() : m_SendResult;
        }

        void SendSynthCmd(int command) override
        {
            ++m_SendSynthCmdCalls;
            m_LastSynthCmd = command;
            if (command == 0x81)
            {
                EXPECT_EQ(m_ObjectManager.GetNumAllocated(), 0);
                EXPECT_EQ(m_RefTabB.Count(), 0);
                EXPECT_EQ(m_RefTabA.Count(), 0);
                EXPECT_FALSE(IsPaused());
            }
            ZDllSound::SendSynthCmd(command);
        }

        void SeedPendingCommands()
        {
            const SSynthCmdBase pending{0x45, sizeof(SSynthCmdBase)};
            std::memcpy(m_pSynthCmdBuffer, &pending, sizeof(pending));
            m_pSynthCmd = m_pSynthCmdBuffer + 0x40;
        }

        bool m_SendResult = true;
        int m_SendCalls = 0;
        int m_ReadyChecks = 0;
        int m_SendSynthCmdCalls = 0;
        int m_LastSynthCmd = 0;
        int m_CommandBytesAtSend = 0;
        int m_SubmittedSize = 0;
        char* m_CommandPointerAtFirstReady = nullptr;
        Step m_Steps[8]{};
        int m_StepCount = 0;
        alignas(SSynthCmdBase) char m_Submitted[0x400]{};

    private:
        void Record(Step step)
        {
            if (m_StepCount < 8)
                m_Steps[m_StepCount] = step;
            ++m_StepCount;
        }

        bool m_UseNativeHandshake = false;
        alignas(SSynthCmdBase) char m_Input[0x400]{};
    };

    class CountedSoundUpdater final : public SoundObject::ZUpdater
    {
    public:
        explicit CountedSoundUpdater(int* count, int* ended = nullptr, int* updated = nullptr)
            : m_Count(count), m_Ended(ended), m_Updated(updated) {}
        ~CountedSoundUpdater() override { ++*m_Count; }
        void End() override { if (m_Ended != nullptr) ++*m_Ended; }
        void Update() override { if (m_Updated != nullptr) ++*m_Updated; }

    private:
        int* m_Count;
        int* m_Ended;
        int* m_Updated;
    };

    class GrowingSoundUpdater final : public SoundObject::ZUpdater
    {
    public:
        GrowingSoundUpdater(stlp::vector<SoundObject::ZUpdater*>* updaters,
            SoundObject::ZUpdater* appended, int* ended)
            : m_Updaters(updaters), m_Appended(appended), m_Ended(ended) {}
        void End() override
        {
            ++*m_Ended;
            m_Updaters->push_back(m_Appended);
        }
    private:
        stlp::vector<SoundObject::ZUpdater*>* m_Updaters;
        SoundObject::ZUpdater* m_Appended;
        int* m_Ended;
    };

    class SelfDisablingSoundUpdater final : public SoundObject::ZUpdater
    {
    public:
        explicit SelfDisablingSoundUpdater(int* updated) : m_Updated(updated) {}
        void Update() override
        {
            ++*m_Updated;
            SetEnabled(false);
        }
    private:
        int* m_Updated;
    };

    class ObservedSoundPoolDll final : public ZDllSoundWintel
    {
    public:
        explicit ObservedSoundPoolDll(int* cleanupCount) : m_CleanupCount(cleanupCount) {}

        void DeleteRefChain(uint32_t chain) override
        {
            ++m_StopCalls;
            m_CleanupCountAtStop = *m_CleanupCount;
            ZDllSound::DeleteRefChain(chain);
        }

        void NotifyStopped(ZREF chain, SSndMsg* message) override
        {
            m_NotifiedChain = chain;
            m_StoppedMessage = *message;
            ++m_NotificationCalls;
        }

        void DeleteSnd(ZREF reference) override
        {
            m_ReleaseOrder[m_ReleaseCalls] = reference;
            ++m_ReleaseCalls;
            m_LastReleasedRef = reference;
            m_CleanupCountAtRelease = *m_CleanupCount;
            ZDllSound::DeleteSnd(reference);
        }

        int m_StopCalls = 0;
        int m_ReleaseCalls = 0;
        int m_CleanupCountAtStop = -1;
        int m_CleanupCountAtRelease = -1;
        ZREF m_LastReleasedRef = 0;
        ZREF m_ReleaseOrder[8]{};
        ZREF m_NotifiedChain = 0;
        SSndMsg m_StoppedMessage{};
        int m_NotificationCalls = 0;

    private:
        int* m_CleanupCount;
    };

    void AddCountedSoundController(ZSoundObject* object, int* count)
    {
        auto* owner = ZUniMemory::New<SoundObject::ZControllerOwner>();
        owner->m_pPackedAudioObject = nullptr;
        owner->m_Controllers.push_back(ZUniMemory::New<CountedSoundUpdater>(count));
        object->m_pControllers->m_Controllers.push_back(owner);
    }

    void SetPackedSoundBytes(SSound& sound, uint8_t source, uint8_t volume,
        uint8_t flags, uint8_t distanceModel, uint8_t loops)
    {
        // PC 0x4FA370 reads these bytes at 0x26..0x2A, not the legacy declared fields.
        auto* bytes = reinterpret_cast<unsigned char*>(&sound);
        bytes[0x26] = source;
        bytes[0x27] = volume;
        bytes[0x28] = flags;
        bytes[0x29] = distanceModel;
        bytes[0x2A] = loops;
    }

    struct PackedPlaybackBank
    {
        uint32_t m_InfoOffset{};
        SSoundDataInfo m_Info{};
        SSound m_Sounds[3]{};
        SWave m_Waves[3]{};
        SSoundSet m_Set{};
        SSoundSet m_NestedSet{};
        uint32_t m_Entries[3]{};
        uint32_t m_NestedEntries[2]{};
        SSoundSequence m_Sequence{};
        SSequenceKey m_Keys[2]{};

        PackedPlaybackBank()
        {
            m_InfoOffset = Offset(&m_Info);
            for (int i = 0; i < 3; ++i)
            {
                auto& sound = m_Sounds[i];
                sound.m_lWaveOffset = Offset(&m_Waves[i]);
                SetPackedSoundBytes(sound, ZSoundObject::SOURCE_2D, 100, 0, 0, 0);
                sound.m_fMinDist = 1.0f;
                sound.m_InnerConeAngle = 360;
                sound.m_OuterConeAngle = 360;
                m_Waves[i].m_lHeaderOffset = (0x100 + i * sizeof(SWaveHeader)) | 1u;
                m_Waves[i].m_fDuration = 2.0f + i;
                m_Entries[i] = Offset(&sound);
            }
            m_Set.m_Entries.m_lEntryOffset = Offset(m_Entries);
            m_Set.m_Entries.m_lEntryCount = 3;
            m_Set.m_Entries.m_lEntryCapacity = 3;
            m_NestedEntries[0] = Offset(&m_Set);
            m_NestedEntries[1] = Offset(&m_Sounds[2]);
            m_NestedSet.m_Entries.m_lEntryOffset = Offset(m_NestedEntries);
            m_NestedSet.m_Entries.m_lEntryCount = 2;
            m_NestedSet.m_Entries.m_lEntryCapacity = 2;
            m_Sequence.m_Keys.m_lEntryOffset = Offset(m_Keys);
            m_Sequence.m_Keys.m_lEntryCount = 2;
            m_Sequence.m_Keys.m_lEntryCapacity = 2;
            m_Keys[0] = {0, 0, static_cast<uint32_t>(Offset(&m_Sounds[0]))};
            m_Keys[1] = {0, 1024, static_cast<uint32_t>(Offset(&m_Sounds[1]))};
        }

        int Offset(const void* object) const
        {
            return static_cast<int>(static_cast<const char*>(object) - reinterpret_cast<const char*>(this));
        }
    };

    class ScopedPoolSoundCleanup
    {
    public:
        explicit ScopedPoolSoundCleanup(ZDllSoundWintel& dll, ZREF reference = 0)
            : m_Reference(reference), m_Dll(dll) {}
        ~ScopedPoolSoundCleanup()
        {
            if (!m_Reference)
                return;
            if (auto* object = m_Dll.SRefToPtr(m_Reference))
            {
                m_Dll.RemovePlayBuffer(m_Reference);
                ZSoundObject::DestroyAndRelease(object);
            }
        }

        ZREF m_Reference;

    private:
        ZDllSoundWintel& m_Dll;
    };

    struct PackedGroupPlaybackBank
    {
        enum Group { Master, MusicUser, Music, SFXUser, SFX, GroupCount };

        uint32_t m_InfoOffset{};
        SSoundDataInfo m_Info{};
        // The verified 0xC prefix is followed by type tables, not another C++ info struct.
        uint8_t m_TypeTables[0xD0 - sizeof(SSoundDataInfo)]{};
        SSound m_Sound{};
        SWave m_Wave{};
        SSoundGroup m_Groups[GroupCount]{};
        uint32_t m_GroupEntries[GroupCount]{};
        uint32_t m_Children[4]{};
        uint32_t m_Actives[GroupCount][4]{};
        uint32_t m_ControllerEntries[2]{};
        int32_t m_UnsupportedController{17};
        SoundObject::ZGroupControlledUpdater::ZPacked m_GroupController{18, 0};
        char m_Names[40]{"Master\0Music_User\0Music\0SFX_User\0SFX"};

        PackedGroupPlaybackBank()
        {
            static_assert(sizeof(SSoundDataInfo) == 0xC);
            static_assert(offsetof(PackedGroupPlaybackBank, m_TypeTables)
                == offsetof(PackedGroupPlaybackBank, m_Info) + 0xC);
            static_assert(offsetof(PackedGroupPlaybackBank, m_Sound)
                == offsetof(PackedGroupPlaybackBank, m_Info) + 0xD0);
            m_InfoOffset = Offset(&m_Info);
            m_Info.m_DefaultGroup = Offset(&m_Groups[SFX]);
            // These are the same PC type-23 table accesses used by IAudioUserOptions.
            const uint32_t groupCount = GroupCount;
            const uint32_t groupEntries = Offset(m_GroupEntries);
            auto* info = reinterpret_cast<char*>(this) + m_InfoOffset;
            std::memcpy(info + 4 * (23 + 3), &groupCount, sizeof(groupCount));
            std::memcpy(info + 112 + 4 * 23, &groupEntries, sizeof(groupEntries));

            const uint32_t nameOffsets[] = {0, 7, 18, 24, 33};
            for (int i = 0; i < GroupCount; ++i)
            {
                auto& group = m_Groups[i];
                m_GroupEntries[i] = Offset(&group);
                group.m_NameOffset = Offset(m_Names) + nameOffsets[i];
                group.m_Values.m_fVolumeAttenuation = 1.0f;
                group.m_Values.m_lMaxChannels = 4;
                group.m_Actives.m_lEntryOffset = Offset(m_Actives[i]);
                group.m_Actives.m_lEntryCapacity = 4;
                group.m_bUseMaxChannelsPlaying = true;
            }
            m_Groups[Master].m_Values.m_fVolumeAttenuation = 0.9f;
            m_Groups[Music].m_Values.m_fVolumeAttenuation = 0.7f;
            m_Groups[MusicUser].m_bExposeToUser = true;
            m_Groups[SFXUser].m_bExposeToUser = true;
            m_Groups[SFX].m_bIsDefault = true;
            m_Groups[MusicUser].m_MasterOffset = m_GroupEntries[Master];
            m_Groups[SFXUser].m_MasterOffset = m_GroupEntries[Master];
            m_Groups[Music].m_MasterOffset = m_GroupEntries[MusicUser];
            m_Groups[SFX].m_MasterOffset = m_GroupEntries[SFXUser];
            m_Children[0] = m_GroupEntries[MusicUser];
            m_Children[1] = m_GroupEntries[SFXUser];
            m_Children[2] = m_GroupEntries[Music];
            m_Children[3] = m_GroupEntries[SFX];
            m_Groups[Master].m_Childs.m_lEntryOffset = Offset(&m_Children[0]);
            m_Groups[Master].m_Childs.m_lEntryCount = 2;
            m_Groups[Master].m_Childs.m_lEntryCapacity = 2;
            m_Groups[MusicUser].m_Childs.m_lEntryOffset = Offset(&m_Children[2]);
            m_Groups[SFXUser].m_Childs.m_lEntryOffset = Offset(&m_Children[3]);
            for (const int i : {MusicUser, SFXUser})
            {
                m_Groups[i].m_Childs.m_lEntryCount = 1;
                m_Groups[i].m_Childs.m_lEntryCapacity = 1;
            }
            for (int i = 0; i < GroupCount; ++i)
            {
                m_Groups[i].m_CalculatedValues = m_Groups[i].m_Values;
                float gain = m_Groups[i].m_Values.m_fVolumeAttenuation;
                for (uint32_t parent = m_Groups[i].m_MasterOffset; parent;)
                {
                    const auto* group = reinterpret_cast<const SSoundGroup*>(
                        reinterpret_cast<const char*>(this) + parent);
                    gain *= group->m_Values.m_fVolumeAttenuation;
                    parent = group->m_MasterOffset;
                }
                m_Groups[i].m_CalculatedValues.m_fVolumeAttenuation = gain;
            }

            m_Sound.m_lControllerOffset = Offset(m_ControllerEntries);
            m_Sound.m_lControllerCount = 2;
            m_ControllerEntries[0] = Offset(&m_UnsupportedController);
            m_ControllerEntries[1] = Offset(&m_GroupController);
            m_GroupController.m_lGroupOffset = m_GroupEntries[Music];
            m_Sound.m_lWaveOffset = Offset(&m_Wave);
            SetPackedSoundBytes(m_Sound, ZSoundObject::SOURCE_2D, 100, 1, 0, 1);
            m_Sound.m_fMinDist = 1.0f;
            m_Sound.m_InnerConeAngle = 360;
            m_Sound.m_OuterConeAngle = 360;
            m_Wave.m_lHeaderOffset = 0x101;
            m_Wave.m_fDuration = 0.1f;
        }

        uint32_t Offset(const void* object) const
        {
            return static_cast<uint32_t>(static_cast<const char*>(object)
                - reinterpret_cast<const char*>(this));
        }
    };

    struct PackedProducerBank : PackedPlaybackBank
    {
        SSoundDef m_OSD{};
        SSoundDef m_Effects{};
        uint32_t m_OSDEntries[6]{};

        PackedProducerBank()
        {
            // Only the actual keyboard/click enum entries are populated: a wrong ID must fail.
            m_OSDEntries[4] = Offset(&m_Sounds[0]);
            m_OSDEntries[5] = Offset(&m_Sounds[1]);
            m_OSD.m_Entries.m_lEntryOffset = Offset(m_OSDEntries);
            m_OSD.m_Entries.m_lEntryCount = 6;
            m_OSD.m_Entries.m_lEntryCapacity = 6;
            m_Effects.m_Entries.m_lEntryOffset = Offset(m_Entries);
            m_Effects.m_Entries.m_lEntryCount = 3;
            m_Effects.m_Entries.m_lEntryCapacity = 3;
        }
    };

    // Stack-owned events still require the metadata initialization normally done by the rout factory.
    class ProducerDefinitions final : public ZAudio_Definitions
    {
    public:
        ProducerDefinitions()
        {
            InitBaseConRout(ZBaseConRout::GetFactory().Find("Audio_Definitions"));
        }
    };

    class AudioDefinitionInput final : public ZInputStreamBase
    {
    public:
        explicit AudioDefinitionInput(const ZMemoryOutputStream& memory)
            : m_Data(memory.m_First->m_Data), m_Size(memory.m_Index)
        {
            EXPECT_EQ(memory.m_First, memory.m_Last);
            m_ChangeEndianness = false;
        }

        uint32_t ReadRaw(char* address, uint32_t size) override
        {
            const uint32_t count = size < m_Size - m_Position ? size : m_Size - m_Position;
            if (count)
                std::memcpy(address, m_Data + m_Position, count);
            m_Position += count;
            return count;
        }

        uint32_t ReadChangeEndianness(char* address, uint32_t size, uint32_t mask) override
        {
            const uint32_t count = size < m_Size - m_Position ? size : m_Size - m_Position;
            for (uint32_t i = 0; i < count; ++i)
                address[i ^ mask] = static_cast<char>(m_Data[m_Position++]);
            return count;
        }

        uint32_t Remaining() const { return m_Size - m_Position; }

    private:
        const uint8_t* m_Data;
        uint32_t m_Size;
        uint32_t m_Position{};
    };

    void LoadProducerDefinitions(ZAudio_Definitions& definitions, int effects, int osd)
    {
        ZMemoryOutputStream memory;
        {
            ZPackedOutput output(memory, nullptr, ISerializerStream::TYPE_Tags,
                ISerializerStream::CONTENT_LevelFile, false);
            // Independent scene-format input, not a round trip through the properties under test.
            output.Exchange(ZToken::Void, effects);
            output.Exchange(ZToken::Void, osd);
            output.End();
        }
        AudioDefinitionInput bytes(memory);
        ZPackedInput input(&bytes);
        definitions.LoadObject(input);
        input.End();
    }

    class AudioProducerGameData final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return {}; }
    };

    class AudioProducerWindows final : public ZWINDOWS
    {
    public:
        AudioProducerWindows(const char* name, ZBaseGeom* base) : ZWINDOWS(name, base) {}

        void SetFocusedControl(ZWINGROUP* group) override
        {
            m_pControlInFocus = group;
            ++m_FocusChanges;
        }

        bool Notify(ZWM_MESSAGE message, int command, int, ZWINGROUP* owner) override
        {
            EXPECT_EQ(message, ZWM_COMMAND);
            m_LastOwner = owner;
            m_LastCommand = command;
            ++m_Commands;
            // A real command handler can suppress this click, before ZBUTTON reads the flag.
            if (m_SuppressClick)
                ZEngineDataBase::GetGlobalCom()->SetVal("bNoButtonSound", true);
            return true;
        }

        int m_FocusChanges{};
        int m_Commands{};
        int m_LastCommand{};
        ZWINGROUP* m_LastOwner{};
        bool m_SuppressClick{};
    };

    class ScopedAudioRoutEvent
    {
    public:
        explicit ScopedAudioRoutEvent(const char* name)
            : m_Event(ZBaseConRout::GetFactory().Create(name)) {}
        ~ScopedAudioRoutEvent() { if (m_Event) m_Event->Delete(); }
        ZBaseConRout* Get() const { return m_Event; }

    private:
        ZBaseConRout* m_Event;
    };

    class ScopedAudioComBool
    {
    public:
        ScopedAudioComBool(CGlobalCom& com, const char* name, bool value)
            : m_Com(com), m_Name(name), m_Existed(com.Exists(name, 0))
        {
            m_Com.GetVal(name, &m_Previous);
            m_Com.SetVal(name, value);
        }
        ~ScopedAudioComBool()
        {
            if (m_Existed)
                m_Com.SetVal(m_Name, m_Previous);
            else
                m_Com.RemoveVal(m_Name, 0);
        }

    private:
        CGlobalCom& m_Com;
        const char* m_Name;
        bool m_Existed;
        bool m_Previous{};
    };

    class AudioProducerMenuElements final : public ZMenuElements
    {
    public:
        explicit AudioProducerMenuElements(ZGameData& data)
            : m_Data(data), m_Previous(data.m_pMenuElements)
        {
            m_Data.m_pMenuElements = this;
        }
        ~AudioProducerMenuElements() override { m_Data.m_pMenuElements = m_Previous; }
        void ReadXML() override { ADD_FAILURE() << "Publication must not load XML"; }

    private:
        ZGameData& m_Data;
        ZMenuElements* m_Previous;
    };

    class AudioCreateViewsReceiver final : public ZGROUP
    {
    public:
        AudioCreateViewsReceiver(const char* name, ZBaseGeom* base) : ZGROUP(name, base) {}
        int32_t ClassCommand(ZMSGID message, void* data) override
        {
            EXPECT_EQ(message, g_pEngineData->RegisterZMsg("CreateViews", 0, __FILE__, __LINE__));
            EXPECT_NE(data, nullptr);
            if (data)
                EXPECT_TRUE(*static_cast<bool*>(data));
            ++m_CreateViewsCalls;
            return 0;
        }
        int m_CreateViewsCalls{};
    };

    class AudioProducerTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            m_PreviousGeomBuffer = ZGeomBuffer::m_Instance;
            m_PreviousEventBuffer = ZEventBuffer::m_Instance;
            m_PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            m_PreviousGameData = g_pGameData;
            Tests::EngineFixture::SetUp();
            auto* com = ZEngineDataBase::GetGlobalCom();
            m_HadNoButtonSound = com->Exists("bNoButtonSound", 0);
            com->GetVal("bNoButtonSound", &m_PreviousNoButtonSound);
            com->SetVal("bNoButtonSound", false);
            SysInterface().m_fRealTime = TIMETYPE(7);
            SysInterface().m_fActualTime = TIMETYPE(7);
            SysInterface().m_fActualTimeDelta = 0.0f;
            SysInterface().m_fRealTimeDelta = 0.0f;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 12, 8192, 512, 8192);
            m_GameData = ZUniMemory::New<AudioProducerGameData>();
            g_pGameData = m_GameData;
            m_PreviousSoundDll = SysInterface().m_pSoundDll;
            m_SoundDll = ZUniMemory::New<ObservedBankSubmitDll>();
            SysInterface().m_pSoundDll = m_SoundDll;
            m_SoundDll->m_ObjectManager.Initialize();
            ASSERT_TRUE(m_SoundDll->InstallSounds(reinterpret_cast<char*>(&m_Bank), sizeof(m_Bank)));
        }

        void TearDown() override
        {
            // Test geoms are fixture-owned, not extra-geom-pool allocations. Detach ownership
            // only during cleanup so Finalize cannot delete them via the production pool path.
            if (m_SoundDll)
            {
                auto* pool = m_SoundDll->m_ObjectManager.m_pObjects;
                for (int i = 0; i < 511; ++i)
                {
                    if (!pool[i].m_lKey)
                        continue;
                    m_SoundDll->RemovePlayBuffer(pool[i].m_lKey);
                    pool[i].m_rGeomRef = 0;
                    ZSoundObject::DestroyAndRelease(&pool[i]);
                }
                ZUniMemory::Delete(m_SoundDll);
                SysInterface().m_pSoundDll = m_PreviousSoundDll;
            }
            for (int i = m_NumGeoms - 1; i >= 0; --i)
            {
                auto* geom = m_Geoms[i];
                auto* base = geom->BaseGeom();
                base->m_pParent = nullptr;
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(m_GameData);
            g_pGameData = m_PreviousGameData;
            auto* com = ZEngineDataBase::GetGlobalCom();
            if (m_HadNoButtonSound)
                com->SetVal("bNoButtonSound", m_PreviousNoButtonSound);
            else
                com->RemoveVal("bNoButtonSound", 0);
            Tests::EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = m_PreviousGeomBuffer;
            ZEventBuffer::m_Instance = m_PreviousEventBuffer;
            ZGeomBuffer::m_lDeleteGeomType = m_PreviousDeleteType;
        }

        template <typename T>
        T* MakeProducerGeom()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("audio-producer-regression", base);
            if constexpr (std::is_base_of_v<ZGROUP, T>)
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
            if constexpr (std::is_base_of_v<ZCONTROL, T>)
                geom->m_rLeftControl = geom->m_rRightControl = geom->m_rUpControl = geom->m_rDownControl = 0;
            m_Geoms[m_NumGeoms++] = geom;
            return geom;
        }

        void Publish(ZAudio_Definitions& definitions)
        {
            LoadProducerDefinitions(definitions, m_Bank.Offset(&m_Bank.m_Effects),
                m_Bank.Offset(&m_Bank.m_OSD));
            ZEventBase& event = definitions;
            event.Init();
        }

        void ExpectStartCommand(ZREF reference, int soundIndex, float expectedVolume = 100.0f)
        {
            auto* object = m_SoundDll->SRefToPtr(reference);
            ASSERT_NE(object, nullptr);
            EXPECT_EQ(object->GetOrigSoundIdx(), m_Bank.Offset(&m_Bank.m_Sounds[soundIndex]));
            EXPECT_TRUE(object->IsPlaying());
            ASSERT_TRUE(m_SoundDll->ZDllSound::RenderFrame(m_SoundDll->m_RefTabB));
            int starts = 0;
            const char* cursor = m_SoundDll->m_Submitted;
            const char* end = cursor + m_SoundDll->m_SubmittedSize;
            while (cursor + sizeof(SSynthCmdBase) <= end)
            {
                const auto* command = reinterpret_cast<const SSynthCmdBase*>(cursor);
                ASSERT_GE(command->m_lSize, sizeof(SSynthCmdBase));
                ASSERT_LE(command->m_lSize, static_cast<size_t>(end - cursor));
                if (command->m_lType == 0x10000)
                    break;
                if (command->m_lType == 1)
                {
                    ASSERT_GE(command->m_lSize, sizeof(SStartSound2D));
                    const auto* start = reinterpret_cast<const SStartSound2D*>(command);
                    if ((start->m_lFlags & 1) != 0)
                    {
                        ++starts;
                        EXPECT_EQ(start->m_lSndRef, reference);
                        EXPECT_EQ(start->m_lHeaderOffset, m_Bank.m_Waves[soundIndex].m_lHeaderOffset & ~1u);
                        EXPECT_FLOAT_EQ(start->m_fVolume, expectedVolume);
                    }
                }
                cursor += command->m_lSize;
            }
            EXPECT_EQ(starts, 1);
            EXPECT_EQ(object->m_eState, STATE_PLAYING);
        }

        ZSNDOBJ* MakeProxy()
        {
            auto* parent = MakeProducerGeom<ZGROUP>();
            auto* proxy = MakeProducerGeom<ZSNDOBJ>();
            // A non-root parent takes the real AttachToDefaultRoom early exit, requiring no collision mock.
            proxy->BaseGeom()->m_pParent = parent->BaseGeom();
            proxy->m_AudioRef = m_Bank.Offset(&m_Bank.m_Sounds[2]);
            return proxy;
        }

        PackedProducerBank m_Bank;
        ObservedBankSubmitDll* m_SoundDll{};
        AudioProducerGameData* m_GameData{};

    private:
        ZGEOM* m_Geoms[12]{};
        int m_NumGeoms{};
        ZGeomBuffer* m_PreviousGeomBuffer{};
        ZEventBuffer* m_PreviousEventBuffer{};
        uint32_t m_PreviousDeleteType{};
        ZGameData* m_PreviousGameData{};
        ZDllBase* m_PreviousSoundDll{};
        bool m_HadNoButtonSound{};
        bool m_PreviousNoButtonSound{};
    };

    class AudioPendingProducerTest : public AudioProducerTest
    {
    protected:
        // Outlive TearDown's fixture-owned DLL so its destructor cannot close restored globals.
        ScopedAudioEvents m_AudioEvents;
    };

    ZSoundObject* AddRetainedPlayingSound(ZDllSound& soundDll, const PackedPlaybackBank& bank)
    {
        auto* object = soundDll.SRefToPtr(soundDll.AddSound2d(bank.Offset(&bank.m_Sounds[0])));
        if (object)
        {
            object->SetAutoDelete(false);
            object->m_eState = STATE_PLAYING;
            object->m_rParent = 0;
        }
        return object;
    }

    template <size_t MatrixEntries = 25>
    struct PackedMappingBank
    {
        uint32_t m_InfoOffset{};
        alignas(SSoundDataInfo) unsigned char m_Info[0x5C]{};
        SObjectProperty m_Objects[2]{};
        SSurfaceProperty m_Surfaces[2]{};
        uint32_t m_Matrix[MatrixEntries]{};

        PackedMappingBank()
        {
            m_InfoOffset = Offset(m_Info);
            const uint32_t matrixOffset = Offset(m_Matrix);
            std::memcpy(m_Info, &matrixOffset, sizeof(matrixOffset));
            SetWidthParts(2, 3);
            m_Objects[0].m_lMaterialId = 1;
            m_Objects[1].m_lMaterialId = 4;
            m_Surfaces[0].m_lMaterialId = 2;
            m_Surfaces[1].m_lMaterialId = 5;
            for (size_t i = 0; i < MatrixEntries; ++i)
                m_Matrix[i] = 0x1000u + static_cast<uint32_t>(i);
        }

        void SetWidthParts(uint32_t objectCount, uint32_t surfaceCount)
        {
            // PC 0x4C8130 adds uint32s at info+0x54/+0x58; no full info layout is declared.
            std::memcpy(m_Info + 0x54, &objectCount, sizeof(objectCount));
            std::memcpy(m_Info + 0x58, &surfaceCount, sizeof(surfaceCount));
        }

        uint32_t Offset(const void* object) const
        {
            return static_cast<uint32_t>(static_cast<const char*>(object) - reinterpret_cast<const char*>(this));
        }
    };

    void PrepareStream(ZIOStream& _stream, ZBlockAlloc& _allocator, int _size)
    {
        auto* memory = static_cast<char*>(_allocator.AllocBlocks(
                    (_size + _allocator.m_lBlockSize - 1) / _allocator.m_lBlockSize));
        ASSERT_NE(memory, nullptr);

        _stream = {};
        _stream.m_pAlloc = &_allocator;
        _stream.m_lMemHandle = 0;
        _stream.m_lCurrentReadHandle = -1;
        _stream.m_lCurrentBlockSize = 0;
        _stream.m_lHandleLastBlock = -1;
        _stream.m_lBytesReady = _size;
        _stream.m_lBytesLeftInStream = _size;
    }
}

TEST(AudioStream, GetDataReadsAcrossBlockChain)
{
    ZBlockAlloc allocator;
    allocator.Create(3, 4);

    ZIOStream stream;
    PrepareStream(stream, allocator, 10);
    std::memcpy(allocator.m_pBlockMemAligned, "ABCDEFGHIJ", 10);

    char output[10]{};
    int bytesRead = 0;
    const int status = stream.GetData(output, sizeof(output), bytesRead, 0);

    EXPECT_EQ(status, 2);
    EXPECT_EQ(bytesRead, 10);
    EXPECT_EQ(std::memcmp(output, "ABCDEFGHIJ", 10), 0);
    EXPECT_EQ(stream.m_lBytesReady, 0);
    EXPECT_EQ(stream.m_lBytesLeftInStream, 0);
}

TEST(AudioStream, GetDataPadsRequestAtEndOfStream)
{
    ZBlockAlloc allocator;
    allocator.Create(1, 4);

    ZIOStream stream;
    PrepareStream(stream, allocator, 3);
    std::memcpy(allocator.m_pBlockMemAligned, "STR", 3);

    char output[6]{};
    int bytesRead = 0;
    const int status = stream.GetData(output, sizeof(output), bytesRead, 0x7F);

    EXPECT_EQ(status, 2);
    EXPECT_EQ(bytesRead, 3);
    EXPECT_EQ(std::memcmp(output, "STR", 3), 0);
    EXPECT_EQ(static_cast<unsigned char>(output[3]), 0x7F);
    EXPECT_EQ(static_cast<unsigned char>(output[4]), 0x7F);
    EXPECT_EQ(static_cast<unsigned char>(output[5]), 0x7F);
}

TEST(AudioStream, ReadFromStreamReportsNotReadyAndAlreadyAtEnd)
{
    ZIOStream stream{};
    stream.m_lBytesLeftInStream = 8;

    char* data = reinterpret_cast<char*>(1);
    int bytesRead = -1;
    EXPECT_EQ(stream.ReadFromStream(&data, 4, bytesRead), 0);
    EXPECT_EQ(data, nullptr);
    EXPECT_EQ(bytesRead, 0);

    stream.m_lBytesLeftInStream = 0;
    data = reinterpret_cast<char*>(1);
    bytesRead = -1;
    EXPECT_EQ(stream.ReadFromStream(&data, 4, bytesRead), 3);
    EXPECT_EQ(data, nullptr);
    EXPECT_EQ(bytesRead, 0);
}

TEST(AudioStreamer, LayeredPCMUsesLaterLayersLipChunksInsteadOfSendingMetadataToPCM)
{
    for (int selectedLayer = 0; selectedLayer < 2; ++selectedLayer)
    {
        SCOPED_TRACE(selectedLayer);
        // M13_main.WHD +0x1AC30/+0x1AC64 (Tosca playback + male voice).
        SWaveHeader waves[2]{};
        for (auto& wave : waves)
        {
            wave.m_iDataType = 1;
            wave.m_iFlags = 0x80;
            wave.m_lSampleRate = 44100;
            wave.m_lBitsPerSample = 16;
            wave.m_lDataOffset = 1752896000;
        }
        waves[0].m_iLayerInfo = 0x82;
        waves[0].m_lNumChannels = 2;
        waves[0].m_lDataSize = waves[0].m_lPackedSize = 36085508;
        waves[0].m_lNumSamples = 18042754;
        waves[1].m_iLayerInfo = 1;
        waves[1].m_lNumChannels = 1;
        waves[1].m_lDataSize = waves[1].m_lPackedSize = 18042754;
        waves[1].m_lNumSamples = 9021377;
        waves[1].m_iPosChunkSize = 4;
        waves[1].m_iSoundChunkSize = 1152;
        TestIOStreamer streamer;
        ASSERT_TRUE(streamer.Create(64, 0x4000, 300));
        ASSERT_TRUE(streamer.SetAudioStreamFile("test.wav", nullptr));
        char metadata[0x8000]{};
        streamer.SetMetaMem(metadata);
        ZBufferGroup groups[4]{};
        for (int i = 0; i < 4; ++i)
            streamer.m_Streams[i].m_pUserData = &groups[i];
        ZSynthDS synth;
        synth.m_pStreamer = &streamer;
        TestSoundBuffer buffer(&synth);
        ASSERT_TRUE(buffer.Create(&waves[selectedLayer], 0, 0));
        SStartSoundBase command{};
        ASSERT_TRUE(buffer.AllocateWaveResource(nullptr, &command));
        auto* stream = buffer.m_pStream;
        ASSERT_NE(stream, nullptr);
        EXPECT_EQ(stream->m_lMetaChunkSize, 4096);
        EXPECT_EQ(stream->m_lDataChunks, 72);
        EXPECT_EQ(stream->m_lNumMetaChunks, 46);
        EXPECT_EQ(stream->m_lSizeOfStream, 54316678);
        EXPECT_EQ(stream->m_lBytesLeftInStream, 54128262);
        EXPECT_EQ(groups[0].m_pFirstHeader, waves);
        EXPECT_EQ(groups[0].m_lSampleSize, 6);
        EXPECT_EQ(groups[0].m_Layers[0].m_lByteOffset, 0);
        EXPECT_EQ(groups[0].m_Layers[1].m_lByteOffset, 4);
        EXPECT_TRUE(streamer.Update());
        EXPECT_TRUE(streamer.m_CurrentStream.m_bMetaData);
        EXPECT_EQ(streamer.m_CurrentStream.m_lLoadOffset, 1752896000u);
        EXPECT_EQ(streamer.m_CurrentStream.m_lLoadSize, 4096);
        EXPECT_EQ(streamer.m_CurrentStream.m_pLoadBuffer, metadata);
        EXPECT_TRUE(streamer.Update());
        EXPECT_TRUE(stream->m_bMetaDataReady);
        EXPECT_EQ(stream->m_lBytesReady, 0);
        EXPECT_FALSE(streamer.m_CurrentStream.m_bMetaData);
        EXPECT_EQ(streamer.m_CurrentStream.m_lLoadOffset, 1752900096u);
        EXPECT_EQ(streamer.m_CurrentStream.m_lLoadSize, 0x4000);
        EXPECT_EQ(stream->GetMetaData(), metadata);
        buffer.Free();
        synth.m_pStreamer = nullptr;
        streamer.Destroy();
    }
}

TEST(AudioStreamer, AddAudioStreamInitializesExtractionGeometry)
{
    TestIOStreamer streamer;
    ASSERT_TRUE(streamer.Create(8, 8, 1000));
    ASSERT_TRUE(streamer.SetAudioStreamFile("test.wav", nullptr));

    char metadata[0x8000]{};
    streamer.SetMetaMem(metadata);
    ZBufferGroup group{};
    streamer.m_Streams[0].m_pUserData = &group;

    ZIOStream* stream = streamer.AddAudioStream(8, 0x120, 24, false, 0, 4, 16, 2, false);

    ASSERT_NE(stream, nullptr);
    EXPECT_EQ(stream->m_pUserData, &group);
    EXPECT_EQ(stream->m_lFilePointer, 0x120u);
    EXPECT_EQ(stream->m_lFileOffset, 0x120u);
    EXPECT_EQ(stream->m_lBytesLeftInStream, 16);
    EXPECT_EQ(stream->m_lSizeOfStream, 24);
    EXPECT_EQ(stream->m_lNumberOfBlocks, 3);
    EXPECT_EQ(stream->m_lDataChunks, 2);
    EXPECT_EQ(stream->m_lNumMetaChunks, 2);
    EXPECT_EQ(stream->m_lMetaChunkCounter, 2);
    EXPECT_EQ(stream->m_pMetaMem, metadata);
    EXPECT_TRUE(stream->m_bActive);
    EXPECT_FALSE(stream->m_bPreloadReady);
}

TEST(AudioStreamer, AddAudioStreamRejectsFifthConcurrentStream)
{
    TestIOStreamer streamer;
    ASSERT_TRUE(streamer.Create(8, 8, 100));
    ASSERT_TRUE(streamer.SetAudioStreamFile("test.wav", nullptr));

    char metadata[0x8000]{};
    streamer.SetMetaMem(metadata);
    ZBufferGroup groups[4]{};
    for (int i = 0; i < 4; ++i)
    {
        streamer.m_Streams[i].m_pUserData = &groups[i];
        ASSERT_NE(streamer.AddAudioStream(1, i * 16, 8, false, 0, 0, 0, 0, false), nullptr);
    }

    EXPECT_EQ(streamer.AddAudioStream(1, 0, 8, false, 0, 0, 0, 0, false), nullptr);
    EXPECT_EQ(streamer.m_lCurrentNumStreams, 4);
}

TEST(AudioStreamer, RemoveStreamReturnsAllocatedBlocks)
{
    TestIOStreamer streamer;
    ASSERT_TRUE(streamer.Create(4, 8, 100));
    ASSERT_TRUE(streamer.SetAudioStreamFile("test.wav", nullptr));

    char metadata[0x8000]{};
    streamer.SetMetaMem(metadata);
    ZBufferGroup group{};
    streamer.m_Streams[0].m_pUserData = &group;

    ZIOStream* stream = streamer.AddAudioStream(1, 0, 16, false, 0, 0, 0, 0, false);
    ASSERT_NE(stream, nullptr);
    EXPECT_EQ(streamer.m_Alloc.m_lNumAllocated, 1);

    streamer.RemoveStream(stream);

    EXPECT_EQ(streamer.m_Alloc.m_lNumAllocated, 0);
    EXPECT_EQ(streamer.m_lCurrentNumStreams, 0);
}

TEST(AudioStreamer, LoopRestartsLoadedPositionAtLoopOffset)
{
    TestIOStreamer streamer;
    ASSERT_TRUE(streamer.Create(4, 8, 100));
    ASSERT_TRUE(streamer.SetAudioStreamFile("test.wav", nullptr));

    char metadata[0x8000]{};
    streamer.SetMetaMem(metadata);
    ZBufferGroup group{};
    streamer.m_Streams[0].m_pUserData = &group;

    ZIOStream* stream = streamer.AddAudioStream(1, 100, 16, true, 4, 0, 0, 0, false);
    ASSERT_NE(stream, nullptr);
    stream->m_lBytesLoaded = 12;
    streamer.m_CurrentStream.m_pStream = stream;
    streamer.m_CurrentStream.m_lLoadSize = 4;
    streamer.m_CurrentStream.m_bUpdateStream = true;

    ASSERT_TRUE(streamer.Update());

    EXPECT_EQ(stream->m_lBytesLoaded, 4);
    EXPECT_EQ(stream->m_lFilePointer, 104u);
}

TEST(AudioVorbis, SoundBufferConstructorClearsDecoderStateInReusedStorage)
{
    SWaveHeader wave = MakeADPCMWave(9);
    alignas(TestADPCMBuffer) unsigned char storage[sizeof(TestADPCMBuffer)];
    std::memset(storage, 0x7F, sizeof(storage));
    auto* buffer = znew_placement(reinterpret_cast<TestADPCMBuffer*>(storage), nullptr, &wave, nullptr);
    EXPECT_EQ(buffer->m_VorbisStream.m_iDecodeState, 0);
    EXPECT_FALSE(buffer->m_VorbisStream.m_bInitialized);
    buffer->~TestADPCMBuffer();
}

TEST(AudioVorbis, ExactPCMChunkBoundaryRefreshesPointersBeforeNextOutput)
{
    VorbisPCMProbe probe;
    probe.Left[3] = 1.5f;
    probe.Right[3] = -1.5f;
    int16_t first[2]{};
    probe.Decoder.m_pOutputBuffer = first;
    int written = -1;
    EXPECT_EQ(probe.Decoder.Run(sizeof(first), written), 2);
    EXPECT_EQ(written, sizeof(first));
    EXPECT_EQ(first[0], 32767);
    EXPECT_EQ(first[1], -32768);
    EXPECT_EQ(probe.Decoder.m_VorbisDSPState.pcm_returned, 4);
    EXPECT_EQ(probe.Decoder.m_iDecodeState, 3);
    EXPECT_EQ(probe.Decoder.m_iPCMOffset, 0);
    EXPECT_EQ(probe.Decoder.m_ppPCM[0], probe.Left + 4);
    EXPECT_EQ(probe.Decoder.m_ppPCM[1], probe.Right + 4);

    int16_t next[4]{};
    probe.Decoder.m_pOutputBuffer = next;
    EXPECT_EQ(probe.Decoder.Run(sizeof(next), written), 2);
    EXPECT_EQ(written, sizeof(next));
    EXPECT_EQ(next[0], 8192);
    EXPECT_EQ(next[1], -8192);
    EXPECT_EQ(next[2], 10240);
    EXPECT_EQ(next[3], -10240);
    EXPECT_EQ(probe.Decoder.m_VorbisDSPState.pcm_returned, 4);
    EXPECT_EQ(probe.Decoder.m_iPCMOffset, 2);
}

TEST(AudioVorbis, ExhaustedPCMReturnsStreamStatusEvenWhenOutputWasFilledExactly)
{
    VorbisPCMProbe probe;
    probe.Decoder.m_VorbisDSPState.pcm_current = 4;
    int16_t output[2]{};
    probe.Decoder.m_pOutputBuffer = output;
    int written = -1;
    EXPECT_EQ(probe.Decoder.Run(sizeof(output), written), 0);
    EXPECT_EQ(written, sizeof(output));
    EXPECT_EQ(output[0], 6144);
    EXPECT_EQ(output[1], -6144);
    EXPECT_EQ(probe.Decoder.m_VorbisDSPState.pcm_returned, 4);
    EXPECT_EQ(probe.Decoder.m_iDecodeState, 0);
}

TEST(AudioVorbis, EmptyPCMDrainsQueuedPacketsBeforeRequestingAnotherPage)
{
    VorbisPCMProbe probe;
    probe.Decoder.m_iDecodeState = 1;
    probe.Decoder.m_VorbisDSPState.pcm_current = 0;
    ogg_stream_state encoder{};
    ASSERT_EQ(ogg_stream_init(&encoder, 73), 0);
    struct StreamCleanup
    {
        ogg_stream_state* Stream;
        ~StreamCleanup() { ogg_stream_clear(Stream); }
    } cleanup{&encoder};
    unsigned char byte = 1;
    ogg_packet packet{};
    packet.packet = &byte;
    packet.bytes = 1;
    packet.b_o_s = 1;
    ASSERT_EQ(ogg_stream_packetin(&encoder, &packet), 0);
    ogg_page page{};
    ASSERT_EQ(ogg_stream_flush(&encoder, &page), 1);
    ASSERT_EQ(ogg_stream_pagein(&probe.Decoder.m_OggStreamState, &page), 0);
    ogg_packet bos{};
    ASSERT_EQ(ogg_stream_packetout(&probe.Decoder.m_OggStreamState, &bos), 1);
    ASSERT_EQ(bos.packetno, 0);
    // Continue the same stream with packets 1 and 2 on one page, without a sequence hole.
    packet.b_o_s = 0;
    packet.packetno = 1;
    ASSERT_EQ(ogg_stream_packetin(&encoder, &packet), 0);
    packet.packetno = 2;
    ASSERT_EQ(ogg_stream_packetin(&encoder, &packet), 0);
    ASSERT_EQ(ogg_stream_flush(&encoder, &page), 1);
    ASSERT_EQ(page.header[26], 2);
    ASSERT_EQ(ogg_stream_pagein(&probe.Decoder.m_OggStreamState, &page), 0);
    int16_t output[2]{123, 456};
    probe.Decoder.m_pOutputBuffer = output;
    int written = -1;
    EXPECT_EQ(probe.Decoder.Run(sizeof(output), written), 0);
    EXPECT_EQ(written, 0);
    EXPECT_EQ(output[0], 123);
    EXPECT_EQ(output[1], 456);
    ogg_packet pending{};
    EXPECT_EQ(ogg_stream_packetout(&probe.Decoder.m_OggStreamState, &pending), 0);
    EXPECT_EQ(probe.Decoder.m_OggPacket.packetno, packet.packetno);
    EXPECT_EQ(probe.Decoder.m_OggPacket.packetno, 2);
    EXPECT_EQ(probe.Decoder.m_OggStreamState.packetno, 3);
}

TEST(AudioADPCM, ResidentDataDecodesWithoutAnIOStream)
{
    ZSynthDS synth;
    uint32_t packed[] = {0, 1000, 0x11111111};
    synth.m_pWaveData = reinterpret_cast<char*>(packed);
    SWaveHeader wave = MakeADPCMWave(9);
    wave.m_lDataOffset = sizeof(uint32_t);
    TestADPCMBuffer buffer(&synth, &wave, nullptr);
    int16_t output[9]{};
    buffer.SetOutput(output, 9);

    EXPECT_EQ(buffer.CopyWaveData(), 1);
    for (int i = 0; i < 9; ++i)
        EXPECT_EQ(output[i], 1000 + i);
    EXPECT_EQ(buffer.m_Inf.m_dwSampleCnt, 9);
    EXPECT_EQ(buffer.m_Inf.m_lBytesLeft, 0);
    synth.m_pWaveData = nullptr;
}

TEST(AudioADPCM, M13MonoStreamGeometryKeepsPredictorBlocksIndependentOfSampleRate)
{
    // Geometry from M13_main.WHD +0x8430; samples are synthetic constant blocks.
    uint32_t packed[512]{};
    packed[0] = 1000;
    packed[256] = 2000;
    ZBlockAlloc allocator;
    allocator.Create(1, sizeof(packed));
    ZIOStream stream;
    PrepareStream(stream, allocator, sizeof(packed));
    std::memcpy(allocator.m_pBlockMemAligned, packed, sizeof(packed));
    SWaveHeader wave = MakeADPCMWave(4082, 2041);
    wave.m_lSampleRate = 36832;
    wave.m_lBitsPerSample = 4;
    ASSERT_EQ(wave.m_lBlockAlign, 1024u);
    TestADPCMBuffer buffer(nullptr, &wave, &stream);
    int16_t output[2043]{};
    buffer.SetOutput(output, 2043);
    EXPECT_EQ(buffer.CopyWaveData(), 1);
    for (int i = 0; i < 2041; ++i)
        EXPECT_EQ(output[i], 1000);
    EXPECT_EQ(output[2041], 2000);
    EXPECT_EQ(output[2042], 2000);
    EXPECT_EQ(buffer.m_Inf.m_dwSampleCnt, 2043);
    EXPECT_EQ(stream.m_lBytesReady, 1016);
    EXPECT_EQ(stream.m_lCurrentReadPointer, 1032);
}

TEST(AudioADPCM, RefillUsesSamplesPerBlockAndLeavesFollowingDataUnread)
{
    const uint32_t packed[] = {1000, 0x11111111, 0x11111111, 2000, 0x11111111, 0x11111111};
    ZBlockAlloc allocator;
    allocator.Create(1, sizeof(packed));
    ZIOStream stream;
    PrepareStream(stream, allocator, sizeof(packed));
    std::memcpy(allocator.m_pBlockMemAligned, packed, sizeof(packed));
    SWaveHeader wave = MakeADPCMWave(34, 17);
    TestADPCMBuffer buffer(nullptr, &wave, &stream);
    int16_t output[18]{};
    buffer.SetOutput(output, 18);

    EXPECT_EQ(buffer.CopyWaveData(), 1);
    for (int i = 0; i < 17; ++i)
        EXPECT_EQ(output[i], 1000 + i);
    EXPECT_EQ(output[17], 2000);
    EXPECT_EQ(stream.m_lBytesReady, 8);
    EXPECT_EQ(stream.m_lCurrentReadPointer, 16);
    EXPECT_EQ(buffer.m_Inf.m_dwSampleCnt, 18);
    EXPECT_EQ(buffer.m_Inf.m_Loop, 1);
    EXPECT_EQ(buffer.m_Inf.m_lBytesLeft, 0);
}

TEST(AudioADPCM, KeepsPartialWordAcrossCallsAndSplitOutput)
{
    const uint32_t packed[] = {1000, 0x11111111, 2000, 0x11111111};
    ZBlockAlloc allocator;
    allocator.Create(4, 4);
    ZIOStream stream;
    PrepareStream(stream, allocator, sizeof(packed));
    std::memcpy(allocator.m_pBlockMemAligned, packed, sizeof(packed));
    SWaveHeader wave = MakeADPCMWave(18);
    TestADPCMBuffer buffer(nullptr, &wave, &stream);
    int16_t output[12]{};
    buffer.SetOutput(output, 2);

    EXPECT_EQ(buffer.CopyWaveData(), 1);
    EXPECT_EQ(buffer.m_Inf.m_ByteSample, 1);
    EXPECT_EQ(stream.m_lBytesReady, 8);

    buffer.SetOutput(output + 2, 4);
    EXPECT_EQ(buffer.CopyWaveData(), 1);
    EXPECT_EQ(buffer.m_Inf.m_ByteSample, 5);
    EXPECT_EQ(stream.m_lBytesReady, 8);

    buffer.SetOutput(output + 6, 3, 3);
    EXPECT_EQ(buffer.CopyWaveData(), 1);
    for (int i = 0; i < 9; ++i)
        EXPECT_EQ(output[i], 1000 + i);
    for (int i = 9; i < 12; ++i)
        EXPECT_EQ(output[i], 2000 + i - 9);
    EXPECT_EQ(buffer.m_Inf.m_dwSampleCnt, 12);
    EXPECT_EQ(buffer.m_Inf.m_ByteSample, 2);
}

TEST(AudioADPCM, StarvedReadPreservesStateAndResumes)
{
    const uint32_t packed[] = {1000, 0x11111111};
    ZBlockAlloc allocator;
    allocator.Create(2, 4);
    ZIOStream stream;
    PrepareStream(stream, allocator, sizeof(packed));
    std::memcpy(allocator.m_pBlockMemAligned, packed, sizeof(packed));
    stream.m_lBytesReady = 4;
    SWaveHeader wave = MakeADPCMWave(9);
    TestADPCMBuffer buffer(nullptr, &wave, &stream);
    int16_t output[] = {-1, -1, -1, -1};
    buffer.SetOutput(output, 2);

    EXPECT_EQ(buffer.CopyWaveData(), 1);
    EXPECT_EQ(output[0], 1000);
    EXPECT_EQ(output[1], 0);
    EXPECT_EQ(buffer.m_Inf.m_dwSampleCnt, 1);
    EXPECT_EQ(buffer.m_Inf.m_Loop, 1);
    EXPECT_EQ(buffer.m_Inf.m_ByteSample, 0);

    stream.m_lBytesReady = 4;
    buffer.SetOutput(output + 2, 2);
    EXPECT_EQ(buffer.CopyWaveData(), 1);
    EXPECT_EQ(output[2], 1001);
    EXPECT_EQ(output[3], 1002);
    EXPECT_EQ(buffer.m_Inf.m_dwSampleCnt, 3);
}

TEST(AudioADPCM, NonLoopingTailIsSilentWithoutConsumingPadding)
{
    const uint32_t packed[] = {1000, 0x11111111, 0xDEADBEEF};
    ZBlockAlloc allocator;
    allocator.Create(1, sizeof(packed));
    ZIOStream stream;
    PrepareStream(stream, allocator, sizeof(packed));
    std::memcpy(allocator.m_pBlockMemAligned, packed, sizeof(packed));
    SWaveHeader wave = MakeADPCMWave(9, 17);
    TestADPCMBuffer buffer(nullptr, &wave, &stream);
    int16_t output[12];
    for (int16_t& sample : output)
        sample = -1;
    buffer.SetOutput(output, 12);

    EXPECT_EQ(buffer.CopyWaveData(), 1);
    for (int i = 0; i < 9; ++i)
        EXPECT_EQ(output[i], 1000 + i);
    for (int i = 9; i < 12; ++i)
        EXPECT_EQ(output[i], 0);
    EXPECT_EQ(stream.m_lBytesReady, 4);
    EXPECT_EQ(buffer.m_Inf.m_dwSampleCnt, 9);
}

TEST(AudioADPCM, LoopSkipsPaddingAcrossIOBlocksBeforeNextHeader)
{
    const uint32_t packed[] = {1000, 0x11111111, 0xDEADBEEF, 0xDEADBEEF,
        2000, 0x11111111, 0xDEADBEEF, 0xDEADBEEF};
    ZBlockAlloc allocator;
    allocator.Create(8, 4);
    ZIOStream stream;
    PrepareStream(stream, allocator, sizeof(packed));
    std::memcpy(allocator.m_pBlockMemAligned, packed, sizeof(packed));
    stream.m_bLoopStream = true;
    SWaveHeader wave = MakeADPCMWave(2, 25);
    TestADPCMBuffer buffer(nullptr, &wave, &stream);
    buffer.m_bLooping = true;
    int16_t output[4]{};
    buffer.SetOutput(output, 4);

    EXPECT_EQ(buffer.CopyWaveData(), 1);
    EXPECT_EQ(output[0], 1000);
    EXPECT_EQ(output[1], 1001);
    EXPECT_EQ(output[2], 2000);
    EXPECT_EQ(output[3], 2001);
    EXPECT_EQ(stream.m_lBytesReady, 0);
    EXPECT_EQ(buffer.m_Inf.m_dwSampleCnt, 0);
    EXPECT_EQ(buffer.m_Inf.m_Loop, 0);
    EXPECT_EQ(buffer.m_Inf.m_ByteSample, 0);
    EXPECT_EQ(buffer.m_Inf.m_lBytesLeft, 0);
}

TEST(AudioSynth, FreeOwnsBufferTeardownWhileFreeBuffersIsANoop)
{
    ZSynthDS synth;
    int destroyed = 0;
    synth.m_lNumBuffers = 2;
    synth.m_pBuffers = static_cast<_ZSoundBuffer**>(ZUniMemory::Allocate(2 * sizeof(_ZSoundBuffer*)));
    for (int i = 0; i < 2; ++i)
        synth.m_pBuffers[i] = ZUniMemory::New<CountedSynthBuffer>(&synth, &destroyed);
    _ZSoundBuffer** buffers = synth.m_pBuffers;

    synth.FreeBuffers();
    EXPECT_EQ(synth.m_pBuffers, buffers);
    EXPECT_EQ(destroyed, 0);

    synth.Free();
    EXPECT_EQ(synth.m_pBuffers, nullptr);
    EXPECT_EQ(destroyed, 2);
    synth.Free();
    EXPECT_EQ(destroyed, 2);
}

TEST(AudioSynth, RenderBufferStartsReadyVoice)
{
    ZSynthDS synth;
    TestSoundBuffer buffer(&synth);
    SWaveHeader wave{};
    buffer.m_rWave = &wave;
    buffer.m_bInUse = true;
    buffer.m_bReady = true;

    synth.RenderBuffer(&buffer);

    EXPECT_TRUE(buffer.m_bRendered);
    EXPECT_TRUE(buffer.m_bStarted);
    EXPECT_TRUE(buffer.m_bPlaying);
}

using AudioInitializationTest = Tests::EngineFixture;

TEST_F(AudioInitializationTest, BaseInitializeUsesDefaultListenerModeAndInstallSuccess)
{
    ScopedAudioEvents events;
    ScopedSoundOption listenerOption(SysInterface(), "ListenerMode", nullptr);
    CConfiguration configuration;
    ScopedSoundConfiguration configurationBinding(SysInterface(), &configuration);
    ObservedSoundInitializationDll soundDll;
    soundDll.m_bClosing = true;
    soundDll.m_eListenerMode = static_cast<EListenerMode>(77);
    soundDll.m_bSoundInitialized = false;

    soundDll.ZDllSound::Initialize();

    EXPECT_FALSE(soundDll.m_bClosing);
    EXPECT_EQ(static_cast<int>(soundDll.m_eListenerMode), 3);
    EXPECT_TRUE(soundDll.m_bSoundInitialized);
    EXPECT_EQ(soundDll.m_InstallCalls, 1);
    EXPECT_FALSE(soundDll.m_ClosingAtInstall);
    EXPECT_EQ(static_cast<int>(soundDll.m_ListenerModeAtInstall), 3);
    EXPECT_EQ(soundDll.m_pSynth, nullptr);
}

TEST_F(AudioInitializationTest, BaseInitializeUsesConfiguredListenerModeAndInstallFailure)
{
    ScopedAudioEvents events;
    CConfiguration configuration;
    configuration.SetGenericOption("ListenerMode", "2");
    ScopedSoundConfiguration configurationBinding(SysInterface(), &configuration);
    ObservedSoundInitializationDll soundDll;
    soundDll.m_InstallResult = false;
    soundDll.m_bClosing = true;
    soundDll.m_bSoundInitialized = true;

    soundDll.ZDllSound::Initialize();

    EXPECT_FALSE(soundDll.m_bClosing);
    EXPECT_EQ(static_cast<int>(soundDll.m_eListenerMode), 2);
    EXPECT_FALSE(soundDll.m_bSoundInitialized);
    EXPECT_EQ(soundDll.m_InstallCalls, 1);
    EXPECT_FALSE(soundDll.m_ClosingAtInstall);
    EXPECT_EQ(static_cast<int>(soundDll.m_ListenerModeAtInstall), 2);
}

TEST_F(AudioInitializationTest, WintelInitializeCallsBaseWithoutProbingADevice)
{
    ScopedAudioEvents events;
    CConfiguration configuration;
    configuration.SetGenericOption("ListenerMode", "1");
    ScopedSoundConfiguration configurationBinding(SysInterface(), &configuration);
    ScopedSoundOption disableDevice(SysInterface(), "EnableDirectSound", "0");
    ObservedSoundInitializationDll soundDll;
    soundDll.m_bClosing = true;
    char* option = nullptr;
    ASSERT_TRUE(ZSysInterface::GetOption("EnableDirectSound", &option));
    ASSERT_STREQ(option, "0");

    soundDll.Initialize();

    EXPECT_EQ(soundDll.GetNumSynths(), 0);
    EXPECT_EQ(soundDll.m_pSynth, nullptr);
    EXPECT_EQ(soundDll.m_InstallCalls, 1);
    EXPECT_FALSE(soundDll.m_bClosing);
    EXPECT_EQ(static_cast<int>(soundDll.m_eListenerMode), 1);
    EXPECT_TRUE(soundDll.m_bSoundInitialized);
    EXPECT_FALSE(soundDll.m_ClosingAtInstall);
    EXPECT_EQ(static_cast<int>(soundDll.m_ListenerModeAtInstall), 1);
    ASSERT_NE(g_hSoundEngineReady, nullptr);
    ASSERT_NE(g_hCmdFrameProcessed, nullptr);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_OBJECT_0);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_TIMEOUT);
    EXPECT_EQ(WaitForSingleObject(g_hCmdFrameProcessed, 0), WAIT_OBJECT_0);
    EXPECT_EQ(WaitForSingleObject(g_hCmdFrameProcessed, 0), WAIT_OBJECT_0);
}

TEST(AudioDll, ScopedHandshakeEventsPreserveExistingGlobalHandles)
{
    ScopedAudioEvents outerEvents;
    ASSERT_TRUE(outerEvents.CreateHandshakeEvents());
    const HANDLE frameReady = g_hFrameReady;
    const HANDLE engineReady = g_hSoundEngineReady;
    const HANDLE cmdProcessed = g_hCmdFrameProcessed;
    ASSERT_TRUE(SetEvent(engineReady));
    {
        ScopedAudioEvents innerEvents;
        ObservedSoundHandshakeDll soundDll;
        ASSERT_TRUE(innerEvents.CreateHandshakeEvents());
        EXPECT_NE(g_hFrameReady, frameReady);
        EXPECT_NE(g_hSoundEngineReady, engineReady);
        EXPECT_NE(g_hCmdFrameProcessed, cmdProcessed);
    }

    EXPECT_EQ(g_hFrameReady, frameReady);
    EXPECT_EQ(g_hSoundEngineReady, engineReady);
    EXPECT_EQ(g_hCmdFrameProcessed, cmdProcessed);
    EXPECT_EQ(WaitForSingleObject(g_hFrameReady, 0), WAIT_TIMEOUT);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_OBJECT_0);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_TIMEOUT);
    EXPECT_EQ(WaitForSingleObject(g_hCmdFrameProcessed, 0), WAIT_OBJECT_0);
    EXPECT_EQ(WaitForSingleObject(g_hCmdFrameProcessed, 0), WAIT_OBJECT_0);
}

TEST(AudioDll, ProcessSynthResultsWaitsForReadyAndConsumesEachSignalOnce)
{
    // Events outlive the DLL; its destructor closes only these isolated test handles.
    ScopedAudioEvents events;
    ZSynthDS synth;
    ObservedSoundHandshakeDll soundDll;
    ScopedDummySynthBinding synthBinding(soundDll, synth);
    ASSERT_TRUE(events.CreateHandshakeEvents());
    synthBinding.QueueResult();
    auto* result = reinterpret_cast<SSynthCmdBase*>(synth.GetResultFrameBuffer());

    soundDll.ProcessSynthCmdArray();
    EXPECT_EQ(soundDll.m_ResultCalls, 0);
    EXPECT_EQ(result->m_lType, 0x1003u);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_TIMEOUT);

    ASSERT_TRUE(SetEvent(g_hFrameReady));
    soundDll.ProcessSynthCmdArray();
    EXPECT_EQ(soundDll.m_ResultCalls, 1);
    EXPECT_EQ(soundDll.m_ResultType, 0x1003u);
    EXPECT_EQ(result->m_lType, 0x10000u);
    EXPECT_FALSE(soundDll.FrameReady());
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_OBJECT_0);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_TIMEOUT);

    synthBinding.QueueResult();
    soundDll.ProcessSynthCmdArray();
    EXPECT_EQ(soundDll.m_ResultCalls, 1);
    EXPECT_EQ(result->m_lType, 0x1003u);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_TIMEOUT);

    ASSERT_TRUE(SetEvent(g_hFrameReady));
    soundDll.ProcessSynthCmdArray();
    EXPECT_EQ(soundDll.m_ResultCalls, 2);
    EXPECT_EQ(result->m_lType, 0x10000u);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_OBJECT_0);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_TIMEOUT);
}

TEST(AudioDll, ProcessSynthResultsWithoutSynthPreservesFrameReadySignal)
{
    ScopedAudioEvents events;
    ObservedSoundHandshakeDll soundDll;
    ASSERT_TRUE(events.CreateHandshakeEvents());
    ASSERT_TRUE(SetEvent(g_hFrameReady));

    soundDll.ProcessSynthCmdArray();

    EXPECT_EQ(soundDll.m_ResultCalls, 0);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_TIMEOUT);
    EXPECT_TRUE(soundDll.FrameReady());
    EXPECT_FALSE(soundDll.FrameReady());
}

TEST(AudioDll, InitFrameConsumesReadyResultsWithoutResettingCommandPointer)
{
    ScopedAudioEvents events;
    ZSynthDS synth;
    ObservedSoundHandshakeDll soundDll;
    ScopedDummySynthBinding synthBinding(soundDll, synth);
    ASSERT_TRUE(events.CreateHandshakeEvents());
    synthBinding.QueueResult();
    auto* command = reinterpret_cast<SSynthCmdBase*>(soundDll.m_pSynthCmdBuffer);
    command->m_lType = 0x300;
    command->m_lSize = sizeof(SSynthCmdBase);
    char* pendingEnd = soundDll.m_pSynthCmdBuffer + sizeof(SSynthCmdBase);
    soundDll.m_pSynthCmd = pendingEnd;
    const SSynthCmdBase end{0x10000, sizeof(SSynthCmdBase)};
    std::memcpy(pendingEnd, &end, sizeof(end));
    char pendingPacket[2 * sizeof(SSynthCmdBase)];
    std::memcpy(pendingPacket, soundDll.m_pSynthCmdBuffer, sizeof(pendingPacket));
    ASSERT_EQ(soundDll.m_pSynthCmdBuffer, synth.GetInputFrameBuffer());
    ASSERT_EQ(soundDll.GetSynthCmdArray(), synth.GetResultFrameBuffer());
    ASSERT_NE(soundDll.m_pSynthCmdBuffer, soundDll.GetSynthCmdArray());
    ASSERT_TRUE(ResetEvent(g_hCmdFrameProcessed));
    ASSERT_TRUE(SetEvent(g_hFrameReady));

    soundDll.InitFrame();

    EXPECT_EQ(soundDll.m_ResultCalls, 1);
    EXPECT_EQ(soundDll.m_CommandPointerAtResult, pendingEnd);
    EXPECT_EQ(soundDll.m_CommandTypeAtResult, 0x300u);
    EXPECT_EQ(soundDll.m_pSynthCmd, pendingEnd);
    EXPECT_EQ(std::memcmp(soundDll.m_pSynthCmdBuffer, pendingPacket, sizeof(pendingPacket)), 0);
    EXPECT_EQ(command->m_lType, 0x300u);
    EXPECT_EQ(command->m_lSize, sizeof(SSynthCmdBase));
    EXPECT_EQ(WaitForSingleObject(g_hCmdFrameProcessed, 0), WAIT_TIMEOUT);
    EXPECT_EQ(reinterpret_cast<SSynthCmdBase*>(synth.GetResultFrameBuffer())->m_lType, 0x10000u);
    EXPECT_FALSE(soundDll.FrameReady());
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_OBJECT_0);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_TIMEOUT);

    soundDll.InitFrame();
    EXPECT_EQ(soundDll.m_ResultCalls, 1);
    EXPECT_EQ(soundDll.m_pSynthCmd, pendingEnd);
    EXPECT_EQ(std::memcmp(soundDll.m_pSynthCmdBuffer, pendingPacket, sizeof(pendingPacket)), 0);
    EXPECT_EQ(WaitForSingleObject(g_hCmdFrameProcessed, 0), WAIT_TIMEOUT);
    EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_TIMEOUT);
}

TEST(AudioDll, PendingStartReachesConsumerAfterRepeatedInitFramesAndNotReadyRenders)
{
    ScopedAudioEvents events;
    ProbeSynthDS synth;
    ObservedSoundHandshakeDll soundDll;
    ScopedDummySynthBinding synthBinding(soundDll, synth);
    ASSERT_TRUE(events.CreateHandshakeEvents());
    ASSERT_EQ(soundDll.m_hSynthThread, nullptr);
    ASSERT_EQ(soundDll.m_pSynthCmdBuffer, synth.GetInputFrameBuffer());
    ASSERT_EQ(synth.m_pCmdFrameBuffer, synth.GetInputFrameBuffer());
    ASSERT_EQ(soundDll.GetSynthCmdArray(), synth.GetResultFrameBuffer());
    ASSERT_NE(synth.GetInputFrameBuffer(), synth.GetResultFrameBuffer());
    soundDll.m_bSoundInitialized = true;

    SStartSound2D start{};
    start.m_lType = 1;
    start.m_lSize = sizeof(start);
    start.m_lFlags = 1;
    start.m_lHeaderOffset = 0x2468;
    const SSynthCmdBase end{0x10000, sizeof(SSynthCmdBase)};
    char pendingPacket[sizeof(start) + sizeof(end)];
    std::memcpy(pendingPacket, &start, sizeof(start));
    std::memcpy(pendingPacket + sizeof(start), &end, sizeof(end));
    std::memcpy(soundDll.m_pSynthCmdBuffer, pendingPacket, sizeof(pendingPacket));
    char* pendingEnd = soundDll.m_pSynthCmdBuffer + sizeof(start);
    soundDll.m_pSynthCmd = pendingEnd;
    synthBinding.QueueResult();
    char pendingResults[3 * sizeof(SSynthCmdBase)];
    std::memcpy(pendingResults, synth.GetResultFrameBuffer(), sizeof(pendingResults));
    ASSERT_TRUE(soundDll.SendCmdFrameBuffer());
    ASSERT_EQ(WaitForSingleObject(g_hCmdFrameProcessed, 0), WAIT_TIMEOUT);

    for (int i = 0; i < 4; ++i)
    {
        SCOPED_TRACE(i);
        soundDll.InitFrame();
        EXPECT_TRUE(soundDll.RenderFrame());
        EXPECT_EQ(soundDll.m_pSynthCmd, pendingEnd);
        EXPECT_EQ(std::memcmp(synth.GetInputFrameBuffer(), pendingPacket, sizeof(pendingPacket)), 0);
        EXPECT_EQ(std::memcmp(synth.GetResultFrameBuffer(), pendingResults, sizeof(pendingResults)), 0);
        EXPECT_EQ(soundDll.m_ResultCalls, 0);
        EXPECT_EQ(WaitForSingleObject(g_hCmdFrameProcessed, 0), WAIT_TIMEOUT);
        EXPECT_EQ(WaitForSingleObject(g_hSoundEngineReady, 0), WAIT_TIMEOUT);
    }

    synth.CommitFrame();

    EXPECT_EQ(synth.m_HeaderVisits, 1);
    EXPECT_EQ(synth.m_LastHeaderOffset, start.m_lHeaderOffset);
    EXPECT_EQ(reinterpret_cast<const SSynthCmdBase*>(synth.GetInputFrameBuffer())->m_lType, 0x10000u);
    EXPECT_EQ(std::memcmp(synth.GetResultFrameBuffer(), pendingResults, sizeof(pendingResults)), 0);
    // CommitFrame alone must not acknowledge: that is the worker's next explicit step.
    EXPECT_FALSE(soundDll.SynthModuleReady());
    synth.SignalCmdFrameProcessed();
    EXPECT_TRUE(soundDll.SynthModuleReady());
    EXPECT_TRUE(soundDll.SynthModuleReady());
}

TEST(AudioDll, WintelConstructorPreservesDirectSoundDefaults)
{
    ZDllSoundWintel soundDll;

    EXPECT_EQ(soundDll.GetNumSynths(), 0);
    EXPECT_EQ(soundDll.m_pSynth, nullptr);
    EXPECT_EQ(soundDll.m_lSynthCmdBufferSize, 0x10000);
    EXPECT_EQ(soundDll.m_pSynthCmd, soundDll.m_pSynthCmdBuffer);
}

TEST(AudioDll, InstallCommandsUseSynthFrameLayout)
{
    ScopedAudioEvents events;
    ObservedBankSubmitDll soundDll;
    soundDll.SeedPendingCommands();

    ASSERT_TRUE(soundDll.InstallStreamWaves(36, "streams.wav"));
    EXPECT_EQ(soundDll.m_pSynthCmd, soundDll.m_pSynthCmdBuffer + 0x10C);
    ASSERT_TRUE(soundDll.InstallWaveHeaders(24, "headers.whd"));
    EXPECT_EQ(soundDll.m_SendCalls, 0);
    EXPECT_EQ(soundDll.m_ReadyChecks, 0);
    ASSERT_TRUE(soundDll.InstallWaves(12, "resident.wav"));

    constexpr int commandBytes = 0x10C + 0x8C + 0x8C;
    ASSERT_EQ(soundDll.m_SendCalls, 1);
    EXPECT_EQ(soundDll.m_CommandBytesAtSend, commandBytes);
    ASSERT_EQ(soundDll.m_SubmittedSize, commandBytes + sizeof(SSynthCmdBase));
    EXPECT_EQ(soundDll.m_pSynthCmd, soundDll.m_pSynthCmdBuffer + commandBytes);
    EXPECT_EQ(std::memcmp(soundDll.m_Submitted, soundDll.m_pSynthCmdBuffer, soundDll.m_SubmittedSize), 0);
    ASSERT_EQ(soundDll.m_StepCount, 3);
    EXPECT_EQ(soundDll.m_Steps[0], ObservedBankSubmitDll::ReadyCheck);
    EXPECT_EQ(soundDll.m_Steps[1], ObservedBankSubmitDll::Send);
    EXPECT_EQ(soundDll.m_Steps[2], ObservedBankSubmitDll::ReadyCheck);

    const char* cursor = soundDll.m_Submitted;
    const auto* streams = reinterpret_cast<const SSynthCmdBase*>(cursor);
    EXPECT_EQ(streams->m_lType, 0x102u);
    ASSERT_EQ(streams->m_lSize, 0x10Cu);
    EXPECT_EQ(*reinterpret_cast<const int32_t*>(cursor + 8), 36);
    EXPECT_STREQ(cursor + 12, "streams.wav");
    EXPECT_EQ(cursor[140], '\0');
    cursor += streams->m_lSize;

    const auto* headers = reinterpret_cast<const SSynthCmdBase*>(cursor);
    EXPECT_EQ(headers->m_lType, 0x101u);
    ASSERT_EQ(headers->m_lSize, 0x8Cu);
    EXPECT_EQ(*reinterpret_cast<const int32_t*>(cursor + 8), 24);
    EXPECT_STREQ(cursor + 12, "headers.whd");
    cursor += headers->m_lSize;

    const auto* waves = reinterpret_cast<const SSynthCmdBase*>(cursor);
    EXPECT_EQ(waves->m_lType, 0x100u);
    ASSERT_EQ(waves->m_lSize, 0x8Cu);
    EXPECT_EQ(*reinterpret_cast<const int32_t*>(cursor + 8), 12);
    EXPECT_STREQ(cursor + 12, "resident.wav");
    cursor += waves->m_lSize;

    const auto* end = reinterpret_cast<const SSynthCmdBase*>(cursor);
    EXPECT_EQ(end->m_lType, 0x10000u);
    EXPECT_EQ(end->m_lSize, sizeof(SSynthCmdBase));
    EXPECT_EQ(cursor + sizeof(SSynthCmdBase), soundDll.m_Submitted + soundDll.m_SubmittedSize);
}

TEST(AudioDll, InstallWavesReturnsSendFailureAfterWaiting)
{
    ScopedAudioEvents events;
    ObservedBankSubmitDll soundDll;
    soundDll.m_SendResult = false;

    EXPECT_FALSE(soundDll.InstallWaves(12, "resident.wav"));

    EXPECT_EQ(soundDll.m_SendCalls, 1);
    EXPECT_EQ(soundDll.m_CommandBytesAtSend, 0x8C);
    ASSERT_EQ(soundDll.m_SubmittedSize, 0x8C + sizeof(SSynthCmdBase));
    const auto* end = reinterpret_cast<const SSynthCmdBase*>(soundDll.m_Submitted + 0x8C);
    EXPECT_EQ(end->m_lType, 0x10000u);
    EXPECT_EQ(end->m_lSize, sizeof(SSynthCmdBase));
    ASSERT_EQ(soundDll.m_StepCount, 3);
    EXPECT_EQ(soundDll.m_Steps[0], ObservedBankSubmitDll::ReadyCheck);
    EXPECT_EQ(soundDll.m_Steps[1], ObservedBankSubmitDll::Send);
    EXPECT_EQ(soundDll.m_Steps[2], ObservedBankSubmitDll::ReadyCheck);
}

TEST(AudioDll, SendSynthCmdResetsPendingCommandsAndWaitsBeforeSend)
{
    ScopedAudioEvents events;
    ObservedBankSubmitDll soundDll;
    soundDll.SeedPendingCommands();
    char* pendingEnd = soundDll.m_pSynthCmd;

    soundDll.SendSynthCmd(0x80);

    EXPECT_EQ(soundDll.m_SendCalls, 1);
    EXPECT_EQ(soundDll.m_CommandPointerAtFirstReady, pendingEnd);
    EXPECT_EQ(soundDll.m_CommandBytesAtSend, sizeof(SSynthCmdBase));
    ASSERT_EQ(soundDll.m_SubmittedSize, 2 * sizeof(SSynthCmdBase));
    const auto* commands = reinterpret_cast<const SSynthCmdBase*>(soundDll.m_Submitted);
    EXPECT_EQ(commands[0].m_lType, 0x80u);
    EXPECT_EQ(commands[0].m_lSize, sizeof(SSynthCmdBase));
    EXPECT_EQ(commands[1].m_lType, 0x10000u);
    EXPECT_EQ(commands[1].m_lSize, sizeof(SSynthCmdBase));
    ASSERT_EQ(soundDll.m_StepCount, 2);
    EXPECT_EQ(soundDll.m_Steps[0], ObservedBankSubmitDll::ReadyCheck);
    EXPECT_EQ(soundDll.m_Steps[1], ObservedBankSubmitDll::Send);
}

TEST(AudioDll, SendSynthCmdDoesNotSubmitWhenSoundIsUninitialized)
{
    ScopedAudioEvents events;
    ObservedBankSubmitDll soundDll;
    soundDll.m_bSoundInitialized = false;
    soundDll.SeedPendingCommands();
    char* pendingEnd = soundDll.m_pSynthCmd;

    soundDll.SendSynthCmd(0x80);

    EXPECT_EQ(soundDll.m_pSynthCmd, pendingEnd);
    EXPECT_EQ(soundDll.m_SendCalls, 0);
    EXPECT_EQ(soundDll.m_ReadyChecks, 0);
    EXPECT_EQ(soundDll.m_StepCount, 0);
}

TEST(AudioDll, SceneCommandsSubmitThroughSendSynthCmd)
{
    for (const uint32_t command : {0x80u, 0x81u})
    {
        SCOPED_TRACE(command);
        ScopedAudioEvents events;
        ObservedBankSubmitDll soundDll;
        soundDll.SeedPendingCommands();
        char* pendingEnd = soundDll.m_pSynthCmd;

        if (command == 0x80)
            soundDll.PushScene("audio-submit-test");
        else
            soundDll.PopScene();

        EXPECT_EQ(soundDll.m_SendSynthCmdCalls, 1);
        EXPECT_EQ(soundDll.m_LastSynthCmd, command);
        EXPECT_EQ(soundDll.m_SendCalls, 1);
        EXPECT_EQ(soundDll.m_CommandPointerAtFirstReady, pendingEnd);
        EXPECT_EQ(soundDll.m_CommandBytesAtSend, sizeof(SSynthCmdBase));
        ASSERT_EQ(soundDll.m_SubmittedSize, 2 * sizeof(SSynthCmdBase));
        const auto* commands = reinterpret_cast<const SSynthCmdBase*>(soundDll.m_Submitted);
        EXPECT_EQ(commands[0].m_lType, command);
        EXPECT_EQ(commands[0].m_lSize, sizeof(SSynthCmdBase));
        EXPECT_EQ(commands[1].m_lType, 0x10000u);
        EXPECT_EQ(commands[1].m_lSize, sizeof(SSynthCmdBase));
        ASSERT_EQ(soundDll.m_StepCount, 3);
        EXPECT_EQ(soundDll.m_Steps[0], ObservedBankSubmitDll::ReadyCheck);
        EXPECT_EQ(soundDll.m_Steps[1], ObservedBankSubmitDll::Send);
        EXPECT_EQ(soundDll.m_Steps[2], ObservedBankSubmitDll::ReadyCheck);
    }
}

class AudioSoundObjectTest : public Tests::EngineFixture
{
};

TEST_F(AudioSoundObjectTest, AppendSourceCommandBuildsDirectSound2DCommand)
{
    ZDllSoundWintel soundDll;
    soundDll.InitFrame();

    ZSoundObject object;
    object.Initalize();
    object.m_eSourceType = ZSoundObject::SOURCE_2D;
    object.m_eState = STATE_STARTPLAY;
    object.m_lSoundFlags = 8;
    object.m_lBufferId = -1;
    object.m_fPrio = 42.0f;
    object.m_fStartOffset = 1.5f;
    object.m_lPan = -250;
    object.m_fVolumeAttenuation[1] = 0.75f;
    SWave wave{};
    wave.m_lHeaderOffset = 0x1235;

    soundDll.AppendSourceCommand(&object, 0x4567, &wave);

    const auto* command = reinterpret_cast<const SStartSound2D*>(soundDll.m_pSynthCmdBuffer);
    EXPECT_EQ(command->m_lType, 1u);
    EXPECT_EQ(command->m_lSize, sizeof(SStartSound2D));
    EXPECT_EQ(command->m_lFlags & 1, 1);
    EXPECT_EQ(command->m_lSndRef, 0x4567u);
    EXPECT_EQ(command->m_lHeaderOffset, 0x1234u);
    EXPECT_EQ(command->m_lBufferId, 127);
    EXPECT_EQ(command->m_lStartOffset, 384u);
    EXPECT_EQ(command->m_lPan, -250);
    EXPECT_EQ(command->m_fVolume, 75.0f);
}

TEST(AudioDll, SynthResultsUpdateSoundObjectState)
{
    ZDllSoundWintel soundDll;
    soundDll.m_ObjectManager.Initialize();
    ZSoundObject* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    const ZREF reference = object->m_lKey;

    struct Result
    {
        SSynthCmdBase command;
        uint32_t reference;
        int32_t value;
    } result{{0x1003, sizeof(Result)}, reference, 0};

    object->m_fTimeLeft = 5.0f;
    ASSERT_TRUE(soundDll.ProcessSynthCmd(reinterpret_cast<const char*>(&result)));
    EXPECT_EQ(object->m_fTimeLeft, 7.0f);
    EXPECT_NE(object->m_lSoundFlags & 0x40000u, 0u);

    result.command.m_lType = 0x1004;
    result.value = 23;
    ASSERT_TRUE(soundDll.ProcessSynthCmd(reinterpret_cast<const char*>(&result)));
    EXPECT_EQ(object->GetBufferId(), 23);

    result.command.m_lType = 0x1008;
    result.value = 2;
    ASSERT_TRUE(soundDll.ProcessSynthCmd(reinterpret_cast<const char*>(&result)));
    EXPECT_EQ(object->GetPoseData(), soundDll.m_pMetaMemory + 0x2000);
    EXPECT_NE(object->m_lSoundFlags & 0x10000000u, 0u);

    // Later chunks refresh the pointer, not the first-pose acknowledgement.
    object->m_lSoundFlags &= ~0x10000000u;
    result.value = 3;
    ASSERT_TRUE(soundDll.ProcessSynthCmd(reinterpret_cast<const char*>(&result)));
    EXPECT_EQ(object->GetPoseData(), soundDll.m_pMetaMemory + 0x3000);
    EXPECT_EQ(object->m_lSoundFlags & 0x10000000u, 0u);

    object->m_eState = STATE_PLAYING;
    result.command.m_lType = 0x1002;
    ASSERT_TRUE(soundDll.ProcessSynthCmd(reinterpret_cast<const char*>(&result)));
    EXPECT_EQ(object->m_eState, STATE_DEPRICATED);
}

TEST_F(AudioSoundObjectTest, M00BriefingFirstPoseReleasesSynthMetadataWait)
{
    // Dump M00-climb-44760: MB_04D is ready ADPCM, but still waiting for lip sync.
    ZDllSoundWintel soundDll;
    soundDll.m_ObjectManager.Initialize();
    ZSoundObject* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    object->m_eSourceType = ZSoundObject::SOURCE_2D_PURE;
    object->m_eState = STATE_PLAYING;
    object->m_lSoundFlags = 0x4C066u;
    ASSERT_EQ(object->GetPoseData(), nullptr);

    SWaveHeader header{};
    header.m_iDataType = 17;
    header.m_iFlags = 0x80;
    header.m_lSampleRate = 17732;
    header.m_lBitsPerSample = 4;
    header.m_lDataSize = 312986;
    header.m_lPackedSize = 78848;
    header.m_lNumChannels = 1;
    header.m_lNumSamples = 156493;
    header.m_lBlockAlign = 1024;
    header.m_lSamplesPerBlock = 2041;
    header.m_iPosChunkSize = 4;
    header.m_iSoundChunkSize = 32;
    ZSynthDS synth;
    TestSoundBuffer buffer(&synth);
    ASSERT_TRUE(buffer.Create(&header, 2, 0));
    ZIOStream stream;
    buffer.m_pStream = &stream;
    buffer.m_bReady = true;
    synth.RenderBuffer(&buffer);
    EXPECT_TRUE(buffer.WaitingForMetaSync());
    EXPECT_FALSE(buffer.m_bStarted);

    struct Result
    {
        SSynthCmdBase command;
        uint32_t reference;
        int32_t segment;
    } result{{0x1008, sizeof(Result)}, object->m_lKey, 0};
    ASSERT_TRUE(soundDll.ProcessSynthCmd(reinterpret_cast<const char*>(&result)));
    SWave wave{};
    soundDll.InitFrame();
    soundDll.AppendSourceCommand(object, object->m_lKey, &wave);
    auto* command = reinterpret_cast<SStartSoundBase*>(soundDll.m_pSynthCmdBuffer);
    EXPECT_EQ(command->m_lFlags & 3, 2);
    buffer.Update(command);
    EXPECT_FALSE(buffer.WaitingForMetaSync());
    synth.RenderBuffer(&buffer);
    EXPECT_TRUE(buffer.m_bStarted);
    EXPECT_TRUE(buffer.m_bPlaying);
    buffer.m_pStream = nullptr;
}

TEST_F(AudioSoundObjectTest, M00MetadataDecodeAndFirstPoseStartOnceWithoutChangingPitch)
{
    ZDllSoundWintel soundDll;
    soundDll.m_ObjectManager.Initialize();
    ZSoundObject* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    object->m_eSourceType = ZSoundObject::SOURCE_2D_PURE;
    object->m_eState = STATE_PLAYING;
    object->m_lSoundFlags = 0x4C066u;
    object->m_lPitch = 0;
    object->m_lDeltaPitch = 0;
    object->m_iVolume = 79;
    object->m_lNumPathes = 0;

    struct Headers
    {
        uint32_t reserved;
        SWaveHeader wave;
    } headers{};
    auto& header = headers.wave;
    header.m_iDataType = 17;
    header.m_iFlags = 0x80;
    header.m_lSampleRate = 17732;
    header.m_lBitsPerSample = 4;
    header.m_lDataSize = 312986;
    header.m_lPackedSize = 78848;
    header.m_lNumChannels = 1;
    header.m_lDataOffset = 0x3C33EC00;
    header.m_lNumSamples = 156493;
    header.m_lBlockAlign = 1024;
    header.m_lSamplesPerBlock = 2041;
    header.m_iPosChunkSize = 4;
    header.m_iSoundChunkSize = 32;

    BriefingIOStreamer streamer;
    ASSERT_TRUE(streamer.Create(8, 0x4000, 300));
    ASSERT_TRUE(streamer.SetAudioStreamFile("synthetic-briefing.str", nullptr));
    char metadata[8 * 0x1000]{};
    streamer.SetMetaMem(metadata);
    ZSynthDS synth;
    synth.m_pStreamer = &streamer;
    synth.m_pPoseDestAddr = soundDll.m_pMetaMemory;
    for (int i = 0; i < 4; ++i)
        streamer.m_Streams[i].m_pUserData = &synth.m_BufferGroups[i];
    BriefingDSBuffer device;
    _ZSoundBufferDS buffer(&synth);
    // Only device creation is substituted; decoding, locking, updates and Start are real.
    ASSERT_TRUE(buffer.ZSoundBufferWintel::Create(&header, 2, 0));
    buffer.m_pDSBuffer = &device;
    SStartSoundBase allocation{};
    ASSERT_TRUE(buffer.AllocateWaveResource(nullptr, &allocation));
    ZIOStream* stream = buffer.m_pStream;
    ASSERT_NE(stream, nullptr);
    EXPECT_EQ(buffer.m_lBufferSize, 7104u);
    EXPECT_EQ(stream->m_lMetaChunkSize, 4096);
    EXPECT_EQ(stream->m_lDataChunks, 2);
    EXPECT_EQ(stream->m_lNumMetaChunks, 3);
    EXPECT_EQ(stream->m_lBytesLeftInStream, 78848);

    ASSERT_TRUE(streamer.Update());
    EXPECT_TRUE(streamer.m_CurrentStream.m_bMetaData);
    EXPECT_EQ(streamer.m_CurrentStream.m_lLoadOffset, 0x3C33EC00u);
    ASSERT_TRUE(streamer.Update());
    EXPECT_TRUE(stream->m_bMetaDataReady);
    EXPECT_EQ(stream->m_lBytesReady, 0);
    EXPECT_EQ(streamer.m_CurrentStream.m_lLoadOffset, 0x3C33FC00u);
    for (int i = 0; i < 8 && !stream->m_bPreloadReady; ++i)
        ASSERT_TRUE(streamer.Update());
    ASSERT_TRUE(stream->m_bPreloadReady);
    EXPECT_EQ(stream->m_lBytesReady, 32768);

    SWave wave{};
    wave.m_lHeaderOffset = sizeof(headers.reserved);
    auto emitSource = [&]()
    {
        char packet[sizeof(SStartSound2D) + sizeof(SSynthCmdBase)]{};
        soundDll.m_pSynthCmd = packet;
        soundDll.AppendSourceCommand(object, object->m_lKey, &wave);
        auto* end = reinterpret_cast<SSynthCmdBase*>(soundDll.m_pSynthCmd);
        end->m_lType = 0x10000;
        end->m_lSize = sizeof(SSynthCmdBase);
        std::memcpy(synth.GetInputFrameBuffer(), packet, sizeof(packet));
        soundDll.m_pSynthCmd = soundDll.m_pSynthCmdBuffer;
        synth.CommitFrame();
    };
    buffer.m_rSndObj = object->m_lKey;
    _ZSoundBuffer* buffers[]{&buffer};
    synth.m_pBuffers = buffers;
    synth.m_lNumBuffers = 1;
    synth.m_pWaveHeaders = reinterpret_cast<char*>(&headers);
    synth.m_lWaveHeadersSize = sizeof(headers);
    emitSource();
    EXPECT_EQ(device.Frequency, 17732u);
    EXPECT_EQ(device.Volume, -204);
    synth.RenderBuffer(&buffer);
    ASSERT_TRUE(buffer.m_bReady);
    EXPECT_TRUE(buffer.WaitingForMetaSync());
    EXPECT_EQ(device.Plays, 0);
    EXPECT_EQ(device.Locks, 1);
    EXPECT_EQ(device.Unlocks, 1);
    EXPECT_EQ(device.LastLockSize, 7104u);
    for (int i = 0; i < 3552; ++i)
        EXPECT_EQ(device.PCM[i], i < 2041 ? 1000 : 2000);
    EXPECT_EQ(buffer.m_Inf.m_dwSampleCnt, 3552);
    EXPECT_EQ(stream->m_lBytesReady, 30984);
    EXPECT_EQ(synth.m_lPosesLoadedCnt, 1);
    EXPECT_FALSE(stream->m_bMetaDataReady);

    synth.InitFrame();
    synth.BuildFrame();
    EXPECT_EQ(synth.m_lTransferRequestCnt, 1u);
    synth.ExecuteTransferRequests();
    auto* pose = reinterpret_cast<SSynthCmdBase*>(synth.GetResultFrameBuffer());
    ASSERT_EQ(pose->m_lType, 0x1008u);
    ASSERT_TRUE(soundDll.ProcessSynthCmd(reinterpret_cast<const char*>(pose)));
    ASSERT_NE(object->GetPoseData(), nullptr);
    EXPECT_EQ(std::memcmp(object->GetPoseData(), metadata, 4096), 0);
    EXPECT_NE(object->m_lSoundFlags & 0x10000000u, 0u);

    emitSource();
    EXPECT_FALSE(buffer.WaitingForMetaSync());
    synth.RenderBuffer(&buffer);
    EXPECT_EQ(device.Plays, 1);
    EXPECT_EQ(device.Positions, 1);
    EXPECT_EQ(device.Cursor, 0u);
    EXPECT_EQ(device.PlayFlags, static_cast<DWORD>(DSBPLAY_LOOPING));
    EXPECT_EQ(synth.m_lStartedBuffersCnt, 1);
    for (int frame = 0; frame < 3; ++frame)
    {
        emitSource();
        synth.RenderBuffer(&buffer);
    }
    EXPECT_EQ(device.Frequency, 17732u);
    EXPECT_EQ(device.Plays, 1);
    EXPECT_EQ(device.Positions, 1);
    EXPECT_EQ(device.Locks, 1);
    EXPECT_EQ(buffer.m_Inf.m_dwSampleCnt, 3552);

    device.Cursor = 3552;
    synth.RenderBuffer(&buffer);
    EXPECT_EQ(device.Locks, 2);
    EXPECT_EQ(device.LastLockOffset, 0u);
    EXPECT_EQ(device.LastLockSize, 3552u);
    EXPECT_EQ(buffer.m_Inf.m_dwSampleCnt, 5328);
    EXPECT_EQ(device.Plays, 1);
    EXPECT_EQ(device.Positions, 1);

    buffer.Free();
    synth.m_pBuffers = nullptr;
    synth.m_lNumBuffers = 0;
    synth.m_pWaveHeaders = nullptr;
    synth.m_pStreamer = nullptr;
    streamer.Destroy();
}

TEST(AudioDll, PackedSoundResolvesItsWaveByByteOffset)
{
    ZDllSoundWintel soundDll;
    char packedData[256]{};
    constexpr int soundOffset = 32;
    constexpr int waveOffset = 128;
    auto* sound = reinterpret_cast<SSound*>(packedData + soundOffset);
    sound->m_Type = ZAudioTypes::Sound;
    sound->m_lWaveOffset = waveOffset;
    auto* wave = reinterpret_cast<SWave*>(packedData + waveOffset);
    wave->m_Type = ZAudioTypes::Wave;

    ASSERT_TRUE(soundDll.InstallSounds(packedData, sizeof(packedData)));
    EXPECT_EQ(soundDll.GetPackedObject(soundOffset), sound);
    EXPECT_EQ(soundDll.GetWave(sound), wave);
    EXPECT_EQ(soundDll.GetPackedObject(sizeof(packedData) - 4), nullptr);
}

TEST_F(AudioSoundObjectTest, CalcPriorityMatchesDirectSound2DAnd3DFalloff)
{
    ZDllSoundWintel soundDll;
    ZSoundObject object;
    object.Initalize();
    object.m_dwPriority = 2;
    object.m_fVolumeAttenuation[1] = 0.5f;
    object.m_eSourceType = ZSoundObject::SOURCE_2D;

    soundDll.CalcPriority(&object);
    EXPECT_FLOAT_EQ(object.m_fPrio, 2600.0f);

    object.m_eSourceType = static_cast<ZSoundObject::ESourceType>(0);
    object.m_vPosition = {20.0f, 0.0f, 0.0f};
    object.m_fMinDist = 10.0f;
    object.m_fMinDistFactor = 1.0f;
    soundDll.CalcPriority(&object);
    EXPECT_FLOAT_EQ(object.m_fPrio, 2350.0f);
}

TEST_F(AudioSoundObjectTest, InitializedVolumeIsOneHundredPercent)
{
    ZSoundObject object;
    object.Initalize();
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 100.0f);

    object.SetVolumeAttenuation(-1.0f);
    EXPECT_FLOAT_EQ(object.GetVolumeAttenuation(), 0.0f);
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 0.0f);
    object.SetVolumeAttenuation(2.0f);
    EXPECT_FLOAT_EQ(object.GetVolumeAttenuation(), 1.0f);
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 100.0f);
}

TEST_F(AudioSoundObjectTest, CalculatedVolumeCombinesBothGainsGroupAndSignedObjectVolume)
{
    SSoundGroup group{};
    group.m_Values.m_fVolumeAttenuation = 0.01f;
    group.m_CalculatedValues.m_fVolumeAttenuation = 0.5f;
    ZSoundObject object;
    object.Initalize();
    object.SetVolumeAttenuation(0.5f);
    object.m_fVolumeAttenuation[1] = 0.25f;
    object.m_iVolume = 80;
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 10.0f);
    object.SetGroup(&group);
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 5.0f);

    object.m_iVolume = -1;
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 0.0f);
    object.m_iVolume = 127;
    object.m_fVolumeAttenuation[0] = 1.0f;
    object.m_fVolumeAttenuation[1] = 1.0f;
    group.m_CalculatedValues.m_fVolumeAttenuation = 2.0f;
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 100.0f);
    group.m_CalculatedValues.m_fVolumeAttenuation = -1.0f;
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 0.0f);
    object.SetGroup(nullptr);
}

TEST_F(AudioSoundObjectTest, InitializeRestoresBothAttenuationChannelsAndObjectVolume)
{
    ZSoundObject object;
    object.Initalize();
    object.m_fVolumeAttenuation[0] = 0.0f;
    object.m_fVolumeAttenuation[1] = 0.25f;
    object.m_iVolume = -1;
    object.m_fFadeStartTime = 3.0f;
    object.m_fFadeInterval = 4.0f;
    object.m_fFadeDestination = 0.5f;

    object.Initalize();

    EXPECT_FLOAT_EQ(object.m_fVolumeAttenuation[0], 1.0f);
    EXPECT_FLOAT_EQ(object.m_fVolumeAttenuation[1], 1.0f);
    EXPECT_EQ(object.m_iVolume, 100);
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 100.0f);
    EXPECT_FLOAT_EQ(object.m_fFadeStartTime, 0.0f);
    EXPECT_FLOAT_EQ(object.m_fFadeInterval, 0.0f);
    EXPECT_FLOAT_EQ(object.m_fFadeDestination, 0.0f);
}

TEST_F(AudioSoundObjectTest, PackedSoundReadsLiteralPCBytesWithoutChangingDeclaredLayout)
{
    SSound sound{};
    const auto* base = reinterpret_cast<const unsigned char*>(&sound);
    EXPECT_EQ(sizeof(SSound), 0x30u);
    EXPECT_EQ(reinterpret_cast<const unsigned char*>(&sound.m_lWaveOffset) - base, 0x14);
    EXPECT_EQ(reinterpret_cast<const unsigned char*>(&sound.m_fMinDist) - base, 0x18);
    EXPECT_EQ(reinterpret_cast<const unsigned char*>(&sound.m_lPitch) - base, 0x1C);
    EXPECT_EQ(reinterpret_cast<const unsigned char*>(&sound.m_LPCutOffFreq) - base, 0x24);

    // Independent literal PC bytes; poison 0x2B/0x2C to expose a two-byte-shifted read.
    const unsigned char tail[] = {0x02, 0x49, 0x01, 0x07, 0x03, 0xA5, 0x5A};
    std::memcpy(reinterpret_cast<unsigned char*>(&sound) + 0x26, tail, sizeof(tail));
    EXPECT_EQ(sound.GetSourceType(), 2);
    EXPECT_EQ(sound.GetVolume(), 73);
    EXPECT_EQ(sound.GetFlags(), 1);
    EXPECT_EQ(sound.GetMaxDistanceModel(), 7);
    EXPECT_EQ(sound.GetLoops(), 3);

    ZSoundObject object;
    object.Initalize();
    object.SetupSoundProps(sound);
    EXPECT_EQ(object.GetSourceType(), ZSoundObject::SOURCE_2D);
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 73.0f);
    EXPECT_TRUE(object.IsLooping());
    EXPECT_EQ(object.m_iMaxDistModel, 7);
    EXPECT_EQ(object.GetLoops(), 3);
    EXPECT_EQ(std::memcmp(base + 0x26, tail, sizeof(tail)), 0);

    SWaveHeader header{};
    const auto* headerBase = reinterpret_cast<const unsigned char*>(&header);
    EXPECT_EQ(sizeof(SWaveHeader), 0x34u);
    EXPECT_EQ(reinterpret_cast<const unsigned char*>(&header.m_iDataType) - headerBase, 0x08);
    EXPECT_EQ(reinterpret_cast<const unsigned char*>(&header.m_lSampleRate) - headerBase, 0x0C);
    EXPECT_EQ(reinterpret_cast<const unsigned char*>(&header.m_lDataSize) - headerBase, 0x14);
    EXPECT_EQ(reinterpret_cast<const unsigned char*>(&header.m_lDataOffset) - headerBase, 0x20);
}

TEST_F(AudioSoundObjectTest, SetupSoundPropsClampsSignedPackedVolumeAndResetsOnlyLocalGain)
{
    SSound sound{};
    SetPackedSoundBytes(sound, ZSoundObject::SOURCE_2D, 127, 1, 0, 3);
    sound.m_fMinDist = 2.0f;
    sound.m_lPitch = 600;
    ZSoundObject object;
    object.Initalize();
    object.m_fVolumeAttenuation[0] = 0.25f;
    object.m_fVolumeAttenuation[1] = 0.5f;
    object.SetPitch(100);

    object.SetupSoundProps(sound);

    EXPECT_EQ(object.m_iVolume, 100);
    EXPECT_FLOAT_EQ(object.m_fVolumeAttenuation[0], 1.0f);
    EXPECT_FLOAT_EQ(object.m_fVolumeAttenuation[1], 0.5f);
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 50.0f);
    EXPECT_EQ(object.GetSourceType(), ZSoundObject::SOURCE_2D);
    EXPECT_TRUE(object.IsLooping());
    EXPECT_EQ(object.GetLoops(), 3);
    EXPECT_EQ(object.GetPitch(), 600);
    EXPECT_EQ(object.GetDeltaPitch(), 500);
    EXPECT_FLOAT_EQ(object.GetMinDistance(), 200.0f);
    EXPECT_FLOAT_EQ(object.GetMinDistanceFactor(), 1.0f);

    SetPackedSoundBytes(sound, ZSoundObject::SOURCE_2D, 0xFF, 1, 0, 3);
    object.SetupSoundProps(sound);
    EXPECT_EQ(object.m_iVolume, 0);
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 0.0f);
    EXPECT_FLOAT_EQ(object.GetMinDistance(), 1.0f);
    EXPECT_FLOAT_EQ(object.GetMaxDistance(), 2.0f);
}

TEST_F(AudioSoundObjectTest, ConfigureSoundUsesLeafOffsetLoopsAndCalculatedGroupPitch)
{
    PackedPlaybackBank bank;
    bank.m_Sounds[0].m_lPitch = 1200;
    SetPackedSoundBytes(bank.m_Sounds[0], ZSoundObject::SOURCE_2D, 100, 0, 0, 3);
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    SSoundGroup group{};
    group.m_CalculatedValues.m_fPitch = 1200.0f;
    ZSoundObject object;
    object.Initalize();
    object.SetPitch(300);
    object.SetGroup(&group);
    SysInterface().m_fRealTime = TIMETYPE(6);

    object.ConfigureSound(&bank.m_Sounds[0]);

    EXPECT_EQ(object.GetSoundIdx(), bank.Offset(&bank.m_Sounds[0]));
    EXPECT_EQ(object.GetDeltaPitch(), 0);
    EXPECT_EQ(object.GetPitch(), 1200);
    EXPECT_EQ(object.GetCreateTime().secs, SysInterface().m_fRealTime.secs);
    EXPECT_FLOAT_EQ(object.GetTimeLeft(), 2.0f);
    object.SetGroup(nullptr);
}

TEST_F(AudioSoundObjectTest, FullGainSourceCommandUsesPercentNotUnitGain)
{
    ZDllSoundWintel soundDll;
    soundDll.InitFrame();
    ZSoundObject object;
    object.Initalize();
    object.SetSourceType(ZSoundObject::SOURCE_2D);
    object.m_eState = STATE_STARTPLAY;
    object.ClearBufferId();
    SWave wave{};
    wave.m_lHeaderOffset = 0x101;

    soundDll.AppendSourceCommand(&object, 0x4567, &wave);

    const auto* command = reinterpret_cast<const SStartSound2D*>(soundDll.m_pSynthCmdBuffer);
    EXPECT_FLOAT_EQ(command->m_fVolume, 100.0f);
    EXPECT_EQ(command->m_lFlags & 1, 1);
    EXPECT_EQ(object.m_eState, STATE_PLAYING);
}

TEST_F(AudioSoundObjectTest, FadeOutWaitsThenAdvancesByFrameDeltaAndClearsAtDestination)
{
    ZSoundObject object;
    object.Initalize();
    object.SetAutoDelete(false);
    object.m_lSoundFlags |= 0x4000u;
    object.SetDelay(0.5f);
    SysInterface().m_fActualTime = TIMETYPE(10);
    SysInterface().m_fActualTimeDelta = 0.5f;
    object.SetFadeOut(2.0f, 1.0f, 0.5f);
    EXPECT_FLOAT_EQ(object.m_fFadeStartTime, 11.5f);
    EXPECT_FLOAT_EQ(object.m_fFadeInterval, 0.25f);
    EXPECT_EQ(object.m_lSoundFlags & 0x180000u, 0x100000u);

    SysInterface().m_fActualTime = TIMETYPE(11.5f);
    object.Update();
    EXPECT_FLOAT_EQ(object.GetVolumeAttenuation(), 1.0f);
    SysInterface().m_fActualTime = TIMETYPE(12);
    object.Update();
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 87.5f);
    SysInterface().m_fActualTimeDelta = 1.5f;
    object.Update();
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 50.0f);
    EXPECT_EQ(object.m_lSoundFlags & 0x180000u, 0u);
    EXPECT_FLOAT_EQ(object.m_fFadeStartTime, 0.0f);
    EXPECT_FLOAT_EQ(object.m_fFadeInterval, 0.0f);
    EXPECT_FLOAT_EQ(object.m_fFadeDestination, 0.0f);
}

TEST_F(AudioSoundObjectTest, FadeInUsesMinimumIntervalAndClampsGain)
{
    ZSoundObject object;
    object.Initalize();
    object.SetAutoDelete(false);
    object.m_lSoundFlags |= 0x4000u;
    object.SetVolumeAttenuation(0.25f);
    SysInterface().m_fActualTime = TIMETYPE(3);
    SysInterface().m_fActualTimeDelta = 0.01f;
    object.SetFadeIn(0.0f, 0.0f, 1.0f);
    EXPECT_NEAR(object.m_fFadeInterval, 750.0f, 0.001f);
    EXPECT_EQ(object.m_lSoundFlags & 0x180000u, 0x80000u);

    SysInterface().m_fActualTime = TIMETYPE(4);
    object.Update();
    EXPECT_FLOAT_EQ(object.GetVolumeAttenuation(), 1.0f);
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 100.0f);
    EXPECT_EQ(object.m_lSoundFlags & 0x180000u, 0u);
    EXPECT_FLOAT_EQ(object.m_fFadeInterval, 0.0f);
}

TEST_F(AudioSoundObjectTest, FadeRequestsDoNotReverseDirectionOrRestartTheSameDestination)
{
    ZSoundObject object;
    object.Initalize();
    object.SetAutoDelete(false);
    object.m_lSoundFlags |= 0x4000u;
    object.SetVolumeAttenuation(0.5f);
    SysInterface().m_fActualTime = TIMETYPE(5);
    SysInterface().m_fActualTimeDelta = 0.1f;
    object.SetFadeOut(1.0f, 0.0f, 0.75f);
    object.SetFadeIn(1.0f, 0.0f, 0.25f);
    EXPECT_EQ(object.m_lSoundFlags & 0x180000u, 0u);

    object.SetFadeOut(2.0f, 0.0f, 0.25f);
    const float start = object.m_fFadeStartTime;
    const float rate = object.m_fFadeInterval;
    SysInterface().m_fActualTime = TIMETYPE(6);
    object.SetFadeOut(20.0f, 0.0f, 0.25f);
    EXPECT_FLOAT_EQ(object.m_fFadeStartTime, start);
    EXPECT_FLOAT_EQ(object.m_fFadeInterval, rate);
}

TEST_F(AudioSoundObjectTest, FadeOutToZeroStopsWithoutDeletingRetainedObject)
{
    ZSoundObject object;
    object.Initalize();
    object.SetAutoDelete(false);
    object.m_lSoundFlags |= 0x4000u;
    object.SetTimeLeft(10.0f);
    SysInterface().m_fActualTime = TIMETYPE(1);
    SysInterface().m_fActualTimeDelta = 1.0f;
    object.SetFadeOut(1.0f, 0.0f, 0.0f);
    SysInterface().m_fActualTime = TIMETYPE(2);
    object.Update();
    EXPECT_EQ(object.m_eState, STATE_DEPRICATED);
    EXPECT_FLOAT_EQ(object.GetCalculatedVolumeAttenuation(), 0.0f);
    EXPECT_FLOAT_EQ(object.GetTimeLeft(), 0.0f);
    EXPECT_EQ(object.m_lSoundFlags & 0x180000u, 0u);
}

TEST_F(AudioSoundObjectTest, FailedStartReturnsToIdleAndResetsFadeState)
{
    PackedPlaybackBank bank;
    ObservedBankSubmitDll soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    object->m_eState = STATE_STOPPED;
    object->m_fFadeStartTime = 1.0f;
    object->m_fFadeInterval = 2.0f;
    object->m_fFadeDestination = 0.5f;
    object->m_lSoundFlags |= 0x180000u;
    SysInterface().m_fRealTime = TIMETYPE(7);

    EXPECT_FALSE(object->Start());
    EXPECT_EQ(object->m_eState, STATE_IDLE);
    EXPECT_EQ(object->GetCreateTime().secs, SysInterface().m_fRealTime.secs);
    EXPECT_EQ(object->m_lSoundFlags & 0x180000u, 0u);
    EXPECT_FLOAT_EQ(object->m_fFadeStartTime, 0.0f);
    EXPECT_FLOAT_EQ(object->m_fFadeInterval, 0.0f);
    EXPECT_FLOAT_EQ(object->m_fFadeDestination, 0.0f);
    EXPECT_EQ(soundDll.m_RefTabB.Count(), 0);
    ZSoundObject::DestroyAndRelease(object);
}

TEST_F(AudioSoundObjectTest, ResolveSoundSelectsSequentialSetEntriesAndWraps)
{
    PackedPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    ZSoundObject object;
    object.Initalize();
    EXPECT_EQ(soundDll.ResolveSound(bank.Offset(&bank.m_Sounds[0]), &object), &bank.m_Sounds[0]);
    for (int i = 0; i < 7; ++i)
    {
        EXPECT_EQ(soundDll.ResolveSound(bank.Offset(&bank.m_Set), &object), &bank.m_Sounds[i % 3]);
        EXPECT_EQ(bank.m_Set.m_PlayedBitTable, static_cast<uint32_t>((i + 1) % 3));
    }
}

TEST_F(AudioSoundObjectTest, ResolveSoundRecursesThroughNestedSequentialSets)
{
    PackedPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    ZSoundObject object;
    object.Initalize();
    EXPECT_EQ(soundDll.ResolveSound(bank.Offset(&bank.m_NestedSet), &object), &bank.m_Sounds[0]);
    EXPECT_EQ(soundDll.ResolveSound(bank.Offset(&bank.m_NestedSet), &object), &bank.m_Sounds[2]);
    EXPECT_EQ(soundDll.ResolveSound(bank.Offset(&bank.m_NestedSet), &object), &bank.m_Sounds[1]);
    EXPECT_EQ(bank.m_Set.m_PlayedBitTable, 2u);
    EXPECT_EQ(bank.m_NestedSet.m_PlayedBitTable, 1u);
}

TEST_F(AudioSoundObjectTest, ResolveSoundRandomSelectionStaysWithinPackedEntries)
{
    PackedPlaybackBank bank;
    bank.m_Set.m_PlayType = 1;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    for (int i = 0; i < 16; ++i)
    {
        const auto* selected = soundDll.ResolveSound(bank.Offset(&bank.m_Set), nullptr);
        EXPECT_TRUE(selected == &bank.m_Sounds[0] || selected == &bank.m_Sounds[1] ||
            selected == &bank.m_Sounds[2]);
    }
}

TEST_F(AudioSoundObjectTest, ResolveSoundNoRepeatExhaustsChoicesAndAvoidsImmediateRepeat)
{
    PackedPlaybackBank bank;
    bank.m_Set.m_PlayType = 2;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    const auto* first = soundDll.ResolveSound(bank.Offset(&bank.m_Set), nullptr);
    const auto* second = soundDll.ResolveSound(bank.Offset(&bank.m_Set), nullptr);
    const auto* third = soundDll.ResolveSound(bank.Offset(&bank.m_Set), nullptr);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    ASSERT_NE(third, nullptr);
    EXPECT_NE(first, second);
    EXPECT_NE(first, third);
    EXPECT_NE(second, third);
    const auto* previous = third;
    for (int i = 0; i < 12; ++i)
    {
        const auto* selected = soundDll.ResolveSound(bank.Offset(&bank.m_Set), nullptr);
        EXPECT_TRUE(selected == &bank.m_Sounds[0] || selected == &bank.m_Sounds[1] ||
            selected == &bank.m_Sounds[2]);
        EXPECT_NE(selected, previous);
        previous = selected;
    }
}

TEST_F(AudioSoundObjectTest, ResolveSoundHandlesEmptyAndSingleEntrySets)
{
    PackedPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    EXPECT_EQ(soundDll.ResolveSound(0, nullptr), nullptr);
    EXPECT_EQ(soundDll.ResolveSound(sizeof(bank), nullptr), nullptr);
    bank.m_Set.m_Entries.m_lEntryCount = 0;
    EXPECT_EQ(soundDll.ResolveSound(bank.Offset(&bank.m_Set), nullptr), nullptr);
    bank.m_Set.m_Entries.m_lEntryCount = 1;
    bank.m_Set.m_PlayType = 2;
    EXPECT_EQ(soundDll.ResolveSound(bank.Offset(&bank.m_Set), nullptr), &bank.m_Sounds[0]);
    EXPECT_EQ(bank.m_Set.m_PlayType, 0u);
    EXPECT_EQ(bank.m_Set.m_PlayedBitTable, 0u);
}

TEST_F(AudioSoundObjectTest, WaveDurationSupportsSoundAndWaveButNotSequenceOrSet)
{
    PackedPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    EXPECT_FLOAT_EQ(soundDll.GetWaveDuration(bank.Offset(&bank.m_Sounds[0])), 2.0f);
    EXPECT_FLOAT_EQ(soundDll.GetWaveDuration(bank.Offset(&bank.m_Waves[1])), 3.0f);
    // PC 0x4C8240 accepts only Sound (1) and Wave (4), not Seq (3).
    EXPECT_FLOAT_EQ(soundDll.GetWaveDuration(bank.Offset(&bank.m_Sequence)), 0.0f);
    EXPECT_FLOAT_EQ(soundDll.GetWaveDuration(bank.Offset(&bank.m_Set)), 0.0f);
    EXPECT_FLOAT_EQ(soundDll.GetWaveDuration(0), 0.0f);
    EXPECT_FLOAT_EQ(soundDll.GetWaveDuration(static_cast<int>(sizeof(bank))), 0.0f);
}

TEST_F(AudioSoundObjectTest, AddNewPlayBufferRequiresIdleBeforeQueueing)
{
    PackedPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    object->SetOrigSoundIdx(bank.Offset(&bank.m_Sounds[0]));
    object->m_eState = STATE_STOPPED;
    object->SetBufferId(12);
    EXPECT_FALSE(soundDll.AddNewPlayBuffer(object));
    EXPECT_EQ(object->m_eState, STATE_STOPPED);
    EXPECT_EQ(object->GetBufferId(), 12);
    EXPECT_EQ(object->m_lSoundFlags & 0xC000u, 0u);
    EXPECT_EQ(soundDll.m_RefTabB.Count(), 0);
    ZSoundObject::DestroyAndRelease(object);
}

TEST_F(AudioSoundObjectTest, AddNewPlayBufferResolvesOriginalLeafAndConfiguresTiming)
{
    PackedPlaybackBank bank;
    bank.m_Sounds[0].m_lPitch = 1200;
    SetPackedSoundBytes(bank.m_Sounds[0], ZSoundObject::SOURCE_2D, 60, 0, 0, 3);
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    object->SetOrigSoundIdx(bank.Offset(&bank.m_NestedSet));
    object->SetSoundIdx(bank.Offset(&bank.m_Sounds[2]));
    object->SetBufferId(12);
    object->SetDelay(5.0f);
    object->SetLatency(9.0f);
    SysInterface().m_fRealTime = TIMETYPE(7);

    ASSERT_TRUE(soundDll.AddNewPlayBuffer(object));
    EXPECT_EQ(object->GetOrigSoundIdx(), bank.Offset(&bank.m_NestedSet));
    EXPECT_EQ(object->GetSoundIdx(), bank.Offset(&bank.m_Sounds[0]));
    EXPECT_EQ(object->GetPackedSound(), &bank.m_Sounds[0]);
    EXPECT_EQ(object->GetWave(), &bank.m_Waves[0]);
    EXPECT_EQ(object->GetBufferId(), -1);
    EXPECT_EQ(object->m_eState, STATE_PENDING);
    EXPECT_EQ(object->m_lSoundFlags & 0xC000u, 0xC000u);
    EXPECT_EQ(object->GetCreateTime().secs, SysInterface().m_fRealTime.secs);
    EXPECT_FLOAT_EQ(object->GetDelay(), 0.0f);
    EXPECT_FLOAT_EQ(object->GetLatency(), 0.0f);
    EXPECT_FLOAT_EQ(object->GetTimeLeft(), 3.0f);
    EXPECT_FLOAT_EQ(object->GetCalculatedVolumeAttenuation(), 60.0f);
    EXPECT_EQ(object->GetCalculatedPitch(), 1200);
    EXPECT_EQ(soundDll.m_RefTabB.Count(), 1);
    RefRun run{};
    soundDll.m_RefTabB.RunInitNxtRef(&run);
    EXPECT_EQ(soundDll.m_RefTabB.RunNxtRef(&run), object->m_lKey);
    EXPECT_TRUE(soundDll.AddNewPlayBuffer(object));
    EXPECT_EQ(soundDll.m_RefTabB.Count(), 1);
    soundDll.RemovePlayBuffer(object->m_lKey);
    ZSoundObject::DestroyAndRelease(object);
}

TEST_F(AudioSoundObjectTest, AddNewPlayBufferClampsShortWaveTimeLeftToPointThreeSeconds)
{
    PackedPlaybackBank bank;
    bank.m_Waves[0].m_fDuration = 0.01f;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    object->SetOrigSoundIdx(bank.Offset(&bank.m_Sounds[0]));
    ASSERT_TRUE(soundDll.AddNewPlayBuffer(object));
    EXPECT_FLOAT_EQ(object->GetTimeLeft(), 0.3f);
    soundDll.RemovePlayBuffer(object->m_lKey);
    ZSoundObject::DestroyAndRelease(object);
}

TEST_F(AudioSoundObjectTest, AddSound2dResolvesNestedSetAndRenderFrameEmitsFullGainStart)
{
    PackedPlaybackBank bank;
    ObservedBankSubmitDll soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    SysInterface().m_fRealTime = TIMETYPE(7);
    const ZREF reference = soundDll.AddSound2d(bank.Offset(&bank.m_NestedSet));
    ASSERT_NE(reference, 0u);
    auto* object = soundDll.SRefToPtr(reference);
    ASSERT_NE(object, nullptr);
    EXPECT_EQ(object->GetOrigSoundIdx(), bank.Offset(&bank.m_NestedSet));
    EXPECT_EQ(object->GetSoundIdx(), bank.Offset(&bank.m_Sounds[0]));
    EXPECT_EQ(object->m_eState, STATE_PENDING);
    EXPECT_TRUE(object->IsPlaying());
    EXPECT_EQ(soundDll.m_RefTabB.Count(), 1);

    ASSERT_TRUE(soundDll.RenderFrame());
    ASSERT_EQ(soundDll.m_SendCalls, 1);
    int starts = 0;
    const char* cursor = soundDll.m_Submitted;
    const char* end = cursor + soundDll.m_SubmittedSize;
    while (cursor + sizeof(SSynthCmdBase) <= end)
    {
        const auto* command = reinterpret_cast<const SSynthCmdBase*>(cursor);
        ASSERT_GE(command->m_lSize, sizeof(SSynthCmdBase));
        ASSERT_LE(command->m_lSize, static_cast<size_t>(end - cursor));
        if (command->m_lType == 0x10000)
            break;
        if (command->m_lType == 1)
        {
            ASSERT_GE(command->m_lSize, sizeof(SStartSound2D));
            const auto* start = reinterpret_cast<const SStartSound2D*>(command);
            ++starts;
            EXPECT_EQ(start->m_lSndRef, reference);
            EXPECT_EQ(start->m_lHeaderOffset, bank.m_Waves[0].m_lHeaderOffset & ~1u);
            EXPECT_EQ(start->m_lFlags & 1, 1);
            EXPECT_EQ(start->m_lBufferId, 127);
            EXPECT_FLOAT_EQ(start->m_fVolume, 100.0f);
        }
        cursor += command->m_lSize;
    }
    EXPECT_EQ(starts, 1);
    EXPECT_EQ(object->m_eState, STATE_PLAYING);
    soundDll.RemovePlayBuffer(reference);
    ZSoundObject::DestroyAndRelease(object);
}

TEST(AudioDefinitions, RegistersBothPcFactoryNamesAndAnonymousPropertyChain)
{
    auto& factory = ZBaseConRout::GetFactory();
    for (const char* name : {"ZGEOM_Audio_Definitions", "Audio_Definitions"})
    {
        SCOPED_TRACE(name);
        const auto* info = factory.Find(name);
        ASSERT_NE(info, nullptr);
        EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_Audio_Definitions");
        EXPECT_STREQ(info->RoutName(), "Audio_Definitions");
        EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
        EXPECT_EQ(info->Size(), 0x50u);
        EXPECT_EQ(info->RoutCases(), 32u);
        EXPECT_EQ(info->m_lPrio, 0);
    }
    EXPECT_EQ(sizeof(ZAudio_Definitions), 0x50u);
    EXPECT_TRUE((std::is_base_of_v<CBaseEvent<ZGEOM>, ZAudio_Definitions>));
    EXPECT_EQ(offsetof(ZAudio_Definitions, m_Effects), 0x30u);
    EXPECT_EQ(offsetof(ZAudio_Definitions, m_OSD), 0x40u);
    EXPECT_EQ(ZAudio_Definitions::Info.Name, nullptr);
    EXPECT_EQ(ZAudio_Definitions::Info.Super, &ZEventBase::Info);
    const auto* effects = reinterpret_cast<const RTP::ZDataProperty<ZSDOwner>*>(ZAudio_Definitions::Info.First);
    ASSERT_NE(effects, nullptr);
    EXPECT_EQ(effects->m_Node.m_Name, nullptr);
    EXPECT_EQ(effects->m_Node.m_Filter, 1u);
    EXPECT_EQ(effects->m_VirtualTable, &RTP::VirtualTables::Data_ZSDOwner);
    EXPECT_EQ(effects->m_Offset, CLASS_PROPERTY(ZAudio_Definitions, m_Effects));
    const auto* osd = reinterpret_cast<const RTP::ZDataProperty<ZSDOwner>*>(effects->m_Node.m_Next);
    ASSERT_NE(osd, nullptr);
    EXPECT_EQ(osd->m_Node.m_Name, nullptr);
    EXPECT_EQ(osd->m_Node.m_Filter, 1u);
    EXPECT_EQ(osd->m_VirtualTable, &RTP::VirtualTables::Data_ZSDOwner);
    EXPECT_EQ(osd->m_Offset, CLASS_PROPERTY(ZAudio_Definitions, m_OSD));
    EXPECT_EQ(osd->m_Node.m_Next, nullptr);
}

TEST_F(AudioProducerTest, FactoryCreatesRealEventWithConstructedSoundOwners)
{
    for (const char* name : {"ZGEOM_Audio_Definitions", "Audio_Definitions"})
    {
        SCOPED_TRACE(name);
        auto* event = ZBaseConRout::GetFactory().Create(name);
        ASSERT_NE(event, nullptr);
        auto* definitions = dynamic_cast<ZAudio_Definitions*>(event);
        EXPECT_NE(definitions, nullptr);
        if (definitions)
        {
            EXPECT_EQ(&event->GetProperties(), &ZAudio_Definitions::Info);
            EXPECT_EQ(event->GetRoutClassInfo()->Size(), 0x50u);
            EXPECT_EQ(event->GetRoutClassInfo()->RoutCases(), 32u);
            EXPECT_EQ(definitions->m_Effects.m_iSoundDefinitionIndex, 0);
            EXPECT_EQ(definitions->m_OSD.m_iSoundDefinitionIndex, 0);
            EXPECT_FALSE(definitions->m_Effects.IsEnsuringOneChannel());
            EXPECT_FALSE(definitions->m_OSD.IsEnsuringOneChannel());
            EXPECT_EQ(definitions->m_Effects.m_rLastPlayed, 0u);
            EXPECT_EQ(definitions->m_OSD.m_rLastPlayed, 0u);
        }
        event->Delete();
    }
}

TEST_F(AudioProducerTest, AnonymousLevelPropertiesLoadAndSaveOnlyDefinitionIndicesInPcOrder)
{
    ProducerDefinitions definitions;
    definitions.m_Effects.m_Time_AllowedToPlay = 123.0f;
    definitions.m_Effects.m_rLastPlayed = 0x1111;
    definitions.m_OSD.m_Time_AllowedToPlay = 456.0f;
    definitions.m_OSD.m_rLastPlayed = 0x2222;
    definitions.m_OSD.SetEnsureOneChannel(true);
    LoadProducerDefinitions(definitions, 0x34680, 0x4EC0);
    EXPECT_EQ(definitions.m_Effects.m_iSoundDefinitionIndex, 0x34680);
    EXPECT_EQ(definitions.m_OSD.m_iSoundDefinitionIndex, 0x4EC0);
    EXPECT_FLOAT_EQ(definitions.m_Effects.m_Time_AllowedToPlay, 123.0f);
    EXPECT_FLOAT_EQ(definitions.m_OSD.m_Time_AllowedToPlay, 456.0f);
    EXPECT_EQ(definitions.m_Effects.m_rLastPlayed, 0x1111u);
    EXPECT_EQ(definitions.m_OSD.m_rLastPlayed, 0x2222u);
    EXPECT_FALSE(definitions.m_Effects.IsEnsuringOneChannel());
    EXPECT_TRUE(definitions.m_OSD.IsEnsuringOneChannel());

    ZMemoryOutputStream memory;
    {
        ZPackedOutput output(memory, nullptr, ISerializerStream::TYPE_Tags,
            ISerializerStream::CONTENT_LevelFile, false);
        definitions.SaveObject(output);
        output.End();
    }
    AudioDefinitionInput bytes(memory);
    ZPackedInput input(&bytes);
    int effects = 0;
    int osd = 0;
    input.Exchange(ZToken::Void, effects);
    input.Exchange(ZToken::Void, osd);
    EXPECT_EQ(effects, 0x34680);
    EXPECT_EQ(osd, 0x4EC0);
    // End must follow the two Int32s, not runtime state or whole ZSDOwner structs.
    ASSERT_EQ(bytes.Remaining(), 1u);
    uint8_t endTag = 0;
    ASSERT_EQ(bytes.ReadRaw(reinterpret_cast<char*>(&endTag), 1), 1u);
    EXPECT_EQ(endTag, static_cast<uint8_t>(ZPackedStream::TAG_EndOfStream));
    input.End();
}

TEST_F(AudioProducerTest, InitPublishesSerializedOwnersAndEnablesOnlyOsdOneChannel)
{
    ProducerDefinitions definitions;
    Publish(definitions);
    EXPECT_EQ(m_GameData->m_pSoundDef_Effects, &definitions.m_Effects);
    EXPECT_EQ(m_GameData->m_pSoundDef_OSD, &definitions.m_OSD);
    EXPECT_FALSE(definitions.m_Effects.IsEnsuringOneChannel());
    EXPECT_TRUE(definitions.m_OSD.IsEnsuringOneChannel());
    EXPECT_EQ(m_GameData->GetAudioEffectsInterface().GetEnumSize(), 3u);
    EXPECT_EQ(m_GameData->GetAudioOSDInterface().GetEnumSize(), 6u);
}

TEST_F(AudioProducerTest, InitPreservesEachExistingInterfaceIndependentlyEvenForZeroDefinitions)
{
    ProducerDefinitions first;
    ProducerDefinitions second;
    LoadProducerDefinitions(second, m_Bank.Offset(&m_Bank.m_Effects), m_Bank.Offset(&m_Bank.m_OSD));
    first.Init();
    second.Init();
    EXPECT_EQ(m_GameData->m_pSoundDef_Effects, &first.m_Effects);
    EXPECT_EQ(m_GameData->m_pSoundDef_OSD, &first.m_OSD);
    EXPECT_EQ(first.m_Effects.m_iSoundDefinitionIndex, 0);
    EXPECT_EQ(first.m_OSD.m_iSoundDefinitionIndex, 0);
    EXPECT_FALSE(second.m_OSD.IsEnsuringOneChannel());

    m_GameData->m_pSoundDef_Effects = nullptr;
    second.Init();
    EXPECT_EQ(m_GameData->m_pSoundDef_Effects, &second.m_Effects);
    EXPECT_EQ(m_GameData->m_pSoundDef_OSD, &first.m_OSD);
    m_GameData->m_pSoundDef_OSD = nullptr;

    second.Init();
    EXPECT_EQ(m_GameData->m_pSoundDef_Effects, &second.m_Effects);
    EXPECT_EQ(m_GameData->m_pSoundDef_OSD, &second.m_OSD);
    EXPECT_TRUE(second.m_OSD.IsEnsuringOneChannel());
}

TEST_F(AudioPendingProducerTest, KeyboardFocusPacketSurvivesInitFramesWhileNativeConsumerIsPending)
{
    ZSynthDS synth;
    ScopedDummySynthBinding synthBinding(*m_SoundDll, synth);
    ASSERT_TRUE(m_AudioEvents.CreateHandshakeEvents());
    ASSERT_EQ(m_SoundDll->m_hSynthThread, nullptr);
    m_SoundDll->UseNativeHandshake();
    ASSERT_EQ(m_SoundDll->m_pSynthCmdBuffer, synth.GetInputFrameBuffer());
    ASSERT_NE(m_SoundDll->m_pSynthCmdBuffer, synth.GetResultFrameBuffer());

    ProducerDefinitions definitions;
    Publish(definitions);
    auto* windows = MakeProducerGeom<AudioProducerWindows>();
    auto* control = MakeProducerGeom<ZCONTROL>();
    auto* next = MakeProducerGeom<ZCONTROL>();
    control->m_pSystem = windows;
    control->SetNextFocus(next, Down);
    ZWMEVENT event{};
    event.Message = ZWM_KEYDOWN;
    event.Param1 = 0x7B;
    EXPECT_FALSE(control->WndMessage(&event));
    ASSERT_EQ(windows->m_FocusChanges, 1);
    const ZREF reference = definitions.m_OSD.m_rLastPlayed;
    ASSERT_NE(reference, 0u);
    ExpectStartCommand(reference, 0);
    ASSERT_EQ(m_SoundDll->m_SendCalls, 1);
    ASSERT_FALSE(m_SoundDll->ZDllSoundWintel::SynthModuleReady());
    char* pendingEnd = m_SoundDll->m_pSynthCmd;
    const int readyChecks = m_SoundDll->m_ReadyChecks;

    for (int i = 0; i < 4; ++i)
    {
        SCOPED_TRACE(i);
        m_SoundDll->InitFrame();
        EXPECT_TRUE(m_SoundDll->RenderFrame());
        EXPECT_EQ(m_SoundDll->m_pSynthCmd, pendingEnd);
        EXPECT_EQ(std::memcmp(synth.GetInputFrameBuffer(), m_SoundDll->m_Submitted,
            m_SoundDll->m_SubmittedSize), 0);
        EXPECT_EQ(m_SoundDll->m_ReadyChecks, readyChecks + i + 1);
        EXPECT_EQ(m_SoundDll->m_SendCalls, 1);
        EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 1);
        EXPECT_EQ(definitions.m_OSD.m_rLastPlayed, reference);
        EXPECT_EQ(windows->m_FocusChanges, 1);
        EXPECT_EQ(WaitForSingleObject(g_hCmdFrameProcessed, 0), WAIT_TIMEOUT);
    }
}

TEST_F(AudioProducerTest, KeyboardFocusProducerResolvesOsdEntryFourAndEmitsSynthStarts)
{
    ProducerDefinitions definitions;
    Publish(definitions);
    auto* windows = MakeProducerGeom<AudioProducerWindows>();
    auto* control = MakeProducerGeom<ZCONTROL>();
    auto* next = MakeProducerGeom<ZCONTROL>();
    control->m_pSystem = windows;
    const EFocusMove directions[]{Down, Up, Left, Right};
    for (int i = 0; i < 4; ++i)
    {
        SCOPED_TRACE(i);
        control->SetNextFocus(next, directions[i]);
        ZWMEVENT event{};
        event.Message = ZWM_KEYDOWN;
        event.Param1 = 0x7B + i;
        EXPECT_FALSE(control->WndMessage(&event));
        EXPECT_EQ(windows->m_pControlInFocus, next);
        EXPECT_EQ(windows->m_FocusChanges, i + 1);
        ASSERT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), i + 1);
        const ZREF reference = definitions.m_OSD.m_rLastPlayed;
        ASSERT_NE(reference, 0u);
        // Without AllowSounds, the next navigation key at the same time is throttled.
        EXPECT_FLOAT_EQ(definitions.m_OSD.m_Time_AllowedToPlay, static_cast<float>(SysInterface().GetRealTime()));
        ExpectStartCommand(reference, 0);
    }
}

TEST_F(AudioProducerTest, KeyboardWithoutNextFocusOrUnrelatedKeyDoesNotPlayOrAllowSounds)
{
    ProducerDefinitions definitions;
    Publish(definitions);
    auto* windows = MakeProducerGeom<AudioProducerWindows>();
    auto* control = MakeProducerGeom<ZCONTROL>();
    control->m_pSystem = windows;
    definitions.m_OSD.m_Time_AllowedToPlay = 100.0f;
    for (uint32_t key : {0x7Bu, 0x7Cu, 0x7Du, 0x7Eu, 42u})
        EXPECT_FALSE(control->OnKeyPress(key));
    EXPECT_EQ(windows->m_FocusChanges, 0);
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 0);
    EXPECT_EQ(definitions.m_OSD.m_rLastPlayed, 0u);
    EXPECT_FLOAT_EQ(definitions.m_OSD.m_Time_AllowedToPlay, 100.0f);
}

TEST_F(AudioProducerTest, ThrottledNavigationAllowsOnlyTheFollowingAttempt)
{
    ProducerDefinitions definitions;
    Publish(definitions);
    auto* windows = MakeProducerGeom<AudioProducerWindows>();
    auto* control = MakeProducerGeom<ZCONTROL>();
    auto* next = MakeProducerGeom<ZCONTROL>();
    control->m_pSystem = windows;
    control->SetNextFocus(next, Down);
    definitions.m_OSD.m_Time_AllowedToPlay = 100.0f;
    control->OnKeyPress(0x7B);
    EXPECT_EQ(windows->m_FocusChanges, 1);
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 0);
    EXPECT_FLOAT_EQ(definitions.m_OSD.m_Time_AllowedToPlay, static_cast<float>(SysInterface().GetRealTime()));
    control->OnKeyPress(0x7B);
    EXPECT_EQ(windows->m_FocusChanges, 2);
    ASSERT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 1);
    ExpectStartCommand(definitions.m_OSD.m_rLastPlayed, 0);
}

TEST_F(AudioProducerTest, ButtonClickProducerNotifiesOwnerThenResolvesOsdEntryFiveAndEmitsSynthStart)
{
    ProducerDefinitions definitions;
    Publish(definitions);
    auto* windows = MakeProducerGeom<AudioProducerWindows>();
    auto* button = MakeProducerGeom<ZBUTTON>();
    button->m_pSystem = windows;
    button->m_rOwner = windows->GetRef();
    button->SetControlId(73);
    ZWMEVENT event{};
    event.Message = ZWM_CLICK;
    EXPECT_TRUE(button->WndMessage(&event));
    EXPECT_EQ(windows->m_Commands, 1);
    EXPECT_EQ(windows->m_LastOwner, windows);
    EXPECT_EQ(windows->m_LastCommand, 73);
    ASSERT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 1);
    EXPECT_GT(definitions.m_OSD.m_Time_AllowedToPlay, static_cast<float>(SysInterface().GetRealTime()));
    ExpectStartCommand(definitions.m_OSD.m_rLastPlayed, 1);
}

TEST_F(AudioProducerTest, ButtonCommandCanSuppressOneClickAndFlagIsClearedForTheNextClick)
{
    ProducerDefinitions definitions;
    Publish(definitions);
    auto* windows = MakeProducerGeom<AudioProducerWindows>();
    auto* button = MakeProducerGeom<ZBUTTON>();
    button->m_pSystem = windows;
    button->m_rOwner = windows->GetRef();
    windows->m_SuppressClick = true;
    button->Click();
    EXPECT_EQ(windows->m_Commands, 1);
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 0);
    bool suppressed = true;
    ZEngineDataBase::GetGlobalCom()->GetVal("bNoButtonSound", &suppressed);
    EXPECT_FALSE(suppressed);
    windows->m_SuppressClick = false;
    button->Click();
    EXPECT_EQ(windows->m_Commands, 2);
    ASSERT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 1);
    ExpectStartCommand(definitions.m_OSD.m_rLastPlayed, 1);
}

TEST_F(AudioProducerTest, DisabledButtonDoesNotNotifyPlayOrConsumeSuppressionFlag)
{
    ProducerDefinitions definitions;
    Publish(definitions);
    auto* windows = MakeProducerGeom<AudioProducerWindows>();
    auto* button = MakeProducerGeom<ZBUTTON>();
    button->m_pSystem = windows;
    button->m_dwControlState = 32;
    ZEngineDataBase::GetGlobalCom()->SetVal("bNoButtonSound", true);
    button->Click();
    EXPECT_EQ(windows->m_Commands, 0);
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 0);
    bool suppressed = false;
    ZEngineDataBase::GetGlobalCom()->GetVal("bNoButtonSound", &suppressed);
    EXPECT_TRUE(suppressed);
}

TEST_F(AudioProducerTest, SceneProxyClassInitCreatesOnceAndClassInit2StartsThroughRealLifecycle)
{
    auto* proxy = MakeProxy();
    ZGEOM& geom = *proxy;
    EXPECT_EQ(proxy->GetSoundObject(), nullptr);
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 0);
    geom.ClassInit();
    auto* sound = proxy->GetSoundObject();
    ASSERT_NE(sound, nullptr);
    const ZREF reference = proxy->m_rZSoundRef;
    EXPECT_EQ(sound->m_rGeomRef, proxy->GetRef());
    EXPECT_EQ(sound->m_rParent, proxy->Parent()->GetRef());
    EXPECT_EQ(sound->GetOrigSoundIdx(), proxy->m_AudioRef);
    EXPECT_FALSE(sound->IsPlaying());
    EXPECT_FALSE(proxy->m_bActive);
    EXPECT_EQ(m_SoundDll->m_RefTabB.Count(), 0);
    geom.ClassInit();
    EXPECT_EQ(proxy->m_rZSoundRef, reference);
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 1);
    geom.ClassInit2();
    EXPECT_EQ(proxy->GetSoundObject(), sound);
    EXPECT_TRUE(proxy->m_bActive);
    EXPECT_EQ(sound->m_lSoundFlags & 0x2000u, 0x2000u);
    ExpectStartCommand(reference, 2);
}

TEST_F(AudioProducerTest, SceneProxyGetterAndSecondPassNeverAllocateWithoutFirstPass)
{
    auto* proxy = MakeProxy();
    EXPECT_EQ(proxy->GetSoundObject(), nullptr);
    proxy->ClassInit2();
    EXPECT_EQ(proxy->GetSoundObject(), nullptr);
    EXPECT_EQ(proxy->m_rZSoundRef, 0u);
    EXPECT_FALSE(proxy->m_bActive);
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 0);
    EXPECT_EQ(m_SoundDll->m_RefTabB.Count(), 0);
}

TEST_F(AudioProducerTest, SceneProxyInitializationWithoutDllCanRetryWhenDllIsAvailable)
{
    auto* proxy = MakeProxy();
    {
        ScopedSoundDllBinding missingDll(SysInterface(), nullptr);
        proxy->ClassInit();
        proxy->ClassInit2();
        EXPECT_EQ(proxy->GetSoundObject(), nullptr);
        EXPECT_EQ(proxy->m_rZSoundRef, 0u);
        EXPECT_FALSE(proxy->m_bActive);
    }
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 0);
    proxy->ClassInit();
    proxy->ClassInit2();
    ASSERT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 1);
    ExpectStartCommand(proxy->m_rZSoundRef, 2);
}

TEST_F(AudioProducerTest, SceneProxyDeferredOrUnplayableDoesNotStartUntilEnabled)
{
    auto* proxy = MakeProxy();
    proxy->ClassInit();
    auto* sound = proxy->GetSoundObject();
    ASSERT_NE(sound, nullptr);
    proxy->BaseGeom()->SetControl(0x400u, 0);
    proxy->ClassInit2();
    EXPECT_FALSE(sound->IsPlaying());
    EXPECT_FALSE(proxy->m_bActive);
    EXPECT_EQ(m_SoundDll->m_RefTabB.Count(), 0);
    // Clearing inactive synchronously calls Activate(true), so close the playable gate first.
    proxy->m_bPlayable = false;
    proxy->BaseGeom()->SetControl(0, 0x400u);
    EXPECT_FALSE(sound->IsPlaying());
    EXPECT_FALSE(proxy->m_bActive);
    EXPECT_EQ(m_SoundDll->m_RefTabB.Count(), 0);
    proxy->ClassInit2();
    EXPECT_FALSE(sound->IsPlaying());
    EXPECT_FALSE(proxy->m_bActive);
    EXPECT_EQ(m_SoundDll->m_RefTabB.Count(), 0);
    proxy->m_bPlayable = true;
    proxy->ClassInit2();
    ExpectStartCommand(proxy->m_rZSoundRef, 2);
}

TEST_F(AudioProducerTest, SceneProxyActivationStopsAndRestartsTheSamePooledSound)
{
    auto* proxy = MakeProxy();
    proxy->ClassInit();
    proxy->ClassInit2();
    auto* sound = proxy->GetSoundObject();
    ASSERT_NE(sound, nullptr);
    const ZREF reference = proxy->m_rZSoundRef;
    ASSERT_TRUE(sound->IsPlaying());
    proxy->Activate(false);
    EXPECT_FALSE(proxy->m_bActive);
    EXPECT_EQ(sound->m_lSoundFlags & 0x40000000u, 0x40000000u);
    EXPECT_FALSE(sound->IsPlaying());
    ASSERT_TRUE(m_SoundDll->ZDllSound::RenderFrame(m_SoundDll->m_RefTabB));
    EXPECT_EQ(m_SoundDll->m_RefTabB.Count(), 0);
    proxy->Activate(true);
    EXPECT_EQ(proxy->m_rZSoundRef, reference);
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 1);
    EXPECT_TRUE(proxy->m_bActive);
    EXPECT_EQ(sound->m_lSoundFlags & 0x40000000u, 0u);
    ExpectStartCommand(reference, 2);
}

TEST_F(AudioProducerTest, MenuMusicHelperStartsInactiveMariaThroughInt32TitleAlias)
{
    auto* originalTitle = MakeProxy();
    originalTitle->m_AudioRef = m_Bank.Offset(&m_Bank.m_Sounds[0]);
    auto* maria = MakeProxy();
    for (auto* proxy : {originalTitle, maria})
    {
        // The shipped menu compiles both music proxies with inactive control 0x400.
        proxy->BaseGeom()->SetControl(0x400u, 0);
        proxy->ClassInit();
        proxy->ClassInit2();
        ASSERT_NE(proxy->GetSoundObject(), nullptr);
        EXPECT_FALSE(proxy->GetSoundObject()->IsPlaying());
        EXPECT_FALSE(proxy->m_bActive);
        proxy->GetSoundObject()->SetActive(true);
    }
    auto* sceneCom = EngineData().GetSceneCom();
    sceneCom->SetVal("TitleMusic", static_cast<int>(originalTitle->GetRef()), CCOM_TYPE_REF);
    sceneCom->SetVal("MariaMusic", static_cast<int>(maria->GetRef()), CCOM_TYPE_REF);
    int mariaReference = 0;
    sceneCom->GetVal("MariaMusic", &mariaReference);
    // CMainMenu's camera-zero branch changes this alias; it does not start playback.
    sceneCom->SetVal("TitleMusic", mariaReference, CCOM_TYPE_INT32);
    auto* alias = sceneCom->GetpVal("TitleMusic", 0);
    ASSERT_NE(alias, nullptr);
    ASSERT_NE(alias->lType, nullptr);
    EXPECT_EQ(alias->lType->eComType, CCOM_TYPE_INT32);
    EXPECT_EQ(m_SoundDll->m_RefTabB.Count(), 0);
    EXPECT_EQ(maria->Control() & 0x400u, 0x400u);
    EXPECT_FALSE(maria->GetSoundObject()->IsPlaying());

    ScopedAudioRoutEvent guiEvent("ZXMLGUISystem");
    auto* gui = dynamic_cast<ZXMLGUISystem*>(guiEvent.Get());
    ASSERT_NE(gui, nullptr);
    gui->StopAndSetMusicFlags();

    EXPECT_EQ(maria->Control() & 0x400u, 0u);
    EXPECT_TRUE(maria->m_bActive);
    EXPECT_EQ(maria->GetSoundObject()->m_lSoundFlags & 0x40u, 0u);
    EXPECT_EQ(originalTitle->Control() & 0x400u, 0x400u);
    EXPECT_FALSE(originalTitle->GetSoundObject()->IsPlaying());
    EXPECT_NE(originalTitle->GetSoundObject()->m_lSoundFlags & 0x40u, 0u);
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 2);
    ExpectStartCommand(maria->m_rZSoundRef, 2);
}

TEST_F(AudioProducerTest, MenuMusicHelperUnpausesAndFadesInAnAlreadyPlayingTitleOverThreeSeconds)
{
    auto* title = MakeProxy();
    title->BaseGeom()->SetControl(0x400u, 0);
    title->ClassInit();
    title->ClassInit2();
    EngineData().GetSceneCom()->SetVal("TitleMusic", static_cast<int>(title->GetRef()), CCOM_TYPE_INT32);
    ScopedAudioRoutEvent guiEvent("ZXMLGUISystem");
    auto* gui = dynamic_cast<ZXMLGUISystem*>(guiEvent.Get());
    ASSERT_NE(gui, nullptr);
    gui->StopAndSetMusicFlags();
    ExpectStartCommand(title->m_rZSoundRef, 2);
    auto* sound = title->GetSoundObject();
    ASSERT_NE(sound, nullptr);
    sound->SetVolumeAttenuation(0.25f);
    sound->SetActive(true);

    gui->StopAndSetMusicFlags();

    EXPECT_EQ(sound->m_lSoundFlags & 0x40u, 0u);
    EXPECT_EQ(sound->m_lSoundFlags & 0x180000u, 0x80000u);
    EXPECT_FLOAT_EQ(sound->m_fFadeDestination, 1.0f);
    EXPECT_FLOAT_EQ(sound->m_fFadeInterval, 0.25f);
    EXPECT_FLOAT_EQ(sound->m_fFadeStartTime, static_cast<float>(SysInterface().m_fActualTime));
    EXPECT_FLOAT_EQ(sound->GetVolumeAttenuation(), 0.25f);
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 1);
}

TEST_F(AudioProducerTest, MenuMusicHelperPreservesExistingFadeOutButStillClearsPause)
{
    auto* title = MakeProxy();
    title->BaseGeom()->SetControl(0x400u, 0);
    title->ClassInit();
    title->ClassInit2();
    EngineData().GetSceneCom()->SetVal("TitleMusic", static_cast<int>(title->GetRef()), CCOM_TYPE_INT32);
    ScopedAudioRoutEvent guiEvent("ZXMLGUISystem");
    auto* gui = dynamic_cast<ZXMLGUISystem*>(guiEvent.Get());
    ASSERT_NE(gui, nullptr);
    gui->StopAndSetMusicFlags();
    auto* sound = title->GetSoundObject();
    ASSERT_NE(sound, nullptr);
    ASSERT_TRUE(sound->IsPlaying());
    sound->SetVolumeAttenuation(0.75f);
    sound->SetFadeOut(5.0f, 1.0f, 0.0f);
    ASSERT_NE(sound->m_lSoundFlags & 0x100000u, 0u);
    const float startTime = sound->m_fFadeStartTime;
    const float rate = sound->m_fFadeInterval;
    const float destination = sound->m_fFadeDestination;
    sound->SetActive(true);

    gui->StopAndSetMusicFlags();

    EXPECT_EQ(sound->m_lSoundFlags & 0x40u, 0u);
    EXPECT_EQ(sound->m_lSoundFlags & 0x180000u, 0x100000u);
    EXPECT_FLOAT_EQ(sound->m_fFadeStartTime, startTime);
    EXPECT_FLOAT_EQ(sound->m_fFadeInterval, rate);
    EXPECT_FLOAT_EQ(sound->m_fFadeDestination, destination);
    EXPECT_FLOAT_EQ(sound->GetVolumeAttenuation(), 0.75f);
    ExpectStartCommand(title->m_rZSoundRef, 2, 75.0f);
}

TEST_F(AudioProducerTest, MenuMusicHelperDistinguishesProxyGeomRefsFromBriefingAndTrainingSoundRefs)
{
    auto* credits = MakeProxy();
    auto* premission = MakeProxy();
    auto* briefing = MakeProxy();
    auto* training = MakeProxy();
    for (auto* proxy : {credits, premission, briefing, training})
    {
        proxy->BaseGeom()->SetControl(0x400u, 0);
        proxy->ClassInit();
        proxy->ClassInit2();
        ASSERT_NE(proxy->GetSoundObject(), nullptr);
        proxy->GetSoundObject()->SetActive(true);
    }
    auto* sceneCom = EngineData().GetSceneCom();
    sceneCom->SetVal("CreditsMusic", static_cast<int>(credits->GetRef()), CCOM_TYPE_REF);
    sceneCom->SetVal("PremissionAmbient", static_cast<int>(premission->GetRef()), CCOM_TYPE_REF);
    sceneCom->SetVal("MissionBriefing", static_cast<int>(briefing->m_rZSoundRef), CCOM_TYPE_INT32);
    sceneCom->SetVal("TraningInfoAmbient", static_cast<int>(training->m_rZSoundRef), CCOM_TYPE_INT32);
    ASSERT_NE(briefing->m_rZSoundRef, briefing->GetRef());
    ASSERT_NE(training->m_rZSoundRef, training->GetRef());
    ScopedAudioRoutEvent guiEvent("ZXMLGUISystem");
    auto* gui = dynamic_cast<ZXMLGUISystem*>(guiEvent.Get());
    ASSERT_NE(gui, nullptr);

    gui->StopAndSetMusicFlags();

    for (auto* proxy : {credits, premission, briefing, training})
    {
        EXPECT_EQ(proxy->GetSoundObject()->m_lSoundFlags & 0x40u, 0u);
        EXPECT_FALSE(proxy->GetSoundObject()->IsPlaying());
        EXPECT_EQ(proxy->Control() & 0x400u, 0x400u);
    }
    EXPECT_EQ(m_SoundDll->m_RefTabB.Count(), 0);
    EXPECT_EQ(m_SoundDll->m_ObjectManager.GetNumAllocated(), 4);
}

TEST_F(AudioProducerTest, OpenMenuFactoryFrameUpdateCreatesViewsAndPublishesItsOwnOsdDefinition)
{
    auto& factory = ZBaseConRout::GetFactory();
    for (const char* name : {"ZGROUP_ZHM3OpenMenu", "ZHM3OpenMenu"})
    {
        const auto* info = factory.Find(name);
        ASSERT_NE(info, nullptr);
        EXPECT_EQ(info->Size(), 0xDCu);
        EXPECT_EQ(info->RoutCases(), 48u);
        EXPECT_EQ(info->m_lPrio, 1);
        EXPECT_STREQ(info->m_szGeomName, "ZGROUP");
    }
    EXPECT_EQ(offsetof(Hitman::ZHM3OpenMenu, m_SoundDef), 0xC0u);
    AudioProducerMenuElements menuElements(*m_GameData);
    ScopedAudioRoutEvent guiEvent("ZXMLGUISystem");
    auto* gui = dynamic_cast<ZXMLGUISystem*>(guiEvent.Get());
    ASSERT_NE(gui, nullptr);
    menuElements.m_pXMLGUISystem = gui;
    // Exercise private CreateViews via its public caller; defer XML opening through the real TRC gate.
    gui->m_iNumOfWindows = 1;
    gui->m_eCurrentLayer = ZXMLGUISystem::ETRC;
    ScopedAudioRoutEvent openEvent("ZHM3OpenMenu");
    auto* openMenu = dynamic_cast<Hitman::ZHM3OpenMenu*>(openEvent.Get());
    ASSERT_NE(openMenu, nullptr);
    EXPECT_EQ(&openMenu->GetProperties(), &Hitman::ZHM3OpenMenu::Info);
    auto* owner = MakeProducerGeom<ZGROUP>();
    // Pair the event's owner pointer with a real geom event-list entry for destructor removal.
    owner->AttachEvent(*openMenu);
    EXPECT_EQ(owner->FindEvent("ZHM3OpenMenu"), openMenu);
    auto* receiver = MakeProducerGeom<AudioCreateViewsReceiver>();
    EngineData().GetSceneCom()->SetVal("rMenu", static_cast<int>(receiver->GetRef()), CCOM_TYPE_REF);
    std::strcpy(openMenu->m_szMenuName, "MainMenu");
    openMenu->m_SoundDef.m_iSoundDefinitionIndex = m_Bank.Offset(&m_Bank.m_OSD);
    ZSDOwner previousOSD;
    m_GameData->SetAudioOSDInterface(&previousOSD);
    ScopedAudioComBool failedLoad(*ZEngineDataBase::GetGlobalCom(), "bLoadGameFailed", true);

    openMenu->FrameUpdate();

    EXPECT_EQ(receiver->m_CreateViewsCalls, 1);
    EXPECT_EQ(m_GameData->m_pSoundDef_OSD, &openMenu->m_SoundDef);
    EXPECT_EQ(m_GameData->m_pSoundDef_Effects, nullptr);
    EXPECT_TRUE(openMenu->m_SoundDef.IsEnsuringOneChannel());
    EXPECT_EQ(openMenu->m_SoundDef.GetEnumSize(), 6u);
    EXPECT_TRUE(openMenu->m_bMenuActivationPending);
    EXPECT_STREQ(openMenu->m_sPendingMenuName.c_str(), "LoadGameFailedMenu");
    bool stillFailed = true;
    ZEngineDataBase::GetGlobalCom()->GetVal("bLoadGameFailed", &stillFailed);
    EXPECT_FALSE(stillFailed);

    // No ZAudio_Definitions object participates: this is the main-menu OSD producer.
    auto* windows = MakeProducerGeom<AudioProducerWindows>();
    auto* button = MakeProducerGeom<ZBUTTON>();
    button->m_pSystem = windows;
    button->m_rOwner = windows->GetRef();
    button->Click();
    ExpectStartCommand(openMenu->m_SoundDef.m_rLastPlayed, 1);
    // The deferred TRC window is only a gate; there is no fabricated window-stack entry.
    gui->m_iNumOfWindows = 0;
}

TEST_F(AudioSoundObjectTest, MappingUsesOneBasedMaterialIdsAndSymmetricUpperTriangle)
{
    PackedMappingBank<> bank;
    ZDllSoundWintel soundDll;
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    const uint32_t object0 = bank.Offset(&bank.m_Objects[0]);
    const uint32_t object1 = bank.Offset(&bank.m_Objects[1]);
    const uint32_t surface0 = bank.Offset(&bank.m_Surfaces[0]);
    const uint32_t surface1 = bank.Offset(&bank.m_Surfaces[1]);

    // Material IDs 4 and 2 become indices 3 and 1: max + min * (2 + 3) == 8.
    EXPECT_EQ(soundDll.GetMapping(object1, surface0), bank.m_Matrix[8]);
    EXPECT_EQ(soundDll.GetMapping(surface0, object1), bank.m_Matrix[8]);
    EXPECT_EQ(soundDll.GetMapping(object0, surface1), bank.m_Matrix[4]);
    EXPECT_EQ(soundDll.GetMapping(surface1, object0), bank.m_Matrix[4]);
    EXPECT_EQ(soundDll.GetMapping(object0, object1), bank.m_Matrix[3]);
    EXPECT_EQ(soundDll.GetMapping(surface0, surface1), bank.m_Matrix[9]);
    EXPECT_EQ(soundDll.GetMapping(object1, object1), bank.m_Matrix[18]);
}

TEST_F(AudioSoundObjectTest, MappingWidthReadsBothRawCountsAsUint32)
{
    PackedMappingBank<0x10010> bank;
    ZDllSoundWintel soundDll;
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    const uint32_t object = bank.Offset(&bank.m_Objects[1]);
    const uint32_t surface = bank.Offset(&bank.m_Surfaces[0]);

    bank.SetWidthParts(0x10000u, 3);
    EXPECT_EQ(soundDll.GetMapping(object, surface), bank.m_Matrix[0x10006]);
    EXPECT_NE(soundDll.GetMapping(object, surface), bank.m_Matrix[6]);
    bank.SetWidthParts(3, 0x10000u);
    EXPECT_EQ(soundDll.GetMapping(surface, object), bank.m_Matrix[0x10006]);
}

TEST_F(AudioSoundObjectTest, MappingReturnsZeroForMissingBankMatrixOrPackedObject)
{
    PackedMappingBank<> bank;
    ZDllSoundWintel soundDll;
    const uint32_t object = bank.Offset(&bank.m_Objects[0]);
    const uint32_t surface = bank.Offset(&bank.m_Surfaces[0]);
    EXPECT_EQ(soundDll.GetMapping(object, surface), 0u);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    EXPECT_EQ(soundDll.GetMapping(0, surface), 0u);
    EXPECT_EQ(soundDll.GetMapping(object, 0), 0u);
    EXPECT_EQ(soundDll.GetMapping(static_cast<uint32_t>(sizeof(bank)), surface), 0u);
    EXPECT_EQ(soundDll.GetMapping(object, static_cast<uint32_t>(sizeof(bank))), 0u);

    const uint32_t noMatrix = 0;
    std::memcpy(bank.m_Info, &noMatrix, sizeof(noMatrix));
    EXPECT_EQ(soundDll.GetMapping(object, surface), 0u);
}

TEST(AudioDll, FilterChainCommandsSerializeOcclusionPath)
{
    ZDllSoundWintel soundDll;
    auto* graph = ZUniMemory::New<ZSoundGraph>();
    graph->m_pExits = static_cast<SExit*>(ZUniMemory::Allocate(sizeof(SExit)));
    std::memset(graph->m_pExits, 0, sizeof(SExit));
    graph->m_pExits[0].m_fOpenness = 0.25f;
    graph->m_lNumExits = 1;
    graph->m_lNumPathes = 1;
    graph->m_Pathes[0].m_bNew = true;
    graph->m_Pathes[0].m_lRemapIdx = 7;
    graph->m_Pathes[0].m_lNumConnections = 1;
    graph->m_Pathes[0].m_Filters[0] = {0, 1, 0.0f};
    soundDll.m_pSoundGraph = graph;
    soundDll.InitFrame();

    soundDll.AddFilterChainCommands();

    const char* cursor = soundDll.m_pSynthCmdBuffer;
    EXPECT_EQ(reinterpret_cast<const SSynthCmdBase*>(cursor)->m_lType, 0x30u);
    cursor += 8;
    EXPECT_EQ(reinterpret_cast<const SSynthCmdBase*>(cursor)->m_lType, 0x41u);
    cursor += 16;
    EXPECT_EQ(reinterpret_cast<const SSynthCmdBase*>(cursor)->m_lType, 0x42u);
    EXPECT_EQ(reinterpret_cast<const SSynthFilterBase*>(cursor)->m_lNextFilter, 0);
    EXPECT_FLOAT_EQ(reinterpret_cast<const SCmdOcclusionWintel*>(cursor)->m_fOpenness, 0.25f);
    cursor += sizeof(SCmdOcclusionWintel);
    EXPECT_EQ(reinterpret_cast<const SSynthCmdBase*>(cursor)->m_lType, 0x40u);
    cursor += 8;
    EXPECT_EQ(reinterpret_cast<const SSynthCmdBase*>(cursor)->m_lType, 0x31u);
}

TEST(SoundGraph, InitializeParsesArraysAndTestsConnections)
{
    const uint32_t counts[] = {1, 0, 2, 1, 0};
    const size_t size = sizeof(counts) + sizeof(SExit) + 2 * sizeof(SGRoom) + sizeof(uint32_t);
    char* data = static_cast<char*>(ZUniMemory::Allocate(size));
    std::memset(data, 0, size);
    char* cursor = data;
    std::memcpy(cursor, counts, sizeof(counts));
    cursor += sizeof(counts);
    auto* exit = reinterpret_cast<SExit*>(cursor);
    exit->m_fOpenness = 1.0f;
    exit->m_lRoomId = 0;
    exit->m_lRoomId2 = 1;
    cursor += sizeof(SExit);
    auto* rooms = reinterpret_cast<SGRoom*>(cursor);
    rooms[0] = {0, 1, 0};
    rooms[1] = {0, 0, 1};
    cursor += 2 * sizeof(SGRoom);
    *reinterpret_cast<uint32_t*>(cursor) = (1u << 16);

    ZSoundGraph graph;
    graph.InstallLoadedGraph(data, static_cast<int>(size));
    graph.Initialize();

    EXPECT_EQ(graph.m_lNumExits, 1u);
    EXPECT_EQ(graph.m_lNumRooms, 2u);
    EXPECT_TRUE(graph.TestRooms(0, 1, false));
    graph.m_pExits[0].m_fOpenness = 0.0f;
    EXPECT_FALSE(graph.TestRooms(0, 1, false));
    EXPECT_TRUE(graph.TestRooms(0, 1, true));
}

TEST(SoundGraph, FindChainComparesConnectionSequence)
{
    ZSoundGraph graph;
    SPath paths[2]{};
    paths[0].m_lNumConnections = 2;
    paths[0].m_tConnections[0] = 3;
    paths[0].m_tConnections[1] = 7;
    paths[1].m_lNumConnections = 1;
    paths[1].m_tConnections[0] = 9;
    SPath wanted{};
    wanted.m_lNumConnections = 2;
    wanted.m_tConnections[0] = 3;
    wanted.m_tConnections[1] = 7;

    EXPECT_EQ(graph.FindChain(paths, 2, &wanted), 0);
    wanted.m_tConnections[1] = 8;
    EXPECT_EQ(graph.FindChain(paths, 2, &wanted), -1);
}

class AudioDirectSoundTest : public Tests::EngineFixture
{
};

using MusicControllerTest = Tests::EngineFixture;

TEST_F(MusicControllerTest, ConstructionPreservesPCPlaylistAndTimingDefaults)
{
    Hitman::ZMusicController music;
    EXPECT_FLOAT_EQ(music.m_fActionTime, 10.0f);
    EXPECT_FLOAT_EQ(music.m_fAdditionalActionTime, 0.0f);
    EXPECT_FLOAT_EQ(music.m_fMaxIdleTime, 2.0f);
    EXPECT_EQ(music.m_PreviousMusicId, 63);
    EXPECT_EQ(music.m_bLoopIdleList, 1);
    EXPECT_EQ(music.m_bLoopLocationList, 0);
    for (const auto& entry : music.m_LocationList)
    {
        EXPECT_EQ(static_cast<int>(entry.m_eMusic), 0);
        EXPECT_EQ(entry.m_lFlags, 0u);
        EXPECT_FLOAT_EQ(entry.m_fDelay, 0.0f);
    }
    EXPECT_EQ(static_cast<int>(music.m_EventQueue.m_eMusic), 0);
    EXPECT_EQ(music.m_EventQueue.m_lPriority, 0);
}

TEST_F(MusicControllerTest, EventQueuePreservesPriorityRejectionSideEffects)
{
    Hitman::ZMusicController music;
    auto* event = music.EventMusic(19, 7);
    ASSERT_EQ(event, &music.m_EventQueue);
    EXPECT_EQ(event->m_lFlags, 0x20020000u);
    EXPECT_FLOAT_EQ(event->m_fFadeOut, 2.0f);
    music.m_bPlaying = 1;
    music.m_CurrentMusic = *event;
    music.m_lLocationPlayIndex = 4;
    EXPECT_EQ(music.EventMusic(21, 7), nullptr);
    EXPECT_EQ(music.m_lLocationPlayIndex, 0);
    EXPECT_EQ(music.m_bQueuedEvent, 1);
    EXPECT_EQ(music.m_bLocationStall, 0);
    EXPECT_EQ(static_cast<int>(music.m_EventQueue.m_eMusic), 19);
    ASSERT_EQ(music.EventMusic(21, 8), &music.m_EventQueue);
    EXPECT_EQ(music.m_bTerminated, 1);
    ASSERT_TRUE(music.GetNextEntry());
    EXPECT_EQ(static_cast<int>(music.m_CurrentMusic.m_eMusic), 21);
    EXPECT_EQ(music.m_bQueuedEvent, 0);
}

TEST_F(MusicControllerTest, LocationLoopFlagAndActionPreemptionMatchPC)
{
    Hitman::ZMusicController music;
    music.AddToPlayList(0, 11, 0, 0.0f, 2.0f, 0.0f);
    ASSERT_TRUE(music.GetNextEntry());
    EXPECT_EQ(music.PeekNextEntry(), nullptr);
    music.m_bLoopLocationList = 1;
    EXPECT_EQ(music.PeekNextEntry(), &music.m_LocationList[0]);
    EXPECT_EQ(music.m_lLocationPlayIndex, 0);
    Hitman::SPlayListEntry action{};
    action.m_lFlags = 0x10000000u;
    music.m_lMode = 1;
    music.m_CurrentMusic.m_lFlags = 0;
    EXPECT_TRUE(music.CanPreempt(&action));
    music.m_CurrentMusic.m_lFlags = 0x40u;
    EXPECT_FALSE(music.CanPreempt(&action));
    music.m_CurrentMusic.m_lFlags = 0x80u;
    EXPECT_FALSE(music.CanPreempt(&action));
}

TEST_F(MusicControllerTest, MixClampsBeforeSignedSevenBitConversion)
{
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* sound = soundDll.AllocateObject();
    ASSERT_NE(sound, nullptr);
    Hitman::ZMusicController music;
    music.m_rMusic = static_cast<int>(sound->m_lKey);
    music.m_CurrentMusic.m_lFlags = 4u;
    music.m_fMixAdd = 0.0f;
    music.m_fCurrentMix = music.m_fMixTarget = 150.0f;
    EXPECT_TRUE(music.ControlMix());
    EXPECT_EQ(sound->GetLowpassValue(), 0);
    music.m_fCurrentMix = music.m_fMixTarget = -50.0f;
    EXPECT_TRUE(music.ControlMix());
    EXPECT_EQ(sound->GetLowpassValue(), 127);
    ZSoundObject::DestroyAndRelease(sound);
}

TEST_F(MusicControllerTest, FractionalActionExtensionSurvivesActionTransitions)
{
    static_assert(std::is_same_v<decltype(Hitman::ZMusicController::m_fAdditionalActionTime), float>);
    Hitman::ZMusicController music;
    music.m_lMode = 1;
    music.m_fAdditionalActionTime = 0.75f;
    SysInterface().FrameTime.secs = 2048;
    EXPECT_TRUE(music.ActionEnd());
    EXPECT_EQ(music.m_fActionExitTime.secs, 2048);
    EXPECT_FALSE(music.ActionEnd());
    music.ActionBegin();
    EXPECT_EQ(music.m_bExitAction, 0);
    EXPECT_FLOAT_EQ(music.m_fAdditionalActionTime, 0.75f);
}

TEST_F(AudioDirectSoundTest, CreateAndFreeWhenDeviceIsAvailable)
{
    ZSynthDS synth;
    if (!synth.Create())
        GTEST_SKIP() << "No DirectSound device is available";

    EXPECT_NE(synth.GetDS(), nullptr);
    synth.Free();
}

TEST_F(AudioDirectSoundTest, WintelInitializeProcessesSceneCommandAndEndsWhenDeviceIsAvailable)
{
    ScopedAudioEvents events;
    CConfiguration configuration;
    configuration.SetGenericOption("ForceSoftBuffers", "0");
    configuration.SetGenericOption("UseEAX", "0");
    configuration.SetGenericOption("ListenerMode", "2");
    ScopedSoundConfiguration configurationBinding(SysInterface(), &configuration);
    ScopedSoundOption enableDevice(SysInterface(), "EnableDirectSound", "1");
    ScopedSoundOption bufferCount(SysInterface(), "NumSoundBuffers", "8");
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding soundBinding(SysInterface(), &soundDll);
    soundDll.m_bClosing = true;

    soundDll.Initialize();
    if (!soundDll.GetNumSynths() || !soundDll.GetDirectSound())
        GTEST_SKIP() << "No DirectSound playback synth is available after the real Wintel probe";

    ASSERT_TRUE(soundDll.m_bSoundInitialized);
    EXPECT_FALSE(soundDll.m_bClosing);
    EXPECT_EQ(static_cast<int>(soundDll.m_eListenerMode), 2);
    ASSERT_NE(soundDll.m_pSynth, nullptr);
    ASSERT_NE(soundDll.m_hSynthThread, nullptr);
    ASSERT_NE(g_hCmdFrameProcessed, nullptr);
    EXPECT_EQ(WaitForSingleObject(soundDll.m_hSynthThread, 0), WAIT_TIMEOUT);

    const SSynthCaps* caps = soundDll.GetSynthCaps(0);
    ASSERT_NE(caps, nullptr);
    EXPECT_GT(caps->m_lMaxBuffers, 0);
    if (std::strstr(caps->m_szDescription, "(SW)"))
        EXPECT_FALSE(static_cast<ZSynthDS*>(soundDll.m_pSynth)->m_bEnableHardware);

    const auto waitForSynthReady = [&soundDll]()
    {
        const DWORD started = GetTickCount();
        while (!soundDll.SynthModuleReady())
        {
            if (GetTickCount() - started >= 2000u)
                return false;
            Sleep(1);
        }
        return true;
    };

    // Run under CTest's 20-second timeout: production FreeSynth can still block on a failed worker.
    ASSERT_TRUE(waitForSynthReady()) << "Synth was not ready before the scene command within 2 seconds";
    soundDll.SendSynthCmd(0x81);
    ASSERT_TRUE(waitForSynthReady()) << "Synth thread did not acknowledge the scene command within 2 seconds";
    EXPECT_EQ(reinterpret_cast<const SSynthCmdBase*>(soundDll.m_pSynthCmdBuffer)->m_lType, 0x10000u);
    EXPECT_EQ(WaitForSingleObject(soundDll.m_hSynthThread, 0), WAIT_TIMEOUT);
    // The manual-reset acknowledgement stays signalled until the next submit, so this wait cannot race a producer.
    soundDll.InstallWavesWait();

    soundDll.End();

    EXPECT_FALSE(soundDll.m_bSoundInitialized);
    EXPECT_EQ(soundDll.m_pSynth, nullptr);
    EXPECT_EQ(soundDll.m_hSynthThread, nullptr);
}

TEST_F(AudioDirectSoundTest, SilentResidentPCMStartsThroughGameCommandsAndRealSynthThread)
{
    const HWND foreground = GetForegroundWindow();
    if (!foreground)
        GTEST_SKIP() << "No foreground window is available for the DirectSound cooperative level";
    ASSERT_EQ(SysInterface().WindowFirst, nullptr);
    ScopedAudioEvents events;
    PackedPlaybackBank bank;
    SetPackedSoundBytes(bank.m_Sounds[0], ZSoundObject::SOURCE_2D, 100, 1, 0, 1);
    bank.m_Waves[0].m_fDuration = 0.1f;
    CConfiguration configuration;
    configuration.SetGenericOption("ForceSoftBuffers", "1");
    configuration.SetGenericOption("UseEAX", "0");
    configuration.SetGenericOption("ListenerMode", "2");
    ScopedSoundConfiguration configurationBinding(SysInterface(), &configuration);
    ScopedSoundOption enableDevice(SysInterface(), "EnableDirectSound", "1");
    ScopedSoundOption bufferCount(SysInterface(), "NumSoundBuffers", "8");
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding soundBinding(SysInterface(), &soundDll);
    // Use the existing foreground HWND without stealing focus; desktop fallback is not an active app.
    ScopedActiveSoundPlayback playback(SysInterface(), soundDll, foreground);

    soundDll.Initialize();
    if (!soundDll.GetNumSynths() || !soundDll.GetDirectSound())
        GTEST_SKIP() << "No DirectSound playback synth is available after the real Wintel probe";
    ASSERT_TRUE(soundDll.m_bSoundInitialized);
    ASSERT_NE(soundDll.m_pSynth, nullptr);
    ASSERT_NE(soundDll.m_hSynthThread, nullptr);
    auto* synth = static_cast<ZSynthDS*>(soundDll.m_pSynth);
    ASSERT_GT(synth->m_lNumBuffers, 0);
    ASSERT_NE(synth->m_pBuffers, nullptr);
    ASSERT_EQ(synth->m_pWaveHeaders, nullptr);
    ASSERT_EQ(synth->m_pWaveData, nullptr);

    const uint32_t headerOffset = bank.m_Waves[0].m_lHeaderOffset & ~1u;
    const uint32_t headersSize = headerOffset + sizeof(SWaveHeader);
    synth->m_pWaveHeaders = static_cast<char*>(ZUniMemory::Allocate(headersSize));
    ASSERT_NE(synth->m_pWaveHeaders, nullptr);
    std::memset(synth->m_pWaveHeaders, 0, headersSize);
    synth->m_lWaveHeadersSize = static_cast<int32_t>(headersSize);
    auto* header = reinterpret_cast<SWaveHeader*>(synth->m_pWaveHeaders + headerOffset);
    header->m_iDataType = 1;
    header->m_lSampleRate = 44100;
    header->m_lBitsPerSample = 16;
    header->m_lNumChannels = 2;
    header->m_lDataOffset = 4;
    header->m_lDataSize = 17640;
    header->m_lPackedSize = 17640;
    header->m_lNumSamples = 4410;
    header->m_lBlockAlign = 4;
    header->m_lSamplesPerBlock = 1;
    const uint32_t dataSize = header->m_lDataOffset + header->m_lDataSize;
    synth->m_pWaveData = static_cast<char*>(ZUniMemory::Allocate(dataSize));
    ASSERT_NE(synth->m_pWaveData, nullptr);
    // Silence comes from the PCM itself; volume and Start must use the production command path.
    std::memset(synth->m_pWaveData, 0, dataSize);

    soundDll.m_ObjectManager.Initialize();
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    const ZREF reference = soundDll.AddSound2d(bank.Offset(&bank.m_NestedSet));
    ASSERT_NE(reference, 0u);
    auto* object = soundDll.SRefToPtr(reference);
    ASSERT_NE(object, nullptr);
    EXPECT_EQ(object->GetSoundIdx(), bank.Offset(&bank.m_Sounds[0]));
    EXPECT_EQ(object->m_eState, STATE_PENDING);
    EXPECT_TRUE(object->IsLooping());
    EXPECT_FLOAT_EQ(object->GetCalculatedVolumeAttenuation(), 100.0f);
    ASSERT_TRUE(soundDll.SynthModuleReady());

    const DWORD started = GetTickCount();
    ASSERT_TRUE(soundDll.RenderFrame());
    bool acknowledged = false;
    bool playing = false;
    HRESULT statusResult = DSERR_INVALIDCALL;
    DWORD status = 0;
    struct PlaybackPoll
    {
        uint32_t count = 0;
        int32_t isActive = 0;
        bool running = false;
        int bufferIndex = -1;
        bool hasDSBuffer = false;
        bool inUse = false;
        bool ready = false;
        bool bufferPlaying = false;
        bool paused = false;
        int bufferType = 0;
        bool segmentDataNeeded = false;
        int groupType = 0;
        BOOL threadQuerySucceeded = FALSE;
        DWORD threadExitCode = 0;
        DWORD threadQueryError = 0;
    } lastPoll;
    while (GetTickCount() - started < 2000u)
    {
        // The commit acknowledgement publishes buffer creation; only GetStatus races actual playback.
        if (soundDll.SynthModuleReady())
        {
            acknowledged = true;
            ++lastPoll.count;
            lastPoll.isActive = SysInterface().m_lIsActive;
            lastPoll.running = synth->m_bRunning;
            lastPoll.threadQuerySucceeded = GetExitCodeThread(soundDll.m_hSynthThread, &lastPoll.threadExitCode);
            lastPoll.threadQueryError = lastPoll.threadQuerySucceeded ? ERROR_SUCCESS : GetLastError();
            lastPoll.bufferIndex = -1;
            for (int i = 0; i < synth->m_lNumBuffers; ++i)
            {
                auto* buffer = static_cast<_ZSoundBufferDS*>(synth->m_pBuffers[i]);
                if (!buffer || buffer->m_rSndObj != reference)
                    continue;
                lastPoll.bufferIndex = i;
                lastPoll.hasDSBuffer = buffer->m_pDSBuffer != nullptr;
                lastPoll.inUse = buffer->m_bInUse;
                lastPoll.ready = buffer->m_bReady;
                lastPoll.bufferPlaying = buffer->m_bPlaying;
                lastPoll.paused = buffer->m_bPause;
                lastPoll.bufferType = buffer->m_eBufferType;
                lastPoll.segmentDataNeeded = buffer->m_bSegmentDataNeeded;
                lastPoll.groupType = buffer->m_lGroupType;
                if (!buffer->m_pDSBuffer)
                    continue;
                statusResult = buffer->m_pDSBuffer->GetStatus(&status);
                playing = SUCCEEDED(statusResult) && (status & DSBSTATUS_PLAYING) != 0;
                if (playing)
                    break;
            }
        }
        if (playing)
            break;
        Sleep(1);
    }
    EXPECT_TRUE(acknowledged) << "Synth thread did not acknowledge the start frame within 2 seconds";
    EXPECT_TRUE(playing) << "Silent PCM did not reach DSBSTATUS_PLAYING within 2 seconds; HRESULT="
                         << statusResult << ", status=" << status
                         << "; last acknowledged poll: count=" << lastPoll.count
                         << ", IsActive=" << lastPoll.isActive
                         << ", synth.m_bRunning=" << lastPoll.running
                         << ", bufferIndex=" << lastPoll.bufferIndex
                         << ", hasDSBuffer=" << lastPoll.hasDSBuffer
                         << ", m_bInUse=" << lastPoll.inUse
                         << ", m_bReady=" << lastPoll.ready
                         << ", m_bPlaying=" << lastPoll.bufferPlaying
                         << ", m_bPause=" << lastPoll.paused
                         << ", m_eBufferType=" << lastPoll.bufferType
                         << ", m_bSegmentDataNeeded=" << lastPoll.segmentDataNeeded
                         << ", m_lGroupType=" << lastPoll.groupType
                         << ", GetExitCodeThread=" << lastPoll.threadQuerySucceeded
                         << ", threadExitCode=" << lastPoll.threadExitCode
                         << ", threadQueryError=" << lastPoll.threadQueryError
                         << "; live IsActive=" << SysInterface().m_lIsActive
                         << ", live synth.m_bRunning=" << synth->m_bRunning;
    if (playing)
        EXPECT_NE(status & DSBSTATUS_LOOPING, 0u);

    // End owns the installed header/data allocations and stops the worker before source/bank cleanup.
    soundDll.End();
    EXPECT_FALSE(soundDll.m_bSoundInitialized);
    EXPECT_EQ(soundDll.m_pSynth, nullptr);
    EXPECT_EQ(soundDll.m_hSynthThread, nullptr);
    soundDll.RemovePlayBuffer(reference);
    ZSoundObject::DestroyAndRelease(object);
}

TEST_F(AudioDirectSoundTest, SilentPackedMusicLiveOptionsReachRealDirectSoundVolume)
{
    const HWND foreground = GetForegroundWindow();
    if (!foreground)
        GTEST_SKIP() << "No foreground window is available for the DirectSound cooperative level";
    ASSERT_EQ(SysInterface().WindowFirst, nullptr);
    ScopedAudioEvents events;
    PackedGroupPlaybackBank bank;
    CConfiguration configuration;
    configuration.SetGenericOption("ForceSoftBuffers", "1");
    configuration.SetGenericOption("UseEAX", "0");
    configuration.SetGenericOption("ListenerMode", "2");
    ScopedSoundConfiguration configurationBinding(SysInterface(), &configuration);
    ScopedSoundOption enableDevice(SysInterface(), "EnableDirectSound", "1");
    ScopedSoundOption bufferCount(SysInterface(), "NumSoundBuffers", "8");
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding soundBinding(SysInterface(), &soundDll);
    // Declared before playback so even a fatal assertion stops the worker before pool cleanup.
    ScopedPoolSoundCleanup cleanup(soundDll);
    ScopedActiveSoundPlayback playback(SysInterface(), soundDll, foreground);

    soundDll.Initialize();
    if (!soundDll.GetNumSynths() || !soundDll.GetDirectSound())
        GTEST_SKIP() << "No DirectSound playback synth is available after the real Wintel probe";
    ASSERT_TRUE(soundDll.m_bSoundInitialized);
    ASSERT_NE(soundDll.m_pSynth, nullptr);
    ASSERT_NE(soundDll.m_hSynthThread, nullptr);
    auto* synth = static_cast<ZSynthDS*>(soundDll.m_pSynth);
    ASSERT_GT(synth->m_lNumBuffers, 0);
    ASSERT_NE(synth->m_pBuffers, nullptr);
    ASSERT_EQ(synth->m_pWaveHeaders, nullptr);
    ASSERT_EQ(synth->m_pWaveData, nullptr);

    const uint32_t headerOffset = bank.m_Wave.m_lHeaderOffset & ~1u;
    const uint32_t headersSize = headerOffset + sizeof(SWaveHeader);
    synth->m_pWaveHeaders = static_cast<char*>(ZUniMemory::Allocate(headersSize));
    ASSERT_NE(synth->m_pWaveHeaders, nullptr);
    std::memset(synth->m_pWaveHeaders, 0, headersSize);
    synth->m_lWaveHeadersSize = static_cast<int32_t>(headersSize);
    auto* header = reinterpret_cast<SWaveHeader*>(synth->m_pWaveHeaders + headerOffset);
    header->m_iDataType = 1;
    header->m_lSampleRate = 44100;
    header->m_lBitsPerSample = 16;
    header->m_lNumChannels = 2;
    header->m_lDataOffset = 4;
    header->m_lDataSize = 17640;
    header->m_lPackedSize = 17640;
    header->m_lNumSamples = 4410;
    header->m_lBlockAlign = 4;
    header->m_lSamplesPerBlock = 1;
    const uint32_t dataSize = header->m_lDataOffset + header->m_lDataSize;
    synth->m_pWaveData = static_cast<char*>(ZUniMemory::Allocate(dataSize));
    ASSERT_NE(synth->m_pWaveData, nullptr);
    // Never silence the DS buffer manually: only zero-valued PCM makes this test inaudible.
    std::memset(synth->m_pWaveData, 0, dataSize);

    soundDll.m_ObjectManager.Initialize();
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    IAudioUserOptions options;
    options.SetGroupVolume("Music_User", 1.0f);
    cleanup.m_Reference = soundDll.AddSound2d(bank.Offset(&bank.m_Sound));
    const ZREF reference = cleanup.m_Reference;
    ASSERT_NE(reference, 0u);
    auto* object = soundDll.SRefToPtr(reference);
    ASSERT_NE(object, nullptr);
    EXPECT_EQ(object->m_pGroup, &bank.m_Groups[PackedGroupPlaybackBank::Music]);
    EXPECT_NE(object->m_pGroup, soundDll.GetDefaultGroup());
    EXPECT_TRUE(object->IsLooping());
    EXPECT_FLOAT_EQ(object->GetCalculatedVolumeAttenuation(), 63.0f);

    const auto waitForSynthReady = [&soundDll]()
    {
        const DWORD started = GetTickCount();
        while (!soundDll.SynthModuleReady())
        {
            if (GetTickCount() - started >= 2000u)
                return false;
            Sleep(1);
        }
        return true;
    };
    ASSERT_TRUE(waitForSynthReady()) << "Synth was not ready before the start frame within 2 seconds";
    ASSERT_TRUE(soundDll.RenderFrame());
    ASSERT_TRUE(waitForSynthReady()) << "Synth did not acknowledge the music start within 2 seconds";
    _ZSoundBufferDS* liveBuffer = nullptr;
    for (int i = 0; i < synth->m_lNumBuffers; ++i)
    {
        auto* buffer = static_cast<_ZSoundBufferDS*>(synth->m_pBuffers[i]);
        if (buffer && buffer->m_rSndObj == reference)
        {
            liveBuffer = buffer;
            break;
        }
    }
    ASSERT_NE(liveBuffer, nullptr);
    ASSERT_NE(liveBuffer->m_pDSBuffer, nullptr);
    auto* dsBuffer = liveBuffer->m_pDSBuffer;
    const DWORD started = GetTickCount();
    DWORD status = 0;
    HRESULT statusResult = DSERR_INVALIDCALL;
    do
    {
        statusResult = dsBuffer->GetStatus(&status);
        if (SUCCEEDED(statusResult) && (status & DSBSTATUS_PLAYING))
            break;
        Sleep(1);
    } while (GetTickCount() - started < 2000u);
    ASSERT_TRUE(SUCCEEDED(statusResult)) << "GetStatus HRESULT=" << statusResult;
    ASSERT_NE(status & DSBSTATUS_PLAYING, 0u) << "Silent music did not start within 2 seconds";
    EXPECT_NE(status & DSBSTATUS_LOOPING, 0u);
    LONG volume = 0;
    ASSERT_TRUE(SUCCEEDED(dsBuffer->GetVolume(&volume)));
    EXPECT_EQ(volume, -401);

    // All later frames must update this same playing buffer, not restart/reallocate it.
    for (const int percent : {50, 0, 100})
    {
        SCOPED_TRACE(percent);
        options.SetGroupVolume("Music_User", percent * 0.01f);
        EXPECT_FLOAT_EQ(object->GetCalculatedVolumeAttenuation(), 63.0f * (percent * 0.01f));
        ASSERT_TRUE(soundDll.RenderFrame());
        ASSERT_TRUE(waitForSynthReady()) << "Synth did not acknowledge the live volume frame within 2 seconds";
        EXPECT_EQ(liveBuffer->m_rSndObj, reference);
        EXPECT_EQ(liveBuffer->m_pDSBuffer, dsBuffer);
        ASSERT_TRUE(SUCCEEDED(dsBuffer->GetVolume(&volume)));
        if (percent == 50)
            EXPECT_NEAR(volume, -1003, 1);
        else
            EXPECT_EQ(volume, percent == 0 ? -10000 : -401);
        ASSERT_TRUE(SUCCEEDED(dsBuffer->GetStatus(&status)));
        EXPECT_NE(status & DSBSTATUS_PLAYING, 0u);
        EXPECT_NE(status & DSBSTATUS_LOOPING, 0u);
    }
    options.SetGroupVolume("SFX_User", 0.0f);
    ASSERT_TRUE(soundDll.RenderFrame());
    ASSERT_TRUE(waitForSynthReady()) << "Synth did not acknowledge the SFX-only frame within 2 seconds";
    ASSERT_TRUE(SUCCEEDED(dsBuffer->GetVolume(&volume)));
    EXPECT_EQ(volume, -401);
    EXPECT_EQ(liveBuffer->m_pDSBuffer, dsBuffer);
    EXPECT_FLOAT_EQ(object->GetCalculatedVolumeAttenuation(), 63.0f);
    EXPECT_EQ(WaitForSingleObject(soundDll.m_hSynthThread, 0), WAIT_TIMEOUT);

    // End releases the silent resident PCM and joins the native worker before cleanup runs.
    soundDll.End();
    EXPECT_EQ(soundDll.m_pSynth, nullptr);
    EXPECT_EQ(soundDll.m_hSynthThread, nullptr);
}

TEST_F(AudioSoundObjectTest, PackedMusicControllerStartAndLiveOptionsDriveSourceCommandVolume)
{
    PackedGroupPlaybackBank bank;
    ObservedBankSubmitDll soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    IAudioUserOptions options;
    ASSERT_EQ(options.GetGroupVolumeParameters().FindGroup("Music_User"),
        &bank.m_Groups[PackedGroupPlaybackBank::MusicUser]);
    ASSERT_EQ(options.GetGroupVolumeParameters().FindGroup("SFX_User"),
        &bank.m_Groups[PackedGroupPlaybackBank::SFXUser]);
    const ZREF reference = soundDll.AddSound2d(bank.Offset(&bank.m_Sound));
    ASSERT_NE(reference, 0u);
    ScopedPoolSoundCleanup cleanup(soundDll, reference);
    auto* object = soundDll.SRefToPtr(reference);
    ASSERT_NE(object, nullptr);
    EXPECT_EQ(object->m_pGroup, &bank.m_Groups[PackedGroupPlaybackBank::Music]);
    EXPECT_NE(object->m_pGroup, soundDll.GetDefaultGroup());
    EXPECT_EQ(object->m_eState, STATE_PENDING);
    EXPECT_EQ(bank.m_Groups[PackedGroupPlaybackBank::Music].m_lChannelsPlaying, 1);
    EXPECT_EQ(bank.m_Groups[PackedGroupPlaybackBank::SFX].m_lChannelsPlaying, 0);

    const auto expectSourceVolume = [&](float volume, bool starts)
    {
        EXPECT_FLOAT_EQ(object->GetCalculatedVolumeAttenuation(), volume);
        ASSERT_TRUE(soundDll.RenderFrame());
        int sources = 0;
        const char* cursor = soundDll.m_Submitted;
        const char* end = cursor + soundDll.m_SubmittedSize;
        while (cursor + sizeof(SSynthCmdBase) <= end)
        {
            const auto* command = reinterpret_cast<const SSynthCmdBase*>(cursor);
            ASSERT_GE(command->m_lSize, sizeof(SSynthCmdBase));
            ASSERT_LE(command->m_lSize, static_cast<size_t>(end - cursor));
            if (command->m_lType == 0x10000)
                break;
            if (command->m_lType == 1)
            {
                ASSERT_GE(command->m_lSize, sizeof(SStartSound2D));
                const auto* source = reinterpret_cast<const SStartSound2D*>(command);
                ++sources;
                EXPECT_EQ(source->m_lSndRef, reference);
                EXPECT_EQ(source->m_lFlags & 1, starts ? 1 : 0);
                EXPECT_FLOAT_EQ(source->m_fVolume, volume);
            }
            cursor += command->m_lSize;
        }
        EXPECT_EQ(sources, 1);
        EXPECT_EQ(object->m_eState, STATE_PLAYING);
    };

    options.SetGroupVolume("Music_User", 100 * 0.01f);
    expectSourceVolume(63.0f, true);
    options.SetGroupVolume("Music_User", 50 * 0.01f);
    expectSourceVolume(31.5f, false);
    options.SetGroupVolume("SFX_User", 0.0f);
    EXPECT_FLOAT_EQ(bank.m_Groups[PackedGroupPlaybackBank::SFX]
        .m_CalculatedValues.m_fVolumeAttenuation, 0.0f);
    expectSourceVolume(31.5f, false);
    options.SetGroupVolume("Music_User", 0.0f);
    expectSourceVolume(0.0f, false);
    options.SetGroupVolume("Music_User", 1.0f);
    expectSourceVolume(63.0f, false);

    soundDll.RemovePlayBuffer(reference);
    ZSoundObject::DestroyAndRelease(object);
    EXPECT_EQ(bank.m_Groups[PackedGroupPlaybackBank::Music].m_Actives.m_lEntryCount, 0);
    EXPECT_EQ(bank.m_Groups[PackedGroupPlaybackBank::Music].m_lChannelsPlaying, 0);
}

TEST_F(AudioSoundObjectTest, PackedGroupControllerBindsRealUpdaterWithoutDuplicatesAndCleansRegistry)
{
    PackedGroupPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    auto& registry = SoundObject::ZUpdaterRegistry::Instance();
    registry.Compact();
    const uint32_t registeredBefore = registry.m_Calls.Count();
    const int enabledBefore = SoundObject::ZUpdater::EnabledCount();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    ScopedPoolSoundCleanup cleanup(soundDll, object->m_lKey);
    object->SetOrigSoundIdx(bank.Offset(&bank.m_Sound));
    ASSERT_NE(object->m_pControllers, nullptr);
    ASSERT_EQ(object->m_pControllers->m_Controllers.size(), 1u);
    auto* owner = object->m_pControllers->m_Controllers[0];
    EXPECT_EQ(owner->m_pPackedAudioObject, &bank.m_Sound);
    ASSERT_EQ(owner->m_Controllers.size(), 1u);
    auto* updater = owner->m_Controllers[0];
    EXPECT_EQ(updater->m_Type, SoundObject::ZGroupControlledUpdater::Type);
    EXPECT_NE(dynamic_cast<SoundObject::ZGroupControlledUpdater*>(updater), nullptr);
    EXPECT_EQ(updater->m_Values.m_pPacked, &bank.m_Sound);
    EXPECT_EQ(updater->m_Values.m_pPackedController,
        reinterpret_cast<ZPackedAudioController*>(&bank.m_GroupController));
    EXPECT_EQ(updater->m_Values.m_pSoundObject, object);
    EXPECT_TRUE(registry.Contains(updater));
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), enabledBefore + 1);
    EXPECT_EQ(registry.m_Calls.Count(), registeredBefore + 1);

    // Re-select through the public path: the original packed owner must not be added twice.
    object->SetSoundIdx(0);
    object->SetSoundIdx(bank.Offset(&bank.m_Sound));
    ASSERT_EQ(object->m_pControllers->m_Controllers.size(), 1u);
    EXPECT_EQ(owner->m_Controllers.size(), 1u);
    EXPECT_EQ(owner->m_Controllers[0], updater);
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), enabledBefore + 1);
    registry.Compact();
    EXPECT_EQ(registry.m_Calls.Count(), registeredBefore + 1);

    // Reset must destroy the supported updater; type 17 must not become a base/dummy updater.
    bank.m_Sound.m_lControllerCount = 1;
    object->SetOrigSoundIdx(0);
    object->SetOrigSoundIdx(bank.Offset(&bank.m_Sound));
    EXPECT_TRUE(object->m_pControllers->m_Controllers.empty());
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), enabledBefore);
    registry.Compact();
    EXPECT_EQ(registry.m_Calls.Count(), registeredBefore);

    bank.m_Sound.m_lControllerCount = 2;
    object->SetOrigSoundIdx(0);
    object->SetOrigSoundIdx(bank.Offset(&bank.m_Sound));
    ASSERT_EQ(object->m_pControllers->m_Controllers.size(), 1u);
    ASSERT_EQ(object->m_pControllers->m_Controllers[0]->m_Controllers.size(), 1u);
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), enabledBefore + 1);
    ZSoundObject::DestroyAndRelease(object);
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), enabledBefore);
    registry.Compact();
    EXPECT_EQ(registry.m_Calls.Count(), registeredBefore);
}

TEST_F(AudioSoundObjectTest, PackedGroupPreInitTransfersPlayingMembershipAndDoesNotRegisterTwice)
{
    PackedGroupPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    ScopedPoolSoundCleanup cleanup(soundDll, object->m_lKey);
    object->SetOrigSoundIdx(bank.Offset(&bank.m_Sound));
    auto& oldGroup = bank.m_Groups[PackedGroupPlaybackBank::SFX];
    auto& target = bank.m_Groups[PackedGroupPlaybackBank::Music];
    object->m_pGroup = &oldGroup;
    object->m_lSoundFlags |= 0x4000u;
    object->m_eState = STATE_PLAYING;
    ASSERT_TRUE(soundDll.RegisterGroupSound(oldGroup, *object));

    object->m_pControllers->CallEvent(&SoundObject::ZUpdater::PreInit);
    EXPECT_EQ(object->m_pGroup, &target);
    EXPECT_EQ(oldGroup.m_Actives.m_lEntryCount, 0);
    EXPECT_EQ(oldGroup.m_lChannelsPlaying, 0);
    EXPECT_EQ(target.m_Actives.m_lEntryCount, 1);
    EXPECT_EQ(target.m_lChannelsPlaying, 1);
    EXPECT_EQ(bank.m_Actives[PackedGroupPlaybackBank::Music][0], object->m_lKey);
    object->m_pControllers->CallEvent(&SoundObject::ZUpdater::PreInit);
    EXPECT_EQ(target.m_Actives.m_lEntryCount, 1);
    EXPECT_EQ(target.m_lChannelsPlaying, 1);

    ZSoundObject::DestroyAndRelease(object);
    EXPECT_EQ(target.m_Actives.m_lEntryCount, 0);
    EXPECT_EQ(target.m_lChannelsPlaying, 0);
}

TEST_F(AudioSoundObjectTest, PackedGroupPreInitUsesPlayingFlagForReleaseAndStateForRegistration)
{
    PackedGroupPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    ScopedPoolSoundCleanup cleanup(soundDll, object->m_lKey);
    object->SetOrigSoundIdx(bank.Offset(&bank.m_Sound));
    auto& oldGroup = bank.m_Groups[PackedGroupPlaybackBank::SFX];
    auto& target = bank.m_Groups[PackedGroupPlaybackBank::Music];
    object->m_pGroup = &oldGroup;
    object->m_lSoundFlags |= 0x4000u;
    object->m_eState = STATE_PENDING;
    ASSERT_TRUE(object->IsPlaying());
    ASSERT_TRUE(soundDll.RegisterGroupSound(oldGroup, *object));

    object->m_pControllers->CallEvent(&SoundObject::ZUpdater::PreInit);
    EXPECT_EQ(object->m_pGroup, &target);
    EXPECT_EQ(oldGroup.m_Actives.m_lEntryCount, 0);
    EXPECT_EQ(oldGroup.m_lChannelsPlaying, 0);
    EXPECT_EQ(target.m_Actives.m_lEntryCount, 0);
    EXPECT_EQ(target.m_lChannelsPlaying, 0);

    // These gates are independent: state PLAYING registers even without the IsPlaying flag,
    // while the old membership is left untouched when that flag is clear.
    object->m_pGroup = &oldGroup;
    object->m_lSoundFlags &= ~0x4000u;
    object->m_eState = STATE_PLAYING;
    ASSERT_TRUE(soundDll.RegisterGroupSound(oldGroup, *object));
    object->m_pControllers->CallEvent(&SoundObject::ZUpdater::PreInit);
    EXPECT_EQ(object->m_pGroup, &target);
    EXPECT_EQ(oldGroup.m_Actives.m_lEntryCount, 1);
    EXPECT_EQ(oldGroup.m_lChannelsPlaying, 1);
    EXPECT_EQ(target.m_Actives.m_lEntryCount, 1);
    EXPECT_EQ(target.m_lChannelsPlaying, 1);
    EXPECT_EQ(bank.m_Actives[PackedGroupPlaybackBank::Music][0], object->m_lKey);
    EXPECT_TRUE(soundDll.ReleaseGroupChannel(oldGroup, object->m_lKey));
    ZSoundObject::DestroyAndRelease(object);
    EXPECT_EQ(target.m_Actives.m_lEntryCount, 0);
    EXPECT_EQ(target.m_lChannelsPlaying, 0);
}

TEST_F(AudioSoundObjectTest, PackedGroupPreInitHonorsPlayingTargetChannelCapacity)
{
    PackedGroupPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    auto* active = soundDll.AllocateObject();
    auto* incoming = soundDll.AllocateObject();
    ASSERT_NE(active, nullptr);
    ScopedPoolSoundCleanup activeCleanup(soundDll, active->m_lKey);
    ASSERT_NE(incoming, nullptr);
    ScopedPoolSoundCleanup incomingCleanup(soundDll, incoming->m_lKey);
    incoming->SetOrigSoundIdx(bank.Offset(&bank.m_Sound));
    auto& oldGroup = bank.m_Groups[PackedGroupPlaybackBank::SFX];
    auto& target = bank.m_Groups[PackedGroupPlaybackBank::Music];
    target.m_Values.m_lMaxChannels = 1;
    active->m_pGroup = &target;
    active->m_lSoundFlags |= 0x4000u;
    active->m_eState = STATE_PLAYING;
    active->m_fPrio = 20.0f;
    incoming->m_pGroup = &oldGroup;
    incoming->m_lSoundFlags |= 0x4000u;
    incoming->m_eState = STATE_PLAYING;
    incoming->m_fPrio = 10.0f;
    // Keep the rejected object alive so Stop and channel membership can be inspected.
    incoming->SetAutoDelete(false);
    ASSERT_TRUE(soundDll.RegisterGroupSound(target, *active));
    ASSERT_TRUE(soundDll.RegisterGroupSound(oldGroup, *incoming));

    incoming->m_pControllers->CallEvent(&SoundObject::ZUpdater::PreInit);
    EXPECT_FALSE(incoming->IsPlaying());
    EXPECT_EQ(oldGroup.m_Actives.m_lEntryCount, 0);
    EXPECT_EQ(oldGroup.m_lChannelsPlaying, 0);
    EXPECT_EQ(target.m_Actives.m_lEntryCount, 1);
    EXPECT_EQ(target.m_lChannelsPlaying, 1);
    EXPECT_EQ(bank.m_Actives[PackedGroupPlaybackBank::Music][0], active->m_lKey);
    EXPECT_TRUE(active->IsPlaying());
    ZSoundObject::DestroyAndRelease(incoming);
    ZSoundObject::DestroyAndRelease(active);
    EXPECT_EQ(target.m_Actives.m_lEntryCount, 0);
    EXPECT_EQ(target.m_lChannelsPlaying, 0);
}

class AudioSoundPoolTest : public Tests::EngineFixture
{
};

TEST_F(AudioSoundPoolTest, ResetClearsSceneTablesAndListenerStateWithoutReleasingPoolObjects)
{
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    const ZREF reference = object->m_lKey;
    ScopedPoolSoundCleanup cleanup(soundDll, reference);
    // Cross the inline REFTAB32 block boundary as in the 48-entry restart dump.
    for (ZREF ref = 1; ref <= 48; ++ref)
    {
        soundDll.m_RefTabB.Add(ref);
        soundDll.m_RefTabA.Add(ref);
    }
    soundDll.m_eListenerMode = static_cast<EListenerMode>(3);
    soundDll.EnableMultiListeners(true);
    for (int i = 0; i < 4; ++i)
        ASSERT_TRUE(soundDll.ListenerEnable(i, 100 + i, 200 + i));
    soundDll.m_bPaused = true;

    int destroyed = 0;
    CountedSoundUpdater updater(&destroyed);
    auto& registry = SoundObject::ZUpdaterRegistry::Instance();
    ASSERT_TRUE(registry.Contains(&updater));

    soundDll.Reset();

    EXPECT_EQ(soundDll.m_RefTabB.Count(), 0);
    EXPECT_EQ(soundDll.m_RefTabA.Count(), 0);
    EXPECT_EQ(registry.m_Calls.Count(), 0u);
    EXPECT_EQ(destroyed, 0);
    EXPECT_EQ(soundDll.m_eListenerMode, LISTENER_MODE_DEFAULT);
    EXPECT_FALSE(soundDll.m_bMultiListeners);
    EXPECT_FALSE(soundDll.IsPaused());
    EXPECT_EQ(soundDll.m_pPlayerListener, nullptr);
    for (int i = 0; i < 4; ++i)
    {
        EXPECT_FALSE(soundDll.m_Listeners[i].m_bActive);
        EXPECT_EQ(soundDll.m_Listeners[i].m_rDirObj, 100u + i);
        EXPECT_EQ(soundDll.m_Listeners[i].m_rPosObj, 200u + i);
    }
    EXPECT_EQ(soundDll.SRefToPtr(reference), object);
    EXPECT_EQ(soundDll.m_ObjectManager.GetNumAllocated(), 1);
    soundDll.Reset();
    EXPECT_EQ(soundDll.SRefToPtr(reference), object);
}

TEST_F(AudioSoundPoolTest, PopSceneClearsOldReferencesBeforeRestartAndNewSoundEmitsStart)
{
    for (const bool initialized : {false, true})
    {
        SCOPED_TRACE(initialized);
        ScopedAudioEvents events;
        PackedPlaybackBank bank;
        ObservedBankSubmitDll soundDll;
        ScopedSoundDllBinding binding(SysInterface(), &soundDll);
        soundDll.m_bSoundInitialized = initialized;
        ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
        ZREF previousReference = 0;
        int destroyed = 0;
        for (int scene = 0; scene < 3; ++scene)
        {
            SCOPED_TRACE(scene);
            soundDll.PushScene("audio-restart-test");
            const ZREF reference = soundDll.AddSound2d(bank.Offset(&bank.m_Sounds[0]));
            ASSERT_NE(reference, 0u);
            ScopedPoolSoundCleanup cleanup(soundDll, reference);
            auto* object = soundDll.SRefToPtr(reference);
            ASSERT_NE(object, nullptr);
            if (previousReference)
                EXPECT_EQ(reference, previousReference);
            previousReference = reference;
            EXPECT_TRUE(object->IsPlaying());
            EXPECT_EQ(object->m_eState, STATE_PENDING);
            EXPECT_EQ(soundDll.m_RefTabB.Count(), 1);
            AddCountedSoundController(object, &destroyed);

            // A restarted sound must still take the real source-command path.
            if (initialized)
            {
                ASSERT_TRUE(soundDll.RenderFrame());
                int starts = 0;
                const char* cursor = soundDll.m_Submitted;
                const char* end = cursor + soundDll.m_SubmittedSize;
                while (cursor + sizeof(SSynthCmdBase) <= end)
                {
                    const auto* command = reinterpret_cast<const SSynthCmdBase*>(cursor);
                    ASSERT_GE(command->m_lSize, sizeof(SSynthCmdBase));
                    ASSERT_LE(command->m_lSize, static_cast<size_t>(end - cursor));
                    if (command->m_lType == 0x10000)
                        break;
                    if (command->m_lType == 1)
                    {
                        ASSERT_GE(command->m_lSize, sizeof(SStartSound2D));
                        const auto* start = reinterpret_cast<const SStartSound2D*>(cursor);
                        ++starts;
                        EXPECT_EQ(start->m_lSndRef, reference);
                        EXPECT_EQ(start->m_lFlags & 1u, 1u);
                        EXPECT_EQ(start->m_lHeaderOffset, bank.m_Waves[0].m_lHeaderOffset & ~1u);
                        EXPECT_FLOAT_EQ(start->m_fVolume, 100.0f);
                    }
                    cursor += command->m_lSize;
                }
                EXPECT_EQ(starts, 1);
            }

            const ZREF queued = soundDll.AddSound2d(bank.Offset(&bank.m_Sounds[1]));
            ASSERT_NE(queued, 0u);
            ScopedPoolSoundCleanup queuedCleanup(soundDll, queued);
            soundDll.RemovePlayBuffer(queued);
            ASSERT_TRUE(soundDll.m_RefTabB.Exists(reference));
            ASSERT_TRUE(soundDll.m_RefTabB.Exists(queued));
            ASSERT_TRUE(soundDll.m_RefTabA.Exists(queued));
            soundDll.m_bPaused = true;
            const int sends = soundDll.m_SendCalls;

            soundDll.PopScene();

            EXPECT_EQ(destroyed, scene + 1);
            EXPECT_EQ(soundDll.m_ObjectManager.GetNumAllocated(), 0);
            EXPECT_EQ(soundDll.SRefToPtr(reference), nullptr);
            EXPECT_EQ(soundDll.SRefToPtr(queued), nullptr);
            ASSERT_EQ(soundDll.m_RefTabB.Count(), 0);
            ASSERT_EQ(soundDll.m_RefTabA.Count(), 0);
            EXPECT_EQ(SoundObject::ZUpdaterRegistry::Instance().m_Calls.Count(), 0u);
            EXPECT_FALSE(soundDll.IsPaused());
            EXPECT_EQ(soundDll.m_pCameraListener, nullptr);
            EXPECT_EQ(soundDll.m_SendCalls, sends + (initialized ? 1 : 0));
            if (initialized)
                EXPECT_EQ(soundDll.m_LastSynthCmd, 0x81);
        }
    }
}

TEST_F(AudioSoundPoolTest, RemovePlayBufferQueuesOnceAndCleanupDrainsBeforeActiveSources)
{
    PackedPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    auto* object = AddRetainedPlayingSound(soundDll, bank);
    ASSERT_NE(object, nullptr);
    const ZREF reference = object->m_lKey;
    object->SetStartOffset(1.5f);
    object->SetActive(true);

    soundDll.RemovePlayBuffer(reference);
    EXPECT_FALSE(object->IsPlaying());
    EXPECT_EQ(object->m_lSoundFlags & 0x40u, 0u);
    EXPECT_EQ(object->m_lSoundFlags & 0x18000u, 0x18000u);
    EXPECT_FLOAT_EQ(object->GetStartOffset(), 0.0f);
    EXPECT_TRUE(soundDll.m_RefTabB.Exists(reference));
    EXPECT_TRUE(soundDll.m_RefTabA.Exists(reference));
    soundDll.RemovePlayBuffer(reference);
    EXPECT_EQ(soundDll.m_RefTabA.Count(), 1);

    REFTAB32 deleted;
    soundDll.GetDeletedSounds(soundDll.m_RefTabB, deleted);
    EXPECT_EQ(soundDll.m_RefTabA.Count(), 0);
    EXPECT_EQ(soundDll.m_RefTabB.Count(), 0);
    EXPECT_EQ(deleted.Count(), 1);
    EXPECT_TRUE(deleted.Exists(reference));
    EXPECT_EQ(object->m_lSoundFlags & 0x1C000u, 0u);
    EXPECT_EQ(soundDll.SRefToPtr(reference), object);
    deleted.Clear();
    soundDll.GetDeletedSounds(soundDll.m_RefTabB, deleted);
    EXPECT_EQ(deleted.Count(), 0);
    ZSoundObject::DestroyAndRelease(object);
}

TEST_F(AudioSoundPoolTest, QueuedDeleteMeReleasesPoolObjectAfterControllerCleanup)
{
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    const ZREF reference = object->m_lKey;
    AddCountedSoundController(object, &cleanupCount);
    object->m_eState = STATE_DELETEME;
    EXPECT_FALSE(object->IsPlaying());
    soundDll.RemovePlayBuffer(reference);
    soundDll.RemovePlayBuffer(reference);
    EXPECT_EQ(soundDll.m_RefTabA.Count(), 1);
    EXPECT_EQ(soundDll.m_ReleaseCalls, 0);

    REFTAB32 deleted;
    soundDll.GetDeletedSounds(soundDll.m_RefTabB, deleted);
    EXPECT_EQ(cleanupCount, 1);
    EXPECT_EQ(soundDll.m_CleanupCountAtRelease, 1);
    EXPECT_EQ(soundDll.m_ReleaseCalls, 1);
    EXPECT_EQ(soundDll.m_LastReleasedRef, reference);
    EXPECT_EQ(soundDll.SRefToPtr(reference), nullptr);
    EXPECT_EQ(soundDll.m_ObjectManager.GetNumAllocated(), 0);
    EXPECT_EQ(soundDll.m_RefTabA.Count(), 0);
    EXPECT_TRUE(deleted.Exists(reference));
}

TEST_F(AudioSoundPoolTest, DeletedSoundsDropsStaleAndInactiveReferencesWithoutDestroyingRetainedObject)
{
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    const ZREF reference = object->m_lKey;
    const ZREF stale = 0xDEADu;
    ASSERT_EQ(soundDll.SRefToPtr(stale), nullptr);
    object->m_lSoundFlags |= 0x8000u;
    soundDll.m_RefTabB.Add(reference);
    soundDll.m_RefTabB.Add(stale);

    REFTAB32 deleted;
    soundDll.GetDeletedSounds(soundDll.m_RefTabB, deleted);
    EXPECT_EQ(soundDll.m_RefTabB.Count(), 0);
    EXPECT_EQ(deleted.Count(), 1);
    EXPECT_TRUE(deleted.Exists(stale));
    EXPECT_FALSE(deleted.Exists(reference));
    EXPECT_EQ(object->m_lSoundFlags & 0x8000u, 0u);
    EXPECT_EQ(soundDll.SRefToPtr(reference), object);
    ZSoundObject::DestroyAndRelease(object);
}

TEST_F(AudioSoundPoolTest, LifetimeWaitsForDelayRescalesPitchAndExpiresOnlyAtZeroWithoutParent)
{
    PackedPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    SysInterface().m_fRealTime = TIMETYPE(10);
    auto* object = AddRetainedPlayingSound(soundDll, bank);
    ASSERT_NE(object, nullptr);
    const ZREF reference = object->m_lKey;
    ASSERT_EQ(object->m_rParent, 0u);
    object->SetDelay(2.0f);
    object->SetTimeLeft(0.25f);
    object->SetDeltaPitch(1200);
    object->SetStartOffset(1.0f);
    SysInterface().m_fRealTime = TIMETYPE(11);
    SysInterface().m_fRealTimeDelta = 1.0f;
    REFTAB32 deleted;

    soundDll.GetDeletedSounds(soundDll.m_RefTabB, deleted);
    EXPECT_FLOAT_EQ(object->GetTimeLeft(), 0.25f);
    EXPECT_EQ(object->GetDeltaPitch(), 1200);
    EXPECT_EQ(deleted.Count(), 0);
    EXPECT_TRUE(soundDll.m_RefTabB.Exists(reference));

    SysInterface().m_fRealTime = TIMETYPE(12);
    SysInterface().m_fRealTimeDelta = 0.125f;
    soundDll.GetDeletedSounds(soundDll.m_RefTabB, deleted);
    EXPECT_FLOAT_EQ(object->GetTimeLeft(), 0.0625f);
    EXPECT_EQ(object->GetDeltaPitch(), 0);
    EXPECT_EQ(deleted.Count(), 0);

    // PC 0x4C6A50 compares elapsed >= elapsed + timeLeft, not elapsed >= timeLeft.
    SysInterface().m_fRealTime = TIMETYPE(100);
    SysInterface().m_fRealTimeDelta = 0.0f;
    soundDll.GetDeletedSounds(soundDll.m_RefTabB, deleted);
    EXPECT_FLOAT_EQ(object->GetTimeLeft(), 0.0625f);
    EXPECT_TRUE(object->IsPlaying());
    EXPECT_EQ(deleted.Count(), 0);
    EXPECT_TRUE(soundDll.m_RefTabB.Exists(reference));

    SysInterface().m_fRealTimeDelta = 0.0625f;
    soundDll.GetDeletedSounds(soundDll.m_RefTabB, deleted);
    EXPECT_FLOAT_EQ(object->GetTimeLeft(), 0.0f);
    EXPECT_EQ(object->m_eState, STATE_IDLE);
    EXPECT_EQ(object->m_lSoundFlags & 0xC000u, 0u);
    EXPECT_FLOAT_EQ(object->GetStartOffset(), 0.0f);
    EXPECT_EQ(soundDll.m_RefTabB.Count(), 0);
    EXPECT_TRUE(deleted.Exists(reference));
    EXPECT_EQ(soundDll.SRefToPtr(reference), object);
    ZSoundObject::DestroyAndRelease(object);
}

TEST_F(AudioSoundPoolTest, ExpiredAutoDeleteSoundRunsCleanupAndReleasesItsReference)
{
    PackedPlaybackBank bank;
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    SysInterface().m_fRealTime = TIMETYPE(1);
    auto* object = AddRetainedPlayingSound(soundDll, bank);
    ASSERT_NE(object, nullptr);
    const ZREF reference = object->m_lKey;
    object->SetAutoDelete(true);
    object->SetTimeLeft(0.25f);
    AddCountedSoundController(object, &cleanupCount);
    SysInterface().m_fRealTime = TIMETYPE(2);
    SysInterface().m_fRealTimeDelta = 1.0f;

    REFTAB32 deleted;
    soundDll.GetDeletedSounds(soundDll.m_RefTabB, deleted);
    EXPECT_EQ(cleanupCount, 1);
    EXPECT_EQ(soundDll.m_CleanupCountAtRelease, 1);
    EXPECT_EQ(soundDll.m_ReleaseCalls, 1);
    EXPECT_EQ(soundDll.m_LastReleasedRef, reference);
    EXPECT_EQ(soundDll.SRefToPtr(reference), nullptr);
    EXPECT_EQ(soundDll.m_ObjectManager.GetNumAllocated(), 0);
    EXPECT_EQ(soundDll.m_RefTabB.Count(), 0);
    EXPECT_TRUE(deleted.Exists(reference));
}

TEST_F(AudioSoundPoolTest, LifetimeSkipsPausedSequenceAndInfiniteLoopButExpiresFiniteLoop)
{
    PackedPlaybackBank bank;
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    soundDll.m_ObjectManager.Initialize();
    SysInterface().m_fRealTime = TIMETYPE(1);
    const uint32_t flags[] = {0x40u, 0x800u, 8u, 8u | 0x400000u};
    ZSoundObject* objects[4]{};
    ZREF references[4]{};
    for (int i = 0; i < 4; ++i)
    {
        objects[i] = AddRetainedPlayingSound(soundDll, bank);
        ASSERT_NE(objects[i], nullptr);
        references[i] = objects[i]->m_lKey;
        objects[i]->SetTimeLeft(0.25f);
        objects[i]->m_lSoundFlags |= flags[i];
    }
    SysInterface().m_fRealTime = TIMETYPE(20);
    SysInterface().m_fRealTimeDelta = 1.0f;

    REFTAB32 deleted;
    soundDll.GetDeletedSounds(soundDll.m_RefTabB, deleted);
    EXPECT_EQ(soundDll.m_RefTabB.Count(), 3);
    EXPECT_EQ(deleted.Count(), 1);
    EXPECT_TRUE(deleted.Exists(references[3]));
    for (int i = 0; i < 3; ++i)
    {
        EXPECT_FLOAT_EQ(objects[i]->GetTimeLeft(), 0.25f);
        EXPECT_TRUE(objects[i]->IsPlaying());
        EXPECT_TRUE(soundDll.m_RefTabB.Exists(references[i]));
    }
    EXPECT_FLOAT_EQ(objects[3]->GetTimeLeft(), 0.0f);
    EXPECT_EQ(objects[3]->m_eState, STATE_IDLE);
    for (int i = 0; i < 4; ++i)
        ZSoundObject::DestroyAndRelease(objects[i]);
}

TEST_F(AudioSoundPoolTest, ControllerAddGroupsPackedOwnersAndDispatchesEnabledEvents)
{
    SoundObject::ZControllers controllers;
    ZAudioTypeBase::ZPackedBase first;
    ZAudioTypeBase::ZPackedBase second;
    int destroyed = 0;
    int updated = 0;
    auto* enabled = ZUniMemory::New<CountedSoundUpdater>(&destroyed, nullptr, &updated);
    auto* disabled = ZUniMemory::New<CountedSoundUpdater>(&destroyed, nullptr, &updated);
    enabled->m_Type = 2;
    disabled->m_Type = 2;
    disabled->SetEnabled(false);
    controllers.Add(first, enabled);
    controllers.Add(first, disabled);
    controllers.Add(second, nullptr);

    ASSERT_EQ(controllers.m_Controllers.size(), 2u);
    EXPECT_EQ(controllers.m_Controllers[0]->m_pPackedAudioObject, &first);
    EXPECT_EQ(controllers.m_Controllers[0]->m_Controllers.size(), 2u);
    EXPECT_TRUE(controllers.m_Controllers[1]->m_Controllers.empty());
    controllers.CallEvent(&SoundObject::ZUpdater::Update);
    EXPECT_EQ(updated, 1);
    controllers.RemoveExcept(second);
    controllers.CallEvent(&SoundObject::ZUpdater::Update);
    EXPECT_EQ(updated, 1);
    EXPECT_EQ(destroyed, 2);
    EXPECT_EQ(controllers.m_Controllers.size(), 1u);
}

TEST_F(AudioSoundPoolTest, DefaultGroupUsesInstalledBankInfoAndNamedGroupOffset)
{
    struct Bank
    {
        uint32_t infoOffset;
        SSoundDataInfo info;
        SSoundGroup group;
    } bank{};
    bank.infoOffset = offsetof(Bank, info);
    bank.info.m_DefaultGroup = offsetof(Bank, group);
    ZDllSoundWintel soundDll;
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    EXPECT_EQ(soundDll.GetDefaultGroup(), &bank.group);
    bank.info.m_DefaultGroup = 0;
    EXPECT_EQ(soundDll.GetDefaultGroup(), nullptr);
}

TEST_F(AudioSoundPoolTest, GroupRegistrationReplacesStaleReferenceWithoutChangingCounts)
{
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    uint32_t packed[16]{};
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(packed), sizeof(packed)));
    SSoundGroup group{};
    group.m_bUseMaxChannelsPlaying = true;
    group.m_Values.m_lMaxChannels = 1;
    group.m_Actives.m_lEntryOffset = 16;
    group.m_Actives.m_lEntryCount = 1;
    group.m_Actives.m_lEntryCapacity = 2;
    group.m_lChannelsPlaying = 1;
    packed[4] = 0xABCD;
    ASSERT_EQ(soundDll.SRefToPtr(packed[4]), nullptr);
    EXPECT_TRUE(soundDll.RegisterGroupSound(group, *object));
    EXPECT_EQ(packed[4], object->m_lKey);
    EXPECT_EQ(group.m_Actives.m_lEntryCount, 1);
    EXPECT_EQ(group.m_lChannelsPlaying, 1);
    EXPECT_FALSE(soundDll.RegisterGroupSound(group, *object));
    ZSoundObject::DestroyAndRelease(object);
}

TEST_F(AudioSoundPoolTest, GroupRegistrationReleasesRejectedAutoDeletePoolSound)
{
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* active = soundDll.AllocateObject();
    auto* incoming = soundDll.AllocateObject();
    ASSERT_NE(active, nullptr);
    ASSERT_NE(incoming, nullptr);
    uint32_t packed[16]{};
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(packed), sizeof(packed)));
    SSoundGroup group{};
    group.m_bUseMaxChannelsPlaying = true;
    group.m_Values.m_lMaxChannels = 1;
    group.m_Actives.m_lEntryOffset = 16;
    group.m_Actives.m_lEntryCapacity = 2;
    active->m_pGroup = &group;
    incoming->m_pGroup = &group;
    active->m_lSoundFlags |= 0x4000u;
    active->m_fPrio = 20.0f;
    incoming->m_fPrio = 10.0f;
    const ZREF incomingRef = incoming->m_lKey;
    AddCountedSoundController(incoming, &cleanupCount);
    ASSERT_TRUE(soundDll.RegisterGroupSound(group, *active));

    EXPECT_FALSE(soundDll.RegisterGroupSound(group, *incoming));
    EXPECT_EQ(soundDll.SRefToPtr(incomingRef), nullptr);
    EXPECT_EQ(cleanupCount, 1);
    EXPECT_EQ(soundDll.m_CleanupCountAtRelease, 1);
    EXPECT_EQ(group.m_lChannelsPlaying, 1);
    EXPECT_EQ(group.m_Actives.m_lEntryCount, 1);
    EXPECT_EQ(packed[4], active->m_lKey);
    ZSoundObject::DestroyAndRelease(active);
}

TEST_F(AudioSoundPoolTest, SoundOwnerEnumSizeReadsPackedDefinitionCount)
{
    ZDllSoundWintel soundDll;
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    SSoundDef definitions[2]{};
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(definitions), sizeof(definitions)));
    definitions[1].m_Entries.m_lEntryCount = 0xFFFF;
    definitions[1].m_Entries.m_lEntryCapacity = 7;

    ZSDOwner owner;
    EXPECT_EQ(owner.GetEnumSize(), 0u);
    owner.m_iSoundDefinitionIndex = sizeof(SSoundDef);
    EXPECT_EQ(owner.GetEnumSize(), 65535u);
    definitions[1].m_Entries.m_lEntryCount = 3;
    EXPECT_EQ(owner.GetEnumSize(), 3u);
    definitions[1].m_Entries.m_lEntryCount = 0;
    EXPECT_EQ(owner.GetEnumSize(), 0u);

    ScopedSoundDllBinding missingDll(SysInterface(), nullptr);
    EXPECT_EQ(owner.GetEnumSize(), 0u);
}

TEST_F(AudioSoundPoolTest, SoundOwnerStopsInteriorPoolSlotAfterFullCleanup)
{
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* neighbour = soundDll.AllocateObject();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(neighbour, nullptr);
    ASSERT_NE(object, nullptr);
    ASSERT_NE(object, soundDll.m_ObjectManager.m_pObjects);
    const ZREF neighbourRef = neighbour->m_lKey;
    const ZREF reference = object->m_lKey;
    AddCountedSoundController(object, &cleanupCount);
    object->m_HookStorage.Push(static_cast<IFunctor*>(ZUniMemory::Allocate(32)));

    ZSDOwner owner;
    owner.SetEnsureOneChannel(true);
    owner.m_rLastPlayed = reference;
    owner.m_Time_AllowedToPlay = static_cast<float>(SysInterface().GetRealTime()) + 10.0f;
    owner.StopCurrentSound();

    EXPECT_EQ(cleanupCount, 1);
    EXPECT_EQ(soundDll.m_CleanupCountAtRelease, 1);
    EXPECT_EQ(soundDll.m_ReleaseCalls, 1);
    EXPECT_EQ(soundDll.m_LastReleasedRef, reference);
    EXPECT_EQ(soundDll.SRefToPtr(reference), nullptr);
    EXPECT_EQ(soundDll.SRefToPtr(neighbourRef), neighbour);
    EXPECT_EQ(soundDll.m_ObjectManager.GetNumAllocated(), 1);
    EXPECT_EQ(owner.m_rLastPlayed, 0u);
    EXPECT_FLOAT_EQ(owner.m_Time_AllowedToPlay, static_cast<float>(SysInterface().GetRealTime()));

    owner.StopCurrentSound();
    EXPECT_EQ(soundDll.m_ReleaseCalls, 1);
}

TEST_F(AudioSoundPoolTest, DestroyAndReleaseReturnsInteriorSlotAfterCleanup)
{
    PackedPlaybackBank bank;
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    auto* pool = soundDll.m_ObjectManager.m_pObjects;
    auto* neighbour = soundDll.AllocateObject();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(neighbour, nullptr);
    ASSERT_NE(object, nullptr);
    ASSERT_NE(object, pool); // The old heap-delete path would free an interior pool pointer.
    const ZREF neighbourRef = neighbour->m_lKey;
    const ZREF reference = object->m_lKey;
    auto* controllers = object->m_pControllers;
    object->SetOrigSoundIdx(bank.Offset(&bank.m_Sounds[0]));
    AddCountedSoundController(object, &cleanupCount);
    object->m_HookStorage.Push(static_cast<IFunctor*>(ZUniMemory::Allocate(32)));
    auto* slave = soundDll.AllocateObject();
    ASSERT_NE(slave, nullptr);
    const ZREF slaveRef = slave->m_lKey;
    object->m_lChainIdxSlaves = soundDll.AddToRefChain(0, slaveRef);
    ASSERT_TRUE(soundDll.AddNewPlayBuffer(object));

    ZSoundObject::DestroyAndRelease(object);

    EXPECT_EQ(soundDll.m_StopCalls, 1);
    EXPECT_EQ(soundDll.m_CleanupCountAtStop, 0);
    EXPECT_EQ(cleanupCount, 1);
    EXPECT_EQ(soundDll.m_CleanupCountAtRelease, 1);
    EXPECT_EQ(soundDll.m_ReleaseCalls, 2);
    EXPECT_EQ(soundDll.m_ReleaseOrder[0], slaveRef);
    EXPECT_EQ(soundDll.m_ReleaseOrder[1], reference);
    EXPECT_EQ(soundDll.m_LastReleasedRef, reference);
    EXPECT_EQ(soundDll.SRefToPtr(slaveRef), nullptr);
    EXPECT_TRUE(soundDll.m_AllocRef.IsEmpty());
    EXPECT_EQ(soundDll.m_ObjectManager.GetNumAllocated(), 1);
    EXPECT_EQ(soundDll.m_ObjectManager.m_pObjects, pool);
    EXPECT_EQ(soundDll.SRefToPtr(reference), nullptr);
    EXPECT_EQ(soundDll.SRefToPtr(neighbourRef), neighbour);
    // PC pool deletion invalidates SREF; play-buffer removal is a separate operation.
    EXPECT_TRUE(soundDll.m_RefTabB.Exists(reference));
    EXPECT_TRUE(controllers->m_Controllers.empty());
    EXPECT_TRUE(controllers->m_RemoveThese.empty());

    ZSoundObject::DestroyAndRelease(soundDll.SRefToPtr(reference));
    ZSoundObject::DestroyAndRelease(nullptr);
    EXPECT_EQ(soundDll.m_ReleaseCalls, 2);

    auto* reused = soundDll.AllocateObject();
    ASSERT_EQ(reused, object);
    EXPECT_NE(reused->m_lKey, reference);
    EXPECT_EQ(reused->m_pControllers, controllers);
    EXPECT_EQ(reused->m_HookStorage.Count(), 0u);
    EXPECT_EQ(soundDll.m_ObjectManager.GetNumAllocated(), 2);
}

TEST_F(AudioSoundPoolTest, DeleteSoundPtrRemainsDeallocationOnly)
{
    PackedPlaybackBank bank;
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    const ZREF reference = object->m_lKey;
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(&bank), sizeof(bank)));
    object->SetOrigSoundIdx(bank.Offset(&bank.m_Sounds[0]));
    ASSERT_TRUE(soundDll.AddNewPlayBuffer(object));

    soundDll.DeleteSoundPtr(object);

    EXPECT_EQ(soundDll.m_ReleaseCalls, 1);
    EXPECT_EQ(soundDll.m_LastReleasedRef, reference);
    EXPECT_EQ(soundDll.m_StopCalls, 0);
    EXPECT_EQ(soundDll.m_ObjectManager.GetNumAllocated(), 0);
    EXPECT_EQ(soundDll.SRefToPtr(reference), nullptr);
    EXPECT_TRUE(soundDll.m_RefTabB.Exists(reference));
}

TEST_F(AudioSoundPoolTest, MissingDllPerformsCleanupWithoutHeapOrPoolFreeFallback)
{
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    const ZREF reference = object->m_lKey;
    AddCountedSoundController(object, &cleanupCount);
    SysInterface().m_pSoundDll = nullptr;

    ZSoundObject::DestroyAndRelease(object);

    EXPECT_EQ(cleanupCount, 1);
    EXPECT_EQ(soundDll.m_ReleaseCalls, 0);
    EXPECT_EQ(soundDll.m_ObjectManager.GetNumAllocated(), 1);
    // The owning manager explicitly reclaims its ref after the DLL-unavailable branch.
    soundDll.m_ObjectManager.FreeObject(reference);
    EXPECT_EQ(soundDll.m_ObjectManager.GetNumAllocated(), 0);
}

TEST_F(AudioSoundPoolTest, FinalizeFreesChainsAndRebuildsSurvivingGroup)
{
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    auto* first = soundDll.AllocateObject();
    auto* second = soundDll.AllocateObject();
    auto* master = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    ASSERT_NE(master, nullptr);
    const ZREF reference = object->m_lKey;
    master->m_lActiveSlaves = 0x12340001u;
    object->m_rMaster = master->m_lKey;
    object->m_lOrigSound = 128;
    object->m_rSound = 128;
    object->m_fTimeLeft = 3.0f;
    object->m_lChainIdxCanPlayIn = soundDll.AddToRefChain(0, 1);
    object->m_lChainIdxDontPlayIn = soundDll.AddToRefChain(0, 2);
    object->m_lChainIdxNotifyStarted = soundDll.AddToRefChain(0, 3);
    const uint32_t notify = soundDll.AddToRefChain(0, 4);
    object->m_lChainIdxNotifyTab = notify;
    uint32_t group = soundDll.AddToRefChain(0, reference);
    group = soundDll.AddToRefChain(group, first->m_lKey);
    group = soundDll.AddToRefChain(group, second->m_lKey);
    object->m_lChainIdxGroup = group;
    first->m_lChainIdxGroup = group;
    second->m_lChainIdxGroup = group;

    ZSoundObject::DestroyAndRelease(object);

    EXPECT_EQ(soundDll.m_NotificationCalls, 1);
    EXPECT_EQ(soundDll.m_NotifiedChain, notify);
    EXPECT_EQ(soundDll.m_StoppedMessage.rObject, reference);
    EXPECT_EQ(soundDll.m_StoppedMessage.rSound, 128u);
    EXPECT_FALSE(soundDll.m_StoppedMessage.bPreempted); // Stop resets remaining time first.
    EXPECT_EQ(master->m_lActiveSlaves, 0x12340000u);
    EXPECT_NE(first->m_lChainIdxGroup, 0u);
    EXPECT_EQ(first->m_lChainIdxGroup, second->m_lChainIdxGroup);
    EXPECT_EQ(soundDll.m_AllocRef.GetChainLength(first->m_lChainIdxGroup), 2u);
    EXPECT_EQ(soundDll.m_AllocRef.m_lNumLinks, 2);
    // The shared group head must be cleared on both survivors before manager teardown.
    soundDll.FreeRefChain(first->m_lChainIdxGroup);
    first->m_lChainIdxGroup = 0;
    second->m_lChainIdxGroup = 0;
    master->m_lActiveSlaves = 0;
}

TEST_F(AudioSoundPoolTest, FinalizeClosingDllIsTheRealNoOpGate)
{
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    object->m_lOrigSound = 128;
    object->m_rSound = 128;
    object->m_lChainIdxNotifyTab = soundDll.AddToRefChain(0, 4);
    const auto chain = object->m_lChainIdxNotifyTab;
    soundDll.m_bClosing = true;

    object->Finalize();

    EXPECT_EQ(object->m_lChainIdxNotifyTab, chain);
    EXPECT_EQ(soundDll.m_AllocRef.m_lNumLinks, 1);
    EXPECT_EQ(soundDll.m_NotificationCalls, 0);
    soundDll.m_bClosing = false;
    ZSoundObject::DestroyAndRelease(object);
    EXPECT_TRUE(soundDll.m_AllocRef.IsEmpty());
}

TEST_F(AudioSoundPoolTest, StopRemovesPackedGroupMembership)
{
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    uint32_t packed[16]{};
    ASSERT_TRUE(soundDll.InstallSounds(reinterpret_cast<char*>(packed), sizeof(packed)));
    packed[4] = object->m_lKey;
    packed[5] = 0xABCD;
    SSoundGroup group{};
    group.m_bUseMaxChannelsPlaying = true;
    group.m_lChannelsPlaying = 1;
    group.m_Actives.m_lEntryOffset = 16;
    group.m_Actives.m_lEntryCount = 2;
    group.m_Actives.m_lEntryCapacity = 2;
    object->m_pGroup = &group;

    object->Stop();

    EXPECT_EQ(group.m_lChannelsPlaying, 0);
    EXPECT_EQ(group.m_Actives.m_lEntryCount, 1);
    // Native removal copies one byte for a two-entry table, retaining the other original bytes.
    EXPECT_EQ(packed[4], (object->m_lKey & 0xFFFFFF00u) | 0xCDu);
    EXPECT_EQ(object->m_pGroup, nullptr);
    ZSoundObject::DestroyAndRelease(object);
}

TEST(SoundControllers, RemoveExceptDefersAndCollectsNonOriginalOwners)
{
    SSound original{};
    SSound other{};
    SoundObject::ZControllers controllers;
    auto* retained = ZUniMemory::New<SoundObject::ZControllerOwner>();
    auto* removed = ZUniMemory::New<SoundObject::ZControllerOwner>();
    retained->m_pPackedAudioObject = &original;
    removed->m_pPackedAudioObject = &other;
    controllers.m_Controllers.push_back(retained);
    controllers.m_Controllers.push_back(removed);

    controllers.RemoveExcept(original);

    ASSERT_EQ(controllers.m_Controllers.size(), 2u);
    EXPECT_EQ(controllers.m_Controllers[0], retained);
    EXPECT_EQ(controllers.m_Controllers[1], nullptr);
    ASSERT_EQ(controllers.m_RemoveThese.size(), 1u);
    EXPECT_EQ(controllers.m_RemoveThese[0], removed);
    controllers.CollectRemoved();
    ASSERT_EQ(controllers.m_Controllers.size(), 1u);
    EXPECT_EQ(controllers.m_Controllers[0], retained);
    EXPECT_TRUE(controllers.m_RemoveThese.empty());
}

TEST_F(AudioSoundPoolTest, PopulatedUpdaterEndDestructionAndUnregisterPrecedePoolRelease)
{
    int cleanupCount = 0;
    int ended = 0;
    int updated = 0;
    const int baseline = SoundObject::ZUpdater::EnabledCount();
    auto& registry = SoundObject::ZUpdaterRegistry::Instance();
    registry.Compact();
    const uint32_t registeredBefore = registry.m_Calls.Count();
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    auto* owner = ZUniMemory::New<SoundObject::ZControllerOwner>();
    owner->m_pPackedAudioObject = nullptr;
    auto* updater = ZUniMemory::New<CountedSoundUpdater>(&cleanupCount, &ended, &updated);
    owner->m_Controllers.push_back(updater);
    object->m_pControllers->m_Controllers.push_back(owner);
    EXPECT_EQ(updater->m_Values.m_pPacked, nullptr);
    EXPECT_EQ(updater->m_Values.m_pPackedController, nullptr);
    EXPECT_EQ(updater->m_Values.m_pSoundObject, nullptr);
    EXPECT_EQ(updater->m_Type, 0);
    EXPECT_TRUE(updater->m_Enabled);
    EXPECT_TRUE(registry.Contains(updater));
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), baseline + 1);
    registry.Invoke();
    EXPECT_EQ(updated, 1);

    ZSoundObject::DestroyAndRelease(object);

    EXPECT_EQ(ended, 1);
    EXPECT_EQ(cleanupCount, 1);
    EXPECT_EQ(soundDll.m_CleanupCountAtRelease, 1);
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), baseline);
    registry.Compact();
    EXPECT_EQ(registry.m_Calls.Count(), registeredBefore);
}

TEST(SoundUpdater, EnabledToggleControlsRegistryAndCounterWithoutDoubleUnregister)
{
    int destroyed = 0;
    int updated = 0;
    const int baseline = SoundObject::ZUpdater::EnabledCount();
    auto& registry = SoundObject::ZUpdaterRegistry::Instance();
    registry.Compact();
    const uint32_t count = registry.m_Calls.Count();
    auto* updater = ZUniMemory::New<CountedSoundUpdater>(&destroyed, nullptr, &updated);
    ASSERT_TRUE(registry.Contains(updater));
    EXPECT_EQ(registry.Register(updater, &SoundObject::ZUpdater::Update), nullptr);
    updater->SetEnabled(false);
    EXPECT_FALSE(registry.Contains(updater));
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), baseline);
    updater->SetEnabled(false);
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), baseline);
    registry.Invoke();
    EXPECT_EQ(updated, 0);
    updater->SetEnabled(true);
    EXPECT_TRUE(registry.Contains(updater));
    registry.Invoke();
    EXPECT_EQ(updated, 1);
    updater->SetEnabled(false);
    ZUniMemory::Delete(updater);
    EXPECT_EQ(destroyed, 1);
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), baseline);
    registry.Compact();
    EXPECT_EQ(registry.m_Calls.Count(), count);
}

TEST(SoundControllers, DisabledUpdaterSkipsEndButIsStillDestroyed)
{
    int destroyed = 0;
    int ended = 0;
    const int baseline = SoundObject::ZUpdater::EnabledCount();
    SoundObject::ZControllers controllers;
    auto* owner = ZUniMemory::New<SoundObject::ZControllerOwner>();
    owner->m_pPackedAudioObject = nullptr;
    auto* updater = ZUniMemory::New<CountedSoundUpdater>(&destroyed, &ended);
    updater->SetEnabled(false);
    owner->m_Controllers.push_back(updater);
    controllers.m_Controllers.push_back(owner);
    controllers.EndEnabled();
    EXPECT_EQ(ended, 0);
    controllers.Clear();
    EXPECT_EQ(destroyed, 1);
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), baseline);
}

TEST(SoundControllers, EndStopsTraversalWhenUpdaterVectorSizeChanges)
{
    int destroyed = 0;
    int growingEnds = 0;
    int otherEnds = 0;
    const int baseline = SoundObject::ZUpdater::EnabledCount();
    SoundObject::ZControllers controllers;
    auto* owner = ZUniMemory::New<SoundObject::ZControllerOwner>();
    owner->m_pPackedAudioObject = nullptr;
    auto* appended = ZUniMemory::New<CountedSoundUpdater>(&destroyed, &otherEnds);
    auto* second = ZUniMemory::New<CountedSoundUpdater>(&destroyed, &otherEnds);
    auto* first = ZUniMemory::New<GrowingSoundUpdater>(&owner->m_Controllers, appended, &growingEnds);
    owner->m_Controllers.push_back(first);
    owner->m_Controllers.push_back(second);
    controllers.m_Controllers.push_back(owner);

    controllers.EndEnabled();

    EXPECT_EQ(growingEnds, 1);
    EXPECT_EQ(otherEnds, 0);
    EXPECT_EQ(owner->m_Controllers.size(), 3u);
    controllers.Clear();
    EXPECT_EQ(destroyed, 2);
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), baseline);
}

TEST(SoundUpdaterRegistry, UpdateCanUnregisterItsOwnCurrentCall)
{
    int updated = 0;
    const int baseline = SoundObject::ZUpdater::EnabledCount();
    auto& registry = SoundObject::ZUpdaterRegistry::Instance();
    registry.Compact();
    const uint32_t count = registry.m_Calls.Count();
    auto* updater = ZUniMemory::New<SelfDisablingSoundUpdater>(&updated);

    registry.Invoke();

    EXPECT_EQ(updated, 1);
    EXPECT_FALSE(updater->m_Enabled);
    EXPECT_FALSE(registry.Contains(updater));
    EXPECT_EQ(registry.m_Calls.Count(), count);
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), baseline);
    ZUniMemory::Delete(updater);
    EXPECT_EQ(SoundObject::ZUpdater::EnabledCount(), baseline);
}

TEST(SoundUpdaterRegistry, PriorityCallCloneAndCompactionPreserveDispatch)
{
    int destroyed = 0;
    int ordinaryUpdates = 0;
    int priorityUpdates = 0;
    CountedSoundUpdater ordinary(&destroyed, nullptr, &ordinaryUpdates);
    CountedSoundUpdater priority(&destroyed, nullptr, &priorityUpdates);
    SoundObject::ZUpdaterRegistry registry;
    auto* regular = registry.Register(&ordinary, &SoundObject::ZUpdater::Update);
    auto* first = registry.Register(&priority, &SoundObject::ZUpdater::Update, true);
    ASSERT_NE(regular, nullptr);
    ASSERT_NE(first, nullptr);
    auto* clone = first->Clone();
    ASSERT_NE(clone, nullptr);
    EXPECT_TRUE(clone->m_Priority);
    EXPECT_TRUE(clone->MatchesObject(&priority));
    EXPECT_TRUE(clone->MatchesCallback(&SoundObject::ZUpdater::Update));
    ZUniMemory::Delete(clone);
    registry.Invoke();
    EXPECT_EQ(ordinaryUpdates, 1);
    EXPECT_EQ(priorityUpdates, 1);
    EXPECT_FALSE(registry.Contains(&priority));
    EXPECT_EQ(registry.m_Calls.Count(), 1u);
    // PC detaches an invoked priority record; the returned record remains caller-owned.
    ZUniMemory::Delete(first);
    EXPECT_TRUE(registry.Unregister(&ordinary));
    EXPECT_EQ(registry.m_Calls.Count(), 1u);
    EXPECT_EQ(registry.m_Calls.m_Array[0], nullptr);
    registry.Compact();
    EXPECT_EQ(registry.m_Calls.Count(), 0u);
}
