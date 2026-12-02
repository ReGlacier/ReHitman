#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Hitman
{
    class ZRoomShatterList : public Glacier::CBaseEvent<Glacier::ZROOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZRoomShatterList, ZROOM, RoomShatterList, 32, 0);
        STATIC_CLASS_VAR(ZRoomShatterList, Glacier::ZMessageResolver, m_msgGetList);

        ZRoomShatterList();
        ~ZRoomShatterList() override = default;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        Glacier::REFTAB m_List;
    };

    RE_VERIFY_SIZE(ZRoomShatterList, 0x4C);
    RE_VERIFY_OFFSET(ZRoomShatterList, m_List, 0x30);
}
