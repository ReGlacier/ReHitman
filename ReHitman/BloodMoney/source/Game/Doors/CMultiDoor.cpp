#include <BloodMoney/Game/Doors/CMultiDoor.h>

#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    CMultiDoor::CMultiDoor() = default;

    const Glacier::RTP::ZPropertyInfo& CMultiDoor::GetProperties() const { return Info; }
    void CMultiDoor::Init() { CDoorBase::Init(); }
    void CMultiDoor::Init2() { CDoorBase::Init2(); }
    void CMultiDoor::PostInit2() { CDoorBase::PostInit2(); }
    void CMultiDoor::FrameUpdate() { CDoorBase::FrameUpdate(); }
    void CMultiDoor::End() { CDoorBase::End(); }
    int32_t CMultiDoor::Command(Glacier::ZMSGID command, Glacier::ZDATA data) { return CDoorBase::Command(command, data); }
    void CMultiDoor::LoadObject(Glacier::IInputSerializerStream& stream) { Glacier::RTP::cBase::LoadObject(stream); CDoorBase::LoadObject(stream); }
    void CMultiDoor::SaveObject(Glacier::IOutputSerializerStream& stream) { Glacier::RTP::cBase::SaveObject(stream); CDoorBase::SaveObject(stream); }

    Glacier::ZGEOM& CMultiDoor::GetBaseGeom() { ZASSERT(m_pBaseGeom); return *m_pBaseGeom; }
    Glacier::ZEventBase* CMultiDoor::GetBaseEvent() { return this; }
    void CMultiDoor::FindRootNormal() { ZOpeningBase::FindRootNormal(); }
    void CMultiDoor::CreateAnimations(EDoorType type)
    {
        for (auto* child = static_cast<Glacier::ZGROUP&>(GetBaseGeom()).FirstChild();
            child; child = child->Next())
            AddDoorPart(type, child->GetRef());
    }

    void CMultiDoor::ExpandBounds(Glacier::ZMat3x3& mat, Glacier::ZVector3& center, Glacier::ZVector3& size, Glacier::ZBaseGeom* geom)
    {
        CDoorBase::ExpandBounds(mat, center, size, geom);
        ZASSERT(m_pBaseGeom);

        for (auto* child = static_cast<Glacier::ZGROUP*>(m_pBaseGeom)->FirstChild(); child; child = child->Next())
            VerifyCollision(child);
    }

    namespace cMultiDoorProperties
    {
        static Glacier::ZEnumEntry DoorTypeEntries[] = {
            {nullptr, static_cast<int>(EDoorType::Normal), "DT_NORMAL"},
            {&DoorTypeEntries[0], static_cast<int>(EDoorType::MatPosAnim), "DT_MATPOSANIM"},
            {&DoorTypeEntries[1], static_cast<int>(EDoorType::VertAnim), "DT_VERTANIM"}};
        static Glacier::ZEnumInfo DoorTypeInfo{&DoorTypeEntries[2], "EDoorType", sizeof(EDoorType)};

        static Glacier::ZEnumEntry InitialStateEntries[] = {
            {nullptr, static_cast<int>(EInitialDoorState::Closed), "IDS_CLOSED"},
            {&InitialStateEntries[0], static_cast<int>(EInitialDoorState::Open), "IDS_OPEN"},
            {&InitialStateEntries[1], static_cast<int>(EInitialDoorState::Locked), "IDS_LOCKED"}};
        static Glacier::ZEnumInfo InitialStateInfo{&InitialStateEntries[2], "EInitialDoorState", sizeof(EInitialDoorState)};

        static Glacier::ZEnumEntry OpenDirectionEntries[] = {
            {nullptr, static_cast<int>(EOpenDirection::Away), "AWAY"},
            {&OpenDirectionEntries[0], static_cast<int>(EOpenDirection::Towards), "TOWARDS"},
            {&OpenDirectionEntries[1], static_cast<int>(EOpenDirection::In), "_IN"},
            {&OpenDirectionEntries[2], static_cast<int>(EOpenDirection::Out), "_OUT"}};
        static Glacier::ZEnumInfo OpenDirectionInfo{&OpenDirectionEntries[3], "EOpenDirection", sizeof(EOpenDirection)};

        static Glacier::ZEnumEntry LockPickableEntries[] = {
            {nullptr, static_cast<int>(ELockPickable::Impossible), "IMPOSSIBLE"},
            {&LockPickableEntries[0], static_cast<int>(ELockPickable::Hard), "HARD"},
            {&LockPickableEntries[1], static_cast<int>(ELockPickable::Easy), "EASY"}};
        static Glacier::ZEnumInfo LockPickableInfo{&LockPickableEntries[2], "ELockPickable", sizeof(ELockPickable)};

        static Glacier::ZEnumEntry ShotResponseEntries[] = {
            {nullptr, static_cast<int>(EShotResponse::Nothing), "NOTHING"},
            {&ShotResponseEntries[0], static_cast<int>(EShotResponse::Open), "OPEN"},
            {&ShotResponseEntries[1], static_cast<int>(EShotResponse::Unlock), "UNLOCK"}};
        static Glacier::ZEnumInfo ShotResponseInfo{&ShotResponseEntries[2], "EShotResponse", sizeof(EShotResponse)};

        static Glacier::ZEnumEntry PenetrableByEntries[] = {
            {nullptr, static_cast<int>(EPenetrableBy::Nothing), "PNOTHING"},
            {&PenetrableByEntries[0], static_cast<int>(EPenetrableBy::All), "PALL"},
            {&PenetrableByEntries[1], static_cast<int>(EPenetrableBy::UpgradedAmmo), "PUPGRADEDAMMO"}};
        static Glacier::ZEnumInfo PenetrableByInfo{&PenetrableByEntries[2], "EPenetrableBy", sizeof(EPenetrableBy)};

        static Glacier::ZEnumEntry SoundStateEntries[] = {
            {nullptr, static_cast<int>(ESoundState::Serial), "SERIAL"},
            {&SoundStateEntries[0], static_cast<int>(ESoundState::Parallel), "PARALLEL"},
            {&SoundStateEntries[1], static_cast<int>(ESoundState::Open), "SSOPEN"},
            {&SoundStateEntries[2], static_cast<int>(ESoundState::Close), "SSCLOSE"},
            {&SoundStateEntries[3], static_cast<int>(ESoundState::Default), "SSDEFAULT"}};
        static Glacier::ZEnumInfo SoundStateInfo{&SoundStateEntries[4], "ESoundState", sizeof(ESoundState)};

        // PC 0x80C040..0x80C1B0. Offsets are relative to the ZSerializableBase
        // subobject, exactly as encoded by the original data-property descriptors.
        static Glacier::RTP::ZEnumProperty PenetrableBy{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_ePenetrableBy", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = reinterpret_cast<void*>(0x11C),
            .m_Info = &PenetrableByInfo};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB*> Protectors{
            .m_Node = {.m_Next = PenetrableBy, .m_Name = "m_pProtectors", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB_ptr,
            .m_Offset = reinterpret_cast<Glacier::REFTAB**>(0x64)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAction*> Action{
            .m_Node = {.m_Next = Protectors, .m_Name = "m_pAction", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAction_ptr,
            .m_Offset = reinterpret_cast<Glacier::ZAction**>(0x40)};
        static Glacier::RTP::ZDataProperty<float> SoundInsulation{
            .m_Node = {.m_Next = Action, .m_Name = "m_fSoundInsulation", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = reinterpret_cast<float*>(0x9C)};
        static Glacier::RTP::ZEnumProperty DoorType{
            .m_Node = {.m_Next = SoundInsulation, .m_Name = "m_eDoorType", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = reinterpret_cast<void*>(0x110),
            .m_Info = &DoorTypeInfo};
        static Glacier::RTP::ZEnumProperty StopSoundState{
            .m_Node = {.m_Next = DoorType, .m_Name = "m_eStopSoundState", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = reinterpret_cast<void*>(0x118),
            .m_Info = &SoundStateInfo};
        static Glacier::RTP::ZEnumProperty StartSoundState{
            .m_Node = {.m_Next = StopSoundState, .m_Name = "m_eStartSoundState", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = reinterpret_cast<void*>(0x114),
            .m_Info = &SoundStateInfo};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> SoundCloseLoop{
            .m_Node = {.m_Next = StartSoundState, .m_Name = "m_sndCloseLoop", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<Glacier::ZAUDIOREF*>(0x98)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> SoundOpenLoop{
            .m_Node = {.m_Next = SoundCloseLoop, .m_Name = "m_sndOpenLoop", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<Glacier::ZAUDIOREF*>(0x94)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> SoundOpened{
            .m_Node = {.m_Next = SoundOpenLoop, .m_Name = "m_sndOpened", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<Glacier::ZAUDIOREF*>(0x88)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> SoundClosed{
            .m_Node = {.m_Next = SoundOpened, .m_Name = "m_sndClosed", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<Glacier::ZAUDIOREF*>(0x90)};
        static Glacier::RTP::ZEnumProperty ShotResponse{
            .m_Node = {.m_Next = SoundClosed, .m_Name = "m_eShotResponse", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = reinterpret_cast<void*>(0x10C),
            .m_Info = &ShotResponseInfo};
        static Glacier::RTP::ZEnumProperty LockPickDifficulty{
            .m_Node = {.m_Next = ShotResponse, .m_Name = "m_eLockPickable", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = reinterpret_cast<void*>(0x108),
            .m_Info = &LockPickableInfo};
        static Glacier::RTP::ZDataProperty<Glacier::ZFILENAME> KeyCard{
            .m_Node = {.m_Next = LockPickDifficulty, .m_Name = "m_szKeyCard", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZFILENAME,
            .m_Offset = reinterpret_cast<Glacier::ZFILENAME*>(0x5C)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> SoundClose{
            .m_Node = {.m_Next = KeyCard, .m_Name = "m_sndClose", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<Glacier::ZAUDIOREF*>(0x8C)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> SoundOpen{
            .m_Node = {.m_Next = SoundClose, .m_Name = "m_sndOpen", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<Glacier::ZAUDIOREF*>(0x84)};
        static Glacier::RTP::ZEnumProperty OpenDirection{
            .m_Node = {.m_Next = SoundOpen, .m_Name = "m_eOpenDirection", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = reinterpret_cast<void*>(0x104),
            .m_Info = &OpenDirectionInfo};
        static Glacier::RTP::ZDataProperty<bool> NotifyGate{
            .m_Node = {.m_Next = OpenDirection, .m_Name = "m_bNotifyGate", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = reinterpret_cast<bool*>(0x32)};

        static Glacier::RTP::tVirtualTable<Glacier::RTP::ZVirtualEnumProperty<EInitialDoorState>> InitialStateTable{
            Glacier::RTP::LoadVirtualEnumProperty<EInitialDoorState>,
            Glacier::RTP::SaveVirtualEnumProperty<EInitialDoorState>};
        static Glacier::RTP::ZVirtualProperty<bool> KeyHole{
            .m_Node = {.m_Next = NotifyGate, .m_Name = "KeyHole", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CMultiDoor::*)(bool&)>(&CMultiDoor::GetKeyHole),
            .m_Set = static_cast<void (CMultiDoor::*)(const bool&)>(&CMultiDoor::SetKeyHole)};
        static Glacier::RTP::ZVirtualProperty<bool> SyncSound{
            .m_Node = {.m_Next = KeyHole, .m_Name = "SyncSound", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CMultiDoor::*)(bool&)>(&CMultiDoor::GetSyncSound),
            .m_Set = static_cast<void (CMultiDoor::*)(const bool&)>(&CMultiDoor::SetSyncSound)};
        static Glacier::RTP::ZVirtualProperty<bool> IgnoreBlockObj{
            .m_Node = {.m_Next = SyncSound, .m_Name = "IgnoreBlockObj", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CMultiDoor::*)(bool&)>(&CMultiDoor::GetIgnoreBlockObj),
            .m_Set = static_cast<void (CMultiDoor::*)(const bool&)>(&CMultiDoor::SetIgnoreBlockObj)};
        static Glacier::RTP::ZVirtualProperty<bool> HideAction{
            .m_Node = {.m_Next = IgnoreBlockObj, .m_Name = "HideAction", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CMultiDoor::*)(bool&)>(&CMultiDoor::GetHideAction),
            .m_Set = static_cast<void (CMultiDoor::*)(const bool&)>(&CMultiDoor::SetHideAction)};
        static Glacier::RTP::ZVirtualProperty<bool> AutoClose{
            .m_Node = {.m_Next = HideAction, .m_Name = "AutoClose", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CMultiDoor::*)(bool&)>(&CMultiDoor::GetAutoClose),
            .m_Set = static_cast<void (CMultiDoor::*)(const bool&)>(&CMultiDoor::SetAutoClose)};
        static Glacier::RTP::ZVirtualEnumProperty<EInitialDoorState> InitialDoorState{
            .m_Node = {.m_Next = AutoClose, .m_Name = "InitialDoorState", .m_Filter = 1},
            .m_VirtualTable = &InitialStateTable,
            .m_Get = static_cast<void (CMultiDoor::*)(EInitialDoorState&)>(&CMultiDoor::GetInitialState),
            .m_Set = static_cast<void (CMultiDoor::*)(const EInitialDoorState&)>(&CMultiDoor::SetInitialState),
            .m_Info = &InitialStateInfo};
    }

    DEFINE_ROUT_CLASS(CMultiDoor, ZGROUP, MultiDoor, 1184, 0, 0x0080C1C4, cMultiDoorProperties::InitialDoorState, Glacier::ZEventBase);
}
