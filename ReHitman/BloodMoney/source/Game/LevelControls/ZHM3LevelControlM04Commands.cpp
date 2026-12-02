#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM04.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZEditorSpline.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        ZHitman3* Hitman() { return static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3; }
        Glacier::ZAction* Action(Glacier::ZREF ref)
        { return static_cast<Glacier::ZAction*>(Glacier::ZEventBuffer::m_Instance->ConvEventRefToPtr(ref)); }
        float Angle(float dot)
        { return static_cast<float>((dot > 1.0f ? 0.0 : dot < -1.0f ? 3.1415927 : std::acos(dot)) * 57.295776); }
        Glacier::ZVector3 Forward(const Glacier::ZMat3x3& matrix)
        {
            Glacier::ZVector3 result(matrix.data[0], matrix.data[1], matrix.data[2]);
            Glacier::vnorm(result);
            Glacier::vneg(result);
            return result;
        }
        float Dot(const Glacier::ZVector3& a, const Glacier::ZVector3& b)
        { return a.z * b.z + a.y * b.y + a.x * b.x; }
    }
    bool ZHM3LevelControlM04::IsInRangeOfAction(Glacier::ZAction* action, float distance)
    {
        // PC 0x6BA9C0.
        Glacier::ZVector3 origin{}, player{};
        action->m_pBaseGeom->GetRootPoint(origin);
        Hitman()->GetRootPoint(player);
        return Glacier::vdist(origin, player) < distance;
    }
    bool ZHM3LevelControlM04::IsInFrontOfAction(Glacier::ZAction* action, float degrees)
    {
        // PC 0x6BAA50, clamped acos (unlike the dumbbell branch).
        Glacier::ZMat3x3 playerMatrix, targetMatrix;
        Glacier::ZVector3 player, target, direction;
        Hitman()->GetRootTM(playerMatrix, player);
        action->m_pBaseGeom->GetRootTM(targetMatrix, target);
        Glacier::vsub(direction, player, target);
        Glacier::vnorm(direction);
        return std::fabs(Angle(Dot(direction, Forward(targetMatrix)))) < degrees;
    }
    bool ZHM3LevelControlM04::CheckFacingOfAction(Glacier::ZAction* action, float degrees)
    {
        // PC 0x6BAB50.
        Glacier::ZMat3x3 playerMatrix, targetMatrix;
        Glacier::ZVector3 player, target;
        Hitman()->GetRootTM(playerMatrix, player);
        action->m_pBaseGeom->GetRootTM(targetMatrix, target);
        return std::fabs(Angle(Dot(Forward(playerMatrix), Forward(targetMatrix)))) > degrees;
    }
    bool ZHM3LevelControlM04::CanHitmanOperateGenericAction(Glacier::ZAction* action, bool& handled)
    {
        // PC 0x6BB7D0.
        handled = false;
        auto* target = action->m_pBaseGeom;
        const bool actor = (target->GetObjectId() & ZHM3Actor::m_Mask) == ZHM3Actor::m_Id;
        const char* name = action->m_szOriginalString.c_str();
        if (actor && Glacier::cstrcmp(name, "SedateCIAAgent"))
        {
            handled = true;
            const bool allowed = Hitman()->IsItemInInventory("CC_Syringe_HeartAttack_01", true)
                && IsInRangeOfAction(action, 120) && IsInFrontOfAction(action, 30) && CheckFacingOfAction(action, 135);
            if (!m_rAgentAction) m_rAgentAction = action->GetRef();
            return allowed;
        }
        if (actor && Glacier::cstrcmp(name, "TalkToCIAAgent"))
        {
            handled = true;
            if (!IsInRangeOfAction(action, 150) || !IsInFrontOfAction(action, 60)) return false;
            auto photo = m_rFinalTargetPhoto;
            Glacier::ZGEOM::RefToPtr(m_rAgentSmith)->SendCommand(2208, &photo, nullptr);
            return true;
        }
        if (actor && Glacier::cstrcmp(name, "ReviveCIAAgent"))
        {
            handled = true;
            Glacier::ZVector3 position(70, 0, 40), player;
            Glacier::ZMat3x3 matrix;
            target->GetRootPoint(position);
            Hitman()->GetRootTM(matrix, player);
            if (!(Glacier::vdist(player, position) < 100)) return false;
            position = {};
            target->GetRootPoint(position);
            Hitman()->GetLocalPoint(position);
            return position.z < 0;
        }
        if (target == Glacier::ZGEOM::RefToPtr(m_rDumbBell))
        {
            handled = true;
            if (!m_Vars.m_bHMInDropWeightBox) return false;
            Glacier::ZMat3x3 playerMatrix, targetMatrix;
            Glacier::ZVector3 player, destination;
            Hitman()->GetRootTM(playerMatrix, player);
            target->GetRootTM(targetMatrix, destination);
            destination.y = player.y;
            Glacier::vsub(destination, destination, player);
            Glacier::vnorm(destination);
            const float dot = Dot(destination, Forward(playerMatrix));
            return std::fabs(std::acos(dot) * 57.295776) < 50;
        }
        if (target == Glacier::ZGEOM::RefToPtr(m_rGasTank))
        {
            handled = true;
            if (!IsInRangeOfAction(action, 100)) return false;
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 player, position{};
            Hitman()->GetRootTM(matrix, player);
            target->GetRootPoint(position);
            position.y = player.y = 0;
            Glacier::vsub(player, player, position);
            Glacier::vnorm(player);
            auto facing = Forward(matrix);
            if ((player.z + player.y) * 0.0f + player.x <= 0.25f) return false;
            Glacier::vneg(player);
            if (std::fabs(Dot(player, facing)) <= 0.707) return false;
            return true;
        }
        return false;
    }
    int ZHM3LevelControlM04::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        // PC 0x6BC560; malformed Hex-Rays call arguments resolved from PC bytes.
        ZHM3LevelControl::Command(command, data);
        if (command == m_M04_MissionComplete) { MissionCompleted(); return 0; }
        if (command == 2216)
        {
            UpdateTargetMapicon(m_rFinalTargetRef);
            m_Vars.m_HMTalkedToAgent = true;
            UpdateTargetBriefing();
            return 0;
        }
        auto* hitman = Hitman();
        if (command == 2207)
        {
            if (!hitman->EmptyLHand(false, false) || !hitman->EmptyRHand(false)) return 0;
            auto* agent = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rAgentSmith));
            if (m_eAgentState == eAInTheMorgue)
            {
                hitman->StartActionReviveCIAAgent(agent, nullptr);
                m_eAgentState = eARevived;
                static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_BriefingControl.CompleteObjective(3, true);
                if (m_pMusicController->m_bPlaying) m_pMusicController->SetVolume(0, 4);
                if (auto* entry = m_pMusicController->AddToPlayList(2, 56, 4, 0, 2, 0)) entry->m_fFadeOut = 30;
            }
            else
            {
                hitman->StartActionSedateCIAAgent(agent, nullptr);
                m_eAgentState = eAFakeDeath;
                if (m_rAgentAction)
                {
                    auto* action = Action(m_rAgentAction);
                    ZASSERT(action);
                    action->SetNames(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", "M04/Actions/ReviveCIAAgent"), "ReviveCIAAgent");
                }
                hitman->StartActionHMPhoningToDiana(static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rMobilePhone)));
                UpdateOptionalTargetBriefing();
                m_pMusicController->AddToPlayList(2, 9, 3, 0, 2, 0);
                s_Music_M04_DruggedAgent = true;
                m_pMusicController->m_bIdleListEnabled = true;
                m_pMusicController->m_fMaxIdleTime = 120;
            }
            return 0;
        }
        if (command == m_msgEnterBoxEnter) { ++m_iHitmanInMedWing; return 0; }
        if (command == m_msgExitBoxEnter) { --m_iHitmanInMedWing; return 0; }
        switch (command)
        {
        case 2217: OpenGlobe(); return 0;
        case 2218: CloseGlobe(); return 0;
        case 2219:
            if (*static_cast<bool*>(data)) Action(m_rGlobeAction)->Show(); else Action(m_rGlobeAction)->Hide();
            return 0;
        case 2220:
            if (hitman->EmptyRHand(false) && !hitman->CurrentLnkActionId())
            {
                hitman->StartActionDropWeigth(Glacier::ZGEOM::RefToPtr(m_rTargets.GetRefNr(0)),
                    static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rDumbBell)));
                Glacier::ZGEOM::RefToPtr(m_rDumbBell)->SendCommand(2221, nullptr, nullptr);
                Glacier::ZGEOM::RefToPtr(m_rTargets.GetRefNr(0))->SendCommand(2220, nullptr, nullptr);
            }
            return 0;
        case 2097: case 2098:
            if (*static_cast<Glacier::ZREF*>(data) == m_rLockerBox)
            {
                m_Vars.m_bHMInLocker = command == 2097;
                hitman->m_Actions.m_bChangingClothesAllowed = command == 2097;
            }
            else m_Vars.m_bHMInDropWeightBox = command == 2097;
            return 0;
        case 2223: case 2224:
        {
            auto* action = Action(m_rGasAction);
            hitman->StartActionOpenGas(command, Glacier::ZGEOM::RefToPtr(m_rTargets.GetRefNr(2)),
                Glacier::ZGEOM::RefToPtr(m_rGasTank), m_rsGasTankSound, command == 2223);
            const char* name = command == 2224 ? "SabotageGas" : "FixGas";
            action->SetMessage(command == 2224 ? 2223 : 2224);
            action->SetNames(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("M04/Actions", name), name);
            return 0;
        }
        }
        if (command == m_msgStartSplineMoving)
        {
            auto* spline = static_cast<Glacier::ZEditorSpline*>(Glacier::ZGEOM::RefToPtr(m_rPathToMorgueSpline));
            ZASSERT(spline);
            spline->ResetMover(&m_sSplineMover);
            m_Vars.m_bMoveBed = true;
        }
        else if (command == 2079)
        {
            const auto suit = *static_cast<Glacier::ZREF*>(data);
            m_HMas.m_bHMasHitman = Glacier::ZGEOM::RefToPtr(suit) == hitman->m_pHMAsHM;
            m_HMas.m_bHMasBodyguard = m_bHMasBodyguardClothe.Exists(suit);
            m_HMas.m_bHMasPatient = m_bHMasPatientClothes.Exists(suit);
            m_HMas.m_bHMasGuard = m_bHMasGuardClothes.Exists(suit);
            m_HMas.m_bHMasWarden = m_bHMasWardenClothes.Exists(suit);
            m_HMas.m_bHMasTherapist = m_bHMasTherapistClothe.Exists(suit);
        }
        return 0;
    }
}
