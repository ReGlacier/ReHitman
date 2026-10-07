#include <Glacier/Geom/ZGeomListTypeUtils.h>
#include <Glacier/Geom/ZSHAPE.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Geom/ZBOUND.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIGHT.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/ZGEOMCLASSINFO.h>


namespace Glacier
{
    eBaseGeomListTypes GetBaseGeomListType(ZBaseGeom* pBaseGeom)
    {
        if (!pBaseGeom)
        {
            return eBaseGeomListTypes::BGLT_Other; 
        }

        if (pBaseGeom->IsDerivedFrom<ZSHAPE>())
        {
            return eBaseGeomListTypes::BGLT_StdObj;
        }

        if (pBaseGeom->IsDerivedFrom<ZSTDOBJ>())
        {
            if (pBaseGeom->IsDerivedFrom<ZBOUND>())
            {
                return eBaseGeomListTypes::BGLT_Other;
            }

            // PC 0x431AC0: a plain ZSTDOBJ goes to the StdObj list, a ZSNDOBJ
            // (sound, never drawn) goes to Other.
            return pBaseGeom->IsDerivedFrom<ZSNDOBJ>() ? eBaseGeomListTypes::BGLT_Other : eBaseGeomListTypes::BGLT_StdObj;
        }

        if (pBaseGeom->IsDerivedFrom<ZGROUP>())
        {
            return eBaseGeomListTypes::BGLT_Group;
        }

        if (pBaseGeom->IsDerivedFrom<ZLIGHT>())
        {
            return eBaseGeomListTypes::BGLT_Light;
        }

        return eBaseGeomListTypes::BGLT_Other;
    }

    eBaseGeomListTypes GetBaseGeomListType(const ZGEOMCLASSINFO* pClassInfo)
    {
        if (!pClassInfo)
        {
            return eBaseGeomListTypes::BGLT_Other;
        }

        if (pClassInfo->IsDerviedFrom<ZSHAPE>())
        {
            return eBaseGeomListTypes::BGLT_StdObj;
        }

        if (pClassInfo->IsDerviedFrom<ZSTDOBJ>())
        {
            if (pClassInfo->IsDerviedFrom<ZBOUND>())
            {
                return eBaseGeomListTypes::BGLT_Other;
            }

            // PC 0x431AC0: a plain ZSTDOBJ goes to the StdObj list, a ZSNDOBJ
            // (sound, never drawn) goes to Other.
            return pClassInfo->IsDerviedFrom<ZSNDOBJ>() ? eBaseGeomListTypes::BGLT_Other : eBaseGeomListTypes::BGLT_StdObj;
        }

        if (pClassInfo->IsDerviedFrom<ZGROUP>())
        {
            return eBaseGeomListTypes::BGLT_Group;
        }

        if (pClassInfo->IsDerviedFrom<ZLIGHT>())
        {
            return eBaseGeomListTypes::BGLT_Light;
        }

        return eBaseGeomListTypes::BGLT_Other;
    }
}
