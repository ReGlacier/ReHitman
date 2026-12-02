#include <SI/SI_Dialog.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3DialogControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstdio>

namespace Glacier
{
    void Dialog__Startdialog(ZREF rActor, ZREF rPartner, const char* speechGroup, const char* speechGroup2, const char* speechGroup3)
    {
        auto* control = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_DialogControl;
        auto* partner = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rPartner));
        auto* actor = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rActor));
        control->StartDialog(actor, partner, speechGroup, speechGroup2, speechGroup3, 1, true, true, true, true);
    }

    void Dialog__Startonelinerdialog(ZREF rActor, ZREF rPartner, const char* speechGroup)
    {
        auto* control = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_DialogControl;
        auto* partner = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rPartner));
        auto* actor = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rActor));
        control->StartDialog(actor, partner, speechGroup, "", "", -1, true, true, true, true);
    }

    void Dialog__Startonelinerdialognoturn(ZREF rActor, ZREF rPartner, const char* speechGroup)
    {
        auto* control = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_DialogControl;
        auto* partner = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rPartner));
        auto* actor = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rActor));
        control->StartDialog(actor, partner, speechGroup, "", "", -1, false, false, true, true);
    }

    void Dialog__Pushdialogcamera(ZREF rActor, ZREF rPartner)
    {
        auto* camera = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3->m_pCameraControl;
        camera->SetupDialogCamera(rActor, rPartner);
        camera->PushCameraMode(Hitman::eCameraMode_Dialog);
    }

    void Dialog__Popdialogcamera()
    {
        auto* hitman = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3;
        hitman->m_pCameraControl->PopCameraMode(Hitman::eCameraMode_None);
    }

    void Dialog__Startdialogex(ZREF rActor, ZREF rPartner, const char* speechGroup, const char* speechGroup2, const char* speechGroup3, int unknown, char unknown2, char unknown3, char unknown4, char unknown5)
    {
        auto* control = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_DialogControl;
        auto* partner = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rPartner));
        auto* actor = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rActor));
        control->StartDialog(actor, partner, speechGroup, speechGroup2, speechGroup3, unknown,
            unknown2 != 0, unknown3 != 0, unknown4 != 0, unknown5 != 0);
    }

    bool Dialog__Isplaying()
    {
        return static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_DialogControl->IsPlaying();
    }

    void Dialog__Setnotifytarget(ZREF rTarget, ZSC_EVENT event)
    {
        auto* control = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_DialogControl;
        control->NotifyOnEnd(rTarget, event.zmsg);
    }

    void Dialog__Stopdialog()
    {
        auto* control = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_DialogControl;
        if (control->IsPlaying())
            control->StopDialog();
    }

    bool Dialog__Actorplaynextdialog(ZREF rActor, const char* speechGroupPrefix, int dialogIndex, const char* speechGroupSuffix)
    {
        auto* actor = static_cast<Hitman::ZHM3Actor*>(ZGEOM::RefToPtr(rActor));
        char resourceName[256];
        std::sprintf(resourceName, "%s%.2d%s", speechGroupPrefix, dialogIndex, speechGroupSuffix);
        auto* resources = g_pEngineData->m_pLocaleResources;
        if (!resources->HasResource(resourceName))
            return false;

        if (g_pSysInterface->m_pSoundDll)
        {
            Resource resource;
            resources->GetResource(resourceName, &resource);
            const auto soundId = resource.GetSoundResourceId();
            if (actor && soundId)
            {
                const auto soundRef = actor->PlaySpeechResource(soundId, 0);
                if (soundRef)
                {
                    if (auto* sound = g_pEngineData->SRefToPtr(soundRef))
                        sound->AddNotifyTarget(rActor);
                }
            }
        }
        return true;
    }

    bool Dialog__Setdialogskipable(char skipable)
    {
        auto* control = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_DialogControl;
        // PC 0x645060 returns the changed bit, not the resulting skipable state.
        const uint32_t changed = (control->GetDialogFlags() ^ (skipable != 0 ? 0x20u : 0u)) & 0x20u;
        control->SetDialogSkipable(skipable != 0);
        return changed != 0;
    }

    void Dialog__Sethmposbeforedialog(v3 position)
    {
        auto* control = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_DialogControl;
        control->SetHMPositionBeforeDialog(position);
    }
}
