#pragma once

#include <Glacier/ReGlacier.h>
#include <cstdint>

namespace Hitman
{
    class ZGui
    {
    public:
        void Disable(bool bKeepSecondaryActionMenu); // PC 0x671560
        void Enable();                               // PC 0x671580

        RE_ADD_PADDING(0x2D);
        bool m_bScopeMode;                         //0x2D, cleared when scope/binocular exits
        RE_ADD_PADDING(0x1F);
        bool m_bDisabled;                            //0x4D
        bool m_bCameraModeTransition;                //0x4E
        RE_ADD_PADDING(0x11);
        float m_fEnableTime;                         //0x60
    };
    RE_VERIFY_OFFSET(ZGui, m_bScopeMode, 0x2D);
    RE_VERIFY_OFFSET(ZGui, m_bDisabled, 0x4D);
    RE_VERIFY_OFFSET(ZGui, m_bCameraModeTransition, 0x4E);
    RE_VERIFY_OFFSET(ZGui, m_fEnableTime, 0x60);
}
