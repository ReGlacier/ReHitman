#pragma once

#include <Glacier/Audio/ZAudioType.h>
#include <Glacier/Audio/IFunctor.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/ZREF.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZSTL/ZStackArray.h>

namespace Glacier
{
    enum ESoundObject_State : uint32_t
    {
        STATE_PLAYING = 1,
        STATE_SUSPENDED = 2,
        STATE_IDLE = 3,
        STATE_STOPPED = 4,
        STATE_STARTPLAY = 5,
        STATE_REMOVE = 6,
        STATE_DISABLED = 7,
        STATE_LOOPING = 8,
        STATE_RESUME = 9,
        STATE_PENDING = 10,
        STATE_DEPRICATED = 11,
        STATE_DELETEME = 12
    };

    namespace SoundObject
    {
        class ZControllers;
    }

    class ZGEOM;
    class ZROOM;

    class ZSoundObject
    {
    public:
        enum ESourceType : uint32_t
        {
            SOURCE_3D = 0,
            SOURCE_2D_CULLED = 1,
            SOURCE_2D = 2,
            SOURCE_2D_PURE = 3,
            SOURCE_MUSIC = 4,
            SOURCE_AMBIENT = 5,
            SOURCE_FRONT = 6,
            SOURCE_CENTER = 7,
            SOURCE_BACK = 8,
            SOURCE_SUB = 9,
            SOURCE_3DPAN = 10,
            SOURCE_BFORMAT = 11
        };

        // methods
        ZSoundObject();
        ~ZSoundObject();
        // Pooled sound objects require destructor cleanup followed by DLL/manager release, not heap deletion.
        static void DestroyAndRelease(ZSoundObject* object);
        void Initalize();
        void Finalize();

        void SetVolumeDistance(float _volume) { m_fVolumeDistance = _volume; }
        float GetVolumeDistance() const { return m_fVolumeDistance; }
        // PC 0x4C5230 clamps each attenuation channel, including fade updates.
        void SetVolumeAttenuation(float _volume)
        {
            m_fVolumeAttenuation[0] = _volume > 1.0f ? 1.0f : (_volume < 0.0f ? 0.0f : _volume);
        }
        float GetVolumeAttenuation() const { return m_fVolumeAttenuation[0]; }
        float GetCalculatedVolumeAttenuation() const;
        void SetPitch(int _pitch) { m_lPitch = _pitch; }
        int GetPitch() const { return m_lPitch; }
        int GetCalculatedPitch() const { return m_lPitch + m_lDeltaPitch; }
        void SetPan(int _pan) { m_lPan = _pan; }
        int GetPan() const { return m_lPan; }
        void SetMinDistance(float _distance);
        float GetMinDistance() const { return m_fMinDist; }
        void SetMinDistanceFactor(float _factor) { m_fMinDistFactor = _factor; }
        float GetMinDistanceFactor() const { return m_fMinDistFactor; }
        float GetMaxDistance() const { return m_fMaxDist; }
        void SetGroup(SSoundGroup* _group) { m_pGroup = _group; }
        SSoundGroup* GetGroup() { return m_pGroup; }
        const SSoundGroup* GetGroup() const { return m_pGroup; }
        bool IsPlaying() const { return (m_lSoundFlags & 0x4000) != 0; }
        void SetDelay(float _delay) { m_fDelay = _delay; }
        float GetDelay() const { return m_fDelay; }
        void SetStartOffset(float _offset) { m_fStartOffset = _offset; }
        float GetStartOffset() const { return m_fStartOffset; }
        void SetTimeLeft(float _time) { m_fTimeLeft = _time; }
        float GetTimeLeft() const { return m_fTimeLeft; }
        void SetLatency(float _latency) { m_fLatency = _latency; }
        float GetLatency() const { return m_fLatency; }
        void SetDeltaPitch(int _pitch) { m_lDeltaPitch = _pitch; }
        int GetDeltaPitch() const { return m_lDeltaPitch; }
        ESourceType GetSourceType() const { return m_eSourceType; }
        void SetSourceType(ESourceType _type) { m_eSourceType = _type; }
        bool IsSource2D() const { return m_eSourceType >= SOURCE_2D_CULLED && m_eSourceType <= SOURCE_SUB; }
        uint32_t GetPriority() const { return m_dwPriority; }
        void SetPriority(uint32_t _priority) { m_dwPriority = static_cast<uint8_t>(_priority); }
        float GetCalculatedPriority() const { return m_fPrio; }
        void SetCalculatedPriority(float _priority) { m_fPrio = _priority; }
        void SetAutoDelete(bool _enabled);
        bool HasAutoDelete() const { return (m_lSoundFlags & 2) != 0; }
        void SetSoundIdx(int _sound);
        int GetSoundIdx() const { return m_rSound; }
        void SetOrigSoundIdx(int _sound);
        int GetOrigSoundIdx() const { return m_lOrigSound; }
        // Leaf Sound setup: PC 0x4FB540 and its property-only helper 0x4FA370.
        void ConfigureSound(const SSound* sound);
        void SetupSoundProps(const SSound& sound);
        void SetLoops(uint8_t _loops) { m_lLoops = _loops; }
        uint8_t GetLoops() const { return m_lLoops; }
        void SetLooping(bool _enabled);
        bool IsLooping() const { return (m_lSoundFlags & 8) != 0; }
        void SetActive(bool bActive) { if (bActive) m_lSoundFlags |= 0x40u; else m_lSoundFlags &= ~0x40u; }
        void SetCreateTime(TIMETYPE _time) { m_fCreateTime = _time; }
        TIMETYPE GetCreateTime() const { return m_fCreateTime; }
        void SetPoseData(char* _data) { m_pPoseData = _data; }
        char* GetPoseData() const { return m_pPoseData; }
        ZVector3& GetLocalPosition() { return m_vLocalPos; }
        ZVector3& GetWorldPosition() { return m_vPosition; }
        void AddPath(int _path);
        void ResetPathInfo() { m_lNumPathes = 0; }
        int GetPath(int _index) const { return m_PathIndices[_index]; }
        int NumPathes() const { return m_lNumPathes; }
        void SetLowpassCross(float _value);
        float GetLowpassCross() const;
        int GetLowpassValue() const { return m_lLowpassPct; }
        void SetBufferId(char _id) { m_lBufferId = _id; }
        int8_t GetBufferId() const { return m_lBufferId; }
        void ClearBufferId() { m_lBufferId = -1; }
        bool BufferIdValid() const { return m_lBufferId >= 0; }
        void SetFadeOut(float _fInterval, float _fWait, float _destination);
        void SetFadeIn(float _fInterval, float _fWait, float _destination);
        const SSound* GetPackedSound() const;
        const SWave* GetWave() const;
        void Update();
        void UpdateWorldTrans();
        void CallHooks();
        void ClearHooks();
        bool Start();
        void Stop();
        void Stopped();
        void NotifyStarted();
        void AddNotifyTarget(ZREF rTarget);
        void AddNotifyStarted(ZREF rTarget);

    private:
        void SetupControllers(ZAudioTypeBase::ZPackedBase& packed, bool reset);

    public:
        // members
        // PC ctor clears count at 0; dtor frees count pointers from 4, ending before controllers at 0x24.
        ZStackArray<8, IFunctor*> m_HookStorage;
        SoundObject::ZControllers* m_pControllers;
        ZVector4 m_vBFormat;
        ZVector3 m_vLocalPos;
        ZVector3 m_vLocalOrient;
        ZVector3 m_vPosition;
        ZVector3 m_vOrientation;
        char* m_pPoseData;
        SSoundGroup* m_pGroup;
        ZREF m_rGeomRef;
        ZREF m_rParent;
        ZREF m_rMaster;
        ZREF m_lKey;
        uint32_t m_lActiveSlaves;
        uint32_t m_lSoundFlags;
        uint32_t m_lChainIdxCanPlayIn;
        uint32_t m_lChainIdxDontPlayIn;
        uint32_t m_lChainIdxNotifyTab;
        uint32_t m_lChainIdxNotifyStarted;
        uint32_t m_lChainIdxSlaves;
        int32_t m_lDeltaPitch;
        int32_t m_lPitch;
        int32_t m_lPan;
        int32_t m_rSound;
        int32_t m_lOrigSound;
        float m_fInnerConeAngle;
        float m_fOuterConeAngle;
        float m_fLPCutOffFreq;
        float m_fMinDist;
        float m_fMinDistFactor;
        float m_fMaxDist;
        float m_fFadeStartTime;
        float m_fFadeInterval;
        float m_fFadeDestination;
        TIMETYPE m_fCreateTime;
        float m_fTimeLeft;
        float m_fLatency;
        float m_fDelay;
        float m_fStartOffset;
        float m_fVolumeAttenuation[2];
        float m_fVolumeDistance;
        uint8_t m_lCurrentSeqIndex;
        RE_ADD_PADDING(3);
        int32_t m_PathIndices[8];
        float m_fPrio;
        uint32_t m_lChainIdxGroup;
        ESourceType m_eSourceType;
        ESoundObject_State m_eState;
        uint8_t m_dwPriority;
        uint8_t m_iMaxDistModel;
        int8_t m_OuterConeVolume;
        uint8_t m_lLoops;
        int8_t m_iVolume;
        int8_t m_lNumPathes;
        int8_t m_lBufferId;
        int8_t m_lLowpassPct;
    };

    RE_VERIFY_OFFSET(ZSoundObject, m_HookStorage, 0x0);
    RE_VERIFY_OFFSET(ZSoundObject, m_pControllers, 0x24);
    RE_VERIFY_OFFSET(ZSoundObject, m_vBFormat, 0x28);
    RE_VERIFY_OFFSET(ZSoundObject, m_rGeomRef, 0x70);
    RE_VERIFY_OFFSET(ZSoundObject, m_rParent, 0x74);
    RE_VERIFY_OFFSET(ZSoundObject, m_rMaster, 0x78);
    RE_VERIFY_OFFSET(ZSoundObject, m_lKey, 0x7C);
    RE_VERIFY_OFFSET(ZSoundObject, m_lActiveSlaves, 0x80);
    RE_VERIFY_OFFSET(ZSoundObject, m_lSoundFlags, 0x84);
    RE_VERIFY_OFFSET(ZSoundObject, m_fFadeDestination, 0xD0);
    RE_VERIFY_OFFSET(ZSoundObject, m_PathIndices, 0xF8);
    RE_VERIFY_OFFSET(ZSoundObject, m_dwPriority, 0x128);
    RE_VERIFY_SIZE(ZSoundObject, 0x130);
}
