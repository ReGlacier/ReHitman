#include <BloodMoney/Game/ZHitman3.h>

namespace Hitman
{
    // PC 0x5ECF90. The tightening fiber-wire action is the only link action that
    // reports this dedicated id.
    bool ZHitman3::IsFiberwireTightened()
    {
        return CurrentLnkActionId() == 0x10000007u;
    }

}
