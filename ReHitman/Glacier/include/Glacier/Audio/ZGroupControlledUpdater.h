#pragma once

#include <Glacier/Audio/ZSoundObjectControllers.h>

namespace Glacier::SoundObject
{
    // PC ZAudioControllerType<18>::ZUpdater, vtable 0x7866BC. No derived fields.
    class ZGroupControlledUpdater : public ZUpdater
    {
    public:
        // The two DWORDs accessed by PC SetupControllers/PreInit, not a ZPackedBase.
        struct ZPacked
        {
            int32_t m_Type;
            uint32_t m_lGroupOffset;
        };

        static constexpr int32_t Type = 18;

        explicit ZGroupControlledUpdater(const ZValues& values);
        ~ZGroupControlledUpdater() override;
        void PreInit() override;
        // Init/Update/End inherit the native shared no-op 0x4715C0.
    };

    RE_VERIFY_OFFSET(ZGroupControlledUpdater::ZPacked, m_Type, 0x0);
    RE_VERIFY_OFFSET(ZGroupControlledUpdater::ZPacked, m_lGroupOffset, 0x4);
    RE_VERIFY_SIZE(ZGroupControlledUpdater::ZPacked, 0x8);
    RE_VERIFY_SIZE(ZGroupControlledUpdater, 0x18);

    // Partial PC factory dispatch; unsupported types never receive a dummy updater.
    ZUpdater* CreateSupportedControllerUpdater(int32_t type, const ZUpdater::ZValues& values);
}
