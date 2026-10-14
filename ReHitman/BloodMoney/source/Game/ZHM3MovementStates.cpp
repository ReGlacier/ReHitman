#include <BloodMoney/Game/ZHM3MovementStates.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        void CopyTransform(const float* mat, const float* pos, float* newMat, float* newPos)
        {
            std::memcpy(newMat, mat, sizeof(float) * 9);
            std::memcpy(newPos, pos, sizeof(float) * 3);
        }
        using namespace Glacier::RTP;
        ZDataProperty<int32_t> RagdollCount{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementDead, m_iRagdollPositions)};
        ZDataProperty<float[2][3]> RagdollPositions{
            .m_Node = {.m_Next = RagdollCount, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_2_3,
            .m_Offset = CLASS_PROPERTY(ZHM3MovementDead, m_RagdollPositions)};
    }
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementGuideToMatPos, Glacier::RTP::ZPropertyInfo, Info,
            (Glacier::RTP::ZPropertyInfo{nullptr, &Glacier::ZMovementBase::Info, nullptr}));
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementDead, Glacier::RTP::ZPropertyInfo, Info,
            (Glacier::RTP::ZPropertyInfo{RagdollPositions, &Glacier::ZMovementBase::Info, nullptr}));
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementCutsequence, Glacier::RTP::ZPropertyInfo, Info,
            (Glacier::RTP::ZPropertyInfo{nullptr, &Glacier::ZMovementBase::Info, nullptr}));
    STATIC_CLASS_VAR_IMPL_EZ(ZHM3MovementDialog, Glacier::RTP::ZPropertyInfo, Info,
            (Glacier::RTP::ZPropertyInfo{nullptr, &Glacier::ZMovementStand::Info, nullptr}));

    ZHM3MovementGuideToMatPos::ZHM3MovementGuideToMatPos(ZHitman3* hitman, uint32_t type)
        : Glacier::ZMovementBase(hitman, type), m_bGuideActive(false),
          m_bUseSphereColi(true), m_bPosReached(false) {}
    ZHM3MovementGuideToMatPos::~ZHM3MovementGuideToMatPos() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementGuideToMatPos::GetProperties() const { return Info; }
    bool ZHM3MovementGuideToMatPos::WantControl(const float*, const float*, const float*) { return m_bGuideActive; }
    void ZHM3MovementGuideToMatPos::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed)
    {
        GetActiveAnimMovement(mat, pos, newMat, newPos);
        Glacier::vsub(speed, newPos, pos);
        if (m_bUseSphereColi)
            CheckCollision(mat, pos, newMat, newPos, speed);
    }
    void ZHM3MovementGuideToMatPos::RemoveControl() { m_bGuideActive = false; m_bPosReached = true; }
    void ZHM3MovementGuideToMatPos::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    {
        if (m_pGuideAnim && animation->header == m_pGuideAnim)
            m_bGuideActive = false;
    }
    bool ZHM3MovementGuideToMatPos::GuideToMatPos(const float* mat, const float* pos,
        Glacier::Animation::Header* animation, float lastFrame)
    {
        // PC 0x620250 has a stored completion bool, not the PS2 bool* argument.
        ZASSERT(m_pPlayer->IsDerivedFrom<ZHitman3>());
        m_bGuideActive = true;
        std::memcpy(m_mTo.data, mat, sizeof(m_mTo.data));
        m_vTo = pos;
        m_pGuideAnim = animation;
        m_bPosReached = false;
        if (lastFrame <= 0.0f)
            lastFrame = static_cast<float>(animation->m_Frames - 1);
        if (m_pPlayer->ActivateAnimSegment(animation, 4129, 0.0f, lastFrame, 1.0f))
        {
            m_pPlayer->SetActiveAnimDestination(m_mTo.data, m_vTo.Get(), lastFrame - 1.0f);
            return true;
        }
        m_bPosReached = true;
        m_bGuideActive = false;
        return false;
    }
    void ZHM3MovementGuideToMatPos::LoadSave(Glacier::ISerializerStream& stream, bool saving)
    {
        stream.Exchange("m_bGuideActive", m_bGuideActive);
        stream.Exchange("m_bUseSphereColi", m_bUseSphereColi);
        stream.ExchangeArray("m_mTo", m_mTo.data, 9);
        stream.ExchangeArray("m_vTo", m_vTo.Get(), 3);
        stream.Exchange("m_bPosReached", m_bPosReached);
        int32_t index = -1;
        if (saving)
        {
            for (int32_t i = 0; i < 4; ++i)
                if (m_pPlayer->Model()->m_ActiveAnims[i].header == m_pGuideAnim) { index = i; break; }
        }
        else index = 0;
        stream.Exchange("GuideAnim", index);
        if (!saving)
            m_pGuideAnim = index <= -1 ? nullptr : m_pPlayer->Model()->m_ActiveAnims[index].header;
        int32_t n = saving ? index : 0;
        stream.Exchange("n", n);
    }

    ZHM3MovementDead::ZHM3MovementDead(ZHitman3* hitman, uint32_t type)
        : Glacier::ZMovementBase(hitman, type), m_iRagdollPositions(0), m_pHitman(hitman) {}
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementDead::GetProperties() const { return Info; }
    bool ZHM3MovementDead::WantControl(const float*, const float*, const float*) { return m_pHitman->IsDead(); }
    void ZHM3MovementDead::GotControl() { m_pHitman->SetMovePoolWeight(2.0f); }
    void ZHM3MovementDead::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed)
    {
        if (!m_pHitman->GetBoneModifier()->IsRagdollActive())
        {
            CopyTransform(mat, pos, newMat, newPos);
            return;
        }
        Glacier::ZMat3x3 root;
        Glacier::ZVector3 position;
        m_pHitman->GetIKBoneMatPos(m_pHitman->PelvisBoneIndex(), root, position);
        m_pHitman->GetRootMatPos(root, position);
        position.y += m_pHitman->GetCenterHeight() * 0.5f;
        std::memcpy(newMat, root.data, sizeof(root.data));
        std::memcpy(newPos, position.Get(), sizeof(float) * 3);
        Glacier::vsub(speed, newPos, pos);
        CalcNewPosAndSpeed(mat, pos, newMat, newPos, speed);
        Glacier::ZVector3 averaged(newPos);
        if (m_iRagdollPositions > 0) averaged += Glacier::ZVector3(m_RagdollPositions[0]);
        if (m_iRagdollPositions > 1) averaged += Glacier::ZVector3(m_RagdollPositions[1]);
        averaged = averaged * (1.0f / static_cast<float>(m_iRagdollPositions + 1));
        std::memcpy(m_RagdollPositions[1], m_RagdollPositions[0], sizeof(m_RagdollPositions[0]));
        std::memcpy(m_RagdollPositions[0], newPos, sizeof(m_RagdollPositions[0]));
        if (++m_iRagdollPositions > 2) m_iRagdollPositions = 2;
        std::memcpy(newPos, averaged.Get(), sizeof(float) * 3);
    }

    ZHM3MovementCutsequence::ZHM3MovementCutsequence(ZHitman3* hitman, uint32_t type)
        : Glacier::ZMovementBase(hitman, type), m_pHitman(hitman) {}
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementCutsequence::GetProperties() const { return Info; }
    bool ZHM3MovementCutsequence::WantControl(const float*, const float*, const float*)
    { return !m_pHitman->GetDialog() && m_pHitman->IsInCutsequence(); }
    void ZHM3MovementCutsequence::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed)
    { CalcNewPosAndSpeed(mat, pos, newMat, newPos, speed); CheckCollision(mat, pos, newMat, newPos, speed); }

    ZHM3MovementDialog::ZHM3MovementDialog(ZHitman3* hitman, uint32_t type)
        : Glacier::ZMovementStand(hitman, type), m_pHitman(hitman) {}
    const Glacier::RTP::ZPropertyInfo& ZHM3MovementDialog::GetProperties() const { return Info; }
    bool ZHM3MovementDialog::WantControl(const float*, const float*, const float*) { return m_pHitman->GetDialog(); }
    void ZHM3MovementDialog::Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed)
    { CopyTransform(mat, pos, newMat, newPos); Glacier::vreset(speed); }
}
