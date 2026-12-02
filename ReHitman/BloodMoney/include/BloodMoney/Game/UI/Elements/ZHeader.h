#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZHeader : public Glacier::ZTextBlock
    {
    public:
        void SetText() override;
    };

    RE_VERIFY_SIZE(ZHeader, 0x80);
}
