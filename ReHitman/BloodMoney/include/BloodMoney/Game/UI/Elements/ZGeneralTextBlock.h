#pragma once
#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZGeneralTextBlock : public Glacier::ZTextBlock
    {
    public:
        ZGeneralTextBlock();
        ~ZGeneralTextBlock();
        using Glacier::ZTextBlock::SetText;
        void SetText(const char* text); // PC 0x67A6B0
        void Update(bool refresh) override; // PC 0x679D90
        Glacier::zstring m_str;
    };
    RE_VERIFY_SIZE(ZGeneralTextBlock, 0x8C);
    RE_VERIFY_OFFSET(ZGeneralTextBlock, m_str, 0x80);
}
