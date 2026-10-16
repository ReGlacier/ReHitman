#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/UI/ZActionMenu.h>
#include <BloodMoney/Game/UI/ZContainerMenu.h>
#include <BloodMoney/Game/UI/ZDropDisplay.h>
#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/ZCheatMenu.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZGui.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZInterface.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        Glacier::ZWINDOWS* OSDWindows()
        {
            // PC ZHM3GameData::GetZWindows, 0x69D8C0.
            int reference = 0;
            Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rWindows", &reference);
            return static_cast<Glacier::ZWINDOWS*>(Glacier::ZGEOM::RefToPtr(reference));
        }
    }

    void ZOSD::Disable(bool keepActionMenu)
    {
        m_pPickupMenu->Enable();
        if (!keepActionMenu)
            m_pActionMenu->Enable();
        m_pDropDisplay->Enable();
    }

    void ZOSD::Enable()
    {
        m_pPickupMenu->Disable();
        m_pActionMenu->Disable();
        m_pDropDisplay->Disable();
    }

    void ZOSD::ShowCrosshair(bool visible) { m_bCrosshairVisible = visible; }
    void ZOSD::ShowWeaponDisplay(bool show) { m_bShowWeaponDisplay = show; }
    void ZOSD::UpdateWeaponBullets(int bullets, int spareBullets) { m_pWeaponDisplay->UpdateWeaponBullets(bullets, spareBullets); }
    void ZOSD::ClearWeapon() { m_pWeaponDisplay->ClearWeapon(); }

    void ZOSD::SetCrosshair(int type, uint32_t)
    {
        if (!type || type > 4)
        {
            m_bCrosshairVisible = false;
            return;
        }
        const double u = ((type > 2 ? type - 2 : type) - 1.0) * 0.5;
        const float top = type > 2 ? 0.5f : 0.0f;
        const float bottom = type > 2 ? 1.0f : 0.5f;
        m_CrosshairSprite.uv[0] = m_CrosshairSprite.uv[6] = static_cast<float>(u);
        m_CrosshairSprite.uv[2] = m_CrosshairSprite.uv[4] = static_cast<float>(u + 0.5);
        m_CrosshairSprite.uv[1] = m_CrosshairSprite.uv[3] = bottom;
        m_CrosshairSprite.uv[5] = m_CrosshairSprite.uv[7] = top;
        m_bCrosshairVisible = true;
    }

    bool ZOSD::ShowPickupMenu(bool show)
    {
        if (show)
        {
            if (!m_pPickupMenu->Open())
                return false;
            m_bDrawPickupMenu = true;
        }
        else
        {
            m_pPickupMenu->Close();
            m_bDrawPickupMenu = false;
        }
        return true;
    }

    bool ZOSD::ShowActionMenu(bool show)
    {
        if (show)
        {
            if (!m_pActionMenu->Open())
                return false;
            m_bDrawActionMenu = true;
        }
        else
        {
            m_pActionMenu->Close();
            m_bDrawActionMenu = false;
        }
        return true;
    }

    bool ZOSD::ShowContainerMenu(bool show, bool placeItem, Glacier::ZItemContainer* container)
    {
        if (show)
        {
            m_pContainerMenu->Open(placeItem, container);
            m_bDrawContainerMenu = true;
        }
        else
        {
            m_pContainerMenu->Close();
            m_bDrawContainerMenu = false;
        }
        return true;
    }

    void ZOSD::ShowCheatsMenu(bool show)
    {
        const bool cheatsEnabled = Glacier::CConfiguration::m_bCheatsEnabled;
        Glacier::g_pSysInterface->GetConfiguration();
        if (!cheatsEnabled)
            return;
        m_bDrawCheatMenu = show;
        auto* windows = OSDWindows();
        if (show)
            windows->PushWindow(m_rCheatsMenu);
        else
            windows->PopWindow();
    }

    void ZOSD::ShowMap(bool show)
    {
        auto* windows = OSDWindows();
        if (show)
            windows->PushWindow(m_rMapWindow);
        else
            windows->PopWindow();
    }

    void ZOSD::UserInputCheats(int input)
    {
        if (!input)
            return;
        auto* menu = m_pCheatsMenu;
        const int count = menu->m_rtCommands.Count();
        switch (input)
        {
        case 1:
            menu->m_iSelected = (menu->m_iSelected + count - 1) % count;
            break;
        case 2:
            menu->m_iSelected = (menu->m_iSelected + 1) % count;
            break;
        case 3:
            menu->Execute(menu->m_iSelected, -1);
            break;
        case 4:
        case 6:
        case 8:
            menu->Execute(menu->m_iSelected, 1);
            break;
        case 5:
        case 9:
        case 134:
            if (!menu->m_iExitCountdown)
                menu->m_iExitCountdown = 2;
            menu->GetSystem()->PopWindow();
            break;
        default:
            break;
        }
    }

    void ZOSD::ForceBriefing()
    {
        if (m_bForcedBriefingIsOver)
            return;
        Glacier::SysInput::instance->ResetTables(true);
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const char* level = game->m_LevelLinking.GetCurrentLevelName();
        if (level && !std::strcmp(level, "M00"))
        {
            game->m_BriefingControl.m_iCurrentHint = 7;
            game->m_pMenuElements->m_pXMLGUISystem->ActivateMenu("TrainingBriefing", true);
        }
        else
            game->m_pMenuElements->m_pXMLGUISystem->ActivateMenu("MissionBriefing", true);
        game->m_Gui->MenuOpened(true, Briefing);
        m_bForcedBriefingIsOver = true;
    }

    void ZOSD::PIPTriedToStartUp(int)
    {
        if (static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetCurrentLevelNum())
            m_pInfoDisplay->ShowExclamationMark(true, 10.0f, true);
    }

    void ZOSD::EnableOSDElement(int element)
    {
        m_iTutorialHighlightType = element;
        m_pInfoDisplay->ShowExclamationMark(element == TICKOFF_MARK, 0.0f, false);
        if (element == WEAPON_DISPLAY)
        {
            if (m_iWeaponSprite == 18)
            {
                const auto itemType = static_cast<EHM3ItemType>(2);
                const bool large = ZHM3ItemTool::SpriteSizeLarge(itemType);
                m_vWeaponSpritePosition.y = static_cast<float>(Glacier::g_pSysInterface->m_lResolution[1] - 38.0 - 61.0 + (large ? 30.0 : 32.0));
                m_pWeaponDisplay->SetCurrentItem(itemType, large);
                m_pWeaponDisplay->UpdateWeaponBullets(6, 21);
            }
        }
        else if (m_iWeaponSprite == 18)
            m_pWeaponDisplay->ClearWeapon();
        if (element == INFO_DISPLAY && !m_pInfoDisplay->m_bIsShowingText)
        {
            m_bClearTutorialHint = true;
            m_pInfoDisplay->AddHint("m00/Tutorials/H01_GetToPier", 0.0f, false, NONE, false, nullptr);
        }
        m_bTutorialBlinkOn = true;
        m_fTutorialBlinkTime = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->m_fActualTime.secs) / 1024.0);
    }
}
