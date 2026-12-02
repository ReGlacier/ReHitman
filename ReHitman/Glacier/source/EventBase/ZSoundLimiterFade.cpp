#include <Glacier/EventBase/ZSoundLimiterFade.h>

#include <Glacier/Audio/IFunctor.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Audio/ZSoundObjectControllers.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>

namespace Glacier
{
    namespace
    {
        // PC 0x548910: sound-object hook callback.
        class ZSoundLimiterFadeHook final : public IFunctor
        {
        public:
            explicit ZSoundLimiterFadeHook(ZSoundLimiterFade* pOwner) : m_pOwner(pOwner) {}

            void operator()(void*) override { m_pOwner->OnSoundEvent(); }
            void operator()() override { m_pOwner->OnSoundEvent(); }

            ZSoundLimiterFade* m_pOwner;
        };

        // PC 0x4C3DA0: enable/disable every updater owned by the sound object.
        void SetControllersEnabled(ZSoundObject* pSound, bool bEnabled)
        {
            if (!pSound || !pSound->m_pControllers)
                return;

            for (auto* pOwner : pSound->m_pControllers->m_Controllers)
            {
                if (!pOwner)
                    continue;

                for (auto* pUpdater : pOwner->m_Controllers)
                {
                    if (pUpdater)
                        pUpdater->SetEnabled(bEnabled);
                }
            }
        }
    }

    namespace SoundLimiterFadeProperties
    {
        // PC 0x8152B8: saved-game current room.
        static RTP::ZDataProperty<ZGEOM*> LastRoom{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOM_ptr,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_pLastRoom)};

        // PC 0x8152CC: saved-game current room.
        static RTP::ZDataProperty<ZGEOM*> CurrentRoom{
            .m_Node = {.m_Next = LastRoom, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOM_ptr,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_pCurrentRoom)};

        // PC 0x8152E0: saved-game flag.
        static RTP::ZDataProperty<bool> Flag4B{
            .m_Node = {.m_Next = CurrentRoom, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_bFlag4B)};

        // PC 0x8152F4: saved-game room-check flag.
        static RTP::ZDataProperty<bool> RoomCheck{
            .m_Node = {.m_Next = Flag4B, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_bRoomCheck)};

        // PC 0x815308: saved-game playing flag.
        static RTP::ZDataProperty<bool> Playing{
            .m_Node = {.m_Next = RoomCheck, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_bPlaying)};

        // PC 0x81531C: saved-game in-room flag.
        static RTP::ZDataProperty<bool> InRoom{
            .m_Node = {.m_Next = Playing, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_bInRoom)};

        // PC 0x815330: saved-game current fade value.
        static RTP::ZDataProperty<float> CurrentFade{
            .m_Node = {.m_Next = InRoom, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_fCurrentFade)};

        // PC 0x815344: saved-game fade flag read by ZSNDOBJ::Play.
        static RTP::ZDataProperty<bool> FadeFlag{
            .m_Node = {.m_Next = CurrentFade, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_bFadeFlag)};

        // PC 0x815358: fade-out duration.
        static RTP::ZDataProperty<float> FadeOutTime{
            .m_Node = {.m_Next = FadeFlag, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_fFadeOutTime)};

        // PC 0x81536C: fade-in duration.
        static RTP::ZDataProperty<float> FadeInTime{
            .m_Node = {.m_Next = FadeOutTime, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_fFadeInTime)};

        // PC 0x815380: denied-room table.
        static RTP::ZDataProperty<REFTAB*> Rooms2{
            .m_Node = {.m_Next = FadeInTime, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB_ptr,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_pRooms2)};

        // PC 0x815394: allowed-room table.
        static RTP::ZDataProperty<REFTAB*> Rooms{
            .m_Node = {.m_Next = Rooms2, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB_ptr,
            .m_Offset = CLASS_PROPERTY(ZSoundLimiterFade, m_pRooms)};
    }

    // PC 0x7400B0: ZSNDOBJ_SoundLimiterFade, size 0x54, rout SoundLimiterFade, geom ZSNDOBJ,
    // priority 0, rout cases 16.
    DEFINE_ROUT_CLASS_NAMED(ZSoundLimiterFade, ZSNDOBJ, SoundLimiterFade, 16, 0, 0x008153A8,
        SoundLimiterFadeProperties::Rooms, ZEventBase, nullptr);

    ZSoundLimiterFade::ZSoundLimiterFade()
        : m_pRooms(nullptr)
        , m_pRooms2(nullptr)
        , m_fFadeInTime(0.0f)
        , m_fFadeOutTime(0.0f)
        , m_bFadeFlag(false)
        , m_fCurrentFade(0.0f)
        , m_bInRoom(false)
        , m_bPlaying(false)
        , m_bRoomCheck(true)
        , m_bFlag4B(false)
        , m_pCurrentRoom(nullptr)
        , m_pLastRoom(nullptr)
    {
    }

    ZSoundLimiterFade::~ZSoundLimiterFade() = default;

    // vtbl slot 12  PC 0x547F10
    const RTP::ZPropertyInfo& ZSoundLimiterFade::GetProperties() const
    {
        return Info;
    }

    // vtbl slot 4  PC 0x548030
    bool ZSoundLimiterFade::PostLoad(ISerializerStream& stream)
    {
        m_pCurrentRoom = nullptr;
        m_pLastRoom = nullptr;
        return ZSerializable::PostLoad(stream);
    }

    // vtbl slot 14  PC 0x547F90
    void ZSoundLimiterFade::Init()
    {
        if (m_fFadeInTime == 0.0f)
            m_fFadeInTime = 0.00001f;
        if (m_fFadeOutTime == 0.0f)
            m_fFadeOutTime = 0.00001f;
    }

    // vtbl slot 16  PC 0x548980
    void ZSoundLimiterFade::PostInit()
    {
        ZASSERT(m_pBaseGeom);
        ZSoundObject* pSound = static_cast<ZSNDOBJ*>(m_pBaseGeom)->GetSoundObject();
        if (pSound)
        {
            auto* pHook = ZUniMemory::New<ZSoundLimiterFadeHook>(this);
            pSound->m_HookStorage.Push(pHook);
        }

        if (m_pRooms)
        {
            for (uint32_t ref : *m_pRooms)
            {
                ZGEOM* pRoom = ZGEOM::RefToPtr(ref);
                if (pRoom && !pRoom->IsDerivedFrom<ZROOM>())
                {
                    m_bRoomCheck = false;
                    break;
                }
            }
        }

        if (m_pRooms2)
        {
            for (uint32_t ref : *m_pRooms2)
            {
                ZGEOM* pRoom = ZGEOM::RefToPtr(ref);
                if (pRoom && !pRoom->IsDerivedFrom<ZROOM>())
                {
                    m_bRoomCheck = false;
                    break;
                }
            }
        }
    }

    // PC 0x547FC0
    bool ZSoundLimiterFade::CheckPointInside(ZGEOM* pVolume)
    {
        ZSoundDllBase* pSoundDll = g_pSysInterface->GetSoundDll();
        ZGEOM* pListener = pSoundDll ? pSoundDll->GetPlayerListener() : nullptr;
        if (!pListener || !pVolume)
            return false;

        ZVector3 vPosition;
        pListener->GetCen(vPosition);
        pListener->GetRootPoint(vPosition);
        pVolume->GetLocalPoint(vPosition);
        return pVolume->CheckPointInside(vPosition, -8.0f);
    }

    // PC 0x548440
    bool ZSoundLimiterFade::IsInRoom()
    {
        bool bResult = false;
        if (!m_pRooms && !m_pRooms2)
            return true;

        ZSoundDllBase* pSoundDll = g_pSysInterface->GetSoundDll();
        ZGEOM* pListener = pSoundDll ? pSoundDll->GetPlayerListener() : nullptr;
        m_pCurrentRoom = pListener;
        if (!pListener)
            return false;

        if (m_bRoomCheck && pListener == m_pLastRoom)
            return m_bInRoom;

        m_pLastRoom = pListener;
        const ZREF rListener = pListener->GetRef();

        if (m_pRooms)
        {
            for (uint32_t ref : *m_pRooms)
            {
                ZGEOM* pRoom = ZGEOM::RefToPtr(ref);
                if (!pRoom || pRoom->IsDerivedFrom<ZROOM>())
                {
                    if (rListener == ref)
                    {
                        bResult = true;
                        break;
                    }
                }
                else if (CheckPointInside(pRoom))
                {
                    bResult = true;
                    break;
                }
            }
        }

        if (!m_pRooms2)
            return bResult;

        if (!m_pRooms)
            bResult = true;

        for (uint32_t ref : *m_pRooms2)
        {
            ZGEOM* pRoom = ZGEOM::RefToPtr(ref);
            if (!pRoom || pRoom->IsDerivedFrom<ZROOM>())
            {
                if (rListener == ref)
                    return false;
            }
            else if (CheckPointInside(pRoom))
            {
                return false;
            }
        }

        return bResult;
    }

    // PC 0x548630
    bool ZSoundLimiterFade::StopSound()
    {
        m_bPlaying = false;

        ZASSERT(m_pBaseGeom);
        ZSoundObject* pSound = static_cast<ZSNDOBJ*>(m_pBaseGeom)->GetSoundObject();
        if (!pSound)
            return false;

        pSound->m_lSoundFlags &= 0xFFE7FFFD;
        pSound->m_eState = STATE_DEPRICATED;
        pSound->Stop();
        SetControllersEnabled(pSound, false);
        return true;
    }

    // PC 0x5485E0
    bool ZSoundLimiterFade::PlaySound()
    {
        ZASSERT(m_pBaseGeom);
        ZSoundObject* pSound = static_cast<ZSNDOBJ*>(m_pBaseGeom)->GetSoundObject();
        if (pSound)
            SetControllersEnabled(pSound, true);

        ZASSERT(m_pBaseGeom);
        if (!static_cast<ZSNDOBJ*>(m_pBaseGeom)->Play(0.0f))
            return false;

        m_bPlaying = true;
        return true;
    }

    // PC 0x548910
    bool ZSoundLimiterFade::OnSoundEvent()
    {
        ZASSERT(m_pBaseGeom);
        ZSoundObject* pSound = static_cast<ZSNDOBJ*>(m_pBaseGeom)->GetSoundObject();
        if (!pSound)
            return true;

        pSound->m_fVolumeAttenuation[0] = 0.0f;
        if (m_bFlag4B)
            pSound->m_lSoundFlags &= ~4u;

        if ((pSound->m_lSoundFlags & 8u) != 0)
        {
            m_bPlaying = false;
            pSound->Stop();
            return true;
        }

        if (!IsInRoom())
            return StopSound();

        return true;
    }

    // vtbl slot 27  PC 0x548720
    void ZSoundLimiterFade::FrameUpdate()
    {
        if (!g_pSysInterface->GetSoundDll())
            return;

        ZASSERT(m_pBaseGeom);
        ZSoundObject* pSound = static_cast<ZSNDOBJ*>(m_pBaseGeom)->GetSoundObject();
        if (!pSound)
            return;

        const float fAttenuation = pSound->m_fVolumeAttenuation[0];
        bool bChanged = false;
        float fTarget = 1.0f;

        if (IsInRoom())
        {
            const float fCurrent = m_fCurrentFade;
            m_bInRoom = true;
            if (fAttenuation != fCurrent)
                fTarget = fAttenuation;

            if (m_fCurrentFade <= fTarget)
            {
                float fNew = g_pSysInterface->DeltaFrameTime / m_fFadeInTime + m_fCurrentFade;
                m_fCurrentFade = fNew;
                if (fNew > fTarget)
                    m_fCurrentFade = fTarget;

                pSound->m_lSoundFlags |= 0x80000u;
                bChanged = true;
            }
        }
        else if (m_bPlaying)
        {
            const float fCurrent = m_fCurrentFade;
            m_bInRoom = false;
            if (fAttenuation != fCurrent)
                m_fCurrentFade = fAttenuation;

            if (m_fFadeOutTime != 0.0f && m_fCurrentFade > 0.0f)
            {
                float fNew = m_fCurrentFade - g_pSysInterface->DeltaFrameTime / m_fFadeOutTime;
                m_fCurrentFade = fNew;
                if (fNew < 0.0f)
                    m_fCurrentFade = 0.0f;

                pSound->m_lSoundFlags |= 0x100000u;
                bChanged = true;
            }
        }

        if (m_fCurrentFade <= 0.0f)
        {
            if (m_fCurrentFade == 0.0f)
            {
                if (((pSound->m_lSoundFlags & 0x4000u) != 0 && (pSound->m_lSoundFlags & 8u) != 0)
                    || m_bPlaying)
                {
                    StopSound();
                }
            }
            goto UpdateVolume;
        }

        if (m_bFadeFlag)
        {
            if (m_bPlaying)
                goto UpdateVolume;
            if ((pSound->m_lSoundFlags & 8u) == 0 || (pSound->m_lSoundFlags & 0x4000u) != 0)
                goto UpdateVolume;
        }
        else if ((m_bPlaying && (pSound->m_lSoundFlags & 8u) == 0)
            || (pSound->m_lSoundFlags & 0x4000u) != 0)
        {
            goto UpdateVolume;
        }

        PlaySound();

    UpdateVolume:
        if (bChanged)
            pSound->SetVolumeAttenuation(m_fCurrentFade);
    }
}
