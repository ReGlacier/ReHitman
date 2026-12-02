#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZOpenSubwindow.h>

namespace Hitman
{
    class ZHM3HintButton : public Glacier::ZOpenSubwindow
    {
    public:
        ZHM3HintButton();
        bool Use() override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        void SetText() override;

        int32_t m_iHint; // +0xDC

    private:
        static int32_t m_iNextHint; // PC 0x804828
    };
    RE_VERIFY_SIZE(ZHM3HintButton, 0xE0);
    RE_VERIFY_OFFSET(ZHM3HintButton, m_iHint, 0xDC);
}
