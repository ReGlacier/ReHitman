#if defined(REHITMAN_STLPORT_ADAPTER_FIRST)
#include <Glacier/ZSTL/STLport.h>
#endif

#include <algorithm>
#include <map>
#include <string>
#include <type_traits>
#include <vector>

#include <Glacier/ZSTL/STLport.h>

#if defined(std) || defined(_STL)
#error STLport adapter leaked a namespace macro
#endif

static_assert(std::is_same_v<stlp::string::traits_type, stlp::char_traits<char>>);
static_assert(!std::is_same_v<stlp::char_traits<char>, std::char_traits<char>>);
static_assert(!std::is_same_v<stlp::string, std::string>);
static_assert(sizeof(stlp::string) == 3 * sizeof(void*));
static_assert(std::is_same_v<stlp::wstring::traits_type, stlp::char_traits<wchar_t>>);

int main()
{
    std::map<int, int> nativeMap;
    std::vector<int> nativeVector;
    stlp::map<int, int> glacierMap;
    stlp::vector<int> glacierVector;

    nativeMap[1] = 2;
    nativeVector.push_back(3);
    nativeVector.push_back(2);
    glacierMap[4] = 5;
    glacierVector.push_back(9);
    glacierVector.push_back(6);
    std::sort(nativeVector.begin(), nativeVector.end());
    stlp::sort(glacierVector.begin(), glacierVector.end());
    std::string nativeString("host");
    stlp::string glacierString("engine");
    stlp::wstring glacierWideString(L"wide");
    nativeString += " string";
    glacierString += " string";
    glacierWideString += L" string";

    return nativeMap[1] == 2 && glacierMap[4] == 5
        && nativeVector[0] == 2 && nativeVector[1] == 3
        && glacierVector[0] == 6 && glacierVector[1] == 9
        && nativeString == "host string" && glacierString == "engine string"
        && glacierWideString == L"wide string" ? 0 : 1;
}
