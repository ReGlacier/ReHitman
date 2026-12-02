#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZGraphic.h>

namespace Hitman
{
    class ZLevelPerformanceViolence : public Glacier::ZGraphic
    {
    public:
        ZLevelPerformanceViolence();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;

        int32_t m_iPos; // +0x84
    };
    RE_VERIFY_SIZE(ZLevelPerformanceViolence, 0x88);
    RE_VERIFY_OFFSET(ZLevelPerformanceViolence, m_iPos, 0x84);

    class ZLevelPerformanceNoise : public Glacier::ZGraphic
    {
    public:
        ZLevelPerformanceNoise();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;

        int32_t m_iPos; // +0x84
    };
    RE_VERIFY_SIZE(ZLevelPerformanceNoise, 0x88);
    RE_VERIFY_OFFSET(ZLevelPerformanceNoise, m_iPos, 0x84);
}
