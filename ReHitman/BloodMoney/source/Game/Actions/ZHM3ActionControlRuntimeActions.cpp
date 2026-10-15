#include <BloodMoney/Game/Actions/ZHM3ActionControlRuntimeActions.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraConsole.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Animation/ZMatPosAnim.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZParticleEmitter.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZSTL/StringUtils.h>

namespace Hitman
{
    namespace
    {
        const auto ActionCallback = static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(
            &Glacier::ZIKLNKOBJ::CallBackLnkActionBone);
        bool s_bFirstPushCallback = true; // PC byte 0x801C2D is shared by every push action.
        Glacier::ZMSGID Message(const char* name)
        { return Glacier::g_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__); }
        ZHM3GameData* Game() { return static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
    }

    // PC 0x6065D0 / 0x60E7A0 / 0x606610, vtable 0x791744.
    ZHitmanActionPushActor::ZHitmanActionPushActor(ZHitman3* hitman)
        : ZHitmanAction(0x10000003u), m_bFlag(false), m_fBlend(0.0f)
    { m_pHitman = hitman; ZASSERT(hitman); }
    const char* ZHitmanActionPushActor::Name() const { return "ZHitmanActionPushActor"; }
    bool ZHitmanActionPushActor::Execute()
    {
        if (!m_pHitman || reinterpret_cast<uintptr_t>(m_pHitman) == 0xEDEDEDEDu) return false;
        ZASSERT(m_pActor->IsDerivedFrom<ZHM3Actor>());
        ZASSERT(m_pAnimation);
        m_pBoneAnim = nullptr;
        PlayAnim(m_pAnimation, 0.0f, -1.0f);
        if (m_pBoneAnim && m_fBlend > 0.0f)
        { m_pBoneAnim->mode |= 0x4000; m_pBoneAnim->blend = m_fBlend; }
        ZASSERT(m_pHitman);
        int frame = Glacier::Animation::instance->GetFrameFromMetaValue(m_pAnimation->m_MetaDataOffset, 5, nullptr);
        if (frame == -1) frame = m_pHitman->IsFirstPersonCamera() ? 15 : 4;
        m_pBoneAnim->AddCallBack(static_cast<float>(frame), ActionCallback, 0, Glacier::Animation::ActiveAnimation::CALL_ALWAYS, 0);
        auto& levelLinking = Game()->m_LevelLinking;
        if (levelLinking.GetCurrentLevelNum() != 8)
        { m_pHitman->m_Actions.m_bPushing = true; m_pHitman->m_pCurrentVictim = m_pActor; }
        else if (!Glacier::cstrcmp(m_pActor->BaseGeom()->ParentGroup()->Name(), "barfighter"))
            m_pHitman->m_Actions.m_bPushing = true;
        m_pBoneAnim->AddCallBack(static_cast<float>(m_pAnimation->m_Frames - 1), ActionCallback, 0, Glacier::Animation::ActiveAnimation::CALL_ALWAYS, 0);
        if (!m_bFlag)
        {
            Glacier::ZVector3 position, target;
            m_pHitman->GetWorldPosition(position); m_pActor->GetWorldPosition(target);
            auto direction = position - target; direction.y = 0.0f;
            Glacier::ZMat3x3 matrix;
            Glacier::createmat(matrix, direction, nullptr);
            Glacier::vcross(matrix.ZAxis(), matrix.XAxis(), matrix.YAxis()); Glacier::vnorm(matrix.ZAxis());
            Glacier::vcross(matrix.XAxis(), matrix.YAxis(), matrix.ZAxis()); Glacier::vnorm(matrix.XAxis());
            Glacier::vcross(matrix.YAxis(), matrix.ZAxis(), matrix.XAxis()); Glacier::vnorm(matrix.YAxis());
            m_pHitman->SetActiveAnimDestination(matrix, position, 3.0f);
        }
        return true;
    }
    bool ZHitmanActionPushActor::CallBack()
    {
        if (s_bFirstPushCallback)
        {
            Glacier::ZVector3 position{}; m_pHitman->GetRootPoint(position);
            m_pActor->OnPushed(position, false, m_bFlag);
            s_bFirstPushCallback = false;
            return true;
        }
        m_pHitman->m_Actions.m_bPushing = false;
        m_pHitman->m_pCurrentVictim = nullptr;
        s_bFirstPushCallback = true;
        return false;
    }

    // PC 0x60B1E0 / 0x611F60 / 0x60B2F0 / 0x60B240, vtable 0x7927C4.
    ZHitmanActionUseSwitch::ZHitmanActionUseSwitch(uint32_t id, ZHitman3* hitman)
        : ZHitmanAction(id), m_fDistance(100.0f), m_fSideOffset(0.0f), m_bMirror(false),
          m_bSendCommand(false), m_pActionHitman(hitman), m_State28(0) {}
    const char* ZHitmanActionUseSwitch::Name() const { return "ZHitmanActionUseSwitch"; }
    bool ZHitmanActionUseSwitch::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        if (!m_pTarget) return false;
        m_pTarget->BaseGeom()->GetRootMat(matrix);
        // Native mrotaxis(180,0,1,0), then mmul: right-multiply by this exact half turn.
        Glacier::ZMat3x3 rotation;
        Glacier::mrotaxis(rotation, 180.0f, 0.0f, 1.0f, 0.0f);
        Glacier::mmmul(matrix, rotation);
        if (m_bMirror) m_fSideOffset = -m_fSideOffset;
        position = Glacier::ZVector3(m_fSideOffset, 0.0f, -m_fDistance);
        Glacier::ZVector3 hitman{}; m_pActionHitman->GetRootPoint(hitman);
        m_pTarget->GetRootPoint(position); position.y = hitman.y;
        return true;
    }
    bool ZHitmanActionUseSwitch::Execute()
    {
        ZASSERT(m_pActionHitman); ZASSERT(m_pTarget);
        Glacier::ZMat3x3 matrix; Glacier::mreset(matrix);
        Glacier::ZVector3 position{};
        m_pBoneAnim = m_pActionHitman->ActivateAnim(m_pAnimation, (static_cast<int>(m_bMirror) << 15) | 1);
        if (CalculateDestination(matrix, position))
            m_pActionHitman->SetActiveAnimDestination(matrix, position, 5.0f);
        AddCallBack(5, 1);
        return true;
    }
    bool ZHitmanActionUseSwitch::CallBack()
    {
        if (m_bSendCommand)
        {
            auto* action = static_cast<Glacier::ZAction*>(m_pTarget->FindEvent("Action"));
            m_pActionHitman->SendCommand(Glacier::ZGEOM::RefToPtr(action->m_rReceiver), action->m_msgMessage, nullptr);
        }
        return false;
    }

    // PC 0x60BCA0, vtable 0x792BAC.
    ZHitmanBreakUtilBox::ZHitmanBreakUtilBox(uint32_t id)
        : ZHitmanAction(id), m_pAnimation(nullptr), m_pTarget(nullptr), m_nCallback(0),
          m_pMatPosAnim(nullptr), m_pAnimatedGroup(nullptr), m_bAntenna(false) {}
    const char* ZHitmanBreakUtilBox::Name() const { return "ZHitmanBreakUtilBox"; }
    void ZHitmanBreakUtilBox::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        Glacier::ZVector3 hitman{}; m_pHitman->GetRootPoint(hitman);
        Glacier::ZMat3x3 targetMatrix; Glacier::ZVector3 targetPosition, center;
        m_pTarget->GetRootTM(targetMatrix, targetPosition);
        m_pTarget->GetCen(center); m_pTarget->GetRootPoint(center);
        position = Glacier::ZVector3(0.0f, 0.0f, -77.0f); m_pTarget->GetRootPoint(position);
        auto direction = center - position; direction.y = 0.0f;
        Glacier::vnorm(direction); Glacier::vneg(direction); position.y = hitman.y;
        matrix.ZAxis() = direction; matrix.YAxis() = Glacier::ZVector3(0.0f, 1.0f, 0.0f);
        Glacier::vcross(matrix.XAxis(), matrix.YAxis(), direction);
    }
    bool ZHitmanBreakUtilBox::Execute()
    {
        ZASSERT(m_pAnimation); ZASSERT(m_pTarget);
        m_pHitman->DisableControls(false);
        RE_VERIFY_OFFSET(ZHitman3, m_bUseAction, 0x779);
        m_pHitman->m_bUseAction = true;
        if (!m_pAnimation || !m_pTarget) return false;
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1);
        AddCallBack(static_cast<float>(m_pAnimation->m_Frames - 1), 1);
        AddCallBack(121.0f, 1); AddCallBack(160.0f, 1);
        Glacier::ZMat3x3 matrix; Glacier::ZVector3 position;
        CalculateDestination(matrix, position); m_pHitman->SetActiveAnimDestination(matrix, position, 5.0f);
        for (auto* child = m_pTarget->FirstChild(); child; child = child->Next())
            if (child->GetGeom()->FindEvent("MatPosAnim"))
            {
                m_pMatPosAnim = static_cast<Glacier::ZMatPosAnim*>(child->GetGeom()->FindEvent("MatPosAnim"));
                m_pAnimatedGroup = static_cast<Glacier::ZGROUP*>(child->GetGeom()); break;
            }
        if (m_pAnimatedGroup)
        {
            for (auto* child = m_pAnimatedGroup->FirstChild(); child; child = child->Next())
                if ((Glacier::cstrcmp(child->Name(), "Power") || Glacier::cstrcmp(child->Name(), "Antenna"))
                    && !(child->Control() & 0x400u))
                { if (Glacier::cstrcmp(child->Name(), "Antenna")) m_bAntenna = true; break; }
            m_pAnimatedGroup->SendCommand(Message("Activate"), nullptr, nullptr);
        }
        m_pHitman->m_Actions.m_bInjecting = true;
        m_pHitman->m_Actions.m_fInjectingTime = 0.0f;
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        return true;
    }
    bool ZHitmanBreakUtilBox::CallBack()
    {
        if (m_nCallback == 0)
        {
            const char* off = m_bAntenna ? "Antenna_OFF" : "Power_OFF";
            const char* on = m_bAntenna ? "Antenna_ON" : "Power_ON";
            for (auto* child = m_pAnimatedGroup->FirstChild(); child; child = child->Next())
            { if (Glacier::cstrcmp(child->Name(), off)) child->GetGeom()->MakeActive();
              if (Glacier::cstrcmp(child->Name(), on)) child->GetGeom()->MakeInactive(); }
            m_pTarget->SendCommand(Message("ActionHide"), nullptr, nullptr);
            if (Game()->m_LevelControl) Game()->m_LevelControl->OnHitmanBreakUtilBox(m_pTarget);
            ++m_nCallback;
            for (auto* child = m_pTarget->FirstChild(); child; child = child->Next())
            {
                auto* geom = child->GetGeom();
                const bool isEmitter = geom
                    ? geom->IsDerivedFrom<Glacier::ZParticleEmitter>()
                    : child->IsDerivedFromStdObj(Glacier::ZParticleEmitter::m_Id);
                if (isEmitter || geom->FindEvent("ParamAnim"))
                    geom->SendCommand(Message("Activate"), nullptr, nullptr);
            }
            return true;
        }
        if (m_nCallback == 1)
        {
            m_pAnimatedGroup->SendCommand(Message("ForceStopAnim"), nullptr, nullptr);
            m_pMatPosAnim->m_lFrameStart = 38; m_pMatPosAnim->m_RunMatPosAnim.SetFrameStart(38);
            m_pMatPosAnim->m_lFrameEnd = 33; m_pMatPosAnim->m_RunMatPosAnim.SetFrameEnd(33);
            m_pAnimatedGroup->SendCommand(Message("Activate"), nullptr, nullptr);
            ++m_nCallback; return true;
        }
        return false;
    }
    void ZHitmanBreakUtilBox::Terminate()
    {
        m_pMatPosAnim->m_lFrameStart = 0; m_pMatPosAnim->m_RunMatPosAnim.SetFrameStart(0);
        m_pMatPosAnim->m_lFrameEnd = 210; m_pMatPosAnim->m_RunMatPosAnim.SetFrameEnd(210);
        m_pHitman->EnableControls(); m_pHitman->m_Actions.m_bInjecting = false;
        m_pHitman->m_Actions.m_fInjectingTime = 0.0f;
        m_pHitman->OnFirstPersonModeForceThirdPersonModeLeave();
    }

    // PC 0x609C10, vtable 0x7923E0.
    ZHitmanActionHumanShield::ZHitmanActionHumanShield(ZHitman3* hitman)
        : Glacier::ZLnkAction(0x1000000Au), m_pHitman(hitman) { ZASSERT(hitman); }
    const char* ZHitmanActionHumanShield::Name() const { return "ZHitmanActionHumanShield"; }
    void ZHitmanActionHumanShield::AlignTarget()
    {
        Glacier::ZVector3 pelvis; m_pActor->GetIKBonePos(m_pActor->PelvisBoneIndex(), pelvis);
        auto actorPoint = pelvis; m_pActor->GetRootPoint(actorPoint);
        const Glacier::ZVector3 offset(0.0f, 0.0f, -72.75f);
        pelvis += offset; m_pHitman->GetRootPoint(pelvis);
        Glacier::COLI collision; collision.lp = actorPoint; collision.ln = pelvis - actorPoint;
        collision.m_bBothSides = false;
        if (!Glacier::g_pEngineData->m_pRoot->ChkLineColi(&collision, Glacier::GT_StdObjs, 32, 0x200002, true, false))
        {
            Glacier::ZMat3x3 matrix; Glacier::ZVector3 position;
            m_pHitman->GetRootTM(matrix, position); position = offset; m_pHitman->GetRootPoint(position);
            m_pActor->SetRootTM(matrix, position);
        }
    }
    bool ZHitmanActionHumanShield::Execute()
    {
        ZASSERT(m_pActor); ZASSERT(m_pAnimation);
        auto* animation = m_pHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f,
            static_cast<float>(m_pAnimation->m_Frames - 1), 1.0f);
        animation->AddCallBack(static_cast<float>(m_pAnimation->m_Frames - 1), ActionCallback, 0, Glacier::Animation::ActiveAnimation::CALL_ALWAYS, 0);
        m_pActor->DropItemsInHand(); m_pActor->StopAllAnims(false);
        m_pHitman->SetHumanShieldTarget(m_pActor); m_pActor->SendCommand(2340, nullptr, nullptr);
        auto* targetAnimation = m_pActor->GetAnimHeaderFromHandleName("/Human_Shield/Ambient");
        m_pActor->ActivateAnimSegment(targetAnimation, 1, 0.0f, static_cast<float>(targetAnimation->m_Frames - 1), 1.0f);
        m_pActor->LookAt(0); AlignTarget();
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        auto* camera = m_pHitman->m_pCameraControl->m_pCameraConsole;
        ZASSERT(camera->m_nFocalStackCount < 5);
        camera->m_afFocalLenStack[camera->m_nFocalStackCount++] = 100.0f;
        m_pActor->SetMovePoolWeigh(0.0f); Game()->m_OSD->m_bForceHideCrosshair = true;
        return true;
    }
    bool ZHitmanActionHumanShield::CallBack()
    {
        m_pHitman->m_CurrentStatusExtended |= 0x2000u;
        if (Game()->m_LevelControl) Game()->m_LevelControl->OnHitmanTakeHumanShield(m_pActor);
        return false;
    }
    bool ZHitmanActionHumanShield::Update()
    {
        if (!m_pActor || static_cast<int>(m_pActor->GetActorState()) == 1) return true;
        m_pHitman->m_CurrentStatusExtended &= ~0x2000u; m_pHitman->SetHumanShieldTarget(nullptr);
        Game()->m_OSD->m_bForceHideCrosshair = false; return false;
    }
    void ZHitmanActionHumanShield::Terminate()
    {
        auto* camera = m_pHitman->m_pCameraControl->m_pCameraConsole;
        ZASSERT(camera->m_nFocalStackCount > 0 && camera->m_nFocalStackCount <= 5);
        --camera->m_nFocalStackCount;
    }

    // PC 0x609E00, vtable 0x792438.
    ZHitmanActionHumanShieldRelease::ZHitmanActionHumanShieldRelease(ZHitman3* hitman)
        : Glacier::ZLnkAction(0x10000012u), m_pHitman(hitman), m_bReleased(false)
    { ZASSERT(hitman); m_pActor = hitman->m_pHumanShieldTarget; }
    const char* ZHitmanActionHumanShieldRelease::Name() const { return "ZHitmanActionHumanShieldRelease"; }
    bool ZHitmanActionHumanShieldRelease::Execute()
    {
        ZASSERT(m_pAnimation);
        auto* animation = m_pHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f,
            static_cast<float>(m_pAnimation->m_Frames - 1), 1.0f);
        animation->AddCallBack(static_cast<float>(m_pAnimation->m_Frames - 1), ActionCallback, 0, Glacier::Animation::ActiveAnimation::CALL_ALWAYS, 0);
        m_pActor->StopAllAnims(false);
        // PC 0x802D24 is initialized to this name at 0x633E5C; it is not a guessed release variation.
        m_pActor->ActivateAnim(m_pActor->GetAnimHeaderFromHandleName("/Human_Shield/Reload_Down"), 1);
        return true;
    }
    bool ZHitmanActionHumanShieldRelease::CallBack()
    { if (!m_bReleased) { m_bReleased = true; m_pActor->SendCommand(2349, nullptr, nullptr); } return false; }
    void ZHitmanActionHumanShieldRelease::Terminate()
    {
        m_pActor->SetMovePoolWeigh(1.0f); m_pHitman->m_CurrentStatusExtended &= ~0x2000u;
        m_pHitman->SetHumanShieldTarget(nullptr);
        if (!m_bReleased) { m_bReleased = true; m_pActor->SendCommand(2349, nullptr, nullptr); }
    }

    // PC 0x60C5A0 / 0x6152F0 / 0x60C5F0, vtable 0x792E9C.
    ZHitmanStartStrangleInElev::ZHitmanStartStrangleInElev(uint32_t id)
        : ZHitmanAction(id), m_pAnimation(nullptr), m_pActor(nullptr), m_pElevator(nullptr), m_pRestoreItem(nullptr) {}
    const char* ZHitmanStartStrangleInElev::Name() const { return "ZHitmanStartStrangleInElev"; }
    bool ZHitmanStartStrangleInElev::CallBack() { return false; } // Native shared false body 0x69D5C0.
    void ZHitmanStartStrangleInElev::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        Glacier::ZMat3x3 hitmanMatrix; Glacier::ZVector3 hitmanPosition;
        m_pHitman->GetRootTM(hitmanMatrix, hitmanPosition);
        Glacier::ZVector3 origin(0.0f, 30.0f, 0.0f); m_pElevator->GetRootPoint(origin);
        const Glacier::ZVector3 directions[4] = {{0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, -1.0f},
            {1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}};
        Glacier::ZVector3 candidates[4]; uint32_t blocked = 0;
        for (int i = 0; i < 4; ++i)
        {
            auto end = directions[i]; Glacier::vscalar(end, 135.0f); end.y = 30.0f; m_pElevator->GetRootPoint(end);
            Glacier::COLI collision; collision.lp = origin; collision.ln = end - origin; collision.m_bBothSides = true;
            const bool hit = Glacier::g_pEngineData->m_pRoot->ChkLineColi(&collision, Glacier::GT_StdObjs, 32, -1, true, true);
            candidates[i] = directions[i]; Glacier::vscalar(candidates[i], hit ? 2000.0f : 90.0f);
            if (hit) blocked |= 1u << i;
        }
        if (blocked == 15)
        { position = Glacier::ZVector3{}; m_pHitman->GetRootPoint(position); }
        else
        {
            float distances[4]; double minimum = 9.9999997e37;
            for (int i = 0; i < 4; ++i)
            { m_pElevator->GetRootPoint(candidates[i]); distances[i] = static_cast<float>(Glacier::vdist(hitmanPosition, candidates[i]));
              if (distances[i] < minimum) minimum = distances[i]; }
            int selected = 3;
            for (int i = 0; i < 3; ++i) if (minimum == distances[i]) { selected = i; break; }
            position = directions[selected]; Glacier::vscalar(position, 90.0f); m_pElevator->GetRootPoint(position);
        }
        Glacier::ZVector3 center{}; m_pElevator->GetRootPoint(center);
        auto facing = center - position; Glacier::vnorm(facing); Glacier::vneg(facing);
        Glacier::createmat(matrix, facing, nullptr);
    }
    bool ZHitmanStartStrangleInElev::Execute()
    {
        ZASSERT(m_pAnimation); ZASSERT(m_pElevator); ZASSERT(m_pActor);
        Glacier::ZMat3x3 matrix; Glacier::ZVector3 position;
        CalculateDestination(matrix, position); m_pHitman->DisableControls(false);
        m_pBoneAnim = m_pHitman->ActivateAnim(m_pAnimation, 1);
        AddCallBack(static_cast<float>(m_pAnimation->m_Frames - 1), 1);
        m_pHitman->SetActiveAnimDestination(matrix, position, 5.0f);
        if (auto* item = m_pHitman->GetLHandItem())
            if (m_pHitman->IsCarryingSuitcase(false) || static_cast<int>(item->GetItemTemplate()->GetItemSize()) == 1)
            {
                m_pHitman->DetachItemFromLeftHand(item); m_pRestoreItem = item;
                if (m_pHitman->IsInElevator())
                {
                    Glacier::ZVector3 hitman{}, size, center, worldCenter;
                    m_pHitman->GetRootPoint(hitman); item->GetSize(size); item->GetCen(center);
                    worldCenter = center; item->GetRootPoint(worldCenter); item->GetRootTM(matrix, position);
                    position.y = hitman.y;
                    if (hitman.y - worldCenter.y < 0.0f) position.y = size.y - center.y + hitman.y;
                    matrix.YAxis() = Glacier::ZVector3(0.0f, 1.0f, 0.0f); matrix.data[1] = 0.0f; matrix.data[7] = 0.0f;
                    Glacier::vnorm(matrix.ZAxis()); Glacier::vnorm(matrix.XAxis());
                    auto* group = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(m_pHitman->m_rContainingElevator));
                    item->MakeDynamic(false); group->AttachGeom(item, true); item->SetRootTM(matrix, position);
                }
            }
        m_pHitman->OnFirstPersonModeForceThirdPersonModeEnter(); return true;
    }
    void ZHitmanStartStrangleInElev::Terminate()
    {
        m_pHitman->OnFirstPersonModeForceThirdPersonModeLeave();
        // The existing actor API stores these pointer bits in the real action's m_pHatch.
        m_pActor->StartElevatorAction(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(m_pElevator)));
        m_pHitman->EnableControls();
        if (m_pRestoreItem) { m_pHitman->AttachItemToLeftHand(m_pRestoreItem); m_pRestoreItem = nullptr; }
    }
}
