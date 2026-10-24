#include <BloodMoney/Game/UI/Elements/ZWindowOnlineMissionDebrief.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    ZWindowOnlineMissionDebrief::ZWindowOnlineMissionDebrief(Glacier::ZMenuElements* elements)
        : ZStandardWindow(elements)
    {
        // PC 0x69D480 installs the derived vtable and immediately executes INT3.
        ZASSERT(false);
    }
}
