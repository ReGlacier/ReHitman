#include <Glacier/Vehicle/ZCar.h>
#include <Glacier/Geom/ZGROUP.h>

namespace Glacier
{
    // PC 0x594770; no move-model or path reset is performed.
    void ZCar::SetCarPosDir(const float* position, const float* direction)
    {
        ZVector3 forward(-direction[0], -direction[1], -direction[2]);
        ZMat3x3 matrix;
        createmat(matrix, forward, nullptr);
        BaseGeom()->ParentGroup()->SetRootTM(matrix, ZVector3(position));
    }
}
