#include <BloodMoney/Game/Actions/ZHM3ActionControlRuntimeActions.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/ZHitmanWeaponStorage.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Items/ZItemWatch.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Prim/ZPrimHandle.h>
#include <Glacier/Render/Prim/SPrimObjectHeader.h>
#include <Glacier/Render/Prim/SPrimDrawSetup.h>
#include <Glacier/Render/Prim/SPrimHeaderStrip.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        ZHM3GameData* Game() { return static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
        Glacier::Animation::Header* Resolve(ZHitman3* hitman, Glacier::ZAnimVariationHandle handle)
        { return hitman->GetAnimHeaderFromVariation(handle, static_cast<uint8_t>(hitman->m_iAnimVariationFlags),
            Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)); }
    }
    // PC 0x60B790 / 0x6129F0 / 0x612AB0, vtable 0x792A0C.
    ZHitmanPutDownSuitcase::ZHitmanPutDownSuitcase(uint32_t id)
        : ZHitmanAction(id), m_pAnimation(nullptr), m_nCallback(0) {}
    const char* ZHitmanPutDownSuitcase::Name() const { return "ZHitmanPutDownSuitcase"; }
    bool ZHitmanPutDownSuitcase::Execute()
    {
        m_pHitman->DisableControls(false); m_pItem = m_pHitman->GetLHandItem();
        if (!m_pItem) return false;
        ZASSERT(m_pAnimation); m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1);
        ZASSERT(m_pBoneAnim); ZASSERT(m_pHitman);
        int frame = Glacier::Animation::instance->GetFrameFromMetaValue(m_pAnimation->m_MetaDataOffset, 18, nullptr);
        if (frame == -1) frame = 12;
        AddCallBack(static_cast<float>(frame), 1); AddCallBack(static_cast<float>(m_pAnimation->m_Frames - 1), 1);
        return true;
    }
    bool ZHitmanPutDownSuitcase::CallBack()
    {
        if (m_nCallback) return false;
        m_pHitman->DetachItemFromLeftHand(m_pItem);
        Glacier::ZVector3 hitman{}; m_pHitman->GetRootPoint(hitman);
        Glacier::ZMat3x3 matrix; Glacier::ZVector3 position;
        m_pItem->GetMainItemRootTM(matrix, position);
        auto* bounds = m_pItem->IsDerivedFrom<ZHM3ItemContainer>()
            ? static_cast<ZHM3ItemContainer*>(m_pItem)->m_pGround->BaseGeom() : m_pItem->BaseGeom();
        auto* prim = Glacier::ZPrimControlBase::Instance();
        const auto* header = static_cast<const Glacier::SPrimHeader*>(prim->GetPrimData(bounds->Prim()));
        Glacier::ZVector3 minimum, maximum;
        if (header->lType == 7)
        {
            const auto* object = static_cast<const Glacier::SPrimObjectHeader*>(prim->GetPrimData(bounds->Prim()));
            minimum = object->vMin; maximum = object->vMax;
        }
        else
        {
            ZASSERT(header->lType < 2);
            Glacier::ZPrimHandle handle; handle.m_lHandleValue = bounds->Prim();
            const auto* draw = handle.Get<Glacier::SPrimDrawSetup>();
            const auto* strip = static_cast<const Glacier::SPrimHeaderStrip*>(prim->GetPrimData(draw->lTempHeader));
            minimum = strip->vMin; maximum = strip->vMax;
        }
        bounds->GetRootPoint(minimum); bounds->GetRootPoint(maximum);
        const auto first = minimum;
        Glacier::vmin(minimum, maximum); Glacier::vmax(maximum, first);
        auto halfSize = maximum - minimum; Glacier::vscalar(halfSize, 0.5f);
        auto center = maximum - halfSize; const auto offset = position - center;
        center.y = halfSize.y + hitman.y; position = center + offset;
        if (m_pHitman->IsFirstPersonCamera() || matrix.data[4] < 0.99000001f)
        { matrix.YAxis() = Glacier::ZVector3(0.0f, 1.0f, 0.0f); matrix.data[1] = 0.0f; matrix.data[7] = 0.0f; }
        m_pItem->SetRootTM(matrix, position);
        if (m_pHitman->IsInElevator())
        {
            auto* elevator = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(m_pHitman->m_rContainingElevator));
            float deltaY = 0.0f;
            m_pHitman->SendCommand(elevator, Glacier::g_pEngineData->RegisterZMsg("RequestDeltaY", 0, __FILE__, __LINE__), &deltaY);
            m_pItem->GetMainItemRootTM(matrix, position); position.y += deltaY;
            m_pItem->MakeDynamic(false); elevator->AttachGeom(m_pItem, true); m_pItem->SetRootTM(matrix, position);
        }
        ++m_nCallback; return true;
    }
    void ZHitmanPutDownSuitcase::Terminate() { m_pHitman->EnableControls(); }
    bool ZHitmanPutDownSuitcase::AnimEnd(Glacier::Animation::ActiveAnimation* animation) { return m_pBoneAnim == animation; }

    // PC 0x60BB20, vtable 0x792B44.
    ZHitmanActionPlaceItemToPos::ZHitmanActionPlaceItemToPos(uint32_t id)
        : ZHitmanAction(id), m_pItem(nullptr), m_pTarget(nullptr), m_bUseDestination(false), m_pAnimation(nullptr),
          m_bEnablePickup(false), m_nCommand(42), m_pReceiver(nullptr) { m_pBoneAnim = nullptr; }
    const char* ZHitmanActionPlaceItemToPos::Name() const { return "ZHitmanActionPlaceItemToPos"; }
    // PC 0x60BBB0.
    void ZHitmanActionPlaceItemToPos::CalculateDestination(Glacier::ZVector3& target)
    {
        Glacier::ZVector3 position{}; m_pHitman->GetRootPoint(position); target.y = position.y;
        auto difference = position - target; difference.y = 0.0f;
        auto direction = difference; Glacier::vnorm(direction);
        Glacier::ZMat3x3 matrix; Glacier::createmat(matrix, direction, nullptr);
        Glacier::vscalar(direction, 40.0f); position += direction - difference;
        m_pHitman->SetActiveAnimDestination(matrix, position, 5.0f);
    }
    bool ZHitmanActionPlaceItemToPos::Execute()
    {
        ZASSERT(m_pItem); ZASSERT(m_pTarget || m_bUseDestination); m_pHitman->DisableControls(false);
        const char* name = m_pItem->GetItemTemplate()->Name();
        if (Glacier::cstrcmp(name, "suitcase") || Glacier::cstrcmp(name, "briefcase"))
        {
            const bool m06 = Glacier::cstrcmp(Game()->m_LevelLinking.GetCurrentLevelName(), "M06") != nullptr;
            const bool m12 = Glacier::cstrcmp(Game()->m_LevelLinking.GetCurrentLevelName(), "M12") != nullptr;
            if (m06 || m12)
            {
                m_pAnimation = m_pHitman->GetAnimHeaderFromHandleName("/_Special/Put_Suitcase"); ZASSERT(m_pAnimation);
                m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 32769); m_fCallbackFrame = 24.0f;
            }
            else
            {
                m_pAnimation = m_pHitman->GetAnimHeaderFromHandleName("/Hero_Generic/PutDown_Suitcase"); ZASSERT(m_pAnimation);
                m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1); m_fCallbackFrame = 18.0f;
            }
        }
        else
        {
            m_pAnimation = Resolve(m_pHitman, m_pHitman->GetRHandItem() == m_pItem
                ? m_pHitman->m_pPickupItemRight : m_pHitman->m_pPickupItemLeft);
            Glacier::ZMat3x3 matrix; Glacier::ZVector3 position;
            if (m_bUseDestination) { matrix = m_mDestination; position = m_vDestination; }
            else m_pTarget->GetMatPos(matrix, position);
            m_pHitman->GetLocalMatPos(matrix, position);
            const float height = 100.0f - position.y;
            m_fCallbackFrame = 0.0f;
            float first, last;
            if (height < -15.0f) { first = 135.0f; last = 180.0f; m_fCallbackFrame = 156.0f; }
            else if (height < 5.0f) { first = 90.0f; last = 135.0f; m_fCallbackFrame = 113.0f; }
            else if (height < 30.0f) { first = 45.0f; last = 90.0f; m_fCallbackFrame = 68.0f; }
            else { first = 0.0f; last = 45.0f; m_fCallbackFrame = 20.0f; }
            m_pBoneAnim = m_pHitman->ActivateAnimSegment(m_pAnimation, 1, first, last, 1.0f);
        }
        if (!m_pBoneAnim) return CallBack();
        if (!m_bUseDestination)
        { Glacier::ZVector3 target{}; m_pTarget->GetRootPoint(target); CalculateDestination(target); }
        AddCallBack(m_fCallbackFrame, 1); return true;
    }
    bool ZHitmanActionPlaceItemToPos::CallBack()
    {
        ZASSERT(m_pItem);
        if (m_pHitman->GetRHandItem() == m_pItem) m_pHitman->SlipRHandItem(); else m_pHitman->SlipLHandItem();
        m_pHitman->PerformDrop(m_pItem, false, false); m_pHitman->OnReleaseItemFromHands(m_pItem);
        if (Game()->m_OSD)
        { ZASSERT(m_pItem->IsDerivedFrom<Glacier::ZItem>()); Game()->m_OSD->ActionDropItem(m_pItem); }
        if (m_bUseDestination) m_pItem->Place(m_mDestination, m_vDestination);
        else
        {
            Glacier::ZVector3 position{}; m_pTarget->GetRootPoint(position);
            const auto matrix = m_pTarget->Mat(); m_pItem->SetRootTM(matrix, position);
        }
        m_pItem->EnablePickup(m_bEnablePickup);
        if (auto* watch = static_cast<Glacier::ZItemWatch*>(m_pItem->FindEvent("ItemWatch"))) watch->OnPutdown();
        return false;
    }
    void ZHitmanActionPlaceItemToPos::Terminate()
    {
        m_pHitman->EnableControls();
        if (m_nCommand != 42 && m_pReceiver && m_nCommand == 36)
            if (auto* storage = static_cast<ZHitmanWeaponStorage*>(m_pReceiver->FindEvent("ZHitmanWeaponStorage")))
                if (m_pItem) storage->PlaceWeaponInStorage(static_cast<ZHM3ItemWeapon*>(m_pItem));
    }
}
