#include <Glacier/Audio/ZIOStream.h>
#include <Glacier/Audio/ZIOStreamer.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Audio/ZSoundGraph.h>
#include <Glacier/Audio/ZSynth.h>
#include <Glacier/Audio/ZSynthDS.h>
#include <Glacier/Audio/ZSoundObjectControllers.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Audio/SSoundDataInfo.h>
#include <Glacier/Audio/ZUpdaterRegistry.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <Tests/EngineFixture.h>
#include <Glacier/ZSTL/ZBlockAlloc.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>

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

    void PrepareStream(ZIOStream& _stream, ZBlockAlloc& _allocator, int _size)
    {
        auto* memory = static_cast<char*>(_allocator.AllocBlocks((_size + 3) / 4));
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

TEST(AudioStreamer, AddAudioStreamInitializesExtractionGeometry)
{
    TestIOStreamer streamer;
    ASSERT_TRUE(streamer.Create(8, 8, 1000));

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
    ZDllSoundWintel soundDll;
    soundDll.m_bSoundInitialized = true;
    soundDll.InitFrame();

    ASSERT_TRUE(soundDll.InstallWaves(12, "resident.wav"));
    ASSERT_TRUE(soundDll.InstallWaveHeaders(24, "headers.whd"));
    ASSERT_TRUE(soundDll.InstallStreamWaves(36, "streams.wav"));

    const char* cursor = soundDll.m_pSynthCmdBuffer;
    const auto* waves = reinterpret_cast<const SSynthCmdBase*>(cursor);
    EXPECT_EQ(waves->m_lType, 0x100u);
    EXPECT_EQ(waves->m_lSize, 0x8Cu);
    cursor += waves->m_lSize;

    const auto* headers = reinterpret_cast<const SSynthCmdBase*>(cursor);
    EXPECT_EQ(headers->m_lType, 0x101u);
    EXPECT_EQ(headers->m_lSize, 0x8Cu);
    cursor += headers->m_lSize;

    const auto* streams = reinterpret_cast<const SSynthCmdBase*>(cursor);
    EXPECT_EQ(streams->m_lType, 0x102u);
    EXPECT_EQ(streams->m_lSize, 0x10Cu);
    EXPECT_EQ(soundDll.m_pSynthCmd, cursor + streams->m_lSize);
}

TEST(AudioDll, AppendSourceCommandBuildsDirectSound2DCommand)
{
    ZDllSoundWintel soundDll;
    soundDll.InitFrame();

    ZSoundObject object;
    object.m_eSourceType = ZSoundObject::SOURCE_2D;
    object.m_eState = STATE_STARTPLAY;
    object.m_lSoundFlags = 8;
    object.m_lBufferId = -1;
    object.m_fPrio = 42.0f;
    object.m_fStartOffset = 1.5f;
    object.m_lPan = -250;
    object.m_fVolumeAttenuation[1] = 75.0f;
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

    object->m_eState = STATE_PLAYING;
    result.command.m_lType = 0x1002;
    ASSERT_TRUE(soundDll.ProcessSynthCmd(reinterpret_cast<const char*>(&result)));
    EXPECT_EQ(object->m_eState, STATE_DEPRICATED);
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

TEST(AudioDll, CalcPriorityMatchesDirectSound2DAnd3DFalloff)
{
    ZDllSoundWintel soundDll;
    ZSoundObject object;
    object.m_dwPriority = 2;
    object.m_fVolumeAttenuation[1] = 50.0f;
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

class AudioSoundPoolTest : public Tests::EngineFixture
{
};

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
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* pool = soundDll.m_ObjectManager.m_pObjects;
    auto* neighbour = soundDll.AllocateObject();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(neighbour, nullptr);
    ASSERT_NE(object, nullptr);
    ASSERT_NE(object, pool); // The old heap-delete path would free an interior pool pointer.
    const ZREF neighbourRef = neighbour->m_lKey;
    const ZREF reference = object->m_lKey;
    auto* controllers = object->m_pControllers;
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
    int cleanupCount = 0;
    ObservedSoundPoolDll soundDll(&cleanupCount);
    ScopedSoundDllBinding binding(SysInterface(), &soundDll);
    soundDll.m_ObjectManager.Initialize();
    auto* object = soundDll.AllocateObject();
    ASSERT_NE(object, nullptr);
    const ZREF reference = object->m_lKey;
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
