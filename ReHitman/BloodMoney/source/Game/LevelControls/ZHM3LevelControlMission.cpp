#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Game/UI/Elements/ZGeneralTextBlock.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    void ZHM3CameraEventCameraClass::ClearEvents()
    {
        int32_t ids[10];
        const int count = m_lStackSize;
        for (int i = 0; i < count; ++i) ids[i] = m_Stack[i].m_iId;
        for (int i = 0; i < count; ++i) PopEventById(ids[i]);
    }

    void ZHM3LevelControl::MissionFailed(const char* reason)
    {
        m_fHitmanDiedAt = 0.0f;
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        gameData->m_pEventCamera->ClearEvents();
        if (gameData->m_Hitman3)
        {
            auto* sound = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(gameData->m_Hitman3->m_rSneakingSound);
            gameData->m_Hitman3->m_rSneakingSound = 0;
            if (sound) Glacier::ZSoundObject::DestroyAndRelease(sound);
        }
        if (auto* soundDll = Glacier::g_pSysInterface->GetSoundDll()) soundDll->Pause(true, true);
        auto* menus = gameData->m_pMenuElements;
        auto* text = static_cast<ZGeneralTextBlock*>(menus->GetGUIElement("MissionFailedReason"));
        text->SetText(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", reason));
        menus->m_pXMLGUISystem->ActivateMenu("MissionFailedMenu", true);
    }

    void ZHM3LevelControl::MissionCompleted()
    {
        if (auto* soundDll = Glacier::g_pSysInterface->GetSoundDll()) soundDll->Pause(true, true);
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->DrawOSD(false, false, false);
        if (Glacier::g_ttLastVideoEndTime.secs)
        {
            const int ticks = Glacier::g_pSysInterface->m_fActualTime.secs - Glacier::g_ttLastVideoEndTime.secs;
            Glacier::g_ttLastVideoEndTime.secs = 0;
            if (static_cast<double>(ticks) * (1.0 / 1024.0) < 0.5) MissionCompleted2();
        }
        m_PFFadeDir = 2;
    }
}
