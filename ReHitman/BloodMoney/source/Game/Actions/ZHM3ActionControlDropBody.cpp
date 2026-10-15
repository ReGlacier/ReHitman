#include <BloodMoney/Game/Actions/ZHM3ActionControlRuntimeActions.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/OnLevel/CBodyContainer.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        ZHM3GameData* Game() { return static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
        Glacier::ZMSGID Message(const char* name)
        { return Glacier::g_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__); }
        // PC 0x5C7200: complete reached body-storage helper, using the existing receiver's real layout.
        void PutBodyInContainer(CBodyContainer& container, ZHM3Actor& actor)
        {
            ZASSERT(!container.m_rContainedBody);
            Glacier::ZMat3x3 matrix; Glacier::ZVector3 position;
            if (container.m_pEndPosGeom) matrix = container.m_mActorEndMat;
            else actor.GetRootTM(matrix, position);
            actor.SetActorRootTM(matrix, container.m_vActorEndPos);
            actor.DisableDrag(false); actor.DisablePickupClothes();
            actor.m_ExtraFlags.m_bDieWithoutRagdollOrAnim = true;
            actor.m_ExtraFlags.m_bInContainer = true;
            Glacier::ZCheckVisible::m_pCheckVisible->RemoveSeeableActor(&actor);
            container.m_rContainedBody = actor.GetRef();
            if (Game()->m_LevelControl && static_cast<int>(actor.m_eCharacterType) != 6
                && static_cast<int>(actor.m_eCharacterType) != 3 && actor.IsAwake())
                ++ZHM3LevelControl::m_stats.m_lBodiesHidden;
            container.m_fOpenTime = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625);
            container.ActivateFrameUpdate(0);
        }
        // PC 0x5EB250.
        void ForcePosition(ZHitman3& hitman, const Glacier::ZMat3x3& matrix, const Glacier::ZVector3& position)
        { hitman.m_bMatPosForced = true; hitman.m_mForceMat = matrix; hitman.m_vForcePos = position; }
    }
    // PC 0x608EA0 ignores the explicit owner argument and takes the global Hitman twice.
    ZHitmanActionDropDeadBody::ZHitmanActionDropDeadBody(ZHitman3*)
        : ZHitmanAction(0x10000009u), m_pActor(nullptr), m_pGroup(nullptr), m_pAnimation(nullptr), m_pActionHitman(Game()->m_Hitman3) {}
    const char* ZHitmanActionDropDeadBody::Name() const { return "ZHitmanActionDropDeadBody"; }
    // PC 0x608F00; every native return sets AL to true.
    bool ZHitmanActionDropDeadBody::CalcHMPos(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        if (m_nMode == 4)
        {
            const auto& rail = m_pActionHitman->m_RailInfo; ZASSERT(rail.pRailGeom);
            auto first = rail.vP2 - rail.vP1; auto second = rail.vP3 - rail.vP1;
            Glacier::vnorm(first); Glacier::vnorm(second);
            Glacier::ZVector3 direction; Glacier::vcross(direction, first, second); direction.y = 0.0f; Glacier::vnorm(direction);
            Glacier::ZMat3x3 hitmanMatrix; m_pActionHitman->GetRootTM(hitmanMatrix, position);
            auto facing = hitmanMatrix.ZAxis(); Glacier::vneg(facing); Glacier::vnorm(facing);
            if (Glacier::vdot(direction, facing) < 0.0f) Glacier::vneg(direction);
            auto offset = direction;
            RE_VERIFY_OFFSET(ZHitman3, m_vCenterSize, 0x580);
            Glacier::vscalar(offset, -m_pActionHitman->m_vCenterSize.z);
            Glacier::ZVector3 anchor(rail.vColiPt.x, position.y, rail.vColiPt.z); position = anchor + offset;
            Glacier::vneg(direction); Glacier::createmat(matrix, direction, nullptr);
        }
        else if (m_pGroup)
        {
            Glacier::ZGEOM* start = nullptr;
            for (auto* child = m_pGroup->FirstChild(); child; child = child->Next())
                if (Glacier::cstrcmp(child->Name(), "Pos_HeroVictim_Start")) { start = child->GetGeom(); break; }
            Glacier::ZGEOM* table = nullptr;
            if (m_nMode == 7)
                for (auto* child = m_pGroup->FirstChild(); child; child = child->Next())
                    if (Glacier::cstrcmp(child->Name(), "TableBox")) { table = child->GetGeom(); break; }
            if (table)
            {
                position = Glacier::ZVector3{}; m_pActionHitman->GetRootPoint(position); table->GetLocalPoint(position);
                const bool negative = position.z < 0.0f;
                position = Glacier::ZVector3(negative ? 20.0f : -20.0f, -35.0f, negative ? -100.0f : 100.0f);
                Glacier::mreset(matrix); table->BaseGeom()->GetRootMat(matrix);
                if (negative) { Glacier::vneg(matrix.XAxis()); Glacier::vneg(matrix.ZAxis()); }
                table->GetRootPoint(position);
            }
            else if (start) start->GetRootTM(matrix, position);
            else m_pActionHitman->GetRootTM(matrix, position);
        }
        else m_pActionHitman->GetRootTM(matrix, position);
        return true;
    }
    // PC 0x609340.
    void ZHitmanActionDropDeadBody::CalculateCameraPosition(Glacier::ZVector3& position)
    {
        Glacier::ZMat3x3 matrix, boneMatrix; Glacier::ZVector3 origin, bone;
        m_pActionHitman->GetRootTM(matrix, origin); m_pActionHitman->GetBoneMatPos(&boneMatrix, &bone, 7);
        m_pActionHitman->GetRootPoint(bone); origin.y = bone.y;
        Glacier::COLI probes[4];
        probes[0].ln = matrix.ZAxis(); probes[1].ln = matrix.ZAxis(); Glacier::vneg(probes[1].ln);
        probes[2].ln = matrix.XAxis(); Glacier::vneg(probes[2].ln); probes[3].ln = matrix.XAxis();
        for (int i = 0; i < 4; ++i)
        {
            probes[i].lp = origin; probes[i].m_bBothSides = true; Glacier::vscalar(probes[i].ln, 300.0f);
            probes[i].ln.y += 100.0f; // Raw PC stores the adjusted Y for all four rays.
            Glacier::g_pEngineData->m_pRoot->ChkLineColi(&probes[i], Glacier::GT_StdObjs, 96, 0, true, true);
        }
        double maximum = 0.0; int selected = 0;
        for (int i = 0; i < 4; ++i) if (probes[i].t > maximum) { maximum = probes[i].t; selected = i; }
        auto offset = probes[selected].ln; Glacier::vscalar(offset, probes[selected].t); position = origin + offset;
    }
    // PC 0x609710.
    void ZHitmanActionDropDeadBody::TryActivateEventCamera()
    {
        auto& levelLinking = Game()->m_LevelLinking;
        if (Glacier::strcasecmp(ZLevelLinking::LevelNumToName(levelLinking.GetCurrentLevelNum()), "M08") == 0) return;
        auto* camera = Game()->m_pEventCamera;
        if (m_nMode != 4 || camera->IsEventCameraActive()) return;
        Glacier::ZMat3x3 matrix; Glacier::mreset(matrix); m_pActionHitman->BaseGeom()->GetRootMat(matrix);
        auto from = m_vDestination; from.y += 150.0f;
        auto offset = m_mDestination.ZAxis(); Glacier::vscalar(offset, -150.0f); auto to = from + offset;
        Glacier::COLI collision; collision.lp = from; collision.ln = to - from; collision.m_bBothSides = false;
        if (Glacier::g_pEngineData->m_pRoot->ChkLineColi(&collision, Glacier::GT_StdObjs, 96, 0x200002, true, false))
        {
            offset = collision.ln; Glacier::vscalar(offset, collision.t); const double length = offset.Length();
            if (length < 100.0) return;
            Glacier::vnorm(offset); Glacier::vscalar(offset, static_cast<float>(length + 10.0 >= 150.0 ? 150.0 : length + 10.0)); from += offset;
        }
        else from = collision.lp + collision.ln;
        offset = m_mDestination.YAxis(); Glacier::vscalar(offset, -350.0f); to = from + offset;
        collision.lp = from; collision.ln = to - from; collision.m_bBothSides = false;
        if (Glacier::g_pEngineData->m_pRoot->ChkLineColi(&collision, Glacier::GT_StdObjs, 96, 0x200002, true, false))
        {
            offset = collision.ln; Glacier::vscalar(offset, collision.t); const float length = static_cast<float>(offset.Length());
            if (length < 250.0f) return;
            Glacier::vsetlen(offset, length >= 350.0f ? 350.0f : length); to = collision.lp + offset;
        }
        camera->PushEvent(m_pActor, eEventCamera_Descending, nullptr, nullptr, &to, eViewPosition_Default);
    }
    bool ZHitmanActionDropDeadBody::Execute()
    {
        m_pActor->m_Flags.m_bBloodStainDropped = true; m_nState = 0;
        if (!CalcHMPos(m_mDestination, m_vDestination)) return false;
        TryActivateEventCamera(); m_pActionHitman->DragBody(nullptr);
        m_pActionHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        Glacier::ZMat3x3 boneMatrix; Glacier::ZVector3 bone, camera;
        m_pActionHitman->GetBoneMatPos(&boneMatrix, &bone, 7); m_pActionHitman->GetRootPoint(bone);
        CalculateCameraPosition(camera);
        if (m_nMode != 4) m_pActionHitman->m_pCameraControl->SetAndActivatePositionalCamera(camera, bone);
        m_pActor->SetMovePoolWeigh(0.0f); PlayBodyPlacement(); m_nState = 2;
        m_pActionHitman->DisableControls(false); m_pActionHitman->m_Actions.m_bInjecting = true;
        m_pActionHitman->m_Actions.m_fInjectingTime = 0.0f; m_pActionHitman->m_pCurrentVictim = m_pActor;
        m_pActor->m_ExtraFlags.m_bDisableRagdollForShots = true; return true;
    }
    // PC 0x610620, sole additional virtual slot 18.
    void ZHitmanActionDropDeadBody::PlayBodyPlacement()
    {
        switch (m_nMode)
        {
        case 2: case 3: case 4: case 6:
        {
            m_pBoneAnim = m_pActionHitman->ActivateAnim(m_pAnimation, 1);
            auto position = m_vDestination; m_pActionHitman->SetMovePoolWeight(0.0f);
            position.y = static_cast<float>(position.y + m_pActionHitman->GetCenterHeight());
            ForcePosition(*m_pActionHitman, m_mDestination, position);
            AddCallBack(static_cast<float>(m_pAnimation->m_Frames - (m_nMode == 4 ? 9 : 1)), 1);
            m_pActor->PlayBodyPlacementAnim(m_pActionHitman, m_nMode, m_mDestination, m_vDestination);
            break;
        }
        case 5:
            m_pBoneAnim = m_pActionHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f, static_cast<float>(m_pAnimation->m_Frames - 1), 1.0f);
            AddCallBack(static_cast<float>(m_pAnimation->m_Frames - 1), 1);
            m_pActor->PlayBodyPlacementAnim(m_pActionHitman, m_nMode, m_mDestination, m_vDestination);
            break;
        case 7:
            m_pBoneAnim = m_pActionHitman->ActivateAnimSegment(m_pAnimation, 1, 0.0f, static_cast<float>(m_pAnimation->m_Frames - 1), 1.0f);
            m_pActionHitman->SetMovePoolWeight(0.0f); ForcePosition(*m_pActionHitman, m_mDestination, m_vDestination);
            AddCallBack(static_cast<float>(m_pAnimation->m_Frames - 1), 1);
            m_pActor->BeginBodyPlacement(m_mDestination, m_vDestination, !m_pActor->IsWearingClothes()); break;
        default: ZASSERT(false); break;
        }
    }
    bool ZHitmanActionDropDeadBody::CallBack()
    {
        if (m_nState == 0) { PlayBodyPlacement(); m_nState = 2; }
        else if (m_nState == 2)
        {
            m_pActor->m_ExtraFlags.m_bDisableRagdollForShots = false;
            if (m_pGroup && m_nMode != 7)
            { auto* container = static_cast<CBodyContainer*>(m_pGroup->FindEvent("BodyContainer")); ZASSERT(container); PutBodyInContainer(*container, *m_pActor); }
            m_pActionHitman->DragBody(nullptr);
            if (m_nMode == 4)
            { if (!m_pActor->IsAwake()) Game()->m_LevelControl->IncAccidentKills(m_pActor, false);
              m_pActor->SendCommand(2350, nullptr, nullptr); m_pActor->ActivateRagdollNextFrame(); }
            if (m_nMode == 2) m_pActor->DisableDrag(false);
            if (m_nMode == 5)
            { m_pActor->ActivateRagdoll(true, true, false);
              auto* chute = m_pActionHitman->m_pChuteColiGeom;
              if (chute->FindEvent("EventCameraAtGeom")) chute->SendCommand(Message("Activate"), nullptr, nullptr); }
            m_nState = 3;
        }
        return true;
    }
    bool ZHitmanActionDropDeadBody::Update() { return m_nState != 3; }
    void ZHitmanActionDropDeadBody::Terminate()
    {
        if (Game()->m_LevelControl) Game()->m_LevelControl->HitmanDropDeadBody(m_pActor->GetRef(), m_nMode);
        m_pActionHitman->SetMovePoolWeight(1.0f); m_pActor->SetMovePoolWeigh(1.0f); m_pActionHitman->EnableControls();
        m_pActionHitman->m_Actions.m_bInjecting = false; m_pActionHitman->m_Actions.m_fInjectingTime = 0.0f;
        m_pActionHitman->m_pCurrentVictim = nullptr;
        if (m_nMode != 4) m_pActionHitman->m_pCameraControl->PopCameraMode(eCameraMode_None);
        else { m_pActor->m_Flags.m_bBloodStainDropped = false; m_pActor->m_Flags.m_bLeaveBloodTrail = true; }
        if (static_cast<int>(m_pActor->GetActorState()) == 1) m_pActor->SendCommand(2350, nullptr, nullptr);
        m_pActionHitman->OnFirstPersonModeForceThirdPersonModeLeave();
    }
}
