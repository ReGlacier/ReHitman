#include <BloodMoney/Game/ControlBindingDescriptors.h>

namespace Hitman
{
    // PC 0x817F50: 32 descriptors, five action names followed by a conflict category.
    const SControlBindingDescriptor g_aControlBindingDescriptors[NUM_OF_CONTROL_BINDINGS] =
    {
        {{"MoveLeft", "", "", "", ""}, "ingame"},
        {{"MoveRight", "", "", "", ""}, "ingame"},
        {{"MoveUp", "", "", "", ""}, "ingame"},
        {{"MoveDown", "", "", "", ""}, "ingame"},
        {{"Run", "", "", "", ""}, "ingame"},
        {{"ReloadWeapon", "", "", "", ""}, "ingame"},
        {{"FireWeapon", "", "", "", ""}, "ingame"},
        {{"FireWeapon2b", "FireWeapon2", "", "", ""}, "ingame"},
        {{"CycleCCs", "", "", "", ""}, "ingame"},
        {{"CyclePistols", "", "", "", ""}, "ingame"},
        {{"CycleSmgs", "", "", "", ""}, "ingame"},
        {{"CycleAssaultRifles", "", "", "", ""}, "ingame"},
        {{"CycleSnipers", "", "", "", ""}, "ingame"},
        {{"CycleBinoculars", "", "", "", ""}, "ingame"},
        {{"CycleCoins", "", "", "", ""}, "ingame"},
        {{"CrouchSneak", "", "", "", ""}, "ingame"},
        {{"DropItem", "ThrowItem", "", "", ""}, "ingame"},
        {{"ToggleCamera", "", "", "", ""}, "ingame"},
        {{"CameraZoomIn", "", "", "", ""}, "ingame"},
        {{"CameraZoomOut", "", "", "", ""}, "ingame"},
        {{"InventoryMenuOpen", "InventoryMenuClose", "Holster", "", ""}, "ingame"},
        {{"PickupFast", "PickupMenuOpen", "PickupMenuClose", "", ""}, "ingame"},
        {{"ActionMenuFast", "ActionMenuOpen", "ActionMenuClose", "ContainerMenuClose", "UseAction"}, "ingame"},
        {{"IngameMenu", "", "", "", ""}, "ingame"},
        {{"Briefing", "", "", "", ""}, "ingame"},
        {{"Map", "", "", "", ""}, "ingame"},
        {{"ZW_DOWN", "MenuDown", "StatOut", "", ""}, "menu"},
        {{"ZW_UP", "MenuUp", "StatIn", "", ""}, "menu"},
        {{"ZW_LEFT", "MenuLeft", "MapNext", "", ""}, "menu"},
        {{"ZW_RIGHT", "MenuRight", "MapPrev", "", ""}, "menu"},
        {{"ZW_CANCEL", "Back", "CancelExit", "", ""}, ""},
        {{"ZW_SELECT", "Enter", "StatContinue", "MapSelect", "Accept"}, "menu"}
    };
}
