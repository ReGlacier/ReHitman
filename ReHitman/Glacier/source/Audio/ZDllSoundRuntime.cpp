#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Audio/ZSoundGraph.h>
#include <Glacier/Audio/ZSynth.h>
#include <Glacier/Audio/ZUpdaterRegistry.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZCAMERA.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/ZSTL/LINKSORTREFTAB.h>
#include <Glacier/ZUniMemory.h>

#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Glacier
{
    ZDllSound::~ZDllSound()
    {
        ZUniMemory::Delete(m_pSoundGraph);
        m_pSoundGraph = nullptr;
    }

    void ZDllSound::End() { FreeSynth(); }
    bool ZDllSound::AddNewPlayBuffer(ZSoundObject* _object)
    {
        if (!_object)
            return false;
        if ((_object->m_lSoundFlags & 0x8000u) != 0)
            return true;

        ZASSERT(!_object->IsPlaying());
        ZASSERT(m_RefTabB.Count() <= 512);
        ZASSERT(!m_RefTabB.Exists(_object->m_lKey));
        if (_object->m_eState != STATE_IDLE)
            return false;

        auto* packed = ResolveSound(_object->m_lOrigSound, _object);
        if (!packed)
            return false;
        const int index = static_cast<int>(reinterpret_cast<char*>(packed) - m_pPackedData);
        _object->ClearBufferId();
        _object->SetSoundIdx(index);
        _object->m_fCreateTime = g_pSysInterface->m_fRealTime;
        _object->m_fTimeLeft = (std::max)(GetWaveDuration(index), 0.3f);
        _object->m_fDelay = 0.0f;
        _object->m_fLatency = 0.0f;
        if (IsPaused() && _object->m_fCreateTime.secs == m_fPauseTime.secs)
            _object->m_lSoundFlags |= 0x40u;

        if (packed->m_Type == ZAudioTypes::Sound)
            _object->ConfigureSound(static_cast<SSound*>(packed));
        else if (packed->m_Type == ZAudioTypes::Seq)
        {
            _object->m_lActiveSlaves = static_cast<SSoundSequence*>(packed)->m_lLoops;
            _object->m_lCurrentSeqIndex = 0;
            _object->m_lSoundFlags |= 0x880u;
            // TODO: Finish me after sequence key playback (PC 0x4C51C0) reversed
        }
        else
            return false;

        _object->m_eState = STATE_PENDING;
        m_RefTabB.Add(_object->m_lKey);
        _object->m_lSoundFlags |= 0xC000u;
        return true;
    }
    bool ZDllSound::AddNewPlayBuffer(ZREF _reference)
    {
        return AddNewPlayBuffer(SRefToPtr(_reference));
    }
    void ZDllSound::RemovePlayBuffer(ZREF _reference)
    {
        if (auto* object = SRefToPtr(_reference))
        {
            object->m_fStartOffset = 0.0f;
            if (object->IsPlaying())
            {
                object->m_lSoundFlags &= ~0x4000u;
                if ((object->m_lSoundFlags & 0x10000u) == 0)
                {
                    m_RefTabA.Add(_reference);
                    object->m_lSoundFlags |= 0x10000u;
                }
                object->m_lSoundFlags &= ~0x40u;
            }
            else if (object->m_eState == STATE_DELETEME && (object->m_lSoundFlags & 0x10000u) == 0)
            {
                m_RefTabA.Add(_reference);
                object->m_lSoundFlags |= 0x10000u;
            }
        }
        else
            ZASSERT(!m_RefTabB.Exists(_reference));
    }

    // PC 0x4C82A0 resolves sets to Sound/Seq; 0x5A5390 selects each packed set entry.
    ZAudioTypeBase::ZPackedBase* ZDllSound::ResolveSound(int _soundIndex, ZSoundObject* _object)
    {
        while (_soundIndex)
        {
            auto* packed = GetPackedObject(_soundIndex);
            if (!packed)
                return nullptr;
            if (packed->m_Type == ZAudioTypes::Sound || packed->m_Type == ZAudioTypes::Seq)
                return packed;
            if (packed->m_Type != ZAudioTypes::Set)
                return nullptr;

            auto& set = packed->GetAs<SSoundSet>();
            const uint32_t count = set.m_Entries.m_lEntryCount;
            const uint32_t offset = set.m_Entries.m_lEntryOffset;
            if (!count || !offset || static_cast<uint64_t>(offset) + count * sizeof(uint32_t) > m_lPackedDataSize)
                return nullptr;
            if (set.m_PlayType == 2)
            {
                if (count == 1)
                    set.m_PlayType = 0;
                else if (count > 32)
                    set.m_PlayType = 1;
            }

            uint32_t selected = 0;
            if (set.m_PlayType == 0)
            {
                selected = set.m_PlayedBitTable;
                set.m_PlayedBitTable = selected + 1;
                if (set.m_PlayedBitTable >= count)
                    set.m_PlayedBitTable = 0;
            }
            else if (set.m_PlayType == 1)
                selected = static_cast<uint32_t>(g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * count);
            else if (set.m_PlayType == 2)
            {
                uint8_t choices[32]{};
                uint32_t numChoices = 0;
                for (uint32_t i = 0; i < count; ++i)
                {
                    if ((set.m_PlayedBitTable & (1u << i)) == 0)
                        choices[numChoices++] = static_cast<uint8_t>(i);
                }
                ZASSERT(numChoices != 0);
                if (!numChoices)
                    return nullptr;
                uint32_t choice = static_cast<uint32_t>(g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * numChoices);
                choice = (std::min)(choice, numChoices - 1);
                selected = choices[choice];
                if (numChoices == 1)
                    set.m_PlayedBitTable = 0;
                set.m_PlayedBitTable |= 1u << selected;
            }
            else
                return nullptr;

            selected = (std::min)(selected, count - 1);
            _soundIndex = reinterpret_cast<const uint32_t*>(m_pPackedData + offset)[selected];
            if (_object)
                _object->SetSoundIdx(_soundIndex);
            _object = nullptr;
        }
        return nullptr;
    }
    void ZDllSound::CalcPriority(ZSoundObject* _object)
    {
        if (!_object)
            return;

        float priority = _object->GetCalculatedVolumeAttenuation();
        const uint32_t sourceType = static_cast<uint32_t>(_object->m_eSourceType);
        if (sourceType == 0 || sourceType == 10)
        {
            const float x = m_ListenerPosition.x - _object->m_vPosition.x;
            const float y = m_ListenerPosition.y - _object->m_vPosition.y;
            const float z = m_ListenerPosition.z - _object->m_vPosition.z;
            float distance = std::sqrt(x * x + y * y + z * z);
            if (distance == 0.0f)
                distance = 1.0f;
            float minimum = _object->m_fMinDistFactor * _object->m_fMinDist;
            if (minimum == 0.0f)
                minimum = 1.0f;
            priority /= (std::max)(distance / minimum, 1.0f);
        }

        if (priority > 0.0f)
        {
            ZASSERT(_object->m_dwPriority <= 9);
            priority += static_cast<float>(_object->m_dwPriority) * 100.0f;
        }
        _object->m_fPrio = (priority + 10.0f) * 10.0f;
    }
    void ZDllSound::SetMaxGraphReflections(uint8_t _count)
    {
        if (m_pSoundGraph)
            m_pSoundGraph->SetMaxReflections(_count);
    }
    void ZDllSound::InstallSoundGraph(char* _data, int _size)
    {
        if (!_data)
            return;
        ZUniMemory::Delete(m_pSoundGraph);
        m_pSoundGraph = ZUniMemory::New<ZSoundGraph>();
        m_pSoundGraph->InstallLoadedGraph(_data, _size);
    }
    void ZDllSound::InitializeSoundGraph()
    {
        if (m_pSoundGraph)
            m_pSoundGraph->Initialize();
    }
    void ZDllSound::InstallWavesWait()
    {
        while (m_bSoundInitialized && !SynthModuleReady())
            Sleep(0);
    }
    bool ZDllSound::InstallWaves(int _size, const char* _fileName)
    {
        if (!m_bSoundInitialized)
            return true;
        if (_size == -1 || !_fileName)
            return false;
        auto* command = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
        command->m_lType = 0x100;
        command->m_lSize = 0x8C;
        *reinterpret_cast<int32_t*>(m_pSynthCmd + 8) = _size;
        std::strcpy(m_pSynthCmd + 12, _fileName);
        m_pSynthCmd += command->m_lSize;
        auto* end = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
        end->m_lType = 0x10000;
        end->m_lSize = sizeof(SSynthCmdBase);
        // PC 0x4C5480 submits stream/header/wave installs as one synchronous packet.
        InstallWavesWait();
        const bool sent = SendCmdFrameBuffer();
        InstallWavesWait();
        return sent;
    }
    bool ZDllSound::InstallSounds(char* _data, uint32_t _size)
    {
        m_pPackedData = _data;
        m_lPackedDataSize = _size;
        return true;
    }
    const char* ZDllSound::GetStreamFilename() const
    {
        // PC (0x4C7EC0) walks the packed bank header installed by InstallSounds:
        //   tableOffset = *bank;
        //   nameOffset  = *(uint32*)(bank + tableOffset + 4);
        // and returns the string at bank + nameOffset when that offset is set.
        if (!m_pPackedData)
            return nullptr;
        const uint32_t lTableOffset = *reinterpret_cast<const uint32_t*>(m_pPackedData);
        const uint32_t lNameOffset =
            *reinterpret_cast<const uint32_t*>(m_pPackedData + lTableOffset + 4);
        if (!lNameOffset)
            return nullptr;
        return m_pPackedData + lNameOffset;
    }
    bool ZDllSound::InstallStreamWaves(int _size, const char* _fileName)
    {
        if (!m_bSoundInitialized)
            return true;
        m_pSynthCmd = m_pSynthCmdBuffer;
        if (_size == -1 || !_fileName)
            return false;
        auto* command = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
        command->m_lType = 0x102;
        command->m_lSize = 0x10C;
        *reinterpret_cast<int32_t*>(m_pSynthCmd + 8) = _size;
        std::strcpy(m_pSynthCmd + 12, _fileName);
        m_pSynthCmd[140] = '\0';
        m_pSynthCmd += command->m_lSize;
        return true;
    }
    bool ZDllSound::InstallWaveHeaders(int _size, const char* _fileName)
    {
        if (!m_bSoundInitialized)
            return true;
        if (_size == -1 || !_fileName)
            return false;
        auto* command = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
        command->m_lType = 0x101;
        command->m_lSize = 0x8C;
        *reinterpret_cast<int32_t*>(m_pSynthCmd + 8) = _size;
        std::strcpy(m_pSynthCmd + 12, _fileName);
        m_pSynthCmd += command->m_lSize;
        return true;
    }
    void ZDllSound::InitFrame()
    {
        // PC 0x4C6160: this runs every game frame, even while synth owns the input packet.
        ProcessSynthCmdArray();
    }
    bool ZDllSound::RenderFrame()
    {
        if (!m_bSoundInitialized || !SynthModuleReady())
            return false;
        ProcessSynthCmdArray();
        auto* end = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
        end->m_lType = 0x10000;
        end->m_lSize = sizeof(SSynthCmdBase);
        return SendCmdFrameBuffer();
    }
    void ZDllSound::SetPlayerListener(ZGEOM& _listener) { m_pPlayerListener = &_listener; }
    ZGEOM* ZDllSound::GetPlayerListener() { return m_pPlayerListener; }
    void ZDllSound::SetCameraListener(ZGEOM& _listener) { m_pCameraListener = &_listener; }
    void ZDllSound::SetDefaultCameraListener() { m_pCameraListener = nullptr; }
    ZGEOM* ZDllSound::GetCameraListener() { return m_pCameraListener; }
    EListenerMode ZDllSound::GetListenerMode() { return m_eListenerMode; }
    void ZDllSound::SetFmvVolume(int _volume) { m_lFmvVolume = _volume; }
    ZREF ZDllSound::AddSound3d(ZGEOM* _owner, int _soundIndex,
        float* _direction, float* _position)
    {
        ZSoundObject* object = AddSound(_soundIndex, _owner, _direction, _position);
        return SPtrToRef(object);
    }
    ZREF ZDllSound::AddSound2d(int _soundIndex)
    {
        ZSoundObject* object = AddSound(_soundIndex, nullptr, nullptr, nullptr);
        if (!object)
            return 0;
        object->m_eSourceType = ZSoundObject::SOURCE_2D;
        object->m_OuterConeVolume = 0;
        object->m_fInnerConeAngle = 360.0f;
        object->m_fOuterConeAngle = 360.0f;
        return SPtrToRef(object);
    }
    bool ZDllSound::MemStreamCreate(char*) { return false; }
    void ZDllSound::MemStreamDestroy() {}
    int32_t ZDllSound::MemStreamPushData(char*, int) { return 1; }
    int32_t ZDllSound::MemStreamBufferSize() { return 0; }
    ZROOM* ZDllSound::GetListenerRoom()
    {
        // PC 0x4C6220 resolves the free camera through two virtual room lookups.
        auto* camera = GetCameraListener();
        if (IsListenerFreeCam(camera))
            return static_cast<ZROOM*>(GetCurrentRoom(GetCurrentRoom(camera)));
        auto* player = GetPlayerListener();
        return static_cast<ZROOM*>(GetCurrentRoom(player ? player : camera));
    }
    bool ZDllSound::RenderFrame(REFTAB32& _sources)
    {
        if (!m_bSoundInitialized)
            return false;
        if (!SynthModuleReady())
            return true;

        REFTAB32 preAudible;
        REFTAB32 audible;
        REFTAB32 suspended;
        REFTAB32 deleted;
        LINKSORTREFTAB priorities(32, 0);

        InitFrame();
        GetDeletedSounds(_sources, deleted);
        // PC 0x4CA340 dispatches the registry here unless paused.
        if (!IsPaused())
            SoundObject::ZUpdaterRegistry::Instance().Invoke();
        GetAudiable(_sources, preAudible, audible, suspended);
        CalcPrioTab(audible, priorities);
        // PC 0x4CA340 starts a new input packet only after SynthModuleReady().
        m_pSynthCmd = m_pSynthCmdBuffer;
        auto* end = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
        end->m_lType = 0x10000;
        end->m_lSize = sizeof(SSynthCmdBase);
        BuildFrame(priorities, deleted, suspended);
        return SendCmdFrameBuffer();
    }
    ZGROUP* ZDllSound::GetCurrentRoom(ZGEOM* _object)
    {
        // PC 0x4C85A0; camera CurrentRoom at 0x4E4880 falls back to the scene root.
        auto* root = g_pSysInterface->m_pEngineData->m_pRoot;
        if (!_object)
            return root;
        if ((_object->GetObjectId() & ZCAMERA::m_Mask) == ZCAMERA::m_Id)
        {
            auto* room = static_cast<ZCAMERA*>(_object)->m_pCurrentRoom;
            return room ? room : root;
        }
        return _object->BaseGeom()->GetOwnerRoom();
    }
    int32_t ZDllSound::GetMemStreamPlayCursor() { return 0; }
    void ZDllSound::TransferMemStreamData(char*, int) {}
    void ZDllSound::InitAudioStream() {}
    void ZDllSound::StartAudioStream() {}
    void ZDllSound::StopAudioStream() {}
    bool ZDllSound::RunAudioStream() { return false; }
    void ZDllSound::CalcPrioTab(REFTAB32& _sources, LINKSORTREFTAB& _priorities)
    {
        RefRun run{};
        _sources.RunInitNxtRef(&run);
        for (ZREF reference = _sources.RunNxtRef(&run); run;
            reference = _sources.RunNxtRef(&run))
        {
            ZSoundObject* object = m_ObjectManager.ConvRefToPtr(reference);
            if (!object || !object->m_rSound)
                continue;
            ZAudioTypeBase::ZPackedBase* packed = GetPackedObject(object->m_rSound);
            if (!GetWave(packed))
                continue;
            CalcPriority(object);
            _priorities.AddSort(reference, -object->m_fPrio, 0);
        }
    }
    void ZDllSound::GetAudiable(REFTAB32& _sources, REFTAB32& _preAudible,
        REFTAB32& _audible, REFTAB32& _suspended)
    {
        RefRun run{};
        _sources.RunInitNxtRef(&run);
        for (ZREF reference = _sources.RunNxtRef(&run); run;
            reference = _sources.RunNxtRef(&run))
        {
            ZSoundObject* object = m_ObjectManager.ConvRefToPtr(reference);
            if (!object)
                continue;

            object->Update();
            object = m_ObjectManager.ConvRefToPtr(reference);
            if (!object)
                continue;
            if ((object->m_lSoundFlags & 0x800) != 0 || object->m_eState == STATE_DEPRICATED)
                continue;
            if (g_pSysInterface && g_pSysInterface->m_fRealTime.secs <
                object->m_fCreateTime.secs + static_cast<int32_t>(object->m_fDelay * 1024.0f))
            {
                object->m_eState = STATE_SUSPENDED;
                continue;
            }
            if (object->m_eState == STATE_SUSPENDED || object->m_eState == STATE_PENDING)
                object->m_eState = STATE_STARTPLAY;

            const uint32_t sourceType = static_cast<uint32_t>(object->m_eSourceType);
            if (sourceType >= ZSoundObject::SOURCE_2D_CULLED &&
                sourceType <= ZSoundObject::SOURCE_SUB)
            {
                _audible.Add(reference);
                continue;
            }

            if (sourceType == ZSoundObject::SOURCE_3D || sourceType == ZSoundObject::SOURCE_3DPAN)
            {
                const float x = object->m_vPosition.x - m_ListenerPosition.x;
                const float y = object->m_vPosition.y - m_ListenerPosition.y;
                const float z = object->m_vPosition.z - m_ListenerPosition.z;
                const float distanceSquared = x * x + y * y + z * z;
                if (object->m_iMaxDistModel &&
                    distanceSquared > static_cast<float>(object->m_iMaxDistModel * 100) *
                        static_cast<float>(object->m_iMaxDistModel * 100))
                {
                    object->m_eState = STATE_SUSPENDED;
                    if (object->BufferIdValid())
                        _suspended.Add(reference);
                    continue;
                }
            }
            _preAudible.Add(reference);
        }

        ZROOM* listenerRoom = GetListenerRoom();
        if (m_pSoundGraph && !m_bMultiListeners && listenerRoom)
            m_pSoundGraph->GetAudiable(listenerRoom, _preAudible, _audible);
        else
        {
            RefRun pending{};
            _preAudible.RunInitNxtRef(&pending);
            for (ZREF reference = _preAudible.RunNxtRef(&pending); pending;
                reference = _preAudible.RunNxtRef(&pending))
            {
                _audible.Add(reference);
            }
        }
    }
    void ZDllSound::BuildFrame(LINKSORTREFTAB& _priorities, REFTAB32& _deleted, REFTAB32& _stopped)
    {
        struct SStopSound : SSynthCmdBase
        {
            ZREF m_lSndRef;
            int32_t m_lPreempted;
            int32_t m_lBufferId;
        };

        RefRun activeRun{};
        m_RefTabB.RunInitNxtRef(&activeRun);
        for (ZREF reference = m_RefTabB.RunNxtRef(&activeRun); activeRun;
            reference = m_RefTabB.RunNxtRef(&activeRun))
        {
            ZSoundObject* object = m_ObjectManager.ConvRefToPtr(reference);
            if (!object || (object->m_lSoundFlags & 0x200000) == 0)
                continue;
            auto* command = reinterpret_cast<SCmdLPFade*>(m_pSynthCmd);
            command->m_lType = 0x45;
            command->m_lSize = sizeof(SCmdLPFade);
            command->m_lGeomRef = reference;
            command->m_lFadePct = object->m_lLowpassPct;
            m_pSynthCmd += command->m_lSize;
        }

        auto appendStops = [this](REFTAB32& _objects, bool _requireBuffer)
        {
            RefRun run{};
            _objects.RunInitNxtRef(&run);
            for (ZREF reference = _objects.RunNxtRef(&run); run;
                reference = _objects.RunNxtRef(&run))
            {
                ZSoundObject* object = m_ObjectManager.ConvRefToPtr(reference);
                if (_requireBuffer && object && !object->BufferIdValid())
                    continue;
                auto* command = reinterpret_cast<SStopSound*>(m_pSynthCmd);
                command->m_lType = 4;
                command->m_lSize = sizeof(SStopSound);
                command->m_lSndRef = reference;
                command->m_lPreempted = 0;
                command->m_lBufferId = object ? object->GetBufferId() : -1;
                if (object)
                    object->ClearBufferId();
                m_pSynthCmd += command->m_lSize;
            }
        };
        appendStops(_deleted, false);
        appendStops(_stopped, true);

        if (m_pSoundGraph && m_pSoundGraph->m_rtObsoleteChains.Count())
        {
            const int count = m_pSoundGraph->m_rtObsoleteChains.Count();
            auto* command = reinterpret_cast<SCmdRemoveChains*>(m_pSynthCmd);
            command->m_lType = 0x32;
            command->m_lSize = 12 + count * sizeof(int32_t);
            command->m_lCount = count;
            RefRun obsolete{};
            m_pSoundGraph->m_rtObsoleteChains.RunInitNxtRef(&obsolete);
            int index = 0;
            for (uint32_t chain = m_pSoundGraph->m_rtObsoleteChains.RunNxtRef(&obsolete); obsolete;
                chain = m_pSoundGraph->m_rtObsoleteChains.RunNxtRef(&obsolete))
            {
                command->m_Chains[index++] = static_cast<int32_t>(chain);
            }
            m_pSynthCmd += command->m_lSize;
        }

        AddFilterChainCommands();
        AddListenerCommands();
        AddSourceCommands(_priorities);

        auto* fmv = reinterpret_cast<SCmdSoundRef*>(m_pSynthCmd);
        fmv->m_lType = 0x46;
        fmv->m_lSize = sizeof(SCmdSoundRef);
        fmv->m_lSndRef = static_cast<uint32_t>(m_lFmvVolume);
        m_pSynthCmd += fmv->m_lSize;

        if (m_bStopMemStream)
        {
            m_bStopMemStream = false;
            auto* command = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
            command->m_lType = 0x301;
            command->m_lSize = sizeof(SSynthCmdBase);
            m_pSynthCmd += command->m_lSize;
        }
        if (m_bStartMemStream)
        {
            m_bStartMemStream = false;
            auto* command = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
            command->m_lType = 0x300;
            command->m_lSize = sizeof(SSynthCmdBase);
            m_pSynthCmd += command->m_lSize;
        }

        auto* end = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
        end->m_lType = 0x10000;
        end->m_lSize = sizeof(SSynthCmdBase);
    }
    void ZDllSound::AddSourceCommands(LINKSORTREFTAB& _sources)
    {
        REFTAB32 layered;
        int directCount = 0;
        RefRun run{};
        _sources.RunInitNxtRef(&run);
        for (ZREF reference = _sources.RunNxtRef(&run); run;
            reference = _sources.RunNxtRef(&run))
        {
            ZSoundObject* object = m_ObjectManager.ConvRefToPtr(reference);
            if (!object)
                continue;

            ZAudioTypeBase::ZPackedBase* packedSound = GetPackedObject(object->m_rSound);
            if (!packedSound || packedSound->m_Type != ZAudioTypes::Sound)
                continue;
            SWave* wave = GetWave(packedSound);
            if (!wave)
                continue;

            if ((object->m_lSoundFlags & 0x800000) != 0)
            {
                object->m_lSoundFlags |= 0x1000000;
                layered.Add(reference);
                continue;
            }
            if (directCount > 64)
                break;
            ++directCount;
            AppendSourceCommand(object, reference, wave);
        }

        RefRun layeredRun{};
        layered.RunInitNxtRef(&layeredRun);
        for (ZREF masterRef = layered.RunNxtRef(&layeredRun); layeredRun;
            masterRef = layered.RunNxtRef(&layeredRun))
        {
            ZSoundObject* master = m_ObjectManager.ConvRefToPtr(masterRef);
            if (!master || (master->m_lSoundFlags & 0x800000) == 0)
                continue;

            LINKSORTREFTAB group(32, 0);
            for (const SRefLink* link = m_AllocRef.GetLink(master->m_lChainIdxGroup);
                link; link = m_AllocRef.GetLink(link->m_lNext))
            {
                ZSoundObject* member = m_ObjectManager.ConvRefToPtr(link->m_rRef);
                if (member && (member->m_lSoundFlags & 0x1000000) != 0)
                {
                    member->m_lSoundFlags &= ~0x1000000u;
                    group.AddSort(link->m_rRef, -(member->m_fPrio + 10.0f), 0);
                }
            }

            auto* begin = reinterpret_cast<SGroupStart*>(m_pSynthCmd);
            begin->m_lType = 0x0A;
            begin->m_lGroupEntries = group.Count();
            begin->m_lSize = 12 + sizeof(SBufferId) * begin->m_lGroupEntries;
            int entry = 0;
            RefRun groupRun{};
            group.RunInitNxtRef(&groupRun);
            for (ZREF reference = group.RunNxtRef(&groupRun); groupRun;
                reference = group.RunNxtRef(&groupRun))
            {
                ZSoundObject* member = m_ObjectManager.ConvRefToPtr(reference);
                begin->m_Entries[entry++] = {reference, member ? member->GetBufferId() : -1};
            }
            m_pSynthCmd += begin->m_lSize;

            group.RunInitNxtRef(&groupRun);
            for (ZREF reference = group.RunNxtRef(&groupRun); groupRun;
                reference = group.RunNxtRef(&groupRun))
            {
                ZSoundObject* member = m_ObjectManager.ConvRefToPtr(reference);
                if (!member)
                    continue;
                ZAudioTypeBase::ZPackedBase* packed = GetPackedObject(member->m_rSound);
                SWave* wave = GetWave(packed);
                if (wave)
                    AppendSourceCommand(member, reference, wave);
            }

            auto* end = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
            end->m_lType = 0x0B;
            end->m_lSize = sizeof(SSynthCmdBase);
            m_pSynthCmd += end->m_lSize;
        }
    }
}
