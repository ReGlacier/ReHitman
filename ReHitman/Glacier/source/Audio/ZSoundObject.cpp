#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Audio/ZSoundObjectControllers.h>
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
        , m_eSourceType(SOURCE_2D)
        , m_eState(STATE_PLAYING)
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
        m_rGeomRef = 0;
        m_iVolume = 100;
        m_lLoops = 0;
        m_OuterConeVolume = 0;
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

    void ZSoundObject::Update()
    {
        // TODO: Finish this place after SoundObject::ZControllers will be reversed
        if (m_lLoops > 1)
        {
            const SWave* wave = GetWave();
            if (wave && m_fTimeLeft < wave->m_fDuration)
                SetLooping(false);
        }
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
