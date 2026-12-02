#include <BloodMoney/Game/UI/Elements/ZLoadGameList.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>

namespace Hitman
{
    ZLoadGameList::ZLoadGameList() = default;

    ZLoadGameList::~ZLoadGameList() = default;

    void ZLoadGameList::Activate(int iIndex)
    {
        const SGameInfo* pInfo = m_pSaveInterface->GetGameInfo(iIndex);
        if (pInfo->bEmpty)
            return;

        m_pSaveInterface->SetSaveGameSlot(pInfo->iSaveSlot);
        Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(
            m_sWindow.c_str(), true, false);
    }

    void ZLoadGameList::SetWindow(Glacier::zstring sWindow)
    {
        m_sWindow = sWindow;
    }

    int ZLoadGameList::GetMaxNumOfButtons()
    {
        return 9;
    }
}
