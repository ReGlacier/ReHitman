#include <BloodMoney/Game/UI/Elements/ZHM3AdditionalControls.h>
#include <BloodMoney/Game/UI/Elements/ZButtonConfigurationList.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/Control/ZBUTTON.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZInterface.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    Glacier::ZGUIElementLink ZNewButton::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        Glacier::SysInput::instance->ResetTables(true);
        return ZNavigator::Setup(position, resources, parent);
    }

    void ZNewButton::Update(bool)
    {
        int device;
        int control;
        if (!Glacier::SysInput::instance->CheckForKeyPress(&device, &control))
            return;
        Glacier::SysInput::instance->ResetTables(true);
        auto* menus = Glacier::g_pGameData->m_pMenuElements;
        auto* list = static_cast<ZButtonConfigurationList*>(menus->GetListDataInterface("ButtonConfigurationList"));
        auto& linking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        const int selected = list->m_iActivatedItem;
        linking.SetControlBinding(selected, device, control, false);
        list->m_aBindings[selected] = {device, control};
        const auto& descriptor = g_aControlBindingDescriptors[selected];
        Glacier::zstring key(Glacier::Action::instance->GetSystemKeyName(descriptor.apszActions[0], true));
        if (key.empty())
            key = Glacier::zstring(Glacier::Action::instance->GetKeyName(descriptor.apszActions[0]));
        Glacier::zstring category(descriptor.pszConflictCategory);
        const bool all = std::strcmp(category.c_str(), "*") == 0;
        for (int other = selected + 1; other != selected; other = (other + 1) % NUM_OF_CONTROL_BINDINGS)
        {
            const auto& candidate = g_aControlBindingDescriptors[other];
            const char* candidateCategory = candidate.pszConflictCategory;
            if (!*candidateCategory || (std::strcmp(candidateCategory, category.c_str()) != 0 &&
                std::strcmp(candidateCategory, "*") != 0 && !all))
                continue;
            Glacier::zstring otherKey(Glacier::Action::instance->GetSystemKeyName(candidate.apszActions[0], true));
            if (otherKey.empty())
                otherKey = Glacier::zstring(Glacier::Action::instance->GetKeyName(candidate.apszActions[0]));
            if (!key.empty() && !otherKey.empty() && std::strcmp(key.c_str(), otherKey.c_str()) == 0)
            {
                linking.SetControlBinding(other, -1, -1, false);
                // Native clears the selected snapshot entry here, not the conflicting row.
                list->m_aBindings[selected] = {-1, -1};
            }
        }
        list->m_bSkipClose = true;
        list->m_bResetToDefault = false;
        menus->m_pXMLGUISystem->PopWindow();
    }

    void ZContinueToNextMission::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) == 127)
        {
            const auto scene = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetNextSceneName();
            Glacier::g_pSysInterface->m_pEngineData->LoadScene(scene.c_str());
        }
    }

    int ZLevelLinking::GetSaveLimit() const
    {
        static const int limits[]{-1, 7, 3, 0};
        return limits[m_sProfile.m_iDifficulty];
    }

    void ZLimitSaveGameTextBlock::SetText()
    {
        const auto& linking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        Glacier::zstring text;
        switch (linking.m_sProfile.m_iDifficulty)
        {
        case 1: text.format(locale->GetResourceText("AllLevels/Interface/Dialog", "SaveLimit_Normal"), linking.GetSaveLimit()); break;
        case 2: text.format(locale->GetResourceText("AllLevels/Interface/Dialog", "SaveLimit_Expert"), linking.GetSaveLimit()); break;
        case 3: text = Glacier::zstring(locale->GetResourceText("AllLevels/Interface/Dialog", "SaveLimit_Pro")); break;
        default: break;
        }
        m_pWinGroupText->SetText(text.c_str());
    }

    ZBootCheck::ZBootCheck() : m_iLastStatus(-1) {}

    void ZBootCheck::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZTextBlock::readParams(params, elements);
        Glacier::GuiOption::readString(m_sNoMCMessage, "NoMCMessage", params);
        Glacier::GuiOption::readString(m_sInsufficientSpaceMessage, "InsufficientSpaceMessage", params);
        Glacier::GuiOption::readString(m_sNextWindow, "NextWindow", params);
    }

    void ZBootCheck::Update(bool)
    {
        auto* menus = static_cast<ZHM3MenuElements*>(Glacier::g_pGameData->m_pMenuElements);
        auto* save = menus->m_pSaveInterface;
        if (!save) return;
        const int status = save->BootCheck();
        if (!status)
        {
            menus->m_pXMLGUISystem->OpenWindow(m_sNextWindow.c_str(), false, false);
            return;
        }
        if (status == m_iLastStatus) return;
        m_iLastStatus = status;
        const Glacier::zstring* message;
        if (status == 8 || status == 9) message = &m_sNoMCMessage;
        else if (status == 14) message = &m_sInsufficientSpaceMessage;
        else
        {
            // Native uses an uninitialized pointer for all other nonzero statuses.
            __assume(false);
        }
        auto* locale = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources;
        const int size = save->GetSaveGameSize();
        const char* format = locale->GetResourceText("AllLevels/Interface", message->c_str());
        Glacier::zstring text;
        text.format(format, size);
        m_pWinGroupText->SetText(text.c_str());
    }

    ZEnterProfileNameConsole::ZEnterProfileNameConsole() : m_bPushOnStack(true) {}

    void ZEnterProfileNameConsole::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZGUIVirtualKeyboard::readParams(params, elements);
        Glacier::GuiOption::readString(m_sNextMenu, "NextMenu", params);
        Glacier::GuiOption::readString(m_sEmptyProfileNameMenu, "EmptyProfileNameMenu", params);
        Glacier::GuiOption::readBool(&m_bPushOnStack, params, "PushOnStack", false);
    }

    void ZEnterProfileNameConsole::Done(Glacier::ZXMLGUISystem* system)
    {
        auto text = GetText();
        if (text.empty())
        {
            system->OpenWindow(m_sEmptyProfileNameMenu.c_str(), m_bPushOnStack, false);
            return;
        }
        uint32_t length = text.length();
        while (length && text.c_str()[length - 1] == ' ')
            --length;
        text = Glacier::zstring(text.c_str(), length);
        auto& game = *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        game.m_LevelLinking.Init(0, text.c_str(), true);
        static_cast<ZHM3MenuElements*>(game.m_pMenuElements)->m_pSaveInterface->CheckSaveDevice();
        system->OpenWindow(m_sNextMenu.c_str(), m_bPushOnStack, false);
    }

    ZListBox::ZListBox()
        : m_iLineCount(0), m_afSize{100.0f, 100.0f}, m_iMaxNumberOfLines(3),
          m_iVisibleLines(0), m_iFirstLine(0), m_pParent(nullptr)
    {
    }

    void ZListBox::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        IGUIElement::readParams(params, elements);
        Glacier::ReadV2(m_afSize, params, "Size");
        Glacier::GuiOption::readInt(m_iMaxNumberOfLines, params, "MaxNumberOfLines");
    }

    void ZListBox::addElement(const char* name, Glacier::ZGUIBase* element)
    {
        if (std::strcmp(name, "ItemLine") != 0 || m_iLineCount >= 16)
            return;
        const auto* source = static_cast<Glacier::ZGUIGroup*>(element);
        auto& line = m_aLines[m_iLineCount++];
        line.m_Group = source->m_Group;
        line.m_v2Size = source->m_v2Size;
    }

    void ZListBox::SetupLines()
    {
        ReleaseResources(m_pResources);
        const int32_t step = static_cast<int32_t>(static_cast<uint64_t>(m_afSize[1] / static_cast<double>(m_iVisibleLines + 1)));
        const int32_t halfStep = step / 2;
        float position[]{m_afPosition[0], m_afPosition[1] + static_cast<float>(halfStep)};
        for (int i = m_iFirstLine; i < m_iFirstLine + m_iVisibleLines; ++i)
        {
            auto& group = m_aLines[i];
            if (group.m_v2Pos.x != -5000.0f || group.m_v2Pos.y > -5000.0f)
            {
                position[0] += group.m_v2Pos.x;
                position[1] += group.m_v2Pos.y;
            }
            group.Setup(position, m_pResources, m_pParent);
            position[1] += static_cast<float>(step);
        }
    }

    Glacier::ZGUIElementLink ZListBox::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        m_pParent = parent;
        m_pResources = resources;
        m_iFirstLine = 0;
        m_afPosition[0] = position[0];
        m_afPosition[1] = position[1];
        m_iVisibleLines = m_iLineCount > m_iMaxNumberOfLines ? m_iMaxNumberOfLines : m_iLineCount;
        SetupLines();
        m_pButton = resources->GetButton({position[0], position[1]}, m_pColorSet, parent, m_iIndex,
            nullptr, nullptr, Glacier::ELEFT, nullptr, 9, Glacier::FT_MENU, true, false);
        return {m_afSize[0], m_afSize[1], m_pButton};
    }

    void ZListBox::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        for (int i = 0; i < m_iLineCount; ++i)
            m_aLines[i].ReleaseResources(resources);
    }

    void ZListBox::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (static_cast<int>(event) == 124 && m_iFirstLine > 0)
        {
            --m_iFirstLine;
            SetupLines();
        }
        else if (static_cast<int>(event) == 123 && m_iFirstLine + m_iMaxNumberOfLines < m_iLineCount)
        {
            ++m_iFirstLine;
            SetupLines();
        }
    }

    bool ZListBox::SetFocus(bool)
    {
        m_pButton->GrabFocus();
        return true;
    }
}
