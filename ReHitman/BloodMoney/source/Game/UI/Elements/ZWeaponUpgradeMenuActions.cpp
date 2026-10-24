#include <BloodMoney/Game/UI/Elements/ZWeaponUpgradeMenuActions.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3WeaponUpgrade.h>
#include <BloodMoney/Game/ZHM3WeaponUpgradeControl.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        uint64_t UpgradeBit(EUpgradeType type) { return uint64_t{1} << (static_cast<uint32_t>(type) & 63); }
        ZLevelLinking& UpgradeLinking() { return static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking; }
        ZHM3WeaponUpgrade* UpgradeReference(uint32_t ref)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            ZASSERT(geom && geom->IsDerivedFrom<ZHM3WeaponUpgrade>());
            return static_cast<ZHM3WeaponUpgrade*>(geom);
        }
        Glacier::zstring StripMenuTokens(const char* text)
        {
            Glacier::zstring result;
            for (const char* p = text; *p;)
            {
                if (*p == '{')
                {
                    while (*p && *p != '}') ++p;
                    if (*p) ++p;
                }
                else
                    result.append(p++, 1);
            }
            return result;
        }
    }

    int ZWeaponUpgradeUtils::ItemTypeToWeaponType(EHM3ItemType type)
    {
        switch (type)
        {
        case EHM3ItemType::eHM3CustomHardballer: return 1;
        case EHM3ItemType::eHM3CustomSniper: return 0;
        case EHM3ItemType::eHM3CustomSMG: return 3;
        case EHM3ItemType::eHM3CustomMG: return 2;
        case EHM3ItemType::eHM3CustomSG: return 4;
        default: return 5;
        }
    }

    int ZWeaponUpgradeUtils::GetUpgradeCategory(EUpgradeType type)
    {
        switch (type)
        {
        case UT_AmmoACP: case UT_AmmoArmorPiercing: case UT_Ammo127mm: case UT_AmmoMagnum:
        case UT_AmmoFlechetteSlugs: case UT_AmmoGaugesSlugs: case UT_DualAction: case UT_DualActionAuto:
        case UT_FullAuto: case UT_DefaultAmmo: case UT_ShortBarrel: case UT_PistolGrip:
        case UT_RapidFire: case UT_LongSlide: return 3;
        case UT_AmmoLowVelocity: case UT_Silencer1: case UT_Silencer2: case UT_Suitcase: return 0;
        case UT_Magazine: case UT_DoubleCapMag: case UT_ReloadBoost: case UT_BeltFeeding:
        case UT_ClipX2: case UT_ClipX3: case UT_ClipX4: return 2;
        case UT_LaserSight: case UT_BiPod: case UT_ScopeType1: case UT_ScopeType2: case UT_ScopeType3:
        case UT_NightVision: case UT_Lightweight: case UT_DefaultBarrel: case UT_RailMount:
        case UT_CarbonBarrel: case UT_Buttstock: case UT_DefaultButtStock: case UT_DefaultHandguard:
        case UT_BoltAction: case UT_RedDotSight: case UT_HandGuard: return 1;
        default: return 4;
        }
    }

    ZHM3WeaponUpgrade* ZWeaponUpgradeUtils::GetUpgrade(EUpgradeType type) const
    {
        if (!m_pUpgradeList) return nullptr;
        Glacier::RefRun run;
        m_pUpgradeList->RunInitNxtRef(&run);
        for (uint32_t value = m_pUpgradeList->RunNxtRef(&run); run; value = m_pUpgradeList->RunNxtRef(&run))
        {
            auto* upgrade = reinterpret_cast<ZHM3WeaponUpgrade*>(static_cast<uintptr_t>(value));
            if (upgrade->m_eType == type) return upgrade;
        }
        return nullptr;
    }

    ZHM3WeaponUpgrade* ZWeaponUpgradeUtils::GetAbsUpgrade(EHM3ItemType type, int index) const
    {
        if (ItemTypeToWeaponType(type) == 5 || !m_pUpgradeList || m_pUpgradeList->Count() <= index)
            return nullptr;
        return reinterpret_cast<ZHM3WeaponUpgrade*>(static_cast<uintptr_t>(m_pUpgradeList->GetRefNr(index)));
    }

    void ZWeaponUpgradeUtils::SetAvailableUpgrades(EHM3ItemType type)
    {
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pWeaponUgradeControl->GetUpgradeList(
            static_cast<EWeaponType>(ItemTypeToWeaponType(type)), m_pUpgradeList);
        m_lAvailableUpgradesMask = 0;
        if (!m_pUpgradeList) return;
        Glacier::RefRun run;
        m_pUpgradeList->RunInitNxtRef(&run);
        for (uint32_t value = m_pUpgradeList->RunNxtRef(&run); run; value = m_pUpgradeList->RunNxtRef(&run))
            if (value)
                m_lAvailableUpgradesMask |= UpgradeBit(reinterpret_cast<ZHM3WeaponUpgrade*>(static_cast<uintptr_t>(value))->m_eType);
    }

    void ZWeaponUpgradeUtils::Clear(EHM3ItemType type)
    {
        m_pUpgradeList->Clear();
        if (ItemTypeToWeaponType(type) != 5)
        {
            SetAvailableUpgrades(type);
            m_eCurrentSelectedItem = type;
        }
    }

    bool ZWeaponUpgradeUtils::IsBought(EHM3ItemType type, EUpgradeType upgrade)
    {
        sSuitcaseItem item;
        return UpgradeLinking().GetAvailableItem(static_cast<int>(type), item) >= 0 &&
            (item.m_lUpgradesAvailable & UpgradeBit(upgrade)) != 0;
    }
    bool ZWeaponUpgradeUtils::IsEnabled(EHM3ItemType type, EUpgradeType upgrade)
    {
        sSuitcaseItem item;
        return UpgradeLinking().GetAvailableItem(static_cast<int>(type), item) >= 0 &&
            (item.m_lUpgradeMask & UpgradeBit(upgrade)) != 0;
    }
    int ZWeaponUpgradeUtils::GetUpgradeState(EUpgradeType upgrade) const
    {
        return IsBought(m_eCurrentSelectedItem, upgrade) ? 2 - static_cast<int>(IsEnabled(m_eCurrentSelectedItem, upgrade)) : 0;
    }

    void ZWeaponUpgradeUtils::PurchaseUpgrade(EHM3ItemType type, EUpgradeType upgrade)
    {
        if (!(m_lAvailableUpgradesMask & UpgradeBit(upgrade))) return;
        sSuitcaseItem item;
        if (UpgradeLinking().GetAvailableItem(static_cast<int>(type), item) < 0) return;
        auto* definition = GetUpgrade(upgrade);
        item.m_lUpgradesAvailable |= UpgradeBit(upgrade);
        UpgradeLinking().AddAvailableItem(item, true);
        if (definition->m_pRequires)
            for (int i = 0, count = definition->m_pRequires->Count(); i < count; ++i)
            {
                const auto required = UpgradeReference(definition->m_pRequires->GetRefNr(i))->m_eType;
                if (!GetUpgradeState(required)) PurchaseUpgrade(type, required);
            }
    }

    void ZWeaponUpgradeUtils::DisableUpgrade(EHM3ItemType type, EUpgradeType upgrade)
    {
        if (!IsEnabled(type, upgrade)) return;
        sSuitcaseItem item;
        if (UpgradeLinking().GetAvailableItem(static_cast<int>(type), item) >= 0)
        {
            item.m_lUpgradeMask &= ~UpgradeBit(upgrade);
            UpgradeLinking().AddAvailableItem(item, true);
        }
        for (int i = 0, count = m_pUpgradeList->Count(); i < count; ++i)
        {
            auto* dependent = reinterpret_cast<ZHM3WeaponUpgrade*>(static_cast<uintptr_t>(m_pUpgradeList->GetRefNr(i)));
            if (!dependent->m_pRequires) continue;
            for (int j = 0, requiredCount = dependent->m_pRequires->Count(); j < requiredCount; ++j)
                if (UpgradeReference(dependent->m_pRequires->GetRefNr(j))->m_eType == upgrade)
                    DisableUpgrade(type, dependent->m_eType);
        }
    }

    void ZWeaponUpgradeUtils::EnableUpgrade(EHM3ItemType type, EUpgradeType upgrade)
    {
        if (!(m_lAvailableUpgradesMask & UpgradeBit(upgrade)) || IsEnabled(type, upgrade)) return;
        auto* definition = GetUpgrade(upgrade);
        if (definition->m_pExcludes)
            for (int i = 0, count = definition->m_pExcludes->Count(); i < count; ++i)
                DisableUpgrade(type, UpgradeReference(definition->m_pExcludes->GetRefNr(i))->m_eType);
        sSuitcaseItem item;
        if (UpgradeLinking().GetAvailableItem(static_cast<int>(type), item) < 0) return;
        item.m_lUpgradeMask |= UpgradeBit(upgrade);
        UpgradeLinking().AddAvailableItem(item, true);
        if (definition->m_pRequires)
            for (int i = 0, count = definition->m_pRequires->Count(); i < count; ++i)
                EnableUpgrade(type, UpgradeReference(definition->m_pRequires->GetRefNr(i))->m_eType);
    }

    int32_t ZWeaponUpgradeUtils::GetTotalUpgradeCostRecur(EUpgradeType upgrade, uint64_t& visited) const
    {
        const uint64_t bit = UpgradeBit(upgrade);
        if (visited & bit) return 0;
        visited |= bit;
        auto* definition = GetUpgrade(upgrade);
        uint32_t cost = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pMoneySystem->UpgradePrice(definition->m_eTier);
        if (definition->m_pRequires)
            for (int i = 0, count = definition->m_pRequires->Count(); i < count; ++i)
            {
                const auto required = UpgradeReference(definition->m_pRequires->GetRefNr(i))->m_eType;
                if (!GetUpgradeState(required))
                {
                    ZASSERT(required != upgrade);
                    visited |= bit;
                    cost += static_cast<uint32_t>(GetTotalUpgradeCostRecur(required, visited));
                }
            }
        return static_cast<int32_t>(cost);
    }

    bool ZWeaponUpgradeUtils::IsAffordable(EUpgradeType upgrade) const
    {
        uint64_t visited = 0;
        const uint32_t money = UpgradeLinking().GetHitmanMoney();
        return money >= static_cast<uint32_t>(GetTotalUpgradeCostRecur(upgrade, visited));
    }
    void ZWeaponUpgradeUtils::Buy(EUpgradeType upgrade)
    {
        uint64_t visited = 0;
        UpgradeLinking().IncMoney(static_cast<int32_t>(0u - static_cast<uint32_t>(GetTotalUpgradeCostRecur(upgrade, visited))));
    }
    void ZWeaponUpgradeUtils::CreateCostString(Glacier::zstring& text, EUpgradeType upgrade) const
    {
        uint64_t visited = 0;
        const int32_t total = GetTotalUpgradeCostRecur(upgrade, visited);
        const auto price = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pMoneySystem->UpgradePrice(GetUpgrade(upgrade)->m_eTier);
        if (static_cast<uint32_t>(total) == price) text.format("%i", total);
        else text.format("%i (%i)", total, price);
    }
    void ZWeaponUpgradeUtils::GetNotBoughtDependentUpgrades(EUpgradeType upgrade,
        Glacier::ZStaticVector<EUpgradeType, 16>& result) const
    {
        uint64_t visited = 0;
        GetNotBoughtDependentUpgradesRecur(upgrade, result, visited);
    }
    void ZWeaponUpgradeUtils::GetNotBoughtDependentUpgradesRecur(EUpgradeType upgrade,
        Glacier::ZStaticVector<EUpgradeType, 16>& result, uint64_t& visited) const
    {
        auto* definition = GetUpgrade(upgrade);
        const uint64_t bit = UpgradeBit(upgrade);
        if (visited & bit) return;
        visited |= bit;
        if (!definition->m_pRequires) return;
        for (int i = 0, count = definition->m_pRequires->Count(); i < count; ++i)
        {
            const auto required = UpgradeReference(definition->m_pRequires->GetRefNr(i))->m_eType;
            if (!GetUpgradeState(required) && !(visited & UpgradeBit(required)))
            {
                if (result.size() < result.capacity()) result.push_back(required);
                GetNotBoughtDependentUpgradesRecur(required, result, visited);
            }
        }
    }

    ZWeaponUpgrade::ZWeaponUpgrade() {}
    int ZWeaponUpgrade::NormalizeIndex(int index) const
    {
        ZASSERT(!m_Upgrades.empty());
        const int count = static_cast<int>(m_Upgrades.size());
        if (index >= count) index -= count;
        if (index < 0) index += count;
        ZASSERT(index < count);
        return index;
    }
    int ZWeaponUpgrade::GetSize() { return static_cast<int32_t>(m_Upgrades.size()); }
    bool ZWeaponUpgrade::HasDetails() const { return true; }
    int ZWeaponUpgrade::GetTier(int index) { return m_pUpgradeUtils->GetUpgrade(m_Upgrades[NormalizeIndex(index)])->m_eTier; }
    int ZWeaponUpgrade::GetState(int index)
    {
        const int tier = GetTier(index);
        if (tier > static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pMoneySystem->GetCurrentTier() &&
            !Glacier::ZSysInterface::GetOption("UnlockAllUpgrades", nullptr)) return 4;
        const int state = m_pUpgradeUtils->GetUpgradeState(m_Upgrades[NormalizeIndex(index)]);
        return state == 1 ? 2 : state == 2 ? 3 : 0;
    }
    bool ZWeaponUpgrade::IsAffordable(int index) { return m_pUpgradeUtils->IsAffordable(m_Upgrades[NormalizeIndex(index)]); }
    void ZWeaponUpgrade::Setup()
    {
        m_Upgrades.clear();
        m_pUpgradeUtils = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pWeaponUpgradeUtils;
        m_eItemType = m_pUpgradeUtils->m_eCurrentSelectedItem;
        m_pUpgradeUtils->Clear(m_eItemType);
        const int count = m_pUpgradeUtils->m_pUpgradeList->Count();
        for (int tier = 0; tier < 5; ++tier)
            for (int i = 0; i < count; ++i)
                if (auto* definition = m_pUpgradeUtils->GetAbsUpgrade(m_eItemType, i))
                    if (definition->m_eType != UT_Dummy && definition->m_eType != UT_DefaultBarrel &&
                        definition->m_eTier == tier && m_Upgrades.size() < m_Upgrades.capacity())
                        m_Upgrades.push_back(definition->m_eType);
    }
    void ZWeaponUpgrade::Select(int index)
    {
        const auto upgrade = m_Upgrades[NormalizeIndex(index)];
        const int state = GetState(index);
        if ((upgrade == UT_ClipX2 || upgrade == UT_ClipX3 || upgrade == UT_ClipX4) && state == 2) return;
        if (ZWeaponUpgradeUtils::IsBought(m_eItemType, upgrade))
        {
            if (ZWeaponUpgradeUtils::IsEnabled(m_eItemType, upgrade))
                m_pUpgradeUtils->DisableUpgrade(m_eItemType, upgrade);
            else
                m_pUpgradeUtils->EnableUpgrade(m_eItemType, upgrade);
            return;
        }
        if (GetState(index) == 4 || !m_pUpgradeUtils->IsAffordable(upgrade)) return;
        Glacier::ZStaticVector<EUpgradeType, 16> dependencies;
        m_pUpgradeUtils->GetNotBoughtDependentUpgrades(upgrade, dependencies);
        if (!dependencies.empty())
        {
            m_pUpgradeUtils->m_eCurrentUpgrade = upgrade;
            Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow("UpgradeDependencyDialog", true, false);
            return;
        }
        m_pUpgradeUtils->Buy(upgrade);
        m_pUpgradeUtils->PurchaseUpgrade(m_eItemType, upgrade);
        m_pUpgradeUtils->EnableUpgrade(m_eItemType, upgrade);
    }
    Glacier::zstring ZWeaponUpgrade::GetIconName(int index)
    {
        const int category = ZWeaponUpgradeUtils::GetUpgradeCategory(m_Upgrades[NormalizeIndex(index)]);
        const char* names[]{"Sound", "Precision", "Capacity", "Damage"};
        ZASSERT(category < 4);
        Glacier::zstring text(names[category]);
        const int state = GetState(index);
        const char* suffix = state == 4 ? "Unattainable*" : state == 2 ? "Enabled*" : "Disabled*";
        text.append(suffix, static_cast<uint32_t>(std::strlen(suffix)));
        return text;
    }
    Glacier::zstring ZWeaponUpgrade::GetSmallIcon(int index)
    {
        const int category = ZWeaponUpgradeUtils::GetUpgradeCategory(m_Upgrades[NormalizeIndex(index)]);
        const char* names[]{"SoundSmall", "PrecisionSmall", "CapacitySmall", "DamageSmall"};
        ZASSERT(category < 4);
        return Glacier::zstring(names[category]);
    }
    Glacier::zstring ZWeaponUpgrade::GetName(int index) { return Glacier::zstring(ZWeaponUpgradeUtils::UpgradeTypeToName(m_Upgrades[NormalizeIndex(index)])); }
    Glacier::zstring ZWeaponUpgrade::Get3dGroup() { return Glacier::zstring(ZHM3ItemTool::GetHM3ItemName(m_eItemType)); }
    void ZWeaponUpgrade::GetPrice(Glacier::zstring& text, int index) { m_pUpgradeUtils->CreateCostString(text, m_Upgrades[NormalizeIndex(index)]); }
    Glacier::zstring ZWeaponUpgrade::GetLocalePath()
    {
        Glacier::zstring path;
        path.format("AllLevels/Upgrades/%s/", ZHM3ItemTool::GetHM3ItemName(m_eItemType));
        return path;
    }
    Glacier::zstring ZWeaponUpgrade::GetButtonText(int index)
    {
        const char* keys[]{"UpgradeBuy", "ImprovedEquipped", "UpgradeUnequip", "UpgradeEquip", "NotAvailable"};
        auto text = StripMenuTokens(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface/Buttons/", keys[GetState(index)]));
        const auto upgrade = m_Upgrades[NormalizeIndex(index)];
        if ((upgrade == UT_ClipX2 || upgrade == UT_ClipX3 || upgrade == UT_ClipX4) && GetState(index) == 2)
            text = Glacier::zstring("");
        return text;
    }
    void ZWeaponUpgrade::SetDetailedUpgrade(int index)
    {
        static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements)->m_CurrentDetailedWeapon.m_Data[1] =
            static_cast<uint32_t>(m_Upgrades[NormalizeIndex(index)]);
    }
    ZWeaponUpgradeSelector::ZWeaponUpgradeSelector() { m_pWeaponUpgrade = &m_WeaponUpgrade; }
    ZOpenUpgradeScreen::ZOpenUpgradeScreen() {}
    void ZOpenUpgradeScreen::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZOpenWindow::readParams(params, elements);
        if (const char* type = Glacier::GUI::GetAttr(params, "UpgradeType", false))
            m_eUpgradeType = ZHM3ItemTool::GetHM3Type(type);
    }
    void ZOpenUpgradeScreen::Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system)
    {
        if (static_cast<int>(event) == m_iActivateButton && m_eUpgradeType != EHM3ItemType::eHM3NoType)
        {
            auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            game.m_pWeaponUpgradeUtils->Clear(m_eUpgradeType);
            auto& data = static_cast<ZHM3MenuElements*>(game.m_pMenuElements)->m_CurrentDetailedWeapon.m_Data;
            data[0] = static_cast<uint32_t>(m_eUpgradeType);
            data[1] = 0;
            data[2] &= 0xFFFFFF00u;
        }
        ZOpenWindow::Click(event, value, system);
    }
    void ZOpenUpgradeScreen::SetText()
    {
        Glacier::zstring path;
        path.format("AllLevels/Items/%s", ZHM3ItemTool::GetHM3ItemName(m_eUpgradeType));
        m_pButton->SetText(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(path.c_str(), "Longname"));
    }
    void ZBuyUpgrade::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem* system)
    {
        if (static_cast<int>(event) != m_iActivateButton) return;
        auto* utils = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pWeaponUpgradeUtils;
        const auto type = utils->m_eCurrentSelectedItem;
        const auto upgrade = utils->m_eCurrentUpgrade;
        utils->Buy(upgrade);
        utils->PurchaseUpgrade(type, upgrade);
        utils->EnableUpgrade(type, upgrade);
        system->CloseWindow(false);
        system->GetTopWindow()->Invalidate();
    }
    void ZResetWeaponDetails::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) == m_iActivateButton)
        {
            auto& data = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements)->m_CurrentDetailedWeapon.m_Data;
            data[2] = (data[2] & 0xFFFFFF00u) | 1u;
        }
    }
}
