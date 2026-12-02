#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM13.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    namespace
    {
        // PC 0x6C94B0. Callback result 2 retains the previous location playlist.
        int SelectM13LocationMusic(ZMusicController* music, Glacier::ZREF location)
        {
            int response = static_cast<int>(location);
            if (location && music->TryKeepLocationMusic(response))
                return response;
            if (location == 0)
            {
                music->SetCurrentFade(6.0f);
                return 0;
            }
            if (location != 1)
                return 2;

            music->AddToPlayList(0, 52, 0, 1.0f, 2.0f, 0.0f);
            music->AddToPlayList(0, 44, 0, 1.0f, 2.0f, 0.0f);
            music->AddSilenceToPlayList(0, 120.0f);
            music->AddToPlayList(0, 44, 0, 1.0f, 2.0f, 0.0f);
            return 0;
        }

        // PC 0x6C9560 / 0x6CA870.
        int PreventM13ActionMusicOnStop(ZMusicController* music, int)
        {
            if (music->m_lMode == 1)
                music->m_bLocationPreventsAction = true;
            return 0;
        }
    }

    // PC 0x6C9170.
    void ZHM3LevelControlM13::MusicInit()
    {
        ZHM3LevelControl::MusicInit();
        m_pMusicController->ResetActionList();
        m_pMusicController->AddToPlayList(1, 34, 0, 1.5f, 3.0f, 0.0f);
        m_pMusicController->AddToPlayList(1, 60, 0, 1.5f, 3.0f, 0.0f);
        m_pMusicController->m_onLocation = SelectM13LocationMusic;
        m_pMusicController->m_onStop = PreventM13ActionMusicOnStop;
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM13::Properties()
    {
        return Info;
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM13::GetProperties() const
    {
        return Properties();
    }

    namespace
    {
        using namespace Glacier::RTP;

        // PC 0x812334..0x8124B0, in reverse link order. Names are null in PC;
        // offsets in those records exclude the vptr, unlike CLASS_PROPERTY.
        ZDataProperty<bool> TableMoving{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_bTableMoving)};
        ZDataProperty<float> LevelCompleteTime{
            .m_Node = {.m_Next = TableMoving, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_fLevelCompleteTime)};
        ZDataProperty<int> DeathToll{
            .m_Node = {.m_Next = LevelCompleteTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_iDeathToll)};
        ZDataProperty<bool> TriggerHumanShield{
            .m_Node = {.m_Next = DeathToll, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_bTriggerHumanShield)};
        ZDataProperty<Glacier::ZGEOMREF> OutroMovie{
            .m_Node = {.m_Next = TriggerHumanShield, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM13, m_rOutroMovie))};
        ZDataProperty<Glacier::ZGEOMREF> EndCut{
            .m_Node = {.m_Next = OutroMovie, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM13, m_rEndCut))};
        ZDataProperty<Glacier::ZGEOMREF> Priest{
            .m_Node = {.m_Next = EndCut, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM13, m_rPriest))};
        ZDataProperty<Glacier::ZGEOMREF> LimoDriver{
            .m_Node = {.m_Next = Priest, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM13, m_rLimoDriver))};
        ZDataProperty<Glacier::ZGEOMREF> Journalist{
            .m_Node = {.m_Next = LimoDriver, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM13, m_rJournalist))};
        ZDataProperty<Glacier::ZGEOMREF> WheelChairGuy{
            .m_Node = {.m_Next = Journalist, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM13, m_rWheelChairGuy))};
        ZDataProperty<float[3]> PreviousMoveSpeed{
            .m_Node = {.m_Next = WheelChairGuy, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3LevelControlM13, m_vPreviousMoveSpeed))};
        ZDataProperty<float> HeartBeatBoost{
            .m_Node = {.m_Next = PreviousMoveSpeed, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_fHeartBeatBoost)};
        ZDataProperty<uint32_t> HeartBeatSound{
            .m_Node = {.m_Next = HeartBeatBoost, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_uint,
            .m_Offset = reinterpret_cast<uint32_t*>(CLASS_PROPERTY(ZHM3LevelControlM13, m_sndHeartBeat))};
        ZDataProperty<float> LastHeartBeat{
            .m_Node = {.m_Next = HeartBeatSound, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_fLastHeartBeat)};
        ZDataProperty<float> LeftTableTime{
            .m_Node = {.m_Next = LastHeartBeat, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_fLeftTableTime)};
        ZDataProperty<bool> HitmanLeftTable{
            .m_Node = {.m_Next = LeftTableTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_bHitmanLeftTable)};
        ZDataProperty<bool> HitmanRevived{
            .m_Node = {.m_Next = HitmanLeftTable, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_bHitmanRevived)};
        ZDataProperty<bool> FirstFrame{
            .m_Node = {.m_Next = HitmanRevived, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_bFirstFrame)};
        ZDataProperty<Glacier::ZGEOMREF> TrapDoor{
            .m_Node = {.m_Next = FirstFrame, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM13, m_rTrapDoor))};
        ZDataProperty<Glacier::ZGEOMREF> Table{
            .m_Node = {.m_Next = TrapDoor, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM13, m_rTable))};

        // PC head 0x815EEC -> 0x817AC0 -> 0x816AA0 -> 0x817608 ->
        // 0x817E64 -> 0x8161E0 -> 0x8124B0: inherited editor bindings.
        ZDataProperty<Glacier::ZGEOMREF> WaterSplash{
            .m_Node = {.m_Next = Table, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM13, m_rWaterSplashParticleSystem))};
        ZDataProperty<Glacier::REFTAB32> SuitcaseBoxes{
            .m_Node = {.m_Next = WaterSplash, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_rtSuitcaseBoxes)};
        ZDataProperty<Glacier::ZGEOMREF> SecurityDevice{
            .m_Node = {.m_Next = SuitcaseBoxes, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM13, m_rSecurityDevice))};
        ZDataProperty<Glacier::ZSDOwner> Music{
            .m_Node = {.m_Next = SecurityDevice, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZSDOwner,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_Music)};
        ZDataProperty<Glacier::REFTAB32> Clothes{
            .m_Node = {.m_Next = Music, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_rtClothlist)};
        ZDataProperty<Glacier::REFTAB32> BeginningItems{
            .m_Node = {.m_Next = Clothes, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM13, m_BeginningItems)};
    }

    // PC registrar 0x74B4C0: size 0x668, id 0x130, version 1.
    // Restore the registrar's name, as for Hideout; the PC Info name is null.
    // The RTP parent is ZHM3LevelControl::Info (0x80721C), not ZEventBase.
    DEFINE_ROUT_CLASS(ZHM3LevelControlM13, ZBoxPrimitive, LevelControlM13,
        0x130, 1, 0x008124C4, BeginningItems, ZHM3LevelControl);
}
