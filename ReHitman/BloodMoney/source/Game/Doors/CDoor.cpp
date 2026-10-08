#include <BloodMoney/Game/Doors/CDoor.h>

#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    CDoor::CDoor() = default;

    const Glacier::RTP::ZPropertyInfo& CDoor::GetProperties() const { return Info; }
    void CDoor::Init() { CDoorBase::Init(); }
    void CDoor::Init2() { CDoorBase::Init2(); }
    void CDoor::PostInit2() { CDoorBase::PostInit2(); }
    void CDoor::FrameUpdate() { CDoorBase::FrameUpdate(); }
    void CDoor::End() { CDoorBase::End(); }
    int32_t CDoor::Command(Glacier::ZMSGID command, Glacier::ZDATA data) { return CDoorBase::Command(command, data); }
    void CDoor::LoadObject(Glacier::IInputSerializerStream& stream) { Glacier::RTP::cBase::LoadObject(stream); CDoorBase::LoadObject(stream); }
    void CDoor::SaveObject(Glacier::IOutputSerializerStream& stream) { Glacier::RTP::cBase::SaveObject(stream); CDoorBase::SaveObject(stream); }

    Glacier::ZGEOM& CDoor::GetBaseGeom() { ZASSERT(m_pBaseGeom); return *m_pBaseGeom; }
    Glacier::ZEventBase* CDoor::GetBaseEvent() { return this; }
    void CDoor::FindRootNormal() { ZOpeningBase::FindRootNormal(); }

    void CDoor::ExpandBounds(Glacier::ZMat3x3& mat, Glacier::ZVector3& center, Glacier::ZVector3& size, Glacier::ZBaseGeom* geom)
    {
        CDoorBase::ExpandBounds(mat, center, size, geom);
        VerifyCollision(m_pBaseGeom ? m_pBaseGeom->m_baseGeom : nullptr);
    }

    namespace cDoorProperties
    {
        static Glacier::RTP::ZDataProperty<int> DoorType{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_eDoorType", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = reinterpret_cast<int*>(0x114)};
        static Glacier::RTP::ZDataProperty<int> LockPickable{
            .m_Node = {.m_Next = DoorType, .m_Name = "m_eLockPickable", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = reinterpret_cast<int*>(0x10C)};
        static Glacier::RTP::ZDataProperty<float> SoundInsulation{
            .m_Node = {.m_Next = LockPickable, .m_Name = "m_fSoundInsulation", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = reinterpret_cast<float*>(0xA0)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> SoundClosed{
            .m_Node = {.m_Next = SoundInsulation, .m_Name = "m_sndClosed", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<Glacier::ZAUDIOREF*>(0x94)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> SoundClose{
            .m_Node = {.m_Next = SoundClosed, .m_Name = "m_sndClose", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<Glacier::ZAUDIOREF*>(0x90)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> SoundOpened{
            .m_Node = {.m_Next = SoundClose, .m_Name = "m_sndOpened", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<Glacier::ZAUDIOREF*>(0x8C)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> SoundOpen{
            .m_Node = {.m_Next = SoundOpened, .m_Name = "m_sndOpen", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = reinterpret_cast<Glacier::ZAUDIOREF*>(0x88)};
        static Glacier::RTP::ZDataProperty<Glacier::ZRTString> KeyCard{
            .m_Node = {.m_Next = SoundOpen, .m_Name = "m_szKeyCard", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZRTString,
            .m_Offset = reinterpret_cast<Glacier::ZRTString*>(0x60)};
        static Glacier::RTP::ZDataProperty<float> SlowOpenTime{
            .m_Node = {.m_Next = KeyCard, .m_Name = "m_fSlowOpenTime", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = reinterpret_cast<float*>(0x54)};
        static Glacier::RTP::ZDataProperty<float> NormalOpenTime{
            .m_Node = {.m_Next = SlowOpenTime, .m_Name = "m_fNormalOpenTime", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = reinterpret_cast<float*>(0x50)};
        static Glacier::RTP::ZDataProperty<float> OpenTime{
            .m_Node = {.m_Next = NormalOpenTime, .m_Name = "m_fOpenTime", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = reinterpret_cast<float*>(0x4C)};

        static Glacier::ZEnumEntry InitialStateEntries[] = {
            {nullptr, static_cast<int>(EInitialDoorState::Closed), "IDS_CLOSED"},
            {&InitialStateEntries[0], static_cast<int>(EInitialDoorState::Open), "IDS_OPEN"},
            {&InitialStateEntries[1], static_cast<int>(EInitialDoorState::Locked), "IDS_LOCKED"}};
        static Glacier::ZEnumInfo InitialStateInfo{&InitialStateEntries[2], "EInitialDoorState", sizeof(EInitialDoorState)};
        static Glacier::RTP::tVirtualTable<Glacier::RTP::ZVirtualEnumProperty<EInitialDoorState>> InitialStateTable{
            Glacier::RTP::LoadVirtualEnumProperty<EInitialDoorState>,
            Glacier::RTP::SaveVirtualEnumProperty<EInitialDoorState>};

        static Glacier::RTP::ZVirtualProperty<bool> KeyHole{
            .m_Node = {.m_Next = OpenTime, .m_Name = "KeyHole", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CDoor::*)(bool&)>(&CDoor::GetKeyHole),
            .m_Set = static_cast<void (CDoor::*)(const bool&)>(&CDoor::SetKeyHole)};
        static Glacier::RTP::ZVirtualProperty<bool> SyncSound{
            .m_Node = {.m_Next = KeyHole, .m_Name = "SyncSound", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CDoor::*)(bool&)>(&CDoor::GetSyncSound),
            .m_Set = static_cast<void (CDoor::*)(const bool&)>(&CDoor::SetSyncSound)};
        static Glacier::RTP::ZVirtualProperty<bool> IgnoreBlockObj{
            .m_Node = {.m_Next = SyncSound, .m_Name = "IgnoreBlockObj", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CDoor::*)(bool&)>(&CDoor::GetIgnoreBlockObj),
            .m_Set = static_cast<void (CDoor::*)(const bool&)>(&CDoor::SetIgnoreBlockObj)};
        static Glacier::RTP::ZVirtualProperty<bool> HideAction{
            .m_Node = {.m_Next = IgnoreBlockObj, .m_Name = "HideAction", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CDoor::*)(bool&)>(&CDoor::GetHideAction),
            .m_Set = static_cast<void (CDoor::*)(const bool&)>(&CDoor::SetHideAction)};
        static Glacier::RTP::ZVirtualProperty<bool> AutoClose{
            .m_Node = {.m_Next = HideAction, .m_Name = "AutoClose", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = static_cast<void (CDoor::*)(bool&)>(&CDoor::GetAutoClose),
            .m_Set = static_cast<void (CDoor::*)(const bool&)>(&CDoor::SetAutoClose)};
        static Glacier::RTP::ZVirtualEnumProperty<EInitialDoorState> InitialState{
            .m_Node = {.m_Next = AutoClose, .m_Name = "InitialState", .m_Filter = 1},
            .m_VirtualTable = &InitialStateTable,
            .m_Get = static_cast<void (CDoor::*)(EInitialDoorState&)>(&CDoor::GetInitialState),
            .m_Set = static_cast<void (CDoor::*)(const EInitialDoorState&)>(&CDoor::SetInitialState),
            .m_Info = &InitialStateInfo};
    }

    DEFINE_ROUT_CLASS(CDoor, ZGEOM, SingleDoor, 0x4A0, 0, 0x0080C034, cDoorProperties::InitialState, Glacier::ZEventBase);
}
