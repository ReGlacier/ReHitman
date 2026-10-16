#pragma once

#include <Glacier/Geom/ZGROUP.h>

namespace Glacier
{
    struct SSpriteArray;
    struct SSpriteArrayElementRaw;
}

namespace Hitman
{
    class ZHM3ScopeNumberDisplay : public Glacier::ZGROUP
    {
    public:
        DECLARE_GEOM_CLASS(ZHM3ScopeNumberDisplay, 0x100461u);

        ZHM3ScopeNumberDisplay(const char* name, Glacier::ZBaseGeom* baseGeom);

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        bool WantDrawBufferControl() const override;
        bool DrawBufferViewUpdate(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace) override;
        void ClassInit() override;

        void SetNumber(float number);

        uint32_t* m_pPrims;
        Glacier::SSpriteArray* m_pSpriteArray;
        Glacier::SSpriteArrayElementRaw* m_pDigits;
        uint32_t m_lDigitCount;
    };
    RE_VERIFY_SIZE(ZHM3ScopeNumberDisplay, 0x5C);
    RE_VERIFY_OFFSET(ZHM3ScopeNumberDisplay, m_pPrims, 0x4C);
    RE_VERIFY_OFFSET(ZHM3ScopeNumberDisplay, m_pSpriteArray, 0x50);
    RE_VERIFY_OFFSET(ZHM3ScopeNumberDisplay, m_pDigits, 0x54);
    RE_VERIFY_OFFSET(ZHM3ScopeNumberDisplay, m_lDigitCount, 0x58);
}
