#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman
{
    class ZM13PosController : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZM13PosController);

        ZM13PosController();
        ~ZM13PosController() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;

        void AddActor(Glacier::ZGEOM* actor);
        void RemoveActor(Glacier::ZGEOM* actor);
        void AdjustPosToPathfinder(Glacier::ZVector3& position);
        void GetPosition(Glacier::ZGEOM* actor, Glacier::ZVector3& position);

        Glacier::ZGEOM* m_aActors[10];
        int m_iNrOfActors;
    };
    RE_VERIFY_SIZE(ZM13PosController, 0x5C);
    RE_VERIFY_OFFSET(ZM13PosController, m_aActors, 0x30);
    RE_VERIFY_OFFSET(ZM13PosController, m_iNrOfActors, 0x58);
}
