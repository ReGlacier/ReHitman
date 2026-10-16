#include <BloodMoney/Background/ZHM3CoverFinder.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Physics/ZCollisionBox.h>
#include <Glacier/Physics/ZRawStrip.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cstring>
#include <utility>


namespace Hitman
{
    using namespace Glacier;
    namespace
    {
        ZVector3 AddScaled(const ZVector3& a, const ZVector3& b, float scale)
        {
            ZVector3 result;
            vaddscalar(result, a, b, scale);
            return result;
        }
        ZVector3 Scale(const ZVector3& vector, float scale)
        {
            ZVector3 result;
            vscalar(result, vector, scale);
            return result;
        }
        ZVector3 CollisionNormal(const COLI& collision)
        {
            ZVector3 normal;
            const auto first = collision.vP2 - collision.vP1;
            const auto second = collision.vP3 - collision.vP1;
            vcross(normal, second, first);
            vnorm(normal);
            ZGEOM::RefToPtr(collision.ColiRef)->GetRootVect(normal);
            normal.y = 0.0f;
            vnorm(normal);
            return normal;
        }
        bool Trace(COLI& collision, uint32_t mask)
        {
            return g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(&collision, GT_StdObjs, mask, -1, true, false);
        }
        bool AcceptedBodyFace(const ZVector3& center, const ZMat3x3& matrix, const ZVector3& size,
            const ZVector3& a, const ZVector3& b, const ZVector3& c)
        {
            if (a == b || a == c || b == c || !TriangleAABBOverlap(center, size, matrix, a, b, c))
                return false;
            const auto edgeA = b - a;
            const auto edgeB = c - a;
            ZVector3 normal;
            vcross(normal, edgeB, edgeA);
            // PC 0x4291E0 uses +Y, not the generic CalcNormal helper's fallback.
            if (vnorm(normal) < 0.99998999f)
                normal = ZVector3(0.0f, 1.0f, 0.0f);
            const ZMat3x3 system(edgeA.x, edgeA.y, edgeA.z, edgeB.x, edgeB.y, edgeB.z, normal.x, normal.y, normal.z);
            const auto& m = system.data;
            // Only the acceptance test of PC 0x429250 is needed: no inverse/cache is consumed by the finder.
            const double determinant = static_cast<double>(m[8]) * m[4] * m[0]
                + static_cast<double>(m[7]) * m[3] * m[2] + static_cast<double>(m[6]) * m[1] * m[5]
                - static_cast<double>(m[6]) * m[4] * m[2] - static_cast<double>(m[8]) * m[3] * m[1]
                - static_cast<double>(m[7]) * m[0] * m[5];
            return !(std::fabs(determinant) < 0.000001);
        }
        bool BodyBoxHasFaces(const ZVector3& center, const ZMat3x3& matrix, const ZVector3& size)
        {
            // PC 0x429790 / 0x429480 for refresh=true, extraSpace=0 and extended/ignoreMoving=false.
            // Keep this query local: the existing ZFastBoxColi::GetFaces omits GetStripsInsideBox.
            alignas(16) char memory[0x32000];
            uint32_t strips = 0;
            ZCollisionBase::s_pCollisionBase->GetStripsInsideBox(&strips, memory, sizeof(memory),
                matrix, center, size, 32, true, true, false, GT_StdObjs);
            uint32_t faces = 0;
            const char* cursor = memory;
            for (uint32_t stripIndex = 0; stripIndex < strips; ++stripIndex)
            {
                ZRawStrip strip;
                std::memcpy(&strip, cursor, sizeof(strip));
                ZASSERT(strip.m_pBaseGeom->IsDerivedFrom<ZSTDOBJ>());
                const bool triangles = (strip.m_lLength & 0x80000000u) != 0;
                const uint32_t count = strip.m_lLength & 0x7FFFFFFFu;
                const auto* vertices = reinterpret_cast<const ZVector3*>(cursor + sizeof(strip));
                const uint32_t triangleCount = triangles ? count : count - 2;
                for (uint32_t i = 0; i < triangleCount; ++i)
                {
                    const auto first = triangles ? 3 * i : i;
                    ZVector3 a = vertices[first], b = vertices[first + 1], c = vertices[first + 2];
                    if (!triangles && (i & 1))
                        std::swap(a, c);
                    vmmul(a, matrix);
                    vmmul(b, matrix);
                    vmmul(c, matrix);
                    a += center;
                    b += center;
                    c += center;
                    if (AcceptedBodyFace(center, matrix, size, a, b, c))
                        ++faces;
                }
                cursor += sizeof(strip) + sizeof(ZVector3) * (triangles ? 3 * count : count);
            }
            return faces != 0;
        }
    }

    ZHM3CoverFinder::ZHM3CoverFinder() : m_Covers{}, m_iCount(0) {}
    int ZHM3CoverFinder::FindCovers()
    {
        auto* root = g_pSysInterface->m_pEngineData->m_pRoot;
        for (auto* base = root->BaseGeom(); base; root->RecurGetNext(&base))
        {
            auto* geom = base->m_pExtraGeom;
            ZASSERT(geom);
            const char* name = geom->Name();
            if (!name)
                name = "<NONAME>";
            if (!striwcmp(name, "*cover_corner*"))
            {
                const int count = CreateCornerCoverFromMaster(geom, &m_Covers[m_iCount], striwcmp(name, "*nocheck*") != 0);
                m_iCount += count;
                if (count)
                    geom->Hide(true);
                else
                {
                    ZVector3 position;
                    geom->GetRootPoint(position);
                    position.y -= 1000.0f;
                }
                geom->Hide(true);
            }
            int count = 0;
            if (!striwcmp(name, "*covercorner*"))
                count = CreateCornerCover(geom, &m_Covers[m_iCount]);
            else if (!striwcmp(name, "*covercylinder*"))
                count = CreateCylindricalCover(geom, &m_Covers[m_iCount]);
            else if (!striwcmp(name, "*coverbox*"))
                count = CreateBoxCover(geom, &m_Covers[m_iCount], striwcmp(name, "*nocheck*") != 0);
            m_iCount += count;
            if (count)
                geom->Hide(true);
        }
        return m_iCount;
    }
    void ZHM3CoverFinder::CountCoverTypes(int (&counts)[4]) const
    {
        for (auto& count : counts)
            count = 0;
        for (int i = 0; i < m_iCount; ++i)
        {
            const int type = m_Covers[i].type;
            ZASSERT(type >= 0);
            ZASSERT(type < 4);
            ++counts[type];
        }
    }
    bool ZHM3CoverFinder::ShootIntoGround(ZVector3& position) const
    {
        COLI collision;
        collision.lp = position;
        collision.ln = ZVector3(0.0f, -30.0f, 0.0f);
        collision.lp -= collision.ln;
        vscalar(collision.ln, 6.0f);
        collision.m_bBothSides = true;
        if (!Trace(collision, 32))
            return false;
        position = collision.cp;
        return true;
    }
    void ZHM3CoverFinder::CalculateCheckDirections(ZVector3 (&directions)[4], const ZMat3x3& matrix, const ZVector3& size, const ZVector3& up) const
    {
        const auto& z = matrix.ZAxis();
        const auto& x = matrix.XAxis();
        const float dotZ = vdot(z, up);
        const float dotX = vdot(x, up);
        const auto& first = dotZ * dotZ <= 0.0099999998f ? z : matrix.YAxis();
        const auto& second = dotX * dotX <= 0.0099999998f ? x : matrix.YAxis();
        directions[0] = Scale(first, size.z);
        directions[1] = Scale(directions[0], -1.0f);
        directions[2] = Scale(second, size.x);
        directions[3] = Scale(directions[2], -1.0f);
    }
    int ZHM3CoverFinder::CheckCornerCover(const ZVector3& position, const ZVector3& directionA, const ZVector3& directionB, bool check) const
    {
        const ZVector3 size(35.0f, 80.0f, 35.0f);
        auto firstPosition = AddScaled(position, directionA, 35.0f);
        firstPosition = AddScaled(firstPosition, directionB, -35.0f);
        firstPosition.y += size.y + 10.0f;
        ZMat3x3 matrix;
        createmat(matrix, directionA, nullptr);
        auto halfSize = size;
        halfSize.y *= 0.5f;
        auto halfPosition = firstPosition;
        halfPosition.y += halfSize.y;
        auto checkPosition = AddScaled(position, directionA, -35.0f);
        checkPosition = AddScaled(checkPosition, directionB, -35.0f);
        auto checkSize = halfSize;
        checkSize.y *= 0.5f;
        checkPosition.y = halfPosition.y - checkSize.y;
        alignas(16) char memory[0x10000];
        auto* collisionBase = ZCollisionBase::s_pCollisionBase;
        auto* box = collisionBase->LockCollisionBox(memory, sizeof(memory));
        if (check)
        {
            for (int i = 0; i < 2; ++i)
            {
                box->SetBox(matrix, checkPosition, checkSize);
                box->GetStrips(2);
                if (!box->CheckBoxCollision(matrix, checkPosition, checkSize))
                {
                    collisionBase->UnlockCollisionBox(box);
                    return 3;
                }
                checkPosition.y += checkSize.y + checkSize.y;
            }
        }
        bool fullFree[2] = {true, true};
        bool halfFree[2] = {true, true};
        box->SetBox(matrix, firstPosition, size);
        box->GetStrips(2);
        if (box->CheckBoxCollision(matrix, firstPosition, size))
        {
            fullFree[0] = false;
            if (box->CheckBoxCollision(matrix, halfPosition, halfSize))
                halfFree[0] = false;
        }
        auto secondPosition = AddScaled(position, directionB, 35.0f);
        secondPosition = AddScaled(secondPosition, directionA, -35.0f);
        secondPosition.y += size.y + 10.0f;
        createmat(matrix, directionB, nullptr);
        halfPosition = secondPosition;
        halfPosition.y += halfSize.y;
        box->SetBox(matrix, secondPosition, size);
        box->GetStrips(2);
        if (box->CheckBoxCollision(matrix, secondPosition, size))
        {
            fullFree[1] = false;
            if (box->CheckBoxCollision(matrix, halfPosition, halfSize))
                halfFree[1] = false;
        }
        collisionBase->UnlockCollisionBox(box);
        if (fullFree[0])
        {
            if (fullFree[1])
                return 0;
            if (halfFree[1])
                return 1;
        }
        else if (fullFree[1] && halfFree[0])
            return 2;
        return 3;
    }
    int ZHM3CoverFinder::CreateCornerCoverFromMaster(ZGEOM* geom, STempCover* out, bool check) const
    {
        ZMat3x3 matrix;
        ZVector3 position;
        geom->GetRootTM(matrix, position);
        const ZVector3 up(0.0f, 50.0f, 0.0f);
        ZVector3 origins[2], normals[2];
        origins[0] = AddScaled(position, matrix.YAxis(), 50.0f) + up;
        normals[0] = Scale(matrix.XAxis(), 50.0f);
        origins[0] = AddScaled(origins[0], normals[0], -0.1f);
        origins[1] = AddScaled(position, matrix.XAxis(), 50.0f) + up;
        normals[1] = Scale(matrix.YAxis(), 50.0f);
        origins[1] = AddScaled(origins[1], normals[1], -0.1f);
        bool hit[2] = {true, true};
        COLI collision;
        if (check)
        {
            collision.m_bBothSides = false;
            for (int i = 0; i < 2; ++i)
            {
                collision.lp = origins[i];
                collision.ln = normals[i];
                collision.t = 1.0f;
                hit[i] = Trace(collision, 2);
                if (hit[i])
                {
                    normals[i] = CollisionNormal(collision);
                    origins[i] = AddScaled(collision.lp, collision.ln, collision.t);
                }
            }
        }
        else
        {
            for (auto& normal : normals)
            {
                normal.y = 0.0f;
                vnorm(normal);
            }
        }
        if (!hit[0] || !hit[1])
            return 0;
        const auto difference = origins[0] - origins[1];
        const float projection = vdot(difference, normals[0]) + 10.0f;
        origins[0] = AddScaled(origins[1], normals[0], projection);
        origins[0] = AddScaled(origins[0], normals[1], 10.0f);
        if (!ShootIntoGround(origins[0]) || position.y + 10.0f < origins[0].y)
            return 0;
        const int type = CheckCornerCover(origins[0], normals[0], normals[1], check);
        if (type == 3)
            return 0;
        out->position = origins[0];
        out->type = STempCover::CORNER;
        out->directionA = normals[0];
        out->directionB = normals[1];
        out->extra.cornerType = type;
        return 1;
    }
    int ZHM3CoverFinder::CreateCornerCover(ZGEOM* geom, STempCover* out) const
    {
        ZMat3x3 matrix;
        matrix.Reset();
        geom->BaseGeom()->GetRootMat(matrix);
        ZVector3 center, size;
        geom->GetCen(center);
        geom->GetRootPoint(center);
        geom->GetSize(size);
        ZVector3 directions[4], offsets[4], normals[4];
        CalculateCheckDirections(directions, matrix, size, ZVector3(0.0f, 1.0f, 0.0f));
        bool hit[4] = {};
        int hits = 0;
        COLI collision;
        collision.m_bBothSides = false;
        for (int i = 0; i < 4; ++i)
        {
            collision.lp = center + directions[i];
            collision.ln = Scale(directions[i], -1.0f);
            collision.t = 1.0f;
            hit[i] = Trace(collision, 255);
            if (hit[i])
            {
                ++hits;
                offsets[i] = Scale(collision.ln, -(1.0f - collision.t));
                normals[i] = CollisionNormal(collision);
            }
        }
        if (hits < 2)
            return 0;
        int count = 0;
        for (int i = 0; i < 2; ++i)
        {
            if (!hit[i])
                continue;
            const auto first = center + offsets[i];
            for (int j = 2; j < 4; ++j)
            {
                if (!hit[j])
                    continue;
                const auto delta = center + offsets[j] - first;
                if (vdot(delta, normals[i]) <= 0.0f)
                {
                    auto position = first + offsets[j];
                    position = AddScaled(position, normals[i], 5.0f);
                    position = AddScaled(position, normals[j], 5.0f);
                    if (ShootIntoGround(position))
                    {
                        const int type = CheckCornerCover(position, normals[i], normals[j], true);
                        if (type != 3)
                        {
                            out[count].position = position;
                            out[count].type = STempCover::CORNER;
                            out[count].directionA = normals[i];
                            out[count].directionB = normals[j];
                            out[count].extra.cornerType = type;
                            ++count;
                        }
                    }
                }
            }
        }
        return count;
    }
    int ZHM3CoverFinder::CreateCylindricalCover(ZGEOM* geom, STempCover* out) const
    {
        ZMat3x3 matrix;
        matrix.Reset();
        geom->BaseGeom()->GetRootMat(matrix);
        ZVector3 center, size;
        geom->GetCen(center);
        geom->GetRootPoint(center);
        geom->GetSize(size);
        ZVector3 directions[4], offsets[4];
        CalculateCheckDirections(directions, matrix, size, ZVector3(0.0f, 1.0f, 0.0f));
        COLI collision;
        collision.lp = center;
        collision.m_bBothSides = true;
        for (int i = 0; i < 2; ++i)
        {
            collision.ln = directions[i];
            collision.t = 1.0f;
            if (Trace(collision, 2))
                offsets[i] = Scale(collision.ln, collision.t);
        }
        auto first = collision.lp + offsets[0];
        auto second = collision.lp + offsets[1];
        collision.lp = Scale(first + second, 0.5f);
        const float firstRadius = vdist(first, second) * 0.5f;
        for (int i = 2; i < 4; ++i)
        {
            collision.ln = directions[i];
            collision.t = 1.0f;
            if (!Trace(collision, 2))
                return 0;
            offsets[i] = Scale(collision.ln, collision.t);
        }
        first = collision.lp + offsets[2];
        second = collision.lp + offsets[3];
        const auto position = Scale(first + second, 0.5f);
        float radius = vdist(first, second) * 0.5f;
        if (radius < firstRadius)
            radius = firstRadius;
        ZVector3 boxSize(radius + 5.0f, 100.0f, radius + 5.0f);
        vnorm(offsets[2]);
        auto probe = AddScaled(position, offsets[2], radius + 30.0f);
        if (!ShootIntoGround(probe))
            return 0;
        probe = ZVector3(position.x, probe.y + boxSize.y + 15.0f, position.z);
        alignas(16) char memory[0x4000];
        auto* collisionBase = ZCollisionBase::s_pCollisionBase;
        auto* box = collisionBase->LockCollisionBox(memory, sizeof(memory));
        box->SetBox(matrix, probe, boxSize);
        box->GetStrips(2);
        const auto firstCount = box->StripCount();
        boxSize = ZVector3(radius + 70.0f, 100.0f, radius + 70.0f);
        box->SetBox(matrix, probe, boxSize);
        box->GetStrips(2);
        const auto secondCount = box->StripCount();
        collisionBase->UnlockCollisionBox(box);
        if (firstCount != secondCount)
            return 0;
        out->position = position;
        out->type = STempCover::CYLINDER;
        out->extra.radius = radius;
        return 1;
    }
    int ZHM3CoverFinder::CreateBoxCover(ZGEOM* geom, STempCover* out, bool check) const
    {
        ZMat3x3 matrix;
        matrix.Reset();
        geom->BaseGeom()->GetRootMat(matrix);
        ZVector3 center, size;
        geom->GetCen(center);
        geom->GetRootPoint(center);
        geom->GetSize(size);
        const bool high = size.y >= 50.0f;
        ZVector3 sides[4] = {
            AddScaled(center, matrix.ZAxis(), size.z + 55.0f),
            AddScaled(center, matrix.ZAxis(), -(size.z + 55.0f)),
            AddScaled(center, matrix.XAxis(), size.x + 55.0f),
            AddScaled(center, matrix.XAxis(), -(size.x + 55.0f))};

        ZVector3 bodySize(45.0f, high ? 90.0f : 65.0f, 45.0f);
        int count = 0;
        for (int side = 0; side < 4; ++side)
        {
            const float halfLength = side < 2 ? size.x : size.z;
            if (halfLength < 45.0f)
                continue;
            const auto tangent = side < 2 ? matrix.XAxis() : matrix.ZAxis();
            // PC 0x78ACD4 is float 1/90 (0x3C360B61), not a truncated double literal.
            const int samples = static_cast<int>((static_cast<double>(halfLength) + halfLength) * 0.011111111f);
            sides[side] = AddScaled(sides[side], tangent, static_cast<float>(-samples) * 45.0f);
            sides[side] = AddScaled(sides[side], tangent, -45.0f);
            for (int sample = 0; sample < samples; ++sample)
            {
                sides[side] = AddScaled(sides[side], tangent, 90.0f);
                if (!ShootIntoGround(sides[side]))
                    continue;
                if (!g_pSysInterface->m_pEngineData->m_pPathfinder4Data->PositionInside(sides[side])
                    || !(static_cast<double>(size.y) * 0.89999998f < center.y - sides[side].y))
                    continue;
                auto bodyPosition = sides[side];
                bodyPosition.y += bodySize.y + 15.0f;
                if (BodyBoxHasFaces(bodyPosition, matrix, bodySize))
                    continue;
                ZVector3 wallDirections[4] = {Scale(matrix.ZAxis(), -100.0f), Scale(matrix.ZAxis(), 100.0f),
                    Scale(matrix.XAxis(), -100.0f), Scale(matrix.XAxis(), 100.0f)};
                auto direction = wallDirections[side];
                vnorm(direction);
                if (check)
                {
                    COLI collision;
                    collision.lp = sides[side];
                    collision.lp.y += high ? 80.0f : 45.0f;
                    collision.ln = wallDirections[side];
                    collision.ln.y = 0.0f;
                    collision.m_bBothSides = true;
                    collision.t = 1.0f;
                    if (!Trace(collision, 18))
                        continue;
                    collision.lp = sides[side];
                    collision.lp.y += high ? 145.0f : 85.0f;
                    vscalar(collision.ln, 2.0f);
                    collision.t = 1.0f;
                    if (Trace(collision, 18))
                        continue;
                    direction = collision.ln;
                    vnorm(direction);
                }
                const ZVector3 firstRotation(0.0f, -1.0471976f, 0.0f);
                const ZVector3 secondRotation(0.0f, 2.0943952f, 0.0f);
                vrot(direction, firstRotation);
                auto secondDirection = direction;
                vrot(secondDirection, secondRotation);
                out[count].type = high ? STempCover::NORMAL : STempCover::LOW;
                out[count].position = sides[side];
                out[count].directionA = direction;
                out[count].directionB = secondDirection;
                ++count;
            }
        }
        return count;
    }
}
