#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Glacier
{
    class ZRoomShotActivateList : public CBaseEvent<ZROOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZRoomShotActivateList, ZROOM, RoomShotActivateList, 32, 0);
        STATIC_CLASS_VAR(ZRoomShotActivateList, ZMessageResolver, m_msgGetList);

        ZRoomShotActivateList();
        ~ZRoomShotActivateList() override = default;

        const RTP::ZPropertyInfo& GetProperties() const override;
        int Command(ZMSGID command, ZDATA data) override;

        REFTAB m_List;
    };

    RE_VERIFY_SIZE(ZRoomShotActivateList, 0x4C);
    RE_VERIFY_OFFSET(ZRoomShotActivateList, m_List, 0x30);
}
