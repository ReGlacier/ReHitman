#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZSaveGameTextBlock : public Glacier::ZTextBlock
    {
    public:
        ZSaveGameTextBlock();
        void SetText() override;
    };

    RE_VERIFY_SIZE(ZSaveGameTextBlock, 0x80);
}
