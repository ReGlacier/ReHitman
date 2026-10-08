#include <BloodMoney/Game/Doors/CDoorBase.h>

#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZUniMemory.h>

namespace Hitman
{
    namespace
    {
        constexpr uint16_t BeingLockpicked = 1u << 0;
        constexpr uint16_t AutoClose = 1u << 2;
        constexpr uint16_t Locked = 1u << 3;
        constexpr uint16_t OpenSlow = 1u << 9;
    }

    void NearbyUser::Set(int32_t time, Glacier::ZREF actor, uint32_t direction, bool keepDoorOpen)
    {
        m_lTime = time;
        m_rActor = actor;
        m_lDirection = direction & 1;
        m_bKeepDoorOpen = keepDoorOpen ? 1u : 0u;
    }

    void NearbyUser::Reset()
    {
        m_lTime = 0;
        m_rActor = 0;
        m_lDirection &= ~1u;
        m_bKeepDoorOpen &= ~1u;
    }

    CDoorBase::CDoorBase()
        : m_pAction(nullptr)
        , m_fPercentOpen(0.0f)
        , m_fOpenTime(0.1f)
        , m_fNormalOpenTime(0.1f)
        , m_fSlowOpenTime(0.1f)
        , m_fPickLockProgress(0.0f)
        , m_fPauseEnd(0.0f)
        , m_iPathfinderDoorKeyMask(0)
        , m_pProtectors(nullptr)
        , m_DoorParts(4, 1)
        , m_sndOpen(0)
        , m_sndOpened(0)
        , m_sndClose(0)
        , m_sndClosed(0)
        , m_sndOpenLoop(0)
        , m_sndCloseLoop(0)
        , m_fSoundInsulation(1.0f)
        , m_rFirstSound(0)
        , m_rSecondSound(0)
        , m_rThirdSound(0)
        , m_rKeyCardReader(0)
        , m_rKeyCardReader2(0)
        , m_rLinkedDoor(0)
        , m_vOpenPosCen{}
        , m_vOpenSize{1.0f, 1.0f, 1.0f}
        , m_vOpenNegCen{}
        , m_vStartPos{}
        , m_qStartMat{}
        , m_Flags(AutoClose)
        , m_eDoorState(EDoorState::Closed)
        , m_eSoundState(ESoundState::Default)
        , m_eOpenDirection(EOpenDirection::Away)
        , m_eLockPickable(ELockPickable::Impossible)
        , m_eShotResponse(EShotResponse::Nothing)
        , m_eDoorType(EDoorType::Normal)
        , m_eStartSoundState(ESoundState::Parallel)
        , m_eStopSoundState(ESoundState::Serial)
        , m_ePenetrableBy(EPenetrableBy::Nothing)
        , m_lOpenedDirection(0)
        , m_fSwingStartTime(0.0f)
        , m_NearbyUser{}
    {
        for (NearbyUser& user : m_NearbyUser)
            user.Reset();
    }

    CDoorBase::~CDoorBase()
    {
        if (m_pProtectors)
            Glacier::REFTAB::DeleteReftab(m_pProtectors);
    }

    void CDoorBase::Init()
    {
        ZOpeningBase::Init();
        CreateAnimations(m_eDoorType);
        if (m_eDoorState == EDoorState::Open)
            SetPercentOpen(1.0f);
    }

    void CDoorBase::Init2()
    {
        ZOpeningBase::Init2();
        SetPercentOpen(m_eDoorState == EDoorState::Open ? 1.0f : m_fPercentOpen);
        CalcSizes();
        GetBaseGeom().GetRootPoint(m_vStartPos);
    }

    void CDoorBase::PostInit2()
    {
        GetBaseGeom().SetMoving(true);
    }

    void CDoorBase::SetPercentOpen(float percentOpen)
    {
        if (percentOpen < -1.0f)
            percentOpen = -1.0f;
        else if (percentOpen > 1.0f)
            percentOpen = 1.0f;
        m_fPercentOpen = percentOpen;
        Glacier::RefRun run;
        m_DoorParts.RunInitNxtRef(&run);
        while (uint32_t* part = m_DoorParts.RunNxtRefPtr(&run))
            (void)part;
    }

    void CDoorBase::CreateAnimations(EDoorType) {}
    void CDoorBase::DeleteAnimations() { m_DoorParts.Clear(); }

    void CDoorBase::ExchangeState(Glacier::ISerializerStream& stream)
    {
        if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            return;

        stream.Exchange("m_fPercentOpen", m_fPercentOpen);
        stream.Exchange("m_fOpenTime", m_fOpenTime);
        stream.Exchange("m_fNormalOpenTime", m_fNormalOpenTime);
        stream.Exchange("m_fSlowOpenTime", m_fSlowOpenTime);
        stream.Exchange("m_fSwingStartTime", m_fSwingStartTime);
        stream.Exchange("m_fPickLockProgress", m_fPickLockProgress);
        stream.Exchange("m_fPauseEnd", m_fPauseEnd);
        stream.Exchange("m_rFirstSound", m_rFirstSound);
        stream.Exchange("m_rSecondSound", m_rSecondSound);
        stream.Exchange("m_rThirdSound", m_rThirdSound);

        bool flag = (m_Flags & BeingLockpicked) != 0;
        stream.Exchange("m_bBeingLockpicked", flag);
        m_Flags = flag ? m_Flags | BeingLockpicked : m_Flags & ~BeingLockpicked;
        flag = (m_Flags & (1u << 1)) != 0;
        stream.Exchange("m_bHitmanOperator", flag);
        m_Flags = flag ? m_Flags | (1u << 1) : m_Flags & ~(1u << 1);
        flag = (m_Flags & Locked) != 0;
        stream.Exchange("m_bLocked", flag);
        m_Flags = flag ? m_Flags | Locked : m_Flags & ~Locked;
        flag = (m_Flags & (1u << 7)) != 0;
        stream.Exchange("m_bIgnoreBlockingObject", flag);
        m_Flags = flag ? m_Flags | (1u << 7) : m_Flags & ~(1u << 7);
        flag = (m_Flags & (1u << 8)) != 0;
        stream.Exchange("m_bOpenedByShot", flag);
        m_Flags = flag ? m_Flags | (1u << 8) : m_Flags & ~(1u << 8);
        flag = (m_Flags & OpenSlow) != 0;
        stream.Exchange("m_bOpenSlow", flag);
        m_Flags = flag ? m_Flags | OpenSlow : m_Flags & ~OpenSlow;
        flag = (m_Flags & (1u << 10)) != 0;
        stream.Exchange("m_bHitmanSneaking", flag);
        m_Flags = flag ? m_Flags | (1u << 10) : m_Flags & ~(1u << 10);
        flag = (m_Flags & AutoClose) != 0;
        stream.Exchange("m_bAutoClose", flag);
        m_Flags = flag ? m_Flags | AutoClose : m_Flags & ~AutoClose;

        int32_t openedDirection = m_lOpenedDirection;
        stream.Exchange("m_lOpenedDirection", openedDirection);
        m_lOpenedDirection = static_cast<int8_t>(openedDirection);
        uint32_t value = static_cast<uint32_t>(m_eDoorState);
        stream.Exchange("m_eDoorState", value);
        m_eDoorState = static_cast<EDoorState>(value);
        value = static_cast<uint32_t>(m_eSoundState);
        stream.Exchange("m_eSoundState", value);
        m_eSoundState = static_cast<ESoundState>(value);
        value = static_cast<uint32_t>(m_eLockPickable);
        stream.Exchange("m_eLockPickable", value);
        m_eLockPickable = static_cast<ELockPickable>(value);

        for (NearbyUser& user : m_NearbyUser)
        {
            stream.Exchange("time", user.m_lTime);
            stream.Exchange("actor", user.m_rActor);
            flag = (user.m_lDirection & 1) != 0;
            stream.Exchange("direction", flag);
            user.m_lDirection = flag ? user.m_lDirection | 1 : user.m_lDirection & ~1u;
            flag = (user.m_bKeepDoorOpen & 1) != 0;
            stream.Exchange("keepDoorOpen", flag);
            user.m_bKeepDoorOpen = flag ? user.m_bKeepDoorOpen | 1 : user.m_bKeepDoorOpen & ~1u;
        }
    }

    void CDoorBase::LoadObject(Glacier::IInputSerializerStream& stream) { ExchangeState(stream); }
    void CDoorBase::SaveObject(Glacier::IOutputSerializerStream& stream) { ExchangeState(stream); }
    void CDoorBase::ExpandBounds(Glacier::ZMat3x3&, Glacier::ZVector3&, Glacier::ZVector3&, Glacier::ZBaseGeom*) {}
    void CDoorBase::End() { DeleteAnimations(); }

    void CDoorBase::RegisterNearbyUser(Glacier::ZGEOM* user, int side, bool hitman)
    {
        if (!user) return;
        for (NearbyUser& entry : m_NearbyUser)
        {
            if (!entry.m_rActor)
            {
                entry.Set(0, user->GetRef(), static_cast<uint32_t>(side), hitman);
                return;
            }
        }
    }

    void CDoorBase::UnregisterNearbyUser(Glacier::ZGEOM* user)
    {
        if (!user) return;
        for (NearbyUser& entry : m_NearbyUser)
            if (entry.m_rActor == user->GetRef())
                entry.Reset();
    }

    void CDoorBase::GetUserInFrontOfMe(Glacier::ZGEOM*, SDoorUserInfo& info)
    {
        info = {};
        for (const NearbyUser& entry : m_NearbyUser)
        {
            if (entry.m_rActor)
            {
                info.m_rUser = entry.m_rActor;
                info.m_lDirection = static_cast<int32_t>(entry.m_lDirection & 1);
                info.m_bKeepDoorOpen = (entry.m_bKeepDoorOpen & 1) != 0;
                return;
            }
        }
    }

    bool CDoorBase::HasNearbyUser() const { for (const NearbyUser& e : m_NearbyUser) if (e.m_rActor) return true; return false; }
    bool CDoorBase::KeepDoorOpen() const { for (const NearbyUser& e : m_NearbyUser) if (e.m_rActor && (e.m_bKeepDoorOpen & 1)) return true; return false; }
    void CDoorBase::CheckForNearbyUserTimeouts() {}
    void CDoorBase::AddDoorPart(EDoorType, uint32_t ref) { m_DoorParts.AddUnique(ref); }
    void CDoorBase::CalcBox(float, float*, float*) {}
    Glacier::ZBaseGeom* CDoorBase::FindColiObject(Glacier::ZBaseGeom* geom) { return geom; }
    void CDoorBase::VerifyCollision(Glacier::ZBaseGeom*) {}
    void CDoorBase::OpenGates() { AdjustOpenness(m_fPercentOpen, m_fSoundInsulation); }
    void CDoorBase::CloseGates() { AdjustOpenness(0.0f, m_fSoundInsulation); }
    Glacier::ZBaseGeom* CDoorBase::BlockingObject(int) { return (m_Flags & (1u << 7)) ? nullptr : FindColiObject(GetBaseGeom().m_baseGeom); }
    void CDoorBase::Open(int direction) { m_lOpenedDirection = static_cast<int8_t>(direction); m_eDoorState = EDoorState::Open; SetPercentOpen(1.0f); OnOpened(); }
    void CDoorBase::Close() { m_eDoorState = EDoorState::Closed; SetPercentOpen(0.0f); OnClosed(); }
    void CDoorBase::OnClosed() { CloseGates(); }
    void CDoorBase::OnOpened() { OpenGates(); }
    void CDoorBase::OpenSound() { m_eSoundState = ESoundState::Open; }
    void CDoorBase::CloseSound() { m_eSoundState = ESoundState::Close; }
    void CDoorBase::StopSound(uint32_t) {}
    Glacier::SREF CDoorBase::PlaySound(uint32_t) { return 0; }
    void CDoorBase::CalcSizes() { GetBaseGeom().GetSize(m_vOpenSize); }
    Glacier::ZROOM* CDoorBase::GetCurrentRoom() { return GetBaseGeom().m_baseGeom ? GetBaseGeom().m_baseGeom->GetOwnerRoom() : nullptr; }

    bool CDoorBase::CanOpen(Glacier::ZGEOM*) const { return !IsLocked(); }
    bool CDoorBase::CanClose(Glacier::ZGEOM*) const { return true; }
    bool CDoorBase::CanUnlock(Glacier::ZGEOM*) const { return IsLocked(); }
    bool CDoorBase::CanLockUnlock(Glacier::ZGEOM*) const { return m_pProtectors == nullptr || m_pProtectors->Count() == 0; }
    bool CDoorBase::RequestPickLock(Glacier::ZGEOM*) { if (m_eLockPickable == ELockPickable::Impossible) return false; m_Flags |= BeingLockpicked; return true; }
    void CDoorBase::AddProtector(uint32_t ref) { if (!m_pProtectors) m_pProtectors = Glacier::REFTAB::MakeReftab(4, 0); m_pProtectors->AddUnique(ref); }
    void CDoorBase::RemoveProtector(uint32_t ref) { if (m_pProtectors) m_pProtectors->RemoveIfExists(ref); }
    bool CDoorBase::IsItemInInventory(Glacier::ZGEOM*, const char*, bool) const { return false; }
    bool CDoorBase::IsLocked() const { return (m_Flags & Locked) != 0; }
    void CDoorBase::Lock() { m_Flags |= Locked; }
    void CDoorBase::Unlock() { m_Flags &= ~Locked; }
    const Glacier::REFTAB* CDoorBase::GetProtectors() const { return m_pProtectors; }
    EDoorState CDoorBase::GetState() const { return m_eDoorState; }
    float CDoorBase::GetPercentOpen() const { return m_fPercentOpen; }
    bool CDoorBase::RequestOpen(Glacier::ZGEOM* user) { if (!CanOpen(user)) return false; Open(1); return true; }
    bool CDoorBase::RequestClose(Glacier::ZGEOM* user) { if (!CanClose(user)) return false; Close(); return true; }
    bool CDoorBase::RequestUnlock(Glacier::ZGEOM* user) { if (!CanUnlock(user)) return false; Unlock(); return true; }
    bool CDoorBase::RequestLock(Glacier::ZGEOM* user) { if (!CanLockUnlock(user)) return false; Lock(); return true; }
    bool CDoorBase::DoItSlow(Glacier::ZGEOM*) const { return (m_Flags & OpenSlow) != 0; }
    void CDoorBase::SetPause(float duration) { m_fPauseEnd = duration; }
    void CDoorBase::UnPause() { m_fPauseEnd = 0.0f; }
    void CDoorBase::FrameUpdate() { CheckForNearbyUserTimeouts(); }
    void CDoorBase::GetInitialState(EInitialDoorState& state)
    {
        state = IsLocked() ? EInitialDoorState::Locked
                           : (m_eDoorState == EDoorState::Open ? EInitialDoorState::Open : EInitialDoorState::Closed);
    }
    void CDoorBase::SetInitialState(const EInitialDoorState& state)
    {
        m_eDoorState = state == EInitialDoorState::Open ? EDoorState::Open : EDoorState::Closed;
        if (state == EInitialDoorState::Locked)
            Lock();
        else
            Unlock();
    }

    void CDoorBase::GetAutoClose(bool& value) { value = (m_Flags & AutoClose) != 0; }
    void CDoorBase::SetAutoClose(const bool& value) { m_Flags = value ? m_Flags | AutoClose : m_Flags & ~AutoClose; }
    void CDoorBase::GetHideAction(bool& value) { value = (m_Flags & (1u << 5)) != 0; }
    void CDoorBase::SetHideAction(const bool& value) { m_Flags = value ? m_Flags | (1u << 5) : m_Flags & ~(1u << 5); }
    void CDoorBase::GetIgnoreBlockObj(bool& value) { value = (m_Flags & (1u << 7)) != 0; }
    void CDoorBase::SetIgnoreBlockObj(const bool& value) { m_Flags = value ? m_Flags | (1u << 7) : m_Flags & ~(1u << 7); }
    void CDoorBase::GetSyncSound(bool& value) { value = (m_Flags & (1u << 6)) != 0; }
    void CDoorBase::SetSyncSound(const bool& value) { m_Flags = value ? m_Flags | (1u << 6) : m_Flags & ~(1u << 6); }
    void CDoorBase::GetKeyHole(bool& value) { value = (m_Flags & (1u << 4)) != 0; }
    void CDoorBase::SetKeyHole(const bool& value) { m_Flags = value ? m_Flags | (1u << 4) : m_Flags & ~(1u << 4); }

    int32_t CDoorBase::Command(Glacier::ZMSGID, Glacier::ZDATA) { return 0; }
}
