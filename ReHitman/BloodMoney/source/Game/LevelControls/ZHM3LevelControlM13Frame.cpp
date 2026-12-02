#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM13.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/UI/Elements/ZTextCredits.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementOnTable.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    // PC 0x6C9CA0. Movement changes, rather than held movement, revive Hitman.
    void ZHM3LevelControlM13::FrameUpdate()
    {
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* system = Glacier::g_pSysInterface;
        if (m_bMissionComplete)
        {
            auto* gui = game->m_pMenuElements->m_pXMLGUISystem;
            if (gui->m_iNumOfWindows > 0 && gui->m_eCurrentLayer == Glacier::ZXMLGUISystem::ETRC)
                return;
            m_bMissionComplete = false;
            gui->ActivateMenu("CreditsEndMenu", true);
            const auto soundRef = system->m_pEngineData->m_pRoot->AddSound2d(m_Music.GetSoundFromEnumIndex(62));
            if (auto* sound = system->m_pEngineData->SRefToPtr(soundRef))
            {
                sound->m_lSoundFlags = (sound->m_lSoundFlags & ~0x40u) | 8u;
                sound->m_lLoops = 1;
            }
        }
        ZHM3LevelControl::FrameUpdate();
        auto* gui = game->m_pMenuElements->m_pXMLGUISystem;
        const float time = static_cast<float>(system->FrameTime);
        if (gui)
        {
            if (gui->m_iNumOfWindows > 0 && gui->m_eCurrentLayer == Glacier::ZXMLGUISystem::ETRC)
                return;
            if (m_bFirstFrame)
            {
                game->m_Gui->Disable(false);
                game->m_OSD->m_bForceHideCrosshair = true;
                game->m_OSD->DrawOSD(false, true, false);
                game->m_Hitman3->m_bCameraToggleAllowed = false;
                system->Set_TimeMultiplier(0.1f);
                m_bFirstFrame = false;
                game->m_pMenuElements->m_pXMLGUISystem->ActivateMenu("CreditsMenu", true);
                auto* credits = static_cast<ZTextCredits*>(game->m_pMenuElements->GetGUIElement("CreditsText"));
                credits->m_pCreditsEndTarget = Glacier::ZGEOM::RefToPtr(m_rPriest);
            }
        }
        if (m_bTableMoving)
        {
            m_podiumControl.FrameUpdate();
            if (!m_bHitmanRevived)
                return;
        }
        else if (m_fLeftTableTime > 0.0f && m_fLeftTableTime + 5.0f > time)
        {
            double recovery = (static_cast<double>(time) - m_fLeftTableTime) * 0.22222222f;
            if (recovery > 1.0)
            {
                m_fLeftTableTime = -10.0f;
                recovery = 1.0;
            }
            system->Set_TimeMultiplier(static_cast<float>(recovery * 0.7f + 0.3f));
        }
        auto* hitman = game->m_Hitman3;
        if (m_bHitmanRevived)
        {
            if (m_bTriggerHumanShield && hitman->GetStatus() != 24)
            {
                m_bTriggerHumanShield = false;
                hitman->StartActionHumanShield(static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rPriest)));
            }
            return;
        }
        if (time < 0.1f)
        {
            hitman->m_fHitpoints = 1.0f;
            if (game->m_OSD)
                game->m_OSD->SetHitpoints(1);
        }
        const double decayedHitpoints = static_cast<double>(hitman->m_fHitpoints) * 0.995f;
        const float maximumHitpoints = hitman->m_fHitpointsMax;
        float hitpoints = decayedHitpoints <= 1.0 ? 1.0f : static_cast<float>(decayedHitpoints);
        m_fHeartBeatBoost *= 0.9f;
        // PC stores a float copy but keeps the reciprocal in x87 for the interval.
        const double reciprocal = 1.0 / maximumHitpoints;
        const float inverseMaximum = static_cast<float>(reciprocal);
        double heartbeatInterval = 1.0 - reciprocal * hitpoints;
        if (heartbeatInterval <= 0.3f)
            heartbeatInterval = 0.3f;
        if (static_cast<double>(time) - m_fLastHeartBeat > heartbeatInterval)
            TriggerHeartBeat(time, maximumHitpoints, hitpoints);
        float filterBlend = static_cast<float>(1.0 - (static_cast<double>(hitpoints) + m_fHeartBeatBoost) * inverseMaximum);
        if (filterBlend < 0.0f)
            filterBlend = 0.0f;
        else if (filterBlend > 1.0f)
            filterBlend = 1.0f;
        if (m_pPF && m_pPFSet)
        {
            m_pPFSet->SetfPriorityBlend(filterBlend);
            system->Set_TimeMultiplier(static_cast<float>((1.0 - filterBlend) * 0.1f + 0.2f));
        }
        const Glacier::ZVector3 moveSpeed = hitman->m_vMoveSpeed;
        if (Glacier::vdist(moveSpeed.Get(), m_vPreviousMoveSpeed.Get()) > 0.5f)
        {
            if (hitpoints > 2.0f)
                game->m_OSD->DrawOSD(true, false, true);
            hitpoints += 5.0f;
            if (hitpoints <= 1.0f)
                hitpoints = 1.0f;
            if (hitpoints >= maximumHitpoints)
                hitpoints = maximumHitpoints;
            if (hitpoints == maximumHitpoints)
            {
                m_bHitmanRevived = true;
                game->m_Gui->Enable();
                game->m_OSD->m_bForceHideCrosshair = false;
                game->m_Hitman3->m_Flags.m_bEnableWeaponUse = true;
                if (auto* window = game->m_pMenuElements->m_pXMLGUISystem->GetTopWindow())
                {
                    if (std::strcmp(window->GetName(), "CreditsMenu") == 0)
                        game->m_pMenuElements->m_pXMLGUISystem->CloseWindow(false);
                }
                if (!m_podiumControl.m_bMoving && !m_bHitmanLeftTable)
                {
                    static_cast<ZHM3MovementOnTable*>(hitman->GetMovementOnTable())->StartGetUp();
                    m_bHitmanLeftTable = true;
                    m_podiumControl.m_bHitmanOnTable = false;
                    m_fLeftTableTime = time;
                    game->m_OSD->AddHint("", false, false, ZOSD::NONE, true, nullptr);
                    if (m_pPF && m_pPFSet)
                    {
                        m_pPFSet->SetiPrim(0);
                        m_pPFSet->SetfPriorityBlend(0.0f);
                    }
                }
            }
        }
        m_vPreviousMoveSpeed = moveSpeed;
        hitman->m_fHitpoints = hitpoints;
        if (game->m_OSD)
        {
            double healthBar = 1.0 - filterBlend;
            if (healthBar > 1.0)
                healthBar = 1.0;
            game->m_OSD->SetHitpoints(static_cast<int>(healthBar * 100.0));
        }
    }
}
