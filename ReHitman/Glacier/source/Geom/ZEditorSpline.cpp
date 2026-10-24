#include <Glacier/Geom/ZEditorSpline.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cstring>

namespace Glacier
{
    namespace
    {
        constexpr float SplineEpsilon = 0.0001220703125f;

        // PC 0x4280A0 / 0x435FD0: only an exactly zero vector bypasses normalization.
        float NormalizeSplineVector(ZVector3& vector)
        {
            if (vector.x == 0.0f && vector.y == 0.0f && vector.z == 0.0f)
                return 0.0f;
            const double length = std::sqrt(static_cast<double>(vector.x) * vector.x
                + static_cast<double>(vector.y) * vector.y
                + static_cast<double>(vector.z) * vector.z);
            vector.x = static_cast<float>(vector.x / length);
            vector.y = static_cast<float>(vector.y / length);
            vector.z = static_cast<float>(vector.z / length);
            return static_cast<float>(length);
        }

        // PC 0x522950 / 0x5228D0. Missing previous leaves incoming untouched.
        void MakeSplineTangents(const SPoint* current, const SPoint* previous,
            const SPoint* next, ZVector3* incoming, ZVector3* outgoing)
        {
            if (previous)
            {
                *incoming = previous->vPosition - current->vPosition;
                if (next)
                {
                    *outgoing = next->vPosition - current->vPosition;
                    const float previousLength = NormalizeSplineVector(*incoming);
                    const float nextLength = NormalizeSplineVector(*outgoing);
                    ZVector3 direction = *incoming - *outgoing;
                    NormalizeSplineVector(direction);
                    *incoming = previousLength * direction;
                    *outgoing = -nextLength * direction;
                    return;
                }
                *incoming = 0.5f * *incoming;
            }
            else if (next)
            {
                *outgoing = 0.5f * (next->vPosition - current->vPosition);
                return;
            }
            outgoing->Reset();
        }

        // PC 0x4E1E20, verified against x87 bytes, not the lossy Hex-Rays ST0 values.
        float InverseSplineDistance(const ParametricCurve& curve, float fraction,
            float oldFraction, float t, float* arcDistance, float tolerance)
        {
            ZASSERT(fraction != oldFraction);
            const float target = fraction * curve.m_fLen;
            // Native deliberately seeds speed with oldFraction, not t.
            float speed = curve.CalcVal(oldFraction);
            float scale = tolerance * curve.m_fLen * 40.0f;
            const float halfDistance = (target - *arcDistance) * 0.5f;
            if (scale > halfDistance)
                scale = halfDistance;
            const float direction = fraction > oldFraction ? 1.0f : -1.0f;

            for (;;)
            {
                const double t6 = static_cast<double>(t) * 6.0;
                const double ax = t6 * curve.m_vA.x + 2.0 * curve.m_vB.x;
                const double ay = t6 * curve.m_vA.y + 2.0 * curve.m_vB.y;
                const double az = t6 * curve.m_vA.z + 2.0 * curve.m_vB.z;
                double step = scale / (std::sqrt(ax * ax + ay * ay + az * az) + SplineEpsilon);
                if (step < tolerance)
                    step = tolerance;
                if (step > 0.1f)
                    step = 0.1f;
                const float signedStep = static_cast<float>(step * direction);
                t += signedStep;
                const float nextSpeed = curve.CalcVal(t);
                const float delta = (nextSpeed + speed) * signedStep * 0.5f;
                const float accumulated = *arcDistance + delta;
                *arcDistance = accumulated;

                if ((direction > 0.0f && accumulated >= target)
                    || (direction <= 0.0f && accumulated <= target))
                {
                    *arcDistance = target;
                    return t - (accumulated - target) / delta * signedStep;
                }
                if (direction > 0.0f && t >= 1.0f)
                {
                    *arcDistance = curve.m_fLen;
                    return 1.0f;
                }
                if (direction <= 0.0f && t <= 0.0f)
                {
                    *arcDistance = 0.0f;
                    return 0.0f;
                }
                speed = nextSpeed;
            }
        }
    }

    // PC 0x523000: mode is authored data, not a constructor default.
    ZEditorSpline::ZEditorSpline(const char* name, ZBaseGeom* baseGeom)
        : ZSTDOBJ(name, baseGeom), m_iNumPoints(0), m_pPoints(nullptr), m_pTangents(nullptr)
    {
    }

    // PC 0x522A60 does not release the separate manual tangent buffer.
    ZEditorSpline::~ZEditorSpline()
    {
        if (m_pPoints)
        {
            ZUniMemory::Free(m_pPoints);
            m_pPoints = nullptr;
        }
    }

    const RTP::ZPropertyInfo& ZEditorSpline::GetProperties() const { return Info; }
    uint32_t ZEditorSpline::GetObjectId() const { return m_Id; }
    void ZEditorSpline::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    ZGEOMCLASSINFO* ZEditorSpline::GetOldClassInfo() const { return m_OldClassInfo; }
    uint32_t ZEditorSpline::GetClassId() { return m_Id; }
    ESplineMode ZEditorSpline::GetSplineMode() const { return m_eSplineMode; }

    // PC 0x522D40: names deliberately remain pointers into source storage.
    void ZEditorSpline::CopyData(const ZGEOM* source)
    {
        ZGEOM::CopyData(source);
        ZASSERT((source->GetObjectId() & m_Mask) == m_Id);
        const auto* spline = static_cast<const ZEditorSpline*>(source);
        m_iNumPoints = spline->m_iNumPoints;
        const uint32_t pointBytes = m_iNumPoints * sizeof(SWayPoint);
        m_pPoints = static_cast<SWayPoint*>(ZUniMemory::Allocate(static_cast<int>(pointBytes)));
        m_eSplineMode = spline->m_eSplineMode;
        std::memcpy(m_pPoints, spline->m_pPoints, pointBytes);
        if (m_eSplineMode == smManual)
        {
            const uint32_t tangentBytes = 24u * (m_iNumPoints - 1u);
            m_pTangents = static_cast<ZVector3*>(ZUniMemory::Allocate(static_cast<int>(tangentBytes)));
            std::memcpy(m_pTangents, spline->m_pTangents, tangentBytes);
        }
    }

    // PC 0x522AB0.
    uint32_t ZEditorSpline::GetNumPoints() const
    {
        return m_iNumPoints + (m_eSplineMode == smAutoLooping ? 1u : 0u);
    }

    // PC 0x522AC0; the closing point aliases the first record, not another allocation.
    SPoint* ZEditorSpline::GetPointPtr(int index)
    {
        return const_cast<SPoint*>(static_cast<const ZEditorSpline*>(this)->GetPointPtr(index));
    }

    const SPoint* ZEditorSpline::GetPointPtr(int index) const
    {
        if (!m_pPoints)
            return nullptr;
        ZASSERT(index >= 0);
        if (m_eSplineMode == smAutoLooping)
        {
            ZASSERT(static_cast<uint32_t>(index) <= m_iNumPoints);
            if (static_cast<uint32_t>(index) == m_iNumPoints)
                return m_pPoints;
        }
        else
        {
            ZASSERT(static_cast<uint32_t>(index) < m_iNumPoints);
        }
        return m_pPoints + index;
    }

    // PC 0x522B10 does not assert record alignment, only address and quotient range.
    int32_t ZEditorSpline::GetPointIndex(const SPoint* point) const
    {
        const auto address = reinterpret_cast<uintptr_t>(point);
        const auto base = reinterpret_cast<uintptr_t>(m_pPoints);
        ZASSERT(address >= base);
        const int32_t index = static_cast<int32_t>(address - base) / static_cast<int32_t>(sizeof(SWayPoint));
        ZASSERT(static_cast<uint32_t>(index) < m_iNumPoints);
        return index;
    }

    // PC 0x522E10. Selector 0 is incoming; selector 1 is outgoing.
    void ZEditorSpline::GetTangent(ZVector3* tangent, int pointIndex, int selector) const
    {
        ZASSERT(pointIndex < static_cast<int32_t>(GetNumPoints()));
        ZASSERT(selector >= 0 && selector <= 1);
        const SPoint* current = GetPointPtr(pointIndex);
        switch (m_eSplineMode)
        {
        case smLines:
            tangent->Reset();
            return;
        case smManual:
        {
            const uint32_t index = static_cast<uint32_t>(selector + 2 * pointIndex - 1);
            if (index < 2u * m_iNumPoints - 2u)
            {
                *tangent = m_pTangents[index];
            }
            else if (selector)
            {
                GetPointPtr(pointIndex - 1);
                tangent->Reset();
            }
            else
            {
                ZVector3 unused;
                MakeSplineTangents(current, nullptr, GetPointPtr(pointIndex + 1), tangent, &unused);
            }
            return;
        }
        case smAuto:
        case smAutoLooping:
        {
            const SPoint* previous = nullptr;
            const SPoint* next = nullptr;
            if (m_eSplineMode == smAutoLooping)
            {
                if (pointIndex == 0)
                    previous = GetPointPtr(static_cast<int>(m_iNumPoints) - 1);
                if (static_cast<uint32_t>(pointIndex) == GetNumPoints() - 1u)
                    next = GetPointPtr(1);
            }
            if (pointIndex > 0)
                previous = GetPointPtr(pointIndex - 1);
            if (static_cast<uint32_t>(pointIndex) < GetNumPoints() - 1u)
                next = GetPointPtr(pointIndex + 1);
            ZVector3 unused;
            if (selector)
                MakeSplineTangents(current, previous, next, &unused, tangent);
            else
                MakeSplineTangents(current, previous, next, tangent, &unused);
            return;
        }
        default:
            return;
        }
    }

    // PC 0x523070.
    void ZEditorSpline::GetCurve(ParametricCurve* curve, int pointIndex) const
    {
        const auto* first = GetPointPtr(pointIndex);
        const auto* second = GetPointPtr(pointIndex + 1);
        ZVector3 outgoing;
        ZVector3 incoming;
        GetTangent(&outgoing, pointIndex, 1);
        GetTangent(&incoming, pointIndex + 1, 0);
        incoming = -1.0f * incoming;
        curve->DefineHermite(
            reinterpret_cast<const float(*)[3]>(first->vPosition.Get()),
            reinterpret_cast<const float(*)[3]>(second->vPosition.Get()),
            reinterpret_cast<const float(*)[3]>(outgoing.Get()),
            reinterpret_cast<const float(*)[3]>(incoming.Get()), 0.1f);
    }

    void ZEditorSpline::ResetMover(SSplineMover* mover) { MoveToPoint(mover, 0); }

    // PC 0x523220.
    void ZEditorSpline::MoveToPoint(SSplineMover* mover, uint32_t pointIndex)
    {
        ZASSERT(pointIndex < GetNumPoints() - 1u);
        mover->t = 0.0f;
        mover->fDone = 0.0f;
        mover->fLen = 0.0f;
        mover->iCurv = static_cast<int32_t>(pointIndex);
        GetCurve(&mover->Curve, mover->iCurv);
    }

    void ZEditorSpline::GetPos(SSplineMover* mover, ZVector3& position)
    {
        mover->Curve.GetSplinePos(reinterpret_cast<float(*)[3]>(position.Get()), mover->t);
    }

    void ZEditorSpline::GetSpeed(SSplineMover* mover, ZVector3& velocity)
    {
        mover->Curve.GetSplineVelocity(reinterpret_cast<float(*)[3]>(velocity.Get()), mover->t);
    }

    // PC 0x523260. fDone is the requested arc fraction, distinct from parametric t.
    float ZEditorSpline::MoveForward(SSplineMover* mover, float distance)
    {
        if (distance == 0.0f || mover->iCurv < 0
            || mover->iCurv >= static_cast<int32_t>(GetNumPoints()) - 1)
            return 0.0f;
        const float direction = distance >= 0.0f ? 1.0f : -1.0f;
        const float requested = distance;
        float fraction = distance / mover->Curve.m_fLen;
        while (fraction * direction > SplineEpsilon)
        {
            const float oldDistance = mover->fLen;
            const float t = InverseSplineDistance(mover->Curve, mover->fDone + fraction,
                mover->fDone, mover->t, &mover->fLen, 0.01f);
            distance -= mover->fLen - oldDistance;
            mover->fDone += fraction;
            mover->t = t;
            if (t <= 0.0f)
            {
                if (--mover->iCurv < 0)
                {
                    mover->t = 0.0f;
                    return (requested - distance) * direction;
                }
                mover->t *= mover->Curve.m_fLen;
                GetCurve(&mover->Curve, mover->iCurv);
                mover->t = mover->t / mover->Curve.m_fLen + 1.0f;
                mover->fLen = mover->t * mover->Curve.m_fLen;
                ZASSERT(mover->t >= 0.0f);
                mover->fDone = mover->t;
            }
            else if (t >= 1.0f)
            {
                for (;;)
                {
                    ++mover->iCurv;
                    if (mover->iCurv >= static_cast<int32_t>(GetNumPoints()) - 1)
                    {
                        // PC 0x5233EB continues the remaining-distance loop even here.
                        mover->t = 1.0f;
                        break;
                    }
                    mover->t = (mover->t - 1.0f) * mover->Curve.m_fLen;
                    GetCurve(&mover->Curve, mover->iCurv);
                    mover->fLen = mover->t;
                    mover->t /= mover->Curve.m_fLen;
                    mover->fDone = mover->t;
                    if (mover->t < 1.0f)
                        break;
                }
            }
            fraction = distance / mover->Curve.m_fLen;
        }
        return (requested - distance) * direction;
    }

    void ZEditorSpline::GetPointData(ZRawData&) { ZASSERT(false); }
    void ZEditorSpline::GetDebugObject(ZGEOMREF&) {}
    void ZEditorSpline::SetDebugObject(const ZGEOMREF&) {}

    // PC 0x522B60: this is a load-only raw buffer, including its trailing name data.
    void ZEditorSpline::SetPointData(const ZRawData& data)
    {
        if (data.m_Size == 0)
            return;
        const auto* header = static_cast<const uint32_t*>(data.m_Data);
        ZASSERT(header[0] == 0x57505431u);
        m_iNumPoints = header[1];
        m_pPoints = static_cast<SWayPoint*>(ZUniMemory::Allocate(static_cast<int>(data.m_Size)));
        const auto* records = reinterpret_cast<const unsigned char*>(header + 3);
        std::memcpy(m_pPoints, records, data.m_Size - 12u);
        for (uint32_t i = 0; i < m_iNumPoints; ++i)
            std::memcpy(m_pPoints + i, records + i * sizeof(SWayPoint), 20u);
        const char* names = reinterpret_cast<const char*>(m_pPoints + m_iNumPoints);
        for (uint32_t i = 0; i < m_iNumPoints; ++i)
        {
            ZASSERT(*names != '\0');
            m_pPoints[i].szName = names;
            names += std::strlen(names) + 1u;
        }
        m_eSplineMode = static_cast<ESplineMode>(header[2]);
        if (m_eSplineMode == smManual)
        {
            const uint32_t tangentBytes = 24u * (m_iNumPoints - 1u);
            m_pTangents = static_cast<ZVector3*>(ZUniMemory::Allocate(static_cast<int>(tangentBytes)));
            std::memcpy(m_pTangents, names, tangentBytes);
        }
    }

    namespace EditorSplineProperties
    {
        static RTP::ZVirtualProperty<ZGEOMREF> DebugObject
        {
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &ZEditorSpline::GetDebugObject,
            .m_Set = &ZEditorSpline::SetDebugObject
        };
        static RTP::ZVirtualProperty<ZRawData> PointData
        {
            .m_Node = {.m_Next = DebugObject, .m_Name = nullptr, .m_Filter = 5},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZRawData,
            .m_Get = &ZEditorSpline::GetPointData,
            .m_Set = &ZEditorSpline::SetPointData
        };
    }

    // PC registration 0x73D870; factory string 0x7763C0, not vtable word 0x77630C.
    STATIC_CLASS_VAR_IMPL(ZEditorSpline, const char*, FactoryName, 0x7763C0, "ZEditorSpline");
    STATIC_CLASS_VAR_IMPL(ZEditorSpline, RTP::ZPropertyInfo, Info, 0x812304,
        (RTP::ZPropertyInfo{
            .First = EditorSplineProperties::PointData,
            .Super = &ZSTDOBJ::Info,
            .Name = nullptr
        }));
    DECLARE_ID_AND_MASK_IMPL(ZEditorSpline, 0x99C770, 0x99C774);
    REGISTER_GLACIER_GEOM_CLASS(ZEditorSpline, ZSTDOBJ, ZEditorSpline::m_TypeId, 0x99C7C0);
}
