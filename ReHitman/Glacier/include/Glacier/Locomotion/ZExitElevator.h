#pragma once

#include <Glacier/Locomotion/ZState.h>

namespace Glacier::Locomotion
{
    // PC singleton 0x802F08, vtable 0x797BD8; no state-local data.
    class ZExitElevator : public ZState
    {
    public:
        void UpdatePosition(ZActor* actor, float deltaTime) override;
        bool TakeControl(ZActor* actor, bool newControl) override;
        bool ReleaseControl(ZActor* actor, bool newControl) override;
        bool Interruptable(ZActor* actor) override;
        bool Breakable(ZActor* actor) override;
    };
    RE_VERIFY_SIZE(ZExitElevator, 0x4);
}
