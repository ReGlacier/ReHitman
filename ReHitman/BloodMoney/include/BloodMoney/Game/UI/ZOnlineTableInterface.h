#pragma once

#include <Glacier/GUI/XMLInterface/System/ZGUIDataInterfaces.h>
#include <Glacier/ZSTL/STLport.h>

namespace Hitman
{
    class ZOnlineTableInterface : public Glacier::ITableDataInterface
    {
    public:
        struct SEarningEntry
        {
            uint32_t m_iRank;
            uint32_t m_iEarnings;
            stlp::string m_sGamerTag;
            int32_t m_iSortColumn;
        };
    };

    RE_VERIFY_SIZE(ZOnlineTableInterface, 0x04);
    RE_VERIFY_SIZE(ZOnlineTableInterface::SEarningEntry, 0x18);
    RE_VERIFY_OFFSET(ZOnlineTableInterface::SEarningEntry, m_iRank, 0x00);
    RE_VERIFY_OFFSET(ZOnlineTableInterface::SEarningEntry, m_iEarnings, 0x04);
    RE_VERIFY_OFFSET(ZOnlineTableInterface::SEarningEntry, m_sGamerTag, 0x08);
    RE_VERIFY_OFFSET(ZOnlineTableInterface::SEarningEntry, m_iSortColumn, 0x14);
}
