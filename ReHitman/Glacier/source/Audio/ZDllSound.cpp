#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Audio/SSoundDataInfo.h>
#include <Glacier/Audio/ZSoundGraph.h>
#include <Glacier/Audio/ZSynth.h>
#include <Glacier/Audio/ZUpdaterRegistry.h>
#include <Glacier/Audio/ZWintelRoomReverb.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Render/Debug/ZDrawDebugRender.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <cstring>
#include <Glacier/ZMessageResolver.h>

#include <algorithm>

#ifdef GetObject
#undef GetObject
#endif

namespace Glacier
{
    ZDllSound::ZDllSound()
        : m_pEventController(nullptr),
          m_pSoundGraph(nullptr),
          m_pMusicController(nullptr),
          m_bMultiListeners(false),
          m_ListenerMatrix{},
          m_ListenerPosition{},
          m_ListenerVelocity{},
          m_pPlayerListener(nullptr),
          m_pCameraListener(nullptr),
          m_eListenerMode(LISTENER_MODE_DEFAULT),
          m_pMemStream(nullptr),
          m_lSynthCmdBufferSize(0x10000),
          m_bStartMemStream(false),
          m_bStopMemStream(false),
          m_lFmvVolume(100),
          m_bEnableDiscWarning(true),
          m_bEnvMorph(true),
          m_bPaused(false),
          m_fPauseTime(),
          m_bSoundInitialized(false),
          m_pSynthCmdBuffer(ZSynth::GetSharedInputFrameBuffer()),
          m_pSynthCmd(m_pSynthCmdBuffer),
          m_pPackedData(nullptr),
          m_lPackedDataSize(0),
          m_lPackedLookupCapacity(1000),
          m_bPackedLookupReady(false)
    {
    }

    void ZDllSound::AppendSourceCommand(ZSoundObject* _object, ZREF _soundRef, SWave* _wave)
    {
        if (!_object || !_wave || !m_pSynthCmd)
            return;

        auto* command = reinterpret_cast<SStartSoundBase*>(m_pSynthCmd);
        command->m_lFlags = 0;
        if (_object->m_eState == STATE_STARTPLAY)
        {
            _object->m_eState = STATE_PLAYING;
            command->m_lFlags |= 1;
        }
        if ((_object->m_lSoundFlags & 0x10000000) != 0)
            command->m_lFlags |= 2;

        if (_object->m_lBufferId < 0)
            _object->m_lBufferId = 127;
        command->m_lBufferId = _object->m_lBufferId;
        command->m_lSndRef = _soundRef;
        command->m_lPrio = static_cast<uint32_t>(_object->m_fPrio);
        command->m_lHeaderOffset = _wave->m_lHeaderOffset & ~1u;
        command->m_bLooping = (_object->m_lSoundFlags >> 3) & 1;
        command->m_lPathIdx = _object->m_lNumPathes > 0 ? _object->m_PathIndices[0] : -1;
        command->m_lPause = 0;
        command->m_lBufferType = _object->m_eSourceType;
        command->m_lStartOffset = static_cast<uint32_t>(_object->m_fStartOffset * 256.0f);
        command->m_lLowpassEnabled = (_object->m_lSoundFlags & 0x200000) != 0;

        AddSourceCommand(_object, command);
        m_pSynthCmd += command->m_lSize;
    }

    ZSoundObject* ZDllSound::AllocateObject()
    {
        return m_ObjectManager.ConvRefToPtr(m_ObjectManager.AllocateObject());
    }

    void ZDllSound::DeleteSnd(ZREF _soundRef)
    {
        // PC 0x4C9B60 only returns the manager slot/ref; it does not destroy or remove a play buffer.
        m_ObjectManager.FreeObject(_soundRef);
    }

    void ZDllSound::DeleteSoundPtr(ZSoundObject* _object)
    {
        // PC 0x4C9B70 is deallocation only and forwards through the virtual ref-based operation.
        if (_object)
        DeleteSnd(_object->m_lKey);
    }

    ZSoundObject* ZDllSound::SRefToPtr(ZREF _soundRef)
    {
        return m_ObjectManager.ConvRefToPtr(_soundRef);
    }

    ZREF ZDllSound::SPtrToRef(ZSoundObject* _object)
    {
        return _object ? _object->m_lKey : 0;
    }

    uint32_t ZDllSound::AddToRefChain(uint32_t _chain, ZREF _soundRef)
    {
        return m_AllocRef.AddToChain(_chain, _soundRef);
    }

    void ZDllSound::FreeRefChain(uint32_t _chain)
    {
        m_AllocRef.FreeChain(_chain);
    }

    // PC 0x4C8320: destroy slave sounds before releasing their links.
    void ZDllSound::DeleteRefChain(uint32_t _chain)
    {
        if (m_AllocRef.IsEmpty())
            return;
        uint32_t current = _chain;
        while (auto* link = m_AllocRef.GetLink(current))
        {
            const ZREF reference = link->m_rRef;
            current = link->m_lNext;
            ZSoundObject::DestroyAndRelease(SRefToPtr(reference));
        }
        FreeRefChain(_chain);
    }

    // PC 0x5A5920 -> 0x5A5520: remove membership and saturate the signed channel count at zero.
    bool ZDllSound::ReleaseGroupChannel(SSoundGroup& group, ZREF reference)
    {
        if (!group.m_bUseMaxChannelsPlaying || group.m_Actives.m_lEntryCount == 0)
            return false;
        const size_t count = group.m_Actives.m_lEntryCount;
        const size_t offset = group.m_Actives.m_lEntryOffset;
        ZASSERT(m_pPackedData != nullptr);
        ZASSERT(offset <= m_lPackedDataSize && count * sizeof(uint32_t) <= m_lPackedDataSize - offset);
        // This is a serialized bank offset, not a guessed C++ field offset.
        auto* entries = reinterpret_cast<uint32_t*>(m_pPackedData + offset);
        for (size_t i = 0; i < count; ++i)
        {
            if (entries[i] != reference)
                continue;
            // PC 0x5A5520 copies count-index-1 BYTES, not uint32 elements. Preserve that behavior.
            if (i + 1 < count)
                std::memmove(&entries[i], &entries[i + 1], count - i - 1);
            --group.m_Actives.m_lEntryCount;
            --group.m_lChannelsPlaying;
            if (group.m_lChannelsPlaying < 0)
                group.m_lChannelsPlaying = 0;
            return true;
        }
        return false;
    }

    // PC 0x4FA480 reads the bank-info offset at the start of the installed bank.
    SSoundGroup* ZDllSound::GetDefaultGroup()
    {
        const auto infoOffset = *reinterpret_cast<const uint32_t*>(m_pPackedData);
        const auto* info = reinterpret_cast<const SSoundDataInfo*>(m_pPackedData + infoOffset);
        return static_cast<SSoundGroup*>(GetPackedObject(info->m_DefaultGroup));
    }

    // PC 0x5A5640, including the native capacity/preemption/crossfade policy.
    bool ZDllSound::RegisterGroupSound(SSoundGroup& group, ZSoundObject& object)
    {
        if (!group.m_bUseMaxChannelsPlaying)
            return true;
        auto* entries = reinterpret_cast<ZREF*>(m_pPackedData + group.m_Actives.m_lEntryOffset);
        const ZREF reference = SPtrToRef(&object);
        for (uint8_t i = 0; i < group.m_Actives.m_lEntryCount; ++i)
        {
            if (entries[i] == reference)
                return false;
        }
        if (group.m_lChannelsPlaying + 1 <= group.m_Values.m_lMaxChannels)
        {
            if (group.m_Actives.m_lEntryCount < group.m_Actives.m_lEntryCapacity)
            {
                entries[group.m_Actives.m_lEntryCount++] = reference;
                ++group.m_lChannelsPlaying;
            }
            return true;
        }

        auto* candidate = SRefToPtr(group.m_Actives.m_lEntryCount ? entries[0] : 0);
        ZREF staleReference = 0;
        for (uint8_t i = 0; i < group.m_Actives.m_lEntryCount; ++i)
        {
            auto* active = SRefToPtr(entries[i]);
            if (!active)
            {
                candidate = nullptr;
                staleReference = entries[i];
                break;
            }
            if (!candidate || active->m_fPrio < candidate->m_fPrio || !candidate->IsPlaying())
                candidate = active;
        }
        if (!candidate)
        {
            if (!staleReference)
                return false;
            for (uint8_t i = 0; i < group.m_Actives.m_lEntryCount; ++i)
            {
                if (entries[i] == staleReference)
                {
                    entries[i] = reference;
                    return true;
                }
            }
            return false;
        }

        ZREF candidateRef = SPtrToRef(candidate);
        if (object.m_fPrio <= candidate->m_fPrio && candidate->IsPlaying())
        {
            if (!(candidate->m_lSoundFlags & 0x100000u) || !group.m_bUseFade)
            {
                if (object.HasAutoDelete() && !object.IsLooping())
                    ZSoundObject::DestroyAndRelease(&object);
                else
                {
                    // PC 0x5A5810 calls the Stop wrapper (0x4FA5D0), including play-list removal.
                    object.Stop();
                    RemovePlayBuffer(object.m_lKey);
                }
                return false;
            }
            if (group.m_bCrossFade)
                object.SetFadeIn(1.0f, 0.0f, 1.0f);
            else
                object.SetFadeIn(0.9f, 1.0f, 1.0f);
        }
        else if (group.m_bUseFade)
        {
            if (group.m_bCrossFade)
            {
                candidate->SetFadeOut(3.2f, 0.0f, 0.0f);
                object.SetFadeIn(2.0f, 0.0f, 1.0f);
            }
            else
            {
                candidate->SetFadeOut(1.2f, 0.0f, 0.0f);
                object.SetFadeIn(1.3f, 2.0f, 1.0f);
            }
        }
        else if (candidate->HasAutoDelete() && !candidate->IsLooping())
        {
            ZSoundObject::DestroyAndRelease(candidate);
            // PC reads SPtrToRef after pool release; FreeObject has cleared the key by then.
            candidateRef = 0;
        }
        else
        {
            candidate->Stop();
            RemovePlayBuffer(candidate->m_lKey);
        }

        // Stop/destruction may have changed the list. PC ignores ReplaceEntry's result here.
        for (uint8_t i = 0; i < group.m_Actives.m_lEntryCount; ++i)
        {
            if (entries[i] == candidateRef)
            {
                entries[i] = reference;
                break;
            }
        }
        return true;
    }

    void ZDllSound::EnableMultiListeners(bool _enabled)
    {
        m_bMultiListeners = _enabled;
    }

    bool ZDllSound::ListenerEnable(int _index, ZREF _directionRef, ZREF _positionRef)
    {
        if (_index == 4)
            return false;
        m_Listeners[_index].m_rDirObj = _directionRef;
        m_Listeners[_index].m_rPosObj = _positionRef;
        m_Listeners[_index].m_bActive = true;
        return true;
    }

    bool ZDllSound::ListenerDisable(int _index)
    {
        if (_index >= 4)
            return false;
        m_Listeners[_index].m_bActive = false;
        return true;
    }

    void ZDllSound::EnableDiscWarning(bool _enabled)
    {
        m_bEnableDiscWarning = _enabled;
    }

    bool ZDllSound::IsPaused()
    {
        return m_bPaused;
    }

    void ZDllSound::SetMusicController(ZMusicControllerBase* _controller)
    {
        m_pMusicController = _controller;
    }

    ZMusicControllerBase* ZDllSound::GetMusicController()
    {
        return m_pMusicController;
    }

    ZSoundGraph* ZDllSound::GetGraph()
    {
        return m_pSoundGraph;
    }

    ZAudioTypeBase::ZPackedBase* ZDllSound::GetPackedObject(int _index)
    {
        if (_index <= 0 || !m_pPackedData ||
            static_cast<uint32_t>(_index) + sizeof(ZAudioTypeBase::ZPackedBase) > m_lPackedDataSize)
            return nullptr;
        auto* packed = reinterpret_cast<ZAudioTypeBase::ZPackedBase*>(m_pPackedData + _index);
        return packed->m_Type <= ZAudioTypes::Layered ? packed : nullptr;
    }

    SWave* ZDllSound::GetWave(ZAudioTypeBase::ZPackedBase* _packed)
    {
        if (!_packed || _packed->m_Type != ZAudioTypes::Sound)
            return nullptr;
        return static_cast<SWave*>(GetPackedObject(_packed->GetAs<SSound>().m_lWaveOffset));
    }

    float ZDllSound::GetWaveDuration(SWave* _wave)
    {
        return _wave ? _wave->m_fDuration : 0.0f;
    }

    float ZDllSound::GetPitchChange(int _pitch)
    {
        return _pitch >= 0 ? _pitch * 0.00083333335f + 1.0f : 1.0f / (_pitch * -0.00083333335f + 1.0f);
    }

    void ZDllSound::Init()
    { /* TODO: Finish me */
    }
    void ZDllSound::PushScene(const char* pszScene)
    {
        m_AllocRef.Initialize();
        m_sCurrentScene = MYSTR(pszScene);
        // PC 0x4C9D30 clears the updater event records before object-manager initialization.
        SoundObject::ZUpdaterRegistry::Instance().Clear();
        m_ObjectManager.Initialize();

        if (char* pResults = GetSynthCmdArray())
        {
            auto* pEnd = reinterpret_cast<SSynthCmdBase*>(pResults);
            pEnd->m_lType = 0x10000;
            pEnd->m_lSize = sizeof(SSynthCmdBase);
        }

        if (!m_bSoundInitialized)
            return;

        SendSynthCmd(0x80);
        InstallWavesWait();
    }
    void ZDllSound::PopScene()
    {
        m_ObjectManager.PopScene();
        // PC 0x4C7F90 dispatches Reset after pool teardown, before the synth gate.
        Reset();
        m_pCameraListener = nullptr;

        if (!m_bSoundInitialized)
            return;

        // Stop synth voices before scene storage is released (PC 0x4C7F90).
        SendSynthCmd(0x81);
        InstallWavesWait();
    }
    void ZDllSound::AllocSequenceStart()
    { /* TODO: Finish me */
    }
    void ZDllSound::AllocSequenceEnd()
    { /* TODO: Finish me */
    }
    void ZDllSound::InsertStart()
    { /* TODO: Finish me */
    }
    void ZDllSound::InsertEnd()
    { /* TODO: Finish me */
    }
    void ZDllSound::CrashFree()
    { /* TODO: Finish me */
    }
    void ZDllSound::PrintStatus()
    { /* TODO: Finish me */
    }
    void ZDllSound::Initialize()
    {
        m_bClosing = false;
        if (auto* configuration = g_pSysInterface->GetConfiguration())
            m_eListenerMode = static_cast<EListenerMode>(configuration->GetGenericInt("ListenerMode", 3));
        m_bSoundInitialized = InstallSynthesizer();
    }
    void ZDllSound::Init2()
    { /* TODO: Finish me */
    }
    uint32_t ZDllSound::GetMapping(uint32_t _first, uint32_t _second)
    {
        // PC 0x4C8130: the bank begins with the offset of its information record.
        if (!m_pPackedData)
            return 0;
        const uint32_t infoOffset = *reinterpret_cast<const uint32_t*>(m_pPackedData);
        const auto* info = reinterpret_cast<const SSoundDataInfo*>(m_pPackedData + infoOffset);
        if (info->m_lMappingMatrix == 0)
            return 0;

        const auto* first = GetPackedObject(static_cast<int>(_first));
        const auto* second = GetPackedObject(static_cast<int>(_second));
        if (!first || !second)
            return 0;

        const auto materialIndex = [](const ZAudioTypeBase::ZPackedBase* packed) -> uint32_t
        {
            if (packed->m_Type == ZAudioTypes::ObjectProperty)
                return packed->GetAs<SObjectProperty>().m_lMaterialId;
            if (packed->m_Type == ZAudioTypes::SurfaceProperty)
                return packed->GetAs<SSurfaceProperty>().m_lMaterialId;
            return 0;
        };
        const uint32_t firstIndex = materialIndex(first) - 1u;
        const uint32_t secondIndex = materialIndex(second) - 1u;

        // PC adds these serialized uint32s to obtain the matrix width.
        // Both offsets are beyond the verified 0xC info prefix, not fields of an invented full layout.
        const char* infoBytes = reinterpret_cast<const char*>(info);
        const uint32_t width = *reinterpret_cast<const uint32_t*>(infoBytes + 0x54)
            + *reinterpret_cast<const uint32_t*>(infoBytes + 0x58);
        const uint32_t index = firstIndex >= secondIndex
            ? firstIndex + secondIndex * width : secondIndex + firstIndex * width;
        const auto* matrix = reinterpret_cast<const uint32_t*>(m_pPackedData + info->m_lMappingMatrix);
        const uint32_t result = matrix[index];
        if (ZSysInterface::GetOption("PrintSoundMapping", nullptr))
            GetPackedObject(static_cast<int>(result));
        return result;
    }
    void ZDllSound::AdjustExit(ZROOM*, int, float)
    { /* TODO: Finish me */
    }
    SExit* ZDllSound::GetExit(uint32_t)
    { /* TODO: Finish me */
        return nullptr;
    }
    void ZDllSound::RegisterAudioEvents(SAudioEvent*, SAudioEventNoiseLevel*)
    { /* TODO: Finish me */
    }
    void ZDllSound::ActorRegister(ZGEOM*)
    { /* TODO: Finish me */
    }
    void ZDllSound::ActorRemove(ZGEOM*)
    { /* TODO: Finish me */
    }
    void ZDllSound::DispatchSoundEvents()
    { /* TODO: Finish me */
    }
    char* ZDllSound::TEMPCALCSOUNDGRAPH(uint32_t*)
    { /* TODO: Finish me */
        return nullptr;
    }
    void ZDllSound::GroupSounds(REFTAB* sounds)
    {
        // PC0x4C7470.
        uint32_t group = 0;
        if (!sounds) return;
        RefRun run;
        sounds->RunInitNxtRef(&run);
        for (auto reference = sounds->RunNxtRef(&run); run; reference = sounds->RunNxtRef(&run))
        {
            if (auto* sound = g_pSysInterface->m_pEngineData->SRefToPtr(reference))
            {
                sound->m_lSoundFlags |= 0x800000u;
                group = AddToRefChain(group, reference);
                sound->m_lChainIdxGroup = group;
            }
        }
    }

    void ZDllSound::SetDefaultEnv(ZREF)
    { /* TODO: Finish me */
    }
    void ZDllSound::SetTemporaryEnv(ZREF)
    { /* TODO: Finish me */
    }
    void ZDllSound::MuteAllWaves(float)
    { /* TODO: Finish me */
    }
    bool ZDllSound::AddEvent(ZGROUP*, float*, int, uint32_t, uint32_t, uint32_t)
    { /* TODO: Finish me */
        return false;
    }
    bool ZDllSound::IsListenerFreeCam(ZGEOM* listener)
    {
        // VERIFIED WITH PC AT 0x4C85F0
        return listener && (listener->GetObjectId() & ZCAMERA::m_Mask) == ZCAMERA::m_Id
            && (static_cast<ZCAMERA*>(listener)->CameraCon & 0x2000000) != 0;
    }
    void ZDllSound::InitSoundPack()
    {
        // PC primary vtable +0xDC: ZDllSound 0x7669B0 and Wintel 0x7683E8 both target empty 0x4715C0.
        // Group calculated values are updated through audio user options, not this hook.
    }
    void ZDllSound::InitSoundPackPS2()
    { /* TODO: Finish me */
    }
    void ZDllSound::InitSoundPackXBox()
    { /* TODO: Finish me */
    }
    void ZDllSound::InitSoundPackGC()
    { /* TODO: Finish me */
    }
    void ZDllSound::InitSoundPackXenon()
    { /* TODO: Finish me */
    }
    bool ZDllSound::IsPlayingMono(ZREF)
    { /* TODO: Finish me */
        return false;
    }
    void ZDllSound::SetMasterVolume(int)
    { /* TODO: Finish me */
    }
    ZSoundObject* ZDllSound::AddSound(int _soundIndex, ZGEOM* _owner, float* _direction, float* _position)
    {
        if (!_soundIndex || !GetPackedObject(_soundIndex))
            return nullptr;
        ZSoundObject* object = AllocateObject();
        if (!object)
            return nullptr;
        object->SetOrigSoundIdx(_soundIndex);
        // PC 0x4C5D00 stores the owner at 0x74; 0x70 belongs to an owned ZSNDOBJ proxy.
        ZGEOM* parent = _owner != nullptr ? _owner :
            (g_pSysInterface->m_pEngineData ? g_pSysInterface->m_pEngineData->m_pRoot : nullptr);
        object->m_rParent = parent != nullptr ? parent->GetRef() : 0;
        object->SetMinDistance(100.0f);
        object->m_fMinDistFactor = 1.0f;
        if (_position)
            object->m_vLocalPos = {_position[0], _position[1], _position[2]};
        if (_direction)
            object->m_vLocalOrient = {_direction[0], _direction[1], _direction[2]};
        const ZREF reference = object->m_lKey;
        if (!object->Start())
        {
            // Group admission may already have released an auto-delete source.
            if (auto* retained = SRefToPtr(reference))
                ZSoundObject::DestroyAndRelease(retained);
            return nullptr;
        }
        return object;
    }
    // PC resolver 0x73B3E0 and dispatcher 0x4C5B90.
    static ZMessageResolver s_msgSoundNotifyStopped{"MSG_SOUNDNOTIFYSTOPPED"};

    void ZDllSound::NotifyStopped(ZREF chain, SSndMsg* message)
    {
        if (m_AllocRef.IsEmpty())
            return;
        while (auto* link = m_AllocRef.GetLink(chain))
        {
            const ZREF reference = link->m_rRef;
            chain = link->m_lNext;
            if (auto* target = ZGEOM::RefToPtr(reference))
            {
                ZASSERT(s_msgSoundNotifyStopped);
                target->SendCommand(static_cast<ZMSGID>(s_msgSoundNotifyStopped), message, nullptr);
            }
        }
    }
    void ZDllSound::NotifyStarted(ZREF, SSourceStarted*)
    { /* TODO: Finish me */
    }
    void ZDllSound::GetRefChainObjects(uint32_t, REFTAB32*)
    { /* TODO: Finish me */
    }
    // PC 0x4C57C0. The second parameter gates whether the pause state is changed at all.
    void ZDllSound::Pause(bool pause, bool mute)
    {
        if (!mute || m_bPaused == pause)
            return;
        m_bPaused = pause;
        if (pause)
        {
            m_fPauseTime = g_pSysInterface->m_fRealTime;
            RefRun run;
            m_RefTabB.RunInitNxtRef(&run);
            for (ZREF ref = m_RefTabB.RunNxtRef(&run); run; ref = m_RefTabB.RunNxtRef(&run))
            {
                if (auto* object = SRefToPtr(ref); object != nullptr && object->IsPlaying())
                    object->m_lSoundFlags |= 0x40u;
            }
        }
        else
        {
            m_fPauseTime.secs = g_pSysInterface->m_fRealTime.secs - m_fPauseTime.secs;
            m_ObjectManager.CorrectDelayValue(static_cast<float>(m_fPauseTime.secs) * 0.0009765625f);
            RefRun run;
            m_RefTabB.RunInitNxtRef(&run);
            for (ZREF ref = m_RefTabB.RunNxtRef(&run); run; ref = m_RefTabB.RunNxtRef(&run))
            {
                if (auto* object = SRefToPtr(ref); object != nullptr && (object->m_lSoundFlags & 0x40u) != 0)
                {
                    object->m_lSoundFlags &= ~0x40u;
                    object->m_fCreateTime.secs += m_fPauseTime.secs;
                }
            }
        }
    }
    void ZDllSound::DrawSources(ZDrawDebugRender* _renderer)
    {
        if (!_renderer || !m_ObjectManager.GetNumAllocated())
            return;

        // PS2 0x1D4B64: visualize every active 3D source — inner/outer cones,
        // a min-distance sphere for full-circle sources and an orientation
        // arrow, colored by the calculated volume.
        const int lNumObjects = m_ObjectManager.GetNumAllocated();
        for (int i = 0; i < lNumObjects; ++i)
        {
            ZSoundObject* pObject = m_ObjectManager.GetObject(i);
            if (!pObject || pObject->GetSourceType() != ZSoundObject::SOURCE_3D)
                continue;

            // PS2 CheckCon(0x40)/CheckCon(0x800): skip inactive/hidden sources.
            if (!(pObject->m_lSoundFlags & 0x40) || (pObject->m_lSoundFlags & 0x800))
                continue;

            float fInner = pObject->m_fInnerConeAngle * 0.0087266453f; // deg -> rad
            float fOuter = pObject->m_fOuterConeAngle * 0.0087266453f;
            if (fInner == 0.0f)
                fInner = 3.1415927f;
            if (fOuter == 0.0f)
                fOuter = 3.1415927f;

            // PS2 GetCalculatedVolume: clamp(abs volume * attenuation, 0, 100).
            const float fVolume = std::clamp(
                static_cast<float>(pObject->m_iVolume) * pObject->GetCalculatedVolumeAttenuation(),
                0.0f, 100.0f);

            const float fRed = std::min(fVolume * 1.26f + 130.0f, 255.0f);
            const float fGreen = std::max(256.0f - fVolume * 1.5f, 0.0f);
            const uint32_t lConeColor = 0xFF000000u
                | (static_cast<uint32_t>(fRed) << 16)
                | (static_cast<uint32_t>(fGreen) << 8)
                | static_cast<uint32_t>(125.0f);
            const uint32_t lArrowColor = 0xFF000000u
                | (125u << 16)
                | (static_cast<uint32_t>(fGreen) << 8)
                | static_cast<uint32_t>(fRed);

            ZMat3x3 mMat;
            mreset(mMat.data);
            createmat(mMat.data, pObject->m_vOrientation.Get(), nullptr);

            const ZVector3 vPos = pObject->m_vPosition;
            const float fMinDist = pObject->GetMinDistance();

            if (fOuter < 3.1415927f)
                _renderer->DrawCappedCone(mMat, vPos, fOuter, fMinDist * 2.0f, lConeColor);

            if (fInner >= 3.1415927f)
            {
                _renderer->DrawSphere3(mMat, vPos, fMinDist, 0xFFFE6363u);
            }
            else
            {
                _renderer->DrawCappedCone(mMat, vPos, fInner, fMinDist, lConeColor);
            }

            const float vArrowSize[3] = { 50.0f, 50.0f, 50.0f };
            _renderer->DrawArrow(mMat, vPos, vArrowSize, lArrowColor);
        }
    }
    float ZDllSound::GetWaveDuration(int _soundIndex)
    {
        auto* packed = GetPackedObject(_soundIndex);
        if (!packed)
            return 0.0f;
        if (packed->m_Type == ZAudioTypes::Sound)
            packed = GetPackedObject(packed->GetAs<SSound>().m_lWaveOffset);
        else if (packed->m_Type != ZAudioTypes::Wave)
            return 0.0f;
        return packed && packed->m_Type == ZAudioTypes::Wave ? GetWaveDuration(static_cast<SWave*>(packed)) : 0.0f;
    }
    void ZDllSound::CalculateSoundGraph()
    { /* TODO: Finish me */
    }
    char* ZDllSound::GetSoundGraph(uint32_t*)
    { /* TODO: Finish me */
        return nullptr;
    }
    char* ZDllSound::GetRemapTable(uint32_t*)
    { /* TODO: Finish me */
        return nullptr;
    }
    void ZDllSound::Reset()
    {
        // PC 0x4C9E90: SREFs are scene-local and can be reused by the next pool.
        m_eListenerMode = LISTENER_MODE_DEFAULT;
        m_RefTabB.Clear();
        m_RefTabA.Clear();
        SoundObject::ZUpdaterRegistry::Instance().Clear();
        EnableMultiListeners(false);
        for (auto& listener : m_Listeners)
            listener.m_bActive = false;
        SetDefaultCameraListener();
        m_pPlayerListener = nullptr;
        m_bPaused = false;
    }
    void ZDllSound::SetAllVolumes(float)
    { /* TODO: Finish me */
    }
    int32_t ZDllSound::IsDVDReady()
    { /* TODO: Finish me */
        return 0;
    }
    void ZDllSound::SendDVDReadyRequest()
    { /* TODO: Finish me */
    }
    void ZDllSound::SendDVDUnlockRequest()
    { /* TODO: Finish me */
    }
    bool ZDllSound::RenderFrameMulti(REFTAB32&, LINKSORTREFTAB&)
    { /* TODO: Finish me */
        return false;
    }
    int32_t ZDllSound::SetMasterPan(int)
    { /* TODO: Finish me */
        return 0;
    }
    void ZDllSound::UpdateBufferVolumes()
    { /* TODO: Finish me */
    }
    int32_t ZDllSound::CalcVolume(float)
    { /* TODO: Finish me */
        return 0;
    }
    int32_t ZDllSound::CalcVolume(float, float, float)
    { /* TODO: Finish me */
        return 0;
    }
    float ZDllSound::CalcDelayTime(float)
    { /* TODO: Finish me */
        return 0.0f;
    }
    ZGROUP* ZDllSound::ParentRoom(ZGEOM*)
    { /* TODO: Finish me */
        return nullptr;
    }
    bool ZDllSound::SetEnvironment()
    { /* TODO: Finish me */
        return false;
    }
    void ZDllSound::StopBuffers()
    { /* TODO: Finish me */
    }
    void ZDllSound::SendSynthCmd(int _command)
    {
        if (!m_bSoundInitialized)
            return;

        InstallWavesWait();
        m_pSynthCmd = m_pSynthCmdBuffer;
        auto* command = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
        command->m_lType = _command;
        command->m_lSize = sizeof(SSynthCmdBase);
        m_pSynthCmd += command->m_lSize;
        auto* end = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
        end->m_lType = 0x10000;
        end->m_lSize = sizeof(SSynthCmdBase);
        SendCmdFrameBuffer();
    }
    bool ZDllSound::SendCmdFrameBuffer()
    { /* TODO: Finish me */
        return false;
    }
    void ZDllSound::GetDeletedSounds(REFTAB32& _sources, REFTAB32& _deleted)
    {
        // PC 0x4C6A50 drains queued removals before walking the active sources.
        RefRun pending{};
        m_RefTabA.RunInitNxtRef(&pending);
        for (ZREF reference = m_RefTabA.RunNxtRef(&pending); pending;
            reference = m_RefTabA.RunNxtRef(&pending))
        {
            if (auto* object = SRefToPtr(reference))
            {
                if (object->m_eState == STATE_DELETEME)
                    ZSoundObject::DestroyAndRelease(object);
                else
                    object->m_lSoundFlags &= ~0x10000u;
            }
            _deleted.Add(reference);
            m_RefTabA.RunDelRef(&pending);
        }

        RefRun active{};
        _sources.RunInitNxtRef(&active);
        for (ZREF reference = _sources.RunNxtRef(&active); active;
            reference = _sources.RunNxtRef(&active))
        {
            auto* object = SRefToPtr(reference);
            if (!object)
            {
                _sources.RunDelRef(&active);
                _deleted.Add(reference);
                continue;
            }

            if ((object->m_lSoundFlags & 0x2000u) != 0)
            {
                const ZREF proxyReference = object->m_rGeomRef;
                object->m_lSoundFlags &= ~0x2000u;
                if (proxyReference && ZGEOM::RefToPtr(proxyReference))
                {
                    // TODO: Finish me after the PC 0x913308 sound-proxy message resolver reversed
                    // PC sends that resolved command to the proxy with both arguments null.
                }
            }

            if (!object->IsPlaying())
            {
                object->m_lSoundFlags &= ~0x8000u;
                _sources.RunDelRef(&active);
                continue;
            }

            auto* parent = object->m_rParent ? ZGEOM::RefToPtr(object->m_rParent) : nullptr;
            if (object->m_rParent != 0 && !parent)
            {
                object->m_lSoundFlags &= ~0x8000u;
                _sources.RunDelRef(&active);
                _deleted.Add(reference);
                ZSoundObject::DestroyAndRelease(object);
                continue;
            }
            if ((object->m_lSoundFlags & 0x40u) != 0)
                continue;

            const auto sourceType = object->m_eSourceType;
            if (sourceType != ZSoundObject::SOURCE_2D_PURE && sourceType != ZSoundObject::SOURCE_MUSIC
                && sourceType != ZSoundObject::SOURCE_CENTER && sourceType != ZSoundObject::SOURCE_FRONT
                && sourceType != ZSoundObject::SOURCE_BFORMAT)
            {
                if (auto* proxy = object->m_rGeomRef ? ZGEOM::RefToPtr(object->m_rGeomRef) : nullptr)
                {
                    object->m_vLocalPos = proxy->BaseGeom()->m_vPos;
                    object->m_vLocalOrient = proxy->BaseGeom()->m_mMat.ZAxis();
                }
                object->m_vPosition = object->m_vLocalPos;
                object->m_vOrientation = object->m_vLocalOrient;
                if ((object->m_lSoundFlags & 0x200u) != 0)
                {
                    vmmul(object->m_vPosition.Get(), object->m_vLocalPos.Get(), m_ListenerMatrix.data);
                    object->m_vPosition += m_ListenerPosition;
                    vmmul(object->m_vOrientation.Get(), object->m_vLocalOrient.Get(), m_ListenerMatrix.data);
                }
                else if (parent)
                {
                    parent->GetRootPoint(object->m_vPosition);
                    parent->GetRootVect(object->m_vOrientation);
                }
            }

            if ((object->m_lSoundFlags & 0x800u) != 0
                || (object->IsLooping() && (object->m_lSoundFlags & 0x400000u) == 0))
                continue;

            const int32_t now = g_pSysInterface->m_fRealTime.secs;
            const int64_t delayTicks = static_cast<int64_t>(object->m_fDelay * 1024.0);
            const int32_t start = static_cast<int32_t>(
                static_cast<uint32_t>(object->m_fCreateTime.secs) + static_cast<uint32_t>(delayTicks));
            if (now < start)
                continue;

            // PC subtracts seconds first, then rescales the remaining lifetime for a pitch change.
            const float remaining = object->m_fTimeLeft - g_pSysInterface->m_fRealTimeDelta;
            double timeLeft = static_cast<double>(remaining) / GetPitchChange(object->m_lDeltaPitch);
            if (timeLeft < 0.0)
                timeLeft = 0.0;
            object->m_fTimeLeft = static_cast<float>(timeLeft);
            object->m_lDeltaPitch = 0;
            const int32_t elapsedTicks = static_cast<int32_t>(static_cast<uint32_t>(now)
                - static_cast<uint32_t>(delayTicks) - static_cast<uint32_t>(object->m_fCreateTime.secs));
            const double elapsed = elapsedTicks * (1.0 / 1024.0);
            if (elapsed >= elapsed + timeLeft)
            {
                object->m_lSoundFlags &= ~0xC000u;
                object->m_eState = STATE_IDLE;
                if (object->HasAutoDelete())
                    ZSoundObject::DestroyAndRelease(object);
                else
                    object->m_fStartOffset = 0.0f;
                _sources.RunDelRef(&active);
                _deleted.Add(reference);
                continue;
            }
            if (object->m_eState == STATE_DEPRICATED)
                _deleted.Add(reference);
        }
    }
    void ZDllSound::AddFilterChainCommands()
    {
        if (!m_pSoundGraph)
            return;

        auto* reset = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
        reset->m_lType = 0x30;
        reset->m_lSize = sizeof(SSynthCmdBase);
        m_pSynthCmd += reset->m_lSize;

        for (int i = 0; i < m_pSoundGraph->m_lNumPathes; ++i)
        {
            const SPath& path = m_pSoundGraph->m_Pathes[i];
            auto* begin = reinterpret_cast<SCmdChainBegin*>(m_pSynthCmd);
            begin->m_lType = 0x41;
            begin->m_lSize = sizeof(SCmdChainBegin);
            begin->m_bCreate = path.m_bNew;
            begin->m_lRemapIdx = path.m_lRemapIdx;
            m_pSynthCmd += begin->m_lSize;

            for (int filterIndex = 0; filterIndex < path.m_lNumConnections; ++filterIndex)
            {
                const SFilter& filter = path.m_Filters[filterIndex];
                if (filter.m_lType == 1 && filter.m_lIdx < m_pSoundGraph->m_lNumExits)
                {
                    auto* command = reinterpret_cast<SCmdOcclusionWintel*>(m_pSynthCmd);
                    command->m_lType = 0x42;
                    command->m_lSize = sizeof(SCmdOcclusionWintel);
                    command->m_lNextFilter = 0;
                    command->m_fOpenness = m_pSoundGraph->m_pExits[filter.m_lIdx].m_fOpenness;
                    command->m_lExclusion = 0;
                    m_pSynthCmd += command->m_lSize;
                }
                else if (filter.m_lType == 2 && filter.m_lIdx)
                {
                    auto* command = reinterpret_cast<SSynthFilterBase*>(m_pSynthCmd);
                    command->m_lType = 0x70;
                    command->m_lSize = 0x7C;
                    command->m_lNextFilter = 0;
                    std::memcpy(m_pSynthCmd + 12,
                        reinterpret_cast<const void*>(filter.m_lIdx),
                        sizeof(ZWintelRoomReverb));
                    m_pSynthCmd += command->m_lSize;
                }
                else if (filter.m_lType == 3)
                {
                    auto* command = reinterpret_cast<SSynthFilterBase*>(m_pSynthCmd);
                    command->m_lType = 0x71;
                    command->m_lSize = sizeof(SSynthFilterBase);
                    command->m_lNextFilter = 0;
                    m_pSynthCmd += command->m_lSize;
                }
                else if (filter.m_lType == 5)
                {
                    // TODO: Finish this place after ZSoundGraph environment morph will be reversed
                }
            }

            auto* end = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
            end->m_lType = 0x40;
            end->m_lSize = sizeof(SSynthCmdBase);
            m_pSynthCmd += end->m_lSize;
        }

        auto* finish = reinterpret_cast<SSynthCmdBase*>(m_pSynthCmd);
        finish->m_lType = 0x31;
        finish->m_lSize = sizeof(SSynthCmdBase);
        m_pSynthCmd += finish->m_lSize;
    }
    char* ZDllSound::GetSynthCmdArray()
    { /* TODO: Finish me */
        return nullptr;
    }
    void ZDllSound::ProcessSynthCmdArray()
    { /* TODO: Finish me */
    }
    bool ZDllSound::ProcessSynthCmd(const char*)
    { /* TODO: Finish me */
        return false;
    }
    void ZDllSound::ResetSynthReady()
    { /* TODO: Finish me */
    }
    void ZDllSound::SignalSoundEngineReady()
    { /* TODO: Finish me */
    }
    bool ZDllSound::FrameReady()
    { /* TODO: Finish me */
        return false;
    }
}
