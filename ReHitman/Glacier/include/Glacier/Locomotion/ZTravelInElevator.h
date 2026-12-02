#pragma once

#include <Glacier/Locomotion/ZState.h>

namespace Glacier::Locomotion
{
    // PC singleton 0x802F0C, vtable 0x797C00; no state-local data.
    class ZTravelInElevator : public ZState
    {
    public:
        void UpdatePosition(ZActor* actor, float deltaTime) override;
        bool TakeControl(ZActor* actor, bool newControl) override;
        bool ReleaseControl(ZActor* actor, bool newControl) override;
        bool Interruptable(ZActor* actor) override;
    };
    RE_VERIFY_SIZE(ZTravelInElevator, 0x4);
}
