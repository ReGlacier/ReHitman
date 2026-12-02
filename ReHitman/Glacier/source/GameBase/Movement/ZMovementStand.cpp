#include <Glacier/GameBase/Movement/ZMovementStand.h>

namespace Glacier
{
    STATIC_CLASS_VAR_IMPL_EZ(ZMovementStand, RTP::ZPropertyInfo, Info,
            (RTP::ZPropertyInfo{nullptr, &ZMovementBase::Info, "ZMovementStand"}));

    namespace
    {
        void ResolveStandAnim(ZMovementBase& movement, ZAnimVariationDefs& anim, const char* pszName)
        {
            anim.m_hAnim = movement.FindAnimHandle(pszName);
            anim.m_pHeader = anim.m_hAnim.IsValid() ? movement.GetAnimHeaderFromVariation(anim.m_hAnim) : nullptr;
            anim.SetAnimProperties();
        }
    }

    ZMovementStand::ZMovementStand(ZPlayer* pPlayer, uint32_t lType)
        : ZMovementBase(pPlayer, lType)
        , m_StandPose{}
        , m_StandNormal{}
        , m_DragAmbient{}
        , m_SneakStand{}
    {
        m_StandPose.m_hAnim.iIndex = -1;
        m_StandNormal.m_hAnim.iIndex = -1;
        m_DragAmbient.m_hAnim.iIndex = -1;
        m_SneakStand.m_hAnim.iIndex = -1;
    }

    ZMovementStand::~ZMovementStand() = default;

    const RTP::ZPropertyInfo& ZMovementStand::GetProperties() const { return Info; }

    void ZMovementStand::GetAnims()
    {
        ResolveStandAnim(*this, m_StandPose, "Std_Pose");
        ResolveStandAnim(*this, m_StandNormal, "/Movement/Stand/Normal");
        ResolveStandAnim(*this, m_DragAmbient, "/Drag/Ambient");
        ResolveStandAnim(*this, m_SneakStand, "/Movement/Sneak/Stand");
    }

    float ZMovementStand::GetActiveAnim(Animation::Header** ppHeader, const float*, const float*,
        const float*, const float*, int& lMode)
    {
        const ZAnimVariationDefs* anim = &m_StandNormal;
        if (!anim->m_pHeader)
            anim = &m_StandPose;
        *ppHeader = anim->m_pHeader;
        lMode = 0;
        return m_fAnimPrc;
    }
}
