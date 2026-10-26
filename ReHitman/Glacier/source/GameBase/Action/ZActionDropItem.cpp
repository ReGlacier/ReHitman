#include <Glacier/GameBase/Action/ZActionDropItem.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/IK/ZIKHAND.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Glacier
{
    ZActionDropItem::ZActionDropItem(uint32_t actionId, ZLNKWHANDS* pActor, ZIKHAND* pHand, Animation::Header* pAnimDropItem)
        : ZLnkAction(actionId),
          m_pActor(pActor),
          m_pHand(pHand),
          m_pAnimDropItem(pAnimDropItem)
    {
        ZASSERT(m_pHand);
        ZASSERT(m_pActor);
    }

    ZActionDropItem::~ZActionDropItem() = default;

    bool ZActionDropItem::Execute()
    {
        // VERIFIED WITH PC AT 0x520E50
        auto* item = m_pHand->GetItem();
        ZASSERT(item && item->IsDerivedFrom<ZItem>());
        if (!m_pAnimDropItem)
            return CallBack();

        auto* animation = m_pActor->ActivateAnim(m_pAnimDropItem, 1);
        const auto callback = static_cast<Animation::ActiveAnimation::CallBack_t>(
            &ZIKLNKOBJ::CallBackLnkActionBone);
        animation->AddCallBackAlways(10.0f, callback, 0);
        return true;
    }

    bool ZActionDropItem::CallBack()
    {
        // VERIFIED WITH PC AT 0x520EC0
        auto* item = m_pHand->GetItem();
        ZASSERT(item && item->IsDerivedFrom<ZItem>());
        m_pHand->Remove(m_pActor, 0.0f, ZIKCALLBACK{});
        m_pActor->AttachItemToHand(m_pHand, 0);
        item->SetState(eIS_NORMAL, nullptr);
        m_pActor->PerformDrop(item, true, false);
        return false;
    }

    const char* ZActionDropItem::Name() const
    {
        return "ZActionDropItem";
    }

    bool ZActionDropItem::SupportsLoadSave()
    {
        return (m_lActionId == 9 || m_lActionId == 10) && !strcmp(Name(), "ZActionDropItem");
    }

    void ZActionDropItem::LoadSave(ISerializerStream& stream, bool bSaving)
    {
        ZLnkAction::LoadSave(stream, bSaving);
        stream.Exchange("pActor", m_pActor);
        int32_t handId = m_pHand == &m_pActor->m_LHand ? 1 : 2;
        stream.Exchange("handID", handId);
        m_pHand = handId == 1 ? &m_pActor->m_LHand : &m_pActor->m_RHand;
        stream.Exchange("m_pAnimDropItem", m_pAnimDropItem);
    }

    ZIKHAND* ZActionDropItem::GetHand() const
    {
        return m_pHand;
    }
}
