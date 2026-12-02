#include <SI/SI_Hm3Gui.h>

#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHM3GameData.h>

namespace Glacier
{
    void Hm3Gui__Displayinfo(const char* text)
    {
        if (auto* osd = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD)
            osd->AddInfo(text, true);
    }

    void Hm3Gui__Displaypipinfo(const char* text)
    {
        auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        if (game->m_OSD && game->m_LevelLinking.GetCurrentLevelNum() != 0)
            game->m_OSD->AddInfo(text, false);
    }

    void Hm3Gui__Displaywarning(const char* text)
    {
        if (auto* osd = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD)
            osd->AddWarning(text, true);
    }

    void Hm3Gui__Displaypipwarning(const char* text)
    {
        auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        if (game->m_OSD && game->m_LevelLinking.GetCurrentLevelNum() != 0)
            game->m_OSD->AddWarning(text, false);
    }

    void Hm3Gui__Displayhint(const char* text)
    {
        if (auto* osd = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD)
            osd->AddHint(text, true, false, 6, true, nullptr);
    }

    void Hm3Gui__Displaysubtitle(const char* text)
    {
        if (auto* osd = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD)
            osd->SetSubtitle(text, 0.0f);
    }

    void Hm3Gui__Displaysubtitletimed(const char* text, float duration)
    {
        if (auto* osd = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD)
            osd->SetSubtitle(text, duration);
    }
}
