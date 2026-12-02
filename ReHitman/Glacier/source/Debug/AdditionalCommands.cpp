#include <Glacier/Debug/AdditionalCommands.h>
#include <Glacier/System/ZSysInterface.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Glacier
{
    ZDebugCommandSI::ZDebugCommandSI(const char* pszName, const char* pszDescription)
        : ZDebugCommand(pszName, pszDescription)
    {
    }

    void ZDebugCommandSI::Execute(uint32_t iArgC, const char** ppszArgV)
    {
        if (iArgC < 2 || !ppszArgV || !ppszArgV[1] || !Name())
            return;

        // PS2 0x6F95D8 deliberately leaves ip_debug without an action.
        if (std::strcmp(Name(), "ip_debug") == 0)
            return;

        if (std::strcmp(Name(), "ip_timemultiplier") == 0 && g_pSysInterface)
            g_pSysInterface->Set_TimeMultiplier(static_cast<float>(std::atof(ppszArgV[1])));
    }

    ZDebugString::ZDebugString(const char* pszName, const char* pszDescription, const char* pszValue)
        : ZDebugCommand(pszName, pszDescription)
    {
        m_szString[0] = '\0';
        CopyString(pszValue);
    }

    void ZDebugString::Execute(uint32_t iArgC, const char** ppszArgV)
    {
        if (iArgC == 1)
        {
            std::printf("%s=%s\n", Name(), m_szString);
        }
        else if (iArgC >= 2 && ppszArgV && ppszArgV[1])
        {
            CopyString(ppszArgV[1]);
        }
    }

    void ZDebugString::CopyString(const char* pszValue)
    {
        if (!pszValue)
            return;

        // PS2 0x375ECC stores at most 127 bytes plus the terminator.
        auto length = std::strlen(pszValue);
        if (length >= sizeof(m_szString))
            length = sizeof(m_szString) - 1;
        std::strncpy(m_szString, pszValue, length);
        m_szString[length] = '\0';
    }

    ZDebugString::operator const char*() const
    {
        return m_szString;
    }
}
