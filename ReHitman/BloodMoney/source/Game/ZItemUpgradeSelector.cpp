#include <Glacier/Audio/ZSDOwner.h>
#include <BloodMoney/Game/ZItemUpgradeSelector.h>
#include <BloodMoney/Game/UI/Elements/ZWeaponUpgradeMenuActions.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/ZUniMemory.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Globals.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/System/ZSysInterfaceWintel.h>
#include <cstdio>

#ifdef PlaySound
#undef PlaySound
#endif

namespace Hitman
{
    SWeaponUpgrade::SWeaponUpgrade()
        : m_apGraphic{}
        , m_pParent(nullptr)
        , m_pText(nullptr)
    {
    }

    void SWeaponUpgrade::ReleaseResources(Glacier::ZResourceManager* resourceManager)
    {
        if (!resourceManager)
            return;

        for (auto& graphic : m_apGraphic)
        {
            resourceManager->ReleaseGraphic(graphic);
            graphic = nullptr;
        }
        resourceManager->ReleaseWinGroup(m_pParent);
        resourceManager->ReleaseTextGroup(m_pText);
        m_pParent = nullptr;
        m_pText = nullptr;
    }

    void SWeaponUpgrade::Setup(float* position, const Glacier::zstring& iconName,
        const Glacier::zstring& backgroundName, Glacier::ZResourceManager* resourceManager,
        Glacier::ZWINGROUP* parent, const Glacier::zstring& tierName, bool unavailable)
    {
        if (!m_pParent)
        {
            m_pParent = resourceManager->GetWingroup(parent);
            m_pParent->SetPos(position[0], position[1], 0.0f);
        }
        Glacier::ZColorSet colors;
        if (m_pText)
            m_pText->Hide(false);
        else
        {
            m_pText = resourceManager->GetTextGroup({52.0f, -2.0f}, &colors, m_pParent, 1,
                Glacier::FT_MENU, false, Glacier::ECENTER);
            for (auto* base = m_pText->m_pGroupFirst; base; base = base->Next())
                if (auto* geom = base->GetGeom(); geom->IsDerivedFrom<Glacier::ZLINEOBJ>())
                    static_cast<Glacier::ZLINEOBJ*>(geom)->SetPriority(8);
        }
        const Glacier::ZVector2 zero(0.0f, 0.0f);
        resourceManager->ReleaseGraphic(m_apGraphic[0]);
        resourceManager->ReleaseGraphic(m_apGraphic[1]);
        resourceManager->ReleaseGraphic(m_apGraphic[3]);
        resourceManager->ReleaseGraphic(m_apGraphic[4]);
        m_apGraphic[0] = resourceManager->GetGraphic(zero, &colors, m_pParent, iconName.c_str(), Glacier::ELEFT, -1);
        m_apGraphic[1] = resourceManager->GetGraphic(zero, &colors, m_pParent, backgroundName.c_str(), Glacier::ELEFT, -1);
        if (!m_apGraphic[2])
            m_apGraphic[2] = resourceManager->GetGraphic(zero, &colors, m_pParent, "FrameGray*", Glacier::ELEFT, -1);
        m_apGraphic[4] = unavailable ? resourceManager->GetGraphic(zero, &colors, m_pParent,
            "RedOverlay*", Glacier::ELEFT, -1) : nullptr;
        m_apGraphic[3] = resourceManager->GetGraphic({22.0f, 63.0f}, &colors, m_pParent, tierName.c_str(), Glacier::ELEFT, -1);
        ZASSERT(m_apGraphic[3]);
    }

    void SWeaponUpgrade::SetPos(float* position)
    {
        if (m_pParent)
            m_pParent->SetPos(position[0], position[1], 0.0f);
    }

    void SWeaponUpgrade::SetNumber(int number)
    {
        if (m_pText)
        {
            char text[16]{};
            std::snprintf(text, sizeof(text), "%d", number);
            m_pText->SetText(text);
        }
    }

    void SWeaponUpgrade::HideText(bool hide)
    {
        if (m_pText)
            m_pText->HideRecursive(hide);
    }

    Glacier::ZWINGROUP* SWeaponUpgrade::GetTierGraphic()
    {
        return m_apGraphic[3];
    }

    ZUpgradeSelector::ZUpgradeSelector()
        : Glacier::IGUIElement()
        , m_pWeaponUpgrade(ZUniMemory::New<ZWeaponUpgrade>())
        , m_aBackupSuitCases{}
        , m_abGotBackup{}
        , m_Padding2{}
        , m_iHitmanMoneyBackup(0)
        , m_iFocus(0)
        , m_pResourceManager(nullptr)
        , m_pParent(nullptr)
        , m_pBackground(nullptr)
        , m_pCurrentFocus(nullptr)
        , m_pButton(nullptr)
        , m_pLeftButton(nullptr)
        , m_pRightButton(nullptr)
        , m_pWhiteBorder(nullptr)
        , m_pColorSetNonBuyable(nullptr)
        , m_pColorSetTier(nullptr)
        , m_eLastMove(ENONE)
        , m_aWeaponUpgrades{}
        , m_v2CurrentPos{}
        , m_EaseIn{}
        , m_bAnimating(false)
        , m_Padding3{}
    {
        m_EaseIn.m_iPolyDegree = 2;
        m_EaseIn.m_fCurVal = 0.0f;
        m_EaseIn.m_fDstVal = 0.0f;
        m_EaseIn.m_fStartVal = 0.0f;
        m_EaseIn.m_TimeInterval.secs = 307;
        m_EaseIn.m_bMirror = true;
        m_EaseIn.m_bRunWhenPause = true;
    }

    int ZUpgradeSelector::GetFocus() { return m_iFocus; }
    IUpgradeInterface* ZUpgradeSelector::GetUpgradeInterface() { return m_pWeaponUpgrade; }

    int ZUpgradeSelector::GetUpgradeNumber(int index) const
    {
        const int count = m_pWeaponUpgrade->GetSize();
        if (index >= count) index -= count;
        if (index < 0) index += count;
        return index + 1;
    }

    void ZUpgradeSelector::Backup()
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!gameData)
            return;
        m_iHitmanMoneyBackup = gameData->m_LevelLinking.GetHitmanMoney();
        static const int itemTypes[]{265, 266, 1, 174, 9, 267, 174, 8, 38, 266, 1, 61, 174, 2, 4, 5, 6, 7};
        for (int i = 0; i < AVAILABLE_BACKUP_ITEMS; ++i)
            m_abGotBackup[i] = gameData->m_LevelLinking.GetAvailableItem(itemTypes[i], m_aBackupSuitCases[i]) != -1;
    }

    void ZUpgradeSelector::Cancel()
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!gameData)
            return;
        for (int i = 0; i < AVAILABLE_BACKUP_ITEMS; ++i)
        {
            if (m_abGotBackup[i])
                gameData->m_LevelLinking.AddAvailableItem(m_aBackupSuitCases[i], true);
        }
        gameData->m_LevelLinking.IncMoney(static_cast<int32_t>(m_iHitmanMoneyBackup -
            gameData->m_LevelLinking.GetHitmanMoney()));
    }

    void ZUpgradeSelector::MoveLeft()
    {
        if (!m_pWeaponUpgrade)
            return;
        ++m_iFocus;
        if (m_iFocus >= m_pWeaponUpgrade->GetSize())
            m_iFocus = 0;
        m_eLastMove = ELEFT;
        Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(1);
        SetupGraphics(ELEFT);
    }

    void ZUpgradeSelector::MoveRight()
    {
        if (!m_pWeaponUpgrade)
            return;
        --m_iFocus;
        if (m_iFocus < 0)
            m_iFocus = m_pWeaponUpgrade->GetSize() - 1;
        m_eLastMove = ERIGHT;
        Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(1);
        SetupGraphics(ERIGHT);
    }

    void ZUpgradeSelector::Select()
    {
        if (!m_pWeaponUpgrade)
            return;
        Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(3);
        m_pWeaponUpgrade->Select(m_iFocus);
        SetupGraphics(ENONE);
    }

    void ZUpgradeSelector::SetupGraphics(EMovement movement)
    {
        int index = m_iFocus - 2;
        if (movement != ENONE)
        {
            m_eLastMove = movement;
            m_bAnimating = true;
            if (movement == ELEFT) --index;
            m_EaseIn.m_fDstVal = movement == ELEFT ? -92.0f : 92.0f;
            m_EaseIn.m_fCurVal = 0.0f;
            m_EaseIn.m_fStartVal = 0.0f;
            m_EaseIn.m_StartTime = m_EaseIn.m_bRunWhenPause ? Glacier::g_pSysInterface->m_fActualTime : Glacier::g_pSysInterface->FrameTime;
        }
        else if (m_eLastMove == ELEFT)
            index = m_iFocus - 3;
        const char* backgrounds[]{"BackgroundGray*", "BackgroundBetter*", "BackgroundGreen*", "BackgroundRed*"};
        for (int i = 0; i < NUM_OF_UPGRADES_ON_SCREEN; ++i, ++index)
        {
            Glacier::zstring tier;
            tier.format("Tier%i*", m_pWeaponUpgrade->GetTier(index) + 1);
            const auto icon = m_pWeaponUpgrade->GetIconName(index);
            int state = m_pWeaponUpgrade->GetState(index);
            if (state == 4) state = 0;
            const Glacier::zstring background(backgrounds[state]);
            float position[]{static_cast<float>((i + 1) * 92), 0.0f};
            m_aWeaponUpgrades[i].Setup(position, icon, background, m_pResourceManager, m_pBackground, tier, false);
            m_aWeaponUpgrades[i].SetNumber(GetUpgradeNumber(index));
            if (m_pColorSetTier && m_aWeaponUpgrades[i].GetTierGraphic())
                ChangeColor(m_aWeaponUpgrades[i].GetTierGraphic(), m_pColorSetTier, Glacier::ZColorSet::NormalColor);
        }
        const auto buttonText = m_pWeaponUpgrade->GetButtonText(m_iFocus);
        m_pButton->SetText(buttonText.c_str());
        const int state = m_pWeaponUpgrade->GetState(m_iFocus);
        const bool affordable = m_pWeaponUpgrade->IsAffordable(m_iFocus);
        ChangeColorSet(m_pButton, ((!affordable && state == 0) || state == 4) ? m_pColorSetNonBuyable : m_pColorSet);
        m_pWeaponUpgrade->SetDetailedUpgrade(m_iFocus);
        Update(false);
    }

    Glacier::ZGUIElementLink ZUpgradeSelector::Setup(float* position, Glacier::ZResourceManager* resourceManager, Glacier::ZWINGROUP* group)
    {
        auto* menus = Glacier::g_pGameData->m_pMenuElements;
        if (menus->m_pXMLGUISystem->m_bWindowPush)
        {
            Backup();
            m_iFocus = 0;
        }
        m_pResourceManager = resourceManager;
        m_pParent = resourceManager->GetWingroup(group);
        m_pParent->SetPos(position[0], position[1], 0.0f);
        m_pBackground = resourceManager->GetWingroup(resourceManager->m_pWinGroupBackground);
        Glacier::ZVector3 parentPosition;
        group->GetPos(parentPosition);
        m_pBackground->SetPos(parentPosition.x + position[0] - 52.0f, parentPosition.y + position[1], 0.0f);
        m_pWeaponUpgrade->Setup();
        m_v2CurrentPos[0] = position[0];
        m_v2CurrentPos[1] = position[1];
        m_pButton = resourceManager->GetButton({235.0f, 98.0f}, m_pColorSet, m_pParent,
            m_iIndex, nullptr, nullptr, Glacier::ELEFT, nullptr, 9, Glacier::FT_MENU, false, false);
        m_pWhiteBorder = resourceManager->GetGraphic({224.0f, 0.0f}, m_pColorSet, m_pParent, "FrameWhite*", Glacier::ELEFT, -1);
        m_pLeftButton = resourceManager->GetButton({2.0f, 27.0f}, m_pColorSet, m_pParent,
            GenerateSubId(1), nullptr, nullptr, Glacier::ELEFT, menus->GetButtonGraphic("ArrowLeft"), 9, Glacier::FT_MENU, true, false);
        m_pRightButton = resourceManager->GetButton({519.0f, 27.0f}, m_pColorSet, m_pParent,
            GenerateSubId(2), nullptr, nullptr, Glacier::ELEFT, menus->GetButtonGraphic("ArrowRight"), 9, Glacier::FT_MENU, true, false);
        if (!Glacier::g_pSysInterface->m_bUseGameController)
        {
            m_pLeftButton->SetNextFocus(m_pButton, Glacier::Right);
            m_pRightButton->SetNextFocus(m_pButton, Glacier::Left);
        }
        m_bAnimating = false;
        m_eLastMove = ENONE;
        SetupGraphics(ENONE);
        return {230.0f, 230.0f, m_pButton};
    }

    void ZUpgradeSelector::ReleaseResources(Glacier::ZResourceManager* resourceManager)
    {
        for (auto& upgrade : m_aWeaponUpgrades)
            upgrade.ReleaseResources(resourceManager);
        if (resourceManager)
        {
            resourceManager->ReleaseButton(m_pButton);
            resourceManager->ReleaseButton(m_pLeftButton);
            resourceManager->ReleaseButton(m_pRightButton);
            resourceManager->ReleaseGraphic(m_pWhiteBorder);
            resourceManager->ReleaseWinGroup(m_pParent);
            resourceManager->ReleaseWinGroup(m_pBackground);
        }
        m_pButton = nullptr;
        m_pLeftButton = nullptr;
        m_pRightButton = nullptr;
        m_pWhiteBorder = nullptr;
        m_pParent = nullptr;
        m_pBackground = nullptr;
    }

    void ZUpgradeSelector::Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system)
    {
        if (m_bAnimating) return;
        const int key = static_cast<int>(event);
        if (Glacier::g_pSysInterface->m_bUseGameController)
        {
            switch (key)
            {
            case 125: MoveLeft(); break;
            case 126: MoveRight(); break;
            case 127: Select(); break;
            case 134: Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->PopWindow(); break;
            default: break;
            }
            // Native model slot14 is folded true for weapons, false for items.
            // Use the existing nonvirtual item API without changing the project interface vtable.
            bool hasDetails = true;
            if (const auto* items = dynamic_cast<const ZItemUpgrades*>(m_pWeaponUpgrade))
                hasDetails = items->HasDetails();
            if (hasDetails && key == 128 && m_pWeaponUpgrade->GetState(m_iFocus) != 4)
                system->OpenWindow("WeaponDetailsMenu", true, false);
        }
        else
        {
            if (key == 127)
            {
                if (value == 0) { Select(); return; }
                if (value == 1) { MoveRight(); return; }
                if (value == 2) { MoveLeft(); return; }
            }
            else if (key == 139 || key == 125) MoveRight();
            if (key == 140 || key == 126) MoveLeft();
        }
    }

    bool ZUpgradeSelector::SetFocus(bool focused)
    {
        (void)focused;
        m_pButton->GrabFocus();
        return true;
    }

    void ZUpgradeSelector::Update(bool)
    {
        m_pCurrentFocus = m_pLeftButton->GetSystem()->GetFocusedControl();
        const bool finished = m_EaseIn.FrameUpdate();
        if (m_bAnimating)
        {
            float x = static_cast<float>(static_cast<int32_t>(m_EaseIn.m_fCurVal));
            if (m_eLastMove == ERIGHT) x -= 92.0f;
            for (auto& upgrade : m_aWeaponUpgrades)
            {
                x += 92.0f;
                float position[]{x, 0.0f};
                upgrade.SetPos(position);
            }
            if (finished)
                if (auto* tier = m_aWeaponUpgrades[m_eLastMove == ERIGHT ? 2 : 3].GetTierGraphic())
                    ChangeColor(tier, m_pColorSetTier, static_cast<Glacier::ZColorSet::EColorIndex>(1));
        }
        m_bAnimating = !finished;
    }

    void ZUpgradeSelector::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        Glacier::IGUIElement::readParams(params, elements);
        const char* nonBuyable = Glacier::GUI::GetAttr(params, "NonBuyableColorSet", false);
        const char* tier = Glacier::GUI::GetAttr(params, "TierColorSet", false);
        if (elements && nonBuyable)
            m_pColorSetNonBuyable = elements->GetColorSet(nonBuyable);
        if (elements && tier)
            m_pColorSetTier = elements->GetColorSet(tier);
    }

    void ZUpgradeSelector::Invalidate() { SetupGraphics(ENONE); }

    ZItemUpgradeSelector::ZItemUpgradeSelector()
        : ZUpgradeSelector()
        , m_ItemUpgrade()
    {
        m_pWeaponUpgrade = &m_ItemUpgrade;
    }
}
