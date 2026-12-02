#include <Glacier/Audio/ZAudio_Set3DMusic.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Music/ZMusicController.h>

namespace Glacier
{
    DEFINE_ROUT_CLASS_NAMED(ZAudio_Set3DMusic, ZSNDOBJ, Audio_Set3DMusic, 32, 0,
        0x80A4F0, nullptr, ZEventBase, nullptr);

    ZAudio_Set3DMusic::ZAudio_Set3DMusic()
    {
    }

    const RTP::ZPropertyInfo& ZAudio_Set3DMusic::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x5492A0
        return Info;
    }

    void ZAudio_Set3DMusic::Init()
    {
        // VERIFIED WITH PC AT 0x549230
        if (g_pGameData && static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_LevelControl)
        {
            auto* owner = GetGeom();
            auto* level = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_LevelControl;
            level->m_pMusicController->m_r3DMusic = owner->GetRef();
        }

        auto* owner = static_cast<ZSNDOBJ*>(GetGeom());
        if (owner->GetSoundObject())
            owner->GetSoundObject()->m_lSoundFlags &= ~2u;
    }
}
