#pragma once
#include <Glacier/GameBase/Action/ZActionPutItem.h>

namespace Hitman
{
    class ZHitmanActionPutItem : public Glacier::ZActionPutItem
    {
    public:
        using Glacier::ZActionPutItem::ZActionPutItem;
        bool CallBack() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
    };
    RE_VERIFY_SIZE(ZHitmanActionPutItem, 0x24);
}
