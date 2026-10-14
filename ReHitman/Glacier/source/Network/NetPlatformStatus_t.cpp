#include <Glacier/Network/NetPlatformStatus_t.h>
#include <Glacier/Network/ZNetPlatform_t.h>
#include <Glacier/ZUniMemory.h>

namespace Glacier
{
    bool NetPlatformStatus_t::IsUpdateSuppressed() { return false; }
    void NetPlatformStatus_t::CableConnected(bool) {}
    void NetPlatformStatus_t::SetPaused(bool) {}
    bool NetPlatformStatus_t::IsSceneSuppressed() { return false; }
    void NetPlatformStatus_t::SceneChanged() {}
    bool NetPlatformStatus_t::IsEnabled() { return m_bEnabled; }
    void NetPlatformStatus_t::StatusCallback6(uintptr_t) {}
    void NetPlatformStatus_t::StatusCallback7(uintptr_t) {}

    void ZNetPlatform_t::ReplaceStatus(NetPlatformStatus_t* status)
    {
        // PC explicitly ends only the base lifetime before freeing the old monitor.
        ZUniMemory::Delete(m_pStatus);
        m_pStatus = status;
    }
    STATIC_GLOBAL_CLASS_INSTANCE_IMPL(ZNetPlatform_t*, g_pNetwork, 0x00820844, nullptr);
}
