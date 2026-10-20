#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZStatCareerEarningText : public Glacier::ZTextBlock
    {
    public:
        ZStatCareerEarningText();

        Glacier::ZGUIElementLink Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager,
            Glacier::ZWINGROUP* pGroup) override;
        void SetText() override;
    };

    RE_VERIFY_SIZE(ZStatCareerEarningText, 0x80);
}
