#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>

namespace Hitman
{
    class ZSaveLoadDisable : public Glacier::ZOpenWindow
    {
    public:
        ZSaveLoadDisable();
        Glacier::ZGUIElementLink Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager, Glacier::ZWINGROUP* pGroup) override;
    };

    RE_VERIFY_SIZE(ZSaveLoadDisable, 0xB8);
}
