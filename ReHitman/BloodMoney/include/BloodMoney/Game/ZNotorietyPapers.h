#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>

namespace Hitman
{
    class ZNotorietyPapers : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZNotorietyPapers, ZGEOM, NotorietyPapers, 0, 0);

        ZNotorietyPapers();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void PostInit2() override;
    };
    RE_VERIFY_SIZE(ZNotorietyPapers, 0x30);
}
