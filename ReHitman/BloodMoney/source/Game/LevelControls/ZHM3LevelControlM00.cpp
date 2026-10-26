#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM00.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver DeactivateMessage("Deactivate"); // PC resolver 0x74AAA0
    }

    ZHM3LevelControlM00* ZHM3LevelControlM00::m_pInstance = nullptr; // PC 0x9B3F1C

    // PC 0x6B4690. Property-owned fields deliberately retain their arena contents.
    ZHM3LevelControlM00::ZHM3LevelControlM00()
        : m_TutorialsHintsShown(32), m_lBurn(10, 0),
          m_lBurnFireEmitters(10, 0), m_lBurnSmokeEmitters(10, 0)
    {
        m_bBurnLawyer = false;
        m_bWaitForForcedBriefingClose = false;
        m_fTimeEmitBurnLawyer = 0.0f;
        m_fTimeBurnLawyer = 0.0f;
        m_fNewEmitTime = 0.7f;
        m_fTimeSmokeLawyer = 0.0f;
        m_bSwapLawyerModel = true;
        m_bCokeGuard1Down = false;
        m_bCokeGuard2Down = false;
        _p = ZUniMemory::New<M00Data>();
        _StoredData = ZUniMemory::New<M00Data>();
        std::memset(_p, 0, sizeof(M00Data));
        _p->m_iTestersKilled = 0;
        _p->m_iTestersHidden = 0;
        _p->m_iGuadsForSnipingKilled = 0;
        _p->m_bBombPickedup = false;
        _p->m_bBombRemotePickedup = false;
        _p->m_bAtGate = false;
        _p->s_Music_M00_ChemistDead = false;
        m_pInstance = this;
        _p->m_bTargetStillAliveHintShow = false;
    }

    // PC 0x6B4010 frees only the live block, not _StoredData or individual hash keys.
    ZHM3LevelControlM00::~ZHM3LevelControlM00()
    {
        ZUniMemory::Delete(_p);
        _p = nullptr;
    }

    // PC 0x6B40E0.
    void ZHM3LevelControlM00::Init()
    {
        ZHM3LevelControl::Init();
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress())
                linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M00");
        }
        m_bShowDropCrateTip = false;
        m_bChemistClothesOn = false;
        m_bChemistKeycardPickedUp = false;
        m_bSwingKingDead = false;
        m_bScoopDead = false;
        m_pGasolineCan = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(m_rGasolineCan));
        m_pGasolineEmitter = Glacier::ZGEOM::RefToPtr(m_rGasolineEmitter);
        m_bMoveGasolineEmitter = false;
        m_pCrateBakingSoda = static_cast<Glacier::ZItemContainer*>(Glacier::ZGEOM::RefToPtr(m_rCrateBakingSoda));
        m_bExitBoxShown = false;
        _p->m_fRespawnCountdown = 0.0f;
        _p->m_tBriefingFirstTime.secs = 1024;
        _p->m_bPsychoBobHasGun = true;
        _p->m_bPsychoBobDead = false;
        _p->m_bAddExtraAmmoToShotgun = true;
        _p->m_bAddExtraAmmoToTmp = true;
        _p->m_bAddExtraAmmoToSecretTmp = true;
        _p->m_bShowHolsterGunHint = false;
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        _p->m_msgShowTutorial = engine->RegisterZMsg("ShowTutorial", 0, __FILE__, __LINE__);
        _p->m_msgShowHint = engine->RegisterZMsg("ShowHint", 0, __FILE__, __LINE__);
        _p->m_msgKnockKnock = engine->RegisterZMsg("KnockKnock", 0, __FILE__, __LINE__);
        _p->m_msgTesterOverRail = engine->RegisterZMsg("TesterOverRail", 0, __FILE__, __LINE__);
        _p->m_msgGateCutFinished = engine->RegisterZMsg("GateCutsceneFinished", 0, __FILE__, __LINE__);
        _p->m_msgIntroCutFinished = engine->RegisterZMsg("IntroCutFinished", 0, __FILE__, __LINE__);
        _p->m_bFirstFrame = 0;
        _p->s_Music_M00_ChemistDead = false;
        ResetBurning();
    }

    void ZHM3LevelControlM00::Init2()
    {
        // VERIFIED WITH PC AT 0x6B3800
        ZHM3LevelControl::Init2();
        ZASSERT(m_pBaseGeom);
        auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg("ActionHide", 0, __FILE__, __LINE__);
        m_pBaseGeom->SendCommand(m_rActionEscape, message, nullptr);
    }

    bool ZHM3LevelControlM00::PostLoad(Glacier::ISerializerStream&)
    {
        // VERIFIED WITH PC AT 0x6B3640
        return false;
    }

    // PC 0x6B39B0.
    void ZHM3LevelControlM00::ResetBurning()
    {
        m_bSwapLawyerModel = true;
        m_bBurnLawyer = false;
        m_fTimeEmitBurnLawyer = 0.0f;
        m_fTimeBurnLawyer = 0.0f;
        m_fTimeSmokeLawyer = 0.0f;
        m_bMoveGasolineEmitter = false;
        for (auto* emitters : {&m_lBurnFireEmitters, &m_lBurnSmokeEmitters})
        {
            Glacier::RefRun run;
            emitters->RunInitNxtRef(&run);
            auto ref = emitters->RunNxtRef(&run);
            while (run)
            {
                if (ref)
                {
                    ZASSERT(m_pBaseGeom);
                    ZASSERT(DeactivateMessage.m_MessageID);
                    m_pBaseGeom->SendCommand(ref, static_cast<Glacier::ZMSGID>(DeactivateMessage), nullptr);
                }
                ref = emitters->RunNxtRef(&run);
            }
        }
        if (m_rGasolineEmitter)
        {
            ZASSERT(m_pBaseGeom);
            ZASSERT(DeactivateMessage.m_MessageID);
            m_pBaseGeom->SendCommand(m_rGasolineEmitter, static_cast<Glacier::ZMSGID>(DeactivateMessage), nullptr);
        }
    }
}
