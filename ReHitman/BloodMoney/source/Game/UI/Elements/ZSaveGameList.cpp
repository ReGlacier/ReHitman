#include <BloodMoney/Game/UI/Elements/ZSaveGameList.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <cstring>

namespace Hitman
{
    ZSaveGameList::ZSaveGameList() = default;

    ZSaveGameList::~ZSaveGameList() = default;

    void ZSaveGameList::Activate(int iIndex)
    {
        const SGameInfo* pInfo = m_pSaveInterface->GetGameInfo(iIndex);
        m_pSaveInterface->SetSaveGameSlot(iIndex);
        Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(
            pInfo->bEmpty ? m_sEmptyWindow.c_str() : m_sOccupiedWindow.c_str(), true, false);
    }

    void ZSaveGameList::SetWindow(Glacier::zstring sWindow)
    {
        const char* pSeparator = std::strchr(sWindow.c_str(), ':');
        if (!pSeparator)
            return;
        m_sEmptyWindow = Glacier::zstring(sWindow.c_str(), static_cast<uint32_t>(pSeparator - sWindow.c_str()));
        m_sOccupiedWindow = pSeparator + 1;
    }

    int ZSaveGameList::GetMaxNumOfButtons()
    {
        return 9;
    }
}
