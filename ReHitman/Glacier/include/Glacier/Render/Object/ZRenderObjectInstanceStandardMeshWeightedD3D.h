#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Render/Object/ZRenderObjectInstanceD3D.h>


namespace Glacier
{
    class ZRenderObjectInstanceStandardMeshWeightedD3D : public ZRenderObjectInstanceD3D
    {
    public:
        // vtbl
        void Draw(ZRenderContext* pCtx) override;

        // methods
        using ZRenderObjectInstanceD3D::ZRenderObjectInstanceD3D;
    };
    RE_VERIFY_SIZE(ZRenderObjectInstanceStandardMeshWeightedD3D, 0x18);
}
