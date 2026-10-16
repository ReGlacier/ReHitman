#pragma once

#include <cstdint>
#include <Glacier/ReGlacier.h>

namespace Hitman
{
    // Nonpolymorphic secondary base at ZGui +0x10 (PC RTTI 0x7D0118).
    class ZGuiInputControl
    {
    public:
        ZGuiInputControl(); // PC 0x65C6F0
        ~ZGuiInputControl() = default; // PC 0x4715C0, empty

        void UpdateHolsterScope();       // PC 0x65C710
        void UpdateCommonActions();      // PC 0x65C730
        void UpdateBackSkip();           // PC 0x65C790
        void UpdateMapAndSanityCheck();   // PC 0x65C7B0
        int GetSingleUserInput() const;   // PC 0x65C7D0
        int GetCycleCategory() const;     // PC 0x65C830
        void UpdateMenusClosedActions(); // PC 0x65C8C0
        void UpdateMenusOpenActions();   // PC 0x65C9D0, tail 0x65C730
        bool HolsterScope() const { return m_bHolsterScopeRequested; }
        void ResetHolsterScope() { m_bHolsterScopeRequested = false; }
        void SkipNextIngameMenu() { m_bSkipNextIngameMenu = true; }

        bool m_bHolster;             // +0x00
        bool m_bInventoryMenuOpen;   // +0x01
        bool m_bPickupFast;          // +0x02
        bool m_bPickupMenuOpen;      // +0x03
        bool m_bActionMenuFast;      // +0x04
        bool m_bActionMenuOpen;      // +0x05
        bool m_bCycleInventory;      // +0x06
        bool m_bPauseNoOSD;          // +0x07
        bool m_bCheatsMenu;          // +0x08
        bool m_bMenuRight;           // +0x09
        bool m_bMenuLeft;            // +0x0A
        bool m_bMenuUp;              // +0x0B
        bool m_bMenuDown;            // +0x0C
        bool m_bInventoryMenuClose;  // +0x0D
        bool m_bPickupMenuClose;     // +0x0E
        bool m_bActionMenuClose;     // +0x0F
        RE_ADD_PADDING(1);
        bool m_bSkipDialog;          // +0x11
        bool m_bAccept;              // +0x12
        bool m_bEnter;               // +0x13
        bool m_bMouseClick;          // +0x14
        bool m_bContainerMenuClose;  // +0x15
        bool m_bMapOpen;             // +0x16
        bool m_bIngameMenu;          // +0x17
        bool m_bBriefing;            // +0x18
        bool m_bMapClose;            // +0x19
        RE_ADD_PADDING(1);
        bool m_bIMOSanityCheck;      // +0x1B
        bool m_bSkipNextIngameMenu;  // +0x1C
        bool m_bHolsterScopeRequested; // +0x1D, ScopeHolster input request
    };
    RE_VERIFY_SIZE(ZGuiInputControl, 0x1E);
    RE_VERIFY_OFFSET(ZGuiInputControl, m_bInventoryMenuClose, 0x0D);
    RE_VERIFY_OFFSET(ZGuiInputControl, m_bContainerMenuClose, 0x15);
    RE_VERIFY_OFFSET(ZGuiInputControl, m_bSkipNextIngameMenu, 0x1C);
    RE_VERIFY_OFFSET(ZGuiInputControl, m_bHolsterScopeRequested, 0x1D);
}
