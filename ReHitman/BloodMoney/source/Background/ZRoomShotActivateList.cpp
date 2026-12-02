#include <BloodMoney/Background/ZRoomShotActivateList.h>

namespace Glacier
{
    ZRoomShotActivateList::ZRoomShotActivateList()
        : m_List(4, 0)
    {
    }

    const RTP::ZPropertyInfo& ZRoomShotActivateList::GetProperties() const
    {
        return Info;
    }

    int ZRoomShotActivateList::Command(ZMSGID command, ZDATA data)
    {
        ZASSERT(m_msgGetList.m_MessageID != 0);
        if (command == m_msgGetList)
        {
            ZASSERT(data);
            *static_cast<REFTAB**>(data) = &m_List;
        }
        return 0;
    }

    DEFINE_ROUT_CLASS(ZRoomShotActivateList, ZROOM, RoomShotActivateList, 32, 0,
        0x008139D4, nullptr, ZEventBase);

    STATIC_CLASS_VAR_IMPL(ZRoomShotActivateList, ZMessageResolver, m_msgGetList,
        0x009A15FC, {"GetRoomShotActivateList"});
}
