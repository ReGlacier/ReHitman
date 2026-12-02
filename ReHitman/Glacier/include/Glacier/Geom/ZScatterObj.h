#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Runtime/Macro.h>


namespace Glacier
{
    class ZScatterObj : public ZSTDOBJ
    {
    public:
        // RTTI
        DECLARE_GEOM_CLASS(ZScatterObj, 0x2000CEu);

        // methods
        ZScatterObj(const char* psName, ZBaseGeom* pBaseGeom);

        // vtbl (118 slots, no new slots beyond ZSTDOBJ)
        ~ZScatterObj() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void CalcCenSize() override;
    };
    RE_VERIFY_SIZE(ZScatterObj, 0x10);
}
