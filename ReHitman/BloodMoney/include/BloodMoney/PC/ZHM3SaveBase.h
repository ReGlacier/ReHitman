#pragma once

#include <BloodMoney/PC/IHM3SaveInterface.h>

namespace Hitman
{
    class ZHM3SaveBase : public IHM3SaveInterface
    {
    public:
        static bool s_bLoadingSaveGame;
        static bool s_bKeepSave;
        static int s_iNumOfSaves;
        static SGameInfo s_aGameInfo[3];

        ZHM3SaveBase();
        ~ZHM3SaveBase();

        int GetNumOfSaves() override;
        void IncNumOfSaves() override;
        void KeepSave() override;
        void RenewKeepSave() override;
        void SetSaveGameSlot(int iSlotIdx) override;
        int GetSaveGameSlot() override;
        const ENUMERATED_PROFILES* GetEnumeratedProfiles() override;
        const SGameInfo* GetGameInfo(int iGameIdx) override;
        int GetNumOfGameInfo() override;
        const SProfileInfo* GetProfileInfo(const char* psProfileName) override;

    protected:
        void AddProfile(const SProfileInfo& rProfileInfo);
        void RemoveProfile(const SProfileInfo& rProfileInfo);
        void UpdateSaveInfo(const SGameInfo& rGameInfo);
        void ClearEnumeratedProfiles();
        void ClearEnumeratedGames();
        void SetLoadingGame();
        bool GetLoadedSaveGame() const;

    public:
        int m_iSaveGameSlot;
        ENUMERATED_PROFILES m_EnumeratedProfiles;
        bool m_bLoadedSaveGame;
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(ZHM3SaveBase, 0x18);
    RE_VERIFY_OFFSET(ZHM3SaveBase, m_iSaveGameSlot, 0x04);
    RE_VERIFY_OFFSET(ZHM3SaveBase, m_EnumeratedProfiles, 0x08);
    RE_VERIFY_OFFSET(ZHM3SaveBase, m_bLoadedSaveGame, 0x14);
}
