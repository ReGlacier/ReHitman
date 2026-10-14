#include <BloodMoney/Game/UI/Elements/ZGeneralTextBlock.h>
#include <Glacier/GUI/ZWINGROUP.h>

namespace Hitman
{
    ZGeneralTextBlock::ZGeneralTextBlock() = default;
    ZGeneralTextBlock::~ZGeneralTextBlock() = default;
    void ZGeneralTextBlock::SetText(const char* text)
    {
        m_str = Glacier::zstring(text);
    }
    void ZGeneralTextBlock::Update(bool)
    {
        m_pWinGroupText->SetText(m_str.c_str());
    }
}
