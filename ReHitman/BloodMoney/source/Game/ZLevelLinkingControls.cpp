#include <BloodMoney/Game/ControlBindingDescriptors.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Data/ZEngineDataBase.h>

namespace Hitman
{

    void ZLevelLinking::SetControlBinding(int iIndex, int iDevice, int iControl, bool bSave)
    {
        const auto& descriptor = g_aControlBindingDescriptors[iIndex];
        Glacier::Action::ZHandle primary(descriptor.apszActions[0]);
        primary.Override(&iDevice, &iControl);

        if (bSave)
        {
            auto& binding = m_sProfile.m_aBindings[iIndex];
            binding.iDevice = iDevice;
            binding.iControl = iControl;
            auto* pGlobalCom = Glacier::ZEngineDataBase::GetGlobalCom();
            m_pCom = pGlobalCom;
            const auto* pProfile = static_cast<const char*>(static_cast<const void*>(&m_sProfile));
            // PC passes 24208 bytes and 1 (CCOM_TYPE_CHAR), not an integer element count.
            pGlobalCom->SetVal("dataProfile", pProfile, 24208, static_cast<Glacier::CCOMType>(true));
        }

        for (int i = 1; i < NUM_OF_CONTROL_BINDING_ACTIONS; ++i)
        {
            if (!*descriptor.apszActions[i])
                break;
            Glacier::Action::ZHandle alias(descriptor.apszActions[i]);
            alias.Override(&iDevice, &iControl);
        }
    }

    // PC 0x6B13E0, also inlined by startup Initialize at 0x6B1AC0.
    void ZLevelLinking::ApplyControlBindings()
    {
        for (int i = 0; i < NUM_OF_CONTROL_BINDINGS; ++i)
        {
            const auto& binding = m_sProfile.m_aBindings[i];
            if (binding.iControl != -1)
                SetControlBinding(i, binding.iDevice, binding.iControl, true);
        }
    }

    void ZLevelLinking::ResetControlBindings(bool bResetToDefault)
    {
        Glacier::Action::instance->RevertToDefault();
        for (int i = 0; i < NUM_OF_CONTROL_BINDINGS; ++i)
        {
            auto& binding = m_sProfile.m_aBindings[i];
            if (bResetToDefault)
            {
                binding.iControl = -1;
                binding.iDevice = -1;
            }
            else if (binding.iControl != -1)
                SetControlBinding(i, binding.iDevice, binding.iControl, true);
        }

        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (pGameData->m_OSD)
            pGameData->m_OSD->m_bRefreshActionPrompts = true;
    }
}
