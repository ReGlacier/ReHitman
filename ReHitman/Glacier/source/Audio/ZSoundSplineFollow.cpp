#include <Glacier/Audio/ZSoundSplineFollow.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Geom/ZEditorSpline.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace SoundSplineFollowProperties
    {
        static ZEnumEntry Types[] = {
            {nullptr, ZSoundSplineFollow::LOOPING, "LOOPING"},
            {&Types[0], ZSoundSplineFollow::PINGPONG, "PINGPONG"},
            {&Types[1], ZSoundSplineFollow::RANDOM, "RANDOM"},
            {&Types[2], ZSoundSplineFollow::RANDOM_AND_MOVE, "RANDOM_AND_MOVE"}};
        static ZEnumInfo TypeInfo{&Types[3], "eType", sizeof(ZSoundSplineFollow::eType)};
        static RTP::ZDataProperty<bool> WhilePlaying{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSoundSplineFollow, m_bWhilePlaying)};
        static RTP::ZDataProperty<int32_t> Positions{
            .m_Node = {.m_Next = WhilePlaying, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZSoundSplineFollow, m_iPositions)};
        static RTP::ZDataProperty<float> Speed{
            .m_Node = {.m_Next = Positions, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundSplineFollow, m_fSpeed)};
        static RTP::ZEnumProperty Type{
            .m_Node = {.m_Next = Speed, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZSoundSplineFollow, m_eType), .m_Info = &TypeInfo};
        static RTP::ZDataProperty<ZGEOMREF> Spline{
            .m_Node = {.m_Next = Type, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZSoundSplineFollow, m_rSpline))};
    }

    DEFINE_ROUT_CLASS_NAMED(ZSoundSplineFollow, ZSNDOBJ, SoundSplineFollow, 16, 0,
        0x815908, SoundSplineFollowProperties::Spline, ZEventBase, nullptr);

    ZSoundSplineFollow::ZSoundSplineFollow()
    {
    }

    const RTP::ZPropertyInfo& ZSoundSplineFollow::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x546A60
        return Info;
    }

    void ZSoundSplineFollow::PostInit()
    {
        auto* geom = ZGEOM::RefToPtr(m_rSpline);
        if (!geom || !geom->IsDerivedFrom<ZEditorSpline>())
        {
            Remove();
            return;
        }

        auto* spline = static_cast<ZEditorSpline*>(geom);
        m_lLengthSteps = 0;
        SSplineMover mover;
        spline->ResetMover(&mover);
        uint32_t steps = 0;
        while (spline->MoveForward(&mover, 100.0f) > 0.0f)
            ++steps;
        if (!m_iPositions)
            m_iPositions = 1;
        m_lLengthSteps = steps;
        m_fPositionSpacing = static_cast<float>(static_cast<double>(steps) / m_iPositions * 100.0);
        spline->ResetMover(&m_Mover);
        ApplyPosition(spline);
        if (m_fSpeed < 0.0f)
            m_fSpeed = -m_fSpeed;
        if (m_fSpeed < 0.001f)
            m_fSpeed = 0.001f;
        m_bRandomizePosition = true;
    }

    void ZSoundSplineFollow::PostInit2()
    {
        if (auto* geom = ZGEOM::RefToPtr(m_rSpline))
        {
            auto* spline = static_cast<ZEditorSpline*>(geom);
            ZVector3 position{0.0f, 0.0f, 0.0f};
            ZMat3x3 matrix;
            spline->GetRootTM(matrix, position);
            SSplineMover mover;
            spline->ResetMover(&mover);
            spline->GetPos(&mover, position);
            GetGeom()->SetRootTM(matrix, position);
            static_cast<ZSNDOBJ*>(GetGeom())->AttachToDefaultRoom(true);
        }
    }

    void ZSoundSplineFollow::ApplyPosition(ZEditorSpline* spline)
    {
        // VERIFIED WITH PC AT 0x546910
        ZVector3 position;
        spline->GetPos(&m_Mover, position);
        spline->GetRootPoint(position);
        GetGeom()->SetPos(position);
    }

    void ZSoundSplineFollow::MoveAlongSpline(ZEditorSpline* spline)
    {
        const float distance = static_cast<float>(
            static_cast<double>(g_pSysInterface->DeltaFrameTime) * m_fSpeed * 100.0);
        if (distance != 0.0f)
        {
            if (spline->MoveForward(&m_Mover, distance) <= 0.0f)
            {
                if (static_cast<double>(static_cast<int32_t>(m_lLengthSteps)) * static_cast<double>(0.01f) < distance)
                    spline->ResetMover(&m_Mover);
            }
            else
            {
                ApplyPosition(spline);
            }
        }
    }

    void ZSoundSplineFollow::RandomizePosition(ZEditorSpline* spline)
    {
        spline->ResetMover(&m_Mover);
        const auto index = static_cast<int32_t>(g_pSysInterface->FRand(nullptr, 0) * static_cast<double>(m_iPositions));
        const float distance = static_cast<float>(static_cast<double>(index) * m_fPositionSpacing);
        if (spline->MoveForward(&m_Mover, distance) > 0.0f)
            ApplyPosition(spline);
        m_bRandomizePosition = false;
    }

    void ZSoundSplineFollow::FrameUpdate()
    {
        auto* geom = ZGEOM::RefToPtr(m_rSpline);
        if (!geom)
            return;
        auto* spline = static_cast<ZEditorSpline*>(geom);
        if (m_eType == LOOPING)
        {
            MoveAlongSpline(spline);
            return;
        }
        if (m_eType != RANDOM && m_eType != RANDOM_AND_MOVE)
            return;

        auto* sound = static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject();
        const bool trigger = sound && (((sound->m_lSoundFlags & 0x40u) == 0 && sound->m_eState == STATE_PLAYING)
            || (m_bWhilePlaying && (sound->m_lSoundFlags & 0x4000u) != 0));
        if (trigger)
        {
            if (m_eType == RANDOM_AND_MOVE)
                MoveAlongSpline(spline);
            m_bRandomizePosition = true;
        }
        else if (m_bRandomizePosition)
        {
            RandomizePosition(spline);
        }
    }
}
