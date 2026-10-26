#include <Glacier/EventBase/ZDiscoMove.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Glacier
{
    namespace DiscoMoveProperties
    {
        static RTP::ZDataProperty<ZGEOMREF> Target{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZDiscoMove, m_rTarget))};
        static RTP::ZDataProperty<bool> FollowMovement{
            .m_Node = {.m_Next = Target, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZDiscoMove, m_bFollowMovement)};
        static RTP::ZVirtualProperty<float> ZMax{
            .m_Node = {.m_Next = FollowMovement, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZDiscoMove::GetZMax, .m_Set = &ZDiscoMove::SetZMax};
        static RTP::ZVirtualProperty<float> YMax{
            .m_Node = {.m_Next = ZMax, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZDiscoMove::GetYMax, .m_Set = &ZDiscoMove::SetYMax};
        static RTP::ZVirtualProperty<float> XMax{
            .m_Node = {.m_Next = YMax, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZDiscoMove::GetXMax, .m_Set = &ZDiscoMove::SetXMax};
        static RTP::ZVirtualProperty<float> ZSpeed2{
            .m_Node = {.m_Next = XMax, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZDiscoMove::GetZSpeed2, .m_Set = &ZDiscoMove::SetZSpeed2};
        static RTP::ZVirtualProperty<float> ZSpeed1{
            .m_Node = {.m_Next = ZSpeed2, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZDiscoMove::GetZSpeed1, .m_Set = &ZDiscoMove::SetZSpeed1};
        static RTP::ZVirtualProperty<float> YSpeed2{
            .m_Node = {.m_Next = ZSpeed1, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZDiscoMove::GetYSpeed2, .m_Set = &ZDiscoMove::SetYSpeed2};
        static RTP::ZVirtualProperty<float> YSpeed1{
            .m_Node = {.m_Next = YSpeed2, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZDiscoMove::GetYSpeed1, .m_Set = &ZDiscoMove::SetYSpeed1};
        static RTP::ZVirtualProperty<float> XSpeed2{
            .m_Node = {.m_Next = YSpeed1, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZDiscoMove::GetXSpeed2, .m_Set = &ZDiscoMove::SetXSpeed2};
        static RTP::ZVirtualProperty<float> XSpeed1{
            .m_Node = {.m_Next = XSpeed2, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZDiscoMove::GetXSpeed1, .m_Set = &ZDiscoMove::SetXSpeed1};
    }

    DEFINE_ROUT_CLASS_NAMED(ZDiscoMove, ZGEOM, DiscoMove, 32, 0,
        0x80E39C, DiscoMoveProperties::XSpeed1, ZEventBase, nullptr);

    ZDiscoMove::ZDiscoMove()
    {
    }

    const RTP::ZPropertyInfo& ZDiscoMove::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x545060
        return Info;
    }

    void ZDiscoMove::Init()
    {
        m_Speeds[0][2] = m_Speeds[1][2] = m_Speeds[2][2] = 0.0f;
        for (auto& axis : m_Phases)
            for (float& phase : axis)
                phase = 0.0f;
        m_vBasePos = GetGeom()->BaseGeom()->m_vPos;
        m_vPreviousPos = {0.0f, 0.0f, 0.0f};
        GetGeom()->CreateExData();
        GetGeom()->m_pExData->_lControl |= ZCEXMOVINGOBJ;
        GetGeom()->CameraMessages(true);
    }

    void ZDiscoMove::FrameUpdate()
    {
        const float step = static_cast<float>(static_cast<double>(g_pSysInterface->DeltaFrameTime) * 10.0);
        for (unsigned axis = 0; axis < 3; ++axis)
        {
            const float delta0 = m_Speeds[axis][0] * step;
            const float delta1 = m_Speeds[axis][1] * step;
            m_Phases[axis][0] += delta0;
            m_Phases[axis][1] += delta1;
        }
        ZVector3 position;
        for (unsigned axis = 0; axis < 3; ++axis)
        {
            const float wave = static_cast<float>(std::sin(static_cast<double>(m_Phases[axis][1]))
                + std::sin(static_cast<double>(m_Phases[axis][0])));
            const float halfWave = wave * 0.5f;
            position.Get()[axis] = m_vMax.Get()[axis] * halfWave;
        }
        position = position + m_vBasePos;
        GetGeom()->SetPos(position);
        ZMat3x3 matrix;
        if (m_rTarget)
        {
            if (auto* target = ZGEOM::RefToPtr(m_rTarget))
            {
                ZVector3 center;
                target->GetCen(center);
                target->GetRootPoint(center);
                const ZVector3 direction = center - position;
                createmat(matrix.data, direction.Get(), nullptr);
                // PC passes the direction itself as the root-position argument.
                GetGeom()->SetRootTM(matrix, direction);
            }
        }
        else if (m_bFollowMovement)
        {
            const ZVector3 direction = position - m_vPreviousPos;
            m_vPreviousPos = position;
            createmat(matrix.data, direction.Get(), nullptr);
            GetGeom()->SetMat(matrix);
        }
    }

    int ZDiscoMove::Command(ZMSGID command, ZDATA)
    {
        // VERIFIED WITH PC AT 0x544DC0
        if (command == 0x806)
            ActivateFrameUpdate(false);
        else if (command == 0x805)
            DeactivateFrameUpdate();
        return 0;
    }
}
