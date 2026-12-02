#pragma once

#include <BloodMoney/Game/UI/ZActionMenuBase.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman
{
    class ZPickupMenu : public ZActionMenuBase
    {
    public:
        DECLARE_ROUT_CLASS(ZPickupMenu);
        ZPickupMenu() = default;
        ~ZPickupMenu() override = default;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void UpdateEntryList() override;
        void CheckSetRemainingActions() override;
        bool IgnoreAction(Glacier::ZAction* action) override;
        Glacier::zstring GetPickupName(Glacier::ZAction* action, Glacier::ZGEOM* object);
    };
    RE_VERIFY_SIZE(ZPickupMenu, 0x808);
}
