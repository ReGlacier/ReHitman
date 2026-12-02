#include <BloodMoney/Engine/ZHM3LevelCamAngles.h>

#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelCamAngles::GetProperties() const
    {
        return Info;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
#       define CAM_ANGLE_BOOL_PROPERTY(Name, Next, Member) \
            static Glacier::RTP::ZDataProperty<bool> Name{ \
                .m_Node = {.m_Next = Next, .m_Name = #Member, .m_Filter = 1}, \
                .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool, \
                .m_Offset = CLASS_PROPERTY(ZHM3LevelCamAngles, Member)}

#       define CAM_ANGLE_FLOAT_PROPERTY(Name, Next, Member) \
            static Glacier::RTP::ZDataProperty<float> Name{ \
                .m_Node = {.m_Next = Next, .m_Name = #Member, .m_Filter = 1}, \
                .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float, \
                .m_Offset = CLASS_PROPERTY(ZHM3LevelCamAngles, Member)}

        CAM_ANGLE_FLOAT_PROPERTY(M13Yaw, nullptr, m_fM13Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M13Pitch, M13Yaw, m_fM13Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M13AngleSet, M13Pitch, m_bM13AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M12Yaw, M13AngleSet, m_fM12Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M12Pitch, M12Yaw, m_fM12Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M12AngleSet, M12Pitch, m_bM12AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M11Yaw, M12AngleSet, m_fM11Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M11Pitch, M11Yaw, m_fM11Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M11AngleSet, M11Pitch, m_bM11AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M10Yaw, M11AngleSet, m_fM10Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M10Pitch, M10Yaw, m_fM10Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M10AngleSet, M10Pitch, m_bM10AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M09Yaw, M10AngleSet, m_fM09Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M09Pitch, M09Yaw, m_fM09Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M09AngleSet, M09Pitch, m_bM09AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M08Yaw, M09AngleSet, m_fM08Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M08Pitch, M08Yaw, m_fM08Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M08AngleSet, M08Pitch, m_bM08AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M06Yaw, M08AngleSet, m_fM06Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M06Pitch, M06Yaw, m_fM06Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M06AngleSet, M06Pitch, m_bM06AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M05Yaw, M06AngleSet, m_fM05Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M05Pitch, M05Yaw, m_fM05Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M05AngleSet, M05Pitch, m_bM05AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M04Yaw, M05AngleSet, m_fM04Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M04Pitch, M04Yaw, m_fM04Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M04AngleSet, M04Pitch, m_bM04AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M03Yaw, M04AngleSet, m_fM03Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M03Pitch, M03Yaw, m_fM03Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M03AngleSet, M03Pitch, m_bM03AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M02Yaw, M03AngleSet, m_fM02Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M02Pitch, M02Yaw, m_fM02Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M02AngleSet, M02Pitch, m_bM02AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M01Yaw, M02AngleSet, m_fM01Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M01Pitch, M01Yaw, m_fM01Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M01AngleSet, M01Pitch, m_bM01AngleSet);
        CAM_ANGLE_FLOAT_PROPERTY(M00Yaw, M01AngleSet, m_fM00Yaw);
        CAM_ANGLE_FLOAT_PROPERTY(M00Pitch, M00Yaw, m_fM00Pitch);
        CAM_ANGLE_BOOL_PROPERTY(M00AngleSet, M00Pitch, m_bM00AngleSet);

#       undef CAM_ANGLE_FLOAT_PROPERTY
#       undef CAM_ANGLE_BOOL_PROPERTY
    }

    DEFINE_ROUT_CLASS(
        ZHM3LevelCamAngles,
        ZGEOM,
        ZHM3LevelCamAngles,
        32,
        0,
        0x00810344,
        cProperties::M00AngleSet,
        Glacier::ZEventBase
    );
#   pragma endregion
}
