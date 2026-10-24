#include <Glacier/Network/ZLobbyProfile.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/MYSTR.h>
#include <Glacier/ZSTL/zstring.h>
#include <Glacier/ZUniMemory.h>
#include <cstdio>
#include <cstring>

namespace Glacier
{
    bool ZLobbyProfileManager::Save()
    {
        const auto root = g_pSysInterface->GetSuggestedUserPath();
        if (!root.String) return false;
        zstring path(root.String);
        constexpr char suffix[] = "Hitman Blood Money\\ZNet.bin";
        path.append(suffix, sizeof(suffix) - 1);
        uint8_t count = 0;
        uint8_t nameLength[16];
        uint8_t passwordLength[16];
        uint16_t size = 1;
        for (auto* profile : m_pProfiles->m_apProfiles)
            if (profile->m_bValid == 1)
            {
                nameLength[count] = static_cast<uint8_t>(std::strlen(profile->m_pszName));
                passwordLength[count] = static_cast<uint8_t>(std::strlen(profile->m_pszPassword));
                size = static_cast<uint16_t>(size + nameLength[count] + passwordLength[count] + 3);
                ++count;
            }
        if (!count)
        {
            std::remove(path.c_str());
            return true;
        }
        auto* buffer = static_cast<uint8_t*>(ZUniMemory::Allocate(size + 1));
        auto* output = buffer;
        *output++ = count;
        uint8_t entry = 0;
        for (uint8_t i = 0; i < 16 && entry < count; ++i)
        {
            const auto* profile = m_pProfiles->m_apProfiles[i];
            if (profile->m_bValid == 1)
            {
                *output++ = i;
                *output++ = nameLength[entry];
                std::memcpy(output, profile->m_pszName, nameLength[entry]);
                output += nameLength[entry];
                *output++ = passwordLength[entry];
                std::memcpy(output, profile->m_pszPassword, passwordLength[entry]);
                output += passwordLength[entry++];
            }
        }
        FILE* file = std::fopen(path.c_str(), "w+b");
        if (!file)
        {
            ZUniMemory::Free(buffer);
            return false;
        }
        const bool saved = std::fwrite(buffer, size, 1, file) == 1;
        std::fclose(file);
        ZUniMemory::Free(buffer);
        return saved;
    }

    bool ZLobbyProfile::Clear()
    {
        m_bValid = 0;
        ZUniMemory::Free(m_pszName);
        ZUniMemory::Free(m_pszPassword);
        m_pszName = nullptr;
        m_pszPassword = nullptr;
        return m_pManager->Save();
    }

    bool ZLobbyProfile::SetCredentials(const char* name, const char* password)
    {
        if (!name || !password) return false;
        if (m_bValid) Clear();
        const size_t nameSize = std::strlen(name);
        const size_t passwordSize = std::strlen(password);
        m_pszName = static_cast<char*>(ZUniMemory::Allocate(static_cast<int>(nameSize + 1)));
        m_pszPassword = static_cast<char*>(ZUniMemory::Allocate(static_cast<int>(passwordSize + 1)));
        std::memcpy(m_pszName, name, nameSize);
        std::memcpy(m_pszPassword, password, passwordSize);
        m_pszName[nameSize] = 0;
        m_pszPassword[passwordSize] = 0;
        m_bValid = 1;
        return m_pManager->Save();
    }
}
