#pragma once

#include <BloodMoney/PC/ZHM3SaveBase.h>
#include <Glacier/Data/ILoadCallBack.h>

namespace Hitman
{
    class ZLevelLinking;

    class ZSavePC : public ZHM3SaveBase, public Glacier::ILoadCallBack
    {
    public:
        ZSavePC();
        ~ZSavePC();

        bool SaveDeviceChangeSinceLastSave() override;
        void ResetSaveDeviceChangeSinceLastSave() override;
        bool CheckSaveDevice() override;
        void ForceCheckSaveDevice() override;
        int DoSaveDeviceCheck() override;
        bool ProfileOnSaveDevice() override;
        void ResetProfileOnSaveDevice() override;
        int CreateNewProfile(bool bAsync) override;
        int LoadProfile(bool bAsync) override;
        int SaveProfile(bool bAsync) override;
        int DeleteProfile(bool bAsync) override;
        int EnumerateProfiles(bool bAsync) override;
        int CreateNewSaveGame(bool bAsync) override;
        int SaveGame(bool bAsync) override;
        int LoadGame(bool bAsync) override;
        int EnumerateGames(bool bAsync) override;
        int Format(bool bAsync) override;
        int MaxNumberOfSaveGames() override;
        int BootCheck() override;
        int GetSaveGameSize() override;
        int GetMaxNumberOfProfiles() override;
        int GetMissingSpace() override;
        int GetStatus() override;
        void SaveSettings() override;
        void LoadSettings() override;
        void CallMe() override;

    private:
        Glacier::zstring GetProfilesPath() const;
        Glacier::zstring GetCurrentProfilePath() const;
        Glacier::zstring GetProfileFilePath() const;
        Glacier::zstring GetSaveInfoPath() const;
        Glacier::zstring GetSaveGamePath(int iSlot, const char* psExtension) const;
        int ReadCurrentProfile();
        void WriteSaveInfo();

    public:
        ZLevelLinking* m_pLevelLinking;
        uint8_t* m_pProfileData;
        bool m_bDeferLoad;
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(ZSavePC, 0x28);
    RE_VERIFY_OFFSET(ZSavePC, m_pLevelLinking, 0x1C);
    RE_VERIFY_OFFSET(ZSavePC, m_pProfileData, 0x20);
    RE_VERIFY_OFFSET(ZSavePC, m_bDeferLoad, 0x24);
}
