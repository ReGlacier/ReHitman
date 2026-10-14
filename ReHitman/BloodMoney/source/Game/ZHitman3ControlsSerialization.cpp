#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/CEaseInOut.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>

namespace Hitman
{
    namespace EaseProperties
    {
        using namespace Glacier::RTP;
        static ZDataProperty<bool> Active{{nullptr, nullptr, 2}, &VirtualTables::Data_bool, CLASS_PROPERTY(CEaseInOut, m_bActive)};
        static ZDataProperty<float> Value{{Active, nullptr, 2}, &VirtualTables::Data_float, CLASS_PROPERTY(CEaseInOut, m_fValue)};
        static ZDataProperty<float> Diff{{Value, nullptr, 2}, &VirtualTables::Data_float, CLASS_PROPERTY(CEaseInOut, m_fDiff)};
        static ZDataProperty<float> Off{{Diff, nullptr, 2}, &VirtualTables::Data_float, CLASS_PROPERTY(CEaseInOut, m_fValueOff)};
        static ZDataProperty<float> On{{Off, nullptr, 2}, &VirtualTables::Data_float, CLASS_PROPERTY(CEaseInOut, m_fValueOn)};
    }
    Glacier::RTP::ZPropertyInfo CEaseInOut::Info{EaseProperties::On, &Glacier::RTP::cBase::Info, nullptr};
    const Glacier::RTP::ZPropertyInfo& CEaseInOut::GetProperties() const { return Info; }
    namespace
    {
        void ExchangeInput(ZHM3InputControl& input, Glacier::ISerializerStream& stream)
        {
            if (!stream.TestStreamFilter(2)) return;
            stream.Exchange("m_bActive", input.m_bActive);
            stream.Exchange("m_fCutSeqTime", input.m_fCutSeqTime);
        }
        void ExchangeMovement(ZHM3MovementControl& control, Glacier::ISerializerStream& stream)
        {
            stream.Exchange("m_bDisableMovement", control.m_bDisableMovement);
            stream.Exchange("m_fMovementSpeedPrc", control.m_fMovementSpeedPrc);
            stream.Exchange("m_bStrafeModeActive", control.m_bStrafeModeActive);
            stream.Exchange("m_bNoTurnStrafeMode", control.m_bNoTurnStrafeMode);
            stream.Exchange("m_bForceFaceCamera", control.m_bForceFaceCamera);
            stream.Exchange("m_fTurnToWalkAngle", control.m_fTurnToWalkAngle);
        }
        void ExchangeWeapons(ZHM3WeaponsControl& control, Glacier::ISerializerStream& stream, bool saving)
        {
            if (!stream.TestStreamFilter(2)) return;
            float time = saving ? static_cast<float>(control.m_ttLastAttackTime.secs) * 0.0009765625f : 0.0f;
            stream.Exchange("m_ttLastAttackTime", time);
            if (!saving) control.m_ttLastAttackTime.secs = static_cast<int32_t>(time * 1024.0f);
            bool value = control.m_Flags.m_bFireLock;
            stream.Exchange("m_bFireLock", value); control.m_Flags.m_bFireLock = value;
            value = control.m_Flags.m_bFireTargetCallBackWait;
            stream.Exchange("m_bFireTargetCallBackWait", value); control.m_Flags.m_bFireTargetCallBackWait = value;
            value = control.m_Flags.m_bHumanShieldAimModeActive;
            stream.Exchange("m_bHumanShieldAimModeActive", value); control.m_Flags.m_bHumanShieldAimModeActive = value;
            value = control.m_DualFlags.m_bDualActionEnabled;
            stream.Exchange("m_bDualActionEnabled", value); control.m_DualFlags.m_bDualActionEnabled = value;
            stream.Exchange("m_iNumberOfAmmoClips", control.m_iNumberOfAmmoClips);
            stream.Exchange("m_iProjectilesInMagazine", control.m_iProjectilesInMagazine);
            stream.Exchange("m_iPrevProjectilesInMagazine", control.m_iPrevProjectilesInMagazine);
            stream.Exchange("m_iNrAmmoProjectiles", control.m_iNrAmmoProjectiles);
            uint32_t ref = saving && control.m_pAimLastTarget ? control.m_pAimLastTarget->GetRef() : 0;
            stream.Exchange("m_pAimLastTarget", ref);
            if (!saving) control.m_pAimLastTarget = Glacier::ZGEOM::RefToPtr(ref);
            stream.Exchange("m_fTargetDistance", control.m_fTargetDistance);
        }
    }
    void ZHM3InputControl::LoadObject(Glacier::IInputSerializerStream& stream) { ExchangeInput(*this, stream); }
    void ZHM3InputControl::SaveObject(Glacier::IOutputSerializerStream& stream) { ExchangeInput(*this, stream); }
    void ZHM3MovementControl::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        if (!stream.TestStreamFilter(2)) return;
        ExchangeMovement(*this, stream);
        m_pControlMouseStrafe->LoadObject(stream);
        m_pControlMouse->LoadObject(stream);
        m_pControlConsoleStrafe->LoadObject(stream);
        m_pControlConsole->LoadObject(stream);
        m_pTurnEaseInOut->LoadObject(stream);
    }
    void ZHM3MovementControl::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        if (!stream.TestStreamFilter(2)) return;
        ExchangeMovement(*this, stream);
        m_pControlMouseStrafe->SaveObject(stream);
        m_pControlMouse->SaveObject(stream);
        m_pControlConsoleStrafe->SaveObject(stream);
        m_pControlConsole->SaveObject(stream);
        m_pTurnEaseInOut->SaveObject(stream);
    }
    void ZHM3WeaponsControl::LoadObject(Glacier::IInputSerializerStream& stream) { ExchangeWeapons(*this, stream, false); }
    void ZHM3WeaponsControl::SaveObject(Glacier::IOutputSerializerStream& stream) { ExchangeWeapons(*this, stream, true); }
    // PC ZHM3ActionControl vtable 0x793BA4 has two genuine nullsub_4 entries.
    void ZHM3ActionControl::LoadObject(Glacier::IInputSerializerStream&) {}
    void ZHM3ActionControl::SaveObject(Glacier::IOutputSerializerStream&) {}
}
