#include <BloodMoney/Game/OnLevel/ZVCR.h>

#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    ZVCR::ZVCR()
        : m_pAction(nullptr)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZVCR::GetProperties() const
    {
        return Info;
    }

    void ZVCR::PostInit2()
    {
        if (m_pAction)
            return;

        ZASSERT(m_pBaseGeom);
        ZASSERT(m_StealTapeMessage);
        m_pAction = Glacier::ZAction::AddAction(m_pBaseGeom,
            "AllLevels/Actions/StealTape", "AllLevels/Actions/StealTape",
            Glacier::AT_STEALTAPE, static_cast<Glacier::ZMSGID>(m_StealTapeMessage),
            m_pBaseGeom->GetRef(), 100, 0);
        m_pAction->Show();
    }

    int ZVCR::Command(Glacier::ZMSGID message, Glacier::ZDATA)
    {
        ZASSERT(m_StealTapeMessage);
        if (message == static_cast<Glacier::ZMSGID>(m_StealTapeMessage))
        {
            auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (auto* level = game->m_LevelControl)
            {
                level->m_bTapeStolen = true;
                ZHM3LevelControl::m_stats.m_lCaughtOnTape = 0;
            }
            m_pAction->Hide();
            ZASSERT(m_pBaseGeom);
            game->m_Hitman3->StartActionStealTape(m_pBaseGeom);
        }
        return 0;
    }

    void ZVCR::SetTapeStolen(bool value)
    {
        if (auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl)
            level->m_bTapeStolen = value;
    }

    bool ZVCR::TapeWasStolen()
    {
        auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl;
        return level && level->m_bTapeStolen;
    }

    namespace VCRProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZAction*> Action{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAction_ptr,
            .m_Offset = CLASS_PROPERTY(ZVCR, m_pAction)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZVCR, ZGEOM, VCR, 32, 0, 0x80D7B4,
        VCRProperties::Action, Glacier::ZEventBase, nullptr);
    STATIC_CLASS_VAR_IMPL(ZVCR, Glacier::ZMessageResolver, m_StealTapeMessage,
        0x9AF058, {"StealTape"});
}
