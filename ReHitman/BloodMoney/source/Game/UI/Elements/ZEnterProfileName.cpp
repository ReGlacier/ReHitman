#include <BloodMoney/Game/UI/Elements/ZEnterProfileName.h>

#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIBase.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <cstring>

namespace Hitman
{
    ZEnterProfileName::ZEnterProfileName()
        : m_bTabPressed(false)
    {
    }

    void ZEnterProfileName::readParams(const char** ppParams, Glacier::ZMenuElements* pElems)
    {
        ZGUIEdit::readParams(ppParams, pElems);
        Glacier::GuiOption::readString(m_sCreateProfileMenu, "CreateProfileMenu", ppParams);
        Glacier::GuiOption::readString(m_sEmptyProfileNameMenu, "EmptyProfileNameMenu", ppParams);
    }

    void ZEnterProfileName::Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI)
    {
        if (eEvent == Glacier::eZW_SELECT && m_bTabPressed)
        {
            Submit();
            m_bTabPressed = false;
            return;
        }

        ZGUIEdit::Click(eEvent, iSubId, pGUI);
        m_bTabPressed = eEvent == static_cast<Glacier::eZWUserEvents>(9);
    }

    void ZEnterProfileName::Update(bool bUpdate)
    {
        ZGUIEdit::Update(bUpdate);
        m_bTabPressed = false;
    }

    void ZEnterProfileName::Done()
    {
        Glacier::zstring text = GetText();
        if (text.empty())
            return;

        char trimmed[256];
        std::strncpy(trimmed, text.c_str(), sizeof(trimmed) - 1);
        trimmed[sizeof(trimmed) - 1] = '\0';
        size_t length = std::strlen(trimmed);
        while (length > 0 && trimmed[length - 1] == ' ')
            trimmed[--length] = '\0';

        if (length == 0)
        {
            SetText(Glacier::zstring());
            return;
        }

        char profileName[256];
        Glacier::zstring::CStrToUTF8(profileName, trimmed, static_cast<int>(sizeof(profileName)));
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.Init(0, profileName, true);
    }

    void ZEnterProfileName::Submit()
    {
        Done();
        Finish();
    }

    void ZEnterProfileName::Finish()
    {
        Glacier::ZXMLGUISystem* pGUI = Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        if (GetText().empty())
        {
            pGUI->OpenWindow(m_sEmptyProfileNameMenu.c_str(), true, false);
            if (Glacier::Action::instance)
                Glacier::Action::instance->DisableInputTimer(0.3);
            return;
        }

        pGUI->OpenWindow(m_sCreateProfileMenu.c_str(), true, false);
    }
}
