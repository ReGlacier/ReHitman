#pragma once
#include <Glacier/Network/NetPlatformStatus_t.h>

namespace Hitman
{
    class NetStatusMonitor_Menu_t : public Glacier::NetPlatformStatus_t
    {
    public:
        NetStatusMonitor_Menu_t();
        bool IsUpdateSuppressed() override;
        void CableConnected(bool connected) override;
        void SetPaused(bool paused) override;
        bool IsSceneSuppressed() override;
        void SceneChanged() override;

        bool m_bState08;
        RE_ADD_PADDING(3);
        int32_t m_iSceneSuppressed;
    };
    RE_VERIFY_SIZE(NetStatusMonitor_Menu_t, 0x10);
    RE_VERIFY_OFFSET(NetStatusMonitor_Menu_t, m_bState08, 0x8);
    RE_VERIFY_OFFSET(NetStatusMonitor_Menu_t, m_iSceneSuppressed, 0xC);
    void EnsureMenuNetworkStatus();
}
