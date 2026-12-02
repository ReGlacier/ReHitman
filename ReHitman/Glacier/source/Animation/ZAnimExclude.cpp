#include <Glacier/Animation/ZAnimExclude.h>
#include <cstring>

namespace Glacier
{
    ZAnimExclude::ZAnimExclude()
        : m_bInit(false)
    {
    }

    ZAnimExclude::~ZAnimExclude() = default;

    void ZAnimExclude::InitPackedExcludeAnimNames(uint32_t* pNames)
    {
        const int32_t count = static_cast<int32_t>(*pNames);
        const char* cursor = reinterpret_cast<const char*>(pNames + 1);
        for (int32_t i = 0; i < count; ++i)
        {
            const int length = static_cast<signed char>(*cursor++);
            char name[1024]{};
            std::memcpy(name, cursor, length);
            m_vActualExcludedAnimsNames.insert(zstring(name));
            cursor += length;
        }
    }
}
