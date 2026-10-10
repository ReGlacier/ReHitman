#include <BloodMoney/PC/ZHM3SaveBase.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZGameData.h>

#include <cstring>

namespace Hitman
{
    bool ZHM3SaveBase::s_bLoadingSaveGame = false;
    bool ZHM3SaveBase::s_bKeepSave = false;
    int ZHM3SaveBase::s_iNumOfSaves = 0;
    SGameInfo ZHM3SaveBase::s_aGameInfo[3];

    ZHM3SaveBase::ZHM3SaveBase()
        : m_iSaveGameSlot(0)
        , m_bLoadedSaveGame(s_bKeepSave)
    {
        if (s_bKeepSave)
        {
            s_bKeepSave = false;
        }
        else
        {
            for (int i = 0; i < 3; ++i)
            {
                s_aGameInfo[i] = SGameInfo();
                s_aGameInfo[i].iSaveSlot = i;
            }
            s_iNumOfSaves = 0;
        }

        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData && pGameData->m_LevelLinking.IsProfileValid())
        {
            SProfileInfo profile;
            profile.sProfileName = Glacier::zstring(reinterpret_cast<const char*>(pGameData->m_LevelLinking.m_Profile));
            std::memcpy(&profile.iProfileId, pGameData->m_LevelLinking.m_Profile + 0x5C00, sizeof(profile.iProfileId));
            AddProfile(profile);
        }
    }

    ZHM3SaveBase::~ZHM3SaveBase() = default;

    int ZHM3SaveBase::GetNumOfSaves()
    {
        return s_iNumOfSaves;
    }

    void ZHM3SaveBase::IncNumOfSaves()
    {
        ++s_iNumOfSaves;

        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!pGameData)
            return;

        uint8_t* pProfile = pGameData->m_LevelLinking.m_Profile;
        int difficulty;
        std::memcpy(&difficulty, pProfile + 0x5C04, sizeof(difficulty));
        int level;
        std::memcpy(&level, pProfile + 0x64 + 0x16F0 * difficulty, sizeof(level));
        int saves;
        uint8_t* pSaveCount = pProfile + 0x108 + 0x10C * level + 0x16F0 * difficulty;
        std::memcpy(&saves, pSaveCount, sizeof(saves));
        ++saves;
        std::memcpy(pSaveCount, &saves, sizeof(saves));
    }

    void ZHM3SaveBase::KeepSave()
    {
        s_bKeepSave = true;
    }

    void ZHM3SaveBase::RenewKeepSave()
    {
        s_bKeepSave = m_bLoadedSaveGame;
    }

    void ZHM3SaveBase::SetSaveGameSlot(int iSlotIdx)
    {
        m_iSaveGameSlot = iSlotIdx;
    }

    int ZHM3SaveBase::GetSaveGameSlot()
    {
        return m_iSaveGameSlot;
    }

    const ENUMERATED_PROFILES* ZHM3SaveBase::GetEnumeratedProfiles()
    {
        return &m_EnumeratedProfiles;
    }

    const SGameInfo* ZHM3SaveBase::GetGameInfo(int iGameIdx)
    {
        return &s_aGameInfo[iGameIdx];
    }

    int ZHM3SaveBase::GetNumOfGameInfo()
    {
        return 3;
    }

    const SProfileInfo* ZHM3SaveBase::GetProfileInfo(const char* psProfileName)
    {
        SProfileInfo profile;
        profile.sProfileName = Glacier::zstring(psProfileName);
        for (auto& enumeratedProfile : m_EnumeratedProfiles)
        {
            if (enumeratedProfile == profile)
                return &enumeratedProfile;
        }
        return nullptr;
    }

    void ZHM3SaveBase::AddProfile(const SProfileInfo& rProfileInfo)
    {
        for (const auto& profile : m_EnumeratedProfiles)
        {
            if (profile == rProfileInfo)
            {
                if (rProfileInfo.bCorrupt && profile.iProfileId != rProfileInfo.iProfileId)
                    m_EnumeratedProfiles.push_back(rProfileInfo);
                return;
            }
        }
        m_EnumeratedProfiles.push_back(rProfileInfo);
    }

    void ZHM3SaveBase::RemoveProfile(const SProfileInfo& rProfileInfo)
    {
        for (auto it = m_EnumeratedProfiles.begin(); it != m_EnumeratedProfiles.end(); ++it)
        {
            if (*it == rProfileInfo)
            {
                m_EnumeratedProfiles.erase(it);
                return;
            }
        }
    }

    void ZHM3SaveBase::UpdateSaveInfo(const SGameInfo& rGameInfo)
    {
        s_aGameInfo[rGameInfo.iSaveSlot] = rGameInfo;
    }

    void ZHM3SaveBase::ClearEnumeratedProfiles()
    {
        m_EnumeratedProfiles.clear();
    }

    void ZHM3SaveBase::ClearEnumeratedGames()
    {
        for (int i = 0; i < 3; ++i)
        {
            s_aGameInfo[i] = SGameInfo();
            s_aGameInfo[i].iSaveSlot = i;
        }
    }

    void ZHM3SaveBase::SetLoadingGame()
    {
        s_bLoadingSaveGame = true;
    }

    bool ZHM3SaveBase::GetLoadedSaveGame() const
    {
        return m_bLoadedSaveGame;
    }
}
