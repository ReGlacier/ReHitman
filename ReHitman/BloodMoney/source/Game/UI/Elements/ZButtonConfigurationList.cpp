#include <BloodMoney/Game/UI/Elements/ZButtonConfigurationList.h>

#include <BloodMoney/Game/ControlBindingDescriptors.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>


namespace Hitman
{
    ZButtonConfigurationList::ZButtonConfigurationList()
        : m_bSnapshotValid(false)
        , m_bSkipClose(false)
        , m_bResetToDefault(false)
        , m_bCancel(false)
        , m_iFocus(0)
    {
        // PC leaves the binding snapshot and activated item uninitialized.
    }

    ZButtonConfigurationList::~ZButtonConfigurationList() = default;

    void ZButtonConfigurationList::GetCellText(int iIndex, int iColumn, Glacier::zstring& rText)
    {
        if (iColumn)
            rText = m_asKeyNames[iIndex];
        else
            rText = Glacier::g_pEngineData->m_pLocaleResources->GetResourceText(
                "AllLevels/Interface/KeyConfiguration", g_aControlBindingDescriptors[iIndex].apszActions[0]);
    }

    void ZButtonConfigurationList::Activate(int iIndex)
    {
        Glacier::Action::instance->DisableInputTimer(0.3f);
        m_iActivatedItem = iIndex;
        Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->OpenWindow(
            m_sWindow.c_str(), true, false);
    }

    void ZButtonConfigurationList::FocusChanged(int iIndex)
    {
        m_iFocus = iIndex;
    }

    void ZButtonConfigurationList::Begin()
    {
        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!m_bSnapshotValid)
        {
            for (int i = 0; i < NUM_OF_BINDINGS; ++i)
                pGameData->m_LevelLinking.GetControlBinding(
                    i, m_aBindings[i].iDevice, m_aBindings[i].iControl);
            m_bSnapshotValid = true;
        }

        for (int i = 0; i < NUM_OF_BINDINGS; ++i)
        {
            m_asKeyNames[i].clear();
            const char* pszName = Glacier::Action::instance->GetSystemKeyName(g_aControlBindingDescriptors[i].apszActions[0], true);
            if (pszName && !*pszName)
                pszName = Glacier::Action::instance->GetKeyName(g_aControlBindingDescriptors[i].apszActions[0]);

            char szName[128];
            Glacier::zstring::CStrToUTF8(szName, pszName, sizeof(szName));
            m_asKeyNames[i] = szName;
        }
    }

    int ZButtonConfigurationList::GetNumOfItems()
    {
        return NUM_OF_BINDINGS;
    }

    void ZButtonConfigurationList::SetWindow(Glacier::zstring sWindow)
    {
        m_sWindow = sWindow;
    }

    void ZButtonConfigurationList::Close()
    {
        if (m_bSkipClose)
        {
            m_bSkipClose = false;
            return;
        }

        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (m_bCancel)
            pGameData->m_LevelLinking.ResetControlBindings(false);
        else if (m_bResetToDefault)
            pGameData->m_LevelLinking.ResetControlBindings(true);
        else
        {
            for (int i = 0; i < NUM_OF_BINDINGS; ++i)
            {
                if (m_aBindings[i].iControl != -1)
                    pGameData->m_LevelLinking.SetControlBinding(
                        i, m_aBindings[i].iDevice, m_aBindings[i].iControl, true);
            }
            if (pGameData->m_OSD)
                pGameData->m_OSD->m_bRefreshActionPrompts = true;
        }

        m_bCancel = false;
        m_bResetToDefault = false;
        m_bSnapshotValid = false;
        m_iFocus = 0;
    }

    int ZButtonConfigurationList::GetMaxNumOfButtons()
    {
        return 15;
    }

    int ZButtonConfigurationList::GetFocus()
    {
        return m_iFocus;
    }

    void ZButtonConfigurationList::Cancel()
    {
        m_bCancel = true;
    }
}
