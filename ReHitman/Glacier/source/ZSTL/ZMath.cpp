#include <Glacier/ZSTL/ZMath.h>

#include <Glacier/System/ZSysInterface.h>


namespace Glacier
{
    void vangularpul(float* result, const float* from, const float* to, float angularFactor, float lengthFactor)
    {
        // VERIFIED WITH PC AT 0x437DF0
        static ZVector3 vector; // PC vec at 0x8208F0; all references belong to this helper.
        ZVector3 source(from);
        const double length = std::sqrt(static_cast<double>(source.y) * source.y +
            static_cast<double>(source.z) * source.z + static_cast<double>(source.x) * source.x);
        float sourceLength = static_cast<float>(length);
        if (length < static_cast<double>(0.0000099999997f))
        {
            source = ZVector3(1.0f, 0.0f, 0.0f);
            sourceLength = 1.0f;
        }
        const float targetLength = static_cast<float>(std::sqrt(static_cast<double>(to[0]) * to[0] +
            static_cast<double>(to[1]) * to[1] + static_cast<double>(to[2]) * to[2]));
        ZMat3x3 basis;
        vnorm(basis.XAxis(), to);
        ZVector3 direction;
        vnorm(direction, source);
        vcross(basis.YAxis(), direction, basis.XAxis());
        const ZVector3& cross = basis.YAxis();
        if (std::sqrt(static_cast<double>(cross.x) * cross.x + static_cast<double>(cross.y) * cross.y +
            static_cast<double>(cross.z) * cross.z) < static_cast<double>(0.001f))
        {
            ZVector3 up(0.0f, 1.0f, 0.0f);
            if ((static_cast<double>(basis.XAxis().x) + basis.XAxis().z) * 0.0 + basis.XAxis().y <
                static_cast<double>(0.1f))
            {
                up = ZVector3(1.0f, 0.0f, 0.0f);
            }
            vcross(basis.YAxis(), up, basis.XAxis());
        }
        vcross(basis.ZAxis(), basis.YAxis(), basis.XAxis());
        vnorm(basis.YAxis());
        vnorm(basis.ZAxis());
        vmtmul(vector, direction, basis.data);
        double angle = GetAngle(vector.x, vector.z);
        if (angle < 0.0)
            angle += static_cast<double>(6.2831855f);
        if (angle > static_cast<double>(3.1415927f))
            angle -= static_cast<double>(6.2831855f);
        const ZVector3 rotation(0.0f, static_cast<float>(angle * angularFactor), 0.0f);
        vrot(vector, rotation);
        vmmul(result, vector, basis.data);
        const double scale = (static_cast<double>(targetLength) - sourceLength) * lengthFactor + sourceLength;
        result[0] = static_cast<float>(scale * result[0]);
        result[1] = static_cast<float>(scale * result[1]);
        result[2] = static_cast<float>(scale * result[2]);
    }

    void mtblend(ZMat3x3& result, const ZMat3x3& from, const ZMat3x3& to, float factor)
    {
        // VERIFIED WITH PC AT 0x4380F0
        if (!(factor >= 0.00012207031f))
        {
            std::memmove(result.data, from.data, sizeof(result.data));
            return;
        }
        if (!(factor <= 0.99987793f))
        {
            std::memmove(result.data, to.data, sizeof(result.data));
            return;
        }
        const double forwardDot = static_cast<double>(from.ZAxis().z) * to.ZAxis().z +
            static_cast<double>(from.ZAxis().y) * to.ZAxis().y + static_cast<double>(from.ZAxis().x) * to.ZAxis().x;
        if (!(forwardDot > 0.0) || !(static_cast<double>(to.YAxis().z) * from.YAxis().z +
            static_cast<double>(to.YAxis().y) * from.YAxis().y + static_cast<double>(to.YAxis().x) * from.YAxis().x > 0.0))
        {
            vangularpul(result.ZAxis(), from.ZAxis(), to.ZAxis(), factor, factor);
            if (vnorm(result.ZAxis()) >= 0.00012207031f)
            {
                vpul(result.YAxis(), from.YAxis(), to.YAxis(), factor);
                if (vnorm(result.YAxis()) >= 0.00012207031f)
                {
                    vcross(result.XAxis(), result.YAxis(), result.ZAxis());
                    if (vnorm(result.XAxis()) >= 0.00012207031f)
                    {
                        vcross(result.YAxis(), result.ZAxis(), result.XAxis());
                        return;
                    }
                }
            }
            std::memmove(result.data, from.data, sizeof(result.data));
            return;
        }
        vpul(result.ZAxis(), from.ZAxis(), to.ZAxis(), factor);
        vpul(result.YAxis(), from.YAxis(), to.YAxis(), factor);
        vcross(result.XAxis(), result.YAxis(), result.ZAxis());
        vnorm(result.XAxis());
        vnorm(result.YAxis());
        vcross(result.ZAxis(), result.XAxis(), result.YAxis());
    }

    // engine/zstdlib/zmath.cpp. PC: Engine__Randomrange (0x59DA80).
    // The PC build uses the exclusive upper bound form `FRand() * (iMax - iMin) + iMin`.
    int RandomRange(int iMin, int iMax)
    {
        return static_cast<int>(
            g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) * static_cast<double>(iMax - iMin)
            + static_cast<double>(iMin));
    }
}
