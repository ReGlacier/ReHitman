#include <SI/SI_Math.h>
#include <cmath>
#include <numbers>


namespace Glacier
{
    void Math__Vset(v3& result, float x, float y, float z)
    {
        result = { x, y, z };
    }

    void Math__Vcpy(v3& result, v3 source)
    {
        // PC ScriptInterfaces[690/691] alias the same three-component write body.
        result = source;
    }

    void Math__Vscalar(v3& result, v3 source, float scalar)
    {
        vmuls(result, source, scalar);
    }

    void Math__Vaddscalar(v3& result, v3 first, v3 second, float scalar)
    {
        result.x = static_cast<float>(static_cast<double>(second.x) * scalar + first.x);
        result.y = static_cast<float>(static_cast<double>(second.y) * scalar + first.y);
        result.z = static_cast<float>(static_cast<double>(second.z) * scalar + first.z);
    }

    float Math__Vdist(v3 first, v3 second)
    {
        v3 difference;
        vsub(difference, first, second);
        return Math__Vlen(difference);
    }

    void Math__Vsub(v3& result, v3 first, v3 second)
    {
        vsub(result, first, second);
    }

    void Math__Vadd(v3& result, v3 first, v3 second)
    {
        vadd(result, first, second);
    }

    void Math__Vneg(v3& result)
    {
        vneg(result);
    }

    void Math__Vreset(v3& result)
    {
        vreset(result);
    }

    float Math__Vdot(v3 first, v3 second)
    {
        return static_cast<float>(static_cast<double>(second.z) * first.z
            + static_cast<double>(second.y) * first.y
            + static_cast<double>(second.x) * first.x);
    }

    float Math__Vlen(v3 value)
    {
        return static_cast<float>(std::sqrt(static_cast<double>(value.z) * value.z
            + static_cast<double>(value.y) * value.y
            + static_cast<double>(value.x) * value.x));
    }

    void Math__Vnorm(v3& value)
    {
        // PC 0x4280A0 tests the components, not a length rounded to float.
        // Keep signed zero unchanged and avoid underflow/overflow in the squared length.
        if (value.x == 0.0f && value.y == 0.0f && value.z == 0.0f)
            return;

        const double length = std::sqrt(static_cast<double>(value.x) * value.x
            + static_cast<double>(value.y) * value.y
            + static_cast<double>(value.z) * value.z);
        const double inverseLength = 1.0 / length;
        value.x = static_cast<float>(value.x * inverseLength);
        value.y = static_cast<float>(value.y * inverseLength);
        value.z = static_cast<float>(value.z * inverseLength);
    }

    void Math__Vpul(v3& result, v3 first, v3 second, float factor)
    {
        result.x = static_cast<float>((static_cast<double>(second.x) - first.x) * factor + first.x);
        result.y = static_cast<float>((static_cast<double>(second.y) - first.y) * factor + first.y);
        result.z = static_cast<float>((static_cast<double>(second.z) - first.z) * factor + first.z);
    }

    float Math__Sqrtf(float value)
    {
        return static_cast<float>(std::sqrt(static_cast<double>(value)));
    }

    void Math__Vrot(v3& result, v3 rotation)
    {
        constexpr float DEG2RAD = std::numbers::pi_v<float> / 180.0f;

        vscalar(rotation, DEG2RAD);

        // PC vrot (0x437080) rounds sin/cos Y and the rotated X component to float,
        // but retains the other intermediates until writing the final components.
        const double sinX = std::sin(static_cast<double>(rotation.x));
        const double cosX = std::cos(static_cast<double>(rotation.x));
        const float sinY = static_cast<float>(std::sin(static_cast<double>(rotation.y)));
        const float cosY = static_cast<float>(std::cos(static_cast<double>(rotation.y)));
        const double sinZ = std::sin(static_cast<double>(rotation.z));
        const double cosZ = std::cos(static_cast<double>(rotation.z));

        const double x = result.x;
        result.x = static_cast<float>(cosZ * x - sinZ * result.y);
        const double y = cosZ * result.y + x * sinZ;
        result.y = static_cast<float>(y * cosX - sinX * result.z);
        const double z = cosX * result.z + y * sinX;
        result.z = static_cast<float>(z * cosY - static_cast<double>(sinY) * result.x);
        result.x = static_cast<float>(z * sinY + static_cast<double>(cosY) * result.x);
    }
}
