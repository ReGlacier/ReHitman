#pragma once

#include <Glacier/Locomotion/ZState.h>

namespace Glacier::Locomotion
{
    // PC singleton 0x802F04, vtable 0x797BB0; no state-local data.
    class ZEnterElevator : public ZState
    {
    public:
        void UpdatePosition(ZActor* actor, float deltaTime) override;
        bool TakeControl(ZActor* actor, bool newControl) override;
        bool ReleaseControl(ZActor* actor, bool newControl) override;
        bool Interruptable(ZActor* actor) override;
        bool Breakable(ZActor* actor) override;
    };
    RE_VERIFY_SIZE(ZEnterElevator, 0x4);
}
