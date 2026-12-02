#include <Glacier/ZSpin.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>

namespace Glacier
{
    namespace
    {
        // PC vsetlen (0x436A10) retains the norm and scale in x87 registers.
        void SetSpinVectorLength(float* vector, float length)
        {
            const double norm = std::sqrt(static_cast<double>(vector[0]) * vector[0]
                + static_cast<double>(vector[1]) * vector[1]
                + static_cast<double>(vector[2]) * vector[2]);
            if (norm != 0.0)
            {
                const double scale = length / norm;
                for (int i = 0; i < 3; ++i)
                    vector[i] = static_cast<float>(scale * vector[i]);
            }
        }
    }

    namespace SpinProperties
    {
        static RTP::ZVirtualProperty<bool> StartSpinning{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZSpin::GetStartSpinning,
            .m_Set = &ZSpin::SetStartSpinning};
        static RTP::ZDataProperty<TIMETYPE> TransitionTime{
            .m_Node = {.m_Next = StartSpinning, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_TIMETYPE,
            .m_Offset = CLASS_PROPERTY(ZSpin, m_tTransition)};
        static RTP::ZDataProperty<bool> Started{
            .m_Node = {.m_Next = TransitionTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSpin, m_bStarted)};
        static RTP::ZDataProperty<bool> Starting{
            .m_Node = {.m_Next = Started, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSpin, m_bStarting)};
        static RTP::ZDataProperty<bool> Stopping{
            .m_Node = {.m_Next = Starting, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSpin, m_bStopping)};
        static RTP::ZDataProperty<float[3]> Rotation{
            .m_Node = {.m_Next = Stopping, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float_3,
            .m_Offset = CLASS_PROPERTY(ZSpin, m_vRotation)};
    }

    // PC factory 0x53B630 initializes only the transition time after the base constructor.
    ZSpin::ZSpin()
        : m_tTransition()
    {
    }

    const RTP::ZPropertyInfo& ZSpin::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x53B5F0
        return Info;
    }

    void ZSpin::GetStartSpinning(bool&)
    {
        // VERIFIED WITH PC AT 0x6F7550
    }

    void ZSpin::SetStartSpinning(const bool& value)
    {
        // VERIFIED WITH PC AT 0x53AE70
        if (!value)
            DeactivateFrameUpdate();
    }

    void ZSpin::Init()
    {
        // PC 0x53B080.
        vscalar(m_vRotation, 0.017453292f);
        ZASSERT(m_pBaseGeom);
        ZMat3x3 matrix;
        m_pBaseGeom->GetMatrix(matrix.data);
        vmmul(m_vRotation, m_vRotation, matrix.data);
        m_bStopping = false;
        m_bStarting = false;
        m_bStarted = false;
        m_msgStartAnimation = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "MSG_StartAnimation", 0, __FILE__, __LINE__);
        m_msgStopAnimation = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "MSG_StopAnimation", 0, __FILE__, __LINE__);
        for (int i = 0; i < 3; ++i)
            m_Axis[i] = m_vRotation[i];
        SetSpinVectorLength(m_Axis, 1.0f);
        for (int i = 0; i < 3; ++i)
        {
            const float* row = matrix.data + 6 - i * 3;
            m_AxisProjection[i] = static_cast<float>(static_cast<double>(row[1]) * m_Axis[1]
                + static_cast<double>(row[2]) * m_Axis[2]
                + static_cast<double>(row[0]) * m_Axis[0]);
        }
        for (int i = 0; i < 3; ++i)
        {
            const double projection = m_AxisProjection[i];
            m_PerpendicularLength[i] = std::fabs(projection) >= 1.0
                ? 0.0f : static_cast<float>(std::sqrt(1.0 - projection * projection));
        }
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->CreateExData();
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->m_pExData->_lControl |= ZCEXMOVINGOBJ;
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->CameraMessages(true);
    }

    void ZSpin::FrameUpdate()
    {
        // PC 0x53B200: expiry still performs this frame's rotation.
        const float frameScale = g_pSysInterface->DeltaFrameTime * 60.0f;
        const int32_t elapsed = static_cast<int32_t>(
            static_cast<uint32_t>(g_pSysInterface->FrameTime.secs)
            - static_cast<uint32_t>(m_tTransition.secs));
        if (m_bStopping)
        {
            if (elapsed > 2048)
            {
                m_bStopping = false;
                DeactivateFrameUpdate();
            }
        }
        else if (m_bStarting && elapsed > 1024)
        {
            m_bStarting = false;
        }
        float rotation[3];
        vscalar(rotation, m_vRotation, frameScale);
        ZASSERT(m_pBaseGeom);
        ZMat3x3 matrix;
        m_pBaseGeom->GetMatrix(matrix.data);
        vrot(matrix.data + 6, rotation);
        vrot(matrix.data + 3, rotation);
        vrot(matrix.data, rotation);
        ConstrainMatrix(matrix);
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->SetMat(matrix);
    }

    int ZSpin::Command(ZMSGID command, ZDATA)
    {
        // PC 0x53B2C0.
        if (command == 0x806)
        {
            ActivateFrameUpdate(false);
            return 0;
        }
        if (command == 0x805)
        {
            DeactivateFrameUpdate();
            return 0;
        }
        if (command == m_msgStartAnimation)
        {
            if (!m_bStarting && !m_bStarted)
            {
                m_tTransition = g_pSysInterface->FrameTime;
                m_bStarting = true;
                m_bStarted = true;
            }
            if ((m_pBaseGeom->BaseGeom()->m_lControl & 0x1000) != 0)
                ActivateFrameUpdate(false);
        }
        else if (command == m_msgStopAnimation)
        {
            m_bStopping = true;
            m_bStarting = false;
            m_bStarted = false;
            m_tTransition = g_pSysInterface->FrameTime;
        }
        return 0;
    }

    void ZSpin::ConstrainMatrix(ZMat3x3& matrix)
    {
        // PC 0x53AE90. Preserve the native length divisor, not a Gram-Schmidt projection.
        for (int i = 0; i < 3; ++i)
        {
            float parallel[3];
            vscalar(parallel, m_Axis, m_AxisProjection[i]);
            float* row = matrix.data + 6 - i * 3;
            float residual[3];
            vsub(residual, row, parallel);
            const double length = std::sqrt(static_cast<double>(residual[2]) * residual[2]
                + static_cast<double>(residual[1]) * residual[1]
                + static_cast<double>(residual[0]) * residual[0]);
            if (length > 0.0)
            {
                const float projection = static_cast<float>((static_cast<double>(residual[2]) * m_Axis[2]
                    + static_cast<double>(residual[1]) * m_Axis[1]
                    + static_cast<double>(residual[0]) * m_Axis[0]) / length);
                float correction[3];
                vscalar(correction, m_Axis, projection);
                vsub(residual, correction);
            }
            SetSpinVectorLength(residual, m_PerpendicularLength[i]);
            vadd(row, residual, parallel);
        }
        createmat(matrix.data, matrix.data, matrix.data + 3);
    }

    DEFINE_ROUT_CLASS_NAMED(ZSpin, ZGEOM, Spin, 32, 0, 0x00814CF4,
        SpinProperties::Rotation, ZEventBase, nullptr);
}
