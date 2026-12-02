#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM07.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZSTL/StringUtils.h>

namespace Hitman
{
    // PC 0x6C1610 inlines construction without writing the derived flags.
    // A user-provided constructor prevents value-initialization from zeroing them.
    ZHM3LevelControlM07::ZHM3LevelControlM07()
    {
    }

    void ZHM3LevelControlM07::Init()
    {
        // VERIFIED WITH PC AT 0x6C1420
        ZHM3LevelControl::Init();
        auto* linking = &static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        if (linking)
        {
            if (!linking->IsGameInProgress())
                linking->Init(0, "SingleSceneRun", false);
            linking->SetCurrentLevel("M07");
        }
        m_bCrabBossKilled = false;
        m_bNegotiatorKilled = false;
        m_bGamblerKilled = false;
        m_bMessengerKilled = false;
        m_bPilotKilled = false;
        m_bMissionCompleted = false;
    }

    void ZHM3LevelControlM07::Init2()
    {
        // VERIFIED WITH PC AT 0x6B2C20
        ZHM3LevelControl::Init2();
    }

    void ZHM3LevelControlM07::CopyData(const Glacier::ZEventBase* source)
    {
        // VERIFIED WITH PC AT 0x6BE120
        ZHM3LevelControl::CopyData(source);
    }

    void ZHM3LevelControlM07::End()
    {
        // VERIFIED WITH PC AT 0x6C4050
        ZHM3LevelControl::End();
    }

    void ZHM3LevelControlM07::MusicInit()
    {
        // VERIFIED WITH PC AT 0x6B2C30
        ZHM3LevelControl::MusicInit();
    }

    void ZHM3LevelControlM07::FrameUpdate()
    {
        // VERIFIED WITH PC AT 0x6C1490
        if (m_bMissionCompleted)
            MissionCompleted();
    }

    void ZHM3LevelControlM07::CharacterKilled(Glacier::ZREF actorRef)
    {
        // VERIFIED WITH PC AT 0x6C14B0
        ZHM3LevelControl::CharacterKilled(actorRef);
        auto* actor = Glacier::ZGEOM::RefToPtr(actorRef);
        const auto parentName = [actor]()
        {
            const char* name = actor->m_baseGeom->ParentGroup()->m_baseGeom->m_Name;
            return name ? name : "<NONAME>";
        };
        if (Glacier::strcasecmp(parentName(), "Gambler") == 0)
            m_bGamblerKilled = true;
        else if (Glacier::strcasecmp(parentName(), "Negotiator") == 0)
            m_bNegotiatorKilled = true;
        else if (Glacier::strcasecmp(parentName(), "CrabGangBoss") == 0)
            m_bCrabBossKilled = true;
        else if (Glacier::strcasecmp(parentName(), "Messenger") == 0)
            m_bMessengerKilled = true;
        else if (Glacier::strcasecmp(parentName(), "Pilot") == 0)
            m_bPilotKilled = true;

        if (m_bNegotiatorKilled && m_bCrabBossKilled && m_bGamblerKilled
            && m_bMessengerKilled && m_bPilotKilled)
            m_bMissionCompleted = true;
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM07::Properties()
    {
        return Info;
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3LevelControlM07::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x6C1600
        return Info;
    }

    namespace
    {
        using namespace Glacier::RTP;

        // PC 0x816510 -> 0x815B38 -> 0x817538 -> 0x817A54 ->
        // 0x817698 -> 0x8165A0. None of the six mission flags is serialized.
        ZDataProperty<Glacier::ZGEOMREF> WaterSplash{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM07, m_rWaterSplashParticleSystem))};
        ZDataProperty<Glacier::REFTAB32> SuitcaseBoxes{
            .m_Node = {.m_Next = WaterSplash, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM07, m_rtSuitcaseBoxes)};
        ZDataProperty<Glacier::ZGEOMREF> SecurityDevice{
            .m_Node = {.m_Next = SuitcaseBoxes, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZHM3LevelControlM07, m_rSecurityDevice))};
        ZDataProperty<Glacier::ZSDOwner> Music{
            .m_Node = {.m_Next = SecurityDevice, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZSDOwner,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM07, m_Music)};
        ZDataProperty<Glacier::REFTAB32> Clothes{
            .m_Node = {.m_Next = Music, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM07, m_rtClothlist)};
        ZDataProperty<Glacier::REFTAB32> BeginningItems{
            .m_Node = {.m_Next = Clothes, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZHM3LevelControlM07, m_BeginningItems)};
    }

    DEFINE_ROUT_CLASS(ZHM3LevelControlM07, ZBoxPrimitive, LevelControlM07,
        0x130, 1, 0x00811990, BeginningItems, ZHM3LevelControl);
}
