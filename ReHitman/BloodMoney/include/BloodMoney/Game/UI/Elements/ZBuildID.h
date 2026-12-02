#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZBuildID : public Glacier::ZTextBlock
    {
    public:
        void SetText() override;
    };
    RE_VERIFY_SIZE(ZBuildID, 0x80);
}
