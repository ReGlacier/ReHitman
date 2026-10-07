#include <Glacier/System/ZIniFileParserSimple.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>

#include <cstring>

#include <Glacier/ZUniAssert.h>


namespace Glacier
{
    namespace
    {
        constexpr int kMaxOptionLineLength = 0x1FF;
        constexpr int kLineBufferSize = 0x200;

        bool IsSpaceImpl(char c)
        {
            return c == ' ' || c == '\t' || c == '\r' || c == '\n';
        }

        void RemoveTrailingSpacesImpl(char* pszText)
        {
            ZASSERT(pszText != nullptr);

            int length = static_cast<int>(std::strlen(pszText));
            if (length <= 0)
            {
                return;
            }

            for (char* current = &pszText[length - 1]; current != pszText; --current)
            {
                if (!IsSpaceImpl(*current))
                {
                    break;
                }

                *current = '\0';
            }
        }

        const char* CopyNameImpl(char* pszOut, const char* pszIn)
        {
            ZASSERT(pszOut != nullptr);
            ZASSERT(pszIn != nullptr);

            while (IsSpaceImpl(*pszIn))
            {
                ++pszIn;
            }

            while (*pszIn && !IsSpaceImpl(*pszIn))
            {
                *pszOut++ = *pszIn++;
            }

            *pszOut = '\0';
            return pszIn;
        }

        const char* CopyArgsImpl(char* pszOut, const char* pszIn)
        {
            ZASSERT(pszOut != nullptr);
            ZASSERT(pszIn != nullptr);

            while (IsSpaceImpl(*pszIn))
            {
                ++pszIn;
            }

            while (*pszIn)
            {
                *pszOut++ = *pszIn++;
            }

            *pszOut = '\0';
            return pszIn;
        }

        // PC sub_4451D0: reads the next command line token into pszToken.
        // Tokens are separated by ' ', '\t', '\r', '\n'; "quoted" sections are
        // concatenated into the token with the quotes stripped, so quoted text
        // may contain separators. Returns false when no (non-empty) token was
        // produced; the cursor is still advanced past the consumed text.
        bool NextTokenImpl(const char** ppszCursor, char* pszToken)
        {
            ZASSERT(ppszCursor != nullptr);
            ZASSERT(*ppszCursor != nullptr);
            ZASSERT(pszToken != nullptr);

            const char* cursor = *ppszCursor;
            int length = 0;
            pszToken[0] = '\0';

            while (IsSpaceImpl(*cursor))
            {
                ++cursor;
                if (*cursor == '\0')
                {
                    *ppszCursor = cursor;
                    return false;
                }
            }

            while (*cursor && !IsSpaceImpl(*cursor))
            {
                if (*cursor == '"')
                {
                    ++cursor;
                    while (*cursor && *cursor != '"')
                    {
                        ZASSERT(length < kLineBufferSize - 1);
                        pszToken[length++] = *cursor++;
                    }
                    if (*cursor)
                    {
                        ++cursor;
                    }
                }
                else
                {
                    ZASSERT(length < kLineBufferSize - 1);
                    pszToken[length++] = *cursor++;
                }
            }

            pszToken[length] = '\0';
            *ppszCursor = cursor;
            return length > 0;
        }

        void ParseOptionLineImpl(const char* pszLine, char* pszName, char* pszArgs)
        {
            ZASSERT(pszLine != nullptr);
            ZASSERT(pszName != nullptr);
            ZASSERT(pszArgs != nullptr);
            ZASSERT(std::strlen(pszLine) < kMaxOptionLineLength);

            char line[kLineBufferSize]{};
            std::strcpy(line, pszLine);

            char* separator = std::strchr(line, '=');
            if (separator)
            {
                *separator = ' ';
            }

            const char* args = CopyNameImpl(pszName, line);
            CopyArgsImpl(pszArgs, args);
            RemoveTrailingSpacesImpl(pszArgs);
        }
    }

    // PC 0x445AA0: default MYSTR followed by four heap-allocated, empty
    // containers (vector<int>, map<zstring,zstring>, vector<zstring> x2).
    ZIniFileParserSimple::ZIniFileParserSimple()
    {
        m_pDefActiveStack = ZUniMemory::New<stlp::vector<int>>();
        m_pDefines = ZUniMemory::New<stlp::map<zstring, zstring>>();
        m_pExtraOptions = ZUniMemory::New<stlp::vector<zstring>>();
        m_pTokens = ZUniMemory::New<stlp::vector<zstring>>();
    }

    // PC 0x445E40.
    ZIniFileParserSimple::~ZIniFileParserSimple()
    {
        ZUniMemory::Delete<stlp::map<zstring, zstring>>(m_pDefines);
        ZUniMemory::Delete<stlp::vector<zstring>>(m_pExtraOptions);
        ZUniMemory::Delete<stlp::vector<zstring>>(m_pTokens);
        ZUniMemory::Delete<stlp::vector<int>>(m_pDefActiveStack);
    }

    bool ZIniFileParserSimple::ParseIniFile(const char* pszContents)
    {
        ZASSERT(g_pSysInterface != nullptr);

        if (pszContents == nullptr)
        {
            return true;
        }

        // PC 0x445F10 (sub_445A50 = vector::clear): collected "-o" lines are
        // dropped when an ini is parsed — they are never merged into the data
        // in this build (KL1/MiniNinjas Advanced appends them instead).
        m_pExtraOptions->clear();

        const char* current = pszContents;
        char line[kLineBufferSize]{};
        char name[kLineBufferSize]{};
        char args[kLineBufferSize]{};

        while (*current)
        {
            while (*current && (*current == '\r' || *current == '\n'))
            {
                ++current;
            }

            int lineLength = 0;
            while (*current && *current != '\r' && *current != '\n')
            {
                ZASSERT(lineLength < kLineBufferSize - 1);
                line[lineLength++] = *current++;
            }

            line[lineLength] = '\0';
            RemoveTrailingSpacesImpl(line);

            if (line[0] != '/' && line[1] != '/')
            {
                ParseOptionLineImpl(line, name, args);

                g_pSysInterface->SetOption(name, args);
            }
        }

        return true;
    }

    // PC 0x446370: the ini file is NOT the raw command line. The result member
    // starts as "main.ini"; the line is tokenized (sub_4451D0) and each token is
    // dispatched (sub_446030): "-i <file>" and "@<file>" select the ini file,
    // "-o <line>" collects an option line into m_pExtraOptions,
    // "-d/-D <name>[=value]" writes the m_pDefines map ("1" when no '='),
    // "-dbg_ini" is swallowed without an argument, and any other token (e.g.
    // the quoted exe path) is ignored.
    MYSTR ZIniFileParserSimple::ProcessCmdLine(const char* pszCmdLine)
    {
        ZASSERT(pszCmdLine != nullptr);

        m_sIniFile = MYSTR("main.ini");

        const char* cursor = pszCmdLine;
        char token[kLineBufferSize]{};

        while (*cursor)
        {
            if (!NextTokenImpl(&cursor, token))
            {
                continue;
            }

            if (std::strcmp(token, "-o") == 0)
            {
                NextTokenImpl(&cursor, token);
                m_pExtraOptions->push_back(zstring(token));
            }
            else if (std::strcmp(token, "-dbg_ini") == 0)
            {
                // PC 0x446030 swallows the switch alone: no argument consumed,
                // no effect in this build (KL1 MiniNinjas-era Advanced parser
                // behaves the same).
            }
            else if (std::strcmp(token, "-i") == 0)
            {
                NextTokenImpl(&cursor, token);
                m_sIniFile = MYSTR(token);
            }
            else if (std::strcmp(token, "-D") == 0 || std::strcmp(token, "-d") == 0)
            {
                NextTokenImpl(&cursor, token);

                const char* separator = std::strchr(token, '=');
                if (separator == nullptr)
                {
                    (*m_pDefines)[zstring(token)] = zstring("1");
                }
                else
                {
                    (*m_pDefines)[zstring(token, static_cast<uint32_t>(separator - token))] =
                        zstring(separator + 1);
                }
            }
            else if (token[0] == '@')
            {
                m_sIniFile = MYSTR(token + 1);
            }
        }

        return m_sIniFile;
    }

#ifdef REHITMAN_TESTS
    namespace ZIniFileParserSimpleTests
    {
        bool IsSpace(char c)
        {
            return IsSpaceImpl(c);
        }

        void RemoveTrailingSpaces(char* pszText)
        {
            RemoveTrailingSpacesImpl(pszText);
        }

        const char* CopyName(char* pszOut, const char* pszIn)
        {
            return CopyNameImpl(pszOut, pszIn);
        }

        const char* CopyArgs(char* pszOut, const char* pszIn)
        {
            return CopyArgsImpl(pszOut, pszIn);
        }

        bool NextToken(const char** ppszCursor, char* pszToken)
        {
            return NextTokenImpl(ppszCursor, pszToken);
        }

        void ParseOptionLine(const char* pszLine, char* pszName, char* pszArgs)
        {
            ParseOptionLineImpl(pszLine, pszName, pszArgs);
        }
    }
#endif

}
