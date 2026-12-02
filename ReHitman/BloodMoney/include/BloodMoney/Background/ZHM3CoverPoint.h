#pragma once

#include <Glacier/ScriptEngine/Common.h>
#include <Glacier/Geom/ZGEOM.h>
#include <type_traits>

namespace Hitman
{
    class ZHM3CoverPoint
    {
    public:
        ZHM3CoverPoint();
        // PC 0x78AD70: exactly seven slots; the original has no virtual destructor.
        virtual bool IsCover(const Glacier::ZVector3& threat);
        virtual float GetQuality(const Glacier::ZVector3& threat);
        virtual void CheckCover();
        virtual void GetPissPosDir(Glacier::ZREF actor, Glacier::sCover& cover);
        virtual void GetCoverPosDir(Glacier::sCover& cover, const Glacier::ZVector3* threat);
        virtual void GetShootPosDir(Glacier::sCover& cover, const Glacier::ZVector3* threat, bool alternate);
        virtual void GetIntermediatePos(const Glacier::ZVector3& start, const Glacier::ZVector3& target, float distance, Glacier::ZVector3& result);

        void Init(const Glacier::ZVector3& position, const Glacier::ZVector3& directionA, const Glacier::ZVector3& directionB);
        static bool InPositiveHalfPlane(const Glacier::ZVector3& point, const Glacier::ZVector3& origin, const Glacier::ZVector3& normal);
        bool IsCoverBetween(const Glacier::ZVector3& actor, const Glacier::ZVector3& threat);
        bool IsCoverAwayFromThreat(const Glacier::ZVector3& actor, const Glacier::ZVector3& threat);
        bool IsCoverFlankingThreat(const Glacier::ZVector3& actor, const Glacier::ZVector3& threat, Glacier::ZGEOM* target);
        bool IsCoverFree() const;
        int GetCoverType() const;
        void OccupyCover(Glacier::ZGEOM* owner, Glacier::ZGEOM* threat);
        void ReleaseCover();

        Glacier::ZVector3 m_vPosition;       // 0x04
        Glacier::ZVector3 m_vDirectionA;     // 0x10
        Glacier::ZVector3 m_vDirectionB;     // 0x1C
        Glacier::ZGEOM* m_pOwner;            // 0x28
        Glacier::ZGEOM* m_pThreat;           // 0x2C
        int32_t m_iType;                     // 0x30
    };
    RE_VERIFY_SIZE(ZHM3CoverPoint, 0x34);
    RE_VERIFY_OFFSET(ZHM3CoverPoint, m_vPosition, 0x4);
    RE_VERIFY_OFFSET(ZHM3CoverPoint, m_vDirectionA, 0x10);
    RE_VERIFY_OFFSET(ZHM3CoverPoint, m_vDirectionB, 0x1C);
    RE_VERIFY_OFFSET(ZHM3CoverPoint, m_pOwner, 0x28);
    RE_VERIFY_OFFSET(ZHM3CoverPoint, m_pThreat, 0x2C);
    RE_VERIFY_OFFSET(ZHM3CoverPoint, m_iType, 0x30);
    static_assert(!std::has_virtual_destructor_v<ZHM3CoverPoint>);

    class ZHM3LowCover : public ZHM3CoverPoint
    {
    public:
        ZHM3LowCover();
        void GetShootPosDir(Glacier::sCover& cover, const Glacier::ZVector3* threat, bool alternate) override;
    };
    RE_VERIFY_SIZE(ZHM3LowCover, 0x34);

    class ZHM3CoverCorner : public ZHM3CoverPoint
    {
    public:
        enum eCornerType : int32_t { TYPE_0 = 0, TYPE_1 = 1, TYPE_2 = 2, INVALID = 3 };
        ZHM3CoverCorner();
        void Init(const Glacier::ZVector3& position, const Glacier::ZVector3& directionA, const Glacier::ZVector3& directionB, eCornerType type);
        bool IsCover(const Glacier::ZVector3& threat) override;
        float GetQuality(const Glacier::ZVector3& threat) override;
        void CheckCover() override;
        void GetPissPosDir(Glacier::ZREF actor, Glacier::sCover& cover) override;
        void GetCoverPosDir(Glacier::sCover& cover, const Glacier::ZVector3* threat) override;
        void GetShootPosDir(Glacier::sCover& cover, const Glacier::ZVector3* threat, bool alternate) override;
        void GetIntermediatePos(const Glacier::ZVector3& start, const Glacier::ZVector3& target, float distance, Glacier::ZVector3& result) override;
        eCornerType m_eCornerType;            // 0x34
    };
    RE_VERIFY_SIZE(ZHM3CoverCorner, 0x38);
    RE_VERIFY_OFFSET(ZHM3CoverCorner, m_eCornerType, 0x34);

    class ZHM3CylindricalCover : public ZHM3CoverPoint
    {
    public:
        ZHM3CylindricalCover();
        void Init(const Glacier::ZVector3& position, float radius);
        bool IsCover(const Glacier::ZVector3& threat) override;
        float GetQuality(const Glacier::ZVector3& threat) override;
        void CheckCover() override;
        void GetPissPosDir(Glacier::ZREF actor, Glacier::sCover& cover) override;
        void GetCoverPosDir(Glacier::sCover& cover, const Glacier::ZVector3* threat) override;
        void GetShootPosDir(Glacier::sCover& cover, const Glacier::ZVector3* threat, bool alternate) override;
        void GetIntermediatePos(const Glacier::ZVector3& start, const Glacier::ZVector3& target, float distance, Glacier::ZVector3& result) override;
        void GetCoverPlanes(const Glacier::ZVector3& threat, Glacier::ZVector3 (&points)[2], Glacier::ZVector3 (&normals)[2]);
        bool ShootIntoGround(Glacier::ZVector3& position);
        float m_fRadius;                    // 0x34
    };
    RE_VERIFY_SIZE(ZHM3CylindricalCover, 0x38);
    RE_VERIFY_OFFSET(ZHM3CylindricalCover, m_fRadius, 0x34);
}
