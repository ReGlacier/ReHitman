#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Audio/ZSoundObjectControllers.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/EventBase/ZSoundLimiterFade.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/ZMessageResolver.h>
#include <cstring>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/RTP/VirtualTables.h>


namespace Glacier
{
    namespace
    {
        ZMessageResolver s_msgDeleteSound{"DeleteSound"};
        ZMessageResolver s_msgActivateSound{"ActivateSound"};
        ZMessageResolver s_msgDeactivateSound{"DeactivateSound"};
        ZMessageResolver s_msgActivate{"Activate"};
        ZMessageResolver s_msgDeactivate{"Deactivate"};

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

    namespace cProperties
    {
        static RTP::ZDataProperty<bool> Active {
            .m_Node = { .m_Next = nullptr, .m_Name = "m_bActive", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSNDOBJ, m_bActive)
        };

        static RTP::ZDataProperty<bool> Playable {
            .m_Node = { .m_Next = Active, .m_Name = "m_bPlayable", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSNDOBJ, m_bPlayable)
        };

        static RTP::ZDataProperty<uint32_t> SoundRef {
            .m_Node = { .m_Next = Playable, .m_Name = "m_rZSoundRef", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZSNDOBJ, m_rZSoundRef)
        };

        static RTP::ZDataProperty<ZAUDIOREF> AudioRef {
            .m_Node = { .m_Next = SoundRef, .m_Name = "m_AudioRef", .m_Filter = 3 },
            .m_VirtualTable = &RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<ZAUDIOREF*>(CLASS_PROPERTY(ZSNDOBJ, m_AudioRef))
        };
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZSNDOBJ, ZSTDOBJ, 0, "ZSNDOBJ", 0,
        cProperties::AudioRef, 0x008093E0, 0x0097B5F8, 0x0097B5FC
    );

    ZSNDOBJ::ZSNDOBJ(const char* psName, ZBaseGeom* pBaseGeom)
        : ZSTDOBJ(psName, pBaseGeom)
        , m_AudioRef(0)
        , m_rZSoundRef(0)
        , m_bPlayable(true)
        , m_bActive(false)
    {
        // PC 0x4F9B90: sound proxies are playable and never participate in collision.
        m_baseGeom->SetControl(0, 0x38003);
    }

    const RTP::ZPropertyInfo& ZSNDOBJ::GetProperties() const
    {
        return ZSNDOBJ::Info;
    }

    uint32_t ZSNDOBJ::GetObjectId() const
    {
        return ZSNDOBJ::m_Id;
    }

    void ZSNDOBJ::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZSNDOBJ::m_Id;
        mask = ZSNDOBJ::m_Mask;
    }

    ZGEOMCLASSINFO* ZSNDOBJ::GetOldClassInfo() const
    {
        return ZSNDOBJ::m_OldClassInfo;
    }

    // PC 0x4FA970. Allocation and proxy ownership precede the second-pass playback.
    void ZSNDOBJ::ClassInit()
    {
        auto* pSoundDll = g_pSysInterface->GetSoundDll();
        if (!pSoundDll || m_rZSoundRef)
            return;

        auto* pSound = pSoundDll->AllocateObject();
        if (!pSound)
        {
            Delete();
            return;
        }

        AttachToDefaultRoom(false);
        m_rZSoundRef = pSoundDll->SPtrToRef(pSound);
        pSound->m_rGeomRef = GetRef();
        pSound->m_fTimeLeft = 0.0f;
        pSound->m_fLatency = 0.0f;
        pSound->m_eSourceType = ZSoundObject::SOURCE_3D;
        pSound->m_lNumPathes = 0;
        pSound->m_lPitch = 0;
        pSound->m_lDeltaPitch = 0;
        pSound->m_lSoundFlags = (pSound->m_lSoundFlags & ~0x2Eu) | 6u;
        pSound->m_vBFormat = {};
        pSound->SetCreateTime(g_pSysInterface->m_fRealTime);
        pSound->m_rParent = m_baseGeom->ParentGroup()->GetRef();
        // TODO: Finish me after ZAudioControllerManager and concrete PC controller factories reversed.
        // SetOrigSoundIdx owns packed-controller setup (PC 0x4F9D40); do not bypass it here.
        pSound->SetOrigSoundIdx(m_AudioRef);
    }

    // PC 0x4FAA60.
    void ZSNDOBJ::ClassInit2()
    {
        if (g_pSysInterface->GetSoundDll() && !(Control() & 0x400u))
            Play(0.0f);
    }

    // PC 0x4FBC50. These are inherited slots, not new ZSNDOBJ virtuals.
    void ZSNDOBJ::Activate(bool bActive)
    {
        ZGEOM::Activate(bActive);
        if (auto* pSound = GetSoundObject())
        {
            pSound->m_lSoundFlags &= ~0x40000000u;
            if (bActive)
                Play(0.0f);
            else
                Stop(0.0f);
        }
    }

    // PC 0x4FBCB0.
    int32_t ZSNDOBJ::ClassCommand(ZMSGID Msg, void* pData)
    {
        ZGEOM::ClassCommand(Msg, pData);
        if (s_msgDeleteSound == Msg)
        {
            auto* pSound = GetSoundObject();
            if (!pSound)
                return 0;
            if (pSound->m_eState == STATE_PLAYING || pSound->m_eState == STATE_LOOPING)
                pSound->SetFadeOut(2.0f, 0.0f, 0.0f);
            else
            {
                pSound->m_eState = STATE_DELETEME;
                if (auto* pSoundDll = g_pSysInterface->GetSoundDll())
                    pSoundDll->RemovePlayBuffer(m_rZSoundRef);
            }
        }
        else if (s_msgActivateSound == Msg)
        {
            m_bPlayable = true;
            Activate(true);
        }
        else if (s_msgDeactivateSound == Msg)
        {
            m_bPlayable = false;
            Activate(false);
        }
        else if (s_msgActivate == Msg)
        {
            Activate(true);
            MakeActive();
        }
        else if (s_msgDeactivate == Msg)
        {
            Activate(false);
            MakeInactive();
        }
        return 0;
    }

    // PC 0x4FA700.
    bool ZSNDOBJ::Play(float fFadeIn)
    {
        if ((Control() & 0x400u) || !m_bPlayable)
            return false;

        bool bLimiterFade = false;
        if (ChkEvents() && reinterpret_cast<intptr_t>(m_pExData) != -2)
        {
            ZGeomEventListBuffers::ValueRun run{};
            m_pExData->_Events.InitValueRun(run);
            while (!run.m_bFin)
            {
                auto* pEvent = ZEventBase::RefToPtr(m_pExData->_Events.GetValueFromValueRun(run));
                if (pEvent && (pEvent->m_lRoutCases & 0x10u)
                    && std::strcmp(pEvent->EventName(), "SoundLimiterFade") == 0)
                {
                    auto* pLimiter = static_cast<ZSoundLimiterFade*>(pEvent);
                    if (!pLimiter->IsInRoom())
                        return false;
                    bLimiterFade = pLimiter->m_bFadeFlag;
                }
                m_pExData->_Events.NextValueRun(run);
            }
        }

        if (!g_pSysInterface->GetSoundDll())
        {
            Delete();
            return false;
        }
        if (g_pSysInterface->m_pEngineData->m_bSoundDisplay)
            Display(true);

        auto* pSound = GetSoundObject();
        if (!pSound)
            return false;
        if (!pSound->IsPlaying() && pSound->GetOrigSoundIdx())
        {
            if (bLimiterFade)
                SetControllersEnabled(pSound, true);

            pSound->m_vLocalPos = Pos();
            pSound->m_vLocalOrient = Mat().data;
            if (!pSound->Start())
                return false;
            if (fFadeIn != 0.0f)
                pSound->SetFadeIn(fFadeIn, 0.0f, 1.0f);
        }
        m_bActive = true;
        pSound->m_lSoundFlags |= 0x2000u;
        if (bLimiterFade && (pSound->m_lSoundFlags & 8u) == 0)
            pSound->SetVolumeAttenuation(1.0f);
        return true;
    }

    // PC 0x4FBBC0. Removing playback is not destroying/freeing a pooled sound.
    bool ZSNDOBJ::Stop(float fFadeOut)
    {
        auto* pSound = GetSoundObject();
        auto* pSoundDll = g_pSysInterface->GetSoundDll();
        if (pSoundDll && pSound)
        {
            bool bFadeAccepted = false;
            if (fFadeOut != 0.0f)
            {
                // The existing SetFadeOut API returns void; preserve PC 0x4FB990's result gates here.
                if (!(0.0f > pSound->GetVolumeAttenuation()))
                {
                    const float fStartTime = static_cast<float>(g_pSysInterface->m_fActualTime) + pSound->m_fDelay;
                    bFadeAccepted = !pSound->IsPlaying()
                        || !((pSound->m_lSoundFlags & 0x100000u)
                            && (pSound->m_fFadeDestination == 0.0f
                                || fStartTime - pSound->m_fFadeStartTime < g_pSysInterface->m_fActualTimeDelta));
                }
                pSound->SetFadeOut(fFadeOut, 0.0f, 0.0f);
            }
            if (!bFadeAccepted)
                pSoundDll->RemovePlayBuffer(m_rZSoundRef);
        }
        m_bActive = false;
        if (pSound)
            pSound->m_lSoundFlags |= 0x40000000u;
        return true;
    }

    // PC 0x4F9C30. The sound object drops its collision bits unconditionally.
    void ZSNDOBJ::ModifyGeomCon(int /*AddBits*/, int /*RemoveBits*/)
    {
        m_baseGeom->SetControl(0, 0x38003);
    }

    bool ZSNDOBJ::AttachToDefaultRoom(bool bOverride)
    {
        // PC 0x4FA240.
        if (!bOverride)
        {
            if (const ZGROUP* pParentGroup = m_baseGeom->ParentGroup())
            {
                if (!pParentGroup->IsRoot())
                    return false;
            }
        }

        ZVector3 size;
        GetSize(size);
        ZROOM* rooms[10];
        if (!ZCollisionBase::GetCollisionInterface()->GetInnerRoomsLst(
                rooms, rooms + 10, Mat().data, Pos().Get(), size.Get(), false))
            return false;

        rooms[0]->AttachGeom(m_baseGeom, true);
        SetNewParent(rooms[0]->GetRef());
        return true;
    }

    void ZSNDOBJ::SetNewParent(Glacier::ZREF parentREF)
    {
        // PC 0x4FA160.
        ZSoundObject* pSound = g_pEngineData->SRefToPtr(m_rZSoundRef);
        if (!pSound)
            return;

        ZMat3x3 mat;
        ZVector3 pos;
        GetRootTM(mat, pos);

        ZBaseGeom* pParentBaseGeom = ZGeomBuffer::Instance().GeomRefToBasePtr(parentREF);
        m_baseGeom->SetParent(pParentBaseGeom);

        if (ZGROUP* pParentGroup = m_baseGeom->ParentGroup())
            pParentGroup->GetLocalMatPos(mat, pos);

        SetWorldPosition(pos);

        pSound->m_rParent = parentREF;
        pSound->m_vLocalPos = m_baseGeom->m_vPos;
        pSound->m_vLocalOrient.x = m_baseGeom->m_mMat.data[2];
        pSound->m_vLocalOrient.y = m_baseGeom->m_mMat.data[3];
        pSound->m_vLocalOrient.z = m_baseGeom->m_mMat.data[4];
    }

    ZSoundObject* ZSNDOBJ::GetSoundObject()
    {
        return g_pEngineData->SRefToPtr(m_rZSoundRef);
    }
}
