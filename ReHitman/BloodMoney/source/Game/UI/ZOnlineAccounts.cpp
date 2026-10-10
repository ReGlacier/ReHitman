#include <BloodMoney/Game/UI/ZOnlineAccounts.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman::OnlineAccounts
{
    namespace
    {
        struct SSavedAccount
        {
            Glacier::zstring m_sName;
            Glacier::zstring m_sPassword;
        };

        SSavedAccount s_aAccounts[MAX_SAVED_ACCOUNTS];
        Glacier::zstring s_sCurrentName;
        Glacier::zstring s_sCurrentPassword;
        int s_iSelectedAccount = -1;

        bool IsValidIndex(int iIndex)
        {
            return static_cast<unsigned int>(iIndex) < MAX_SAVED_ACCOUNTS;
        }
    }

    bool HasAccount(int iIndex)
    {
        return IsValidIndex(iIndex) && !s_aAccounts[iIndex].m_sName.empty();
    }

    Glacier::zstring GetAccountName(int iIndex)
    {
        if (HasAccount(iIndex))
            return s_aAccounts[iIndex].m_sName;
        return Glacier::g_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface/Online", "txtEmpty");
    }

    void SelectAccount(int iIndex)
    {
        s_iSelectedAccount = IsValidIndex(iIndex) ? iIndex : -1;
    }

    int GetSelectedAccount()
    {
        return s_iSelectedAccount;
    }

    void SetCurrentCredentials(const char* pszName, const char* pszPassword)
    {
        s_sCurrentName = pszName;
        s_sCurrentPassword = pszPassword;
    }

    void SaveCurrentAccount(int iIndex)
    {
        if (IsValidIndex(iIndex))
        {
            s_aAccounts[iIndex].m_sName = s_sCurrentName;
            s_aAccounts[iIndex].m_sPassword = s_sCurrentPassword;
        }
    }

    void SetAccount(int iIndex, const char* pszName, const char* pszPassword)
    {
        if (IsValidIndex(iIndex))
        {
            s_aAccounts[iIndex].m_sName = pszName;
            s_aAccounts[iIndex].m_sPassword = pszPassword;
        }
    }

    void ClearAccount(int iIndex)
    {
        if (IsValidIndex(iIndex))
        {
            s_aAccounts[iIndex].m_sName.clear();
            s_aAccounts[iIndex].m_sPassword.clear();
        }
    }
}
