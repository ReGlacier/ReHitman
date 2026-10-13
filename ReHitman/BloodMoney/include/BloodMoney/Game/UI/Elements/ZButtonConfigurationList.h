#pragma once

#include <BloodMoney/Game/ControlBindingDescriptors.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIDataInterfaces.h>

namespace Hitman
{
    class ZButtonConfigurationList : public Glacier::ZListDataInterface
    {
    public:
        static constexpr int NUM_OF_BINDINGS = NUM_OF_CONTROL_BINDINGS;

        struct SBinding
        {
            int iDevice;
            int iControl;
        };

        ZButtonConfigurationList();
        ~ZButtonConfigurationList() override;

        void GetCellText(int iIndex, int iColumn, Glacier::zstring& rText) override;
        void Activate(int iIndex) override;
        void FocusChanged(int iIndex) override;
        void Begin() override;
        int GetNumOfItems() override;
        void SetWindow(Glacier::zstring sWindow) override;
        void Close() override;
        int GetMaxNumOfButtons() override;
        int GetFocus() override;
        void Cancel() override;

        Glacier::zstring m_asKeyNames[NUM_OF_BINDINGS]; // +0x004
        SBinding m_aBindings[NUM_OF_BINDINGS]; // +0x184
        Glacier::zstring m_sWindow; // +0x284
        bool m_bSnapshotValid; // +0x290
        bool m_bSkipClose; // +0x291
        bool m_bResetToDefault; // +0x292
        bool m_bCancel; // +0x293
        int m_iActivatedItem; // +0x294
        int m_iFocus; // +0x298
    };

    RE_VERIFY_SIZE(ZButtonConfigurationList::SBinding, 0x08);
    RE_VERIFY_OFFSET(ZButtonConfigurationList::SBinding, iDevice, 0x00);
    RE_VERIFY_OFFSET(ZButtonConfigurationList::SBinding, iControl, 0x04);
    RE_VERIFY_SIZE(ZButtonConfigurationList, 0x29C);
    RE_VERIFY_OFFSET(ZButtonConfigurationList, m_asKeyNames, 0x004);
    RE_VERIFY_OFFSET(ZButtonConfigurationList, m_aBindings, 0x184);
    RE_VERIFY_OFFSET(ZButtonConfigurationList, m_sWindow, 0x284);
    RE_VERIFY_OFFSET(ZButtonConfigurationList, m_bSnapshotValid, 0x290);
    RE_VERIFY_OFFSET(ZButtonConfigurationList, m_bSkipClose, 0x291);
    RE_VERIFY_OFFSET(ZButtonConfigurationList, m_bResetToDefault, 0x292);
    RE_VERIFY_OFFSET(ZButtonConfigurationList, m_bCancel, 0x293);
    RE_VERIFY_OFFSET(ZButtonConfigurationList, m_iActivatedItem, 0x294);
    RE_VERIFY_OFFSET(ZButtonConfigurationList, m_iFocus, 0x298);
}
