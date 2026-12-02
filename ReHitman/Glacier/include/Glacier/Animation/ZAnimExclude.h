#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/STLport.h>
#include <Glacier/ZSTL/zstring.h>

namespace Glacier
{
    class ZAnimExclude
    {
    public:
        ZAnimExclude();
        ~ZAnimExclude();
        void InitPackedExcludeAnimNames(uint32_t* pNames);

        stlp::set<zstring> m_vExcludedAnims;
        stlp::set<zstring> m_vActualExcludedAnims;
        stlp::set<zstring> m_vActualExcludedAnimsNames;
        stlp::set<zstring> m_vIncludedAnims;
        bool m_bInit;
    };
    RE_VERIFY_SIZE(ZAnimExclude, 0x34);
    RE_VERIFY_OFFSET(ZAnimExclude, m_vExcludedAnims, 0x00);
    RE_VERIFY_OFFSET(ZAnimExclude, m_vActualExcludedAnims, 0x0C);
    RE_VERIFY_OFFSET(ZAnimExclude, m_vActualExcludedAnimsNames, 0x18);
    RE_VERIFY_OFFSET(ZAnimExclude, m_vIncludedAnims, 0x24);
    RE_VERIFY_OFFSET(ZAnimExclude, m_bInit, 0x30);
}
