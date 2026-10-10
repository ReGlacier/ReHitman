#include <BloodMoney/Game/UI/Elements/ZSavedAccounts.h>
#include <BloodMoney/Game/UI/ZOnlineAccounts.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>

namespace Hitman
{
    ZSavedAccounts::ZSavedAccounts() = default;

    namespace
    {
        int GetAccountIndex(const Glacier::zstring& text)
        {
            return text.empty() ? -1 : text.c_str()[text.length() - 1] - '0';
        }
    }

    void ZSavedAccounts::Click(Glacier::eZWUserEvents eEvent, int, Glacier::ZXMLGUISystem* pGUI)
    {
        if (eEvent != Glacier::eZW_SELECT)
            return;

        const int accountIndex = GetAccountIndex(m_sText);
        OnlineAccounts::SelectAccount(accountIndex);
        if (OnlineAccounts::HasAccount(accountIndex))
            pGUI->OpenWindow("OnlineWindow712", true, false);
        else
        {
            OnlineAccounts::SaveCurrentAccount(accountIndex);
            pGUI->RollBack("OnlineWindow400", nullptr, false, false);
        }
    }

    Glacier::ZGUIElementLink ZSavedAccounts::Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager, Glacier::ZWINGROUP* pGroup)
    {
        m_sAccountName = OnlineAccounts::GetAccountName(GetAccountIndex(m_sText));
        return Glacier::ZNavigator::Setup(pfPos, pResourceManager, pGroup);
    }

    void ZSavedAccounts::SetText()
    {
        m_pButton->SetText(m_sAccountName.c_str());
    }
}
