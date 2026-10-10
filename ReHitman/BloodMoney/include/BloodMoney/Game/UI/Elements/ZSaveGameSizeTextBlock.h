#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZSaveGameSizeTextBlock : public Glacier::ZTextBlock
    {
    public:
        ZSaveGameSizeTextBlock();
        void SetText() override;
    };

    RE_VERIFY_SIZE(ZSaveGameSizeTextBlock, 0x80);
}
