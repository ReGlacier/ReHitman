#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZProfileTextBlock : public Glacier::ZTextBlock
    {
    public:
        void SetText() override;
    };

    class ZMaxProfileTextBlock : public Glacier::ZTextBlock
    {
    public:
        void SetText() override;
    };

    RE_VERIFY_SIZE(ZProfileTextBlock, 0x80);
    RE_VERIFY_SIZE(ZMaxProfileTextBlock, 0x80);
}
