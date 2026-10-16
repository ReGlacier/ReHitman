#pragma once

#include <Glacier/GlacierFWD.h>

#include <string_view>

namespace Hitman {
    class CInventory;
    class CCheat
    {
    public:
        static void GiveItem(Glacier::ZREF rItem);
        static void GiveItem(Glacier::ZGROUP* pWeaponsGroup, std::string_view sItemName);
        static void GiveItem(CInventory* pInventory, std::string_view sItemName, unsigned int iCount = 1);
        static void GiveSome();
        static void GiveAll();
        static void CompleteLevel();
        static void Teleport();
        static void BeamHere();
        static void TestCloth();
        static void AddGeomToInventory(Glacier::ZGEOM* itemTemplate);
        static void AddGeomToInventory(Glacier::ZGEOM* player, Glacier::ZGEOM* itemTemplate);
        static int AddItemToPlayerInventoryByName(Glacier::ZGROUP* group, const char* itemName);
    };
}