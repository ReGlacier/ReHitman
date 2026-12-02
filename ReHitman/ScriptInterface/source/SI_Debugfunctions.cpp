#include <SI/SI_Debugfunctions.h>

#include <Glacier/Geom/ZGEOM.h>

namespace Glacier
{
    // PC ScriptInterfaces[590], [591] and [593] share the empty 0x4715C0 body.
    void Addlinedecay(v3 start, v3 end, int color, float decay)
    {
    }

    void Addvectordecay(v3 start, v3 end, float decay, int color, float arrowLength)
    {
    }

    void Debugfunctions__Displayscriptline(ZREF firstGeom, ZREF secondGeom, int color)
    {
        auto* first = ZGEOM::RefToPtr(firstGeom);
        auto* second = ZGEOM::RefToPtr(secondGeom);
        ZVector3 start{};
        ZVector3 end{};
        first->GetRootPoint(start);
        second->GetRootPoint(end);
    }

    void Debugfunctions__Displayscriptlinefrompos(v3 start, v3 end, int color)
    {
    }

    int Debugfunctions__Displaypermanentscriptline(ZREF firstGeom, ZREF secondGeom, int color)
    {
        auto* first = ZGEOM::RefToPtr(firstGeom);
        auto* second = ZGEOM::RefToPtr(secondGeom);
        ZVector3 start{};
        ZVector3 end{};
        first->GetRootPoint(start);
        second->GetRootPoint(end);
        return 0;
    }

    int Debugfunctions__Displaypermanentscriptlinefrompos(v3 start, v3 end, int color)
    {
        // PC ScriptInterfaces[595] points to the shared return-zero body at 0x6B3640.
        return 0;
    }

    bool Debugfunctions__Modifypermanentscriptline(int line, ZREF firstGeom, ZREF secondGeom, int color)
    {
        if (line == -1)
            return false;

        auto* first = ZGEOM::RefToPtr(firstGeom);
        auto* second = ZGEOM::RefToPtr(secondGeom);
        ZVector3 start{};
        ZVector3 end{};
        first->GetRootPoint(start);
        second->GetRootPoint(end);
        return true;
    }

    int Debugfunctions__Addpermanentscripttext(ZREF geom, int height, int color, const char* format, ...)
    {
        auto* object = ZGEOM::RefToPtr(geom);
        ZVector3 position{};
        object->GetRootPoint(position);
        // PC 0x5A1A70 does not format or draw text and returns the third argument.
        return color;
    }
}
