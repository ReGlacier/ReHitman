#include <SI/SI_Zhm3Boid.h>
#include <BloodMoney/Game/ZHM3Boid.h>
#include <cstdio>

namespace Glacier
{
    namespace
    {
        Hitman::ZHM3Boid* GetZHM3Boid(ZREF ref)
        {
            ZGEOM* geom = ZGEOM::RefToPtr(ref);
            if (!geom)
            {
                printf("ERROR: couldn't convert ref to pointer, in ZHM3Boid.si, shouldn't happen, jmw\n");
                return nullptr;
            }
            if (!geom->IsDerivedFrom<Hitman::ZHM3Boid>())
            {
                printf("ERROR: %s isn't derived from ZHM3Boid\n", geom->Name());
                return nullptr;
            }
            return static_cast<Hitman::ZHM3Boid*>(geom);
        }
    }

    void Zhm3Boid__Die(ZREF rBoid)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->SetBoidState(Hitman::ZHM3Boid::DEAD);
    }

    float Zhm3Boid__Getdistancefrombonetoobject(ZREF rBoid, int boneId, ZREF rTarget)
    {
        auto* boid = GetZHM3Boid(rBoid);
        return boid ? boid->GetDistanceFromBoneToObject(boneId, rTarget) : -1.0f;
    }

    v3 Zhm3Boid__Getfacing(ZREF rBoid)
    {
        auto* boid = GetZHM3Boid(rBoid);
        return boid ? boid->m_vFacing : v3{};
    }

    void Zhm3Boid__Disableboid(ZREF rBoid)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->DisableBoid();
    }

    void Zhm3Boid__Shootintoground(ZREF rBoid)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->ShootIntoGround();
    }

    void Zhm3Boid__Disableallbehaviors(ZREF rBoid)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->DisableAllBehaviors();
    }

    void Zhm3Boid__Updatelocalspace(ZREF rBoid, char updateLocalSpace)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->UpdateLocalSpace(updateLocalSpace != 0);
    }

    void Zhm3Boid__Setminmaxspeed(ZREF rBoid, float minSpeed, float maxSpeed)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->SetMinMaxSpeed(minSpeed, maxSpeed);
    }

    void Zhm3Boid__Resetspeed(ZREF rBoid)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->ResetSpeed();
    }

    void Zhm3Boid__Setminmaxforce(ZREF rBoid, float minForce, float maxForce)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->SetMinMaxForce(minForce, maxForce);
    }

    void Zhm3Boid__Setvisionrangeandangle(ZREF rBoid, float range, float angle)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->SetVisionRangeAndAngle(range, angle);
    }

    void Zhm3Boid__Applyconstantforce(ZREF rBoid, float x, float y, float z, char enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->ApplyConstantForce(x, y, z, enabled != 0);
    }

    void Zhm3Boid__Enablebanking(ZREF rBoid, char enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->EnableBanking(enabled != 0);
    }

    void Zhm3Boid__Setforceconstraint(ZREF rBoid, float x, float y, float z)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->SetForceConstraint(x, y, z);
    }

    void Zhm3Boid__Enableseparation(ZREF rBoid, float weight, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->EnableSeparation(weight, enabled);
    }

    void Zhm3Boid__Enablecohesion(ZREF rBoid, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->EnableCohesion(enabled);
    }

    void Zhm3Boid__Enableallignment(ZREF rBoid, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->EnableAllignment(enabled);
    }

    void Zhm3Boid__Enableflee(ZREF rBoid, ZREF rFlee, float distance, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid))
        {
            if (rFlee) boid->EnableFlee(rFlee, distance, enabled);
            else printf("ERROR: trying to EnableFlee, but rFlee NOT set!\n");
        }
    }

    void Zhm3Boid__Enablefall(ZREF rBoid, float x, float y, float z, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->EnableFall(x, y, z, enabled);
    }

    void Zhm3Boid__Enablestayinbox(ZREF rBoid, ZREF rBox, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid))
        {
            if (rBox) boid->EnableStayInBox(rBox, enabled);
            else printf("ERROR: trying to enableStayInBox, but no box set!\n");
        }
    }

    void Zhm3Boid__Enablestayinspherepos(ZREF rBoid, v3 position, float radius, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->EnableStayInSphere(position, radius, enabled);
    }

    void Zhm3Boid__Enablestayinsphere(ZREF rBoid, ZREF rSphere, float radius, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->EnableStayInSphere(rSphere, radius, enabled);
    }

    void Zhm3Boid__Enablefollowwaypoints(ZREF rBoid, ZREF rWaypointList, float distance, int loop, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid))
        {
            if (rWaypointList) boid->EnableFollowWaypoints(rWaypointList, distance, loop, enabled);
            else printf("ERROR: trying to EnableFollowWaypoints, but no list set\n");
        }
    }

    void Zhm3Boid__Enablewander2D(ZREF rBoid, float minX, float maxX, float minZ, float maxZ, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->EnableWander2D(minX, maxX, minZ, maxZ, enabled);
    }

    void Zhm3Boid__Enableseekref(ZREF rBoid, ZREF rTarget, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid))
        {
            const v3 position{};
            boid->EnableSeek(rTarget, position, enabled);
        }
    }

    void Zhm3Boid__Enableseekpos(ZREF rBoid, v3 position, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->EnableSeek(0, position, enabled);
    }

    void Zhm3Boid__Enablefallbehavior(ZREF rBoid, float x, float y, float z, int enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->EnableFall(x, y, z, enabled);
    }

    void Zhm3Boid__Setdragtarget(ZREF rBoid, ZREF rTarget, int boneId, v3 offset)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->SetDragTarget(rTarget, boneId, offset);
    }

    void Zhm3Boid__Releasedragtarget(ZREF rBoid, char enabled)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->ReleaseDragTarget(enabled != 0);
    }

    void Zhm3Boid__Setpos(ZREF rBoid, float x, float y, float z)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->SetPos(x, y, z);
    }

    void Zhm3Boid__Setglobalbonescale(ZREF rBoid, float scale)
    {
        if (auto* boid = GetZHM3Boid(rBoid)) boid->SetGlobalBoneScale(scale);
    }
}
