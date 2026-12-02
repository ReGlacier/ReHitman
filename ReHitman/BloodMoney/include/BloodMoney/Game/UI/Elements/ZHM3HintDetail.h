#pragma once

#include <Glacier/GUI/XMLInterface/Elements/IGUIElement.h>

namespace Hitman
{
    class ZHM3HintDetail : public Glacier::IGUIElement
    {
    public:
        ZHM3HintDetail();
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;

        Glacier::ZWINGROUP* m_pText; // +0x68
    };
    RE_VERIFY_SIZE(ZHM3HintDetail, 0x6C);
    RE_VERIFY_OFFSET(ZHM3HintDetail, m_pText, 0x68);
}
