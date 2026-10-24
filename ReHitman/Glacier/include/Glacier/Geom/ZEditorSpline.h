#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/SSplineMover.h>

namespace Glacier
{
    struct SPoint
    {
        ZVector3 vPosition;
    };
    RE_VERIFY_SIZE(SPoint, 0xC);

    struct SWayPoint : SPoint
    {
        float fFacing;
        float fRadius;
        const char* szName;
    };
    RE_VERIFY_SIZE(SWayPoint, 0x18);

    enum ESplineMode : uint32_t
    {
        smLines = 0,
        smAuto = 1,
        smManual = 2,
        smAutoLooping = 3
    };

    class ZEditorSpline : public ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZEditorSpline, 0x2000CFu);

        ZEditorSpline(const char* name, ZBaseGeom* baseGeom);
        ~ZEditorSpline() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void CopyData(const ZGEOM* source) override;

        // Native appended slots 118--123; do not reorder.
        virtual int32_t GetPointIndex(const SPoint* point) const;
        virtual void ResetMover(SSplineMover* mover);
        virtual float MoveForward(SSplineMover* mover, float distance);
        virtual void GetPos(SSplineMover* mover, ZVector3& position);
        virtual void GetSpeed(SSplineMover* mover, ZVector3& velocity);
        virtual void MoveToPoint(SSplineMover* mover, uint32_t pointIndex);

        static uint32_t GetClassId();
        uint32_t GetNumPoints() const;
        ESplineMode GetSplineMode() const;
        SPoint* GetPointPtr(int index);
        const SPoint* GetPointPtr(int index) const;
        void GetTangent(ZVector3* tangent, int pointIndex, int selector) const;
        void GetCurve(ParametricCurve* curve, int pointIndex) const;

        void GetPointData(ZRawData& data);
        void SetPointData(const ZRawData& data);
        void GetDebugObject(ZGEOMREF& object);
        void SetDebugObject(const ZGEOMREF& object);

        uint32_t m_iNumPoints;       // +0x10: stored count, excluding the closing alias
        SWayPoint* m_pPoints;        // +0x14: records followed by names
        ESplineMode m_eSplineMode;  // +0x18: intentionally not initialized by constructor
        ZVector3* m_pTangents;       // +0x1C: manual-mode raw vector buffer
    };
    RE_VERIFY_SIZE(ZEditorSpline, 0x20);
}
