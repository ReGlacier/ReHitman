#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>

namespace Hitman
{
    class ZHM3OpenHint : public Glacier::ZOpenWindow
    {
    public:
        ZHM3OpenHint();
        Glacier::ZGUIElementLink Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager, Glacier::ZWINGROUP* pGroup) override;
    };

    RE_VERIFY_SIZE(ZHM3OpenHint, 0xB8);
}
