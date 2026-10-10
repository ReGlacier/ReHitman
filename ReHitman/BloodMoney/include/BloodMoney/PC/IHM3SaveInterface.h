#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/STLport.h>
#include <Glacier/ZSTL/zstring.h>

namespace Hitman
{
    struct SProfileInfo
    {
        SProfileInfo();
        SProfileInfo(const SProfileInfo& copy);
        bool operator==(const SProfileInfo& rhs) const;

        Glacier::zstring sProfileName;
        int iProfileId;
        bool bCorrupt;
        RE_ADD_PADDING(3);
    };

    struct SGameInfo
    {
        SGameInfo();
        SGameInfo(const SGameInfo& copy);
        bool operator==(const SGameInfo& rhs) const;

        int iLevelNum;
        int iSaveSlot;
        uint64_t iFileTime;
        bool bEmpty;
        RE_ADD_PADDING(7);
    };

    using ENUMERATED_PROFILES = stlp::vector<SProfileInfo>;

    class IHM3SaveInterface
    {
    public:
        virtual bool SaveDeviceChangeSinceLastSave() = 0;
        virtual void ResetSaveDeviceChangeSinceLastSave() = 0;
        virtual bool CheckSaveDevice() = 0;
        virtual void ForceCheckSaveDevice() = 0;
        virtual int DoSaveDeviceCheck() = 0;
        virtual bool ProfileOnSaveDevice() = 0;
        virtual void ResetProfileOnSaveDevice() = 0;
        virtual int GetNumOfSaves() = 0;
        virtual void IncNumOfSaves() = 0;
        virtual void KeepSave() = 0;
        virtual void RenewKeepSave() = 0;
        virtual int CreateNewProfile(bool bAsync) = 0;
        virtual int LoadProfile(bool bAsync) = 0;
        virtual int SaveProfile(bool bAsync) = 0;
        virtual int DeleteProfile(bool bAsync) = 0;
        virtual int EnumerateProfiles(bool bAsync) = 0;
        virtual int CreateNewSaveGame(bool bAsync) = 0;
        virtual int SaveGame(bool bAsync) = 0;
        virtual int LoadGame(bool bAsync) = 0;
        virtual int EnumerateGames(bool bAsync) = 0;
        virtual int Format(bool bAsync) = 0;
        virtual int MaxNumberOfSaveGames() = 0;
        virtual int BootCheck() = 0;
        virtual int GetSaveGameSize() = 0;
        virtual int GetMaxNumberOfProfiles() = 0;
        virtual int GetMissingSpace() = 0;
        virtual int GetStatus() = 0;
        virtual void SetSaveGameSlot(int iSlotIdx) = 0;
        virtual int GetSaveGameSlot() = 0;
        virtual const ENUMERATED_PROFILES* GetEnumeratedProfiles() = 0;
        virtual const SGameInfo* GetGameInfo(int iGameIdx) = 0;
        virtual int GetNumOfGameInfo() = 0;
        virtual void SaveSettings() = 0;
        virtual void LoadSettings() = 0;
        virtual const SProfileInfo* GetProfileInfo(const char* psProfileName) = 0;
    };

    RE_VERIFY_SIZE(SProfileInfo, 0x14);
    RE_VERIFY_OFFSET(SProfileInfo, iProfileId, 0x0C);
    RE_VERIFY_OFFSET(SProfileInfo, bCorrupt, 0x10);
    RE_VERIFY_SIZE(SGameInfo, 0x18);
    RE_VERIFY_OFFSET(SGameInfo, iFileTime, 0x08);
    RE_VERIFY_OFFSET(SGameInfo, bEmpty, 0x10);
    RE_VERIFY_SIZE(IHM3SaveInterface, 0x04);
}
