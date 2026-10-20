#include <BloodMoney/Game/UI/Elements/ZStatBloodMoneyText.h>

namespace Hitman
{
    ZStatBloodMoneyText::ZStatBloodMoneyText() = default;

    Glacier::ZGUIElementLink ZStatBloodMoneyText::Setup(float* pfPos,
        Glacier::ZResourceManager* pResourceManager, Glacier::ZWINGROUP* pGroup)
    {
        pfPos[0] += 50.0f;
        return ZTextBlock::Setup(pfPos, pResourceManager, pGroup);
    }

    void ZStatBloodMoneyText::SetText()
    {
        ZTextBlock::SetText();
    }
}
