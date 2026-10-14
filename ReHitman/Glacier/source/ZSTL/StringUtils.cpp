#include <Glacier/ZSTL/StringUtils.h>
#include <cstring>


namespace Glacier
{
    const char* cstrcmp(const char* text, const char* substring)
    {
        const size_t length = std::strlen(text);
        const size_t needleLength = std::strlen(substring);
        if (length < needleLength) return nullptr;
        for (size_t i = 0; i <= length - needleLength; ++i)
            if (memicmp(text + i, substring, needleLength) == 0) return text + i;
        return nullptr;
    }

    uint32_t striwcmp(const char* str, const char* wildcard)
    {
        const char* s = str;
        const char* w = wildcard;

        if (!*w)
            return 0;

        while (true)
        {
            if (*w == '*')
            {
                const char* nextChunk = w + 1;
                const char* nextStar = strchr(nextChunk, '*');
                w = nextStar;

                if (!nextStar)
                {
                    const size_t stringLength = strlen(s);
                    const size_t chunkLength = strlen(nextChunk);
                    return stringLength >= chunkLength
                        ? static_cast<uint32_t>(stricmp(&s[stringLength - chunkLength], nextChunk))
                        : 1u;
                }

                const size_t chunkLength = static_cast<size_t>(nextStar - nextChunk);
                if (nextStar == nextChunk)
                    return 0;

                const size_t stringLength = strlen(s);
                if (stringLength < chunkLength)
                    return static_cast<uint32_t>(-1);

                const size_t maxSearchPosition = stringLength - chunkLength;
                size_t checked = 0;
                while (memicmp(nextChunk, s, chunkLength) != 0)
                {
                    ++checked;
                    ++s;
                    if (checked == maxSearchPosition + 1)
                        return static_cast<uint32_t>(-1);
                }
            }
            else
            {
                const char* nextStar = strchr(w, '*');
                if (!nextStar)
                    return static_cast<uint32_t>(stricmp(w, s));

                const size_t chunkLength = static_cast<size_t>(nextStar - w);
                if (memicmp(w, s, chunkLength) != 0)
                    return static_cast<uint32_t>(-1);

                s += chunkLength;
                w = nextStar;
            }

            if (!*w)
                return 0;
        }
    }

    int strcasecmp(const char* pszLhs, const char* pszRhs)
    {
#       ifdef _WIN32
        return _stricmp(pszLhs, pszRhs);
#       else
        return StrCaseCmp(pszLhs, pszRhs);
#       endif
    }
}
