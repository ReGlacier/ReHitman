#include <SI/SI_Engine.h>

#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Com/CComRead.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>


namespace Glacier
{
    // PC ScriptInterfaces[644..646] all point to the empty body at 0x4715C0.
    // Only PS2 routes these through IOIformat (including %A/%N and packed floats).
    void Print(const char* format, ...)
    {
    }

    void Error(const char* format, ...)
    {
    }

    void Warning(const char* format, ...)
    {
    }

    void Zscassert(bool bCond)
    {
        // Restore the PS2 assertion; the retail PC registry strips this as well.
        ZASSERT(bCond);
    }

    float Engine__Random()
    {
        return g_pSysInterface->FRand(nullptr, 0);
    }

    int Engine__Randomrange(int min, int max)
    {
        return static_cast<int>(static_cast<double>(g_pSysInterface->FRand(nullptr, 0)) * (max - min) + min);
    }

    float Engine__Gettime()
    {
        return static_cast<float>(g_pSysInterface->FrameTime);
    }

    ZREF Engine__Getsceneval(const char* name)
    {
        CComRead sRead { g_pSysInterface->m_pEngineData->GetSceneCom(), name };
        return static_cast<ZREF>(sRead);
    }

    void Engine__Setsceneval(const char* name, ZREF value)
    {
        g_pSysInterface->m_pEngineData->GetSceneCom()->SetVal(name, value, CCOMType::CCOM_TYPE_REF);
    }

    bool Engine__Localeexists(const char* name)
    {
        return g_pSysInterface->m_pEngineData->m_pLocaleResources->HasResource(name);
    }

    bool Engine__Isvalidvector(float x, float y, float z)
    {
        return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
    }
}
