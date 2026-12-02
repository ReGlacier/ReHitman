#include <BloodMoney/Game/UI/Elements/ZBribeElements.h>
#include <BloodMoney/Game/UI/Elements/ZLoadSaveStateMachine.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/GUI/Frame/ZFRAME.h>
#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>

namespace Hitman
{
    namespace
    {
        Glacier::ZGUIToggle* BribeToggle(const char* name)
        {
            return static_cast<Glacier::ZGUIToggle*>(Glacier::g_pGameData->m_pMenuElements->GetGUIElement(name));
        }

        void UpdateBribePreview()
        {
            auto* civilians = BribeToggle("BribesCivi");
            auto* police = BribeToggle("BribesPolice");
            auto* identity = BribeToggle("BribesIdentity");
            const bool payCivilians = civilians->m_bActive && civilians->GetOptionValue() != 0;
            const bool payPolice = police->m_bActive && police->GetOptionValue() != 0;
            const bool payIdentity = identity->GetOptionValue() != 0;
            auto* indicator = static_cast<ZGuiNoterietyIndicator*>(
                Glacier::g_pGameData->m_pMenuElements->GetGUIElement("NoterietyIndicator"));
            indicator->PreviewBribes(payCivilians, payPolice, payIdentity);
        }

        void SetOtherBribeActive(const char* first, const char* second, bool active)
        {
            auto* a = BribeToggle(first);
            ZASSERT(a);
            a->SetActive(active);
            auto* b = BribeToggle(second);
            ZASSERT(b);
            b->SetActive(active);
        }

        void CycleBribe(Glacier::ZGUIToggle& toggle, Glacier::eZWUserEvents event)
        {
            if (static_cast<int>(event) != 127)
                return;
            int value = toggle.GetOptionValue() + toggle.m_iStep;
            if (value > toggle.m_iUpperBound)
                value = toggle.m_iLowerBound;
            toggle.SetOptionValue(value);
            toggle.OptionChanged();
        }

        Glacier::ZColorSet* BribeCheckColors(bool active)
        {
            auto* colors = Glacier::g_pGameData->m_pMenuElements->GetColorSet(active ? "CheckEnabled" : "CheckDisabled");
            ZASSERT(colors);
            return colors;
        }

        void BribeInfo(const char* title, const char* text)
        {
            auto* menus = Glacier::g_pGameData->m_pMenuElements;
            auto* titleElement = static_cast<Glacier::ZTextBlock*>(menus->GetGUIElement("BribeInfoTitle"));
            auto* textElement = static_cast<Glacier::ZTextBlock*>(menus->GetGUIElement("BribeInfoText"));
            titleElement->m_sText = Glacier::zstring(title);
            titleElement->SetText();
            textElement->m_sText = Glacier::zstring(text);
            textElement->SetText();
        }
    }

    void ZGuiNoterietyIndicator::UpdateIndicator()
    {
        const auto notoriety = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetNotoriety();
        const double fraction = static_cast<double>(notoriety) * static_cast<double>(0.01f);
        if (fraction == 0.0)
        {
            if (m_pFrame)
                m_pFrame->Hide(true);
        }
        else
        {
            m_v2Size.x = static_cast<float>(static_cast<int32_t>(static_cast<uint64_t>(fraction * 87.0)));
            if (m_pFrame)
            {
                m_pFrame->Hide(false);
                m_pFrame->SetSize(static_cast<int32_t>(static_cast<uint64_t>(m_v2Size.x)),
                    static_cast<int32_t>(static_cast<uint64_t>(m_v2Size.y)));
            }
        }
    }

    Glacier::ZGUIElementLink ZGuiNoterietyIndicator::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        UpdateIndicator();
        const bool visible = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetNotoriety() != 0;
        auto link = ZXMLFrame::Setup(position, resources, parent);
        if (!visible && m_pFrame)
            m_pFrame->Hide(true);
        return link;
    }

    void ZGuiNoterietyIndicator::PreviewBribes(bool civilians, bool police, bool identity)
    {
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto& linking = game.m_LevelLinking;
        const auto saved = linking.GetNotoriety();
        const auto& modifiers = game.m_pNororietySystem->m_sNotorietyModifiers;
        if (civilians)
            linking.IncNotoriety(modifiers.iBribeInnocent);
        if (police)
            linking.IncNotoriety(modifiers.iBribePolice);
        if (identity)
            linking.IncNotoriety(modifiers.iNewIdentity);
        if (auto* value = game.m_pMenuElements->GetGUIElement("NotorietyValue"))
            static_cast<Glacier::ZTextBlock*>(value)->SetText();
        UpdateIndicator();
        linking.m_sProfile.m_aDifficulties[linking.m_sProfile.m_iDifficulty].m_iNotoriety = saved;
    }

    ZGuiToggleBribesCivi::ZGuiToggleBribesCivi() {}
    ZGuiToggleBribesPolice::ZGuiToggleBribesPolice() {}
    ZGuiToggleBribesIdentity::ZGuiToggleBribesIdentity() {}

    void ZGuiToggleBribesCivi::Update(bool)
    {
        if (m_bRefreshPending) { OptionChanged(); m_bRefreshPending = false; }
    }
    void ZGuiToggleBribesPolice::Update(bool)
    {
        if (m_bRefreshPending) { OptionChanged(); m_bRefreshPending = false; }
    }
    void ZGuiToggleBribesIdentity::Update(bool)
    {
        if (m_bRefreshPending) { OptionChanged(); m_bRefreshPending = false; }
    }
    void ZGuiToggleBribesCivi::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*) { CycleBribe(*this, event); }
    void ZGuiToggleBribesPolice::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*) { CycleBribe(*this, event); }
    void ZGuiToggleBribesIdentity::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*) { CycleBribe(*this, event); }

    Glacier::ZGUIElementLink ZGuiToggleBribesCivi::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_bSettingUp = true;
        auto link = ZGUIToggle::Setup(position, resources, parent);
        m_bSettingUp = false;
        m_bRefreshPending = true;
        return link;
    }
    Glacier::ZGUIElementLink ZGuiToggleBribesPolice::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_bSettingUp = true;
        auto link = ZGUIToggle::Setup(position, resources, parent);
        m_bSettingUp = false;
        m_bRefreshPending = true;
        return link;
    }
    Glacier::ZGUIElementLink ZGuiToggleBribesIdentity::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_bSettingUp = true;
        auto link = ZGUIToggle::Setup(position, resources, parent);
        m_bSettingUp = false;
        m_bRefreshPending = true;
        return link;
    }

    void ZGuiToggleBribesCivi::OptionChanged()
    {
        if (m_bSettingUp) return;
        ZGUIToggle::OptionChanged();
        SetOtherBribeActive("BribesPolice", "BribesIdentity", GetOptionValue() == 0);
        UpdateBribePreview();
    }
    void ZGuiToggleBribesPolice::OptionChanged()
    {
        if (m_bSettingUp) return;
        ZGUIToggle::OptionChanged();
        SetOtherBribeActive("BribesCivi", "BribesIdentity", GetOptionValue() == 0);
        UpdateBribePreview();
    }
    void ZGuiToggleBribesIdentity::OptionChanged()
    {
        if (m_bSettingUp) return;
        ZGUIToggle::OptionChanged();
        SetOtherBribeActive("BribesCivi", "BribesPolice", GetOptionValue() == 0);
        UpdateBribePreview();
    }

    void ZGuiToggleBribesCivi::SetActive(bool active)
    {
        ChangeColorSet(BribeCheckColors(active));
        ZToggle::SetActive(active);
    }
    void ZGuiToggleBribesPolice::SetActive(bool active)
    {
        ChangeColorSet(BribeCheckColors(active));
        ZToggle::SetActive(active);
    }
    void ZGuiToggleBribesIdentity::SetActive(bool active)
    {
        ChangeColorSet(BribeCheckColors(active));
        ZToggle::SetActive(active);
    }
    void ZGuiToggleBribesCivi::FocusUpdate() { BribeInfo("Another/txtBribeCiviTitle", "Another/txtBribeCiviText"); }
    void ZGuiToggleBribesPolice::FocusUpdate() { BribeInfo("Another/txtBribePoliceTitle", "Another/txtBribePoliceText"); }
    void ZGuiToggleBribesIdentity::FocusUpdate() { BribeInfo("Another/txtBribeIdentityTitle", "Another/txtBribeIdentityText"); }

    void ZBribesNavigator::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) != m_iActivateButton)
            return;
        auto* civilians = BribeToggle("BribesCivi");
        auto* police = BribeToggle("BribesPolice");
        auto* identity = BribeToggle("BribesIdentity");
        ZASSERT(civilians && police && identity);
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto& linking = game.m_LevelLinking;
        const auto& prices = game.m_pMoneySystem->m_sPrices;
        const auto& modifiers = game.m_pNororietySystem->m_sNotorietyModifiers;
        SLevelStats stats{};
        linking.GetCurrentLevelStats(stats);
        if (civilians->m_bActive && civilians->GetOptionValue())
        {
            linking.IncNotoriety(modifiers.iBribeInnocent);
            linking.IncMoney(static_cast<int32_t>(0u - static_cast<uint32_t>(prices.iBribeInnocent)));
            stats.m_lNotorietyReduction = 1;
        }
        if (police->m_bActive && police->GetOptionValue())
        {
            linking.IncNotoriety(modifiers.iBribePolice);
            linking.IncMoney(static_cast<int32_t>(0u - static_cast<uint32_t>(prices.iBribePolice)));
            stats.m_lNotorietyReduction = 2;
        }
        if (identity->GetOptionValue())
        {
            linking.IncNotoriety(modifiers.iNewIdentity);
            linking.IncMoney(static_cast<int32_t>(0u - static_cast<uint32_t>(prices.iNewIdentity)));
            stats.m_lNotorietyReduction = 3;
        }
        stats.m_lTotalNotoriety = linking.GetNotoriety();
        linking.SetCurrentLevelStats(stats);
        LoadNextScene("NextScene");
    }
}
