#include <BloodMoney/Game/OnLevel/ZCheckInsideRoom.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC 0x5DE9E0 leaves both message IDs and tail padding to the property loader.
    ZCheckInsideRoom::ZCheckInsideRoom()
        : m_Rooms(1, 0), m_rWatchedObject(0), m_Recipients(1, 0),
          m_pHitman(nullptr), m_pActor(nullptr), m_pLastRoom(nullptr), m_bInside(false)
    {
    }

    // PC 0x5DEB80; deleting wrapper 0x5DEB50.
    ZCheckInsideRoom::~ZCheckInsideRoom() = default;

    // PC 0x5DEA50.
    const Glacier::RTP::ZPropertyInfo& ZCheckInsideRoom::GetProperties() const
    {
        return Info;
    }

    // PC 0x5DEBE0 resolves the actor first, then resolves the ref again for Hitman.
    void ZCheckInsideRoom::PostInit()
    {
        auto* object = Glacier::ZGEOM::RefToPtr(m_rWatchedObject);
        if (object && object->IsDerivedFrom<ZHM3Actor>())
        {
            m_pActor = static_cast<ZHM3Actor*>(object);
            return;
        }

        object = Glacier::ZGEOM::RefToPtr(m_rWatchedObject);
        if (object && object->IsDerivedFrom<ZHitman3>())
            m_pHitman = static_cast<ZHitman3*>(object);
        else
            Remove();
    }

    // PC 0x5DEA60 uses the owner's reference-target SendCommand overload.
    void ZCheckInsideRoom::SendRoomMessage(Glacier::ZMSGID message)
    {
        Glacier::RefRun run;
        m_Recipients.RunInitNxtRef(&run);
        for (auto recipient = m_Recipients.RunNxtRef(&run); run;
             recipient = m_Recipients.RunNxtRef(&run))
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(recipient, message, nullptr);
        }
    }

    // PC 0x5DEC60. Actor wins if both cached pointers are set; the native
    // implementation requires a valid watched character and a non-null new room.
    void ZCheckInsideRoom::TimeUpdate()
    {
        Glacier::ZGEOM* room = m_pActor ? m_pActor->m_pCurrentRoom : m_pHitman->m_pCurrentRoom;
        if (room == m_pLastRoom)
            return;

        m_pLastRoom = room;
        const auto roomRef = room->GetRef();
        bool inside = false;
        Glacier::RefRun run;
        m_Rooms.RunInitNxtRef(&run);
        for (auto reference = m_Rooms.RunNxtRef(&run); run;
             reference = m_Rooms.RunNxtRef(&run))
        {
            if (reference == roomRef)
            {
                inside = true;
                break;
            }
        }

        if (inside && !m_bInside)
        {
            m_bInside = true;
            SendRoomMessage(m_msgEnter);
        }
        else if (!inside && m_bInside)
        {
            m_bInside = false;
            SendRoomMessage(m_msgLeave);
        }
    }

    namespace CheckInsideRoomProperties
    {
        using namespace Glacier;
        using namespace Glacier::RTP;

        static ZDataProperty<bool> Inside{
            {nullptr, nullptr, 2}, &VirtualTables::Data_bool,
            CLASS_PROPERTY(ZCheckInsideRoom, m_bInside)};
        static ZDataProperty<ZGEOM*> LastRoom{
            {Inside, nullptr, 2}, &VirtualTables::Data_ZGEOM_ptr,
            CLASS_PROPERTY(ZCheckInsideRoom, m_pLastRoom)};
        static ZDataProperty<ZMsg> LeaveMessage{
            {LastRoom, nullptr, 1}, &VirtualTables::Data_ZMsg,
            reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZCheckInsideRoom, m_msgLeave))};
        static ZDataProperty<ZMsg> EnterMessage{
            {LeaveMessage, nullptr, 1}, &VirtualTables::Data_ZMsg,
            reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZCheckInsideRoom, m_msgEnter))};
        static ZDataProperty<REFTAB> Recipients{
            {EnterMessage, nullptr, 1}, &VirtualTables::Data_REFTAB,
            CLASS_PROPERTY(ZCheckInsideRoom, m_Recipients)};
        static ZDataProperty<ZGEOMREF> WatchedObject{
            {Recipients, nullptr, 1}, &VirtualTables::Data_ZGEOMREF,
            reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZCheckInsideRoom, m_rWatchedObject))};
        static ZDataProperty<REFTAB> Rooms{
            {WatchedObject, nullptr, 1}, &VirtualTables::Data_REFTAB,
            CLASS_PROPERTY(ZCheckInsideRoom, m_Rooms)};
    }

    // PC registrar 0x745430, class info 0x9B0A70; aliases 0x745470/0x745490.
    DEFINE_ROUT_CLASS_NAMED(ZCheckInsideRoom, ZGEOM, CheckInsideRoom, 8, 0,
        0x814F34, CheckInsideRoomProperties::Rooms, Glacier::ZEventBase, nullptr);
}
