#include <BloodMoney/Game/UI/Elements/ZOnlineStatisticsControls.h>
#include <BloodMoney/Game/UI/Elements/ZPostMissionElements.h>
#include <BloodMoney/Game/UI/ZOnlineMenuRuntime.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    void ZTextBlockGeneric::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZTextBlock::readParams(params, elements);
        char id[256];
        Glacier::ZGUI::ReadText(id, "ID", params);
        m_sID = Glacier::zstring(id);
    }

    void ZTextBlockGeneric::Update(bool)
    {
        if (std::strcmp(m_sID.c_str(), "LoginStatus") != 0) return;
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        Glacier::zstring text;
        if (OnlineMenu::IsLoggedIn())
        {
            const char* loggedIn = locale->GetResourceText("AllLevels/Interface/Online", "OnlineLoggedIn");
            text.format("%s %s", loggedIn, OnlineMenu::GetSignedInAccountName());
        }
        else
            text = Glacier::zstring(locale->GetResourceText("AllLevels/Interface/Online", "OnlineNotLoggedIn"));
        m_pWinGroupText->SetText(text.c_str());
    }

    void ZTextBlockGeneric::SetText()
    {
        Glacier::zstring text("UNKNOWN"); // Confirmed retail PC default, not a deferred implementation.
        const char* id = m_sID.c_str();
        if (std::strcmp(id, "LoginStatus") == 0) text = Glacier::zstring("...");
        auto* money = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pMoneySystem;
        if (money)
        {
            int price;
            bool formatPrice = true;
            if (std::strcmp(id, "BribesCivi") == 0) price = money->m_sPrices.iBribeInnocent;
            else if (std::strcmp(id, "BribePolice") == 0) price = money->m_sPrices.iBribePolice;
            else if (std::strcmp(id, "BribeIdentity") == 0) price = money->m_sPrices.iNewIdentity;
            else formatPrice = false;
            if (formatPrice)
            {
                Glacier::zstring digits;
                digits.format("%d", price);
                text = FormatMenuMoney(digits, false);
            }
        }
        m_pWinGroupText->SetText(text.c_str());
    }

    void ZDownLoadStatsErrorString::Update(bool)
    {
        m_pWinGroupText->SetText(OnlineMenu::GetStatsErrorText());
    }

    void ZOnlineWindow712Overwrite::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem* system)
    {
        if (static_cast<int>(event) != 127) return;
        OnlineMenu::OverwriteSelectedAccount();
        system->RollBack("OnlineWindow400", nullptr, false);
    }

    ZOnlineStat::ZOnlineStat() {}
    void ZOnlineStat::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZTextBlock::readParams(params, elements);
        Glacier::GuiOption::readInt(m_iID, params, "ID");
    }
    Glacier::ZGUIElementLink ZOnlineStat::Setup(float* position, Glacier::ZResourceManager* resources,
        Glacier::ZWINGROUP* parent)
    {
        return ZTextBlock::Setup(position, resources, parent);
    }
    void ZOnlineStat::SetText()
    {
        const auto text = OnlineMenu::GetStatisticsLabel(m_iID);
        m_pWinGroupText->SetText(text.c_str());
    }

    void ZToggleStats::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) != 127) return;
        auto* list = Glacier::g_pGameData->m_pMenuElements->GetListDataInterface("ZOnlineListInterface");
        ZASSERT(list);
        OnlineMenu::CycleStatsType(list);
    }
}
