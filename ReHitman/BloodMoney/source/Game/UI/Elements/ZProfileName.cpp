#include <BloodMoney/Game/UI/Elements/ZProfileName.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <cstring>

namespace Hitman
{
    void ZProfileName::SetText()
    {
        const char* name = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.m_sProfile.m_szName;
        if (!*name)
            return;
        Glacier::zstring text("( ");
        text.append(name, static_cast<uint32_t>(std::strlen(name)));
        text.append(" )", 2);
        m_pWinGroupText->SetText(text.c_str());
    }
}
