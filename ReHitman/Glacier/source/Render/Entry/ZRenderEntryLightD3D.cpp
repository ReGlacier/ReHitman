#include <Glacier/Render/Entry/ZRenderEntryLightD3D.h>
#include <Glacier/Geom/ZLIGHT.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Camera/ZCameraSpace.h>
#include <Glacier/Render/ZRenderWintelD3D.h>
#include <Glacier/Render/Cmd/ZRenderCommands.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/Entry/ZRenderEntryCameraD3D.h>
#include <Glacier/Render/Entry/ZRenderEntryLists.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Prim/ELightType.h>
#include <Glacier/Render/Prim/SPrimLightSpot.h>
#include <Glacier/Render/Prim/SPrimLightSpotSquare.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>
#include <Glacier/Render/ZViewSpace.h>
#include <Glacier/Render/View/ZRenderView.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniMemory.h>
#include <algorithm>
#include <cmath>
#include <cstring>


namespace Glacier
{
    namespace
    {
        struct LightSetupPayload
        {
            uint8_t lShadow;
            uint8_t pad[3];
            const SPrimLight* pLight;
            ZVector3 vDirection;
            ZVector3 vRange;
            ZMatrix worldToLight;
            ZMat4x4 projection;
        };
        RE_VERIFY_SIZE(LightSetupPayload, 0x90);

        struct LightShadowPayload
        {
            ZMatrix worldToLight;
            ZMat4x4 projection;
            uint32_t lUnused;
        };
        RE_VERIFY_SIZE(LightShadowPayload, 0x74);

        struct LightPassPayload
        {
            float data[4];
            uint8_t bLight;
            uint8_t pad[3];
        };
        RE_VERIFY_SIZE(LightPassPayload, 0x14);

        struct LightHandlePayload
        {
            const SPrimLight* pLight;
            uint8_t lIndex;
            uint8_t pad[3];
        };
        RE_VERIFY_SIZE(LightHandlePayload, 8);

        ZCmdList::ZCmd* BeginLightCommand(ZCmdList* pCmdList, ZRenderView* pView, ZCmdList::CMD eType)
        {
            auto* pCmd = pCmdList->Current();
            pCmd->m_lType = eType;
            pCmd->m_pRenderEntryGeom = nullptr;
            pCmd->m_pCmdList = pCmdList;
            pCmd->m_pRenderView = pView;
            pCmd->m_lLayer = 0;
            pCmd->m_lNrObjects = 0;
            pCmdList->NextCommand();
            return pCmd;
        }

        ZVector3 TransformPoint(const ZMatrix& matrix, const ZVector3& point)
        {
            ZVector3 result = point;
            TransformRootVector(result, matrix.m0);
            result += matrix.p0;
            return result;
        }

        void BuildPerspective(ZMat4x4& projection, float fov, float aspect, float nearPlane, float farPlane)
        {
            ZASSERT(std::fabs(farPlane - nearPlane) > 0.0099999998f);
            ZASSERT(std::fabs(std::sin(fov * 0.5f)) > 0.0000099999997f);
            std::memset(projection.data, 0, sizeof(projection.data));
            const float yScale = 1.0f / std::tan(fov * 0.5f);
            projection.data[0] = yScale / aspect;
            projection.data[5] = yScale;
            projection.data[10] = farPlane / (farPlane - nearPlane);
            projection.data[11] = 1.0f;
            projection.data[14] = -farPlane * nearPlane / (farPlane - nearPlane);
        }

        void AddLightDraw(ZCmdList* pCmdList, ZRenderView* pView, ZRenderEntry** ppEntries,
            uint32_t lCount, const ZVector3& observer, float lodScale, uint32_t layer, uint32_t transparency)
        {
            CmdDrawEntries(pCmdList, pView, const_cast<const ZRenderEntry**>(ppEntries), lCount,
                observer, lodScale, layer, 1, transparency);
        }

        ZMatrix InverseTransform(const ZMatrix& matrix)
        {
            ZMatrix inverse;
            tmat(inverse.m0, matrix.m0);
            vmtmul(inverse.p0.Get(), matrix.p0.Get(), matrix.m0.Get());
            vneg(inverse.p0.Get());
            return inverse;
        }

        // PC 0x4B29A0 -> 0x4881C0: directional/environment primitives have no spot tail.
        void BuildLightProjection(ZMat4x4& projection, const SPrimLight* light)
        {
            float fov = 1.5707964f;
            float aspect = 1.0f;
            float farRange = 100000.0f;
            if (light->lLightType <= LTSPOTSQUARE)
            {
                farRange = static_cast<const SPrimLightOmni*>(light)->fFarRange;
                if (light->lLightType == LTSPOT)
                    fov = static_cast<const SPrimLightSpot*>(light)->fFallOff * 2.0f;
                else if (light->lLightType == LTSPOTSQUARE)
                {
                    const auto* square = static_cast<const SPrimLightSpotSquare*>(light);
                    aspect = square->fAspect;
                    fov = static_cast<float>(2.0 * std::atan2(
                        std::tan(square->fFallOff) / std::sqrt(aspect), 1.0));
                }
            }
            BuildPerspective(projection, fov, aspect, 5.0f, farRange);
        }

        // PC 0x4AF760 takes camera-space points and regenerates the camera projection.
        bool ProjectBounds(ZVector4& bounds, const ZVector3* pCorners, uint32_t count,
            ZCAMERA* camera, ZRenderView* view)
        {
            auto* render = static_cast<ZRenderWintelD3D*>(view->m_pRender);
            const uint32_t* viewport = view->Viewport();
            ZCameraSpace cameraSpace;
            cameraSpace = camera;
            ZMat4x4 projection;
            render->CreateFrustumFromCameraSpace(&projection, &cameraSpace, viewport, true, false);
            float minX = 9.9999997e37f;
            float maxX = -9.9999997e37f;
            float minY = 9.9999997e37f;
            float maxY = -9.9999997e37f;
            const float width = static_cast<float>(viewport[2] - viewport[0]);
            const float height = static_cast<float>(viewport[3] - viewport[1]);
            for (uint32_t i = 0; i < count; ++i)
            {
                const ZVector3& view = pCorners[i];
                float ndcX;
                float ndcY;
                if (view.z > 0.0f)
                {
                    const float clipX = projection.data[0] * view.x + projection.data[4] * view.y
                        + projection.data[8] * view.z + projection.data[12];
                    const float clipY = projection.data[1] * view.x + projection.data[5] * view.y
                        + projection.data[9] * view.z + projection.data[13];
                    const float clipW = projection.data[3] * view.x + projection.data[7] * view.y
                        + projection.data[11] * view.z + projection.data[15];
                    ndcX = clipX;
                    ndcY = clipY;
                    if (clipW != 0.0f)
                    {
                        ndcX /= clipW;
                        ndcY /= clipW;
                    }
                    if (ndcX < -1.0f) ndcX = -1.0f;
                    else if (ndcX > 1.0f) ndcX = 1.0f;
                    if (ndcY < -1.0f) ndcY = -1.0f;
                    else if (ndcY > 1.0f) ndcY = 1.0f;
                }
                else
                {
                    ndcX = view.x >= 0.0f ? 1.0f : -1.0f;
                    ndcY = view.y >= 0.0f ? 1.0f : -1.0f;
                }
                const float screenX = ndcX * width * 0.5f + static_cast<float>(viewport[0]) + width * 0.5f;
                const float screenY = ndcY * height * 0.5f + static_cast<float>(viewport[1]) + height * 0.5f;
                minX = (std::min)(minX, screenX);
                maxX = (std::max)(maxX, screenX);
                minY = (std::min)(minY, screenY);
                maxY = (std::max)(maxY, screenY);
            }
            const float renderHeight = static_cast<float>(render->GetSizeY());
            bounds = ZVector4(minX, maxX, renderHeight - minY, renderHeight - maxY);
            return minX != maxX && minY != maxY;
        }
    }

    ZRenderEntryLightD3D::ZRenderEntryLightD3D(const ZRenderEntryGeomCreateInfo& sInfo)
        : ZRenderEntryLight(sInfo)
    {
    }

    ZRenderEntryLightD3D::~ZRenderEntryLightD3D() = default;

    void ZRenderEntryLightD3D::GetVisible(ZCmdList* pCmdList, ZRenderEntryGeom* pGeomEntry, ZViewSpace* pViewSpace, ZRenderView* pView, ZRenderEntryLists* pEntryList)
    {
        if (!pCmdList || !pGeomEntry || !pViewSpace || !pView || !pEntryList
            || pGeomEntry->GetType() != RT_CAMERA)
            return;

        auto* pCameraEntry = static_cast<ZRenderEntryCameraD3D*>(pGeomEntry);
        if ((pCameraEntry->m_lDrawConForbid & 2u) != 0)
            return;

        // PC 0x4B65A1: F6 40 0E 02 tests light control, not PTLIGHT (12).
        const auto* pLight = GetPrimLight().Get<SPrimLight>();
        if (!pLight || (pLight->lLightControl & 2u) == 0 || !ZSharedResourcesD3D::g_pInstance
            || ZSharedResourcesD3D::g_pInstance->m_lShaderQuality < 2u)
            return;

        auto* pCameraBase = pGeomEntry->GetBaseGeom();
        auto* pCamera = pCameraBase ? static_cast<ZCAMERA*>(pCameraBase->GetGeom()) : nullptr;
        auto* pDraw = static_cast<ZRenderDraw*>(IDraw::Instance());
        if (!pCamera || !pDraw)
            return;

        const auto lightType = pLight->lLightType;
        const bool directional = lightType == LTENVIRONMENT || lightType == LTDIRECTIONAL;
        const bool castShadows = g_pSysInterface->m_lShadowDetail > 0
            && (!m_pBaseGeom || (m_pBaseGeom->m_lControl & 0x10000u) != 0);
        const float farRange = lightType <= LTSPOTSQUARE
            ? static_cast<const SPrimLightOmni*>(pLight)->fFarRange : 100000.0f;
        const ZVector3 observer = pGeomEntry->m_ObjectToWorldMatrix.p0;
        ZMatrix lightToWorld = m_ObjectToWorldMatrix;
        if (directional)
            vaddscalar(lightToWorld.p0.Get(), observer.Get(), lightToWorld.m0.ZAxis().Get(), -50000.0f);
        const ZVector3 clippingReference = directional ? lightToWorld.m0.ZAxis() : lightToWorld.p0;
        const ZMatrix worldToCamera = InverseTransform(pGeomEntry->m_ObjectToWorldMatrix);
        float cameraPlanes[6][4];
        for (uint32_t i = 0; i < 6; ++i)
            pViewSpace->GetClipPlane(i, cameraPlanes[i]);

        float lightPlanes[6][4] {};
        uint32_t lightPlaneCount = 0;
        ZVector4 scissor(0.0f, 0.0f, 0.0f, 0.0f);
        bool scissorEnabled = true;
        if (lightType == LTOMNI)
        {
            const ZVector3 center = TransformPoint(worldToCamera, lightToWorld.p0);
            if (center.z + farRange < 0.0f)
                return;

            const uint32_t axes[6] = {6, 3, 0, 6, 3, 0};
            for (uint32_t i = 0; i < 6; ++i)
            {
                const float sign = i < 3 ? 1.0f : -1.0f;
                for (uint32_t component = 0; component < 3; ++component)
                    lightPlanes[i][component] = lightToWorld.m0.data[axes[i] + component] * sign;
                ZVector3 point;
                vaddscalar(point.Get(), lightToWorld.p0.Get(), lightPlanes[i], farRange);
                lightPlanes[i][3] = -vdot(lightPlanes[i], point.Get());
            }
            lightPlaneCount = 6;

            ZVector3 points[4] = {center, center, center, center};
            const double radius = farRange;
            const double horizontalDistance = std::sqrt(center.x * center.x + center.z * center.z);
            if (radius >= horizontalDistance)
            {
                points[0].x = -9.9999997e37f;
                points[1].x = 9.9999997e37f;
            }
            else
            {
                const double angle = std::atan2(static_cast<double>(center.x) / center.z, 1.0);
                const double tangent = std::asin(radius / horizontalDistance);
                points[0].x = static_cast<float>(center.x - std::cos(tangent - angle) * radius);
                points[0].z = static_cast<float>(center.z - std::sin(tangent - angle) * radius);
                points[1].x = static_cast<float>(center.x + std::cos(tangent + angle) * radius);
                points[1].z = static_cast<float>(center.z - std::sin(tangent + angle) * radius);
            }
            const double verticalDistance = std::sqrt(center.y * center.y + center.z * center.z);
            if (radius >= verticalDistance)
            {
                points[2].y = -9.9999997e37f;
                points[3].y = 9.9999997e37f;
            }
            else
            {
                const double angle = std::atan2(static_cast<double>(center.y) / center.z, 1.0);
                const double tangent = std::asin(radius / verticalDistance);
                points[2].y = static_cast<float>(center.y - std::cos(tangent - angle) * radius);
                points[2].z = static_cast<float>(center.z - std::sin(tangent - angle) * radius);
                points[3].y = static_cast<float>(center.y + std::cos(tangent + angle) * radius);
                points[3].z = static_cast<float>(center.z - std::sin(tangent + angle) * radius);
            }
            if (!ProjectBounds(scissor, points, 4, pCamera, pView))
                return;
        }
        else if (lightType == LTSPOT || lightType == LTSPOTSQUARE)
        {
            const auto* spot = static_cast<const SPrimLightSpot*>(pLight);
            const double aspect = lightType == LTSPOTSQUARE
                ? static_cast<const SPrimLightSpotSquare*>(pLight)->fAspect : 1.0;
            const double halfWidth = std::tan(spot->fFallOff) * std::sqrt(aspect) * farRange;
            const ZVector3 extent(static_cast<float>(halfWidth),
                static_cast<float>(halfWidth / aspect), farRange);
            // PC 0x766354 / 0x766318: apex, then four corners in perimeter order.
            const int signs[5][3] = {{0, 0, 0}, {-1, -1, 1}, {-1, 1, 1}, {1, 1, 1}, {1, -1, 1}};
            const uint32_t faces[5][3] = {{0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 4, 1}, {1, 3, 2}};
            ZVector3 worldPoints[5], cameraPoints[5];
            for (uint32_t i = 0; i < 5; ++i)
            {
                worldPoints[i] = TransformPoint(lightToWorld,
                    ZVector3(extent.x * signs[i][0], extent.y * signs[i][1], extent.z * signs[i][2]));
                cameraPoints[i] = TransformPoint(worldToCamera, worldPoints[i]);
            }
            uint32_t insideFaces = 0;
            for (uint32_t i = 0; i < 5; ++i)
            {
                const auto* face = faces[i];
                ZVector3 a = cameraPoints[face[0]] - cameraPoints[face[1]];
                ZVector3 b = cameraPoints[face[2]] - cameraPoints[face[1]];
                ZVector3 normal;
                vcross(normal.Get(), a.Get(), b.Get());
                vnorm(normal);
                if (-vdot(normal.Get(), cameraPoints[face[0]].Get()) > 0.0f)
                    ++insideFaces;
                a = worldPoints[face[0]] - worldPoints[face[1]];
                b = worldPoints[face[2]] - worldPoints[face[1]];
                vcross(lightPlanes[i], b.Get(), a.Get());
                vnorm(lightPlanes[i]);
                lightPlanes[i][3] = -vdot(lightPlanes[i], worldPoints[face[0]].Get());
            }
            lightPlaneCount = 5;
            scissorEnabled = insideFaces != 5;
            if (scissorEnabled && !ProjectBounds(scissor, cameraPoints, 5, pCamera, pView))
                return;
        }
        else
            scissorEnabled = false;

        ZVector3 oldPosition, oldInnerRoom;
        pViewSpace->GetPosition(oldPosition);
        pViewSpace->GetPositionInnerRoom(oldInnerRoom);
        pViewSpace->SetPosition(lightToWorld.p0);
        pViewSpace->SetPositionInnerRoom(oldPosition);
        for (uint32_t i = 0; i < 6; ++i)
        {
            if (i < lightPlaneCount)
                pViewSpace->SetClipPlane(6 + i, lightPlanes[i]);
            pViewSpace->SetClipPlaneEnabled(6 + i, i < lightPlaneCount);
        }

        const float lodScale = pCameraEntry->m_fLODScale;
        ZRenderEntry* casters[2048] {};
        uint32_t casterCount = 0;
        if (castShadows)
        {
            ZVolumeList casterVolumes {};
            pViewSpace->GetVisibleVolumes(&casterVolumes, false, nullptr);
            casterCount = pDraw->CreateRenderEntries(casters, 2048, &casterVolumes,
                pEntryList, this, const_cast<float*>(observer.Get()), lodScale);
        }
        for (uint32_t i = 0; i < 6; ++i)
            pViewSpace->SetClipPlaneEnabled(i, true);
        ZVolumeList receiverVolumes {};
        pViewSpace->GetVisibleVolumes(&receiverVolumes, false, nullptr);
        ZRenderEntry* receivers[2048] {};
        const uint32_t receiverCount = pDraw->CreateRenderEntries(receivers, 2048, &receiverVolumes,
            pEntryList, this, const_cast<float*>(observer.Get()), lodScale);

        // PC 0x90DE48 is -1 with only one reader (0x4B705D), no code writers.
        // Its optional trapezoid-fit arm is unreachable in the inspected executable.
        // The live path retains the original light projection for both packets.
        lightToWorld = m_ObjectToWorldMatrix;
        if (directional)
            vaddscalar(lightToWorld.p0.Get(), observer.Get(), lightToWorld.m0.ZAxis().Get(), -50000.0f);
        const ZMatrix worldToLight = InverseTransform(lightToWorld);
        ZMat4x4 projection;
        BuildLightProjection(projection, pLight);

        LightSetupPayload setup {};
        setup.lShadow = castShadows ? 1 : 0;
        setup.pLight = GetPrimLight().Get<SPrimLight>();
        setup.vDirection = m_ObjectToWorldMatrix.m0.ZAxis();
        setup.vRange = ZVector3(5.0f, farRange, 0.0f);
        setup.worldToLight = worldToLight;
        setup.projection = projection;
        LightPassPayload pass {{ scissor.x, scissor.y, scissor.z, scissor.w },
            static_cast<uint8_t>(scissorEnabled), { 0, 0, 0 }};
        auto* pPass = BeginLightCommand(pCmdList, pView, ZCmdList::CMD_SCISSOR_SETUP);
        pPass->AddData(&pass, sizeof(pass));
        auto* pLightSetup = BeginLightCommand(pCmdList, pView, ZCmdList::CMD_LIGHT_SETUP);
        pLightSetup->AddData(&setup, sizeof(setup));
        if (castShadows)
        {
            for (uint32_t i = 0; i < 6; ++i)
            {
                pViewSpace->SetClipPlaneEnabled(i,
                    vdot(cameraPlanes[i], clippingReference.Get()) + cameraPlanes[i][3] < 0.0f);
            }
        }
        auto* pShadow = BeginLightCommand(pCmdList, pView, ZCmdList::CMD_LIGHT_CAST_SHADOWS);
        LightShadowPayload shadow { worldToLight, projection, 0 };
        pShadow->AddData(&shadow, sizeof(shadow));
        if (castShadows)
        {
            auto* pHandle = BeginLightCommand(pCmdList, nullptr, ZCmdList::CMD_DROP_SHADOW_SETUP);
            LightHandlePayload handle { pLight, 0, { 0, 0, 0 } };
            pHandle->AddData(&handle, sizeof(handle));
            AddLightDraw(pCmdList, pView, casters, casterCount, observer, lodScale, 2, 3);
            BeginLightCommand(pCmdList, pView, ZCmdList::CMD_SHADOW_CASTERS_START_2);
        }
        AddLightDraw(pCmdList, pView, receivers, receiverCount, observer, lodScale, 5, 7);
        BeginLightCommand(pCmdList, pView, ZCmdList::CMD_SHADOW_RECEIVERS_START);
        LightPassPayload reset {};
        auto* pReset = BeginLightCommand(pCmdList, pView, ZCmdList::CMD_SCISSOR_SETUP);
        pReset->AddData(&reset, sizeof(reset));
        pViewSpace->SetPosition(oldPosition);
        pViewSpace->SetPositionInnerRoom(oldInnerRoom);
    }

    ZRenderEntryLightD3D* ZRenderEntryLightD3D::Create(const ZRenderEntryGeomCreateInfo& sInfo)
    {
        if (!sInfo.m_pBaseGeom || !sInfo.m_pBaseGeom->IsDerivedFrom<ZLIGHT>())
            return nullptr;

        return ZUniMemory::New<ZRenderEntryLightD3D>(sInfo);
    }
}
