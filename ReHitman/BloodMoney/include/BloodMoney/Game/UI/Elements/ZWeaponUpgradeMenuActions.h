#pragma once

#include <BloodMoney/Game/ZItemUpgradeSelector.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>
#include <BloodMoney/Game/Items/EUpgradeType.h>
#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>
#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>

namespace Hitman
{
    struct ZWeaponUpgradeUtils;

    class ZWeaponUpgrade : public IUpgradeInterface
    {
    public:
        ZWeaponUpgrade();
        int GetState(int index) override;
        int GetTier(int index) override;
        Glacier::zstring GetIconName(int index) override;
        int32_t GetSize() override;
        void Setup() override;
        void Select(int index) override;
        bool IsAffordable(int index) override;
        Glacier::zstring GetSmallIcon(int index) override;
        Glacier::zstring GetName(int index) override;
        Glacier::zstring Get3dGroup() override;
        void GetPrice(Glacier::zstring& text, int index) override;
        Glacier::zstring GetLocalePath() override;
        Glacier::zstring GetButtonText(int index) override;
        void SetDetailedUpgrade(int index) override;
        virtual bool HasDetails() const; // PC model slot14, folded true

        Glacier::ZStaticVector<EUpgradeType, 16> m_Upgrades; // +0x04
        ZWeaponUpgradeUtils* m_pUpgradeUtils; // +0x48
        EHM3ItemType m_eItemType; // +0x4C
    private:
        int NormalizeIndex(int index) const;
    };
    RE_VERIFY_SIZE(ZWeaponUpgrade, 0x50);
    RE_VERIFY_OFFSET(ZWeaponUpgrade, m_Upgrades, 0x04);
    RE_VERIFY_OFFSET(ZWeaponUpgrade, m_pUpgradeUtils, 0x48);
    RE_VERIFY_OFFSET(ZWeaponUpgrade, m_eItemType, 0x4C);

    class ZWeaponUpgradeSelector : public ZUpgradeSelector
    {
    public:
        ZWeaponUpgradeSelector();
        ZWeaponUpgrade m_WeaponUpgrade; // +0x3D0
    };
    RE_VERIFY_SIZE(ZWeaponUpgradeSelector, 0x420);
    RE_VERIFY_OFFSET(ZWeaponUpgradeSelector, m_WeaponUpgrade, 0x3D0);

    class ZOpenUpgradeScreen : public Glacier::ZOpenWindow
    {
    public:
        ZOpenUpgradeScreen();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        void SetText() override;
        EHM3ItemType m_eUpgradeType; // +0xB8
    };
    RE_VERIFY_SIZE(ZOpenUpgradeScreen, 0xBC);
    RE_VERIFY_OFFSET(ZOpenUpgradeScreen, m_eUpgradeType, 0xB8);

    class ZBuyUpgrade : public Glacier::ZNavigator
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZBuyUpgrade, 0x98);

    class ZResetWeaponDetails : public Glacier::ZNavigator
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZResetWeaponDetails, 0x98);
}
