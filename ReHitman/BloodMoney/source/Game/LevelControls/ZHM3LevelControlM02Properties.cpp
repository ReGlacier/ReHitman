#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM02.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    namespace
    {
        using namespace Glacier::RTP;
#define M02_PROPERTY(Type, Name, Field, Next, Table, Filter) \
        ZDataProperty<Type> Name{.m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZHM3LevelControlM02, Field))};
        M02_PROPERTY(bool, AphroUsed, m_bAphroUsed, nullptr, Data_bool, 2)
        M02_PROPERTY(bool, HeliKey, m_bHeliKeyRetrieved, AphroUsed, Data_bool, 2)
        M02_PROPERTY(bool, VideoTape, m_bVideoTapeRetrieved, HeliKey, Data_bool, 2)
        M02_PROPERTY(bool, SonDead, m_bGovenorSonDead, VideoTape, Data_bool, 2)
        M02_PROPERTY(bool, BossDead, m_bPornBossDead, SonDead, Data_bool, 2)
        M02_PROPERTY(Glacier::ZGEOMREF, Cutout, m_rJacuzziPathfinderCutout, BossDead, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, EscapeVideo, m_rEscapeVideoPlayer, Cutout, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, WaterBox, m_rJacuzziWaterBox, EscapeVideo, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, PoisonAction, m_rPoisonGlassAction, WaterBox, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, PornBoss, m_rPornBoss, PoisonAction, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, PianoBartender, m_rPianoBartender, PornBoss, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, Pilot, m_rPilot, PianoBartender, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, ExitHelipad, m_rExitBoxHelipad, Pilot, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, ExitPier, m_rExitBoxPier, ExitHelipad, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, Waiter, m_rWaiter, ExitPier, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, Girl3, m_rJacuzziGirl3, Waiter, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, Girl2, m_rJacuzziGirl2, Girl3, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, Girl1, m_rJacuzziGirl1, Girl2, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, Guard, m_rStaffFuseboxGuard, Girl1, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, VIPGuest, m_rVIPGuest, Guard, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, VIPDrink, m_rVIPDrink, VIPGuest, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, Bottle, m_rBottleChampagne, VIPDrink, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, SecondLevelControl, m_rlvlctrl2, Bottle, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, Aphro, m_rAphrodisiac, SecondLevelControl, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, GovDrink, m_rGovSonDrink, Aphro, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, SlapGirl, m_rSlapGirl, GovDrink, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, Son, m_rGovernorSon, SlapGirl, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, LaserBeam, m_rLaserBeamCheckInside, Son, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, WaterSplash, m_rWaterSplashParticleSystem, LaserBeam, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, BreathEmitter, m_rBreathEmitter, WaterSplash, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::REFTAB32, Suitcases, m_rtSuitcaseBoxes, BreathEmitter, Data_REFTAB32, 1)
        M02_PROPERTY(Glacier::ZGEOMREF, SecurityDevice, m_rSecurityDevice, Suitcases, Data_ZGEOMREF, 1)
        M02_PROPERTY(Glacier::ZSDOwner, Music, m_Music, SecurityDevice, Data_ZSDOwner, 1)
        M02_PROPERTY(Glacier::REFTAB32, Clothes, m_rtClothlist, Music, Data_REFTAB32, 1)
        M02_PROPERTY(Glacier::REFTAB32, Items, m_BeginningItems, Clothes, Data_REFTAB32, 1)
#undef M02_PROPERTY
    }
    DEFINE_ROUT_CLASS(ZHM3LevelControlM02, ZBoxPrimitive, LevelControlM02, 0x130, 1, 0x813270, Items, ZHM3LevelControl);
}
