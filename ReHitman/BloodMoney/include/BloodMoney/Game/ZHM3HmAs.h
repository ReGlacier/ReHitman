#pragma once

#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZBitfield.h>
#include <BloodMoney/Game/LevelControls/ESecurityZone.h>
#include <Glacier/ZSTL/ZRTStringObject.h>

namespace Hitman
{
    class ZHM3ClothBundle;

    enum EDressQuality : uint32_t {
        eQualityBad = 0,
        eQualityGood = 1,
        eQualitySuper = 2,
        eQualityPerfect = 3,
        eQualityHitman = 4,
    };

    class ZHM3HmAs : public Glacier::ZGROUP
    {
    public:
        DECLARE_GEOM_CLASS(ZHM3HmAs, 0x100446u);

        ZHM3HmAs(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZHM3HmAs() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        using Glacier::ZGROUP::CopyData;
        virtual void CopyData(const Glacier::ZGROUP* source);
        virtual bool IsZoneAllowed(ESecurityZone zoneKind);

        ZHM3ClothBundle* GetClothBundle();

        /// data (total size is 0xA0, parent size is 0x4C)
        Glacier::ZREF m_rClothBundleGroup;
        Glacier::ZAUDIOREF m_FootwearMaterial;
        Glacier::REFTAB m_rtWeaponsAllowed;
        EDressQuality m_eDressQuality;
        Glacier::ZBitfield<ESecurityZone> m_AllowedZones;
        Glacier::REFTAB m_rtItemContainerAllowed;
        int32_t m_iDisguiseGroup;
        bool m_bMayUseLadders;
        Glacier::ZRTString ExtraOptionName;
    };
    RE_VERIFY_SIZE(ZHM3HmAs, 0xA0); // PC factory 0x5D0C80
    RE_VERIFY_OFFSET(ZHM3HmAs, m_rClothBundleGroup, 0x4C);
    RE_VERIFY_OFFSET(ZHM3HmAs, m_FootwearMaterial, 0x50);
    RE_VERIFY_OFFSET(ZHM3HmAs, m_rtWeaponsAllowed, 0x54);
    RE_VERIFY_OFFSET(ZHM3HmAs, m_eDressQuality, 0x70);
    RE_VERIFY_OFFSET(ZHM3HmAs, m_AllowedZones, 0x74);
    RE_VERIFY_OFFSET(ZHM3HmAs, m_rtItemContainerAllowed, 0x78);
    RE_VERIFY_OFFSET(ZHM3HmAs, m_iDisguiseGroup, 0x94);
    RE_VERIFY_OFFSET(ZHM3HmAs, m_bMayUseLadders, 0x98);
    RE_VERIFY_OFFSET(ZHM3HmAs, ExtraOptionName, 0x9C);
}