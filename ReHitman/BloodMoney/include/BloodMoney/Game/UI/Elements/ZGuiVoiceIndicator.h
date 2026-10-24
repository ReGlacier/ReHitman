#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZXMLFrame.h>

namespace Hitman
{
    class ZGuiVoiceIndicator : public Glacier::ZXMLFrame
    {
    public:
        ZGuiVoiceIndicator();
        void Update(bool active) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;

        uint16_t m_iWidth; // +0x80, cached authored width while frame is hidden
    };
    RE_VERIFY_SIZE(ZGuiVoiceIndicator, 0x84);
    RE_VERIFY_OFFSET(ZGuiVoiceIndicator, m_iWidth, 0x80);
}
