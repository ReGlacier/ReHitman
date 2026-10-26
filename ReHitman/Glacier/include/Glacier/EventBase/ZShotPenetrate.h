#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZShotPenetrate : public CBaseEvent<ZSTDOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZShotPenetrate);
        STATIC_CLASS_VAR(ZShotPenetrate, ZMSGID, m_msgCanPenetrate);

        ZShotPenetrate();
        ~ZShotPenetrate() override = default;

        const RTP::ZPropertyInfo& GetProperties() const override;
        int Command(ZMSGID command, ZDATA data) override;
    };
    RE_VERIFY_SIZE(ZShotPenetrate, 0x30);
}
