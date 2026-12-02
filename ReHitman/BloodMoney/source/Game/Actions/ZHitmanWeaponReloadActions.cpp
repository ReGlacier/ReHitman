#include <BloodMoney/Game/Actions/ZHitmanWeaponReloadActions.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/IK/ZIKHAND.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    const char* ZHitmanActionReloadItem::Name() const { return "ZHitmanActionReloadItem"; }
    bool ZHitmanActionReloadItem::SupportsLoadSave()
    { return GetActionId()==13 && !std::strcmp(Name(),"ZHitmanActionReloadItem"); }
    void ZHitmanActionReloadItem::LoadSave(Glacier::ISerializerStream& stream,bool saving)
    { Glacier::ZActionReloadItem::LoadSave(stream,saving); }
    void ZHitmanActionReloadItem::Terminate()
    {
        auto* owner=static_cast<ZHitman3*>(GetActor());
        if (!owner->IsDualWeaponInBothHands() || GetActionId()==12) owner->m_bReloadIng=false;
        owner->m_DontAnimateAttachers=0;
        if (owner->m_bFakeScopeMode)
        {
            owner->m_bFakeScopeMode=false;
            owner->m_pCameraControl->SetCameraMode(eCameraMode_Scope);
            owner->m_bCameraToggleAllowed=true;
        }
        Glacier::ZActionReloadItem::Terminate();
    }

    ZHitmanActionChamberItem::ZHitmanActionChamberItem(uint32_t id,Glacier::ZLNKWHANDS* actor,Glacier::ZIKHAND* hand)
        : ZLnkAction(id),m_pActor(actor),m_pHand(hand),m_pItem(nullptr),m_pAnimation(nullptr)
    {
    }
    const char* ZHitmanActionChamberItem::Name() const { return "ZHitmanActionChamberItem"; }
    bool ZHitmanActionChamberItem::SupportsLoadSave()
    { return (GetActionId()==14 || GetActionId()==15) && !std::strcmp(Name(),"ZHitmanActionChamberItem"); }
    bool ZHitmanActionChamberItem::Update() { return true; } // PC slot 4 -> 0x580400
    bool ZHitmanActionChamberItem::Execute()
    {
        auto* item=m_pHand->GetItem();
        if (!item) return true;
        if (auto* weapon=Glacier::geom_cast<ZHM3ItemWeapon>(item))
        {
            m_pItem=weapon;
            auto* ground=Glacier::geom_cast<Glacier::ZLNKOBJ>(weapon->FindGeom("Ground01",nullptr));
            if (ground)
            {
                Glacier::Animation::Header* animation=nullptr;
                if (auto* hitman=Glacier::geom_cast<ZHitman3>(m_pActor))
                    animation=m_pHand==m_pActor->GetRHand() ? hitman->m_RHandWeaponInfo.m_pAnimChamberWeapon : hitman->m_LHandWeaponInfo.m_pAnimChamberWeapon;
                else
                {
                    ground->ActivateAnim(weapon->m_pAnimChamber,1);
                    if (const char* name=weapon->GetAnimNameActorChamber()) animation=m_pActor->GetAnim(name);
                }
                if (animation)
                {
                    m_pAnimation=m_pActor->ActivateAnim(animation,1);
                    const float frame=static_cast<float>((animation->m_Frames-1)*0.5);
                    m_pAnimation->AddCallBack(frame,
                        static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(&Glacier::ZIKLNKOBJ::CallBackLnkActionBone),
                        0,Glacier::Animation::ActiveAnimation::CALL_ALWAYS,0);
                    weapon->SetState(Glacier::IS_EXTRA2,nullptr);
                    return true;
                }
            }
            ChamberWeapon(weapon);
        }
        return false;
    }
    bool ZHitmanActionChamberItem::CallBack() { ChamberWeapon(m_pItem); return false; }
    void ZHitmanActionChamberItem::ChamberWeapon(ZHM3ItemWeapon* weapon)
    {
        ZASSERT(weapon && weapon->IsDerivedFrom<Glacier::ZItemWeapon>());
        ZASSERT(weapon->GetAmmoTemplate());
        weapon->SetBulletInChamber(true);
        const auto message=Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg("ChamberDone",0,__FILE__,__LINE__);
        m_pActor->SendCommand(message,nullptr,nullptr);
    }
    void ZHitmanActionChamberItem::LoadSave(Glacier::ISerializerStream& stream,bool saving)
    {
        Glacier::ZLnkAction::LoadSave(stream,saving);
        stream.Exchange("pActor",m_pActor);
        ZASSERT(m_pActor && m_pActor->IsDerivedFrom<Glacier::ZLNKWHANDS>());
        int32_t hand=0;
        if (saving)
        {
            hand=m_pHand==m_pActor->GetRHand()?1:(m_pHand==m_pActor->GetLHand()?2:0);
            ZASSERT(hand);
        }
        stream.Exchange("handID",hand);
        if (hand==1) m_pHand=m_pActor->GetRHand();
        else if (hand==2) m_pHand=m_pActor->GetLHand();
        else ZASSERT(false);
        stream.Exchange("pItem",m_pItem);
        ZASSERT(!m_pItem || m_pItem->IsDerivedFrom<ZHM3ItemWeapon>());
        auto* model=m_pActor->Model();
        // PC 0x521910 uses integer address arithmetic even on load. Do not
        // subtract an unwritten/unrelated C++ pointer before reading the saved index.
        int32_t index=0;
        if (saving)
        {
            index=-1;
            for (int32_t i=0;i<4;++i)
                if (m_pAnimation==&model->m_ActiveAnims[i]) { index=i; break; }
            ZASSERT(index>=0);
        }
        stream.Exchange("activeAnimIndex",index);
        ZASSERT(index>=0 && index<4);
        m_pAnimation=index>=0 && index<4 ? &model->m_ActiveAnims[index] : nullptr;
    }
}
