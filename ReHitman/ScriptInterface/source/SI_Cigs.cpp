#include <SI/SI_Cigs.h>
#include <Glacier/Geom/ZCigs.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    void Cigs__Getcig(ZREF rCigs, ZREF& rCig)
    {
        auto* pCigs = static_cast<ZCigs*>(ZGEOM::RefToPtr(rCigs));
        if (pCigs)
        {
            rCig = 0;
            pCigs->GetCig(rCig);
        }
        else
        {
            ZMSG_CH(static_cast<uChannelEnums>(12), "pC is NULL");
        }
    }

    void Cigs__Freecig(ZREF rCigs, ZREF rCig)
    {
        auto* pCigs = static_cast<ZCigs*>(ZGEOM::RefToPtr(rCigs));
        if (pCigs)
            pCigs->FreeCig(rCig);
        else
            ZMSG_CH(static_cast<uChannelEnums>(12), "pC is NULL");
    }
}
