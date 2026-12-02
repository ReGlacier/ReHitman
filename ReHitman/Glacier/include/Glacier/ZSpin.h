#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/PropertyTypes.h>

namespace Glacier
{
    class ZSpin : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZSpin, ZGEOM, Spin, 32, 0);

        ZSpin();
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;
        virtual void ConstrainMatrix(ZMat3x3& matrix);

        void GetStartSpinning(bool& value);
        void SetStartSpinning(const bool& value);

        ZMSGID m_msgStartAnimation;
        ZMSGID m_msgStopAnimation;
        float m_vRotation[3];
        bool m_bStopping;
        bool m_bStarting;
        bool m_bStarted;
        RE_ADD_PADDING(1);
        TIMETYPE m_tTransition;
        float m_AxisProjection[3];
        float m_PerpendicularLength[3];
        float m_Axis[3];
    };

    RE_VERIFY_SIZE(ZSpin, 0x6C);
    RE_VERIFY_OFFSET(ZSpin, m_msgStartAnimation, 0x30);
    RE_VERIFY_OFFSET(ZSpin, m_msgStopAnimation, 0x32);
    RE_VERIFY_OFFSET(ZSpin, m_vRotation, 0x34);
    RE_VERIFY_OFFSET(ZSpin, m_bStopping, 0x40);
    RE_VERIFY_OFFSET(ZSpin, m_bStarting, 0x41);
    RE_VERIFY_OFFSET(ZSpin, m_bStarted, 0x42);
    RE_VERIFY_OFFSET(ZSpin, m_tTransition, 0x44);
    RE_VERIFY_OFFSET(ZSpin, m_AxisProjection, 0x48);
    RE_VERIFY_OFFSET(ZSpin, m_PerpendicularLength, 0x54);
    RE_VERIFY_OFFSET(ZSpin, m_Axis, 0x60);
}
