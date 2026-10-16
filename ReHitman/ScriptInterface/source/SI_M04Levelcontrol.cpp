#include <SI/SI_M04Levelcontrol.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM04.h>

namespace Glacier
{
    namespace
    {
        Hitman::ZHM3LevelControlM04* LevelControlM04()
        {
            return static_cast<Hitman::ZHM3LevelControlM04*>(
                static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_LevelControl);
        }
    }

    char M04Levelcontrol__Isglobeopen()
    {
        auto* level = LevelControlM04();
        return level && (level->m_eGlobeLidState == Hitman::eOpened ||
            level->m_eGlobeLidState == Hitman::eOpening);
    }

    char M04Levelcontrol__Didhmtalktoagent()
    {
        return LevelControlM04()->m_Vars.m_HMTalkedToAgent;
    }

    char M04Levelcontrol__Ishmashitman()
    {
        return LevelControlM04()->m_HMas.m_bHMasHitman;
    }

    char M04Levelcontrol__Ishmasbodyguard()
    {
        return LevelControlM04()->m_HMas.m_bHMasBodyguard;
    }

    char M04Levelcontrol__Ishmaspatient()
    {
        return LevelControlM04()->m_HMas.m_bHMasPatient;
    }

    char M04Levelcontrol__Ishmasguard()
    {
        return LevelControlM04()->m_HMas.m_bHMasGuard;
    }

    char M04Levelcontrol__Ishmaswarden()
    {
        return LevelControlM04()->m_HMas.m_bHMasWarden;
    }

    char M04Levelcontrol__Ishmastherapist()
    {
        return LevelControlM04()->m_HMas.m_bHMasTherapist;
    }
}
