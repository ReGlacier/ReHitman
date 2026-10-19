#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Physics/ZCloth.h>

namespace Hitman
{
    class ZTie : public Glacier::ZCloth
    {
    public:
        DECLARE_GEOM_CLASS(ZTie, 0x20011Cu);

        ZTie(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZTie() override;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;

        bool WantViewPrimHideUnhideRequest() const override;
        bool WantViewPrimHide(uint8_t lodControl, bool firstPersonCamera) const override;
        bool WantViewPrimHideMirrors(uint8_t lodControl) const override;

        void HideTie(bool hidden);
        void HideTieInMirror(bool hidden);

        bool m_bHidden;
        bool m_bHiddenInMirror;
        RE_ADD_PADDING(2);
    };

    RE_VERIFY_SIZE(ZTie, 0xB4);
    RE_VERIFY_OFFSET(ZTie, m_bHidden, 0xB0);
    RE_VERIFY_OFFSET(ZTie, m_bHiddenInMirror, 0xB1);
}
