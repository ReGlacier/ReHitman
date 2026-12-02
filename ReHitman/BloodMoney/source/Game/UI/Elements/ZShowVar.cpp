#include <BloodMoney/Game/UI/Elements/ZShowVar.h>
#include <BloodMoney/Game/UI/Elements/ZProfileList.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Hitman
{
    namespace
    {
        void Append(Glacier::zstring& text, const char* suffix)
        {
            text.append(suffix, static_cast<uint32_t>(std::strlen(suffix)));
        }
        Glacier::zstring GroupDollarText(const Glacier::zstring& text)
        {
            Glacier::zstring result;
            const uint32_t length = text.length();
            for (uint32_t i = 0; i < length; ++i)
            {
                if (i >= 3 && (length - i) % 3 == 0) Append(result, ",");
                result.append(text.c_str() + i, 1);
            }
            return result;
        }
        Glacier::zstring RemoveMenuTokens(const char* text)
        {
            Glacier::zstring result;
            for (const char* p = text; *p;)
                if (*p == '{')
                {
                    while (*p && *p != '}') ++p;
                    if (*p) ++p;
                }
                else result.append(p++, 1);
            return result;
        }
    }

    ZShowVar::ZShowVar() : m_iValue(0) {}

    void ZShowVar::Update(bool)
    {
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const char* text = m_sText.c_str();
        if ((!Glacier::striwcmp(text, "HitmanMoney*") || !Glacier::striwcmp(text, "BriefingMoney*")) &&
            game.m_LevelLinking.GetHitmanMoney() != static_cast<uint32_t>(m_iValue))
        {
            SetText();
            return;
        }
        if (!Glacier::striwcmp(text, "WeaponUpgrades") &&
            static_cast<int32_t>(game.m_pWeaponUpgradeUtils->m_eCurrentSelectedItem) != m_iValue)
        {
            SetText();
            return;
        }
        if (!Glacier::striwcmp(text, "WeaponDetails") &&
            static_cast<ZHM3MenuElements*>(game.m_pMenuElements)->m_CurrentDetailedWeapon.m_Data[0] != static_cast<uint32_t>(m_iValue))
            SetText();
    }

    void ZShowVar::SetText()
    {
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* menus = game.m_pMenuElements;
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        const char* authored = m_sText.c_str();
        Glacier::zstring text;
        if (!Glacier::striwcmp(authored, "HitmanMoney*"))
        {
            m_iValue = static_cast<int32_t>(game.m_LevelLinking.GetHitmanMoney());
            text.format(locale->GetResourceText("AllLevels/Interface", "AvailableFunds"), m_iValue);
        }
        if (!Glacier::striwcmp(authored, "BriefingMoney*"))
        {
            m_iValue = static_cast<int32_t>(game.m_LevelLinking.GetHitmanMoney());
            text.format(locale->GetResourceText("AllLevels/Interface", "Dollars"), m_iValue);
            text = GroupDollarText(text);
        }
        else if (!Glacier::striwcmp(authored, "CostIntel*"))
        {
            auto* window = reinterpret_cast<Glacier::IWindowInterface*>(menus->m_pXMLGUISystem->GetTopWindow()->GetTopSubWindow());
            const char* number = window->GetName();
            while (*number && (*number < '0' || *number > '9')) ++number;
            const auto hint = static_cast<int8_t>(std::atoi(number));
            if (game.m_LevelLinking.IsHintPurchased(hint))
                text = Glacier::zstring("");
            else
            {
                m_iValue = 3500;
                text.format(locale->GetResourceText("AllLevels/Interface", "Dollars"), m_iValue);
                text = GroupDollarText(text);
            }
        }
        else if (!Glacier::strcasecmp(authored, "WeaponUpgrades"))
        {
            const auto type = game.m_pWeaponUpgradeUtils->m_eCurrentSelectedItem;
            m_iValue = static_cast<int32_t>(type);
            Glacier::zstring path;
            path.format("AllLevels/Items/%s", ZHM3ItemTool::GetHM3ItemName(type));
            const char* name = locale->GetResourceText(path.c_str(), "UpgradeName");
            text.format(locale->GetResourceText("AllLevels/Interface", authored), name);
        }
        else if (!Glacier::strcasecmp(authored, "WeaponDetails"))
        {
            const auto type = static_cast<EHM3ItemType>(static_cast<ZHM3MenuElements*>(menus)->m_CurrentDetailedWeapon.m_Data[0]);
            m_iValue = static_cast<int32_t>(type);
            Glacier::zstring path;
            path.format("AllLevels/Items/%s", ZHM3ItemTool::GetHM3ItemName(type));
            text = Glacier::zstring(locale->GetResourceText(path.c_str(), "Shortname"));
        }
        else if (!Glacier::strcasecmp(authored, "EquipDialog"))
        {
            auto* utils = game.m_pWeaponUpgradeUtils;
            const auto upgrade = utils->m_eCurrentUpgrade;
            Glacier::zstring path;
            path.format("AllLevels/Upgrades/%s/", ZHM3ItemTool::GetHM3ItemName(utils->m_eCurrentSelectedItem));
            Glacier::zstring nameKey;
            nameKey.format("%s/Name", ZWeaponUpgradeUtils::UpgradeTypeToName(upgrade));
            const char* name = locale->GetResourceText(path.c_str(), nameKey.c_str());
            text.format(locale->GetResourceText("AllLevels/Interface", "EquipUpgrade"), name);
            Glacier::ZStaticVector<EUpgradeType, 16> dependencies;
            utils->GetNotBoughtDependentUpgrades(upgrade, dependencies);
            Append(text, " ");
            for (uint32_t i = 0; i < dependencies.size(); ++i)
            {
                nameKey.format("%s/Name", ZWeaponUpgradeUtils::UpgradeTypeToName(dependencies[i]));
                Append(text, locale->GetResourceText(path.c_str(), nameKey.c_str()));
                if (i + 2 < dependencies.size()) Append(text, ", ");
                else if (i + 1 < dependencies.size())
                {
                    Append(text, " ");
                    Append(text, locale->GetResourceText("AllLevels/Interface", "and"));
                    Append(text, " ");
                }
            }
            Append(text, ".");
            Glacier::zstring cost;
            utils->CreateCostString(cost, upgrade);
            Glacier::zstring total;
            total.format(locale->GetResourceText("AllLevels/Interface", "TotalUpgradePrice"), cost.c_str());
            Append(text, "\n");
            Append(text, total.c_str());
        }
        else if (!Glacier::strcasecmp(authored, "NonConcealable"))
        {
            auto& linking = game.m_LevelLinking;
            linking.m_iSuitcaseIterator = 0;
            sSuitcaseItem item;
            while (linking.GetNextSuitcaseItem(item, false))
                if (static_cast<int>(ZHM3ItemTool::GetItemCategory(static_cast<EHM3ItemType>(item.m_eItemType))) == 2)
                {
                    Glacier::zstring key;
                    key.format("%s/Longname", ZHM3ItemTool::GetHM3ItemName(static_cast<EHM3ItemType>(item.m_eItemType)));
                    const char* name = locale->GetResourceText("AllLevels/Items", key.c_str());
                    text.format(locale->GetResourceText("AllLevels/Interface/Dialog", "NonConcealableWeaponDialog"), name);
                    break;
                }
        }
        else if (!Glacier::strcasecmp(authored, "CorruptWarning"))
        {
            auto* profiles = static_cast<ZProfileList*>(menus->GetListDataInterface("ProfileList"));
            if (profiles->HasCorruptProfiles())
                text = Glacier::zstring(locale->GetResourceText("AllLevels/Interface/XboxSaveLoad", "ProfileDamaged"));
        }
        const auto rendered = RemoveMenuTokens(text.c_str());
        m_pWinGroupText->SetText(rendered.c_str());
    }

    ZMenuStatValueString::ZMenuStatValueString() {}

    void ZMenuStatValueString::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZTextBlock::readParams(params, elements);
        Glacier::GuiOption::readInt(m_iID, params, "Id");
    }

    void ZMenuStatValueString::Update(bool)
    {
        const auto& stats = ZHM3LevelControl::m_stats;
        char text[512];
        switch (m_iID)
        {
        case 0: std::sprintf(text, "%02im%02i", (stats.m_lTime >> 10) / 60u, stats.m_lTime >> 10); break;
        case 1: std::sprintf(text, "%u", stats.m_lNumSaves); break;
        case 2: std::sprintf(text, "%u", stats.m_lShotsFired); break;
        case 3:
            if (stats.m_lShotsFired)
                std::sprintf(text, "%2.02f%%", static_cast<double>(static_cast<uint32_t>(ZHM3LevelControl::g_iShotHitsNr)) * 100.0 / stats.m_lShotsFired);
            else std::strcpy(text, "0%");
            break;
        case 4: std::sprintf(text, "%u", stats.m_iPolicemenCleanedUp); break;
        case 5: std::sprintf(text, "%u", stats.m_iCiviliansCleanedUp); break;
        case 6: std::sprintf(text, "%u", stats.m_lDisguisesUsed); break;
        case 7: std::sprintf(text, "%u", stats.m_lAlarms); break;
        case 8: std::sprintf(text, "%u", stats.m_lBodiesFound + stats.m_lTargetBodiesFound); break;
        case 9: std::sprintf(text, "%u", stats.m_lFiberwireKills); break;
        case 10: std::strcpy(text, "Somerank"); break; // Native PC literal.
        default:
            m_pWinGroupText->SetText("<Invalid Stat.ValueString>");
            // PC then publishes the uninitialized local buffer even for an invalid Id.
            break;
        }
        m_pWinGroupText->SetText(text);
    }
}
