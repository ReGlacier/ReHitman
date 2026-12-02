#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>

namespace Glacier { class ZLIST; }

namespace Hitman
{
    class ZModifiableCloth : public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZModifiableCloth, 0x20044Au);
        ZModifiableCloth(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZModifiableCloth() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void CopyData(const Glacier::ZGEOM* source) override;
        static uint32_t GetClassId();
        bool IsClothModifiedToValidCloth();
        bool ClothGetFrisked() const;

        Glacier::ZREF m_rCloth;
        Glacier::ZREF m_rRequiredItem;
        Glacier::ZREF m_rRequiredHeadwear;
        Glacier::ZREF m_rRequiredAttachedItem;
        Glacier::ZLIST* m_pRequiredAccessories;
        Glacier::ZREF m_rForbiddenItem;
        bool m_bClothGetFrisked;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZModifiableCloth, 0x2C);
    RE_VERIFY_OFFSET(ZModifiableCloth, m_rCloth, 0x10);
    RE_VERIFY_OFFSET(ZModifiableCloth, m_rRequiredItem, 0x14);
    RE_VERIFY_OFFSET(ZModifiableCloth, m_rRequiredHeadwear, 0x18);
    RE_VERIFY_OFFSET(ZModifiableCloth, m_rRequiredAttachedItem, 0x1C);
    RE_VERIFY_OFFSET(ZModifiableCloth, m_pRequiredAccessories, 0x20);
    RE_VERIFY_OFFSET(ZModifiableCloth, m_rForbiddenItem, 0x24);
    RE_VERIFY_OFFSET(ZModifiableCloth, m_bClothGetFrisked, 0x28);
}
