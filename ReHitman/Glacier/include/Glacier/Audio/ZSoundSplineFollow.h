#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/SSplineMover.h>

namespace Glacier
{
    class ZEditorSpline;
    class ZSNDOBJ;

    class ZSoundSplineFollow : public CBaseEvent<ZSNDOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZSoundSplineFollow);

        enum eType : int32_t
        {
            LOOPING = 0,
            PINGPONG = 1,
            RANDOM = 2,
            RANDOM_AND_MOVE = 3
        };

        ZSoundSplineFollow();
        ~ZSoundSplineFollow() override = default;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void PostInit() override;
        void PostInit2() override;
        void FrameUpdate() override;

        SSplineMover m_Mover;        // +0x30
        float m_fPositionSpacing;    // +0x78
        bool m_bRandomizePosition;   // +0x7C
        RE_ADD_PADDING(3);
        uint32_t m_lLengthSteps;     // +0x80: number of successful 100-unit steps
        ZREF m_rSpline;             // +0x84
        eType m_eType;               // +0x88
        float m_fSpeed;              // +0x8C
        int32_t m_iPositions;        // +0x90
        bool m_bWhilePlaying;       // +0x94
        RE_ADD_PADDING(3);

    private:
        void ApplyPosition(ZEditorSpline* spline);
        void MoveAlongSpline(ZEditorSpline* spline);
        void RandomizePosition(ZEditorSpline* spline);
    };
    RE_VERIFY_SIZE(ZSoundSplineFollow, 0x98);
    RE_VERIFY_OFFSET(ZSoundSplineFollow, m_Mover, 0x30);
    RE_VERIFY_OFFSET(ZSoundSplineFollow, m_fPositionSpacing, 0x78);
    RE_VERIFY_OFFSET(ZSoundSplineFollow, m_bRandomizePosition, 0x7C);
    RE_VERIFY_OFFSET(ZSoundSplineFollow, m_lLengthSteps, 0x80);
    RE_VERIFY_OFFSET(ZSoundSplineFollow, m_rSpline, 0x84);
    RE_VERIFY_OFFSET(ZSoundSplineFollow, m_eType, 0x88);
    RE_VERIFY_OFFSET(ZSoundSplineFollow, m_fSpeed, 0x8C);
    RE_VERIFY_OFFSET(ZSoundSplineFollow, m_iPositions, 0x90);
    RE_VERIFY_OFFSET(ZSoundSplineFollow, m_bWhilePlaying, 0x94);
}
