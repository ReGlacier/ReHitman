#include <Glacier/GameBase/Movement/ZMovementBaseMove.h>

#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <cmath>

namespace Glacier
{


    namespace
    {
        void ExchangeRemoveControlTime(RTP::ZDataProperty<TIMETYPE>* property,
            ISerializerStream& stream, ZSerializableBase& object)
        {
            stream.Exchange(property->m_Node.m_Name,
                static_cast<ZMovementBaseMove&>(object).m_ttMovementEnd.secs);
        }
        RTP::tVirtualTable<RTP::ZDataProperty<TIMETYPE>> TimeTable{
            ExchangeRemoveControlTime, ExchangeRemoveControlTime};
        RTP::ZDataProperty<TIMETYPE> RemoveControlTime{
            {nullptr, nullptr, 2}, &TimeTable, nullptr};

        void ResolveMoveAnim(ZMovementBase& movement, ZAnimVariationDefs& anim, const char* name)
        {
            anim.m_hAnim = movement.FindAnimHandle(name);
            anim.m_pHeader = anim.m_hAnim.IsValid() ? movement.GetAnimHeaderFromVariation(anim.m_hAnim) : nullptr;
            anim.SetAnimProperties();
        }
    }

    STATIC_CLASS_VAR_IMPL_EZ(ZMovementBaseMove, RTP::ZPropertyInfo, Info,
            (RTP::ZPropertyInfo{RemoveControlTime, &ZMovementBase::Info, nullptr}));

    ZMovementBaseMove::ZMovementBaseMove(ZPlayer* player, uint32_t type)
        : ZMovementBase(player, type), m_ttMovementEnd(0), m_pActiveAnim(nullptr), m_DirectionalAnims{}
    {
        // PC 0x526C30 does not initialize the reserved trailing dword in variation records.
        for (auto& anim : m_Animations)
        {
            anim.m_hAnim.iIndex = -1;
            anim.m_pHeader = nullptr;
            anim.SetAnimProperties();
        }
    }

    ZMovementBaseMove::~ZMovementBaseMove() = default;
    const RTP::ZPropertyInfo& ZMovementBaseMove::GetProperties() const { return Info; }

    bool ZMovementBaseMove::WantControl(const float*, const float*, const float*)
    {
        // PC 0x524CC0. The grace period is 102 engine ticks, not seconds.
        if ((m_pPlayer->m_CurrentStatus & 0x7Bu) == 0)
            return m_ttMovementEnd.secs > g_pSysInterface->FrameTime.secs;
        m_ttMovementEnd.secs = g_pSysInterface->FrameTime.secs + 102;
        return true;
    }

    void ZMovementBaseMove::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* newSpeed)
    {
        // PC 0x524D00. CalcNewSpeed selects the active variation for GetActiveAnim later.
        m_pActiveAnim = nullptr;
        CalcNewPosAndSpeed(mat, pos, newMat, newPos, newSpeed);
        CheckCollision(mat, pos, newMat, newPos, newSpeed);
    }

    void ZMovementBaseMove::GetAnims()
    {
        // PC 0x526F60.
        ResolveMoveAnim(*this, m_Animations[0], "/Movement/Run/Forward");
        ResolveMoveAnim(*this, m_Animations[1], "/Movement/Run/Left");
        ResolveMoveAnim(*this, m_Animations[2], "/Movement/Run/Right");
        ResolveMoveAnim(*this, m_Animations[3], "/Movement/Run/Backwards");
        ResolveMoveAnim(*this, m_Animations[6], "/Movement/Run/Stop");
        ResolveMoveAnim(*this, m_Animations[7], "/Movement/Walk/Forward");
        ResolveMoveAnim(*this, m_Animations[8], "/Movement/Walk/Backwards");
        ResolveMoveAnim(*this, m_Animations[9], "/Movement/Walk/Left");
        ResolveMoveAnim(*this, m_Animations[10], "/Movement/Walk/Right");
        ResolveMoveAnim(*this, m_Animations[28], "/Drag/Forward");
        ResolveMoveAnim(*this, m_Animations[29], "/Drag/Backward");
        ResolveMoveAnim(*this, m_Animations[30], "/Drag/Left");
        ResolveMoveAnim(*this, m_Animations[31], "/Drag/Right");
        for (int i = 0; i != 4; ++i)
        {
            m_DirectionalAnims[0].m_aAnims[i + 1] = &m_Animations[7 + i];
            m_DirectionalAnims[1].m_aAnims[i + 1] = &m_Animations[22 + i];
            m_DirectionalAnims[2].m_aAnims[i + 1] = &m_Animations[28 + i];
        }
        m_Animations[19].m_vMovement = ZVector3{70.0f, 0.0f, 0.0f};
        m_Animations[19].m_fSpeed = 6.0f;
        m_Animations[20].m_vMovement = ZVector3{-70.0f, 0.0f, 0.0f};
        m_Animations[20].m_fSpeed = 6.0f;
    }

    float ZMovementBaseMove::GetActiveAnim(Animation::Header** header, const float* mat, const float* pos,
        const float* newMat, const float* newPos, int&)
    {
        // PC 0x524D50: absence leaves the output header untouched.
        if (!m_pActiveAnim)
            return 0.0f;
        *header = m_pActiveAnim->m_pHeader;
        return UpdateAnimPrc(*header, m_pActiveAnim->m_vMovement, mat, pos, newMat, newPos);
    }

    void ZMovementBaseMove::CalcNewSpeed(const float* mat, const float*, float* speed, float* turn)
    {
        // PC 0x5256A0. Matrix row 0 is forward, row 2 is side.
        const uint32_t status = m_pPlayer->m_CurrentStatus;
        vreset(speed);
        vreset(turn);
        if (status & 0x20u)
        {
            m_pActiveAnim = &m_Animations[13];
            turn[1] = -1.0f;
        }
        else if (status & 0x40u)
        {
            m_pActiveAnim = &m_Animations[14];
            turn[1] = 1.0f;
        }
        if (status & 0x2000u)
        {
            if (!(status & 0x10000u))
                m_pActiveAnim = &m_Animations[17];
            else
            {
                m_pActiveAnim = &m_Animations[19];
                if (status & 0x8000u) vsub(speed, speed, mat + 6);
                else vadd(speed, speed, mat + 6);
            }
        }
        else if (status & 0x4000u)
        {
            if (!(status & 0x10000u))
                m_pActiveAnim = &m_Animations[18];
            else
            {
                m_pActiveAnim = &m_Animations[20];
                if (!(status & 0x8000u)) vsub(speed, speed, mat + 6);
                else vadd(speed, speed, mat + 6);
            }
        }
        auto* directional = SelectDirectionalAnims();
        if (status & 8u)
        {
            m_pActiveAnim = directional->m_aAnims[3];
            vadd(speed, speed, mat + 6);
        }
        else if (status & 0x10u)
        {
            m_pActiveAnim = directional->m_aAnims[4];
            vsub(speed, speed, mat + 6);
        }
        turn[1] *= 0.087266468f;
        if (status & 1u)
        {
            if (status & 4u)
            {
                m_pActiveAnim = directional->m_aAnims[2];
                vadd(speed, speed, mat);
            }
            else
            {
                m_pActiveAnim = directional->m_aAnims[1];
                vsub(speed, speed, mat);
            }
        }
        else if (status & 2u)
        {
            if (status & 4u)
            {
                m_pActiveAnim = &m_Animations[3];
                vadd(speed, speed, mat);
            }
            else
            {
                m_pActiveAnim = status & 8u ? &m_Animations[1] : status & 0x10u ? &m_Animations[2] : &m_Animations[0];
                vsub(speed, speed, mat);
            }
        }
        vsetlen(speed, m_pActiveAnim ? m_pActiveAnim->m_fSpeed : 1.0f);
    }

    float ZMovementBaseMove::UpdateAnimPrc(Animation::Header*, const float* movement, const float*,
        const float* pos, const float* newMat, const float* newPos)
    {
        // PC slot 38, 0x525860: horizontal variation distance and inverse new orientation.
        ZVector3 horizontal{movement[0], 0.0f, movement[2]};
        const float length = vnorm(horizontal);
        if (length != 0.0f)
        {
            ZVector3 displacement = ZVector3(newPos) - ZVector3(pos);
            vmtmul(displacement, newMat);
            displacement.y = 0.0f;
            const float increment = displacement.Length() / length;
            CheckGroundContact(m_fAnimPrc, m_fAnimPrc + increment);
            m_fAnimPrc += increment;
        }
        m_fAnimPrc = std::fmod(m_fAnimPrc, 1.0f);
        if (m_fAnimPrc < 0.0f)
            m_fAnimPrc += 1.0f;
        return m_fAnimPrc;
    }

    ZMovementBaseMove::SDirectionalAnims* ZMovementBaseMove::SelectDirectionalAnims()
    {
        // PC slot 39, 0x524EF0; no class layout arithmetic.
        auto* result = &m_DirectionalAnims[0];
        if (!m_pPlayer->GetDialog() && (m_pPlayer->m_CurrentStatus & 0x400u))
            result = &m_DirectionalAnims[1];
        if (m_pPlayer->m_CurrentStatus & 0x800u)
            result = &m_DirectionalAnims[2];
        return result;
    }
}
