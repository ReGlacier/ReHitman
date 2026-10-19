#include <Glacier/Geom/ZPICOBJ.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZUniAssert.h>


namespace Glacier
{
    ZPICOBJ::ZPICOBJ(const char* name, ZBaseGeom* baseGeom)
        : ZSTDOBJ(name, baseGeom)
        , m_vScale(1.f, 1.f, 1.f)
        , m_fOverrideSize{}
        , m_bKeepInRam(false)
        , m_bCreateTexture(true)
        , m_bNibbleEnabled(false)
        , m_lNrColors(0xFFFFFF)
        , m_prtMemPic(nullptr)
    {
    }

    int ZPICOBJ::ReadPixel(const float*, int*)
    {
        // PC 0x5BD050 is a shared zero-return body (xor eax, eax; ret 8).
        return 0;
    }

    int ZPICOBJ::ReadGlobalPixel(const float* position, int* auxiliary)
    {
        ZVector3 local(position);
        GetLocalPoint(local);
        const auto& size = m_baseGeom->m_vSize;
        local.x = (local.x + size.x) / (size.x + size.x);
        local.y = (local.y + size.y) / (size.y + size.y);
        return ReadPixel(local.Get(), auxiliary);
    }

    void ZPICOBJ::SetDrawScale(const float* scale)
    {
        m_vScale = ZVector3(scale);
    }

    uint32_t ZPICOBJ::InterpolateColor32(uint32_t first, uint32_t second, float fraction)
    {
        const auto interpolate = [first, second, fraction](unsigned shift)
        {
            const int from = (first >> shift) & 0xFFu;
            const int to = (second >> shift) & 0xFFu;
            return static_cast<uint32_t>(static_cast<int64_t>(
                static_cast<double>(to - from) * fraction + static_cast<double>(from)));
        };

        // Native packing does not mask interpolated channels, including extrapolation.
        return interpolate(0) | (interpolate(8) << 8)
            | (interpolate(16) << 16) | (interpolate(24) << 24);
    }

    int ZPICOBJ::GetSysMemPixInterpolated(const float* position, int mipLevel, int* auxiliary)
    {
        // Entry zero is the palette; each following entry starts with two signed shorts.
        auto* image = reinterpret_cast<int16_t*>(m_prtMemPic->GetRefNr(mipLevel + 1));
        const int width = image[0];
        const int height = image[1];
        float pixelX = static_cast<float>(static_cast<double>(width) * position[0]);
        float pixelY = static_cast<float>(static_cast<double>(height) * position[1]);
        int x = static_cast<int>(pixelX);
        int y = static_cast<int>(pixelY);
        if (x >= width || y >= height || x < 0 || y < 0)
            return 0;

        pixelX = static_cast<float>(pixelX - static_cast<double>(x));
        pixelY = static_cast<float>(pixelY - static_cast<double>(y));
        // Preserve the native last-cell adjustment without recomputing the fractions.
        if (x + 1 >= width)
            x = width - 2;
        if (y + 1 >= height)
            y = height - 2;

        if (m_lNrColors <= 255)
        {
            auto* palette = reinterpret_cast<uint32_t*>(m_prtMemPic->GetRefNr(0));
            uint8_t topLeft, topRight, bottomLeft, bottomRight;
            ReadIndex4(reinterpret_cast<uint8_t*>(image + 2), x, y, width,
                &topLeft, &topRight, &bottomLeft, &bottomRight);
            const auto colorTopLeft = palette[topLeft];
            const auto colorTopRight = palette[topRight];
            const auto colorBottomLeft = palette[bottomLeft];
            const auto colorBottomRight = palette[bottomRight];
            const auto top = InterpolateColor32(colorTopLeft, colorTopRight, pixelX);
            const auto bottom = InterpolateColor32(colorBottomLeft, colorBottomRight, pixelX);
            const auto color = InterpolateColor32(top, bottom, pixelY);
            if (auxiliary)
            {
                auxiliary[0] = static_cast<int>(color);
                // PC uses palette byte offset 48, indexed by each original index >> 2.
                const auto auxiliaryTopLeft = palette[12 + (topLeft >> 2)];
                const auto auxiliaryTopRight = palette[12 + (topRight >> 2)];
                const auto auxiliaryBottomLeft = palette[12 + (bottomLeft >> 2)];
                const auto auxiliaryBottomRight = palette[12 + (bottomRight >> 2)];
                const auto auxiliaryTop = InterpolateColor32(auxiliaryTopLeft, auxiliaryTopRight, pixelX);
                const auto auxiliaryBottom = InterpolateColor32(auxiliaryBottomLeft, auxiliaryBottomRight, pixelX);
                auxiliary[1] = static_cast<int>(InterpolateColor32(auxiliaryTop, auxiliaryBottom, pixelY));
            }
            return static_cast<int>(color);
        }

        ZASSERT(auxiliary == nullptr);
        const auto* pixels = reinterpret_cast<const uint32_t*>(image + 2) + x + y * width;
        const auto topLeft = pixels[0];
        const auto topRight = pixels[1];
        const auto bottomLeft = pixels[width];
        const auto bottomRight = pixels[width + 1];
        const auto top = InterpolateColor32(topLeft, topRight, pixelX);
        const auto bottom = InterpolateColor32(bottomLeft, bottomRight, pixelX);
        return static_cast<int>(InterpolateColor32(top, bottom, pixelY));
    }

    void ZPICOBJ::ReadIndex4(uint8_t* pixels, int x, int y, int width,
        uint8_t* topLeft, uint8_t* topRight, uint8_t* bottomLeft, uint8_t* bottomRight)
    {
        if (m_bNibbleEnabled)
        {
            const int stride = width >> 1;
            const auto* pixel = pixels + (x >> 1) + stride * y;
            if (x & 1)
            {
                *topLeft = pixel[0] & 0xF;
                *topRight = pixel[1] >> 4;
                *bottomLeft = pixel[stride] & 0xF;
                *bottomRight = pixel[stride + 1] >> 4;
            }
            else
            {
                *topLeft = pixel[0] >> 4;
                *topRight = pixel[0] & 0xF;
                *bottomLeft = pixel[stride] >> 4;
                *bottomRight = pixel[stride] & 0xF;
            }
        }
        else
        {
            const auto* pixel = pixels + x + width * y;
            *topLeft = pixel[0];
            *topRight = pixel[1];
            *bottomLeft = pixel[width];
            *bottomRight = pixel[width + 1];
        }
    }
}
