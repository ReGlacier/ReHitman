#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZOpenSubwindow.h>

namespace Hitman
{
    class ZHM3BriefingDetailButton : public Glacier::ZOpenSubwindow
    {
    public:
        ZHM3BriefingDetailButton();
        bool Use() override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        void SetText() override;

        int32_t m_iObjective; // +0xDC

    protected:
        static int32_t m_iNextObjective; // PC 0x804820
        static int32_t m_iNextTarget; // PC 0x804824
    };
    RE_VERIFY_SIZE(ZHM3BriefingDetailButton, 0xE0);
    RE_VERIFY_OFFSET(ZHM3BriefingDetailButton, m_iObjective, 0xDC);
}
