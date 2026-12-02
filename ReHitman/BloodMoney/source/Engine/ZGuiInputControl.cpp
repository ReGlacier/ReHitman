#include <BloodMoney/Engine/ZGuiInputControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Action/ZActionManager.h>

namespace Hitman
{
    namespace
    {
        // PC 0x7474E0: 0x803E50 -> 0x79EAD0.
        Glacier::Action::ZStaticBinds GuiInputBindings(
            "HMControl={"
            "CycleInventory=tap(kb,i);"
            "Holster=fasttap(ms,right);"
            "IMOSanitycheck=tap(ms,right);"
            "InventoryMenuOpen=holddown(ms,right);"
            "InventoryMenuClose=release(ms,right);"
            "MenuRight=tap(kb,right);"
            "MenuLeft=tap(kb,left);"
            "MenuUp=|tap(ms,wheelup) tap(kb,up);"
            "MenuDown=|tap(ms,wheeldown) tap(kb,down);"
            "Stick1h=ana(gc,leftx);"
            "Stick1v=ana(gc,lefty);"
            "PickupFast=fasttap(kb,spc);"
            "PickupMenuOpen=holddown(kb,spc);"
            "PickupMenuClose=release(kb,spc);"
            "ActionMenuFast=fasttap(kb,e);"
            "ActionMenuOpen=holddown(kb,e);"
            "ActionMenuClose=release(kb,e);"
            "IngameMenu=fasttap(kb,esc);"
            "PauseNoOSD=fasttap(kb,8);"
            "CheatsMenu=fasttap(kb,c);"
            "CheatsMenuGC=seq(tap(gc,left1),tap(gc,right1),tap(gc,right2));"
            "Briefing=tap(kb,b);"
            "Map=tap(kb,m);"
            "Back=tap(kb,esc);"
            "Accept=tap(kb,e);"
            "Enter=tap(kb,return);"
            "MouseClick=tap(ms,left);"
            "ContainerMenuClose=release(kb,e);"
            "CycleCCs=tap(kb,1);"
            "CyclePistols=tap(kb,2);"
            "CycleSmgs=tap(kb,3);"
            "CycleAssaultRifles=tap(kb,4);"
            "CycleSnipers=tap(kb,5);"
            "CycleBinoculars=tap(kb,6);"
            "CycleCoins=tap(kb,7);"
            "ScopeHolster=release(ms,right);"
            "};");

        // PC static handle constructors 0x747500..0x747960.
        Glacier::Action::ZHandle CycleInventory("CycleInventory");
        Glacier::Action::ZHandle Holster("Holster");
        Glacier::Action::ZHandle IMOSanityCheck("IMOSanitycheck");
        Glacier::Action::ZHandle InventoryMenuOpen("InventoryMenuOpen");
        Glacier::Action::ZHandle InventoryMenuClose("InventoryMenuClose");
        Glacier::Action::ZHandle MenuRight("MenuRight");
        Glacier::Action::ZHandle MenuLeft("MenuLeft");
        Glacier::Action::ZHandle MenuUp("MenuUp");
        Glacier::Action::ZHandle MenuDown("MenuDown");
        Glacier::Action::ZHandle PickupFast("PickupFast");
        Glacier::Action::ZHandle PickupMenuOpen("PickupMenuOpen");
        Glacier::Action::ZHandle PickupMenuClose("PickupMenuClose");
        Glacier::Action::ZHandle ActionMenuFast("ActionMenuFast");
        Glacier::Action::ZHandle ActionMenuOpen("ActionMenuOpen");
        Glacier::Action::ZHandle ActionMenuClose("ActionMenuClose");
        Glacier::Action::ZHandle IngameMenu("IngameMenu");
        Glacier::Action::ZHandle PauseNoOSD("PauseNoOSD");
        Glacier::Action::ZHandle Briefing("Briefing");
        Glacier::Action::ZHandle Map("Map");
        Glacier::Action::ZHandle Back("Back");
        Glacier::Action::ZHandle Accept("Accept");
        Glacier::Action::ZHandle Enter("Enter");
        Glacier::Action::ZHandle CheatsMenu("CheatsMenu");
        Glacier::Action::ZHandle CheatsMenuGC("CheatsMenuGC");
        Glacier::Action::ZHandle MouseClick("MouseClick");
        Glacier::Action::ZHandle ContainerMenuClose("ContainerMenuClose");
        Glacier::Action::ZHandle ScopeHolster("ScopeHolster");
        Glacier::Action::ZHandle CycleCCs("CycleCCs");
        Glacier::Action::ZHandle CyclePistols("CyclePistols");
        Glacier::Action::ZHandle CycleSmgs("CycleSmgs");
        Glacier::Action::ZHandle CycleAssaultRifles("CycleAssaultRifles");
        Glacier::Action::ZHandle CycleSnipers("CycleSnipers");
        Glacier::Action::ZHandle CycleBinoculars("CycleBinoculars");
        Glacier::Action::ZHandle CycleCoins("CycleCoins");
    }

    ZGuiInputControl::ZGuiInputControl()
        : m_bSkipNextIngameMenu(false), m_bHolsterScopeRequested(false)
    {
        Glacier::Action::instance->DisableInputTimer(0.3f);
    }

    void ZGuiInputControl::UpdateHolsterScope()
    {
        m_bHolsterScopeRequested = ScopeHolster.Digital();
    }

    void ZGuiInputControl::UpdateCommonActions()
    {
        m_bIngameMenu = IngameMenu.Digital() && !m_bSkipNextIngameMenu;
        m_bMapOpen = Map.Digital();
        m_bBriefing = Briefing.Digital();
        m_bMapClose = Back.Digital();
        m_bSkipNextIngameMenu = false;
    }

    void ZGuiInputControl::UpdateBackSkip()
    {
        m_bMapClose = Back.Digital();
        m_bSkipDialog = m_bMapClose;
    }

    void ZGuiInputControl::UpdateMapAndSanityCheck()
    {
        m_bMapOpen = Map.Digital();
        m_bIMOSanityCheck = IMOSanityCheck.Digital();
    }

    int ZGuiInputControl::GetSingleUserInput() const
    {
        if (m_bMenuRight) return 4;
        if (m_bMenuLeft) return 3;
        if (m_bMenuUp) return 1;
        if (m_bMenuDown) return 2;
        if (m_bSkipDialog) return 5;
        if (m_bAccept || m_bEnter) return 6;
        return m_bMouseClick ? 8 : 0;
    }

    int ZGuiInputControl::GetCycleCategory() const
    {
        if (CycleCCs.Digital()) return 0;
        if (CyclePistols.Digital()) return 1;
        if (CycleSmgs.Digital()) return 2;
        if (CycleAssaultRifles.Digital()) return 3;
        if (CycleSnipers.Digital()) return 4;
        if (CycleBinoculars.Digital()) return 5;
        return CycleCoins.Digital() ? 6 : 7;
    }

    void ZGuiInputControl::UpdateMenusClosedActions()
    {
        ZHitman3* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        const bool humanShield = hitman && hitman->m_pHumanShieldTarget;
        m_bCycleInventory = !humanShield && CycleInventory.Digital();
        m_bInventoryMenuOpen = !humanShield && InventoryMenuOpen.Digital();
        m_bPickupFast = !humanShield && PickupFast.Digital();
        m_bPickupMenuOpen = !humanShield && PickupMenuOpen.Digital();
        m_bHolster = !humanShield && Holster.Digital();
        m_bActionMenuFast = ActionMenuFast.Digital();
        m_bActionMenuOpen = ActionMenuOpen.Digital();
        m_bCheatsMenu = CheatsMenu.Digital() || CheatsMenuGC.Digital();
        UpdateCommonActions();
    }

    void ZGuiInputControl::UpdateMenusOpenActions()
    {
        m_bPickupMenuClose = PickupMenuClose.Digital();
        m_bActionMenuClose = ActionMenuClose.Digital();
        m_bContainerMenuClose = ContainerMenuClose.Digital();
        m_bInventoryMenuClose = InventoryMenuClose.Digital();
        m_bMenuRight = MenuRight.Digital();
        m_bMenuLeft = MenuLeft.Digital();
        m_bMenuUp = MenuUp.Digital();
        m_bMenuDown = MenuDown.Digital();
        m_bAccept = Accept.Digital();
        m_bEnter = Enter.Digital();
        m_bMouseClick = MouseClick.Digital();
        m_bPickupFast = PickupFast.Digital();
        UpdateCommonActions();
    }
}
