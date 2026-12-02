#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM05.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Runtime/ZEnum.h>

namespace Hitman
{
    namespace
    {
        using namespace Glacier::RTP;
        Glacier::ZEnumEntry GarageValues[] = {
            {nullptr, eGClosed, "eGClosed"}, {&GarageValues[0], eGOpened, "eGOpened"},
            {&GarageValues[1], eGOpening, "eGOpening"}, {&GarageValues[2], eGClosing, "eGClosing"}};
        Glacier::ZEnumInfo GarageInfo{&GarageValues[3], "eGarageState", 4};
#define M05_PROPERTY(Type, Name, Field, Next, Table, Filter) \
        ZDataProperty<Type> Name{.m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZHM3LevelControlM05, Field))};
        // PC 0x80EE98..0x80F11C. Offsets in native descriptors exclude the vptr.
        M05_PROPERTY(int, Bodies, m_iBodiesFound, nullptr, Data_int, 2)
        M05_PROPERTY(int, Threatening, m_iThreateningGuards, Bodies, Data_int, 2)
        M05_PROPERTY(int, Suspicious, m_iSuspiciousGuards, Threatening, Data_int, 2)
        M05_PROPERTY(int, KilledFBI, m_KilledFBIGuards, Suspicious, Data_int, 2)
        M05_PROPERTY(bool, Backup, m_bGetMoreGuards, KilledFBI, Data_bool, 2)
        M05_PROPERTY(bool, Burned, m_bWifeBurned, Backup, Data_bool, 2)
        M05_PROPERTY(bool, Swap, m_bSwapWifeModel, Burned, Data_bool, 2)
        M05_PROPERTY(bool, Necklace, m_bNecklacePickedUp, Swap, Data_bool, 2)
        M05_PROPERTY(float, Interval, m_fNewEmitTime, Necklace, Data_float, 2)
        M05_PROPERTY(float, EmitTime, m_fTimeEmitBurnWife, Interval, Data_float, 2)
        M05_PROPERTY(float, BurnTime, m_fTimeBurnWife, EmitTime, Data_float, 2)
        M05_PROPERTY(float, SmokeTime, m_fTimeSmokeWife, BurnTime, Data_float, 2)
        M05_PROPERTY(bool, BurnWife, m_bBurnWife, SmokeTime, Data_bool, 2)
        ZEnumProperty GarageState{.m_Node = {.m_Next = BurnWife, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Enum, .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM05, m_eState), .m_Info = &GarageInfo};
        M05_PROPERTY(Glacier::ZGEOMREF, LinksBox, m_rGaragePathfinderExitBox, GarageState, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, DoorSound, m_rGarageDoorSound, LinksBox, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, Darts, m_rDarts, DoorSound, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, Airgun, m_rAirgun, Darts, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, DonutHack, m_rDonutHack, Airgun, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, DonutCrate, m_rDonutCrate, DonutHack, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, ExitBox, m_rExitBox, DonutCrate, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, GarageArea, m_rGarageDoorActionArea, ExitBox, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, GarageDoor, m_rGarageDoor, GarageArea, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, BBQ, m_rBBQ, GarageDoor, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, BurnedModel, m_rWifeBurnedModel, BBQ, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, Wife, m_rWitnessWife, BurnedModel, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, Witness, m_rWitness, Wife, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, Caterer, m_rCaterer, Witness, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, Guard2, m_rCameraGuard02, Caterer, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, Guard1, m_rCameraGuard01, Guard2, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::REFTAB, Smoke, m_lBurnSmokeEmitters, Guard1, Data_REFTAB, 1)
        M05_PROPERTY(Glacier::REFTAB, Fire, m_lBurnFireEmitters, Smoke, Data_REFTAB, 1)
        M05_PROPERTY(Glacier::REFTAB, Burn, m_lBurn, Fire, Data_REFTAB, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, WaterSplash, m_rWaterSplashParticleSystem, Burn, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::REFTAB32, Suitcases, m_rtSuitcaseBoxes, WaterSplash, Data_REFTAB32, 1)
        M05_PROPERTY(Glacier::ZGEOMREF, Security, m_rSecurityDevice, Suitcases, Data_ZGEOMREF, 1)
        M05_PROPERTY(Glacier::ZSDOwner, Music, m_Music, Security, Data_ZSDOwner, 1)
        M05_PROPERTY(Glacier::REFTAB32, Clothes, m_rtClothlist, Music, Data_REFTAB32, 1)
        M05_PROPERTY(Glacier::REFTAB32, Items, m_BeginningItems, Clothes, Data_REFTAB32, 1)
#undef M05_PROPERTY
    }
    DEFINE_ROUT_CLASS(ZHM3LevelControlM05, ZBoxPrimitive, LevelControlM05, 0x130, 1, 0x80F130, Items, ZHM3LevelControl);
}
