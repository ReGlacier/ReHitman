#include <SI/SI_Istring.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <cstring>


namespace Glacier
{
    bool Istring__Isnameequal(ZREF geom, const char* name)
    {
        auto* pGeom = ZGEOM::RefToPtr(geom);
        if (!pGeom)
            return false;

        const char* pszGeomName = pGeom->Name();
        if (!pszGeomName)
        {
            pszGeomName = "<NONAME>";
        }

        return stricmp(name, pszGeomName) == 0;
    }

    bool Istring__Isnamecontains(ZREF geom, const char* name)
    {
        auto* pGeom = ZGEOM::RefToPtr(geom);
        if (!pGeom)
            return false;

        const char* pszGeomName = pGeom->Name();
        if (!pszGeomName)
        {
            pszGeomName = "<NONAME>";
        }

        // PC 0x5A1310 and PS2 both search the supplied string for the geom's name.
        return cstrcmp(name, pszGeomName) != nullptr;
    }

    bool Istring__Isempty(const char* value)
    {
        return !value || !strlen(value);
    }
}
