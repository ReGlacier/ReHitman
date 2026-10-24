#include <BloodMoney/Game/UI/Elements/ZGuiVoiceIndicator.h>

namespace Hitman
{
    ZGuiVoiceIndicator::ZGuiVoiceIndicator()
    {
    }

    void ZGuiVoiceIndicator::Update(bool)
    {
        ZASSERT(false);
    }

    Glacier::ZGUIElementLink ZGuiVoiceIndicator::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        ZASSERT(!(m_v2Size.x >= 65536.0f));
        m_iWidth = static_cast<uint16_t>(static_cast<uint64_t>(m_v2Size.x));
        m_v2Size.x = 0.0f;
        return ZXMLFrame::Setup(position, resources, parent);
    }

    void ZGuiVoiceIndicator::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        m_v2Size.x = static_cast<float>(m_iWidth);
        ZXMLFrame::ReleaseResources(resources);
    }
}
