#pragma once

#include <Glacier/ZSTL/zstring.h>

namespace Hitman::OnlineAccounts
{
    constexpr int MAX_SAVED_ACCOUNTS = 10;

    bool HasAccount(int iIndex);
    Glacier::zstring GetAccountName(int iIndex);
    void SelectAccount(int iIndex);
    int GetSelectedAccount();
    void SetCurrentCredentials(const char* pszName, const char* pszPassword);
    void SaveCurrentAccount(int iIndex);
    void SetAccount(int iIndex, const char* pszName, const char* pszPassword);
    void ClearAccount(int iIndex);
}
