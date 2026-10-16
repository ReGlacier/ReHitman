#include <SI/SI_Scene.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>

namespace Glacier
{
    void Scene__Setobjectposition(ZREF rObject, float x, float y, float z)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (pGeom)
            pGeom->SetWorldPosition({ x, y, z });
        else
            ZERROR("ERROR: Scene.SetObjectPositionV3 pGeomObj is NULL");
    }

    void Scene__Setobjectpositionv3(ZREF rObject, v3 position)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (pGeom)
            pGeom->SetWorldPosition(position);
        else
            ZERROR("ERROR: Scene.SetObjectPositionV3 pGeomObj is NULL");
    }

    v3 Scene__Getobjectposition(ZREF rObject)
    {
        ZVector3 position{};
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (pGeom)
            pGeom->GetWorldPosition(position);
        else
            ZERROR("ERROR: Scene.GetObjectPosition pGeomObj is NULL");
        return position;
    }

    int Scene__Getgeomsinsidebox(ZREF rBox, ZREF* outGeoms, int maxGeoms, bool includeInactive, bool includeChildren)
    {
        auto* pBox = ref_cast<ZBoxPrimitive>(rBox);
        if (!pBox)
            return 0;

        ZMat3x3 matrix;
        ZVector3 position, size;
        pBox->GetRootTM(matrix, position);
        pBox->GetSize(size);
        ZBaseGeom* geoms[32];
        const int count = static_cast<int>(ZCollisionBase::GetCollisionInterface()->GetGeomsInBox(
            geoms, geoms + 32, GT_StdObjs, matrix, position, size,
            0xFF, includeInactive, includeChildren, true));
        // The SI names are historical: these booleans select static/dynamic collision trees.
        const int result = maxGeoms < count ? maxGeoms : count;
        for (int i = 0; i < result; ++i)
            outGeoms[i] = geoms[i]->GetRef();
        return result;
    }

    int Scene__Getactorsinbox(ZREF rBox, ZREF* outActors, int maxActors)
    {
        if (maxActors <= 0)
            return 0;
        auto* pBox = ref_cast<ZBoxPrimitive>(rBox);
        if (!pBox)
            return 0;
        auto* pList = g_pGameData->GetTrackLinkObjectList();
        if (!pList)
            return 0;

        int count = 0;
        if (pList->m_pZList)
        {
            RefRun run;
            pList->m_pZList->RunInitNxtRef(&run);
            for (ZREF ref = pList->m_pZList->RunNxtRef(&run); run; ref = pList->m_pZList->RunNxtRef(&run))
            {
                auto* pGeom = ZGEOM::RefToPtr(ref);
                if (!pGeom)
                    continue;
                ZVector3 point{};
                pGeom->GetRootPoint(point);
                pBox->GetLocalPoint(point);
                if (pBox->CheckPointInside(point, 0.0f))
                {
                    outActors[count++] = ref;
                    if (count == maxActors)
                        break;
                }
            }
        }
        return count;
    }

    bool Scene__Isbox(ZREF rObject)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (!pGeom)
        {
            ZERROR("ERROR: Scene.IsBox pGeomObj is NULL");
            return false;
        }
        return pGeom->IsDerivedFrom<ZBoxPrimitive>();
    }

    bool Scene__Isposinsidebox(ZREF rBox, v3 position)
    {
        auto* pGeom = ZGEOM::RefToPtr(rBox);
        if (!pGeom)
        {
            ZERROR("ERROR: Scene.IsPosInsideBox pGeomObj is NULL");
            return false;
        }
        if (!pGeom->IsDerivedFrom<ZBoxPrimitive>())
        {
            ZERROR("ERROR: Scene.IsPosInsideBox pGeomObj is not a ZBoxPrimitive");
            return false;
        }
        pGeom->GetLocalPoint(position);
        return pGeom->CheckPointInside(position, 0.0f);
    }

    v3 Scene__Getposinbox(ZREF rBox)
    {
        auto* pGeom = ZGEOM::RefToPtr(rBox);
        if (!pGeom)
        {
            ZERROR("ERROR: Scene.GetPosInBox pGeomObj is NULL");
            return {};
        }
        ZVector3 position{};
        if (pGeom->IsDerivedFrom<ZBoxPrimitive>())
            static_cast<ZBoxPrimitive*>(pGeom)->CalcPositionInBox(position);
        else
            pGeom->GetWorldPosition(position);
        return position;
    }

    void Scene__Setscale(ZREF rObject, float x, float y, float z)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (!pGeom)
        {
            ZERROR("ERROR: Scene.GetPosInBox pGeomObj is NULL");
            return;
        }
        if (pGeom->IsDerivedFrom<ZBoxPrimitive>())
            static_cast<ZBoxPrimitive*>(pGeom)->SetScale(x, y, z);
    }

    bool Scene__Objecthascontroller(ZREF rObject, const char* controllerName)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        return pGeom && pGeom->FindEvent(controllerName) != nullptr;
    }

    ZREF Scene__Getcontrolleronobject(ZREF rObject, const char* controllerName)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        auto* pEvent = pGeom ? pGeom->FindEvent(controllerName) : nullptr;
        return pEvent ? pEvent->GetRef() : 0;
    }

    float Scene__Getdistancebetweenobjects(ZREF firstObject, ZREF secondObject)
    {
        auto* pFirst = ZGEOM::RefToPtr(firstObject);
        if (!pFirst)
        {
            ZERROR("ERROR: Scene.getDistanceBetweenObjects pGeom1 is NULL");
            return 1.0e38f;
        }
        auto* pSecond = ZGEOM::RefToPtr(secondObject);
        if (!pSecond)
        {
            ZERROR("ERROR: Scene.getDistanceBetweenObjects pGeom2 is NULL");
            return 1.0e38f;
        }
        ZVector3 first{}, second{};
        pFirst->GetRootPoint(first);
        pSecond->GetRootPoint(second);
        return vdist(first, second);
    }

    float Scene__Getdistbetweenobjectandpos(ZREF rObject, v3 position)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (!pGeom)
        {
            ZERROR("ERROR: Scene.getDistBetweenObjectAndPos pGeom1 is NULL");
            return 1.0e38f;
        }
        ZVector3 point{};
        pGeom->GetRootPoint(point);
        if (pGeom->IsDerivedFrom<ZActor>())
        {
            auto* pBoid = static_cast<ZActor*>(pGeom)->m_pkBoid;
            if (pBoid->m_Weight != 0.0f && pBoid->m_Weight != 2.0f)
            {
                point.x -= pBoid->m_Displacement.x;
                point.z -= pBoid->m_Displacement.y;
            }
        }
        return vdist(point, position);
    }

    float Scene__Getdistbetweenobjectandpos2D(ZREF rObject, v3 position)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (!pGeom)
        {
            ZERROR("ERROR: Scene.getDistBetweenObjectAndPos pGeom1 is NULL");
            return 1.0e38f;
        }
        ZVector3 point{};
        pGeom->GetRootPoint(point);
        point.y = position.y;
        return vdist(point, position);
    }

    int Scene__Getnumofaccessdenies(ZREF rObject, int accessType)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (!pGeom)
        {
            ZERROR("ERROR: Scene.GetNumOfAccessDenies pGeom is NULL");
            return 0;
        }
        struct
        {
            int accessType;
            int count;
        } request{ accessType, 0 };
        const ZMSGID message = g_pEngineData->RegisterZMsg("FriskAccessDenied", 0, __FILE__, __LINE__);
        pGeom->SendCommand(message, &request, nullptr);
        return request.count;
    }

    void Scene__Makeinactive(ZREF rObject)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (!pGeom)
            ZERROR("ERROR: Scene.MakeInactive pGeom is NULL");
        pGeom->MakeInactive();
    }

    void Scene__Makeactive(ZREF rObject)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (!pGeom)
            ZERROR("ERROR: Scene.MakeActive pGeom is NULL");
        pGeom->MakeActive();
    }

    int Scene__Getdoorstatus(ZREF rObject)
    {
        int status = -1;
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (pGeom)
        {
            const ZMSGID message = g_pEngineData->RegisterZMsg("DoorStatus", 0, __FILE__, __LINE__);
            pGeom->SendCommand(message, &status, nullptr);
        }
        return status;
    }

    ZREF Scene__Getparent(ZREF rObject)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        if (!pGeom)
        {
            ZERROR("ERROR: Scene.GetParent pGeom is NULL");
            return 0;
        }
        return pGeom->Parent()->GetRef();
    }

    bool Scene__Isshattered(ZREF rObject)
    {
        auto* pGroup = ref_cast<ZGROUP>(rObject);
        if (!pGroup)
            return false;
        auto* pDelete = pGroup->FindGeom("Delete", nullptr);
        return pDelete && (pDelete->Control() & ZCHIDDEN) != 0;
    }

    bool Scene__Isground(ZREF rObject)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        return pGeom && striwcmp(pGeom->Name(), "*Ground*") == 0;
    }

    bool Scene__Setnoiselevel(ZREF rObject, int level)
    {
        auto* pRoom = ref_cast<ZROOM>(rObject);
        if (!pRoom)
            return false;
        pRoom->m_eNoiseLevel = static_cast<ZROOM::ENoiseLevel>(level);
        return true;
    }

    int Scene__Getnoiselevel(ZREF rObject)
    {
        auto* pRoom = ref_cast<ZROOM>(rObject);
        return pRoom ? static_cast<int>(pRoom->m_eNoiseLevel) : -1;
    }

    bool Scene__Getisinoutsidelocation(ZREF rObject)
    {
        auto* pGeom = ZGEOM::RefToPtr(rObject);
        auto* pRoom = pGeom ? pGeom->BaseGeom()->GetOwnerRoom() : nullptr;
        return pRoom && pRoom->m_eLocationState == ZROOM::eOUTSIDE;
    }
}
