#include <BloodMoney/Game/UI/ZActionMenuFade.h>

namespace Hitman
{
    void ZActionMenuFade::Disable()
    {
        // PC 0x6692F0: the original method names are inverted relative to m_bDisabled.
        ActivateFrameUpdate(false);
        m_bDisabled = false;
    }

    void ZActionMenuFade::Enable()
    {
        DeactivateFrameUpdate();
        m_bDisabled = true;
    }
}
