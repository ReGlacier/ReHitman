#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM04.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Runtime/ZEnum.h>

namespace Hitman
{
    namespace
    {
        using namespace Glacier::RTP;
        using Glacier::ZEnumEntry;
        using Glacier::ZEnumInfo;
        ZEnumEntry AgentValues[] = {
            {nullptr, eANormal, "eANormal"}, {&AgentValues[0], eAFakeDeath, "eAFakeDeath"},
            {&AgentValues[1], eAInTheMorgue, "eAInTheMorgue"}, {&AgentValues[2], eARevived, "eARevived"},
            {&AgentValues[3], eADead, "eADead"}};
        ZEnumInfo AgentInfo{&AgentValues[4], "eAgentSmithState", 4};
        ZEnumEntry GlobeValues[] = {
            {nullptr, eClosed, "eClosed"}, {&GlobeValues[0], eOpened, "eOpened"},
            {&GlobeValues[1], eOpening, "eOpening"}, {&GlobeValues[2], eClosing, "eClosing"}};
        ZEnumInfo GlobeInfo{&GlobeValues[3], "eGlobeLidState", 4};
#define M04_PROPERTY(Type, Name, Field, Next, Table, Filter) \
        ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Table, \
            .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZHM3LevelControlM04, Field))};
        // PC 0x80BA38..0x80BD10; these six base fields are repeated in the native chain.
        M04_PROPERTY(Glacier::ZGEOMREF, WaterSplash, m_rWaterSplashParticleSystem, nullptr, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::REFTAB32, Suitcases, m_rtSuitcaseBoxes, WaterSplash, Data_REFTAB32, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, SecurityDevice, m_rSecurityDevice, Suitcases, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZSDOwner, Music, m_Music, SecurityDevice, Data_ZSDOwner, 1)
        M04_PROPERTY(Glacier::REFTAB32, Clothes, m_rtClothlist, Music, Data_REFTAB32, 1)
        M04_PROPERTY(Glacier::REFTAB32, Items, m_BeginningItems, Clothes, Data_REFTAB32, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, DumbBellAction, m_rDumbBellAction, Items, Data_ZGEOMREF, 2)
        M04_PROPERTY(Glacier::ZGEOMREF, GasAction, m_rGasAction, DumbBellAction, Data_ZGEOMREF, 2)
        M04_PROPERTY(Glacier::ZGEOMREF, GlobeAction, m_rGlobeAction, GasAction, Data_ZGEOMREF, 2)
        M04_PROPERTY(float, AnimLength, m_fAnimLength, GlobeAction, Data_float, 2)
        ZEnumProperty GlobeState{.m_Node = {.m_Next = AnimLength, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Enum, .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM04, m_eGlobeLidState), .m_Info = &GlobeInfo};
        M04_PROPERTY(Glacier::ZGEOMREF, AgentAction, m_rAgentAction, GlobeState, Data_ZGEOMREF, 2)
        ZEnumProperty AgentState{.m_Node = {.m_Next = AgentAction, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Enum, .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM04, m_eAgentState), .m_Info = &AgentInfo};
        M04_PROPERTY(Glacier::ZGEOMREF, Optional2, m_rOptTarget2, AgentState, Data_ZGEOMREF, 2)
        M04_PROPERTY(Glacier::ZGEOMREF, Optional1, m_rOptTarget1, Optional2, Data_ZGEOMREF, 2)
        M04_PROPERTY(Glacier::ZGEOMREF, FinalPhoto, m_rFinalTargetPhoto, Optional1, Data_ZGEOMREF, 2)
        M04_PROPERTY(Glacier::ZGEOMREF, FinalTarget, m_rFinalTargetRef, FinalPhoto, Data_ZGEOMREF, 2)
        M04_PROPERTY(Glacier::REFTAB, TherapistClothes, m_bHMasTherapistClothe, FinalTarget, Data_REFTAB, 1)
        M04_PROPERTY(Glacier::REFTAB, WardenClothes, m_bHMasWardenClothes, TherapistClothes, Data_REFTAB, 1)
        M04_PROPERTY(Glacier::REFTAB, GuardClothes, m_bHMasGuardClothes, WardenClothes, Data_REFTAB, 1)
        M04_PROPERTY(Glacier::REFTAB, PatientClothes, m_bHMasPatientClothes, GuardClothes, Data_REFTAB, 1)
        M04_PROPERTY(Glacier::REFTAB, BodyguardClothes, m_bHMasBodyguardClothe, PatientClothes, Data_REFTAB, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, GasSound, m_rsGasTankSound, BodyguardClothes, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Phone, m_rMobilePhone, GasSound, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Balcony, m_rBalconyGuy, Phone, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Gas, m_rGasTank, Balcony, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Locker, m_rLockerBox, Gas, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Escape, m_rActionEscape, Locker, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, DumbBell, m_rDumbBell, Escape, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZAUDIOREF, CloseSound, m_rGlobeCloseSound, DumbBell, Data_ZAUDIOREF, 1)
        M04_PROPERTY(Glacier::ZAUDIOREF, OpenSound, m_rGlobeOpenSound, CloseSound, Data_ZAUDIOREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Globe, m_rGlobe, OpenSound, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Path, m_rPathToMorgueSpline, Globe, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Elevator, m_rElevDoor, Path, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Cell, m_rCellDoor, Elevator, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Bed, m_rHospitalBed, Cell, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Warden, m_rSpecWarden, Bed, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::REFTAB, Photos, m_rTargetPhotos, Warden, Data_REFTAB, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Agent, m_rAgentSmith, Photos, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, DoorGuard, m_rMetalDoorGuard, Agent, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::ZGEOMREF, Nurse, m_rReceptionNurse, DoorGuard, Data_ZGEOMREF, 1)
        M04_PROPERTY(Glacier::REFTAB, Targets, m_rTargets, Nurse, Data_REFTAB, 1)
#undef M04_PROPERTY
    }
    DEFINE_ROUT_CLASS(ZHM3LevelControlM04, ZBoxPrimitive, LevelControlM04,
        0x130, 1, 0x0080BD10, Targets, ZHM3LevelControl);
}
