#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZProfileName : public Glacier::ZTextBlock
    {
    public:
        void SetText() override;
    };
    RE_VERIFY_SIZE(ZProfileName, 0x80);
}
