#include <Glacier/ZMovementBase.h>

#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/ZCollisionBox.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <type_traits>
#include <utility>
#include <cmath>
#include <cstring>

namespace Glacier
{

    int32_t ZMovementBase::m_lContactSoundProperty = -1;

    namespace
    {
        template<auto Member>
        using PropertyValue = std::remove_reference_t<decltype(std::declval<ZMovementBase>().*Member)>;

        template<auto Member>
        void ExchangeProperty(RTP::ZDataProperty<PropertyValue<Member>>* property,
            ISerializerStream& stream, ZSerializableBase& object)
        {
            auto& value = static_cast<ZMovementBase&>(object).*Member;
            if constexpr (std::is_same_v<PropertyValue<Member>, ZMat3x3>)
                stream.ExchangeArray(property->m_Node.m_Name, value.data, 9);
            else if constexpr (std::is_same_v<PropertyValue<Member>, ZVector3>)
                stream.ExchangeArray(property->m_Node.m_Name, value.Get(), 3);
            else if constexpr (std::is_same_v<PropertyValue<Member>, ZPlayer*>)
            {
                // PC 0x6A1E70 / 0x6A2200 use a raw UInt32 geom ref for saved games.
                uint32_t ref = stream.IsSaving() && value ? value->GetRef() : 0;
                stream.Exchange(property->m_Node.m_Name, ref);
                if (stream.IsLoading())
                    value = static_cast<ZPlayer*>(ZGEOM::RefToPtr(ref));
            }
            else
                stream.Exchange(property->m_Node.m_Name, value);
        }

        template<auto Member>
        auto MakeProperty(RTP::cNode* next)
        {
            using Property = RTP::ZDataProperty<PropertyValue<Member>>;
            static RTP::tVirtualTable<Property> table{&ExchangeProperty<Member>, &ExchangeProperty<Member>};
            Property property{};
            property.m_Node.m_Next = next;
            property.m_Node.m_Filter = 2;
            property.m_VirtualTable = &table;
            return property;
        }

        // PC 0x80A9B4..0x80AA54: anonymous saved-game fields, in this exact chain order.
        auto PushOut = MakeProperty<&ZMovementBase::m_bPushOut>(nullptr);
        auto DeltaFrameTime = MakeProperty<&ZMovementBase::m_fDeltaFrameTime>(PushOut);
        auto FrameTime = MakeProperty<&ZMovementBase::m_fFrameTime>(DeltaFrameTime);
        auto Type = MakeProperty<&ZMovementBase::m_lType>(FrameTime);
        auto AnimPrc = MakeProperty<&ZMovementBase::m_fAnimPrc>(Type);
        auto Player = MakeProperty<&ZMovementBase::m_pPlayer>(AnimPrc);
        auto GroundFrame = MakeProperty<&ZMovementBase::m_fGroundMovementLastFrame>(Player);
        auto GroundPosition = MakeProperty<&ZMovementBase::m_vGroundMovement>(GroundFrame);
        auto GroundMatrix = MakeProperty<&ZMovementBase::m_mGroundMovement>(GroundPosition);

        void PullVectorAngular(float* out, const float* from, const float* to, float factor)
        {
            // PC 0x437DF0. GetAngle (0x436E30) is atan2(local.z, local.x).
            ZVector3 source{from};
            float fromLength = source.Length();
            if (fromLength < 0.0000099999997f)
            {
                source = ZVector3{1.0f, 0.0f, 0.0f};
                fromLength = 1.0f;
            }
            const float toLength = ZVector3(to).Length();
            ZMat3x3 basis;
            vnorm(basis.data + 6, to);
            vnorm(source);
            vcross(basis.data + 3, source, basis.data + 6);
            if (ZVector3(basis.data + 3).Length() < 0.001f)
            {
                const ZVector3 axis = basis.data[7] < 0.1f ? ZVector3{1.0f, 0.0f, 0.0f}
                    : ZVector3{0.0f, 1.0f, 0.0f};
                vcross(basis.data + 3, axis, basis.data + 6);
            }
            vcross(basis.data, basis.data + 3, basis.data + 6);
            vnorm(basis.data + 3);
            vnorm(basis.data);
            ZVector3 local;
            vmtmul(local, source, basis.data);
            float angle = std::atan2(local.z, local.x);
            if (angle < 0.0f) angle += 6.2831855f;
            if (angle > 3.1415927f) angle -= 6.2831855f;
            const ZVector3 rotation{0.0f, angle * factor, 0.0f};
            vrot(local, rotation);
            vmmul(out, local, basis.data);
            vscalar(out, (toLength - fromLength) * factor + fromLength);
        }

        void PullMatrix(float* out, const float* from, const float* to, float factor)
        {
            // PC 0x4380F0.
            if (factor < 0.00012207031f)
            {
                std::memcpy(out, from, sizeof(float) * 9);
                return;
            }
            if (factor > 0.99987793f)
            {
                std::memcpy(out, to, sizeof(float) * 9);
                return;
            }
            const float forwardDot = from[0] * to[0] + from[1] * to[1] + from[2] * to[2];
            const float upDot = from[3] * to[3] + from[4] * to[4] + from[5] * to[5];
            if (forwardDot <= 0.0f || upDot <= 0.0f)
            {
                PullVectorAngular(out, from, to, factor);
                if (vnorm(out) >= 0.00012207031f)
                {
                    vpul(out + 3, from + 3, to + 3, factor);
                    if (vnorm(out + 3) >= 0.00012207031f)
                    {
                        vcross(out + 6, out + 3, out);
                        if (vnorm(out + 6) >= 0.00012207031f)
                        {
                            vcross(out + 3, out, out + 6);
                            return;
                        }
                    }
                }
                std::memcpy(out, from, sizeof(float) * 9);
                return;
            }
            vpul(out, from, to, factor);
            vpul(out + 3, from + 3, to + 3, factor);
            vcross(out + 6, out + 3, out);
            vnorm(out + 6);
            vnorm(out + 3);
            vcross(out, out + 6, out + 3);
        }

        void ResetMatrix(float* pMatrix)
        {
            mreset(pMatrix);
        }
    }

    STATIC_CLASS_VAR_IMPL_EZ(ZMovementBase, RTP::ZPropertyInfo, Info,
            (RTP::ZPropertyInfo{GroundMatrix, &RTP::cBase::Info, nullptr}));

    void ZAnimVariationDefs::SetAnimProperties()
    {
        if (!m_pHeader)
        {
            m_fSpeed = 0.0f;
            m_lFrames = 0;
            m_vMovement.Reset();
            return;
        }

        m_lFrames = m_pHeader->m_Frames - 1;
        m_vMovement = m_pHeader->m_CycleDist;
        const float distance = m_vMovement.Length();
        m_fSpeed = distance / (static_cast<float>(m_lFrames) * 2.4000001f);
    }

    ZMovementBase::ZMovementBase(ZPlayer* pPlayer, uint32_t lType)
        : m_pPlayer(pPlayer)
        , m_pCollisionData(nullptr)
        , m_fAnimPrc(0.0f)
        , m_lType(lType)
        , m_fFrameTime(0.0f)
        , m_fDeltaFrameTime(0.0f)
        , m_bPushOut(true)
    {
        // PC 0x525100 leaves ground movement storage uninitialized until InitAnimGroundMovement.
        auto* materials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
        ZASSERT(materials->m_ByteStream != nullptr);
        m_lContactSoundProperty = materials->GetPropertyId("ContactSound");
    }

    ZMovementBase::~ZMovementBase() = default;

    const RTP::ZPropertyInfo& ZMovementBase::GetProperties() const { return Info; }
    void ZMovementBase::ClassInit2() {}
    bool ZMovementBase::TerminateControl(bool) { return true; }
    bool ZMovementBase::WantControl(const float*, const float*, const float*) { return true; }

    void ZMovementBase::GotControl() {}
    void ZMovementBase::RemoveControl() {}

    void ZMovementBase::Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        CalcNewPosAndSpeed(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
        CheckCollision(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
    }

    void ZMovementBase::FrameUpdate() {}
    void ZMovementBase::AnimEnd(Animation::ActiveAnimation*) {}
    void ZMovementBase::GetAnims() {}

    float ZMovementBase::GetActiveAnim(Animation::Header** ppHeader, const float*, const float*,
        const float*, const float*, int& lMode)
    {
        return m_fAnimPrc;
    }

    bool ZMovementBase::DisableUpperBody() { return false; }
    bool ZMovementBase::DisableHeadDirection() { return false; }

    float ZMovementBase::BlendInSpeed(const Animation::Header* pHeader)
    {
        return pHeader->m_BlendFrames * Animation::Header::TIME_SCALE;
    }

    Animation::Header* ZMovementBase::GetCurrentUBAnim(uint32_t* pMode)
    {
        return nullptr;
    }

    void ZMovementBase::CalcNewSpeed(const float*, const float*, float* pWantedSpeed, float* pTurnSpeed)
    {
        std::memset(pWantedSpeed, 0, sizeof(float) * 3);
        std::memset(pTurnSpeed, 0, sizeof(float) * 3);
    }

    void ZMovementBase::CalcNewPosAndSpeed(const float* pMat, const float* pPos, float* pNewMat,
        float* pNewPos, float* pNewSpeed)
    {
        ZVector3 wantedSpeed;
        ZVector3 turnSpeed;
        CalcNewSpeed(pMat, pPos, wantedSpeed, turnSpeed);

        const float scale = FrameScale();
        std::memcpy(pNewMat, pMat, sizeof(float) * 9);
        turnSpeed * scale;
        if (turnSpeed.x != 0.0f || turnSpeed.y != 0.0f || turnSpeed.z != 0.0f)
        {
            vrot(pNewMat, turnSpeed);
            vrot(pNewMat + 3, turnSpeed);
            vrot(pNewMat + 6, turnSpeed);
            vnorm(pNewMat);
            vcross(pNewMat + 6, pNewMat + 3, pNewMat);
            vnorm(pNewMat + 6);
            vcross(pNewMat + 3, pNewMat, pNewMat + 6);
            vnorm(pNewMat + 3);
        }
        AddGravityToSpeed(pNewSpeed, scale);
        vadd(pNewSpeed, pNewSpeed, wantedSpeed);
        vaddscalar(pNewPos, pPos, pNewSpeed, scale);
    }

    void ZMovementBase::AddGravityToSpeed(float* pSpeed, float fScale)
    {
        // PC 0x524B90 retains vertical velocity, clears horizontal velocity.
        pSpeed[0] = 0.0f;
        pSpeed[2] = 0.0f;
        vaddscalar(pSpeed, pSpeed, m_pPlayer->m_vGravity, fScale);
    }

    void ZMovementBase::CheckGroundContact(float fOldAnimPrc, float fNewAnimPrc)
    {
        // PC 0x524DA0 emits footsteps; it must not mutate m_fAnimPrc.
        const uint32_t status = m_pPlayer->m_CurrentStatus;
        if (status & 0x08000000u)
            return;
        m_pPlayer->m_bRunning = status == 2;
        if (std::fabs(fOldAnimPrc - fNewAnimPrc) >= 0.5f)
            return;
        const float time = static_cast<float>(g_pSysInterface->FrameTime.secs) * 0.0009765625f;
        if ((fOldAnimPrc <= 0.25f && fNewAnimPrc > 0.25f)
            || (fOldAnimPrc > 0.75f && fNewAnimPrc <= 0.75f))
        {
            m_pPlayer->EmitFootDustParticle(time, m_pPlayer->RToeBoneIndex());
            m_pPlayer->MakeFootPrint(true);
        }
        else if ((fOldAnimPrc <= 0.75f && fNewAnimPrc > 0.75f)
            || (fOldAnimPrc > 0.25f && fNewAnimPrc <= 0.25f))
        {
            m_pPlayer->EmitFootDustParticle(time, m_pPlayer->LToeBoneIndex());
            m_pPlayer->MakeFootPrint(false);
        }
    }

    bool ZMovementBase::CheckCollision(const float* mat, const float* pos, float* newMat,
        float* newPos, float* speed) const
    {
        // PC 0x526640.
        for (int i = 0; i != 4; ++i)
        {
            auto* other = g_pGameData->GetPlayer(i);
            if (!other || other == m_pPlayer || (other->BaseGeom()->m_lControl & 0x400u))
                continue;
            ZMat3x3 otherMat;
            ZVector3 otherPos{}, otherSize;
            mreset(otherMat);
            other->GetRootTM(otherMat, otherPos);
            other->GetSize(otherSize);
            ZVector3 separation = otherPos - ZVector3(newPos);
            if (otherSize.y * 2.0f > std::fabs(separation.y))
            {
                separation.y = 0.0f;
                const float distance = separation.Length();
                if (distance < otherSize.x)
                {
                    const float factor = (otherSize.x - distance) / (otherSize.x * 0.5f);
                    vaddscalar(newPos, newPos, separation, -factor);
                }
            }
        }
        const bool collision = CheckMovingSphereCollision(&m_pPlayer->m_SphereImpact,
            mat, pos, newMat, newPos, speed);
        ZVector3 adjustedPos, adjustedSize;
        if (ChangeDimensions(adjustedPos, adjustedSize, newPos, m_pPlayer->m_vCenterSize))
        {
            vcpy(newPos, adjustedPos);
            m_pPlayer->m_vCenterSize = adjustedSize;
            m_pPlayer->m_fCenterHeight = adjustedSize.y;
        }
        auto& impact = m_pPlayer->m_SphereImpact;
        if (impact.m_bGroundContact)
        {
            const int32_t material = impact.m_iGroundMaterial ? impact.m_iGroundMaterial : 1;
            m_pPlayer->m_ContactMaterialDescID = TMaterialDescID{material};
            auto* materials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            const auto* dust = materials->GetProperty<uint32_t>(BS_Runtime::PT_ResID_Scene,
                material, ZIKLNKOBJ::ContactDepris.m_Value);
            m_pPlayer->m_pFootDustTemplate = ZGEOM::RefToPtr(*dust);
            m_pPlayer->SetGroundContact(true);
        }
        else
            m_pPlayer->SetGroundContact(false);
        return collision;
    }

    bool ZMovementBase::CheckMovingSphereCollision(ZSphereImpact* impact, const float*, const float* pos,
        float*, float* newPos, float* speed) const
    {
        // PC 0x5252D0 splits large movements into at most ten-unit steps.
        if (!m_pPlayer->m_bCollisionEnabled)
            return false;
        ZVector3 movement = ZVector3(newPos) - ZVector3(pos);
        float largest = std::fabs(movement.x);
        if (std::fabs(movement.y) > largest) largest = std::fabs(movement.y);
        if (std::fabs(movement.z) > largest) largest = std::fabs(movement.z);
        if (largest > 100000.0f) largest = 1.0f;
        const float steps = std::ceil(largest * 0.1f);
        if (steps <= 1.0f)
            return m_pCollisionData->MovingSphereCollision(impact, pos, newPos, m_pPlayer->m_vCenterSize, speed);
        ZVector3 from{pos}, to{}, accumulated{};
        bool collision = false;
        for (int i = 0; static_cast<float>(i) < steps; ++i)
        {
            ZVector3 step = movement;
            step / steps;
            to = from + step;
            collision |= m_pCollisionData->MovingSphereCollision(impact, from, to, m_pPlayer->m_vCenterSize, step);
            from = to;
            if (step.x * step.x + step.y * step.y + step.z * step.z < 0.00012207031f)
                break;
            accumulated += step;
        }
        vcpy(newPos, to);
        if (FrameDelta() != 0.0f)
            vscalar(speed, accumulated, 0.016666668f / FrameDelta());
        return collision;
    }

    bool ZMovementBase::GetActiveAnimMovement(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos) const
    {
        // PC 0x525190: the player returns a local delta, not a world destination.
        ZMat3x3 deltaMatrix;
        ZVector3 deltaPosition;
        if (!m_pPlayer->GetActiveAnimMovement(deltaMatrix.data, deltaPosition))
        {
            std::memcpy(pNewMat, pMat, sizeof(float) * 9);
            std::memcpy(pNewPos, pPos, sizeof(float) * 3);
            return false;
        }
        const float ratio = g_pSysInterface->DeltaFrameTime != 0.0f
            ? FrameDelta() / g_pSysInterface->DeltaFrameTime : 0.0f;
        ZMat3x3 identity, scaled;
        mreset(identity);
        PullMatrix(scaled.data, identity.data, deltaMatrix.data, ratio);
        deltaPosition * ratio;
        vmmul(pNewPos, deltaPosition, pMat);
        mmmul(pNewMat, pMat, scaled.data);
        vadd(pNewPos, pNewPos, pPos);
        return true;
    }

    Animation::Header* ZMovementBase::GetAnimHeaderFromVariation(ZAnimVariationHandle handle)
    {
        return m_pPlayer->GetAnimHeaderFromVariation(handle,
                    static_cast<uint8_t>(m_pPlayer->m_iAnimVariationFlags),
                    g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
    }

    void ZMovementBase::InitAnimGroundMovement(Animation::Header* pHeader, float fFrame)
    {
        // PC 0x524C70.
        if (pHeader)
            m_pPlayer->GetGroundBoneAnimMatPos(&m_mGroundMovement, &m_vGroundMovement, pHeader, fFrame, false);
        else
        {
            ResetMatrix(m_mGroundMovement.data);
            m_vGroundMovement.Reset();
        }
        m_fGroundMovementLastFrame = fFrame;
    }

    void ZMovementBase::GetAnimGroundMovement(Animation::Header* pHeader, float fFrame, const float* pMat,
        const float* pPos, float* pNewMat, float* pNewPos, float* pMovement, bool bMirror)
    {
        // PC 0x525560: sample ground transform, subtract the previous sample, convert through input mat.
        ZMat3x3 sample;
        ZVector3 samplePos;
        m_pPlayer->GetGroundBoneAnimMatPos(&sample, &samplePos, pHeader, fFrame, bMirror);
        ZVector3 delta = samplePos - m_vGroundMovement;
        vmtmul(delta, m_mGroundMovement.data);
        ZMat3x3 relative;
        mmtmul(relative.data, sample.data, m_mGroundMovement.data);
        mmmul(pNewMat, relative.data, pMat);
        vmmul(pNewPos, delta, pMat);
        vadd(pNewPos, pNewPos, pPos);
        m_mGroundMovement = sample;
        m_vGroundMovement = samplePos;
        m_fGroundMovementLastFrame = fFrame;
        vsub(pMovement, pNewPos, pPos);
    }

    bool ZMovementBase::ChangeDimensions(float*, float*, const float*, const float*) const { return false; }

    ZAnimVariationHandle ZMovementBase::FindAnimHandle(const char* pszName) const
    {
        ZAnimVariationHandle handle;
        if (m_pPlayer)
            m_pPlayer->m_TemplateNames.FindAnimVariationHandle(handle, pszName);
        return handle;
    }

    float ZMovementBase::FrameDelta() const
    {
        // PC 0x524A10.
        return m_fDeltaFrameTime != 0.0f ? m_fDeltaFrameTime : g_pSysInterface->DeltaFrameTime;
    }

    float ZMovementBase::FrameScale() const { return FrameDelta() * 60.0f; }
}
