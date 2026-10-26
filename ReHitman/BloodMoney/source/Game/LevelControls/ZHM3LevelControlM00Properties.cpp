#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM00.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <cstring>

namespace Hitman
{
    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM00::Properties()
    {
        return Info;
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM00::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x6B40D0
        return Info;
    }

    // PC 0x6B4300: the raw block and hash follow base serialization, without a filter gate.
    void ZHM3LevelControlM00::LoadSave(Glacier::ISerializerStream& stream, bool saving)
    {
        ZHM3LevelControl::LoadSave(stream, saving);
        stream.ExchangeRaw(stream.GetToken("_p"), _p, sizeof(M00Data));
        int count = saving ? static_cast<int>(m_TutorialsHintsShown.Count()) : 0;
        stream.Exchange("NumDisplayedTutorials", count);
        if (saving)
        {
            uint32_t index = 0;
            while (auto* entry = m_TutorialsHintsShown.Next(&index))
                stream.Exchange("str", entry->m_Key);
        }
        else
        {
            // PC does not clear existing entries or free displaced keys here.
            for (int i = 0; i < count; ++i)
            {
                const char* id = nullptr;
                stream.Exchange("str", id);
                auto* copy = static_cast<char*>(ZUniMemory::Allocate(static_cast<int>(std::strlen(id) + 1)));
                std::strcpy(copy, id);
                const char* key = copy;
                m_TutorialsHintsShown.Put(&key, 1, true);
            }
        }
    }

    namespace
    {
        using namespace Glacier::RTP;

        // PC records store offsets relative to the serializable subobject (+4).
        // Preserve null names, stream masks and exact linked-list order.
        ZDataProperty<Glacier::ZGEOMREF> PositionAfterGateCut{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rHMPositionAfterGateCut))};
        ZDataProperty<Glacier::ZGEOMREF> TestingRoomDoor2{
            .m_Node = {.m_Next = PositionAfterGateCut, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rTestingRoomDoor2))};
        ZDataProperty<Glacier::ZGEOMREF> TestingRoomDoor1{
            .m_Node = {.m_Next = TestingRoomDoor2, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rTestingRoomDoor1))};
        ZDataProperty<Glacier::ZGEOMREF> CrateBakingSoda{
            .m_Node = {.m_Next = TestingRoomDoor1, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rCrateBakingSoda))};
        ZDataProperty<Glacier::ZGEOMREF> FactoryRoom{
            .m_Node = {.m_Next = CrateBakingSoda, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rFactoryRoom))};
        ZDataProperty<Glacier::ZGEOMREF> Chemist{
            .m_Node = {.m_Next = FactoryRoom, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rChemist))};
        ZDataProperty<Glacier::ZGEOMREF> WaterSplash{
            .m_Node = {.m_Next = Chemist, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rWaterSplashParticleSystem))};
        ZDataProperty<Glacier::REFTAB32> SuitcaseBoxes{
            .m_Node = {.m_Next = WaterSplash, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_rtSuitcaseBoxes)};
        ZDataProperty<Glacier::ZGEOMREF> SecurityDevice{
            .m_Node = {.m_Next = SuitcaseBoxes, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rSecurityDevice))};
        ZDataProperty<Glacier::REFTAB32> Clothes{
            .m_Node = {.m_Next = SecurityDevice, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_rtClothlist)};
        ZDataProperty<Glacier::ZSDOwner> Music{
            .m_Node = {.m_Next = Clothes, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZSDOwner,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_Music)};
        ZDataProperty<Glacier::REFTAB32> BeginningItems{
            .m_Node = {.m_Next = Music, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_BeginningItems)};
        ZDataProperty<Glacier::ZGEOMREF> ElephantBurned{
            .m_Node = {.m_Next = BeginningItems, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rElephantBurned))};
        ZDataProperty<Glacier::ZGEOMREF> Elephant{
            .m_Node = {.m_Next = ElephantBurned, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rElephant))};
        ZDataProperty<Glacier::ZGEOMREF> ActionEscape{
            .m_Node = {.m_Next = Elephant, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rActionEscape))};
        ZDataProperty<Glacier::ZGEOMREF> LawyerBurnedModel{
            .m_Node = {.m_Next = ActionEscape, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rLawyerBurnedModel))};
        ZDataProperty<Glacier::ZGEOMREF> Lawyer{
            .m_Node = {.m_Next = LawyerBurnedModel, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rLawyer))};
        ZDataProperty<float> TimeSmokeLawyer{
            .m_Node = {.m_Next = Lawyer, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_fTimeSmokeLawyer)};
        ZDataProperty<float> NewEmitTime{
            .m_Node = {.m_Next = TimeSmokeLawyer, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_fNewEmitTime)};
        ZDataProperty<float> TimeBurnLawyer{
            .m_Node = {.m_Next = NewEmitTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_fTimeBurnLawyer)};
        ZDataProperty<float> TimeEmitBurnLawyer{
            .m_Node = {.m_Next = TimeBurnLawyer, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_fTimeEmitBurnLawyer)};
        ZDataProperty<bool> WaitForForcedBriefingClose{
            .m_Node = {.m_Next = TimeEmitBurnLawyer, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_bWaitForForcedBriefingClose)};
        ZDataProperty<bool> BurnLawyer{
            .m_Node = {.m_Next = WaitForForcedBriefingClose, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_bBurnLawyer)};
        ZDataProperty<Glacier::ZGEOMREF> GasolineCan{
            .m_Node = {.m_Next = BurnLawyer, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rGasolineCan))};
        ZDataProperty<Glacier::ZGEOMREF> GasolineEmitter{
            .m_Node = {.m_Next = GasolineCan, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM00, m_rGasolineEmitter))};
        ZDataProperty<Glacier::REFTAB> BurnSmokeEmitters{
            .m_Node = {.m_Next = GasolineEmitter, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_lBurnSmokeEmitters)};
        ZDataProperty<Glacier::REFTAB> BurnFireEmitters{
            .m_Node = {.m_Next = BurnSmokeEmitters, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_lBurnFireEmitters)};
        ZDataProperty<Glacier::REFTAB> Burn{
            .m_Node = {.m_Next = BurnFireEmitters, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_lBurn)};
        ZDataProperty<bool> SwingKingDead{
            .m_Node = {.m_Next = Burn, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM00, m_bSwingKingDead)};
    }

    // PC 0x74AA00 / Info 0x80D740. The original Info name is null.
    DEFINE_ROUT_CLASS_NAMED(ZHM3LevelControlM00, ZBoxPrimitive, LevelControlM00,
        0x130, 1, 0x0080D740, SwingKingDead, ZHM3LevelControl, nullptr);
}
