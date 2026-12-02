#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Hitman
{
    class ZHitman3;
    class ZHM3Actor;

    class ZCheckInsideRoom : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZCheckInsideRoom);

        ZCheckInsideRoom();
        ~ZCheckInsideRoom() override;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void PostInit() override;
        void TimeUpdate() override;

        void SendRoomMessage(Glacier::ZMSGID message);

        Glacier::REFTAB m_Rooms;
        Glacier::ZREF m_rWatchedObject;
        Glacier::REFTAB m_Recipients;
        uint16_t m_msgEnter;
        uint16_t m_msgLeave;
        ZHitman3* m_pHitman;
        ZHM3Actor* m_pActor;
        Glacier::ZGEOM* m_pLastRoom;
        bool m_bInside;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZCheckInsideRoom, 0x80);
    RE_VERIFY_OFFSET(ZCheckInsideRoom, m_Rooms, 0x30);
    RE_VERIFY_OFFSET(ZCheckInsideRoom, m_rWatchedObject, 0x4C);
    RE_VERIFY_OFFSET(ZCheckInsideRoom, m_Recipients, 0x50);
    RE_VERIFY_OFFSET(ZCheckInsideRoom, m_msgEnter, 0x6C);
    RE_VERIFY_OFFSET(ZCheckInsideRoom, m_msgLeave, 0x6E);
    RE_VERIFY_OFFSET(ZCheckInsideRoom, m_pHitman, 0x70);
    RE_VERIFY_OFFSET(ZCheckInsideRoom, m_pActor, 0x74);
    RE_VERIFY_OFFSET(ZCheckInsideRoom, m_pLastRoom, 0x78);
    RE_VERIFY_OFFSET(ZCheckInsideRoom, m_bInside, 0x7C);
}
