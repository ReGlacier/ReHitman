#pragma once
#include <Glacier/IK/ZLNKOBJ.h>

namespace Hitman
{
    class ZHM3AccessoryGeom : public Glacier::ZLNKOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZHM3AccessoryGeom, 0x200455u);
        ZHM3AccessoryGeom(const char* name, Glacier::ZBaseGeom* base);
        ~ZHM3AccessoryGeom() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        bool WantViewPrimHideUnhideRequest() const override;
        bool WantViewPrimHide(uint8_t lod, bool firstPerson) const override;
        bool WantViewPrimHideMirrors(uint8_t lod) const override;
        void SetOnHitman(bool onHitman) { m_bOnHitman = onHitman; }
        bool m_bOnHitman;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZHM3AccessoryGeom, 0xF8);
    RE_VERIFY_OFFSET(ZHM3AccessoryGeom, m_bOnHitman, 0xF4);
}
