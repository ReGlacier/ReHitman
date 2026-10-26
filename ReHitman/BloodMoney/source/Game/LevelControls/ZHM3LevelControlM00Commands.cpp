#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM00.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        const char* Name(Glacier::ZGEOM* geom)
        {
            const char* name = geom->m_baseGeom->m_Name;
            return name ? name : "<NONAME>";
        }
    }

    // Tutorial-dispatch portion of PC 0x6B4DB0. Early returns here rejoin the
    // caller's burn-start/gate-cut tail, not an unconditional base dispatch.
    void ZHM3LevelControlM00::HandleTutorialTrigger(Glacier::ZGEOM* trigger, Glacier::ZMSGID command)
    {
        if (Glacier::cstrcmp(Name(trigger), "Tut#H12_Jump"))
        {
            ShowTutorialHint("H13_PickUpPistol", false);
            ShowTutorialHint("H14_HolsterThePistol", false);
            ShowTutorialHint("H07_Climb", false);
            ShowTutorialHint("H12_Jump", false);
        }
        else if (Glacier::cstrcmp(Name(trigger), "Tut#H15_WalkAtrium"))
        {
            ShowTutorialHint("15_DragBody", true, true);
            ShowTutorialHint("H15_WalkAtrium", false);
        }
        else if (Glacier::cstrcmp(Name(trigger), "Tut#H16_PlaceGun"))
        {
            auto* suit = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->m_pCurrentSuit;
            if (suit && Glacier::cstrcmp(Name(suit), "Chemist"))
                ShowTutorialHint("H16_PlaceGun", false);
        }
        else if (Glacier::cstrcmp(Name(trigger), "Tut#H20_PutDownCrate"))
        {
            if (m_pCrateBakingSoda->GetItemOwner())
                ShowTutorialHint("H20_PutDownCrate", false);
            else
            {
                ShowTutorialHint("H17_RetriveGun", false);
                ShowTutorialHint("H18_PickupCrate", false);
                ShowTutorialHint("H19_EnterGuardedDoor", false);
                ShowTutorialHint("H20_PutDownCrate", false);
                ShowTutorialHint("H21_GoToTopOfElevator", false);
            }
        }
        else if (Glacier::cstrcmp(Name(trigger), "Tut#H23_CutPower"))
        {
            ShowTutorialHint("H17_RetriveGun", false);
            ShowTutorialHint("23_RetrieveConcealedWeapon", true, true);
            ShowTutorialHint("H21_GoToTopOfElevator", false);
            ShowTutorialHint("H23_CutPower", false);
        }
        else if (Glacier::cstrcmp(Name(trigger), "Tut#H36_KillSwingKing"))
        {
            ShowTutorialHint("H35_EnterOffice", false);
            ShowTutorialHint("H36_KillSwingKing", false);
            ShowTutorialHint("40_PoisonBeverage", true, true);
        }
        else if (Glacier::cstrcmp(Name(trigger), "Tut#H34_PoisonBottle_LEVELCONTROL_HACK"))
        {
            ShowTutorialHint("H34_PoisonBottle", false);
            ShowTutorialHint("40_PoisonBeverage", true);
        }
        else if (Glacier::cstrcmp(Name(trigger), "Tut#H53_CheckPhotoHACK"))
        {
            ShowTutorialHint("H53_CheckPhotoInventory", false);
            ShowTutorialHint("62_Inventory", true);
            _p->m_bAtGate = true;
        }
        else if (Glacier::cstrcmp(Name(trigger), "Tut#H47_ClimbDrainPipe"))
        {
            ShowTutorialHint("H30_GetOutside", false);
            ShowTutorialHint("H47_ClimbDrainPipe", false);
        }
        else if (Glacier::cstrcmp(Name(trigger), "Tut#H41_Escape"))
        {
            if (m_bSwingKingDead)
                ShowTutorialHint("H41_Escape", false);
            else
            {
                ShowTutorialHint("H56_TargetStillAlive", false);
                _p->m_bTargetStillAliveHintShow = true;
            }
        }
        else if (Glacier::cstrcmp(Name(trigger), "Tut#H01_GetToPier"))
        {
            const char* id = "H01_GetToPier";
            if (!m_TutorialsHintsShown.Get(&id))
                m_bWaitForForcedBriefingClose = true;
        }
        else
        {
            const char* prefix = Glacier::cstrcmp(Name(trigger), "Tut#");
            ZASSERT(prefix);
            ShowTutorialHint(prefix + 4, command == _p->m_msgShowTutorial);
        }
    }

    // PC 0x6B4DB0, including native command precedence and the non-base gate-cut tail.
    int ZHM3LevelControlM00::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        bool checkBurnStart = true;
        if (command == _p->m_msgShowTutorial || command == _p->m_msgShowHint)
            HandleTutorialTrigger(Glacier::ZGEOM::RefToPtr(*static_cast<Glacier::ZREF*>(data)), command);
        else
        {
            checkBurnStart = false;
            switch (command)
            {
            case 0x88B:
                m_bMoveGasolineEmitter = true;
                break;
            case 0x81B:
                if (m_bSwingKingDead)
                    ShowTutorialHint("H41_Escape", false);
                else
                {
                    ShowTutorialHint("H56_TargetStillAlive", false);
                    _p->m_bTargetStillAliveHintShow = true;
                }
                break;
            case 0x886:
                m_bShowDropCrateTip = true;
                break;
            case 0x883:
                ShowTutorialHint("H51_Kill_Swing_King", false);
                break;
            case 0x887:
                ShowTutorialHint("H50_HideInCloset2", false);
                ShowTutorialHint("H34_PoisonBottle", false);
                ShowTutorialHint("H35_EnterOffice", false);
                break;
            case 0x888:
                ShowTutorialHint("30_ReleaseHumanShield", true);
                ShowTutorialHint("H27_ClearTheRoom", false);
                break;
            case 0x881:
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(*static_cast<Glacier::ZREF*>(data));
                const char* name = Name(geom->m_baseGeom->ParentGroup());
                if (Glacier::cstrcmp(name, "Tester01") && !m_bCokeGuard1Down)
                {
                    m_bCokeGuard1Down = true;
                    ++_p->m_iTestersKilled;
                }
                else if (Glacier::cstrcmp(name, "Tester02") && !m_bCokeGuard2Down)
                {
                    m_bCokeGuard2Down = true;
                    ++_p->m_iTestersKilled;
                }
                else if (Glacier::cstrcmp(name, "Chemist"))
                {
                    ShowTutorialHint("H52_Take_Chemist_Keycard", false);
                    ShowTutorialHint("19_ChangeClothes", true);
                }
                if (_p->m_iTestersKilled >= 2)
                {
                    const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                        "M00_ChemistEnterRoomCountDown", 0, __FILE__, __LINE__);
                    m_pBaseGeom->SendCommand(m_rChemist, message, nullptr);
                    ShowTutorialHint("15_DragBody", true);
                    ShowTutorialHint("H09_HideTheBodies", false);
                }
                break;
            }
            case 0x882:
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(*static_cast<Glacier::ZREF*>(data));
                const char* name = Name(geom->m_baseGeom->ParentGroup());
                if (Glacier::cstrcmp(name, "Tester01") && m_bCokeGuard1Down)
                {
                    m_bCokeGuard1Down = false;
                    --_p->m_iTestersKilled;
                }
                else if (Glacier::cstrcmp(name, "Tester02") && m_bCokeGuard2Down)
                {
                    m_bCokeGuard2Down = false;
                    --_p->m_iTestersKilled;
                }
                break;
            }
            case 0x88E:
                ShowTutorialHint("H10_TakeOutTheChemist", false);
                break;
            case 0x88F:
                ShowTutorialHint("H33_PushGuard", false);
                ShowTutorialHint("38_Push", true);
                break;
            case 0x884:
                if (m_bSwapLawyerModel)
                {
                    auto* lawyer = Glacier::ZGEOM::RefToPtr(m_rLawyer);
                    m_bSwapLawyerModel = false;
                    auto* burned = Glacier::ZGEOM::RefToPtr(m_rLawyerBurnedModel);
                    static_cast<Glacier::ZLNKOBJ*>(lawyer)->ChangeMesh(static_cast<Glacier::ZGROUP*>(burned));
                    Glacier::ZGEOM::RefToPtr(m_rElephant);
                    Glacier::ZGEOM::RefToPtr(m_rElephantBurned);
                }
                break;
            case 0x88C:
            {
                // PC message envelope: REF word followed by an int operation.
                const auto* words = static_cast<const uint32_t*>(data);
                auto* geom = Glacier::ZGEOM::RefToPtr(words[0]);
                if (geom && geom->IsDerivedFrom<Glacier::ZItemContainer>()
                    && Glacier::cstrcmp(Name(geom), "Container_CrateBakingSoda"))
                {
                    auto* container = static_cast<Glacier::ZItemContainer*>(geom);
                    if (!words[1])
                        ShowTutorialHint("H19_EnterGuardedDoor", false);
                    else if (words[1] == 1)
                    {
                        const bool full = container->IsContainerFull();
                        if (m_bShowDropCrateTip)
                        {
                            if (full)
                            {
                                ShowTutorialHint("H17_RetriveGun", false);
                                ShowTutorialHint("23_RetrieveConcealedWeapon", true);
                            }
                            else
                                ShowTutorialHint("H21_GoToTopOfElevator", false);
                        }
                    }
                }
                break;
            }
            case 0x889:
                ResetBurning();
                break;
            case 0x88A:
                if (_p->m_iTestersHidden != 100)
                    ++_p->m_iTestersHidden;
                break;
            case 0x890:
            {
                auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
                _p->m_bShowHolsterGunHint = !HasFirearm(hitman);
                if (!_p->m_bPsychoBobHasGun || HasFirearm(hitman))
                {
                    ShowTutorialHint("12_Climb", true);
                    ShowTutorialHint("H07_Climb", false);
                }
                else
                {
                    ShowTutorialHint("07_Pickup", true);
                    ShowTutorialHint("H13_PickUpPistol", false);
                }
                break;
            }
            default:
                if (command == _p->m_msgIntroCutFinished
                    && !static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_bLoadErrorM00)
                    static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->ForceBriefing();
                checkBurnStart = true;
                break;
            }
        }
        if (checkBurnStart && command == 2189)
        {
            m_bBurnLawyer = true;
            const int burnEnd = Glacier::g_pSysInterface->FrameTime.secs + 18432;
            m_fTimeBurnLawyer = static_cast<float>(static_cast<double>(burnEnd) * (1.0 / 1024.0));
            const int smokeEnd = Glacier::g_pSysInterface->FrameTime.secs + 30720;
            m_fTimeSmokeLawyer = static_cast<float>(static_cast<double>(smokeEnd) * (1.0 / 1024.0));
            return 0;
        }
        if (command == _p->m_msgGateCutFinished)
        {
            if (auto* destination = Glacier::ZGEOM::RefToPtr(m_rHMPositionAfterGateCut))
            {
                Glacier::ZMat3x3 matrix;
                Glacier::ZVector3 position;
                destination->GetRootTM(matrix, position);
                static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3->MoveToMatPos(matrix.Get(), position.Get());
            }
        }
        else
            ZHM3LevelControl::Command(command, data);
        return 0;
    }
}
