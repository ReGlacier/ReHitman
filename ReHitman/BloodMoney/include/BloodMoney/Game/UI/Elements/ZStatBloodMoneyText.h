#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZStatBloodMoneyText : public Glacier::ZTextBlock
    {
    public:
        ZStatBloodMoneyText();

        Glacier::ZGUIElementLink Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager,
            Glacier::ZWINGROUP* pGroup) override;
        void SetText() override;
    };

    RE_VERIFY_SIZE(ZStatBloodMoneyText, 0x80);
}
