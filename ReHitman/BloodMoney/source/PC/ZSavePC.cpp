#include <BloodMoney/PC/ZSavePC.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Data/ZLoadGameInfoPC.h>
#include <Glacier/Filesystem/ZSysFile.h>
#include <Glacier/GUI/XMLInterface/System/IOptionsInterface.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/Serializer/ZFileOutputStreamWintel.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/MYSTR.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>

#include <Windows.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        constexpr int kProfileDataSize = 24208;
        constexpr int kSettingsDataOffset = 23692;
        constexpr int kSettingsDataSize = 256;
        constexpr int kNumSaveSlots = 3;

        alignas(Glacier::ZLoadGameInfoPC) uint8_t s_LoadGameInfoStorage[sizeof(Glacier::ZLoadGameInfoPC)];

        const char* ProfileFileName()
        {
            return Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
                "AllLevels/Interface", "Profile");
        }

        bool IsDotDirectory(const char* psName)
        {
            return psName[0] == '.' && (psName[1] == '\0' || (psName[1] == '.' && psName[2] == '\0'));
        }

        bool RemoveDirectoryContents(const char* psDirectory)
        {
            Glacier::zstring pattern;
            pattern.format("%s\\*", psDirectory);

            WIN32_FIND_DATAA findData{};
            HANDLE hFind = FindFirstFileA(pattern.c_str(), &findData);
            bool failed = false;
            if (hFind != INVALID_HANDLE_VALUE)
            {
                do
                {
                    if (IsDotDirectory(findData.cFileName))
                        continue;

                    Glacier::zstring path;
                    path.format("%s\\%s", psDirectory, findData.cFileName);
                    if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
                    {
                        if (!RemoveDirectoryContents(path.c_str()) || !RemoveDirectoryA(path.c_str()))
                            failed = true;
                    }
                    else if (!DeleteFileA(path.c_str()))
                    {
                        failed = true;
                    }
                }
                while (FindNextFileA(hFind, &findData));
                FindClose(hFind);
            }
            return !failed;
        }
    }

    ZSavePC::ZSavePC()
        : m_pLevelLinking(&static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking)
        , m_pProfileData(m_pLevelLinking->m_Profile)
        , m_bDeferLoad(true)
    {
    }

    ZSavePC::~ZSavePC() = default;

    bool ZSavePC::SaveDeviceChangeSinceLastSave()
    {
        return false;
    }

    void ZSavePC::ResetSaveDeviceChangeSinceLastSave()
    {
    }

    bool ZSavePC::CheckSaveDevice()
    {
        return false;
    }

    void ZSavePC::ForceCheckSaveDevice()
    {
    }

    int ZSavePC::DoSaveDeviceCheck()
    {
        return 0;
    }

    bool ZSavePC::ProfileOnSaveDevice()
    {
        return false;
    }

    int ZSavePC::ResetProfileOnSaveDevice()
    {
        return EnumerateProfiles(false);
    }

    int ZSavePC::CreateNewProfile(bool bAsync)
    {
        if (bAsync)
        {
            EnumerateProfiles(false);
            const char* psProfileName = reinterpret_cast<const char*>(m_pProfileData);
            if (GetProfileInfo(psProfileName))
                return 3;
            return static_cast<int>(m_EnumeratedProfiles.size()) >= GetMaxNumberOfProfiles() ? 4 : 0;
        }

        const Glacier::zstring path = GetCurrentProfilePath();
        Glacier::g_pSysFile->MakeDirNested(path.c_str());
        return SaveProfile(false);
    }

    int ZSavePC::LoadProfile(bool bAsync)
    {
        if (bAsync)
            return 0;
        return ReadCurrentProfile();
    }

    int ZSavePC::SaveProfile(bool bAsync)
    {
        if (bAsync)
            return 0;

        SaveSettings();

        const Glacier::zstring path = GetProfileFilePath();
        void* pFile = Glacier::g_pSysFile->Create(path.c_str());
        if (!pFile)
            return 2;
        Glacier::g_pSysFile->WriteTo(pFile, m_pProfileData, kProfileDataSize);
        Glacier::g_pSysFile->Close(pFile);
        return 0;
    }

    int ZSavePC::DeleteProfile(bool)
    {
        const Glacier::zstring path = GetCurrentProfilePath();
        const bool contentsRemoved = RemoveDirectoryContents(path.c_str());
        return contentsRemoved && RemoveDirectoryA(path.c_str()) ? 0 : 12;
    }

    int ZSavePC::EnumerateProfiles(bool bAsync)
    {
        if (bAsync)
            return 0;

        ClearEnumeratedProfiles();
        const Glacier::zstring profilesPath = GetProfilesPath();
        Glacier::zstring pattern;
        pattern.format("%s\\*", profilesPath.c_str());

        WIN32_FIND_DATAA findData{};
        HANDLE hFind = FindFirstFileA(pattern.c_str(), &findData);
        if (hFind != INVALID_HANDLE_VALUE)
        {
            do
            {
                if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 || IsDotDirectory(findData.cFileName))
                    continue;

                SProfileInfo profile;
                profile.sProfileName = Glacier::zstring(findData.cFileName);

                Glacier::zstring profileFile;
                profileFile.format("%s\\%s\\%s.pro", profilesPath.c_str(), findData.cFileName, ProfileFileName());
                void* pFile = Glacier::g_pSysFile->Open(profileFile.c_str());
                if (!pFile)
                    continue;

                uint8_t profileData[kProfileDataSize];
                const int bytesRead = Glacier::g_pSysFile->ReadFrom(pFile, profileData, kProfileDataSize);
                Glacier::g_pSysFile->Close(pFile);
                if (bytesRead != kProfileDataSize)
                    continue;

                profile.sProfileName = Glacier::zstring(reinterpret_cast<const char*>(profileData));
                std::memcpy(&profile.iProfileId, profileData + 0x5C00, sizeof(profile.iProfileId));
                AddProfile(profile);
            }
            while (FindNextFileA(hFind, &findData));
            FindClose(hFind);
        }

        return m_EnumeratedProfiles.empty() ? 5 : 0;
    }

    int ZSavePC::CreateNewSaveGame(bool bAsync)
    {
        return bAsync ? 0 : SaveGame(false);
    }

    int ZSavePC::SaveGame(bool bAsync)
    {
        if (bAsync)
            return 0;

        const Glacier::zstring controlPath = GetSaveGamePath(m_iSaveGameSlot, "control");
        const Glacier::zstring dataPath = GetSaveGamePath(m_iSaveGameSlot, "data");
        Glacier::ZFileOutputStreamWintel controlStream(controlPath.c_str());
        Glacier::ZFileOutputStreamWintel dataStream(dataPath.c_str());
        Glacier::g_pSysInterface->m_pEngineData->SaveGame(controlStream, dataStream);

        SGameInfo info;
        info.iSaveSlot = m_iSaveGameSlot;
        info.iLevelNum = 0;
        while (info.iLevelNum < 13 && m_pLevelLinking->IsCompleted(info.iLevelNum))
            ++info.iLevelNum;
        info.iFileTime = Glacier::g_pSysFile->GetCurrentFileTime();
        info.bEmpty = false;
        UpdateSaveInfo(info);
        WriteSaveInfo();
        return controlStream.m_Error || dataStream.m_Error ? 2 : 0;
    }

    int ZSavePC::LoadGame(bool bAsync)
    {
        if (bAsync)
        {
            if (!m_bDeferLoad)
                return LoadGame(false);
            Glacier::g_pSysInterface->m_pEngineData->SetLoadCallBack(this);
            m_bDeferLoad = false;
            return 0;
        }

        const Glacier::zstring controlPath = GetSaveGamePath(m_iSaveGameSlot, "control");
        const Glacier::zstring dataPath = GetSaveGamePath(m_iSaveGameSlot, "data");
        auto* pLoadInfo = znew_placement(reinterpret_cast<Glacier::ZLoadGameInfoPC*>(s_LoadGameInfoStorage));
        pLoadInfo->SetFilenames(controlPath.c_str(), dataPath.c_str());
        Glacier::g_pSysInterface->m_pEngineData->DoLoadScene();
        return 0;
    }

    int ZSavePC::EnumerateGames(bool)
    {
        return 0;
    }

    int ZSavePC::Format(bool)
    {
        ZASSERT(false);
        return 0;
    }

    int ZSavePC::MaxNumberOfSaveGames()
    {
        return -1;
    }

    int ZSavePC::BootCheck()
    {
        return 0;
    }

    int ZSavePC::GetSaveGameSize()
    {
        return 0;
    }

    int ZSavePC::GetMaxNumberOfProfiles()
    {
        return 20;
    }

    int ZSavePC::GetMissingSpace()
    {
        return 0;
    }

    int ZSavePC::GetStatus()
    {
        return 0;
    }

    void ZSavePC::SaveSettings()
    {
        auto* pMenuElements = static_cast<Glacier::ZMenuElements*>(Glacier::g_pGameData->m_pMenuElements);
        Glacier::IOptionsInterface* pOptions = pMenuElements->GetOptionsInterface();
        ZASSERT(pOptions->GetSize() < 64);

        int32_t values[64]{};
        pOptions->SaveOptions(values, 64, 0);
        const Glacier::zstring path = GetCurrentProfilePath() + "\\Settings.dat";
        void* pFile = Glacier::g_pSysFile->Create(path.c_str());
        if (!pFile)
            return;
        Glacier::g_pSysFile->WriteTo(pFile, values, sizeof(values));
        Glacier::g_pSysFile->WriteTo(pFile, m_pProfileData + kSettingsDataOffset, kSettingsDataSize);
        Glacier::g_pSysFile->Close(pFile);
    }

    void ZSavePC::LoadSettings()
    {
        const Glacier::zstring path = GetCurrentProfilePath() + "\\Settings.dat";
        void* pFile = Glacier::g_pSysFile->Open(path.c_str());
        if (!pFile)
            return;

        int32_t values[64]{};
        Glacier::g_pSysFile->ReadFrom(pFile, values, sizeof(values));
        Glacier::g_pSysFile->ReadFrom(pFile, m_pProfileData + kSettingsDataOffset, kSettingsDataSize);
        Glacier::g_pSysFile->Close(pFile);

        auto* pMenuElements = static_cast<Glacier::ZMenuElements*>(Glacier::g_pGameData->m_pMenuElements);
        Glacier::IOptionsInterface* pOptions = pMenuElements->GetOptionsInterface();
        ZASSERT(pOptions->GetSize() < 64);
        pOptions->LoadOptions(values, 64, 0);
    }

    void ZSavePC::CallMe()
    {
        LoadGame(false);
    }

    Glacier::zstring ZSavePC::GetProfilesPath() const
    {
        const Glacier::MYSTR userPath = Glacier::g_pSysInterface->GetSuggestedUserPath();
        const char* psProfiles = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface", "Profiles");
        Glacier::zstring result;
        result.format("%sHitman Blood Money\\%s", static_cast<const char*>(userPath), psProfiles);
        return result;
    }

    Glacier::zstring ZSavePC::GetCurrentProfilePath() const
    {
        Glacier::zstring result;
        result.format("%s\\%s", GetProfilesPath().c_str(), reinterpret_cast<const char*>(m_pProfileData));
        return result;
    }

    Glacier::zstring ZSavePC::GetProfileFilePath() const
    {
        Glacier::zstring result;
        result.format("%s\\%s.pro", GetCurrentProfilePath().c_str(), ProfileFileName());
        return result;
    }

    Glacier::zstring ZSavePC::GetSaveInfoPath() const
    {
        Glacier::zstring result;
        result.format("%s\\SaveInfo", GetCurrentProfilePath().c_str());
        return result;
    }

    Glacier::zstring ZSavePC::GetSaveGamePath(int iSlot, const char* psExtension) const
    {
        Glacier::zstring result;
        result.format("%s\\SaveGame#%i.%s", GetCurrentProfilePath().c_str(), iSlot, psExtension);
        return result;
    }

    int ZSavePC::ReadCurrentProfile()
    {
        const Glacier::zstring path = GetProfileFilePath();
        void* pFile = Glacier::g_pSysFile->Open(path.c_str());
        if (!pFile)
            return 1;
        const int bytesRead = Glacier::g_pSysFile->ReadFrom(pFile, m_pProfileData, kProfileDataSize);
        Glacier::g_pSysFile->Close(pFile);
        return bytesRead == kProfileDataSize ? 0 : 1;
    }

    void ZSavePC::WriteSaveInfo()
    {
        const Glacier::zstring path = GetSaveInfoPath();
        void* pFile = Glacier::g_pSysFile->Create(path.c_str());
        if (!pFile)
            return;
        Glacier::g_pSysFile->WriteTo(pFile, s_aGameInfo, sizeof(s_aGameInfo));
        Glacier::g_pSysFile->Close(pFile);
    }
}
