#pragma once
#include <Glacier/ReGlacier.h>
#include <cstdint>

namespace Glacier
{
    // PC 0x7A8A54: eight status callbacks; no virtual destructor slot.
    class NetPlatformStatus_t
    {
    public:
        NetPlatformStatus_t() : m_bEnabled(true) {}
        ~NetPlatformStatus_t() = default;
        virtual bool IsUpdateSuppressed();
        virtual void CableConnected(bool connected);
        virtual void SetPaused(bool paused);
        virtual bool IsSceneSuppressed();
        virtual void SceneChanged();
        virtual bool IsEnabled();
        virtual void StatusCallback6(uintptr_t argument);
        virtual void StatusCallback7(uintptr_t argument);

        bool m_bEnabled;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(NetPlatformStatus_t, 0x8);
    RE_VERIFY_OFFSET(NetPlatformStatus_t, m_bEnabled, 0x4);
}
