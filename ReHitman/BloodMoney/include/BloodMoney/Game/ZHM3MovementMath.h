#pragma once
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman::MovementMath
{
    // PC 0x437DF0 / 0x4380F0; same operations used by the window movement.
    inline void InterpolateDirection(Glacier::ZVector3& result, const Glacier::ZVector3& from,
        const Glacier::ZVector3& to, float factor)
    {
        auto source = from;
        float sourceLength = source.Length();
        if (sourceLength < 0.0000099999997f) { source = {1.0f, 0.0f, 0.0f}; sourceLength = 1.0f; }
        const float targetLength = to.Length();
        Glacier::ZMat3x3 basis;
        Glacier::vnorm(basis.Row(2), to);
        Glacier::vnorm(source);
        Glacier::vcross(basis.Row(1), source, basis.Row(2));
        if (basis.Row(1).Length() < 0.001f)
        {
            const Glacier::ZVector3 axis = basis.Row(2).y < 0.1f
                ? Glacier::ZVector3(1.0f, 0.0f, 0.0f) : Glacier::ZVector3(0.0f, 1.0f, 0.0f);
            Glacier::vcross(basis.Row(1), axis, basis.Row(2));
        }
        Glacier::vcross(basis.Row(0), basis.Row(1), basis.Row(2));
        Glacier::vnorm(basis.Row(1));
        Glacier::vnorm(basis.Row(0));
        Glacier::ZVector3 local;
        Glacier::vmtmul(local, source, basis);
        float angle = Glacier::GetAngle(local.x, local.z);
        if (angle < 0.0f) angle += 6.2831855f;
        if (angle > 3.1415927f) angle -= 6.2831855f;
        const Glacier::ZVector3 rotation(0.0f, angle * factor, 0.0f);
        Glacier::vrot(local, rotation);
        Glacier::vmmul(result, local, basis);
        Glacier::vscalar(result, (targetLength - sourceLength) * factor + sourceLength);
    }
    inline void InterpolateMatrix(Glacier::ZMat3x3& result, const Glacier::ZMat3x3& from,
        const Glacier::ZMat3x3& to, float factor)
    {
        if (factor < 0.00012207031f) { result = from; return; }
        if (factor > 0.99987793f) { result = to; return; }
        if (Glacier::vdot(from.Row(0), to.Row(0)) <= 0.0f || Glacier::vdot(from.Row(1), to.Row(1)) <= 0.0f)
        {
            InterpolateDirection(result.Row(0), from.Row(0), to.Row(0), factor);
            if (Glacier::vnorm(result.Row(0)) >= 0.00012207031f)
            {
                Glacier::vpul(result.Row(1), from.Row(1), to.Row(1), factor);
                if (Glacier::vnorm(result.Row(1)) >= 0.00012207031f)
                {
                    Glacier::vcross(result.Row(2), result.Row(1), result.Row(0));
                    if (Glacier::vnorm(result.Row(2)) >= 0.00012207031f)
                    { Glacier::vcross(result.Row(1), result.Row(0), result.Row(2)); return; }
                }
            }
            result = from;
        }
        else
        {
            Glacier::vpul(result.Row(0), from.Row(0), to.Row(0), factor);
            Glacier::vpul(result.Row(1), from.Row(1), to.Row(1), factor);
            Glacier::vcross(result.Row(2), result.Row(1), result.Row(0));
            Glacier::vnorm(result.Row(2));
            Glacier::vnorm(result.Row(1));
            Glacier::vcross(result.Row(0), result.Row(2), result.Row(1));
        }
    }
}
