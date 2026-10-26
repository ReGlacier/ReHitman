#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class ZDiscoMove : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZDiscoMove);

        ZDiscoMove();
        ~ZDiscoMove() override = default;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;

        void GetXSpeed1(float& value) { value = m_Speeds[0][0]; }
        void SetXSpeed1(const float& value) { m_Speeds[0][0] = value; }
        void GetXSpeed2(float& value) { value = m_Speeds[0][1]; }
        void SetXSpeed2(const float& value) { m_Speeds[0][1] = value; }
        void GetYSpeed1(float& value) { value = m_Speeds[1][0]; }
        void SetYSpeed1(const float& value) { m_Speeds[1][0] = value; }
        void GetYSpeed2(float& value) { value = m_Speeds[1][1]; }
        void SetYSpeed2(const float& value) { m_Speeds[1][1] = value; }
        void GetZSpeed1(float& value) { value = m_Speeds[2][0]; }
        void SetZSpeed1(const float& value) { m_Speeds[2][0] = value; }
        void GetZSpeed2(float& value) { value = m_Speeds[2][1]; }
        void SetZSpeed2(const float& value) { m_Speeds[2][1] = value; }
        void GetXMax(float& value) { value = m_vMax.x; }
        void SetXMax(const float& value) { m_vMax.x = value; }
        void GetYMax(float& value) { value = m_vMax.y; }
        void SetYMax(const float& value) { m_vMax.y = value; }
        void GetZMax(float& value) { value = m_vMax.z; }
        void SetZMax(const float& value) { m_vMax.z = value; }

        float m_Phases[3][3]; // +0x30
        float m_Speeds[3][3]; // +0x54
        ZVector3 m_vMax; // +0x78
        ZVector3 m_vPreviousPos; // +0x84
        ZVector3 m_vBasePos; // +0x90
        bool m_bFollowMovement; // +0x9C
        RE_ADD_PADDING(3);
        ZREF m_rTarget; // +0xA0
    };
    RE_VERIFY_SIZE(ZDiscoMove, 0xA4);
    RE_VERIFY_OFFSET(ZDiscoMove, m_Phases, 0x30);
    RE_VERIFY_OFFSET(ZDiscoMove, m_Speeds, 0x54);
    RE_VERIFY_OFFSET(ZDiscoMove, m_vMax, 0x78);
    RE_VERIFY_OFFSET(ZDiscoMove, m_vPreviousPos, 0x84);
    RE_VERIFY_OFFSET(ZDiscoMove, m_vBasePos, 0x90);
    RE_VERIFY_OFFSET(ZDiscoMove, m_bFollowMovement, 0x9C);
    RE_VERIFY_OFFSET(ZDiscoMove, m_rTarget, 0xA0);
}
