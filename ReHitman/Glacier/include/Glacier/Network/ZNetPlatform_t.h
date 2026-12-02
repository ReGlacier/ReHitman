#pragma once
#include <Glacier/Network/NetPlatformStatus_t.h>
#include <Glacier/ZUniMemory.h>

namespace Glacier
{
    // Data projection of the SDK-owned PC network object. InitNetworkWin32
    // (0x404B90) allocates 0x30; PostInit2/0x69D620 establish the +8 status field.
    // The SDK dispatch/data outside that field are not interpreted by this API.
    struct ZNetPlatform_t
    {
        void ReplaceStatus(NetPlatformStatus_t* status);
        uint8_t m_aSDKPrefix[8];
        NetPlatformStatus_t* m_pStatus;
        uint8_t m_aSDKData[0x24];
    };
    RE_VERIFY_SIZE(ZNetPlatform_t, 0x30);
    RE_VERIFY_OFFSET(ZNetPlatform_t, m_pStatus, 0x8);
    STATIC_GLOBAL_CLASS_INSTANCE(ZNetPlatform_t*, g_pNetwork);
}
