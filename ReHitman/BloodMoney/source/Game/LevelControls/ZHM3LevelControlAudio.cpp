#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    namespace
    {
        // PC 0x805FF8, 22 0x14-byte records. These arrays remain alive after
        // RegisterAudioEvents; the sound DLL retains their addresses.
        Glacier::SAudioEvent Events[] = {
            {0, "None", 0.0f, 0, 0}, {1, "Shot", 20.0f, 3, 10},
            {2, "ShotSilenced", 7.0f, 0, 10}, {3, "ShotSilenced", 3.0f, 0, 10},
            {4, "Pain", 7.0f, 0, 10}, {5, "Die", 7.0f, 0, 10},
            {6, "Strangulate", 5.0f, 0, 10}, {7, "CutThroat", 5.0f, 0, 10},
            {8, "FootStep", 5.0f, 0, 1}, {9, "WeaponDrawn", 3.0f, 0, 5},
            {10, "Weapon_Reload", 3.0f, 0, 4}, {11, "BulletImpact", 4.0f, 0, 5},
            {12, "Alarm_local", 30.0f, 3, 10}, {13, "Alarm_global", 30.0f, 3, 10},
            {14, "Explosion", 50.0f, 3, 10}, {15, "HelpRequest", 5.0f, 3, 8},
            {16, "DOOR", 4.0f, 0, 3}, {17, "DISTRACTION", 6.0f, 0, 3},
            {18, "Moaning", 3.0f, 0, 4}, {19, "HitmanSuspicious", 5.0f, 0, 4},
            {20, "HitmanThreatening", 10.0f, 0, 4}, {21, "ShotLowVelAmmo", 10.0f, 0, 10}
        };
        Glacier::SAudioEventNoiseLevel NoiseLevels[] = {
            {0, {}, 2.0f}, {1, {}, 1.5f}, {2, {}, 1.0f},
            {3, {}, 0.61000001f}, {4, {}, 0.2f}, {5, {}, 0.0f}
        };
    }

    void ZHM3LevelControl::Init2()
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const auto settings = gameData->m_pDifficultySettings->aSettings[gameData->GetDifficulty()];
        Events[1].fAudiableDistance = settings.fshothearingrange;
        Events[5].fAudiableDistance = settings.fscreamhearingrange;
        Events[4].fAudiableDistance = settings.fscreamhearingrange;
        Events[8].fAudiableDistance = settings.fcheckfootstepsbehindrange;
        if (auto* soundDll = Glacier::g_pSysInterface->GetSoundDll()) soundDll->RegisterAudioEvents(Events, NoiseLevels);
        SubscribeHitmanChangeClothes(m_pBaseGeom->GetRef());
    }
}
