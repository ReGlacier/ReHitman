#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman
{
    class ZHM3LevelCamAngles : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZHM3LevelCamAngles, ZGEOM, ZHM3LevelCamAngles, 32, 0);

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;

        bool m_bM00AngleSet;
        RE_ADD_PADDING(3);
        float m_fM00Pitch;
        float m_fM00Yaw;
        bool m_bM01AngleSet;
        RE_ADD_PADDING(3);
        float m_fM01Pitch;
        float m_fM01Yaw;
        bool m_bM02AngleSet;
        RE_ADD_PADDING(3);
        float m_fM02Pitch;
        float m_fM02Yaw;
        bool m_bM03AngleSet;
        RE_ADD_PADDING(3);
        float m_fM03Pitch;
        float m_fM03Yaw;
        bool m_bM04AngleSet;
        RE_ADD_PADDING(3);
        float m_fM04Pitch;
        float m_fM04Yaw;
        bool m_bM05AngleSet;
        RE_ADD_PADDING(3);
        float m_fM05Pitch;
        float m_fM05Yaw;
        bool m_bM06AngleSet;
        RE_ADD_PADDING(3);
        float m_fM06Pitch;
        float m_fM06Yaw;
        bool m_bM08AngleSet;
        RE_ADD_PADDING(3);
        float m_fM08Pitch;
        float m_fM08Yaw;
        bool m_bM09AngleSet;
        RE_ADD_PADDING(3);
        float m_fM09Pitch;
        float m_fM09Yaw;
        bool m_bM10AngleSet;
        RE_ADD_PADDING(3);
        float m_fM10Pitch;
        float m_fM10Yaw;
        bool m_bM11AngleSet;
        RE_ADD_PADDING(3);
        float m_fM11Pitch;
        float m_fM11Yaw;
        bool m_bM12AngleSet;
        RE_ADD_PADDING(3);
        float m_fM12Pitch;
        float m_fM12Yaw;
        bool m_bM13AngleSet;
        RE_ADD_PADDING(3);
        float m_fM13Pitch;
        float m_fM13Yaw;
    };

    RE_VERIFY_SIZE(ZHM3LevelCamAngles, 0xCC);
    RE_VERIFY_OFFSET(ZHM3LevelCamAngles, m_bM00AngleSet, 0x30);
    RE_VERIFY_OFFSET(ZHM3LevelCamAngles, m_fM00Pitch, 0x34);
    RE_VERIFY_OFFSET(ZHM3LevelCamAngles, m_fM00Yaw, 0x38);
    RE_VERIFY_OFFSET(ZHM3LevelCamAngles, m_bM06AngleSet, 0x78);
    RE_VERIFY_OFFSET(ZHM3LevelCamAngles, m_bM08AngleSet, 0x84);
    RE_VERIFY_OFFSET(ZHM3LevelCamAngles, m_bM13AngleSet, 0xC0);
    RE_VERIFY_OFFSET(ZHM3LevelCamAngles, m_fM13Pitch, 0xC4);
    RE_VERIFY_OFFSET(ZHM3LevelCamAngles, m_fM13Yaw, 0xC8);
}
