#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZShowVar : public Glacier::ZTextBlock
    {
    public:
        ZShowVar();
        void Update(bool active) override;
        void SetText() override;
        int32_t m_iValue; // +0x80
    };
    RE_VERIFY_SIZE(ZShowVar, 0x84);
    RE_VERIFY_OFFSET(ZShowVar, m_iValue, 0x80);

    class ZMenuStatValueString : public Glacier::ZTextBlock
    {
    public:
        ZMenuStatValueString();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Update(bool active) override;
        int32_t m_iID; // +0x80
    };
    RE_VERIFY_SIZE(ZMenuStatValueString, 0x84);
    RE_VERIFY_OFFSET(ZMenuStatValueString, m_iID, 0x80);
}
