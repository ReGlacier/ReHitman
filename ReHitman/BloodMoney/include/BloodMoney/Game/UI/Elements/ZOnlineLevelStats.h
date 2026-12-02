#pragma once

#include <Glacier/GUI/XMLInterface/System/ZGUIDataInterfaces.h>

namespace Hitman
{
    class ZOnlineLevelStats : public Glacier::ZListDataInterface
    {
    public:
        ZOnlineLevelStats();
        ~ZOnlineLevelStats() override;

        void GetCellText(int iIndex, int iColumn, Glacier::zstring& rText) override;
        void Begin() override;
        int GetNumOfItems() override;
    };

    RE_VERIFY_SIZE(ZOnlineLevelStats, 0x04);
}
