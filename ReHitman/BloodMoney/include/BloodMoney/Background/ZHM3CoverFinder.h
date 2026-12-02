#pragma once

#include <Glacier/Geom/ZGEOM.h>

namespace Hitman
{
    struct STempCover
    {
        enum EType : int32_t { CORNER = 0, CYLINDER = 1, NORMAL = 2, LOW = 3 };
        Glacier::ZVector3 position;
        EType type;
        Glacier::ZVector3 directionA;
        Glacier::ZVector3 directionB;
        union { float radius; int32_t cornerType; } extra;
    };
    RE_VERIFY_SIZE(STempCover, 0x2C);
    RE_VERIFY_OFFSET(STempCover, position, 0x0);
    RE_VERIFY_OFFSET(STempCover, type, 0xC);
    RE_VERIFY_OFFSET(STempCover, directionA, 0x10);
    RE_VERIFY_OFFSET(STempCover, directionB, 0x1C);
    RE_VERIFY_OFFSET(STempCover, extra, 0x28);

    class ZHM3CoverFinder
    {
    public:
        static constexpr int MAX_COVERS = 2048;
        ZHM3CoverFinder();
        int FindCovers();
        void CountCoverTypes(int (&counts)[4]) const;
        int CreateCornerCoverFromMaster(Glacier::ZGEOM* geom, STempCover* out, bool check) const;
        int CreateCornerCover(Glacier::ZGEOM* geom, STempCover* out) const;
        int CreateCylindricalCover(Glacier::ZGEOM* geom, STempCover* out) const;
        int CreateBoxCover(Glacier::ZGEOM* geom, STempCover* out, bool check) const;
        bool ShootIntoGround(Glacier::ZVector3& position) const;
        int CheckCornerCover(const Glacier::ZVector3& position, const Glacier::ZVector3& directionA, const Glacier::ZVector3& directionB, bool check) const;
        void CalculateCheckDirections(Glacier::ZVector3 (&directions)[4], const Glacier::ZMat3x3& matrix, const Glacier::ZVector3& size, const Glacier::ZVector3& up) const;

        STempCover m_Covers[MAX_COVERS];
        int32_t m_iCount;
    };
    RE_VERIFY_SIZE(ZHM3CoverFinder, 0x16004);
    RE_VERIFY_OFFSET(ZHM3CoverFinder, m_iCount, 0x16000);
}
