#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/PF4/ZLocation.h>

namespace Hitman
{
    // PC 0x5DDF00, registered size 0x24 at 0x7452D0.
    class ZWantedPoster : public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZWantedPoster, 0x20045Du);
        ZWantedPoster(const char* name, Glacier::ZBaseGeom* baseGeom);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit2() override;

        Glacier::PF4::ZLocation m_Location;
    };
    RE_VERIFY_SIZE(ZWantedPoster, 0x24);
    RE_VERIFY_OFFSET(ZWantedPoster, m_Location, 0x10);
}
