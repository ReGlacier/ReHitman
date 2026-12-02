#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Physics/ZCommonAlgorithms.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Prim/SPrimHeader.h>
#include <Glacier/Render/Prim/SPrimStrips.h>
#include <Glacier/Render/Prim/SPrimMesh.h>
#include <Glacier/Render/Prim/EPrimType.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/ZUniMemory.h>
#include <cmath>
#include <cstring>

namespace Glacier
{
    namespace
    {
        bool IntersectTriangle(const float* start, const float* direction, const float* a,
            const float* b, const float* c, bool twoSided, float& result)
        {
            const float e1[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
            const float e2[3] = { c[0] - a[0], c[1] - a[1], c[2] - a[2] };
            const float p[3] = { direction[1] * e2[2] - direction[2] * e2[1], direction[2] * e2[0] - direction[0] * e2[2], direction[0] * e2[1] - direction[1] * e2[0] };
            const float det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
            if (std::fabs(det) < 0.000001f || (!twoSided && det > 0.0f)) return false;
            const float invDet = 1.0f / det;
            const float tvec[3] = { start[0] - a[0], start[1] - a[1], start[2] - a[2] };
            const float u = (tvec[0] * p[0] + tvec[1] * p[1] + tvec[2] * p[2]) * invDet;
            // PC 0x4287B0 allows a small barycentric margin at triangle edges.
            if (u < -0.0001f || u > 1.0001f) return false;
            const float q[3] = { tvec[1] * e1[2] - tvec[2] * e1[1], tvec[2] * e1[0] - tvec[0] * e1[2], tvec[0] * e1[1] - tvec[1] * e1[0] };
            const float v = (direction[0] * q[0] + direction[1] * q[1] + direction[2] * q[2]) * invDet;
            if (v < -0.0001f || u + v > 1.0001f) return false;
            result = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) * invDet;
            return true;
        }

        bool CollideTriangle(SExtendedImpactInfo* impact, const float* start, const float* direction,
            const float* a, const float* b, const float* c, bool twoSided, uint32_t triangle)
        {
            float percent;
            if (!IntersectTriangle(start, direction, a, b, c, twoSided, percent) ||
                percent < 0.0f || percent > 1.0f || percent >= impact->fPercent)
                return false;
            impact->fPercent = percent;
            vaddscalar(impact->vPosition, start, direction, percent);
            impact->vP1 = a;
            impact->vP2 = b;
            impact->vP3 = c;
            impact->lTriangleNr = triangle;
            return true;
        }

        bool CollideStrip(SExtendedImpactInfo* impact, const float* vertices, const uint16_t* indices,
            uint32_t first, uint32_t length, bool reverse, const float* start, const float* direction, bool twoSided)
        {
            bool hit = false;
            for (uint32_t i = 0; i + 2 < length; ++i)
            {
                const float* a = vertices + 9 * indices[i];
                const float* b = vertices + 9 * indices[i + (reverse ? 2 : 1)];
                const float* c = vertices + 9 * indices[i + (reverse ? 1 : 2)];
                if (CollideTriangle(impact, start, direction, a, b, c, twoSided, first + i))
                    hit = true;
                reverse = !reverse;
            }
            return hit;
        }

        const SPrimHeader* Prim(uint32_t id)
        {
            return ZPrimControlBase::GetPrimitive<const SPrimHeader>(id);
        }
    }

    ZCollisionWintel::~ZCollisionWintel() = default;

    bool ZCollisionWintel::CalcLineCollision(SExtendedImpactInfo* impact, uint32_t prim, const float* start, const float* direction, bool twoSided, uint32_t mask)
    {
        bool hit = false;
        while (prim)
        {
            const auto* header = Prim(prim);
            if (!header) break;
            const uint32_t next = *reinterpret_cast<const uint32_t*>(reinterpret_cast<const char*>(header) + 8);
            if (header->lType == EPrimType::PTSTRIP || header->lType == EPrimType::PTDOT3STRIP)
            {
                const auto* strips = reinterpret_cast<const SPrimStripsWintel*>(header);
                if ((strips->lColiBits & mask) != 0)
                {
                    const auto* vertices = reinterpret_cast<const float*>(g_pRenderDll->m_pPrimBuffer + strips->lVertices);
                    const auto* indices = reinterpret_cast<const uint16_t*>(g_pRenderDll->m_pPrimBuffer + strips->lIndices);
                    const uint16_t stripCount = *indices++;
                    for (uint16_t strip = 0; strip < stripCount; ++strip)
                    {
                        const uint16_t length = *indices++;
                        if (CollideStrip(impact, vertices, indices, 0, length, false, start, direction, twoSided))
                        {
                            impact->m_HitCache.___u0.lId = 0;
                            hit = true;
                        }
                        indices += length;
                    }
                }
            }
            else if (header->lType == EPrimType::PTOBJECTHEADER)
            {
                const auto* object = reinterpret_cast<const uint32_t*>(header);
                const uint32_t count = object[5];
                const auto* meshes = reinterpret_cast<const uint32_t*>(g_apPrimHandleToPointerTable[object[6]]);
                for (uint32_t i = 0; i < count; ++i)
                {
                    const auto* mesh = Prim(meshes[i]);
                    if (!mesh || mesh->lType != EPrimType::PTMESH ||
                        (*reinterpret_cast<const uint32_t*>(reinterpret_cast<const char*>(mesh) + 20) & mask) == 0)
                        continue;

                    ZPrimHandle handle { meshes[i] };
                    auto* access = reinterpret_cast<ZPrimAccessMesh*>(ZPrimAccess::Create(handle));
                    if (!access) continue;
                    access->Lock(ZPrimAccess::LF_READONLY);
                    const uint32_t countTriangles = access->GetNumTriangles();
                    for (uint32_t first = 0; first < countTriangles; first += 32)
                    {
                        const uint32_t batch = (countTriangles - first > 32) ? 32 : countTriangles - first;
                        float triangles[288] {};
                        access->GetTriangles(first, batch, triangles);
                        for (uint32_t triangle = 0; triangle < batch; ++triangle)
                        {
                            float t;
                            if (IntersectTriangle(start, direction, triangles + triangle * 9,
                                triangles + triangle * 9 + 3, triangles + triangle * 9 + 6, twoSided, t) &&
                                t >= 0.0f && t <= 1.0f && t < impact->fPercent)
                            {
                                impact->fPercent = t;
                                impact->vP1 = triangles + triangle * 9;
                                impact->vP2 = triangles + triangle * 9 + 3;
                                impact->vP3 = triangles + triangle * 9 + 6;
                                impact->lTriangleNr = first + triangle;
                                hit = true;
                            }
                        }
                    }
                    access->Unlock();
                    access->Destroy();
                }
            }
            prim = next;
        }
        if (hit)
        {
            vaddscalar(impact->vPosition, start, direction, impact->fPercent);
            impact->m_HitCache.___u0.__s0.lIdLo = 0;
        }
        return hit;
    }

    bool ZCollisionWintel::CalcLineCollision(SExtendedImpactInfo* impact, const STempStripsUniqueId* id, const float* start, const float* direction, bool twoSided, uint32_t mask)
    {
        // PC 0x4C1400 computes the closest impact, not just the infinite-line boolean query.
        const auto* header = Prim(id->___u0.__s0.lIdHi);
        if (!header) return false;
        bool hit = false;
        if (header->lType == EPrimType::PTSTRIP)
        {
            const auto* strips = static_cast<const SPrimStripsWintel*>(header);
            if ((strips->lColiBits & mask) == 0) return false;
            const uint32_t first = (id->___u0.__s0.lIdLo >> 16) & 0x7FFFu;
            const uint32_t length = id->___u0.__s0.lIdLo & 0xFFFFu;
            const auto* vertices = reinterpret_cast<const float*>(g_pRenderDll->m_pPrimBuffer + strips->lVertices);
            const auto* indices = reinterpret_cast<const uint16_t*>(g_pRenderDll->m_pPrimBuffer + strips->lIndices) + first;
            hit = CollideStrip(impact, vertices, indices, first, length,
                (id->___u0.__s0.lIdLo & 0x80000000u) != 0, start, direction, twoSided);
        }
        else if (header->lType == EPrimType::PTMESH)
        {
            const auto* mesh = static_cast<const SPrimMesh*>(header);
            if ((mesh->lColiBits & mask) == 0) return false;
            const ZPrimHandle handle { id->___u0.__s0.lIdHi };
            auto* access = static_cast<ZPrimAccessMesh*>(ZPrimAccess::Create(handle));
            if (!access) return false;
            const uint32_t first = id->___u0.__s0.lIdLo;
            access->Lock(ZPrimAccess::LF_READONLY);
            const uint32_t count = access->GetNumTriangles();
            if (first < count)
            {
                const uint32_t batch = count - first > 32 ? 32 : count - first;
                float triangles[288];
                access->GetTriangles(first, batch, triangles);
                for (uint32_t i = 0; i < batch; ++i)
                    if (CollideTriangle(impact, start, direction, triangles + i * 9,
                        triangles + i * 9 + 3, triangles + i * 9 + 6, twoSided, i))
                        hit = true;
            }
            access->Unlock();
            access->Destroy();
        }
        if (hit)
        {
            impact->m_HitCache.___u0.__s0.lIdLo = (static_cast<uint32_t>(impact->lTriangleNr) << 16) | 3u;
            impact->m_HitCache.___u0.__s0.lIdHi = id->___u0.__s0.lIdHi;
        }
        return hit;
    }

    bool ZCollisionWintel::CheckSphereCollision(uint32_t prim, uint8_t mask, const float* position, const float* matrix, const float* dimensions)
    {
        float sphereMatrix[9] = { matrix[0] / dimensions[2], matrix[1] / dimensions[2], matrix[2] / dimensions[2], matrix[3] / dimensions[1], matrix[4] / dimensions[1], matrix[5] / dimensions[1], matrix[6] / dimensions[0], matrix[7] / dimensions[0], matrix[8] / dimensions[0] };
        while (prim)
        {
            const auto* strips = reinterpret_cast<const SPrimStripsWintel*>(Prim(prim));
            if (!strips) return false;
            const uint32_t next = strips->lNextPrim;
            if (strips->lType == EPrimType::PTSTRIP && (strips->lColiBits & mask) != 0)
            {
                const auto* vertices = reinterpret_cast<const float*>(g_pRenderDll->m_pPrimBuffer + strips->lVertices);
                const auto* indices = reinterpret_cast<const uint16_t*>(g_pRenderDll->m_pPrimBuffer + strips->lIndices);
                const uint16_t count = *indices++;
                for (uint16_t s = 0; s < count; ++s)
                {
                    const uint16_t length = *indices++;
                    for (uint16_t i = 0; i + 2 < length; ++i)
                    {
                        const float* a = vertices + 9 * indices[i];
                        const float* b = vertices + 9 * indices[i + ((i & 1) != 0 ? 2 : 1)];
                        const float* c = vertices + 9 * indices[i + ((i & 1) != 0 ? 1 : 2)];
                        if (ZCommonAlgorithms::PolySphColl(position, sphereMatrix, a, b, c)) return true;
                    }
                    indices += length;
                }
            }
            prim = next;
        }
        return false;
    }

    void ZCollisionWintel::CreateSubStripId(STempStripsUniqueId* dst, const STempStripsUniqueId* src, const uint32_t count)
    {
        dst->___u0.__s0.lIdLo = count | src->___u0.__s0.lIdLo;
        dst->___u0.__s0.lIdHi = src->___u0.__s0.lIdHi;
    }

    STempStrips* ZCollisionWintel::GetStripsFromPrim(const uint32_t primId)
    {
        const auto* header = Prim(primId);
        if (!header || header->lType != EPrimType::PTSTRIP) return nullptr;

        STempStrips* result = nullptr;
        uint32_t currentPrim = primId;
        while (currentPrim)
        {
            const auto* strips = reinterpret_cast<const SPrimStripsWintel*>(Prim(currentPrim));
            if (!strips) break;

            const auto* lengths = reinterpret_cast<const uint16_t*>(g_pRenderDll->m_pPrimBuffer + strips->lIndices);
            const uint16_t stripCount = lengths[0];
            uint32_t vertexCount = 0;
            const uint16_t* length = lengths + 1;
            for (uint16_t i = 0; i < stripCount; ++i)
            {
                vertexCount += length[0];
                length += length[0] + 1;
            }

            auto* data = ZUniMemory::New<STempStrips>();
            std::memset(data, 0, sizeof(STempStrips));
            data->pNext = result;
            data->lNrEntries = vertexCount;
            data->lNrStrips = stripCount;
            data->pVertices = static_cast<float*>(ZUniMemory::Allocate(vertexCount * sizeof(ZVector3)));
            data->pLengths = static_cast<uint32_t*>(ZUniMemory::Allocate(stripCount * sizeof(uint32_t)));
            data->pUniqueId = static_cast<STempStripsUniqueId*>(ZUniMemory::Allocate(vertexCount * sizeof(STempStripsUniqueId)));

            const auto* vertices = reinterpret_cast<const float*>(g_pRenderDll->m_pPrimBuffer + strips->lVertices);
            const uint16_t* indices = lengths + 1;
            uint32_t outputIndex = 0;
            for (uint16_t strip = 0; strip < stripCount; ++strip)
            {
                const uint16_t stripLength = indices[0];
                data->pLengths[strip] = stripLength;
                ++indices;
                for (uint16_t vertex = 0; vertex < stripLength; ++vertex, ++outputIndex)
                {
                    const float* source = vertices + 9 * indices[vertex];
                    std::memcpy(data->pVertices + outputIndex * 3, source, sizeof(ZVector3));
                    data->pUniqueId[outputIndex].___u0.__s0.lIdHi = currentPrim;
                    data->pUniqueId[outputIndex].___u0.__s0.lIdLo =
                        ((static_cast<uint32_t>(indices + vertex - lengths) & 0x7FFFu) << 16) |
                        (static_cast<uint32_t>(vertex) << 31);
                }
                indices += stripLength;
            }
            result = data;
            currentPrim = strips->lNextPrim;
        }
        return result;
    }

    uint32_t ZCollisionWintel::GetPrimFromStripUniqueId(const STempStripsUniqueId* id) { return id->___u0.__s0.lIdHi; }

    uint32_t ZCollisionWintel::GetColiBits(const STempStripsUniqueId* id)
    {
        return *reinterpret_cast<const uint32_t*>(&g_pRenderDll->m_pPrimBuffer[id->___u0.__s0.lIdHi + 0x34]);
    }

    char* ZCollisionWintel::GetStripVerticesFromId(ZRawStrip* raw, const STempStripsUniqueId* id, uint32_t mask, const float* m0, const float* p0, const float* s0)
    {
        const auto* header = Prim(id->___u0.__s0.lIdHi);
        switch (header->lType)
        {
            case EPrimType::PTSTRIP:
            {
                const auto* strips = static_cast<const SPrimStripsWintel*>(header);
                if ((strips->lColiBits & mask) == 0)
                    return reinterpret_cast<char*>(raw);
                const uint32_t entry = (id->___u0.__s0.lIdLo >> 16) & 0x7FFFu;
                const uint32_t length = id->___u0.__s0.lIdLo & 0xFFFFu;
                GetStripVerticesStrip(raw, strips, id, m0, p0, s0,
                    (id->___u0.__s0.lIdLo & 0x80000000u) != 0, entry, length);
                if (!raw->m_lLength)
                    return reinterpret_cast<char*>(raw);
                return reinterpret_cast<char*>(raw + 1) + raw->m_lLength * sizeof(ZVector3);
            }
            case EPrimType::PTOBJECTHEADER:
                ZASSERT(false);
                GetStripVerticesObject(raw, const_cast<SPrimObjectHeader*>(static_cast<const SPrimObjectHeader*>(header)), id, m0, p0, s0);
                return reinterpret_cast<char*>(raw);
            case EPrimType::PTMESH:
            {
                const auto* mesh = static_cast<const SPrimMesh*>(header);
                if ((mesh->lColiBits & mask) == 0)
                    return reinterpret_cast<char*>(raw);
                const ZPrimHandle handle { GetPrimFromStripUniqueId(id) };
                auto* access = static_cast<ZPrimAccessMesh*>(ZPrimAccess::Create(handle));
                ZASSERT(access);
                GetStripVerticesMesh(raw, id->___u0.__s0.lIdLo, access, id, m0, p0, s0);
                access->Destroy();
                return reinterpret_cast<char*>(raw + 1) + (raw->m_lLength & 0x7FFFFFFFu) * 3 * sizeof(ZVector3);
            }
            default:
                return reinterpret_cast<char*>(raw);
        }
    }

    bool ZCollisionWintel::CheckLineCollision(const STempStripsUniqueId* id, const float* start, const float* direction, bool twoSided, uint32_t mask)
    {
        const auto* strips = reinterpret_cast<const SPrimStripsWintel*>(Prim(id->___u0.__s0.lIdHi));
        if (!strips || strips->lType != EPrimType::PTSTRIP || (strips->lColiBits & mask) == 0) return false;
        const auto* vertices = reinterpret_cast<const float*>(g_pRenderDll->m_pPrimBuffer + strips->lVertices);
        const auto* indices = reinterpret_cast<const uint16_t*>(g_pRenderDll->m_pPrimBuffer + strips->lIndices);
        const uint32_t first = (id->___u0.__s0.lIdLo >> 16) & 0x7FFFu;
        const uint32_t length = id->___u0.__s0.lIdLo & 0xFFFFu;
        bool reverse = (id->___u0.__s0.lIdLo & 0x80000000u) != 0;
        indices += first;
        for (uint32_t i = 0; i + 2 < length; ++i)
        {
            float t;
            if (IntersectTriangle(start, direction, vertices + 9 * indices[i],
                vertices + 9 * indices[i + (reverse ? 2 : 1)],
                vertices + 9 * indices[i + (reverse ? 1 : 2)], twoSided, t)) return true;
            reverse = !reverse;
        }
        return false;
    }

    void ZCollisionWintel::GetStripVerticesStrip(ZRawStrip* raw, const SPrimStripsWintel* strips, const STempStripsUniqueId* id, const float* m0, const float* p0, const float* s0, bool direction, uint32_t entry, uint32_t length)
    {
        const auto* vertices = reinterpret_cast<const float*>(g_pRenderDll->m_pPrimBuffer + strips->lVertices);
        if (direction)
            --entry;
        const auto* indices = reinterpret_cast<const uint16_t*>(g_pRenderDll->m_pPrimBuffer + strips->lIndices) + entry;
        ZASSERT(length <= 17);
        auto* output = reinterpret_cast<ZVector3*>(raw + 1);
        uint8_t outside[17];
        uint32_t firstTriangleEnd = length;
        for (uint32_t i = 0; i < length; ++i)
        {
            vsub(output[i], vertices + 9 * indices[i], p0);
            vmtmul(output[i], m0);
            uint8_t code = 0;
            for (uint32_t axis = 0; axis < 3; ++axis)
            {
                if (output[i][axis] > s0[axis])
                    code |= 1u << (2 * axis);
                else if (output[i][axis] < -s0[axis])
                    code |= 2u << (2 * axis);
            }
            outside[i] = code;
            if (i >= 2 && !(outside[i - 2] & outside[i - 1] & code) && firstTriangleEnd == length)
                firstTriangleEnd = i;
        }
        if (firstTriangleEnd == length)
        {
            raw->m_lTriangleStartNr = 0;
            raw->m_lLength = 0;
            return;
        }

        uint32_t trailing = 0;
        for (uint32_t i = firstTriangleEnd + 1; i < length; ++i)
        {
            if (outside[i - 2] & outside[i - 1] & outside[i])
                ++trailing;
            else
                trailing = 0;
        }
        uint32_t count = length - trailing;
        // PC 0x4C0530 retains the first four vertices; later trimming preserves strip winding.
        if (firstTriangleEnd > 3)
        {
            const uint32_t skip = firstTriangleEnd - 2;
            count -= skip;
            const uint32_t duplicate = firstTriangleEnd & 1;
            std::memmove(output + duplicate, output + skip, count * sizeof(ZVector3));
            if (duplicate)
                output[0] = output[1];
            count += duplicate;
        }
        raw->m_HitCache = *id;
        raw->m_lLength = count;
        raw->m_lTriangleStartNr = 0;
    }

    void ZCollisionWintel::GetStripVerticesObject(ZRawStrip*, SPrimObjectHeader*, const STempStripsUniqueId*, const float*, const float*, const float*)
    {
        ZASSERT(false);
    }

    void ZCollisionWintel::GetStripVerticesMesh(ZRawStrip* raw, uint32_t entry, ZPrimAccessMesh* access, const STempStripsUniqueId* id, const float* m0, const float* p0, const float* s0)
    {
        ZVector3 size { s0 };
        TransformBox(m0, size);
        ZVector3 minimum, maximum;
        vsub(minimum, p0, size);
        vadd(maximum, p0, size);
        ZVector3 vertices[32 * 3];
        auto* output = reinterpret_cast<ZVector3*>(raw + 1);
        access->Lock(ZPrimAccess::LF_READONLY);
        const uint32_t remaining = access->GetNumTriangles() - entry;
        const uint32_t batch = remaining > 32 ? 32 : remaining;
        const uint32_t count = access->GetTrianglesInBox(entry, batch, vertices[0].Get(), 32, minimum, maximum);
        for (uint32_t i = 0; i < count * 3; ++i)
        {
            vsub(output[i], vertices[i], p0);
            vmtmul(output[i], m0);
        }
        access->Unlock();
        raw->m_HitCache = *id;
        raw->m_lLength = count | 0x80000000u;
    }

    ZCollisionBase* ZCollisionBase::InitCollision(bool bPackEnabled)
    {
        ZASSERT(!bPackEnabled);
        auto* instance = ZUniMemory::New<ZCollisionWintel>(bPackEnabled);
        ZCollisionBase::s_pCollisionBase = instance;
        return instance;
    }
}
