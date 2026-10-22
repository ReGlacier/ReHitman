#include <BloodMoney/Game/ZHM3MovementGuide.h>

#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSHAPE.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>
#include <cstring>
#include <type_traits>
#include <utility>

namespace Hitman
{
    using namespace Glacier;

    RE_VERIFY_OFFSET(ZMovementGuide, m_fGuideParameter, 0x4D4);
    RE_VERIFY_OFFSET(ZMovementGuide, m_pGuideGeom, 0x4D8);
    RE_VERIFY_OFFSET(ZMovementGuide, m_pGuideList, 0x4DC);
    RE_VERIFY_OFFSET(ZMovementGuide, m_vLadderTop, 0x4E0);
    RE_VERIFY_OFFSET(ZMovementGuide, m_vGuideTransition, 0x4EC);
    RE_VERIFY_OFFSET(ZMovementGuide, m_ClimbLadder, 0x4F8);
    RE_VERIFY_OFFSET(ZMovementGuide, m_fGuideSide, 0x518);
    RE_VERIFY_OFFSET(ZMovementGuide, m_bGuiding, 0x51C);
    RE_VERIFY_OFFSET(ZMovementGuide, m_bGuideLeft, 0x51D);
    RE_VERIFY_OFFSET(ZMovementGuide, m_vGuideOffset, 0x520);
    RE_VERIFY_OFFSET(ZMovementGuide, m_bWallLeft, 0x52C);
    RE_VERIFY_OFFSET(ZMovementGuide, m_bWallRight, 0x52D);
    RE_VERIFY_OFFSET(ZMovementGuide, m_bGuideReverse, 0x52E);
    RE_VERIFY_OFFSET(ZMovementGuide, m_bGuideAligned, 0x52F);
    RE_VERIFY_OFFSET(ZHitman3, m_bStrafeModeActive, 0x7C0);
    RE_VERIFY_OFFSET(ZPlayer, m_vCenterSize, 0x580);

    namespace GuideProperties
    {
        template<auto Member>
        using Value = std::remove_reference_t<decltype(std::declval<ZHM3MovementGuide>().*Member)>;

        template<auto Member>
        void Exchange(RTP::ZDataProperty<Value<Member>>* property, ISerializerStream& stream,
            ZSerializableBase& object)
        {
            auto& value = static_cast<ZHM3MovementGuide&>(object).*Member;
            if constexpr (std::is_same_v<Value<Member>, ZVector3>)
                stream.ExchangeArray(property->m_Node.m_Name, value.Get(), 3);
            else if constexpr (std::is_pointer_v<Value<Member>>)
            {
                // PC 0x6A1E70 / 0x6A2200: these anonymous filter-2 nodes are
                // raw UInt32 geometry references, not object-reference records.
                uint32_t ref = stream.IsSaving() && value ? value->GetRef() : 0;
                stream.Exchange(property->m_Node.m_Name, ref);
                if (stream.IsLoading())
                    value = static_cast<std::remove_pointer_t<Value<Member>>*>(ZGEOM::RefToPtr(ref));
            }
            else
                stream.Exchange(property->m_Node.m_Name, value);
        }

        template<auto Member>
        auto Make(RTP::cNode* next)
        {
            using Property = RTP::ZDataProperty<Value<Member>>;
            static RTP::tVirtualTable<Property> table{Exchange<Member>, Exchange<Member>};
            return Property{{next, nullptr, 2}, &table, nullptr};
        }

        // Native ZMovementGuide Info 0x80AEEC has thirteen saved-game nodes.
        // Keep a complete parent metadata view here: the existing engine class's
        // project Info is incomplete and must not be changed by this HM3 slice.
        auto Aligned = Make<&ZMovementGuide::m_bGuideAligned>(nullptr);
        auto Reverse = Make<&ZMovementGuide::m_bGuideReverse>(Aligned);
        auto WallRight = Make<&ZMovementGuide::m_bWallRight>(Reverse);
        auto WallLeft = Make<&ZMovementGuide::m_bWallLeft>(WallRight);
        auto Offset = Make<&ZMovementGuide::m_vGuideOffset>(WallLeft);
        auto ExitTurn = Make<&ZMovementGuide::m_bGuideLeft>(Offset);
        auto Ladder = Make<&ZMovementGuide::m_bGuiding>(ExitTurn);
        auto Side = Make<&ZMovementGuide::m_fGuideSide>(Ladder);
        auto Transition = Make<&ZMovementGuide::m_vGuideTransition>(Side);
        auto LadderTop = Make<&ZMovementGuide::m_vLadderTop>(Transition);
        auto List = Make<&ZMovementGuide::m_pGuideList>(LadderTop);
        auto Shape = Make<&ZMovementGuide::m_pGuideGeom>(List);
        auto Parameter = Make<&ZMovementGuide::m_fGuideParameter>(Shape);
        RTP::ZPropertyInfo ClassicInfo{Parameter, &ZMovementBaseMove::Info, nullptr};
        auto WantsControl = Make<&ZHM3MovementGuide::m_bWantsControl>(nullptr);
    }

    STATIC_CLASS_VAR_IMPL(ZHM3MovementGuide, RTP::ZPropertyInfo, Info, 0x80AEF8,
        (RTP::ZPropertyInfo{GuideProperties::WantsControl, &GuideProperties::ClassicInfo, nullptr}));

    namespace
    {
        constexpr float Epsilon = 0.0001220703125f;

        void SampleShape(const BasicShape& shape, float parameter, ZVector3& position, ZVector3* tangent = nullptr)
        {
            // PC 0x4E16E0 / 0x4E1740 / 0x4E17A0 use segment-local time.
            // The existing BasicShape wrappers pass global time to the curve.
            int segment = static_cast<int>(static_cast<double>(shape.m_lNrSegment) * parameter);
            if (segment >= shape.m_lNrSegment)
                segment = shape.m_lNrSegment - 1;
            const float local = static_cast<float>(static_cast<double>(shape.m_lNrSegment) * parameter - segment);
            float point[3];
            shape.m_pSegments[segment].GetSplinePos(&point, local);
            position = point;
            if (tangent)
            {
                shape.m_pSegments[segment].GetSplineVelocity(&point, local);
                *tangent = point;
            }
        }

        void SampleTangent(const BasicShape& shape, float parameter, ZVector3& tangent)
        {
            int segment = static_cast<int>(static_cast<double>(shape.m_lNrSegment) * parameter);
            if (segment >= shape.m_lNrSegment)
                segment = shape.m_lNrSegment - 1;
            const float local = static_cast<float>(static_cast<double>(shape.m_lNrSegment) * parameter - segment);
            float value[3];
            shape.m_pSegments[segment].GetSplineVelocity(&value, local);
            tangent = value;
        }

        float AdvanceShape(const BasicShape& shape, ZVector3& position, ZVector3& tangent,
            float parameter, const ZVector3& displacement)
        {
            // PC 0x4F8FA0: exponential distance bracketing, then signed halving.
            SampleShape(shape, parameter, position, &tangent);
            const float length = displacement.Length();
            float step = vdot(tangent, displacement) > 0.0f ? -0.001f : 0.001f;
            float candidate = parameter - step;
            ZVector3 sample;
            for (;;)
            {
                if (candidate < 0.0f)
                {
                    SampleShape(shape, 0.0f, position, &tangent);
                    return 0.0f;
                }
                if (candidate > 1.0f)
                {
                    SampleShape(shape, 1.0f, position, &tangent);
                    return 1.0f;
                }
                SampleShape(shape, candidate, sample);
                if ((position - sample).Length() > length)
                    break;
                step += step;
                candidate = parameter - step;
            }
            while (::fabs(step) > 0.000001)
            {
                parameter -= step;
                SampleShape(shape, parameter, sample);
                const double error = (position - sample).Length() - static_cast<double>(length);
                if (::fabs(error) < 0.1)
                    break;
                if (error > 0.0)
                    parameter += step;
                step *= 0.5f;
            }
            SampleShape(shape, parameter, position, &tangent);
            return parameter;
        }

        const float* PrimitiveSpan(ZSHAPE& shape, float parameter)
        {
            // PC 0x4F9250. These are primitive-buffer indices, not object offsets.
            auto* primitives = g_pRenderDll->m_pPrimControl;
            const float* vertices = primitives->GetPrimSplineVertices(shape.BaseGeom()->m_lPrim);
            if (!(parameter > 0.0f)) parameter = 0.0f;
            else if (parameter >= 1.0f) parameter = 1.0f;
            const uint32_t count = *primitives->GetPrimSplineIndices(shape.BaseGeom()->m_lPrim);
            const float interval = static_cast<float>(1.0 / (count - 1));
            const float scale = 1.0f / interval;
            int segment = static_cast<int>(scale * parameter);
            if (segment > static_cast<int>(count) - 2) segment = static_cast<int>(count) - 2;
            return vertices + segment * 9;
        }

        float SpanParameter(ZSHAPE& shape, const float* span)
        {
            // PC 0x4F9340.
            auto* primitives = g_pRenderDll->m_pPrimControl;
            const uint32_t count = *primitives->GetPrimSplineIndices(shape.BaseGeom()->m_lPrim);
            const float* vertices = primitives->GetPrimSplineVertices(shape.BaseGeom()->m_lPrim);
            for (uint32_t i = 0; i < count; ++i)
                if (span == vertices + i * 9)
                    return static_cast<float>(static_cast<double>(i) / (count - 1));
            return 0.0f;
        }

        double NearestPoint(const float* span, const ZVector3& point, ZVector3& nearest)
        {
            // PC 0x4F8C90 -> 0x4E1980, ten endpoint-midpoint refinements.
            float controls[4][3];
            std::memcpy(controls, span, sizeof(controls));
            ParametricCurve curve;
            curve.DefineBezier(&controls[0], &controls[1], &controls[2], &controls[3], 0.1f);
            float lower = 0.0f, upper = 1.0f;
            for (int i = 0; i < 10; ++i)
            {
                float a[3], b[3];
                curve.GetSplinePos(&a, lower);
                curve.GetSplinePos(&b, upper);
                const ZVector3 first = ZVector3(a) - point;
                const ZVector3 last = ZVector3(b) - point;
                if (vdot(last, last) <= vdot(first, first)) lower = (lower + upper) * 0.5f;
                else upper = (lower + upper) * 0.5f;
            }
            float sample[3];
            curve.GetSplinePos(&sample, (lower + upper) * 0.5f);
            nearest = sample;
            return (nearest - point).Length();
        }

        float NearestParameter(ZSHAPE& shape, const ZVector3& point, const float* hint)
        {
            // PC 0x4F93C0 calls the nearest solver with a null local-time output.
            // The final local contribution is therefore the native literal zero.
            auto* primitives = g_pRenderDll->m_pPrimControl;
            const float* vertices = primitives->GetPrimSplineVertices(shape.BaseGeom()->m_lPrim);
            const uint32_t count = *primitives->GetPrimSplineIndices(shape.BaseGeom()->m_lPrim);
            uint32_t segment = 0;
            while (segment < count && vertices + segment * 9 != hint)
                ++segment;
            ZASSERT(segment < count);
            ZVector3 ignored;
            NearestPoint(hint, point, ignored);
            return static_cast<float>(static_cast<double>(segment) / (count - 1));
        }

        void FaceGuide(float* matrix, const ZVector3& tangent)
        {
            ZVector3 facing;
            vangpul(facing, matrix, tangent, 0.17453294f);
            vnorm(matrix, facing);
            vcpy(matrix + 3, ZVector3(0.0f, 1.0f, 0.0f));
            vcross(matrix + 6, matrix + 3, matrix);
            vnorm(matrix + 6);
            vcross(matrix, matrix + 6, matrix + 3);
            vnorm(matrix);
        }
    }

    // PC 0x619810 -> 0x527340 -> 0x526C30. The inherited 0x530-byte
    // extent contains the actual animation records, spline state and references.
    ZHM3MovementGuide::ZHM3MovementGuide(ZPlayer* player, uint32_t type)
        : ZMovementGuide(player, type), m_bWantsControl(false)
    {
    }
    ZHM3MovementGuide::~ZHM3MovementGuide() = default;
    const RTP::ZPropertyInfo& ZHM3MovementGuide::GetProperties() const { return Info; }

    // PC slot 16, 0x619850 -> 0x524F90.
    void ZHM3MovementGuide::GotControl()
    {
        static_cast<ZHitman3*>(m_pPlayer)->m_bStrafeModeActive = true;
        ZMovementGuide::GotControl();
    }

    // PC slot 14, 0x619860 -> 0x524F70. Clear strafe before releasing shape.
    bool ZHM3MovementGuide::TerminateControl(bool abort)
    {
        static_cast<ZHitman3*>(m_pPlayer)->m_bStrafeModeActive = false;
        return ZMovementGuide::TerminateControl(abort);
    }

    // PC slot 15, 0x619870 -> 0x525940.
    bool ZHM3MovementGuide::WantControl(const float* matrix, const float* position, const float* speed)
    {
        const auto want = [&]() -> bool
        {
            if (m_pGuideGeom) return true;
            if (speed[0] * speed[0] + speed[2] * speed[2] < Epsilon || !m_pGuideList) return false;
            ZVector3 center(position);
            center.y -= m_pPlayer->m_vCenterSize.y;
            m_bGuideAligned = false;
            if (!m_pGuideList->m_pZList) return false;
            RefRun run;
            m_pGuideList->m_pZList->RunInitNxtRef(&run);
            for (uint32_t ref = m_pGuideList->m_pZList->RunNxtRef(&run); run;
                ref = m_pGuideList->m_pZList->RunNxtRef(&run))
            {
                auto* shape = static_cast<ZSHAPE*>(ZGEOM::RefToPtr(ref));
                ZVector3 point = center;
                point.y += 105.0f;
                shape->GetLocalPoint(point);
                const ZVector3 offset = point - shape->BaseGeom()->m_vCen;
                const auto& size = shape->BaseGeom()->m_vSize;
                const double dx = ::fabs(offset.x) - size.x;
                const double dy = ::fabs(offset.y) - size.y;
                const double dz = ::fabs(offset.z) - size.z;
                const double distance = dx <= dy ? (dy > dz ? dy : dz) : (dx > dz ? dx : dz);
                if (!(distance <= 50.0)) continue;
                ZVector3 nearest[2], world[2];
                const float* spans[2];
                uint32_t eligible = 0;
                for (int end = 0; end != 2; ++end)
                {
                    spans[end] = PrimitiveSpan(*shape, static_cast<float>(end));
                    if (NearestPoint(spans[end], point, nearest[end]) < 50.0)
                        eligible |= 1u << end;
                }
                if (!eligible) continue;
                world[0] = nearest[0]; world[1] = nearest[1];
                shape->GetRootPoint(world[0]); shape->GetRootPoint(world[1]);
                const int upperEnd = world[1].y > world[0].y ? 1 : 0;
                for (int end = 0; end != 2; ++end)
                {
                    if ((eligible & (1u << end)) == 0) continue;
                    ZVector3 difference = nearest[end];
                    shape->GetRootPoint(difference);
                    difference -= center;
                    difference.y = 0.0f;
                    if (!(difference.x * speed[0] + difference.z * speed[2] >= 0.0f)) continue;
                    ZVector3 tangent;
                    SampleTangent(shape->m_S, static_cast<float>(end), tangent);
                    shape->GetRootVect(tangent);
                    if (!end) vneg(tangent);
                    vnorm(tangent);
                    double facing = vdot(tangent, matrix);
                    if (upperEnd != end && !(facing > 0.0)) continue;
                    const uint32_t status = m_pPlayer->m_CurrentStatus;
                    if ((status & 3u) == 0)
                    {
                        if (upperEnd != end) continue;
                        facing = -1.0;
                    }
                    m_bGuideAligned = false;
                    m_bWallLeft = false;
                    m_bWallRight = false;
                    m_vGuideOffset = tangent;
                    if (upperEnd == end)
                    {
                        if (facing <= 0.0) vneg(m_vGuideOffset);
                        else m_bGuideAligned = true;
                    }
                    if ((status & 3u) == 0)
                    {
                        if ((status & 8u) != 0) m_bWallLeft = true;
                        else if ((status & 0x10u) != 0) m_bWallRight = true;
                    }
                    m_pGuideGeom = shape;
                    m_fGuideParameter = NearestParameter(*shape, point, spans[end]);
                    ZVector3 attachment;
                    SampleShape(shape->m_S, m_fGuideParameter, attachment);
                    shape->GetRootPoint(attachment);
                    attachment.y -= 105.0f;
                    m_vGuideTransition = center - attachment;
                    m_bGuideLeft = false;
                    return true;
                }
            }
            return false;
        };
        m_bWantsControl = want();
        return m_bWantsControl;
    }

    // PC slot 27, inherited target 0x525DE0. Do not use the partial engine
    // wrapper's substitute turn speed: native movement combines guide and up.
    void ZHM3MovementGuide::CalcNewSpeed(const float* matrix, const float* position, float* speed, float* turn)
    {
        ZMovementBaseMove::CalcNewSpeed(matrix, position, speed, turn);
        uint32_t status = m_pPlayer->m_CurrentStatus;
        vreset(speed);
        if ((status & 0x18u) == 0)
        {
            m_bWallLeft = false;
            m_bWallRight = false;
        }
        bool move = (status & 3u) != 0;
        if (!move)
        {
            if (!m_bGuiding)
            {
                if (m_bWallLeft || m_bWallRight || m_bGuideAligned)
                {
                    status = m_bGuideAligned ? 1u : 5u;
                    move = true;
                }
            }
            else if ((m_bWallLeft && (status & 8u) != 0) || (m_bWallRight && (status & 0x10u) != 0))
            {
                status = 5;
                move = true;
            }
            else if (m_bGuideAligned)
            {
                vneg(m_vGuideOffset);
                m_bGuideAligned = false;
            }
        }
        if (!move) return;
        const bool backward = (status & 4u) != 0;
        vaddscalar(speed, speed, m_vGuideOffset, backward ? 1.0f : -1.0f);
        vaddscalar(speed, speed, matrix + 3, backward == m_bGuideAligned ? 1.0f : -1.0f);
        vsetlen(speed, (status & 2u) != 0 ? 5.0f : 3.0f);
    }

    // PC slot 18, 0x6198A0 -> 0x526980 -> 0x525F20. This path does not
    // run ordinary base-movement collision/gravity; it follows the spline.
    void ZHM3MovementGuide::Move(const float* matrix, const float* position, float* newMatrix,
        float* newPosition, float* speed)
    {
        m_pPlayer->m_CurrentStatus &= ~2u;
        ZVector3 displacement, turn;
        CalcNewSpeed(matrix, position, displacement, turn);
        vcpy(speed, displacement);
        vscalar(displacement, FrameDelta() * 25.0f);
        vadd(newPosition, position, displacement);
        mcpy(newMatrix, matrix);
        RunGuide(position, newMatrix, newPosition, displacement);
    }

    // PC 0x525F20, the inherited classic-guide runtime.
    void ZHM3MovementGuide::RunGuide(const float* oldPosition, float* matrix, float* position, const float* displacement)
    {
        if (!m_pGuideGeom) return;
        const uint32_t status = m_pPlayer->m_CurrentStatus;
        ZVector3 guidePosition, tangent;
        if (vdot(displacement, displacement) < Epsilon)
            SampleShape(m_pGuideGeom->m_S, m_fGuideParameter, guidePosition, &tangent);
        else
        {
            ZVector3 local(displacement);
            // PC 0x4E6980 -> 0x431970 is inverse-vector transformation despite
            // its IDA GetRootPoint2 label; no translation is applied.
            m_pGuideGeom->BaseGeom()->GetLocalVect(local);
            m_fGuideParameter = AdvanceShape(m_pGuideGeom->m_S, guidePosition, tangent, m_fGuideParameter, local);
            if (tangent.Length() < Epsilon)
            {
                AdvanceShape(m_pGuideGeom->m_S, guidePosition, tangent, 1.0f, local);
                tangent = ZVector3(0.0f, 0.0f, 1.0f);
            }
        }
        m_pGuideGeom->GetRootPoint(guidePosition);
        guidePosition.y -= 105.0f;
        vcpy(position, guidePosition);
        m_pGuideGeom->GetRootVect(tangent);
        ZVector3 travel = ZVector3(position) - ZVector3(oldPosition);
        vnorm(travel);
        vnorm(tangent);
        if (::fabs(tangent.y) >= static_cast<double>(0.89999998f))
        {
            const float* span = PrimitiveSpan(*m_pGuideGeom, m_fGuideParameter);
            ZVector3 last(span + 9), first(span);
            m_pGuideGeom->GetRootPoint(last);
            m_pGuideGeom->GetRootPoint(first);
            SampleTangent(m_pGuideGeom->m_S, SpanParameter(*m_pGuideGeom, span) - Epsilon, tangent);
            m_pGuideGeom->GetRootVect(tangent);
            if (first.y < last.y)
            {
                vneg(tangent);
                const ZVector3 swap = last;
                last = first;
                first = swap;
            }
            m_vLadderTop = first;
            m_vLadderTop.y -= 105.0f;
            FaceGuide(matrix, tangent);
            m_bGuiding = true;
        }
        else
        {
            if (vdot(travel, tangent) < 0.0f) vneg(tangent);
            m_pGuideGeom->BaseGeom()->GetLocalVect(travel);
            ZVector3 sampled, futureTangent;
            AdvanceShape(m_pGuideGeom->m_S, sampled, futureTangent, m_fGuideParameter, travel);
            m_pGuideGeom->GetRootVect(futureTangent);
            m_pGuideGeom->GetRootPoint(sampled);
            sampled.y -= 105.0f;
            vnorm(futureTangent);
            if ((status & 3u) != 0 && (m_bGuideLeft || (m_bGuiding && m_bGuideAligned)))
            {
                m_bGuideLeft = true;
                vneg(tangent);
                FaceGuide(matrix, tangent);
            }
            m_bGuiding = false;
        }
        ZVector3 transition;
        if (vnorm(transition, m_vGuideTransition) >= 2.0f)
            vaddscalar(m_vGuideTransition, m_vGuideTransition, transition, -2.0f);
        else
            m_vGuideTransition.Reset();
        vadd(position, position, m_vGuideTransition);
        position[1] += m_pPlayer->m_vCenterSize.y;
        if (m_fGuideParameter >= 1.0f || m_fGuideParameter <= 0.0f)
        {
            m_fGuideParameter = 0.0f;
            m_pGuideGeom = nullptr;
        }
    }

    // PC slot 22, inherited 0x526430. Ladder animation returns zero, sets the
    // stored phase to one, and leaves the caller's mode untouched.
    float ZHM3MovementGuide::GetActiveAnim(Animation::Header** header, const float* matrix,
        const float* position, const float* newMatrix, const float* newPosition, int&)
    {
        if (m_bGuiding)
        {
            m_fAnimPrc = 1.0f;
            *header = m_ClimbLadder.m_pHeader;
            ZVector3 adjusted(newPosition);
            adjusted.y -= m_pPlayer->m_vCenterSize.y;
            const ZVector3 unused = m_vLadderTop - adjusted;
            static_cast<void>(unused);
            return 0.0f;
        }
        if (!m_pActiveAnim) return 0.0f;
        *header = m_pActiveAnim->m_pHeader;
        return UpdateAnimPrc(*header, m_pActiveAnim->m_vMovement, matrix, position, newMatrix, newPosition);
    }
}
