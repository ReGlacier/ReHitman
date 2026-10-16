#include <BloodMoney/Game/Actions/ZHitmanActionBalconyJump.h>
#include <BloodMoney/Game/Actions/ZHitmanActionChangeClothesFromBody.h>
#include <BloodMoney/Game/Actions/ZHitmanActionChangeClothesFromBundle.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3AccessoryGeom.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZAttachGeomToBone.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_bUseAction, 0x779);
    RE_VERIFY_OFFSET(ZHitman3, m_Actions, 0x102C);
    RE_VERIFY_OFFSET(ZHitman3::Actions, m_bChangingClothes, 0);
    RE_VERIFY_OFFSET(ZHitman3, m_bBloodyDress, 0x1344);
    RE_VERIFY_OFFSET(ZHitman3, m_aAccessoryGeoms, 0xFDC);
    RE_VERIFY_OFFSET(ZHitman3, m_iNumAccessoryGeoms, 0xFF4);
    RE_VERIFY_OFFSET(ZHitman3, m_pAnimJumpBalcony, 0xEA8);

    namespace
    {
        ZHM3GameData& Game() { return *static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
        const auto Callback = static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(
            &Glacier::ZIKLNKOBJ::CallBackLnkActionBone);

        // PC 0x606550. The original register-only input is the changing Hitman.
        ZHM3ClothBundle* CreateNewClothBundle(ZHitman3& hitman)
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            hitman.GetRootTM(matrix, position);
            auto* bundle = hitman.m_pCurrentSuit->GetClothBundle();
            if (bundle)
            {
                bundle->PlaceOnLevel(matrix.data, position.Get());
                bundle->m_bBloody = hitman.m_bBloodyDress;
                bundle->SetAccessoryGeoms(hitman.m_aAccessoryGeoms);
                bundle->m_iNumAccessoryGeoms = hitman.m_iNumAccessoryGeoms;
                if (auto* level = Game().m_LevelControl) level->OnDropHitmanClothBundle(bundle);
            }
            return bundle;
        }
        void NotifyClothesChanged()
        {
            if (auto* list = Glacier::ZLIST::m_TrackLinkObjectsInstance)
            {
                const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                    "Hitman_ChangedClothes", 0, __FILE__, __LINE__);
                list->SendCommandRecursive(message, nullptr, nullptr);
            }
        }
        void AddChangeCallbacks(Glacier::Animation::ActiveAnimation& animation, Glacier::Animation::Header& header)
        {
            const auto first = Glacier::Animation::instance->GetFrameFromMetaValue(header.m_MetaDataOffset, 1, nullptr);
            const auto last = Glacier::Animation::instance->GetFrameFromMetaValue(header.m_MetaDataOffset, 5, nullptr);
            animation.AddCallBack(static_cast<float>(last - first), Callback, 0,
                Glacier::Animation::ActiveAnimation::CALL_ONCE, 0);
            animation.AddCallBack(50.0f, Callback, 0, Glacier::Animation::ActiveAnimation::CALL_ONCE, 0);
        }
        bool UpdateClothesChange(ZHitman3& hitman, int32_t callbackStage)
        {
            // PC 0x6064A0 / 0x5F6DE0. Stage <2 suppresses interruption.
            const bool extended = (hitman.m_CurrentStatusExtended & 0x180800u) != 0
                && (hitman.m_CurrentStatus & 0x1E01Fu) == 0;
            if (((hitman.m_CurrentStatus & 0x1E07Fu) == 0 && !extended) || callbackStage < 2)
                return true;
            hitman.StopAllAnims(false);
            return false;
        }
        void EndClothesChange(ZHitman3& hitman)
        {
            Game().m_Gui->Enable();
            hitman.m_Actions.m_bChangingClothes = false;
            hitman.OnFirstPersonModeForceThirdPersonModeLeave();
        }
    }

    ZHitmanActionChangeClothesFromBody::ZHitmanActionChangeClothesFromBody(ZHitman3* hitman)
        : ZHitmanAction(ActionId), m_pActionHitman(hitman), m_pActor(nullptr),
          m_pAnimation(nullptr), m_pSuit(nullptr), m_iCallbackStage(0), m_pChangeAnimation(nullptr)
    {
    }
    const char* ZHitmanActionChangeClothesFromBody::Name() const { return "ZHitmanActionChangeClothesFromBody"; }
    bool ZHitmanActionChangeClothesFromBody::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    {
        return m_pChangeAnimation == animation;
    }
    bool ZHitmanActionChangeClothesFromBody::Execute()
    {
        ZASSERT(m_pAnimation && m_pSuit && m_pActionHitman);
        ZASSERT(m_pActor && m_pActor->IsDerivedFrom<ZHM3Actor>());
        if (m_pActor->IsAwake()) return false;
        m_pChangeAnimation = m_pActionHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f,
            static_cast<float>(m_pAnimation->m_Frames - 1), 1.0f);
        if (!m_pChangeAnimation) return false;
        ZASSERT(m_pHitman);
        AddChangeCallbacks(*m_pChangeAnimation, *m_pAnimation);
        m_pActionHitman->DisableControls(false);
        m_pActionHitman->m_bUseAction = true;
        m_pActionHitman->m_Actions.m_bChangingClothes = true;
        m_pActionHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        return true;
    }
    bool ZHitmanActionChangeClothesFromBody::CallBack()
    {
        if (m_iCallbackStage == 0)
        {
            // PC performs the ZGROUP identity check before the subsequent null test.
            if (!m_pSuit->IsDerivedFrom<Glacier::ZGROUP>())
            {
                m_pActionHitman->EnableControls();
                return false;
            }
            if (m_pSuit)
            {
                m_pActor->DisablePickupClothes();
                CreateNewClothBundle(*m_pActionHitman);
                // The PC limit is count >3, so its fourth scratch record is retained.
                // Scratch capacity does not alter either object's three-record layout.
                SAccessoryGeom accessories[4]{};
                int8_t count = 0;
                if (m_pActor->BaseGeom()->ChkEvents()
                    && reinterpret_cast<std::intptr_t>(m_pActor->m_pExData) != -2)
                {
                    auto& events = m_pActor->m_pExData->_Events;
                    Glacier::ZGeomEventListBuffers::ValueRun run{};
                    events.InitValueRun(run);
                    auto reference = events.GetValueFromValueRun(run);
                    while (!run.m_bFin)
                    {
                        auto* event = Glacier::ZEventBase::RefToPtr(reference);
                        if (event && event->EventName() && Glacier::strcasecmp(event->EventName(), "AttachGeomToBone") == 0)
                        {
                            if (count > 3) break;
                            auto* attachment = static_cast<Glacier::ZAttachGeomToBone*>(event);
                            auto* geom = Glacier::ZGEOM::RefToPtr(attachment->m_rGeom);
                            if (geom && geom->IsDerivedFrom<ZHM3AccessoryGeom>())
                            {
                                attachment->Detach();
                                accessories[count].rGeom = attachment->m_rGeom;
                                accessories[count].iBoneId = attachment->m_iBoneId;
                                ++count;
                            }
                        }
                        events.NextValueRun(run);
                        reference = events.GetValueFromValueRun(run);
                    }
                }
                m_pActionHitman->ChangeIntoNewClothes(m_pSuit, m_pActor,
                    (m_pActor->m_LoadSaveMask & 0x80u) != 0, accessories, count);
                m_pActor->OnChangeNude();
                NotifyClothesChanged();
            }
        }
        else if (m_iCallbackStage == 1)
        {
            m_pActionHitman->EnableControls();
            Game().m_Gui->Disable(false);
        }
        ++m_iCallbackStage;
        return true;
    }
    bool ZHitmanActionChangeClothesFromBody::Update() { return UpdateClothesChange(*m_pActionHitman, m_iCallbackStage); }
    void ZHitmanActionChangeClothesFromBody::Terminate() { EndClothesChange(*m_pActionHitman); }

    ZHitmanActionChangeClothesFromBundle::ZHitmanActionChangeClothesFromBundle(ZHitman3* hitman)
        : ZHitmanAction(ActionId), m_pActionHitman(hitman), m_iCallbackStage(0), m_pChangeAnimation(nullptr)
    {
        // Animation, bundle and suit are supplied by the native start helper.
    }
    const char* ZHitmanActionChangeClothesFromBundle::Name() const { return "ZHitmanActionChangeClothesFromBundle"; }
    bool ZHitmanActionChangeClothesFromBundle::AnimEnd(Glacier::Animation::ActiveAnimation* animation)
    {
        return m_pChangeAnimation == animation;
    }
    bool ZHitmanActionChangeClothesFromBundle::Execute()
    {
        ZASSERT(m_pAnimation && m_pBundle && m_pSuit);
        m_pChangeAnimation = m_pActionHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f,
            static_cast<float>(m_pAnimation->m_Frames - 1), 1.0f);
        if (!m_pChangeAnimation) return false;
        ZASSERT(m_pHitman);
        AddChangeCallbacks(*m_pChangeAnimation, *m_pAnimation);
        m_pActionHitman->DisableControls(false);
        m_pActionHitman->m_bUseAction = true;
        m_pActionHitman->m_Actions.m_bChangingClothes = true;
        m_pActionHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        return true;
    }
    bool ZHitmanActionChangeClothesFromBundle::CallBack()
    {
        if (!m_pBundle || !m_pSuit)
        {
            m_pActionHitman->EnableControls();
            return false;
        }
        if (m_iCallbackStage == 0)
        {
            ZASSERT(m_pBundle->IsDerivedFrom<ZHM3ClothBundle>());
            CreateNewClothBundle(*m_pActionHitman);
            m_pActionHitman->ChangeIntoNewClothes(m_pSuit, m_pBundle, m_pBundle->m_bBloody,
                m_pBundle->m_aAccessoryGeoms, m_pBundle->m_iNumAccessoryGeoms);
            m_pBundle->RetireFromLevel();
            NotifyClothesChanged();
        }
        else if (m_iCallbackStage == 1)
        {
            m_pActionHitman->EnableControls();
            Game().m_Gui->Disable(false);
        }
        ++m_iCallbackStage;
        return true;
    }
    bool ZHitmanActionChangeClothesFromBundle::Update() { return UpdateClothesChange(*m_pActionHitman, m_iCallbackStage); }
    void ZHitmanActionChangeClothesFromBundle::Terminate() { EndClothesChange(*m_pActionHitman); }

    ZHitmanActionBalconyJump::ZHitmanActionBalconyJump(uint32_t actionId)
        : ZHitmanAction(actionId), m_pActionHitman(Game().m_Hitman3)
    {
    }
    const char* ZHitmanActionBalconyJump::Name() const { return "ZHitmanActionBalconyJump"; }
    bool ZHitmanActionBalconyJump::CallBack() { return false; } // PC slot 3 is the shared false body.
    bool ZHitmanActionBalconyJump::Execute()
    {
        ZASSERT(m_pBalcony);
        m_pActionHitman->DisableControls(false);
        m_pActionHitman->DisableCollision();
        const Glacier::ZMat3x3 matrix = m_pBalcony->BaseGeom()->m_mMat;
        Glacier::ZVector3 position(0.0f, 0.0f, 0.0f);
        m_pBalcony->GetRootPoint(position);
        Glacier::COLI collision;
        collision.lp = position;
        // PC 0x611E10 stores all three components: 0, -100, 1.
        collision.ln = Glacier::ZVector3(0.0f, -100.0f, 1.0f);
        if (Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, Glacier::GT_StdObjs, 16, -1, true, true))
            position = collision.cp;
        const float last = static_cast<float>(m_pAnimation->m_Frames - 1);
        auto* animation = m_pActionHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f, last, 1.0f);
        animation->AddCallBack(last, Callback, 0, Glacier::Animation::ActiveAnimation::CALL_ONCE, 0);
        m_pActionHitman->SetActiveAnimDestination(matrix.data, position.Get(), 0.0f);
        return true;
    }
    void ZHitmanActionBalconyJump::Terminate()
    {
        m_pActionHitman->EnableControls();
        m_pActionHitman->EnableCollision();
    }
}
