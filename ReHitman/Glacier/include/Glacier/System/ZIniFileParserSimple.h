#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/MYSTR.h>
#include <Glacier/ZSTL/STLport.h>
#include <Glacier/ZSTL/zstring.h>
#include <cstdint>


namespace Glacier
{
    class ZIniFileParserSimple
    {
    public:
        ZIniFileParserSimple();
        ~ZIniFileParserSimple();

        MYSTR ProcessCmdLine(const char* pszCmdLine);
        bool ParseIniFile(const char* pszContents);

        // members
        MYSTR m_sIniFile;                                        //0x00
        stlp::vector<int>* m_pDefActiveStack;                    //0x80
        stlp::map<zstring, zstring>* m_pDefines;                 //0x84
        stlp::vector<zstring>* m_pExtraOptions;                  //0x88
        stlp::vector<zstring>* m_pTokens;                        //0x8C
    };
    RE_VERIFY_SIZE(ZIniFileParserSimple, 0x90);

#ifdef REHITMAN_TESTS
    namespace ZIniFileParserSimpleTests
    {
        bool IsSpace(char c);
        void RemoveTrailingSpaces(char* pszText);
        const char* CopyName(char* pszOut, const char* pszIn);
        const char* CopyArgs(char* pszOut, const char* pszIn);
        bool NextToken(const char** ppszCursor, char* pszToken);
        void ParseOptionLine(const char* pszLine, char* pszName, char* pszArgs);
    }
#endif
}
