#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZToggleTextSimple.h>
#include <Glacier/ZSTL/ZStaticVector.h>

namespace Glacier { class ZLINEOBJ; }

namespace Hitman
{
    class ZHM3ToggleOption : public Glacier::ZToggleTextSimple
    {
    public:
        ZHM3ToggleOption();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent) override;
        void OptionChanged() override;

        Glacier::ZStaticVector<Glacier::ZLINEOBJ*, 8> m_LabelLines; // +0x108
        Glacier::ZStaticVector<Glacier::ZLINEOBJ*, 8> m_ValueLines; // +0x12C
        bool m_bSettingUp; // +0x150
        float m_fOptionOffset; // +0x154
    };
    RE_VERIFY_SIZE(ZHM3ToggleOption, 0x158);
    RE_VERIFY_OFFSET(ZHM3ToggleOption, m_LabelLines, 0x108);
    RE_VERIFY_OFFSET(ZHM3ToggleOption, m_ValueLines, 0x12C);
    RE_VERIFY_OFFSET(ZHM3ToggleOption, m_bSettingUp, 0x150);
    RE_VERIFY_OFFSET(ZHM3ToggleOption, m_fOptionOffset, 0x154);
}
