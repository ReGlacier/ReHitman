#pragma once

#include <cstdint>


namespace Glacier
{
    uint32_t striwcmp(const char* str, const char* wildcard);
    int strcasecmp(const char* pszLhs, const char* pszRhs);
    const char* cstrcmp(const char* text, const char* substring); // PC 0x438F70
}
