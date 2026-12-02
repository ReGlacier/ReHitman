#include <Glacier/Physics/ZCollisionBox.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Physics/ZCommonAlgorithms.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cstring>


namespace Glacier
{
    namespace
    {
        void ScaleComponents(float* out, const float* value, const float* scale)
        {
            for (uint32_t i = 0; i < 3; ++i)
                out[i] = value[i] * scale[i];
        }

        // PC 0x4BE140: project onto the two axes perpendicular to the dominant normal.
        bool CheckCutInside(const float (*triangle)[3], const float* normal, const float* point)
        {
            uint32_t a = 1;
            uint32_t b = 2;
            float dominant = std::fabs(normal[0]);
            if (dominant < std::fabs(normal[1]))
            {
                a = 2;
                b = 0;
                dominant = std::fabs(normal[1]);
            }
            if (dominant < std::fabs(normal[2]))
            {
                a = 0;
                b = 1;
            }
            const float dx = triangle[0][b] - triangle[1][b];
            const float dy = triangle[1][a] - triangle[0][a];
            const float area = (triangle[2][a] - triangle[1][a]) * dx
                             + (triangle[2][b] - triangle[1][b]) * dy;
            const float px = point[a] - triangle[1][a];
            const float py = point[b] - triangle[1][b];
            return (py * dy + px * dx) * area >= 0.0f
                && ((triangle[2][a] - triangle[1][a]) * py
                    + (triangle[1][b] - triangle[2][b]) * px) * area >= 0.0f
                && ((triangle[0][a] - triangle[2][a]) * (point[b] - triangle[0][b])
                    + (point[a] - triangle[0][a]) * (triangle[2][b] - triangle[0][b])) * area >= 0.0f;
        }
    }

    // ZCollisionBox

    ZCollisionBox::ZCollisionBox()
    {
        m_bPushBoxEnabled = false;
        m_fFrameTime = TIMETYPE(0);
        m_fDeltaFrameTime = 0.0f;
        m_pMemBuffer = nullptr;
        m_lMemBufferSize = 0;
        m_bLocked = false;
    }

    void ZCollisionBox::SetMemBuffer(char* pBuffer, uint32_t uiSize)
    {
        m_pMemBuffer = pBuffer;
        m_lMemBufferSize = uiSize;
    }

    void ZCollisionBox::Lock()
    {
        ZASSERT(!m_bLocked);
        m_bLocked = true;
        m_bPushBoxEnabled = false;
    }

    void ZCollisionBox::Unlock()
    {
        ZASSERT(m_bLocked);
        m_bLocked = false;
    }

    bool ZCollisionBox::IsLocked() const
    {
        return m_bLocked;
    }

    void ZCollisionBox::SetPushBox(const float* pfMat, const float* pfPos, const float* pfDimensions)
    {
        m_bPushBoxEnabled = true;
        vcpy(m_vPushBoxDimensions.Get(), pfDimensions);
        GetLocalPoint(m_vPushBoxPosition.Get(), pfPos);
        GetLocalVect(&m_mPushBoxMatrix.data[6], pfMat + 6);
        GetLocalVect(&m_mPushBoxMatrix.data[3], pfMat + 3);
        GetLocalVect(&m_mPushBoxMatrix.data[0], pfMat + 0);
    }

    void ZCollisionBox::SetBox(const float* pfMat, const float* pfPos, const float* pfDimensions)
    {
        ZASSERT(vlen(pfPos) < 1e6f);
        mcpy(m_mBoxMatrix.data, pfMat);
        vcpy(m_vBoxPosition.Get(), pfPos);
        vcpy(m_vBoxDimensions.Get(), pfDimensions);
    }

    void ZCollisionBox::SetGravity(const float* pfGravity)
    {
        // TODO: Finish me
        // vcpy(m_vGravity.Get(), pfGravity);
    }

    void ZCollisionBox::OverrideFrameTime(TIMETYPE ttFrameTime, float fDeltaTime)
    {
        m_fFrameTime = ttFrameTime;
        m_fDeltaFrameTime = fDeltaTime;
    }

    float ZCollisionBox::DeltaTime() const
    {
        if (m_fDeltaFrameTime == 0.0f)
            return g_pSysInterface->DeltaFrameTime;
        return m_fDeltaFrameTime;
    }

    void ZCollisionBox::GetStrips(uint32_t uiFlags)
    {
        ZCollisionBase::GetCollisionInterface()->GetStripsInsideBox(
            &m_lNrStrips,
            m_pMemBuffer,
            m_lMemBufferSize,
            m_mBoxMatrix,
            m_vBoxPosition,
            m_vBoxDimensions,
            uiFlags,
            true,
            true,
            false,
            GT_StdObjs);
    }

    uint32_t ZCollisionBox::StripCount() const
    {
        return m_lNrStrips;
    }

    bool ZCollisionBox::PushSphereOut(float* pfSpherePos, float* pfSphereRadius) const
    {
        if (!m_bPushBoxEnabled)
            return false;

        GetLocalPoint(pfSpherePos);
        const bool bResult = PushLocalSphereOut(pfSpherePos, pfSphereRadius);
        GetRootPoint(pfSpherePos);
        return bResult;
    }

    bool ZCollisionBox::PushLocalSphereOut(float* pfSpherePos, const float* pfSphereRadius) const
    {
        if (!m_bPushBoxEnabled)
            return false;

        float vLocalPos[3];
        float vMaxDist[3];

        vsub(vLocalPos, pfSpherePos, m_vPushBoxPosition.Get());
        vmtmul(vLocalPos, m_mPushBoxMatrix.data);
        vadd(vMaxDist, pfSphereRadius, m_vPushBoxDimensions.Get());

        if (std::fabs(vLocalPos[0]) >= vMaxDist[0])
            return false;
        if (std::fabs(vLocalPos[1]) >= vMaxDist[1])
            return false;
        if (std::fabs(vLocalPos[2]) >= vMaxDist[2])
            return false;

        float fPenX = vMaxDist[0] - vLocalPos[0];
        if (vLocalPos[0] < 0.0f)
            fPenX = -vMaxDist[0] - vLocalPos[0];

        float fPenZ = vMaxDist[2] - vLocalPos[2];
        if (vLocalPos[2] < 0.0f)
            fPenZ = -vMaxDist[2] - vLocalPos[2];

        if (std::fabs(fPenX) >= std::fabs(fPenZ))
        {
            fPenZ += (fPenZ >= 0.0f) ? 0.01f : -0.01f;
            vLocalPos[2] += fPenZ;
        }
        else
        {
            fPenX += (fPenX >= 0.0f) ? 0.01f : -0.01f;
            vLocalPos[0] += fPenX;
        }

        vmmul(pfSpherePos, vLocalPos, m_mPushBoxMatrix.data);
        vadd(pfSpherePos, m_vPushBoxPosition.Get());
        return true;
    }

    bool ZCollisionBox::CheckBoxCollision(const float* pfMat, const float* pfPos, const float* pfSize) const
    {
        float vLocalMat[9];
        float vLocalPos[3];
        float vLocalSize[3];

        mmtmul(vLocalMat, pfMat, m_mBoxMatrix.data);
        GetLocalPoint(vLocalPos, pfPos);
        vcpy(vLocalSize, pfSize);
        return CheckSphereCollisionLocal(vLocalMat, vLocalPos, vLocalSize);
    }

    bool ZCollisionBox::CheckSphereCollision(const float* pfMat, const float* pfPos, const float* pfRadius) const
    {
        float vLocalMat[9];
        float vLocalPos[3];
        float vLocalRadius[3];

        mmtmul(vLocalMat, pfMat, m_mBoxMatrix.data);
        GetLocalPoint(vLocalPos, pfPos);
        vcpy(vLocalRadius, pfRadius);
        return CheckSphereCollisionLocal(vLocalMat, vLocalPos, vLocalRadius);
    }

    bool ZCollisionBox::CheckSphereCollisionLocal(const float* pfInvMat, const float* pfPos, const float* pfRadius) const
    {
        float sphereMatrix[9]{};
        if (pfRadius[0] != 0.0f)
            vscalar(sphereMatrix + 6, pfInvMat + 6, 1.0f / pfRadius[0]);
        if (pfRadius[1] != 0.0f)
            vscalar(sphereMatrix + 3, pfInvMat + 3, 1.0f / pfRadius[1]);
        if (pfRadius[2] != 0.0f)
            vscalar(sphereMatrix, pfInvMat, 1.0f / pfRadius[2]);

        const auto* strip = reinterpret_cast<const ZRawStrip*>(m_pMemBuffer);
        for (uint32_t i = 0; i < m_lNrStrips; ++i)
        {
            uint32_t length = strip->m_lLength;
            const float* vertices = reinterpret_cast<const float*>(strip + 1);
            if ((length & 0x80000000u) != 0)
            {
                length &= 0x7FFFFFFFu;
                for (uint32_t j = 0; j < length; ++j, vertices += 9)
                {
                    if (ZCommonAlgorithms::PolySphColl(pfPos, sphereMatrix, vertices, vertices + 3, vertices + 6))
                        return true;
                }
            }
            else
            {
                for (uint32_t j = 0; j + 2 < length; ++j, vertices += 3)
                {
                    if (ZCommonAlgorithms::PolySphColl(pfPos, sphereMatrix, vertices, vertices + 3, vertices + 6))
                        return true;
                }
                vertices += 6;
            }
            strip = reinterpret_cast<const ZRawStrip*>(vertices);
        }
        return false;
    }

    bool ZCollisionBox::CalcLineCollision(SExtendedImpactInfo* pImpactInfo, const float* pfFrom, const float* pfDir, bool bBothSides) const
    {
        // VERIFIED WITH PC AT 0x4BF520
        ZVector3 from;
        ZVector3 direction;
        GetLocalPoint(from, pfFrom);
        GetLocalVect(direction, pfDir);
        const bool hit = CalcLineCollisionLocal(pImpactInfo, from, direction, bBothSides);
        if (hit)
            vaddscalar(pImpactInfo->vPosition, pfFrom, pfDir, pImpactInfo->fPercent);
        return hit;
    }

    bool ZCollisionBox::CalcLineCollisionLocal(SExtendedImpactInfo* pImpactInfo, const float* pfFrom, const float* pfDir, bool bBothSides) const
    {
        // PC 0x4BE7D0 starts a fresh segment query, independently of incoming impact state.
        pImpactInfo->fPercent = 1.0f;
        bool hit = false;
        const auto* strip = reinterpret_cast<const ZRawStrip*>(m_pMemBuffer);
        for (uint32_t i = 0; i < m_lNrStrips; ++i)
        {
            uint32_t length = strip->m_lLength;
            const float* vertices = reinterpret_cast<const float*>(strip + 1);
            const uint32_t triangleCount = (length & 0x80000000u) ? (length & 0x7FFFFFFFu) : (length > 2 ? length - 2 : 0);
            for (uint32_t triangle = 0; triangle < triangleCount; ++triangle)
            {
                const bool oddStripTriangle = (length & 0x80000000u) == 0 && (triangle & 1u) != 0;
                const float* a = vertices + (oddStripTriangle ? 6 : 0);
                const float* b = vertices + 3;
                const float* c = vertices + (oddStripTriangle ? 0 : 6);
                const ZVector3 edge1 = ZVector3(b) - ZVector3(a);
                const ZVector3 edge2 = ZVector3(c) - ZVector3(a);
                ZVector3 p;
                vcross(p, pfDir, edge2);
                const float determinant = vdot(edge1, p);
                // PC 0x4287B0 accepts negative determinants (Glacier's face winding).
                if ((bBothSides || determinant <= 0.0f) && std::fabs(determinant) >= 0.000001f)
                {
                    const ZVector3 offset = ZVector3(pfFrom) - ZVector3(a);
                    const float u = vdot(offset, p) / determinant;
                    ZVector3 q;
                    vcross(q, offset, edge1);
                    const float v = vdot(pfDir, q) / determinant;
                    const float t = vdot(edge2, q) / determinant;
                    if (u >= -0.0001f && u <= 1.0001f && v >= -0.0001f && u + v <= 1.0001f
                        && t >= 0.0f && t < pImpactInfo->fPercent)
                    {
                        pImpactInfo->fPercent = t;
                        pImpactInfo->vPosition = ZVector3(pfFrom) + ZVector3(pfDir) * t;
                        // Native output applies parity even for independent triangle lists.
                        pImpactInfo->vP1 = vertices + ((triangle & 1u) ? 6 : 0);
                        pImpactInfo->vP2 = vertices + 3;
                        pImpactInfo->vP3 = vertices + ((triangle & 1u) ? 0 : 6);
                        pImpactInfo->lTriangleNr = -1;
                        pImpactInfo->m_HitCache = strip->m_HitCache;
                        pImpactInfo->pBaseGeom = strip->m_pBaseGeom;
                        hit = true;
                    }
                }
                vertices += (length & 0x80000000u) ? 9 : 3;
            }
            if ((length & 0x80000000u) == 0)
                vertices += 6;
            strip = reinterpret_cast<const ZRawStrip*>(vertices);
        }
        if (hit)
        {
            pImpactInfo->m_iColiMaterialDescId = ZCollisionBase::GetCollisionInterface()->FindMaterialDescriptor(
                pImpactInfo->m_HitCache.___u0.__s0.lIdHi);
        }
        return hit;
    }

    void ZCollisionBox::AddActiveImpact(ZSphereImpact* pSphereImpact, ZRawStrip* pStrip, uint32_t uiImpactType, uint32_t uiTriangleNr) const
    {
        ZActiveImpactPrim* pImpact = &pSphereImpact->m_ActiveImpacts[0];
        if (pSphereImpact->m_lNrActiveImpacts != 3)
        {
            pImpact = &pSphereImpact->m_ActiveImpacts[pSphereImpact->m_lNrActiveImpacts++];
        }

        std::memset(pImpact, 0, sizeof(ZActiveImpactPrim));
        pImpact->m_pBaseGeom = pStrip->m_pBaseGeom;
        pImpact->m_lType = uiImpactType;
        pImpact->m_StripId = pStrip->m_HitCache;
        pImpact->m_lImpactTriangleNr = pStrip->m_lTriangleStartNr + uiTriangleNr;
        pImpact->m_bInvalid = false;

        const float* pfVerts = reinterpret_cast<const float*>(pStrip + 1);
        if (pStrip->m_lLength & 0x80000000)
            pfVerts += uiTriangleNr * 9; // independent triangle list
        else
            pfVerts += uiTriangleNr * 3; // triangle strip

        vcpy(pImpact->m_vCorner1.Get(), pfVerts + 0);
        vcpy(pImpact->m_vCorner2.Get(), pfVerts + 3);
        vcpy(pImpact->m_vCorner3.Get(), pfVerts + 6);

        switch (uiImpactType)
        {
        case 0x01:
            ZASSERT(!vcmp(pImpact->m_vCorner1.Get(), pImpact->m_vCorner2.Get()));
            break;
        case 0x02:
            vcpy(pImpact->m_vCorner1.Get(), pImpact->m_vCorner2.Get());
            vcpy(pImpact->m_vCorner2.Get(), pImpact->m_vCorner3.Get());
            ZASSERT(!vcmp(pImpact->m_vCorner1.Get(), pImpact->m_vCorner2.Get()));
            break;
        case 0x04:
            vcpy(pImpact->m_vCorner2.Get(), pImpact->m_vCorner1.Get());
            vcpy(pImpact->m_vCorner1.Get(), pImpact->m_vCorner3.Get());
            ZASSERT(!vcmp(pImpact->m_vCorner1.Get(), pImpact->m_vCorner2.Get()));
            break;
        case 0x10:
            vcpy(pImpact->m_vCorner1.Get(), pImpact->m_vCorner2.Get());
            break;
        case 0x20:
            vcpy(pImpact->m_vCorner1.Get(), pImpact->m_vCorner3.Get());
            break;
        case 0x40:
            ZASSERT(!vcmp(pImpact->m_vCorner1.Get(), pImpact->m_vCorner2.Get()));
            ZASSERT(!vcmp(pImpact->m_vCorner1.Get(), pImpact->m_vCorner3.Get()));
            ZASSERT(!vcmp(pImpact->m_vCorner2.Get(), pImpact->m_vCorner3.Get()));
            break;
        default:
            break;
        }
    }

    void ZCollisionBox::CalcImpactNormal(ZActiveImpactPrim* pActiveImpact, const float* pfSpherePos, const float* pfSphereRadius) const
    {
        // TODO: Finish me
    }

    void ZCollisionBox::CalcOutFromImpact(float* pfSpeed, const ZSphereImpact* pSphereImpact, uint32_t uiImpactNr) const
    {
        const ZActiveImpactPrim* pImpact = &pSphereImpact->m_ActiveImpacts[uiImpactNr];
        const float fDot = vdot(pfSpeed, pImpact->m_vNormal.Get());
        if (fDot < 0.00012207031f)
        {
            vaddscalar(pfSpeed, pfSpeed, pImpact->m_vNormal.Get(), 0.00012207031f - fDot);
            ZASSERT(vdot(pfSpeed, pImpact->m_vNormal.Get()) > 0.0f);
        }
    }

    void ZCollisionBox::CalcOutFromImpact(float* pfSpeed, const ZSphereImpact* pSphereImpact, uint32_t uiImpactNr1, uint32_t uiImpactNr2) const
    {
        const ZActiveImpactPrim* pImpact1 = &pSphereImpact->m_ActiveImpacts[uiImpactNr1];
        const ZActiveImpactPrim* pImpact2 = &pSphereImpact->m_ActiveImpacts[uiImpactNr2];

        float vCross[3];
        vcross(vCross, pImpact1->m_vNormal.Get(), pImpact2->m_vNormal.Get());
        vnorm(vCross);

        const float fDot = vdot(pfSpeed, vCross);
        vscalar(pfSpeed, vCross, fDot);

        float vSum[3];
        vadd(vSum, pImpact1->m_vNormal.Get(), pImpact2->m_vNormal.Get());
        vnorm(vSum);
        vaddscalar(pfSpeed, pfSpeed, vSum, 0.00012207031f);
    }

    bool ZCollisionBox::CheckSpeedAllowed(const float* pfSpeed, const ZSphereImpact* pSphereImpact, uint32_t uiImpactNr) const
    {
        return vdot(pfSpeed, pSphereImpact->m_ActiveImpacts[uiImpactNr].m_vNormal.Get()) >= 0.00012207031f;
    }

    void ZCollisionBox::CalcAllowedOutSpeed(float* pfSpeed, ZSphereImpact* pSphereImpact, uint32_t uiImpactNr1, uint32_t uiImpactNr2) const
    {
        float vSpeed[3];

        vcpy(vSpeed, pfSpeed);
        CalcOutFromImpact(vSpeed, pSphereImpact, uiImpactNr1);
        if (CheckSpeedAllowed(vSpeed, pSphereImpact, uiImpactNr2))
        {
            pSphereImpact->m_ActiveImpacts[uiImpactNr2].m_bNoEnter = true;
            vcpy(pfSpeed, vSpeed);
            return;
        }

        vcpy(vSpeed, pfSpeed);
        CalcOutFromImpact(vSpeed, pSphereImpact, uiImpactNr2);
        if (CheckSpeedAllowed(vSpeed, pSphereImpact, uiImpactNr1))
        {
            pSphereImpact->m_ActiveImpacts[uiImpactNr1].m_bNoEnter = true;
            vcpy(pfSpeed, vSpeed);
            return;
        }

        CalcOutFromImpact(pfSpeed, pSphereImpact, uiImpactNr1, uiImpactNr2);
    }

    void ZCollisionBox::CalcSpeedAndActiveImpacts(float* pfSpeed, const float* pfSpherePos, const float* pfSphereRadius, ZSphereImpact* pSphereImpact) const
    {
        for (uint32_t i = 0; i < pSphereImpact->m_lNrActiveImpacts; ++i)
        {
            CalcImpactNormal(&pSphereImpact->m_ActiveImpacts[i], pfSpherePos, pfSphereRadius);
        }

        uint32_t uiWriteIdx = 0;
        for (uint32_t i = 0; i < pSphereImpact->m_lNrActiveImpacts; ++i)
        {
            if (pSphereImpact->m_ActiveImpacts[i].m_bInvalid)
            {
                --pSphereImpact->m_lNrActiveImpacts;
            }
            else
            {
                if (uiWriteIdx != i)
                {
                    std::memcpy(&pSphereImpact->m_ActiveImpacts[uiWriteIdx], &pSphereImpact->m_ActiveImpacts[i], sizeof(ZActiveImpactPrim));
                }
                ++uiWriteIdx;
            }
        }
    }

    void ZCollisionBox::CleanupActiveImpacts(const float* pfSpherePos, const float* pfSphereRadius, ZSphereImpact* pSphereImpact) const
    {
        const float inverseRadius[3] = { 1.0f / pfSphereRadius[0], 1.0f / pfSphereRadius[1], 1.0f / pfSphereRadius[2] };
        const float maxDistance = vlen(inverseRadius) + 1.0f;
        float center[3];
        ScaleComponents(center, pfSpherePos, inverseRadius);
        const uint32_t count = pSphereImpact->m_lNrActiveImpacts;
        uint32_t kept = 0;
        for (uint32_t i = 0; i < count; ++i)
        {
            const auto& impact = pSphereImpact->m_ActiveImpacts[i];
            float triangle[3][3];
            ScaleComponents(triangle[0], impact.m_vCorner1, inverseRadius);
            bool keep = true;
            switch (impact.m_lType)
            {
            case 1:
            case 2:
            case 4:
            {
                ScaleComponents(triangle[1], impact.m_vCorner2, inverseRadius);
                float edge[3];
                float offset[3];
                vsub(edge, triangle[1], triangle[0]);
                vsub(offset, center, triangle[0]);
                const float length = vnorm(edge);
                const float along = vdot(offset, edge);
                keep = along > 0.0f && along < length;
                if (keep)
                {
                    vaddscalar(offset, offset, edge, -along);
                    keep = vlen(offset) <= maxDistance;
                }
                break;
            }
            case 8:
            case 16:
            case 32:
                // This mixed-space comparison is also present in PC 0x4BE533.
                keep = vdist(triangle[0], pfSpherePos) <= maxDistance;
                break;
            case 64:
            {
                ScaleComponents(triangle[1], impact.m_vCorner2, inverseRadius);
                ScaleComponents(triangle[2], impact.m_vCorner3, inverseRadius);
                float edge1[3];
                float edge2[3];
                float normal[3];
                float offset[3];
                float projected[3];
                vsub(edge1, triangle[1], triangle[0]);
                vsub(edge2, triangle[2], triangle[0]);
                vcross(normal, edge1, edge2);
                vnorm(normal);
                vsub(offset, center, triangle[0]);
                const float distance = vdot(offset, normal);
                vaddscalar(projected, center, normal, -distance);
                keep = std::fabs(distance) <= maxDistance && CheckCutInside(triangle, normal, projected);
                break;
            }
            default:
                break;
            }
            if (keep)
            {
                if (kept != i)
                    pSphereImpact->m_ActiveImpacts[kept] = impact;
                ++kept;
            }
        }
        pSphereImpact->m_lNrActiveImpacts = kept;
    }

    bool ZCollisionBox::PushSphereOutOfMesh(ZSphereImpact* pSphereImpact, float* pfSpherePos, const float* pfSphereRadius, SPushWork* pPushWork) const
    {
        // The first record selects the native buffer encoding for the entire query.
        if ((reinterpret_cast<const ZRawStrip*>(m_pMemBuffer)->m_lLength & 0x80000000u) != 0)
            return PushSphereOutOfStrips(pSphereImpact, pfSpherePos, pfSphereRadius, pPushWork);

        const float inverseRadius[3] = { 1.0f / pfSphereRadius[0], 1.0f / pfSphereRadius[1], 1.0f / pfSphereRadius[2] };
        float stairAngle = inverseRadius[1] * (pfSphereRadius[1] - 30.0f);
        if (stairAngle < 0.0f)
            stairAngle = 0.00012207031f;
        float center[3];
        ScaleComponents(center, pfSpherePos, inverseRadius);
        auto* strip = reinterpret_cast<ZRawStrip*>(m_pMemBuffer);
        ZRawStrip* lastStrip = nullptr;
        uint32_t lastType = 0;
        uint32_t lastTriangle = 0;
        for (uint32_t i = 0; i < m_lNrStrips; ++i)
        {
            const float* vertices = reinterpret_cast<const float*>(strip + 1);
            const uint32_t triangleCount = strip->m_lLength - 2;
            for (uint32_t triangle = 0; triangle < triangleCount; ++triangle, vertices += 3)
            {
                if (vcmp(vertices, vertices + 3) || vcmp(vertices, vertices + 6) || vcmp(vertices + 3, vertices + 6))
                    continue;
                float scaledTriangle[3][3];
                for (uint32_t corner = 0; corner < 3; ++corner)
                    ScaleComponents(scaledTriangle[corner], vertices + corner * 3, inverseRadius);
                const uint32_t type = PushSphereOutOfTriangle(pSphereImpact, scaledTriangle, center, 1.0f,
                    pPushWork, strip->m_HitCache.___u0.__s0.lIdHi, stairAngle);
                if (type)
                {
                    lastStrip = strip;
                    lastType = type;
                    lastTriangle = triangle;
                }
            }
            strip = reinterpret_cast<ZRawStrip*>(const_cast<float*>(vertices + 6));
        }
        if (!lastStrip)
            return false;
        ScaleComponents(pfSpherePos, center, pfSphereRadius);
        if (pSphereImpact)
            AddActiveImpact(pSphereImpact, lastStrip, lastType, lastTriangle);
        return true;
    }

    bool ZCollisionBox::PushSphereOutOfStrips(ZSphereImpact* pSphereImpact, float* pfSpherePos, const float* pfSphereRadius, SPushWork* pPushWork) const
    {
        const float inverseRadius[3] = { 1.0f / pfSphereRadius[0], 1.0f / pfSphereRadius[1], 1.0f / pfSphereRadius[2] };
        float stairAngle = (pfSphereRadius[1] - 30.0f) / pfSphereRadius[1];
        if (stairAngle < 0.0f)
            stairAngle = 0.00012207031f;
        float center[3];
        ScaleComponents(center, pfSpherePos, inverseRadius);
        auto* strip = reinterpret_cast<ZRawStrip*>(m_pMemBuffer);
        ZRawStrip* lastStrip = nullptr;
        for (uint32_t i = 0; i < m_lNrStrips; ++i)
        {
            const uint32_t triangleCount = strip->m_lLength & 0x7FFFFFFFu;
            const float* vertices = reinterpret_cast<const float*>(strip + 1);
            for (uint32_t triangle = 0; triangle < triangleCount; ++triangle, vertices += 9)
            {
                if (vcmp(vertices, vertices + 3) || vcmp(vertices, vertices + 6) || vcmp(vertices + 3, vertices + 6))
                    continue;
                float scaledTriangle[3][3];
                for (uint32_t corner = 0; corner < 3; ++corner)
                    ScaleComponents(scaledTriangle[corner], vertices + corner * 3, inverseRadius);
                const uint32_t type = PushSphereOutOfTriangle(pSphereImpact, scaledTriangle, center, 1.0f,
                    pPushWork, strip->m_HitCache.___u0.__s0.lIdHi, stairAngle);
                if (type)
                {
                    lastStrip = strip;
                    AddActiveImpact(pSphereImpact, strip, type, triangle);
                }
            }
            strip = reinterpret_cast<ZRawStrip*>(const_cast<float*>(vertices));
        }
        if (!lastStrip)
            return false;
        ScaleComponents(pfSpherePos, center, pfSphereRadius);
        pSphereImpact->m_iGroundMaterial = ZCollisionBase::GetCollisionInterface()->FindMaterialDescriptor(
            lastStrip->m_HitCache.___u0.__s0.lIdHi);
        return true;
    }

    uint32_t ZCollisionBox::PushSphereOutOfTriangle(ZSphereImpact* pSphereImpact, float (*pfTriangle)[3], float* pfSpherePos, float fSphereRadius, SPushWork* pPushWork, uint32_t uiMaterialId, float fStairAngle) const
    {
        float direction[3];
        float distance;
        const uint32_t type = CollideSphereAndTriangle(pfTriangle, pfSpherePos, fSphereRadius, direction, distance);
        if (!type)
            return 0;
        if (direction[1] < -fStairAngle)
        {
            pSphereImpact->m_bGroundContact = true;
            pSphereImpact->m_iGroundMaterial = ZCollisionBase::GetCollisionInterface()->FindMaterialDescriptor(uiMaterialId);
        }
        if (direction[1] < -fStairAngle)
        {
            distance /= -direction[1];
            vset(direction, 0.0f, -1.0f, 0.0f);
        }
        else if (direction[1] < fStairAngle)
        {
            float horizontal[3] = { direction[0], 0.0f, direction[2] };
            vnorm(horizontal);
            distance /= vdot(horizontal, direction);
            vcpy(direction, horizontal);
        }
        if (std::fabs(distance) > std::fabs(pPushWork->fScaledDist))
        {
            pPushWork->fScaledDist = distance;
            vcpy(pPushWork->vDir, direction);
        }
        return type;
    }

    bool ZCollisionBox::MovingSphereCollision(ZSphereImpact* pSphereImpact, const float* pfOldPos, float* pfNewPos, const float* pfSphereRadius, float* pfSpeed) const
    {
        vsub(pfNewPos, m_vBoxPosition);
        for (uint32_t axis = 0; axis < 3; ++axis)
        {
            if (pfNewPos[axis] + pfSphereRadius[axis] > m_vBoxDimensions.Get()[axis])
                pfNewPos[axis] = m_vBoxDimensions.Get()[axis] - pfSphereRadius[axis];
            if (pfNewPos[axis] - pfSphereRadius[axis] < -m_vBoxDimensions.Get()[axis])
                pfNewPos[axis] = pfSphereRadius[axis] - m_vBoxDimensions.Get()[axis];
        }
        vadd(pfNewPos, m_vBoxPosition);
        float requestedMove[3];
        float desiredPosition[3];
        float oldPosition[3];
        float position[3];
        float speed[3];
        float radius[3];
        vsub(requestedMove, pfNewPos, pfOldPos);
        GetLocalPoint(desiredPosition, pfNewPos);
        const bool wasGrounded = pSphereImpact->m_bGroundContact;
        GetLocalPoint(oldPosition, pfOldPos);
        GetLocalPoint(position, pfNewPos);
        GetLocalVect(speed, pfSpeed);
        GetLocalVect(radius, pfSphereRadius);
        if (!pSphereImpact->m_bLocal)
            pSphereImpact->m_lNrActiveImpacts = 0;
        if (pfSpeed[1] != 0.0f)
            pSphereImpact->m_bGroundContact = false;

        uint32_t iteration = 0;
        for (; iteration < 10; ++iteration)
        {
            const bool boxHit = PushLocalSphereOut(position, radius);
            SPushWork work;
            work.fScaledDist = 0.0f;
            const bool meshHit = PushSphereOutOfMesh(pSphereImpact, position, radius, &work);
            if (!(boxHit | meshHit))
                break;
            if (work.fScaledDist != 0.0f)
            {
                float distance = work.fScaledDist;
                if (work.vDir.y < -0.7f)
                {
                    distance /= -work.vDir.y;
                    vset(work.vDir, 0.0f, -1.0f, 0.0f);
                }
                else if (work.vDir.y < 0.7f)
                {
                    float horizontal[3] = { work.vDir.x, 0.0f, work.vDir.z };
                    vnorm(horizontal);
                    distance /= vdot(horizontal, work.vDir);
                    vcpy(work.vDir, horizontal);
                }
                distance += distance > 0.0f ? 0.00012207031f : -0.00012207031f;
                // PC scales by the caller's radii here, not the transformed local radii.
                ScaleComponents(work.vDir, work.vDir, pfSphereRadius);
                vaddscalar(position, position, work.vDir, -distance);
            }
            if (!wasGrounded)
            {
                if (position[1] - oldPosition[1] < 0.0f)
                {
                    if (position[1] < desiredPosition[1])
                        position[1] = desiredPosition[1];
                }
                else if (desiredPosition[1] < position[1])
                {
                    position[1] = desiredPosition[1];
                }
            }
        }
        // Native 0x4C0186 passes the old local position, not the resolved one.
        CleanupActiveImpacts(oldPosition, radius, pSphereImpact);
        if (iteration)
        {
            vsub(speed, position, oldPosition);
            const float frameScale = DeltaTime() * g_pSysInterface->m_fFramesPerSecond;
            vscalar(speed, frameScale != 0.0f ? 1.0f / frameScale : 0.0f);
        }
        GetRootPoint(pfNewPos, position);
        GetRootVect(pfSpeed, speed);
        if (iteration)
        {
            const float frameScale = DeltaTime() * g_pSysInterface->m_fFramesPerSecond;
            vscalar(requestedMove, frameScale != 0.0f ? 1.0f / frameScale : 0.0f);
            if (requestedMove[1] < 0.0f)
            {
                if (pfSpeed[1] < requestedMove[1])
                    pfSpeed[1] = requestedMove[1];
                else if (pfSpeed[1] > 0.0f)
                    pfSpeed[1] = 0.0f;
            }
            else
            {
                if (pfSpeed[1] > requestedMove[1])
                    pfSpeed[1] = requestedMove[1];
                else if (pfSpeed[1] < 0.0f)
                    pfSpeed[1] = 0.0f;
            }
            const float requestedLength = std::sqrt(requestedMove[0] * requestedMove[0] + requestedMove[2] * requestedMove[2]);
            const float resolvedLength = std::sqrt(pfSpeed[0] * pfSpeed[0] + pfSpeed[2] * pfSpeed[2]);
            if (requestedLength < resolvedLength)
            {
                const float scale = requestedLength / resolvedLength;
                pfSpeed[0] *= scale;
                pfSpeed[2] *= scale;
            }
        }
        return pSphereImpact->m_bGroundContact;
    }

    ZBaseGeom* ZCollisionBox::GetDynamicContactGeom(ZSphereImpact* pSphereImpact, const ZBaseGeom* pLastGeom) const
    {
        ZBaseGeom* pResult = const_cast<ZBaseGeom*>(pLastGeom);
        for (uint32_t i = 0; i < pSphereImpact->m_lNrActiveImpacts; ++i)
        {
            pResult = pSphereImpact->m_ActiveImpacts[i].m_pBaseGeom;
            if (pResult == pLastGeom)
                return pResult;
        }
        return pResult;
    }

    bool ZCollisionBox::Solve3x3System(float* pfMat, float* pfVec, float* pfOut) const
    {
        const float fDet = pfMat[0] * pfMat[4] * pfMat[8]
                         + pfMat[1] * pfMat[5] * pfMat[6]
                         + pfMat[2] * pfMat[3] * pfMat[7]
                         - pfMat[2] * pfMat[4] * pfMat[6]
                         - pfMat[1] * pfMat[3] * pfMat[8]
                         - pfMat[0] * pfMat[5] * pfMat[7];

        if (std::fabs(fDet) < 0.000001f)
            return false;

        const float fInvDet = 1.0f / fDet;

        pfOut[0] = (pfVec[0] * pfMat[4] * pfMat[8]
                  + pfVec[1] * pfMat[5] * pfMat[6]
                  + pfVec[2] * pfMat[3] * pfMat[7]
                  - pfVec[2] * pfMat[4] * pfMat[6]
                  - pfVec[1] * pfMat[3] * pfMat[8]
                  - pfVec[0] * pfMat[5] * pfMat[7]) * fInvDet;

        pfOut[1] = (pfMat[0] * pfVec[1] * pfMat[8]
                  + pfMat[1] * pfVec[2] * pfMat[6]
                  + pfMat[2] * pfVec[0] * pfMat[7]
                  - pfMat[2] * pfVec[1] * pfMat[6]
                  - pfMat[1] * pfVec[0] * pfMat[8]
                  - pfMat[0] * pfVec[2] * pfMat[7]) * fInvDet;

        pfOut[2] = (pfMat[0] * pfMat[4] * pfVec[2]
                  + pfMat[1] * pfMat[5] * pfVec[0]
                  + pfMat[2] * pfMat[3] * pfVec[1]
                  - pfMat[2] * pfMat[4] * pfVec[0]
                  - pfMat[1] * pfMat[3] * pfVec[2]
                  - pfMat[0] * pfMat[5] * pfVec[1]) * fInvDet;

        return true;
    }

    void ZCollisionBox::RandomUnitVector(float* pfOut) const
    {
        float fLength;
        do
        {
            vset(pfOut,
                 g_pSysInterface->FRand(nullptr, 0) - 0.5f,
                 g_pSysInterface->FRand(nullptr, 0) - 0.5f,
                 g_pSysInterface->FRand(nullptr, 0) - 0.5f);
            fLength = vlen(pfOut);
        } while (fLength < 0.000001f);

        vscalar(pfOut, 1.0f / fLength);
    }

    uint32_t ZCollisionBox::DistPointLineVar2(const float* pfPoint, const float* pfLineA, const float* pfLineB, float* pfT, float* pfMinDist, float* pfDist, float* pfDir, uint32_t uiEdgeFlagA, uint32_t uiEdgeFlagB, uint32_t uiLineFlag) const
    {
        float vToPoint[3];
        float vLineDir[3];

        vsub(vToPoint, pfPoint, pfLineA);
        vsub(vLineDir, pfLineB, pfLineA);

        const float fLineLen2 = vdot(vLineDir, vLineDir);
        *pfT = vdot(vToPoint, vLineDir);

        uint32_t uiResult;
        if (*pfT < 0.0f)
        {
            *pfT = 0.0f;
            vsub(pfDir, pfPoint, pfLineA);
            uiResult = uiEdgeFlagA;
        }
        else if (*pfT <= fLineLen2)
        {
            *pfT = *pfT / fLineLen2;
            float vClosest[3];
            vaddscalar(vClosest, pfLineA, vLineDir, *pfT);
            vsub(pfDir, pfPoint, vClosest);
            uiResult = uiLineFlag;
        }
        else
        {
            *pfT = 1.0f;
            vsub(pfDir, pfPoint, pfLineB);
            uiResult = uiEdgeFlagB;
        }

        const float fDist2 = vlen2(pfDir);
        if (fDist2 > *pfMinDist * *pfMinDist)
            return 0;

        *pfDist = std::sqrt(fDist2);
        if (*pfDist <= 0.000001f)
        {
            RandomUnitVector(pfDir);
        }
        else
        {
            vscalar(pfDir, 1.0f / *pfDist);
        }

        return uiResult;
    }

    uint32_t ZCollisionBox::CollideSphereAndTriangle(float (*pfTriangle)[3], float* pfSpherePos, float fSphereRadius, float* pfPushDir, float& fPushDist) const
    {
        float edge1[3];
        float edge2[3];
        float normal[3];
        vsub(edge1, pfTriangle[1], pfTriangle[0]);
        vsub(edge2, pfTriangle[2], pfTriangle[0]);
        vcross(normal, edge2, edge1);
        if (vnorm(normal) < 0.00012207031f)
            return 0;
        float offset[3];
        vsub(offset, pfSpherePos, pfTriangle[0]);
        // PC 0x4BEC60 and Solve3x3System both take three contiguous columns.
        float matrix[9] = {
            normal[0], normal[1], normal[2],
            edge1[0], edge1[1], edge1[2],
            edge2[0], edge2[1], edge2[2]
        };
        float coordinates[3];
        if (Solve3x3System(matrix, offset, coordinates)
            && coordinates[1] >= 0.0f && coordinates[1] < 1.0f
            && coordinates[2] >= 0.0f
            && coordinates[1] + coordinates[2] >= 0.0f
            && coordinates[1] + coordinates[2] < 1.0f)
        {
            if (coordinates[0] >= 0.0f && coordinates[0] <= fSphereRadius)
            {
                vscalar(pfPushDir, normal, -1.0f);
                fPushDist = fSphereRadius - coordinates[0];
                return 64;
            }
            if (coordinates[0] < 0.0f && coordinates[0] >= -fSphereRadius)
            {
                vcpy(pfPushDir, normal);
                fPushDist = fSphereRadius + coordinates[0];
                return 64;
            }
        }
        float closestDistance = fSphereRadius;
        uint32_t result = 0;
        const uint32_t starts[3] = { 1, 0, 2 };
        const uint32_t ends[3] = { 2, 1, 0 };
        const uint32_t startFlags[3] = { 16, 8, 32 };
        const uint32_t endFlags[3] = { 32, 16, 8 };
        const uint32_t edgeFlags[3] = { 2, 1, 4 };
        for (uint32_t i = 0; i < 3; ++i)
        {
            float t;
            float distance;
            float direction[3];
            const uint32_t type = DistPointLineVar2(pfSpherePos, pfTriangle[starts[i]], pfTriangle[ends[i]],
                &t, &closestDistance, &distance, direction, startFlags[i], endFlags[i], edgeFlags[i]);
            if (type)
            {
                closestDistance = distance;
                fPushDist = fSphereRadius - distance;
                vscalar(pfPushDir, direction, -1.0f);
                result = type;
            }
        }
        return result;
    }

    void ZCollisionBox::GetRootPoint(float* pfPoint) const
    {
        vmmul(pfPoint, m_mBoxMatrix.data);
        vadd(pfPoint, m_vBoxPosition.Get());
    }

    void ZCollisionBox::GetLocalPoint(float* pfPoint) const
    {
        vsub(pfPoint, m_vBoxPosition.Get());
        vmtmul(pfPoint, m_mBoxMatrix.data);
    }

    void ZCollisionBox::GetRootPoint(float* pfOut, const float* pfPoint) const
    {
        vmmul(pfOut, pfPoint, m_mBoxMatrix.data);
        vadd(pfOut, m_vBoxPosition.Get());
    }

    void ZCollisionBox::GetLocalPoint(float* pfOut, const float* pfPoint) const
    {
        vsub(pfOut, pfPoint, m_vBoxPosition.Get());
        vmtmul(pfOut, m_mBoxMatrix.data);
    }

    void ZCollisionBox::GetRootVect(float* pfVect) const
    {
        vmmul(pfVect, m_mBoxMatrix.data);
    }

    void ZCollisionBox::GetRootVect(float* pfOut, const float* pfVect) const
    {
        vmmul(pfOut, pfVect, m_mBoxMatrix.data);
    }

    void ZCollisionBox::GetLocalVect(float* pfOut, const float* pfVect) const
    {
        vmtmul(pfOut, pfVect, m_mBoxMatrix.data);
    }
}
