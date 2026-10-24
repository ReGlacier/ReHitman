#pragma once

#include <Glacier/ReGlacier.h>
#include <cstdint>

namespace Glacier
{
    class ZAssetManager;
    class ZLobbyProfileList;
    class ZLobbyProfileManager;

    // Borrowed SDK objects. The sole virtual slot is the native deleting destructor.
    class ZLobbyProfile
    {
    public:
        virtual ~ZLobbyProfile() = 0;

        bool Clear();
        bool SetCredentials(const char* name, const char* password);

        uint8_t m_bValid;                       // +0x04
        char* m_pszName;                        // +0x08
        char* m_pszPassword;                    // +0x0C
        ZLobbyProfileManager* m_pManager;       // +0x10
        uint8_t m_iIndex;                       // +0x14
    };
    RE_VERIFY_SIZE(ZLobbyProfile, 0x18);
    RE_VERIFY_OFFSET(ZLobbyProfile, m_bValid, 0x04);
    RE_VERIFY_OFFSET(ZLobbyProfile, m_pszName, 0x08);
    RE_VERIFY_OFFSET(ZLobbyProfile, m_pszPassword, 0x0C);
    RE_VERIFY_OFFSET(ZLobbyProfile, m_pManager, 0x10);
    RE_VERIFY_OFFSET(ZLobbyProfile, m_iIndex, 0x14);

    class ZLobbyProfileList
    {
    public:
        virtual ~ZLobbyProfileList() = 0;

        ZLobbyProfile* m_apProfiles[16];         // +0x04
        uint8_t m_iNumProfiles;                 // +0x44
        ZLobbyProfileManager* m_pManager;       // +0x48
    };
    RE_VERIFY_SIZE(ZLobbyProfileList, 0x4C);
    RE_VERIFY_OFFSET(ZLobbyProfileList, m_apProfiles, 0x04);
    RE_VERIFY_OFFSET(ZLobbyProfileList, m_iNumProfiles, 0x44);
    RE_VERIFY_OFFSET(ZLobbyProfileList, m_pManager, 0x48);

    class ZLobbyProfileManager
    {
    public:
        virtual ~ZLobbyProfileManager() = 0;

        bool Save();

        ZLobbyProfileList* m_pProfiles;          // +0x04
        ZAssetManager* m_pAssetManager;          // +0x08
    };
    RE_VERIFY_SIZE(ZLobbyProfileManager, 0x0C);
    RE_VERIFY_OFFSET(ZLobbyProfileManager, m_pProfiles, 0x04);
    RE_VERIFY_OFFSET(ZLobbyProfileManager, m_pAssetManager, 0x08);
}
