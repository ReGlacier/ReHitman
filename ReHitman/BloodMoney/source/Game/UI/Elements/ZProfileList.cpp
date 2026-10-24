#include <BloodMoney/Game/UI/Elements/ZProfileList.h>

#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/PC/ZSavePC.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>

#include <cstring>

namespace Hitman
{
    ZProfileList::ZProfileList()
        : m_pEnumeratedProfiles(nullptr)
    {
    }

    bool ZProfileList::HasCorruptProfiles() const
    {
        for (const auto& profile : *m_pEnumeratedProfiles)
            if (profile.bCorrupt)
                return true;
        return false;
    }

    void ZProfileList::Begin()
    {
        auto* pMenuElements = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements);
        m_pEnumeratedProfiles = pMenuElements->m_pSaveInterface->GetEnumeratedProfiles();
    }

    int ZProfileList::GetNumOfItems()
    {
        return m_pEnumeratedProfiles ? static_cast<int>(m_pEnumeratedProfiles->size()) : 0;
    }

    void ZProfileList::GetCellText(int iIndex, int iColumn, Glacier::zstring& rText)
    {
        if (!m_pEnumeratedProfiles || iIndex < 0 || iIndex >= static_cast<int>(m_pEnumeratedProfiles->size()))
            return;

        const SProfileInfo& profile = (*m_pEnumeratedProfiles)[iIndex];
        if (iColumn == 0)
            rText = profile.sProfileName;
        else if (!profile.bCorrupt)
            rText = "Hitman";
    }

    void ZProfileList::Activate(int iIndex)
    {
        if (!m_pEnumeratedProfiles || iIndex < 0 || iIndex >= static_cast<int>(m_pEnumeratedProfiles->size()))
            return;

        const SProfileInfo& profile = (*m_pEnumeratedProfiles)[iIndex];
        if (profile.bCorrupt && m_sWindow != "DeleteConfirmationMenu")
            return;

        auto* pMenuElements = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements);
        auto* pSave = static_cast<ZSavePC*>(pMenuElements->m_pSaveInterface);
        std::strncpy(reinterpret_cast<char*>(pSave->m_pProfileData), profile.sProfileName.c_str(), 63);
        pSave->m_pProfileData[63] = '\0';
        std::memcpy(pSave->m_pProfileData + 0x5C00, &profile.iProfileId, sizeof(profile.iProfileId));

        pMenuElements->m_pXMLGUISystem->OpenWindow(m_sWindow.c_str(), true, false);
    }

    void ZProfileList::SetWindow(Glacier::zstring sWindow)
    {
        m_sWindow = sWindow;
    }

    int ZProfileList::GetMaxNumOfButtons()
    {
        return 4;
    }
}
