#pragma once

#include <Glacier/Items/ZItemState.h>

namespace Glacier
{
    class ZItemStateProjectile : public ZItemState
    {
    public:
        DECLARE_ROUT_CLASS(ZItemStateProjectile, ZGEOM, ItemStateProjectile, 0x2A0, 0);
        const RTP::ZPropertyInfo& GetProperties() const override;

        // PC RTTI: 0x773D9C; no additional instance data.
        ZGEOM* GetUseGeom(ZItem*) override;
    };
    RE_VERIFY_SIZE(ZItemStateProjectile, 0x5C);
}
