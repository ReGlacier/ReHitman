#include <SI/SI_Zhm3Securitycamera.h>
#include <BloodMoney/Background/ZSecurityCamera.h>
#include <Glacier/Geom/ZGEOM.h>

namespace Glacier
{
    ZREF Zhm3Securitycamera__Getfusebox(ZREF rCamera)
    {
        auto* geom = ZGEOM::RefToPtr(rCamera);
        auto* camera = geom ? static_cast<Hitman::ZSecurityCamera*>(geom->FindEvent("SecurityCamera")) : nullptr;
        return camera ? camera->GetFuseBox() : 0;
    }

    int Zhm3Securitycamera__Getradiochannel(ZREF rCamera)
    {
        auto* geom = ZGEOM::RefToPtr(rCamera);
        auto* camera = geom ? static_cast<Hitman::ZSecurityCamera*>(geom->FindEvent("SecurityCamera")) : nullptr;
        return camera ? camera->GetRadioChannel() : 0;
    }

    v3 Zhm3Securitycamera__Getfootpoint(ZREF rCamera)
    {
        auto* geom = ZGEOM::RefToPtr(rCamera);
        auto* camera = geom ? static_cast<Hitman::ZSecurityCamera*>(geom->FindEvent("SecurityCamera")) : nullptr;
        v3 point;
        if (camera)
            camera->GetFootPoint(point);
        return point;
    }
}
