#include <Glacier/EventBase/ZActivateOnSpaceDebug.h>

namespace Glacier
{
    DEFINE_ROUT_CLASS_NAMED(ZActivateOnSpaceDebug, ZGEOM, ActivateOnSpaceDebug, 16, 0,
        0x806EC8, nullptr, ZEventBase, nullptr);

    ZActivateOnSpaceDebug::ZActivateOnSpaceDebug()
    {
    }

    const RTP::ZPropertyInfo& ZActivateOnSpaceDebug::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x4F3A90
        return Info;
    }
}
