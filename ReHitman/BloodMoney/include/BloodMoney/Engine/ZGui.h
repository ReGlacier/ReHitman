#pragma once

#include <Glacier/ReGlacier.h>
#include <cstdint>

namespace Hitman
{
    class ZHM3InventoryMenu;
    class ZGui
    {
    public:
        void Disable(bool bKeepSecondaryActionMenu); // PC 0x671560
        void Enable();                               // PC 0x671580
                bool IsLadderTogglePressed() const { return (m_ActionButtons & 0x08u) != 0; }

        RE_ADD_PADDING(0x2D);
        bool m_bScopeMode;                         //0x2D, cleared when scope/binocular exits
        RE_ADD_PADDING(0x1F);
        bool m_bDisabled;                            //0x4D
        bool m_bCameraModeTransition;                //0x4E
        bool m_bMapDisabled;                         //0x4F, PC Hideout::Init
        uint8_t m_ActionButtons;                     //0x50, ladder toggle is bit 3
        RE_ADD_PADDING(0x0B);
        ZHM3InventoryMenu* m_pInventoryMenu;          //0x5C
        float m_fEnableTime;                         //0x60
    };
    RE_VERIFY_OFFSET(ZGui, m_bScopeMode, 0x2D);
    RE_VERIFY_OFFSET(ZGui, m_bDisabled, 0x4D);
    RE_VERIFY_OFFSET(ZGui, m_bCameraModeTransition, 0x4E);
    RE_VERIFY_OFFSET(ZGui, m_bMapDisabled, 0x4F);
    RE_VERIFY_OFFSET(ZGui, m_ActionButtons, 0x50);
        RE_VERIFY_OFFSET(ZGui, m_pInventoryMenu, 0x5C);
            RE_VERIFY_OFFSET(ZGui, m_fEnableTime, 0x60);
}
