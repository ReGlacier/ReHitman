#include <BloodMoney/Game/UI/Elements/ZWeaponSelector.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Engine/ZSpriteCreator.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>


#ifdef PlaySound
#undef PlaySound
#endif

namespace Hitman
{
    namespace
    {
        ZLevelLinking& WeaponLinking() { return static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking; }
        void WeaponSound(int sound) { Glacier::g_pGameData->m_pSoundDef_OSD->PlaySound(sound); }
    }

    int ZLevelLinking::RemoveAvailableItem(EHM3ItemType type)
    {
        auto& difficulty = m_sProfile.m_aDifficulties[m_sProfile.m_iDifficulty];
        int index = 0;
        for (; index < difficulty.m_iNumAvailableItems; ++index)
            if (difficulty.m_aAvailableItems[index].m_eItemType == static_cast<int>(type))
            {
                for (int i = index; i < difficulty.m_iNumAvailableItems - 1; ++i)
                    difficulty.m_aAvailableItems[i] = difficulty.m_aAvailableItems[i + 1];
                return --difficulty.m_iNumAvailableItems;
            }
        return index;
    }

    ZWeaponSelectLogic::ZWeaponSelectLogic() : m_aHistory{}, m_bInitialized(false) {}

    bool ZWeaponSelectLogic::IsStandardEquipment(EHM3ItemType type)
    {
        switch (static_cast<int>(type))
        {
        case 1: case 8: case 9: case 38: case 51: case 54: case 61: case 174:
        case 265: case 266: case 267: case 300: return true;
        default: return false;
        }
    }

    void ZWeaponSelectLogic::Initialize()
    {
        if (m_bInitialized) return;
        Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("AllLevels/Interface", "StandardEquipment");
        auto& linking = WeaponLinking();
        linking.m_iSuitcaseIterator = 0;
        sSuitcaseItem item;
        while (linking.GetNextSuitcaseItem(item, false))
        {
            const auto type = static_cast<EHM3ItemType>(item.m_eItemType);
            if (!IsStandardEquipment(type)) AddToHistory(ZHM3ItemTool::GetItemCategory(type), type);
        }
    }

    void ZWeaponSelectLogic::AddToHistory(EHM3ItemCategory category, EHM3ItemType type)
    {
        m_bInitialized = true;
        const int slot = static_cast<int>(category);
        for (int i = ZHM3ItemTool::MaxNumOfItem(category) - 1; i > 0; --i)
            m_aHistory[slot][i] = m_aHistory[slot][i - 1];
        m_aHistory[slot][0] = type;
    }

    void ZWeaponSelectLogic::RemoveFromHistory(EHM3ItemCategory category, EHM3ItemType type)
    {
        const int count = ZHM3ItemTool::MaxNumOfItem(category);
        auto* history = m_aHistory[static_cast<int>(category)];
        for (int i = 0; i < count; ++i)
            if (history[i] == type)
            {
                for (int j = i; j + 1 < count; ++j) history[j] = history[j + 1];
                history[count - 1] = EHM3ItemType::eHM3NoType;
                return;
            }
    }

    int ZWeaponSelectLogic::NumOfCategoryInInventory(EHM3ItemCategory category)
    {
        auto& linking = WeaponLinking();
        linking.m_iSuitcaseIterator = 0;
        int count = 0;
        sSuitcaseItem item;
        while (linking.GetNextSuitcaseItem(item, false))
            if (ZHM3ItemTool::GetItemCategory(static_cast<EHM3ItemType>(item.m_eItemType)) == category) ++count;
        return count;
    }

    void ZWeaponSelectLogic::RemoveLastItemInHistory(EHM3ItemCategory category)
    {
        int index = ZHM3ItemTool::MaxNumOfItem(category) - 1;
        auto* history = m_aHistory[static_cast<int>(category)];
        while (index >= 0 && history[index] == EHM3ItemType::eHM3NoType) --index;
        ZASSERT(index >= 0);
        sSuitcaseItem item;
        if (WeaponLinking().GetSuitcaseItem(history[index], item)) WeaponLinking().RemoveItemFromSuitcase(history[index]);
    }

    void ZWeaponSelectLogic::WeaponClicked(EHM3ItemType type)
    {
        const auto category = ZHM3ItemTool::GetItemCategory(type);
        if (category == EHM3ItemCategory::NONE_SPECIFIED) return;
        auto& linking = WeaponLinking();
        sSuitcaseItem item;
        if (linking.GetSuitcaseItem(type, item))
        {
            linking.RemoveItemFromSuitcase(type);
            RemoveFromHistory(category, type);
        }
        else
        {
            if (NumOfCategoryInInventory(category) == ZHM3ItemTool::MaxNumOfItem(category)) RemoveLastItemInHistory(category);
            linking.PutItemInSuitcase(type);
            AddToHistory(category, type);
        }
    }

    ZWeaponSelector::ZWeaponSelector()
        : m_iFocusEdge(2), m_iEntryCount(0), m_apWeaponButtons{}, m_apDetailButtons{},
          m_pUpButton(nullptr), m_pDownButton(nullptr), m_apHeaderText{}, m_apHeaderLines{},
          m_iFirstEntry(0), m_iVisibleButtons(0), m_pSprites(nullptr), m_pButtonGraphicUp(nullptr),
          m_pButtonGraphicDown(nullptr), m_pButtonGraphicUpgrade(nullptr), m_bCanMoveRight(false),
          m_iActivateDetails(-1), m_iHeaderOffset(195), m_afArrow{0.0f, 0.0f},
          m_pMenuElements(static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements)), m_bFirstSetup(true)
    {
    }

    void ZWeaponSelector::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        IGUIElement::readParams(params, elements);
        char graphic[64];
        if (Glacier::ZGUI::ReadText(graphic, "ButtonGraphicUp", params)) m_pButtonGraphicUp = elements->GetButtonGraphic(graphic);
        if (Glacier::ZGUI::ReadText(graphic, "ButtonGraphicDown", params)) m_pButtonGraphicDown = elements->GetButtonGraphic(graphic);
        if (Glacier::ZGUI::ReadText(graphic, "ButtonGraphicUpgrade", params)) m_pButtonGraphicUpgrade = elements->GetButtonGraphic(graphic);
        Glacier::GuiOption::readVirtualKey(&m_iActivateDetails, params, "ActivateDetails");
        Glacier::GuiOption::readInt(m_iHeaderOffset, params, "HeaderOffset");
        Glacier::ReadV2(m_afArrow, params, "Arrow");
        Glacier::GuiOption::readString(m_sRightFocus, "RightFocus", params);
    }

    void ZWeaponSelector::BuildList()
    {
        m_iEntryCount = 1;
        m_aEntries[0] = {0, EHM3ItemType::eHM3NoType};
        int standardStart = 0;
        auto& linking = WeaponLinking();
        for (int pass = 0; pass < 2; ++pass)
        {
            linking.m_iSuitcaseIterator = 0;
            sSuitcaseItem item;
            while (linking.GetFirstSuitcaseItem(item, false, true))
            {
                const auto type = static_cast<EHM3ItemType>(item.m_eItemType);
                const bool custom = item.m_eItemType >= 2 && item.m_eItemType <= 7;
                if (custom == (pass == 0) && !ZWeaponSelectLogic::IsStandardEquipment(type) &&
                    type != EHM3ItemType::eHM3NoType && m_iEntryCount < 128)
                    m_aEntries[m_iEntryCount++] = {2, type};
            }
            if (pass == 0)
            {
                if (m_iEntryCount == 1) m_iEntryCount = 0;
                if (m_iEntryCount < 128) m_aEntries[m_iEntryCount++] = {1, EHM3ItemType::eHM3NoType};
                standardStart = m_iEntryCount;
            }
        }
        if (standardStart == m_iEntryCount && m_iEntryCount) --m_iEntryCount;
    }

    void ZWeaponSelector::SetupHeader(int kind, bool visible, int y)
    {
        ZASSERT(static_cast<uint32_t>(kind) < 2);
        m_apHeaderLines[kind]->Hide(!visible);
        m_apHeaderText[kind]->Hide(!visible);
        if (!visible) return;
        m_apHeaderLines[kind]->SetPos(m_afPosition[0] + 1.0f, m_afPosition[1] + static_cast<float>(y) - 5.0f, 0.0f);
        m_apHeaderText[kind]->SetPos(m_afPosition[0] + static_cast<float>(m_iHeaderOffset),
            m_afPosition[1] + static_cast<float>(y) + 8.0f, 0.0f);
    }

    void ZWeaponSelector::ChangePrim(Glacier::ZWINGROUP* group, uint32_t primitive)
    {
        for (auto* base = group->m_pGroupFirst; base; base = base->Next())
        {
            auto* geom = base->GetGeom();
            if (!geom->IsDerivedFrom<Glacier::ZWINPIC>()) continue;
            const char* name = geom->BaseGeom()->m_Name;
            if (Glacier::striwcmp(name ? name : "<NONAME>", "WeaponIcon*")) continue;
            auto* picture = static_cast<Glacier::ZWINPIC*>(geom);
            // PC ZWINOBJ::SetPrim0x54EDA0, through existing public storage/API.
            for (uint16_t i = 0; i < picture->m_iNumSpriteArrays; ++i) picture->m_pPrims[i] = primitive;
            picture->m_bModified = true;
            picture->RecalcMaxMin();
            picture->SetUV(0.0f, 1.0f, 1.0f, 0.0f);
            picture->SetScale({0.8f, 0.8f}, false);
        }
    }

    void ZWeaponSelector::SetupGraphics()
    {
        for (int i = 0; i < 10; ++i)
        {
            m_pResources->ReleaseButton(m_apWeaponButtons[i]);
            m_apWeaponButtons[i] = nullptr;
            m_pResources->ReleaseButton(m_apDetailButtons[i]);
            m_apDetailButtons[i] = nullptr;
        }
        SetupHeader(0, false, 0);
        SetupHeader(1, false, 0);
        m_iVisibleButtons = 0;
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        for (int entry = m_iFirstEntry, y = 0; entry < m_iFirstEntry + 10 && entry < m_iEntryCount; ++entry, y += 35)
        {
            const auto& row = m_aEntries[entry];
            if (row.m_iKind == 0 || row.m_iKind == 1) SetupHeader(row.m_iKind, true, y);
            else if (row.m_iKind == 2)
            {
                const Glacier::ZVector2 position{m_afPosition[0], m_afPosition[1] - 1.0f + static_cast<float>(y)};
                const int type = static_cast<int>(row.m_eItemType);
                auto*& button = m_apWeaponButtons[m_iVisibleButtons];
                button = m_pResources->GetButton(position, m_pColorSet, m_pParent, GenerateSubId(type), nullptr, nullptr,
                    m_eAlignment, m_pButtonGraphic, 9, m_eFontType, m_bShadow, false);
                ZASSERT(button);
                const int sprite = ZHM3ItemTool::GetHM3OSDSpriteID(row.m_eItemType);
                if (sprite != 18) ChangePrim(button, m_pSprites[sprite].m_lPrimitive);
                Glacier::zstring path;
                path.format("AllLevels/Items/%s", ZHM3ItemTool::GetHM3ItemName(row.m_eItemType));
                button->SetText(locale->GetResourceText(path.c_str(), "Shortname"));
                m_apDetailButtons[m_iVisibleButtons] = m_pResources->GetButton({position.x + 290.0f, position.y},
                    m_pColorSet, m_pParent, GenerateSubId(type + 1000), nullptr, nullptr, Glacier::ERIGHT,
                    m_pButtonGraphicUpgrade, 9, Glacier::FT_MENU, true, false);
                ++m_iVisibleButtons;
            }
        }
        for (int i = 0; i < m_iVisibleButtons - 1; ++i) LinkVertical(m_apWeaponButtons[i], m_apWeaponButtons[i + 1]);
        for (int i = 0; i < m_iVisibleButtons; ++i)
        {
            // Native final detail link aliases the up-button field when all10 rows are used.
            LinkVertical(m_apDetailButtons[i], i + 1 < 10 ? m_apDetailButtons[i + 1] : m_pUpButton);
            LinkHorizontal(m_apWeaponButtons[i], m_apDetailButtons[i]);
        }
        Glacier::ZBUTTON* focus = nullptr;
        if (m_iFocusEdge == 1) focus = m_apWeaponButtons[0];
        else if (m_iFocusEdge == 0 && m_iVisibleButtons) focus = m_apWeaponButtons[m_iVisibleButtons - 1];
        if (focus) focus->GrabFocus();
        m_pUpButton->Hide(m_iFirstEntry == 0);
        m_pDownButton->Hide(m_iFirstEntry + 10 >= m_iEntryCount);
    }

    Glacier::ZGUIElementLink ZWeaponSelector::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        if (m_bFirstSetup)
        {
            WeaponLinking().ClearSuitcase();
            WeaponLinking().RemoveAvailableItem(EHM3ItemType::eHM3CustomHardballerPickup);
            m_bFirstSetup = false;
            m_pMenuElements->m_pXMLGUISystem->Set2DBackgroundCamClear(true);
        }
        if (!m_pSprites)
        {
            int ref = 0;
            Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rSpriteCreator", &ref);
            auto* sprite = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(ref));
            if (sprite && sprite->IsDerivedFrom<ZSpriteCreator>()) m_pSprites = static_cast<ZSpriteCreator*>(sprite)->GetSpriteResources();
        }
        m_afPosition[0] = position[0];
        m_afPosition[1] = position[1];
        m_pResources = resources;
        m_pParent = parent;
        BuildList();
        for (int i = 0; i < 2; ++i)
        {
            m_apHeaderLines[i] = resources->GetGraphic({position[0], position[1]}, m_pColorSet, parent, "WSSeperator*", Glacier::ELEFT, -1);
            m_apHeaderText[i] = resources->GetTextGroup({position[0], position[1]}, m_pColorSet, parent, 1, Glacier::FT_MENU, true, Glacier::ELEFT);
        }
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        m_apHeaderText[0]->SetText(locale->GetResourceText("AllLevels/Interface", "Costum"));
        m_apHeaderText[1]->SetText(locale->GetResourceText("AllLevels/Interface", "Standard"));
        m_iFocusEdge = 2;
        const Glacier::ZVector2 arrow{m_afArrow[0] + position[0], m_afArrow[1] + position[1]};
        m_pUpButton = resources->GetButton(arrow, m_pColorSet, parent, GenerateSubId(2000), nullptr, nullptr,
            Glacier::ELEFT, m_pButtonGraphicUp, 9, Glacier::FT_MENU, true, false);
        m_pDownButton = resources->GetButton({arrow.x, arrow.y + 13.0f}, m_pColorSet, parent, GenerateSubId(2001), nullptr, nullptr,
            Glacier::ELEFT, m_pButtonGraphicDown, 9, Glacier::FT_MENU, true, false);
        m_Logic.Initialize();
        SetupGraphics();
        return {};
    }

    void ZWeaponSelector::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        for (int i = 0; i < 10; ++i)
        {
            resources->ReleaseButton(m_apWeaponButtons[i]);
            m_apWeaponButtons[i] = nullptr;
            m_pResources->ReleaseButton(m_apDetailButtons[i]);
            m_apDetailButtons[i] = nullptr;
        }
        for (int i = 0; i < 2; ++i)
        {
            resources->ReleaseGraphic(m_apHeaderLines[i]);
            resources->ReleaseTextGroup(m_apHeaderText[i]);
            m_apHeaderLines[i] = nullptr;
            m_apHeaderText[i] = nullptr;
        }
        m_pResources->ReleaseButton(m_pUpButton);
        m_pResources->ReleaseButton(m_pDownButton);
    }

    bool ZWeaponSelector::SetFocus(bool focused)
    {
        if (!m_apWeaponButtons[0]) return false;
        if (focused) WeaponSound(4);
        m_apWeaponButtons[0]->GrabFocus();
        return true;
    }

    void ZWeaponSelector::Update(bool active)
    {
        if (active) WeaponSound(1);
        int ref = 0;
        Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("MenuZWindows", &ref);
        auto* windows = static_cast<Glacier::ZWINDOWS*>(Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(ref)));
        if (!windows) return;
        auto* focus = windows->GetFocusedControl();
        if (focus == m_apWeaponButtons[0] || focus == m_apDetailButtons[0]) m_iFocusEdge = 1;
        else if (m_iVisibleButtons && (focus == m_apWeaponButtons[m_iVisibleButtons - 1] || focus == m_apDetailButtons[m_iVisibleButtons - 1])) m_iFocusEdge = 0;
        else m_iFocusEdge = 2;
        if (!focus || !focus->IsDerivedFrom<Glacier::ZCONTROL>()) return;
        auto* control = static_cast<Glacier::ZCONTROL*>(focus);
        m_bCanMoveRight = control->GetNextFocus(Glacier::Right) == nullptr;
        const int controlId = control->GetControlId();
        if (GetIndexFromId(controlId) != m_iIndex) return;
        int id = GetId(controlId);
        if (id == 2001 || id == 2000) return;
        if (id > 1000) id -= 1000;
        ZASSERT(id > 0 && id < 321);
        auto& data = m_pMenuElements->m_CurrentDetailedWeapon.m_Data;
        data[0] = static_cast<uint32_t>(id);
        data[1] = 0;
        data[2] = 0;
    }

    void ZWeaponSelector::Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem*)
    {
        const int key = static_cast<int>(event);
        if (key == 127 && static_cast<uint32_t>(value) <= 320)
        {
            WeaponSound(0);
            m_Logic.WeaponClicked(static_cast<EHM3ItemType>(value));
            return;
        }
        if (key == m_iActivateDetails)
        {
            m_pMenuElements->m_pXMLGUISystem->OpenWindow("WeaponDetailsMenu", true, false);
            return;
        }
        if (key == 123 && m_iFocusEdge != 0) return;
        if (key == 140 || key == 123 || (key == 127 && value == 2001))
        {
            if (m_iFirstEntry + 10 < m_iEntryCount) { WeaponSound(4); ++m_iFirstEntry; SetupGraphics(); }
        }
        if (key == 124 && m_iFocusEdge != 1) return;
        if (key == 139 || key == 124 || (key == 127 && value == 2000))
        {
            if (m_iFirstEntry > 0) { WeaponSound(4); --m_iFirstEntry; SetupGraphics(); }
        }
        if (key == 127 && value >= 1000 && value < 2000)
            m_pMenuElements->m_pXMLGUISystem->OpenWindow("WeaponDetailsMenu", true, false);
        if (key == 126 && m_bCanMoveRight)
            if (auto* element = m_pMenuElements->GetGUIElement(m_sRightFocus.c_str()))
            {
                WeaponSound(4);
                element->SetFocus(true);
            }
    }

    ZSelectedWeapons::ZSelectedWeapons() : m_ZeroInitializedWord(0) {}
    void ZSelectedWeapons::Update(bool) { SetText(); }
    void ZSelectedWeapons::SetText()
    {
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        Glacier::zstring text(locale->GetResourceText("AllLevels/Interface", "StandardEquipment"));
        auto& linking = WeaponLinking();
        linking.m_iSuitcaseIterator = 0;
        sSuitcaseItem item;
        while (linking.GetNextSuitcaseItem(item, false))
        {
            const auto type = static_cast<EHM3ItemType>(item.m_eItemType);
            if (ZWeaponSelectLogic::IsStandardEquipment(type)) continue;
            Glacier::zstring path;
            path.format("AllLevels/Items/%s", ZHM3ItemTool::GetHM3ItemName(type));
            Glacier::zstring line;
            line.format("\n%s", locale->GetResourceText(path.c_str(), "Shortname"));
            text.append(line.c_str(), line.length());
        }
        m_pWinGroupText->SetText(text.c_str());
    }
}
