#include <Glacier/ScriptEngine/SF.h>
#include <Glacier/ScriptEngine/Globals.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>


namespace Glacier
{
    bool SF_CheckTimeout()
    {
        return g_pSysInterface->TimeStampCounter(__FILE__, __LINE__) - g_lCurrentScriptMaxTime >= 5001;
    }

    void SF_DebugPrint(const char* format, ...)
    {
        // PC InitializeScriptFunctions binds this slot to the empty sub_4715C0.
    }

    void SF_GetZDefine(const char* pName, void* pData, uint32_t lSize)
    {
        // PC SF_GetZDefine (0x43BB00) clears the requested output.
        memset(pData, 0x0, lSize);
    }

    void SF_Input(void* pData, uint32_t lSize)
    {
        ZASSERT(g_pZScriptCDataBlock != nullptr);

        memcpy(pData, g_pZScriptCDataBlock, lSize);
        g_pZScriptCDataBlock += lSize;
    }

    void SF_Memcpy(void* dest, void* source, uint32_t lSize)
    {
        ZASSERT(dest && source);

        memcpy(dest, source, lSize);
    }

    void SF_Memset(void* dest, uint8_t data, uint32_t lSize)
    {
        ZASSERT(dest);

        memset(dest, data, lSize);
    }

    void SF_Pack(void* pData, uint32_t lSize)
    {
        memset(pData, 0, lSize);
    }

    void SF_Unpack(void* pData, uint32_t lSize)
    {
        memset(pData, 0, lSize);
    }
}