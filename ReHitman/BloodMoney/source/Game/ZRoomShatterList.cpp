#include <BloodMoney/Game/ZRoomShatterList.h>

namespace Hitman
{
    ZRoomShatterList::ZRoomShatterList()
        : m_List(8, 0)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZRoomShatterList::GetProperties() const
    {
        return Info;
    }

    int ZRoomShatterList::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        ZASSERT(m_msgGetList.m_MessageID != 0);
        if (command == m_msgGetList)
            *static_cast<Glacier::REFTAB**>(data) = &m_List;
        return 0;
    }

    DEFINE_ROUT_CLASS_NAMED(ZRoomShatterList, ZROOM, RoomShatterList, 32, 0,
        0x00808180, nullptr, Glacier::ZEventBase, nullptr);

    STATIC_CLASS_VAR_IMPL(ZRoomShatterList, Glacier::ZMessageResolver, m_msgGetList,
        0x009A378C, {"GetRoomShatterList"});
}
