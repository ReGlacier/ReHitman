#pragma once

#include <Glacier/Debug/ZDebugCommand.h>

namespace Glacier
{
    class ZDebugCommandSI : public ZDebugCommand
    {
    public:
        ZDebugCommandSI(const char* pszName, const char* pszDescription);
        void Execute(uint32_t iArgC, const char** ppszArgV) override;
    };
    RE_VERIFY_SIZE(ZDebugCommandSI, 0x24);

    class ZDebugString : public ZDebugCommand
    {
    public:
        ZDebugString(const char* pszName, const char* pszDescription, const char* pszValue);
        void Execute(uint32_t iArgC, const char** ppszArgV) override;

        void CopyString(const char* pszValue);
        operator const char*() const;

        char m_szString[128];
    };
    RE_VERIFY_SIZE(ZDebugString, 0xA4);
    RE_VERIFY_OFFSET(ZDebugString, m_szString, 0x24);
}
