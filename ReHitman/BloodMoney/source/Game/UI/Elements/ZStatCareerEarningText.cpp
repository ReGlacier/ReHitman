#include <BloodMoney/Game/UI/Elements/ZStatCareerEarningText.h>

namespace Hitman
{
    ZStatCareerEarningText::ZStatCareerEarningText() = default;

    Glacier::ZGUIElementLink ZStatCareerEarningText::Setup(float* pfPos,
        Glacier::ZResourceManager* pResourceManager, Glacier::ZWINGROUP* pGroup)
    {
        pfPos[0] += 50.0f;
        return ZTextBlock::Setup(pfPos, pResourceManager, pGroup);
    }

    void ZStatCareerEarningText::SetText()
    {
        ZTextBlock::SetText();
    }
}
