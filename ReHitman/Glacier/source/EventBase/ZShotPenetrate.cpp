#include <Glacier/EventBase/ZShotPenetrate.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    STATIC_CLASS_VAR_IMPL(ZShotPenetrate, ZMSGID, m_msgCanPenetrate, 0x9A1430, 0);

    DEFINE_ROUT_CLASS_NAMED(ZShotPenetrate, ZSTDOBJ, ShotPenetrate, 0, 0,
        0x8139E0, nullptr, ZEventBase, nullptr);

    ZShotPenetrate::ZShotPenetrate()
    {
        // VERIFIED WITH PC AT 0x541930
        m_msgCanPenetrate = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "CanPenetrate", 0, __FILE__, __LINE__);
    }

    const RTP::ZPropertyInfo& ZShotPenetrate::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x5419A0
        return Info;
    }

    int ZShotPenetrate::Command(ZMSGID command, ZDATA data)
    {
        // VERIFIED WITH PC AT 0x5419B0
        if (command == m_msgCanPenetrate)
            static_cast<uint8_t*>(data)[8] = 1;
        return 0;
    }
}
