#pragma once

#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ReGlacier.h>

namespace Hitman
{

    class ZOpeningBase
    {
    public:
        static constexpr uint16_t IllegalExitIndex = 0xFFFF;

        ZOpeningBase();
        virtual ~ZOpeningBase() = default;

        virtual void FindReferenceNormal();
        virtual void FindRootNormal();
        virtual void FindGates();
        virtual Glacier::ZGEOM& GetBaseGeom() = 0;
        virtual void AdjustOpenness(float openness, float attenuation);
        virtual void Init();
        virtual void Init2();

        float* GetRefNormal();

    protected:
        uint16_t m_ExitIndex;
        bool m_bNotifyGate;
        uint8_t m_nReferenceAxis;
        Glacier::ZVector3 m_vRootNormal;
    };

    RE_VERIFY_SIZE(ZOpeningBase, 0x14);
}
