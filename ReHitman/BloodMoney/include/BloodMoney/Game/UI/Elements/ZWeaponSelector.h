#pragma once

#include <BloodMoney/Game/Items/EHM3ItemCategory.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/GUI/XMLInterface/Elements/IGUIElement.h>
#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>
#include <Glacier/ZSTL/zstring.h>

namespace Glacier { class ZBUTTON; }
namespace Hitman
{
    class ZHM3MenuElements;

    class ZWeaponSelectLogic
    {
    public:
        ZWeaponSelectLogic();
        static bool IsStandardEquipment(EHM3ItemType type);
        void Initialize();
        void AddToHistory(EHM3ItemCategory category, EHM3ItemType type);
        void RemoveFromHistory(EHM3ItemCategory category, EHM3ItemType type);
        static int NumOfCategoryInInventory(EHM3ItemCategory category);
        void RemoveLastItemInHistory(EHM3ItemCategory category);
        void WeaponClicked(EHM3ItemType type);
        EHM3ItemType m_aHistory[7][2]; // +0x00
        bool m_bInitialized; // +0x38
    };
    RE_VERIFY_SIZE(ZWeaponSelectLogic, 0x3C);
    RE_VERIFY_OFFSET(ZWeaponSelectLogic, m_aHistory, 0x00);
    RE_VERIFY_OFFSET(ZWeaponSelectLogic, m_bInitialized, 0x38);

    class ZWeaponSelector : public Glacier::IGUIElement
    {
    public:
        struct SEntry
        {
            int32_t m_iKind; // 0: custom header, 1: standard header, 2: item
            EHM3ItemType m_eItemType;
        };
        ZWeaponSelector();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Update(bool active) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        bool SetFocus(bool focused) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;

        int32_t m_iFocusEdge; // +0x68: 0 bottom, 1 top, 2 other
        int32_t m_iEntryCount; // +0x6C
        SEntry m_aEntries[128]; // +0x70
        Glacier::ZBUTTON* m_apWeaponButtons[10]; // +0x470
        Glacier::ZBUTTON* m_apDetailButtons[10]; // +0x498
        Glacier::ZBUTTON* m_pUpButton; // +0x4C0
        Glacier::ZBUTTON* m_pDownButton; // +0x4C4
        Glacier::ZWINGROUP* m_apHeaderText[2]; // +0x4C8
        Glacier::ZWINGROUP* m_apHeaderLines[2]; // +0x4D0
        int32_t m_iFirstEntry; // +0x4D8
        int32_t m_iVisibleButtons; // +0x4DC
        float m_afPosition[2]; // +0x4E0
        Glacier::ZResourceManager* m_pResources; // +0x4E8
        Glacier::ZWINGROUP* m_pParent; // +0x4EC
        const ZOSD::SSpriteResource* m_pSprites; // +0x4F0
        Glacier::ZButtonGraphic* m_pButtonGraphicUp; // +0x4F4
        Glacier::ZButtonGraphic* m_pButtonGraphicDown; // +0x4F8
        Glacier::ZButtonGraphic* m_pButtonGraphicUpgrade; // +0x4FC
        ZWeaponSelectLogic m_Logic; // +0x500
        bool m_bCanMoveRight; // +0x53C
        int32_t m_iActivateDetails; // +0x540
        int32_t m_iHeaderOffset; // +0x544
        float m_afArrow[2]; // +0x548
        ZHM3MenuElements* m_pMenuElements; // +0x550
        Glacier::zstring m_sRightFocus; // +0x554
        bool m_bFirstSetup; // +0x560
    private:
        void BuildList();
        void SetupGraphics();
        void SetupHeader(int kind, bool visible, int y);
        static void ChangePrim(Glacier::ZWINGROUP* group, uint32_t primitive);
    };
    RE_VERIFY_SIZE(ZWeaponSelector::SEntry, 0x08);
    RE_VERIFY_SIZE(ZWeaponSelector, 0x564);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_iFocusEdge, 0x68);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_aEntries, 0x70);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_apWeaponButtons, 0x470);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_apDetailButtons, 0x498);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_pUpButton, 0x4C0);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_apHeaderText, 0x4C8);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_iFirstEntry, 0x4D8);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_afPosition, 0x4E0);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_pSprites, 0x4F0);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_Logic, 0x500);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_bCanMoveRight, 0x53C);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_iActivateDetails, 0x540);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_sRightFocus, 0x554);
    RE_VERIFY_OFFSET(ZWeaponSelector, m_bFirstSetup, 0x560);

    class ZSelectedWeapons : public Glacier::ZTextBlock
    {
    public:
        ZSelectedWeapons();
        void Update(bool active) override;
        void SetText() override;
        uint32_t m_ZeroInitializedWord; // +0x80; native writes zero, no reader
    };
    RE_VERIFY_SIZE(ZSelectedWeapons, 0x84);
    RE_VERIFY_OFFSET(ZSelectedWeapons, m_ZeroInitializedWord, 0x80);
}
