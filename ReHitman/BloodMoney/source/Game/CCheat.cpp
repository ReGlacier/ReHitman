#include <BloodMoney/Game/CCheat.h>

#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/CTelePortList.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/STLport.h>
#include <Glacier/ZSTL/StringUtils.h>

#include <cstring>

namespace Hitman
{
    using namespace Glacier;

    void CCheat::GiveAll()
    {
        auto* player = static_cast<ZHM3GameData*>(g_pGameData)->m_Hitman3;
        if (player)
        {
            const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg(
                "MSG_GIVEALLITEMS", 0, __FILE__, __LINE__);
            player->SendCommand(message, nullptr, nullptr);
        }
        int32_t osdRef = 0;
        g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rOSD", &osdRef);
        if (auto* osd = ZGEOM::RefToPtr(osdRef))
        {
            const auto message = g_pSysInterface->m_pEngineData->RegisterZMsg(
                "MSG_GIVEALLITEMS", 0, __FILE__, __LINE__);
            osd->SendCommand(message, nullptr, nullptr);
        }
    }

    void CCheat::GiveSome()
    {
        int32_t weaponsRef = 0;
        g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("WeaponsGroup", &weaponsRef);
        auto* weapons = static_cast<ZGROUP*>(ZGEOM::RefToPtr(weaponsRef));
        if (weapons)
        {
            AddItemToPlayerInventoryByName(weapons, "spas");
            AddItemToPlayerInventoryByName(weapons, "mp9");
            AddItemToPlayerInventoryByName(weapons, "cue");
            AddItemToPlayerInventoryByName(weapons, "wa2000");
        }
    }

    int CCheat::AddItemToPlayerInventoryByName(ZGROUP* group, const char* itemName)
    {
        int matches = 0;
        for (auto* base = group->BaseGeom(); base; group->RecurGetNext(&base))
        {
            auto* geom = base->GetGeom();
            const bool isTemplate = geom
                ? geom_cast<ZItemTemplate>(geom) != nullptr
                : base->IsDerivedFromStdObj(ZItemTemplate::m_Id);
            if (isTemplate)
            {
                const char* name = base->Name();
                if (cstrcmp(name ? name : "<NONAME>", itemName))
                {
                    AddGeomToInventory(base->GetGeom());
                    ++matches;
                }
            }
        }
        return matches;
    }

    void CCheat::AddGeomToInventory(ZGEOM* itemTemplate)
    {
        AddGeomToInventory(static_cast<ZHM3GameData*>(g_pGameData)->m_Hitman3, itemTemplate);
    }

    void CCheat::AddGeomToInventory(ZGEOM* player, ZGEOM* itemTemplate)
    {
        if (!player)
            return;
        REFTAB* inventory = nullptr;
        const auto getInventory = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "MSG_GETINVENTORYLIST2", 0, __FILE__, __LINE__);
        player->SendCommand(player, getInventory, &inventory);
        if (!inventory)
            return;

        RefRun run;
        inventory->RunInitNxtRef(&run);
        // PC 0x65BA05 loads the cursor for its validity test; 0x65BA11 pushes
        // RunNxtRef's returned REF in EAX for the cdecl ZGEOM::RefToPtr call.
        for (ZREF ref = inventory->RunNxtRef(&run); run; ref = inventory->RunNxtRef(&run))
        {
            auto* item = geom_cast<ZItem>(ZGEOM::RefToPtr(ref));
            if (item && item->GetItemTemplate() == itemTemplate)
                return;
        }

        const auto addItem = g_pSysInterface->m_pEngineData->RegisterZMsg(
            "MSG_ADDITEMTOINVENTORY", 0, __FILE__, __LINE__);
        player->SendCommand(player, addItem, reinterpret_cast<void*>(itemTemplate->GetRef()));
    }

    void CCheat::GiveItem(ZREF item)
    {
        AddGeomToInventory(ZGEOM::RefToPtr(item));
    }

    void CCheat::GiveItem(ZGROUP* weapons, std::string_view itemName)
    {
        stlp::vector<char> name(itemName.size() + 1, '\0');
        if (!itemName.empty())
            std::memcpy(&name[0], itemName.data(), itemName.size());
        AddItemToPlayerInventoryByName(weapons, &name[0]);
    }

    void CCheat::GiveItem(CInventory* inventory, std::string_view itemName, unsigned int count)
    {
        stlp::vector<char> name(itemName.size() + 1, '\0');
        if (!itemName.empty())
            std::memcpy(&name[0], itemName.data(), itemName.size());
        for (unsigned int i = 0; i < count; ++i)
            inventory->GiveItem(&name[0]);
    }

    void CCheat::CompleteLevel()
    {
        int32_t windowsRef = 0;
        g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rWindows", &windowsRef);
        if (auto* windows = static_cast<ZWINDOWS*>(ZGEOM::RefToPtr(windowsRef)))
            windows->PopWindow();
        auto* game = static_cast<ZHM3GameData*>(g_pGameData);
        if (auto* level = game->m_LevelControl)
        {
            for (int objective = 1; objective < 9; ++objective)
            {
                if (game->m_BriefingControl.ObjectiveExists(objective, false)
                    && !game->m_BriefingControl.IsObjectiveCompleted(objective))
                    level->CompleteObjective(objective, true);
            }
            level->MissionCompleted();
        }
    }

    void CCheat::Teleport()
    {
        int32_t teleportRef = 0;
        g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rTeleportList", &teleportRef);
        ZASSERT(ZEventBuffer::m_Instance);
        if (auto* teleport = static_cast<CTelePortList*>(ZEventBase::RefToPtr(teleportRef)))
            teleport->TeleportToPointAtIndex(1);
    }

    void CCheat::BeamHere()
    {
        auto* camera = static_cast<ZCAMERA*>(ZGEOM::RefToPtr(g_pSysInterface->WindowFirst->GetCamera(0)));
        auto* player = static_cast<ZHM3GameData*>(g_pGameData)->m_Hitman3;
        if (!camera || !player)
            return;

        SScreenSelect selection{};
        if (!camera->GetScreenSelect(&selection, false, 39, 0.0f))
            return;
        ZVector3 boxPosition = selection.p0;
        boxPosition.y += 120.0f;
        ZMat3x3 matrix;
        mreset(matrix);
        char collisionBuffer[0x18000];
        auto* collision = ZCollisionBase::s_pCollisionBase;
        auto* box = collision->LockCollisionBox(collisionBuffer, sizeof(collisionBuffer));
        ZMat3x3 playerMatrix;
        ZVector3 playerPosition;
        ZVector3 playerSize;
        player->GetCenterSphere(playerMatrix, playerPosition, playerSize);
        const ZVector3 dimensions(playerSize.x + 15.0f, playerSize.y + 30.0f, playerSize.z + 15.0f);
        box->SetBox(matrix, boxPosition, dimensions);
        box->GetStrips(0x20);
        const bool blocked = box->CheckBoxCollision(matrix, boxPosition, playerSize);
        collision->UnlockCollisionBox(box);
        if (!blocked)
            player->MoveToMatPos(matrix, selection.p0);
    }

    void CCheat::TestCloth()
    {
        if (auto* level = static_cast<ZHM3GameData*>(g_pGameData)->m_LevelControl)
            level->TestCloth();
    }
}
