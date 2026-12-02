#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZMissingSpaceGameSizeTextBlock : public Glacier::ZTextBlock
    {
    public:
        void SetText() override;
    };
    RE_VERIFY_SIZE(ZMissingSpaceGameSizeTextBlock, 0x80);
}
