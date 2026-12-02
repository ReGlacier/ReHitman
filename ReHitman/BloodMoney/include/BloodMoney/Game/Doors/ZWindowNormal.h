#pragma once

#include <BloodMoney/Game/Doors/ZOpeningBase.h>
#include <Glacier/CBaseEvent.h>

namespace Hitman
{
    class ZWindowNormal : public Glacier::CBaseEvent<Glacier::ZGEOM>, public ZOpeningBase
    {
    public:
        DECLARE_ROUT_CLASS(ZWindowNormal, ZGEOM, WindowNormal, 32, 0);

        ZWindowNormal();
        ~ZWindowNormal() override = default;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void PostInit2() override;
        int32_t Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        Glacier::ZGEOM& GetBaseGeom() override;
        void FindRootNormal() override;

    private:
        void RegisterMessages();

    public:
        bool m_bClosed;
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(ZWindowNormal, 0x48);
    RE_VERIFY_OFFSET(ZWindowNormal, m_bClosed, 0x44);
}
