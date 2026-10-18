#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    ZTimeMultEffectControl::ZTimeMultEffectControl()
        : m_fCurrentTimeMult(1.0f)
        , m_ttEaseInStartTime(Glacier::g_pSysInterface->m_fRealTime)
        , m_ttEaseInEndTime(Glacier::g_pSysInterface->m_fRealTime)
        , m_ttEaseOutEndTime(Glacier::g_pSysInterface->m_fRealTime)
        , m_bActive(false)
    {
    }
    // PC 0x5F33C0: real-time interpolation; expiry restores the system multiplier only.
    void ZTimeMultEffectControl::Update()
    {
        if (!m_bActive)
            return;

        const int32_t now = Glacier::g_pSysInterface->m_fRealTime.secs;
        const double difference = static_cast<double>(m_fOriginalTimeMult) - m_fWantedTimeMult;
        if (now > m_ttEaseInEndTime.secs)
        {
            const double remaining = static_cast<double>(m_ttEaseOutEndTime.secs - now) * 0.0009765625;
            const double duration = static_cast<double>(m_ttEaseOutEndTime.secs - m_ttEaseInEndTime.secs) * 0.0009765625;
            m_fCurrentTimeMult = static_cast<float>((1.0 - remaining / duration) * difference + m_fWantedTimeMult);
        }
        else
        {
            const double remaining = static_cast<double>(m_ttEaseInEndTime.secs - now) * 0.0009765625;
            const double duration = static_cast<double>(m_ttEaseInEndTime.secs - m_ttEaseInStartTime.secs) * 0.0009765625;
            m_fCurrentTimeMult = static_cast<float>(m_fOriginalTimeMult - (1.0 - remaining / duration) * difference);
        }
        Glacier::g_pSysInterface->Set_TimeMultiplier(m_fCurrentTimeMult);
        if (Glacier::g_pSysInterface->m_fRealTime.secs >= m_ttEaseOutEndTime.secs)
        {
            m_bActive = false;
            Glacier::g_pSysInterface->Set_TimeMultiplier(m_fOriginalTimeMult);
        }
    }

    namespace TimeControlProperties
    {
        using namespace Glacier::RTP;
        static ZDataProperty<bool> Active{{nullptr, nullptr, 2}, &VirtualTables::Data_bool, CLASS_PROPERTY(ZTimeMultEffectControl, m_bActive)};
        static ZDataProperty<Glacier::TIMETYPE> Out{{Active, nullptr, 2}, &VirtualTables::Data_TIMETYPE, CLASS_PROPERTY(ZTimeMultEffectControl, m_ttEaseOutEndTime)};
        static ZDataProperty<Glacier::TIMETYPE> End{{Out, nullptr, 2}, &VirtualTables::Data_TIMETYPE, CLASS_PROPERTY(ZTimeMultEffectControl, m_ttEaseInEndTime)};
        static ZDataProperty<Glacier::TIMETYPE> Start{{End, nullptr, 2}, &VirtualTables::Data_TIMETYPE, CLASS_PROPERTY(ZTimeMultEffectControl, m_ttEaseInStartTime)};
        static ZDataProperty<float> Current{{Start, nullptr, 2}, &VirtualTables::Data_float, CLASS_PROPERTY(ZTimeMultEffectControl, m_fCurrentTimeMult)};
        static ZDataProperty<float> Wanted{{Current, nullptr, 2}, &VirtualTables::Data_float, CLASS_PROPERTY(ZTimeMultEffectControl, m_fWantedTimeMult)};
        static ZDataProperty<float> Original{{Wanted, nullptr, 2}, &VirtualTables::Data_float, CLASS_PROPERTY(ZTimeMultEffectControl, m_fOriginalTimeMult)};
    }
    STATIC_CLASS_VAR_IMPL(ZTimeMultEffectControl, Glacier::RTP::ZPropertyInfo, Info, 0x8113E0,
        (Glacier::RTP::ZPropertyInfo{TimeControlProperties::Original, &Glacier::RTP::cBase::Info, nullptr}));
    const Glacier::RTP::ZPropertyInfo& ZTimeMultEffectControl::GetProperties() const { return Info; }

    namespace
    {
        void ExchangeHitmanState(ZHitman3& hitman, Glacier::ISerializerStream& stream, bool saving)
        {
#define E(Group, Field) stream.Exchange(#Field, hitman.Group.Field)
            E(m_Actions, m_bChangingClothes);
            E(m_Actions, m_bChangingClothesAllowed);
            E(m_Actions, m_bSneaking);
            E(m_Actions, m_bStrangulating);
            E(m_Actions, m_bInjecting);
            E(m_Actions, m_bPunching);
            E(m_Actions, m_bPushing);
            // PC SaveObject 0x5FEB40 writes ChangingClothes under this token; LoadObject reads ClimbingHatch.
            stream.Exchange("m_bClimbingHatch", saving ? hitman.m_Actions.m_bChangingClothes : hitman.m_Actions.m_bClimbingHatch);
            E(m_Actions, m_fInjectingTime);
            E(m_Actions, m_bLockPicking);
            E(m_Enabled, m_bNightVisionEnabled);
            E(m_Enabled, m_bBinocularsEnabled);
            E(m_Enabled, m_bFacingEnabled);
            E(m_MovementLast, m_bIsInMotion);
            E(m_MovementLast, m_bIsWalking);
            E(m_MovementLast, m_bIsRunning);
            E(m_MovementLast, m_bIsCrouching);
            E(m_MovementLast, m_bIsSneaking);
            E(m_MovementLast, m_bIsCrouchSneaking);
            E(m_MovementLast, m_bIsOnLadder);
            E(m_MovementLast, m_bIsOnDrainPipe);
            E(m_MovementLast, m_bIsOnGuide);
            E(m_ForceFlags, m_bForceCrouch);
            E(m_ForceFlags, m_bDragPosForced);
#undef E
            uint8_t zone = static_cast<uint8_t>(hitman.m_eRoomZone);
            stream.Exchange("m_eRoomZone", zone);
            if (!saving) hitman.m_eRoomZone = static_cast<ESecurityZone>(zone);
            zone = static_cast<uint8_t>(hitman.m_eCustomZone);
            stream.Exchange("m_eCustomZone", zone);
            if (!saving) hitman.m_eCustomZone = static_cast<ESecurityZone>(zone);
            uint32_t rail = saving && hitman.m_RailInfo.pRailGeom ? hitman.m_RailInfo.pRailGeom->GetRef() : 0;
            stream.Exchange("m_RailInfo.pRailGeom", rail);
            if (!saving) hitman.m_RailInfo.pRailGeom = Glacier::ZGEOM::RefToPtr(rail);
            stream.ExchangeArray("m_RailInfo.vP1", hitman.m_RailInfo.vP1.Get(), 3);
            stream.ExchangeArray("m_RailInfo.vP2", hitman.m_RailInfo.vP2.Get(), 3);
            stream.ExchangeArray("m_RailInfo.vP3", hitman.m_RailInfo.vP3.Get(), 3);
            stream.ExchangeArray("m_RailInfo.vColiPt", hitman.m_RailInfo.vColiPt.Get(), 3);
        }
    }

    void ZHitman3::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        Glacier::ZPlayer::LoadObject(stream);
        if (!stream.TestStreamFilter(2)) return;
        ExchangeHitmanState(*this, stream, false);
        ZHM3MovementControl::LoadObject(stream);
        ZHM3InputControl::LoadObject(stream);
        ZHM3WeaponsControl::LoadObject(stream);
        ZHM3ActionControl::LoadObject(stream);
        ZASSERT(m_pTimeMultEffectControl);
        m_pTimeMultEffectControl->LoadObject(stream);
        bool hasCallback = false;
        stream.Exchange("hasAimTargetCallBack", hasCallback);
        if (hasCallback) m_AimTarget.SetCallBack(GetAimCallback());
    }
    void ZHitman3::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        Glacier::ZPlayer::SaveObject(stream);
        if (!stream.TestStreamFilter(2)) return;
        ExchangeHitmanState(*this, stream, true);
        ZHM3MovementControl::SaveObject(stream);
        ZHM3InputControl::SaveObject(stream);
        ZHM3WeaponsControl::SaveObject(stream);
        ZHM3ActionControl::SaveObject(stream);
        ZASSERT(m_pTimeMultEffectControl);
        m_pTimeMultEffectControl->SaveObject(stream);
        const auto callback = m_AimTarget.m_CallBack;
        bool hasCallback = callback.m_pCallback == GetAimCallback().m_pCallback
            && !callback.m_delta && !callback.m_vbtableOffset && !callback.lCallBackId;
        stream.Exchange("hasAimTargetCallBack", hasCallback);
        if (!hasCallback) ZASSERT(!callback.m_pCallback);
    }
}
