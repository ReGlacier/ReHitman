#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Audio/ZSoundObjectControllers.h>
#include <Glacier/Audio/ZGroupControlledUpdater.h>
#include <cstring>
#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>



namespace Glacier
{
    ZSoundObject::ZSoundObject()
        : m_pControllers(nullptr)
        , m_vBFormat{}
        , m_vLocalPos{}
        , m_vLocalOrient{}
        , m_vPosition{}
        , m_vOrientation{0.0f, 0.0f, 1.0f}
        , m_pPoseData(nullptr)
        , m_pGroup(nullptr)
        , m_rGeomRef(0)
        , m_rParent(0)
        , m_rMaster(0)
        , m_lKey(0)
        , m_lActiveSlaves(0)
        , m_lSoundFlags(0)
        , m_lDeltaPitch(0)
        , m_lPitch(0)
        , m_lPan(0)
        , m_rSound(0)
        , m_lOrigSound(0)
        , m_fFadeStartTime(0.0f)
        , m_fFadeInterval(0.0f)
        , m_fFadeDestination(0.0f)
        , m_fCreateTime()
        , m_fTimeLeft(0.0f)
        , m_fLatency(0.0f)
        , m_fDelay(0.0f)
        , m_fStartOffset(0.0f)
        , m_lCurrentSeqIndex(0)
        , m_fPrio(0.0f)
        , m_lChainIdxGroup(0)
        , m_eSourceType(SOURCE_3D)
        , m_eState(STATE_IDLE)
        , m_dwPriority(2)
        , m_lNumPathes(0)
    {
    }

    ZSoundObject::~ZSoundObject()
    {
        // PC 0x4FABE0 stops before clearing controllers and finalizing.
        Stop();
        if (m_pControllers)
            m_pControllers->Clear();
        Finalize();
        // PC 0x4FABE0 performs raw heap deallocation of the owned hook buffers, not of this pool slot.
        for (uint32_t i = 0; i < m_HookStorage.Count(); ++i)
            ZUniMemory::Free(*m_HookStorage.Get(i));
        m_HookStorage.Clear();
    }

    void ZSoundObject::DestroyAndRelease(ZSoundObject* object)
    {
        if (object == nullptr)
            return;

        // PC 0x4F95B0 dispatches DeleteSoundPtr, whose PC 0x4C9B70 forwards the key to DeleteSnd.
        // Save the key before ending the object lifetime instead of reading it from a destroyed object.
        const ZREF reference = object->m_lKey;
        object->~ZSoundObject();
        if (auto* soundDll = g_pSysInterface ? g_pSysInterface->GetSoundDll() : nullptr)
            soundDll->DeleteSnd(reference);
    }

    void ZSoundObject::Initalize()
    {
        m_fVolumeAttenuation[0] = 1.0f;
        m_fVolumeAttenuation[1] = 1.0f;
        m_fVolumeDistance = 1.0f;
        m_fInnerConeAngle = 360.0f;
        m_fOuterConeAngle = 360.0f;
        m_lSoundFlags = (m_lSoundFlags & ~0x36u) | 0x26;
        m_lChainIdxCanPlayIn = 0;
        m_lChainIdxDontPlayIn = 0;
        m_lChainIdxNotifyTab = 0;
        m_lChainIdxSlaves = 0;
        m_lChainIdxGroup = 0;
        m_pGroup = nullptr;
        m_fFadeStartTime = 0.0f;
        m_fFadeInterval = 0.0f;
        m_fFadeDestination = 0.0f;
        m_fDelay = 0.0f;
        m_fPrio = 0.0f;
        m_rGeomRef = 0;
        m_iVolume = 100;
        m_lLoops = 0;
        m_OuterConeVolume = 0;
        m_fLPCutOffFreq = 0.0f;
        m_lPan = 0;
        m_eSourceType = SOURCE_3D;
        m_fStartOffset = 0.0f;
        m_lDeltaPitch = -m_lPitch;
        m_lPitch = 0;
    }

    // PC 0x4F9690 is not a no-op. Only missing/closing DLL suppresses finalization.
    void ZSoundObject::Finalize()
    {
        auto* soundDll = g_pSysInterface ? g_pSysInterface->GetSoundDll() : nullptr;
        if (soundDll == nullptr || soundDll->Closing())
            return;

        if (m_rGeomRef != 0)
        {
            if (auto* geom = ZGEOM::RefToPtr(m_rGeomRef))
            {
                auto* proxy = static_cast<ZSNDOBJ*>(geom);
                proxy->m_rZSoundRef = 0;
                proxy->Delete();
            }
        }
        if (m_rMaster != 0)
        {
            if (auto* master = soundDll->SRefToPtr(m_rMaster))
            {
                // PC decrements only the byte at 0x80; preserve the remaining storage bits.
                master->m_lActiveSlaves = (master->m_lActiveSlaves & ~0xFFu)
                    | ((master->m_lActiveSlaves - 1u) & 0xFFu);
            }
        }
        if (m_lChainIdxNotifyTab != 0 && m_rSound != 0)
        {
            SSndMsg message{soundDll->SPtrToRef(this), static_cast<uint32_t>(m_rSound), m_fTimeLeft >= 0.1f};
            soundDll->NotifyStopped(m_lChainIdxNotifyTab, &message);
        }
        if (m_lChainIdxNotifyTab != 0)
            soundDll->FreeRefChain(m_lChainIdxNotifyTab);
        if (m_lChainIdxCanPlayIn != 0)
            soundDll->FreeRefChain(m_lChainIdxCanPlayIn);
        if (m_lChainIdxDontPlayIn != 0)
            soundDll->FreeRefChain(m_lChainIdxDontPlayIn);
        if (m_lChainIdxNotifyStarted != 0)
            soundDll->FreeRefChain(m_lChainIdxNotifyStarted);
        if (m_lChainIdxSlaves != 0)
            soundDll->DeleteRefChain(m_lChainIdxSlaves);

        auto& allocator = static_cast<ZDllSound*>(soundDll)->m_AllocRef;
        uint32_t rebuilt = 0;
        uint32_t current = m_lChainIdxGroup;
        while (auto* link = allocator.GetLink(current))
        {
            const ZREF reference = link->m_rRef;
            current = link->m_lNext;
            if (reference == 0 || reference == m_lKey)
                continue;
            rebuilt = soundDll->AddToRefChain(rebuilt, reference);
            if (auto* member = soundDll->SRefToPtr(reference))
                member->m_lChainIdxGroup = rebuilt;
        }
        if (m_lChainIdxGroup != 0)
            soundDll->FreeRefChain(m_lChainIdxGroup);
        m_lChainIdxNotifyTab = 0;
        m_lChainIdxCanPlayIn = 0;
        m_lChainIdxDontPlayIn = 0;
        m_lChainIdxNotifyStarted = 0;
        m_lChainIdxSlaves = 0;
        m_lChainIdxGroup = 0;
    }

    // PC 0x4C7CA0 returns percentage volume for priority and synth commands, not unit gain.
    float ZSoundObject::GetCalculatedVolumeAttenuation() const
    {
        float volume = m_fVolumeAttenuation[1] * m_fVolumeAttenuation[0];
        if (m_pGroup)
            volume *= m_pGroup->m_CalculatedValues.m_fVolumeAttenuation;
        volume *= static_cast<float>(m_iVolume);
        return volume > 100.0f ? 100.0f : (volume < 0.0f ? 0.0f : volume);
    }

    // PC 0x4C51E0 stores distances in engine units and derives the maximum from volume.
    void ZSoundObject::SetMinDistance(float _distance)
    {
        if (m_iVolume != 0)
        {
            m_fMinDist = _distance * 100.0f;
            m_fMaxDist = static_cast<float>(m_iVolume) * m_fMinDist * 5.1200657f;
        }
        else
        {
            m_fMinDist = 1.0f;
            m_fMaxDist = 2.0f;
        }
    }

    // PC 0x4F9D40 clears on reset, then skips owners already represented in the controller list.
    void ZSoundObject::SetupControllers(ZAudioTypeBase::ZPackedBase& packed, bool reset)
    {
        if (!m_pControllers)
            return;
        if (reset)
            m_pControllers->Clear();
        if (packed.m_lControllerCount == 0 || m_pControllers->Exists(packed))
            return;

        auto* soundDll = g_pSysInterface ? g_pSysInterface->GetSoundDll() : nullptr;
        auto* dll = static_cast<ZDllSound*>(soundDll);
        if (!dll || !dll->m_pPackedData)
            return;

        // PC 0x5A52A0 resolves the table offset, then resolves each bank-relative DWORD entry.
        const uint32_t tableOffset = packed.m_lControllerOffset;
        if (tableOffset == 0 || tableOffset > dll->m_lPackedDataSize
            || packed.m_lControllerCount > (dll->m_lPackedDataSize - tableOffset) / sizeof(uint32_t))
            return;

        for (uint32_t i = 0; i < packed.m_lControllerCount; ++i)
        {
            uint32_t offset;
            memcpy(&offset, dll->m_pPackedData + tableOffset + i * sizeof(offset), sizeof(offset));
            if (offset == 0 || offset > dll->m_lPackedDataSize
                || sizeof(int32_t) > dll->m_lPackedDataSize - offset)
                break;

            int32_t type;
            memcpy(&type, dll->m_pPackedData + offset, sizeof(type));
            if (type <= 0 || type >= 33)
                break;
            if (type == SoundObject::ZGroupControlledUpdater::Type
                && sizeof(SoundObject::ZGroupControlledUpdater::ZPacked) > dll->m_lPackedDataSize - offset)
                break;

            SoundObject::ZUpdater::ZValues values{&packed,
                reinterpret_cast<ZPackedAudioController*>(dll->m_pPackedData + offset), this};
            auto* updater = SoundObject::CreateSupportedControllerUpdater(type, values);
            if (updater && updater->m_Type == type)
                m_pControllers->Add(packed, updater);
            else if (updater)
                ZUniMemory::Delete(updater);
        }
    }

    // PC 0x4F9EC0 changes the selected sound without discarding original-owner controllers.
    void ZSoundObject::SetSoundIdx(int _sound)
    {
        if (m_rSound == _sound)
            return;
        m_rSound = _sound;
        if (auto* packed = g_pSysInterface->GetSoundDll()->GetPackedObject(_sound))
            SetupControllers(*packed, false);
    }

    // PC 0x4FA670 stops/removes the previous playback before replacing the original packed owner.
    void ZSoundObject::SetOrigSoundIdx(int _sound)
    {
        if (m_lOrigSound == _sound)
            return;

        Stop();
        auto* soundDll = g_pSysInterface->GetSoundDll();
        soundDll->RemovePlayBuffer(m_lKey);
        if (m_pControllers)
            m_pControllers->Clear();
        m_lOrigSound = _sound;
        m_rSound = _sound;
        if (auto* packed = soundDll->GetPackedObject(_sound))
            SetupControllers(*packed, true);
        else
        {
            Stop();
            if (m_pControllers)
                m_pControllers->Clear();
        }
    }

    // PC 0x4FA370: preserve unrelated flags, including the sticky multiple-loop flag.
    void ZSoundObject::SetupSoundProps(const SSound& sound)
    {
        SetLooping((sound.GetFlags() & 1u) != 0);
        if (sound.GetLoops() > 1)
            m_lSoundFlags |= 0x400000u;
        m_lLoops = sound.GetLoops();
        const int volume = static_cast<int8_t>(sound.GetVolume());
        m_iVolume = static_cast<int8_t>(volume > 100 ? 100 : (volume < 0 ? 0 : volume));
        m_fVolumeAttenuation[0] = 1.0f;
        SetMinDistance(sound.m_fMinDist);
        m_iMaxDistModel = sound.GetMaxDistanceModel();
        m_fMinDistFactor = 1.0f;
        m_lDeltaPitch = sound.m_lPitch - m_lPitch;
        m_lPitch = sound.m_lPitch;
        m_OuterConeVolume = static_cast<int8_t>(sound.m_OuterConeVolume);
        m_fInnerConeAngle = static_cast<float>(sound.m_InnerConeAngle);
        m_fOuterConeAngle = static_cast<float>(sound.m_OuterConeAngle);
        m_fLPCutOffFreq = static_cast<float>(sound.m_LPCutOffFreq);
        m_eSourceType = static_cast<ESourceType>(sound.GetSourceType());
    }

    // PC 0x4FB540, with packed-pointer to bank-offset conversion from 0x5A50C0.
    void ZSoundObject::ConfigureSound(const SSound* sound)
    {
        ZASSERT(sound != nullptr);
        auto* soundDll = static_cast<ZDllSound*>(g_pSysInterface->GetSoundDll());
        const int soundIndex = soundDll->m_pPackedData
            ? static_cast<int>(reinterpret_cast<const char*>(sound) - soundDll->m_pPackedData) : 0;
        SetSoundIdx(soundIndex);
        SetupSoundProps(*sound);
        m_lDeltaPitch = 0;
        m_fCreateTime = g_pSysInterface->m_fRealTime;
        int pitch = m_lPitch;
        if (m_pGroup)
            pitch = static_cast<int>(static_cast<double>(pitch) + m_pGroup->m_CalculatedValues.m_fPitch);
        const float duration = soundDll->GetWaveDuration(m_rSound) * (m_lLoops != 0 ? m_lLoops : 1);
        const float timeLeft = duration / soundDll->GetPitchChange(pitch);
        m_fTimeLeft = timeLeft >= 0.3f ? timeLeft : 0.3f;
    }

    void ZSoundObject::SetAutoDelete(bool _enabled)
    {
        m_lSoundFlags = _enabled ? m_lSoundFlags | 2 : m_lSoundFlags & ~2u;
    }

    void ZSoundObject::SetLooping(bool _enabled)
    {
        m_lSoundFlags = _enabled ? m_lSoundFlags | 8 : m_lSoundFlags & ~8u;
    }

    void ZSoundObject::AddPath(int _path)
    {
        if (m_lNumPathes < 8)
            m_PathIndices[m_lNumPathes++] = _path;
    }

    void ZSoundObject::SetLowpassCross(float _value)
    {
        m_lLowpassPct = static_cast<int8_t>(_value * 127.0f);
    }

    float ZSoundObject::GetLowpassCross() const
    {
        return m_lLowpassPct / 127.0f;
    }

    void ZSoundObject::SetFadeOut(float _fInterval, float _fWait, float _destination)
    {
        if (_destination > m_fVolumeAttenuation[0])
            return;

        if (!IsPlaying() || (_fInterval == 0.0f && _fWait == 0.0f && _destination == 0.0f))
        {
            m_eState = STATE_DEPRICATED;
            Stop();
            return;
        }

        const float fStartTime = static_cast<float>(g_pSysInterface->m_fActualTime)
            + _fWait + m_fDelay;
        const float fInterval = _fInterval == 0.0f ? 0.001f : _fInterval;
        const float fRate = (m_fVolumeAttenuation[0] - _destination) / fInterval;
        if ((m_lSoundFlags & 0x100000u)
            && (m_fFadeDestination == _destination
                || fStartTime - m_fFadeStartTime < g_pSysInterface->m_fActualTimeDelta))
            return;

        m_fFadeInterval = fRate;
        m_lSoundFlags = (m_lSoundFlags & ~0x180000u) | 0x100000u;
        m_fFadeStartTime = fStartTime;
        m_fFadeDestination = _destination;
    }

    void ZSoundObject::SetFadeIn(float _fInterval, float _fWait, float _destination)
    {
        if (m_fVolumeAttenuation[0] == _destination || !IsPlaying()
            || _destination < m_fVolumeAttenuation[0])
            return;

        const float fInterval = _fInterval == 0.0f ? 0.001f : _fInterval;
        const float fRate = (_destination - m_fVolumeAttenuation[0]) / fInterval;
        const float fStartTime = static_cast<float>(g_pSysInterface->m_fActualTime)
            + _fWait + m_fDelay;
        if ((m_lSoundFlags & 0x80000u)
            && (m_fFadeDestination == _destination
                || fStartTime - m_fFadeStartTime < g_pSysInterface->m_fActualTimeDelta))
            return;

        m_fFadeInterval = fRate;
        m_lSoundFlags = (m_lSoundFlags & ~0x180000u) | 0x80000u;
        m_fFadeDestination = _destination;
        m_fFadeStartTime = fStartTime;
    }

    const SSound* ZSoundObject::GetPackedSound() const
    {
        if (!g_pSysInterface || !g_pSysInterface->m_pSoundDll)
            return nullptr;
        auto* soundDll = static_cast<ZDllSound*>(g_pSysInterface->m_pSoundDll);
        ZAudioTypeBase::ZPackedBase* packed = soundDll->GetPackedObject(m_rSound);
        return packed && packed->m_Type == ZAudioTypes::Sound ? static_cast<SSound*>(packed) : nullptr;
    }

    const SWave* ZSoundObject::GetWave() const
    {
        if (!g_pSysInterface || !g_pSysInterface->m_pSoundDll)
            return nullptr;
        auto* soundDll = static_cast<ZDllSound*>(g_pSysInterface->m_pSoundDll);
        const SSound* sound = GetPackedSound();
        if (!sound)
            return nullptr;
        ZAudioTypeBase::ZPackedBase* packed = soundDll->GetPackedObject(sound->m_lWaveOffset);
        return packed && packed->m_Type == ZAudioTypes::Wave ? static_cast<SWave*>(packed) : nullptr;
    }

    // PC 0x4F9B00: local coordinates are transformed by the parent, not the owned proxy.
    void ZSoundObject::UpdateWorldTrans()
    {
        if (!m_rParent)
            return;
        if (auto* parent = ZGEOM::RefToPtr(m_rParent))
        {
            m_vPosition = m_vLocalPos;
            m_vOrientation = m_vLocalOrient;
            parent->GetRootPoint(m_vPosition);
            parent->GetRootVect(m_vOrientation);
        }
    }

    // PC 0x4FA310 captures the end before invoking hooks; newly appended hooks are not called.
    void ZSoundObject::CallHooks()
    {
        const uint32_t count = m_HookStorage.Count();
        for (uint32_t i = 0; i < count; ++i)
            (*m_HookStorage.m_Array[i])();
    }

    // PC 0x4FA340 frees hook buffers without invoking a destructor.
    void ZSoundObject::ClearHooks()
    {
        const uint32_t count = m_HookStorage.Count();
        for (uint32_t i = 0; i < count; ++i)
            ZUniMemory::Free(m_HookStorage.m_Array[i]);
        m_HookStorage.Clear();
    }

    // PC 0x4FB940 advances fades (0x4FB740) before checking the final loop.
    void ZSoundObject::Update()
    {
        if ((m_lSoundFlags & 0x180000u) != 0
            && g_pSysInterface->m_fActualTime.secs * (1.0 / 1024.0) > m_fFadeStartTime)
        {
            const float change = g_pSysInterface->m_fActualTimeDelta * m_fFadeInterval;
            const bool fadingOut = (m_lSoundFlags & 0x100000u) != 0;
            SetVolumeAttenuation(m_fVolumeAttenuation[0] + (fadingOut ? -change : change));
            if (fadingOut ? m_fVolumeAttenuation[0] <= m_fFadeDestination
                          : m_fVolumeAttenuation[0] >= m_fFadeDestination)
            {
                if (fadingOut && m_fFadeDestination == 0.0f)
                {
                    m_eState = STATE_DEPRICATED;
                    Stop();
                    if (HasAutoDelete() && !IsLooping())
                    {
                        DestroyAndRelease(this);
                        return;
                    }
                }
                else
                {
                    m_fFadeStartTime = 0.0f;
                    m_fFadeInterval = 0.0f;
                    m_fFadeDestination = 0.0f;
                    m_lSoundFlags &= ~0x180000u;
                }
            }
        }

        if (m_lLoops > 1)
        {
            const SWave* wave = GetWave();
            if (wave && m_fTimeLeft < wave->m_fDuration)
                SetLooping(false);
        }
    }

    // PC 0x4FA480: playback bits belong to AddNewPlayBuffer, not to this lifecycle wrapper.
    bool ZSoundObject::Start()
    {
        if (IsPlaying())
            return false;

        auto* soundDll = static_cast<ZDllSound*>(g_pSysInterface->GetSoundDll());
        m_fCreateTime = g_pSysInterface->m_fRealTime;
        m_eState = STATE_IDLE;
        UpdateWorldTrans();
        m_fFadeStartTime = 0.0f;
        m_fFadeInterval = 0.0f;
        m_fFadeDestination = 0.0f;
        m_lSoundFlags &= ~0x180000u;
        if (!soundDll->AddNewPlayBuffer(m_lKey))
            return false;

        if (m_pControllers)
            m_pControllers->CallEvent(&SoundObject::ZUpdater::PreInit);
        if (!IsPlaying())
            return false;
        if (m_pControllers)
            m_pControllers->CallEvent(&SoundObject::ZUpdater::Init);
        if (!IsPlaying())
            return false;
        CallHooks();
        ClearHooks();
        if (!IsPlaying())
            return false;

        if (!m_pGroup)
        {
            m_pGroup = soundDll->GetDefaultGroup();
            if (!m_pGroup)
                return true;
        }
        soundDll->CalcPriority(this);
        return soundDll->RegisterGroupSound(*m_pGroup, *this);
    }

    void ZSoundObject::Stop()
    {
        auto* soundDll = g_pSysInterface ? g_pSysInterface->GetSoundDll() : nullptr;

        if (soundDll && m_lChainIdxSlaves)
        {
            soundDll->DeleteRefChain(m_lChainIdxSlaves);
            m_lChainIdxSlaves = 0;
        }

        if (m_pControllers)
        {
            m_pControllers->EndEnabled();
            if (soundDll != nullptr)
            {
                if (auto* packed = soundDll->GetPackedObject(m_lOrigSound))
                    m_pControllers->RemoveExcept(*packed);
            }
        }

        m_rSound = m_lOrigSound;

        if (m_pGroup)
        {
            ZASSERT(soundDll != nullptr);
            static_cast<ZDllSound*>(soundDll)->ReleaseGroupChannel(*m_pGroup, m_lKey);
        }
        m_pGroup = nullptr;

        m_fTimeLeft = 0.0f;
        m_fFadeStartTime = 0.0f;
        m_fFadeInterval = 0.0f;
        m_fFadeDestination = 0.0f;
        m_lSoundFlags &= ~0x180000u;
    }

    void ZSoundObject::Stopped()
    {
        auto* soundDll = g_pSysInterface ? static_cast<ZDllSound*>(g_pSysInterface->m_pSoundDll) : nullptr;
        if (soundDll && m_lChainIdxSlaves)
        {
            soundDll->FreeRefChain(m_lChainIdxSlaves);
            m_lChainIdxSlaves = 0;
        }

        // TODO: Finish this place after SoundObject::ZControllers will be reversed
        // Controllers receive the Stopped event and retain only the original sound owner.
        m_rSound = m_lOrigSound;
        m_lSoundFlags &= ~0x180000u;
        m_fTimeLeft = 0.0f;
        m_fFadeStartTime = 0.0f;
        m_fFadeInterval = 0.0f;
        m_fFadeDestination = 0.0f;
    }

    void ZSoundObject::NotifyStarted()
    {
        if (!m_lChainIdxNotifyStarted || !m_rSound)
            return;
        // TODO: Finish this place after ZDllSound::NotifyStarted message resolver will be reversed
    }

    void ZSoundObject::AddNotifyTarget(ZREF rTarget)
    {
        if (rTarget)
            m_lChainIdxNotifyTab = g_pSysInterface->GetSoundDll()->AddToRefChain(m_lChainIdxNotifyTab, rTarget);
    }

    void ZSoundObject::AddNotifyStarted(ZREF rTarget)
    {
        if (rTarget)
            m_lChainIdxNotifyStarted = g_pSysInterface->GetSoundDll()->AddToRefChain(m_lChainIdxNotifyStarted, rTarget);
    }
}
