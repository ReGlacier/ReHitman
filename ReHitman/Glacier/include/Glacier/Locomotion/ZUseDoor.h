#pragma once

#include <Glacier/Locomotion/ZState.h>

namespace Glacier::Locomotion
{
    // PC singleton 0x802F00, vtable 0x797B88; no state-local data.
    class ZUseDoor : public ZState
    {
    public:
        bool TakeControl(ZActor* actor, bool newControl) override;
        bool ReleaseControl(ZActor* actor, bool newControl) override;
        float ApproachSpeed(ZActor* actor) override;
    };
    RE_VERIFY_SIZE(ZUseDoor, 0x4);
}
