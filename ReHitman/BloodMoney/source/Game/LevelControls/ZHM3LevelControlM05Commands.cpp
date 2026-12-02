#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM05.h>
#include <BloodMoney/Game/Actions/ZHitmanFactoryNativeActions.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    namespace
    {
        Glacier::ZMSGID Message(const char* name)
        { return Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__); }
    }
    void ZHitman3::StartActionPourFluidOnDevice(Glacier::ZItem* item, Glacier::ZGEOM* device)
    {
        // PC 0x6032B0, including the two queued hand actions.
        if (CurrentLnkActionId()) return;
        if (GetRHandItem() != item)
        {
            if (!EmptyRHand(false)) return;
            AddAction(8, item->GetRef());
        }
        auto* action = static_cast<ZHitmanActionPourFluidOverDevice*>(CreateLnkAction(0x1000002E));
        ZASSERT(action);
        action->m_pAnimation = m_pPourFluidOnDevice;
        action->m_pDevice = item;
        action->m_pTarget = device;
        RunLnkAction(action);
        AddAction(6, 0);
    }
    void ZHitman3::StartActionKnockOnDoor(Glacier::Animation::Header* animation, Glacier::ZGEOM* door)
    {
        // VERIFIED WITH PC AT 0x5F2DC0
        auto* action = static_cast<ZHitmanActionKnockOnDoor*>(CreateLnkAction(0x10000043));
        ZASSERT(action);
        action->m_pAnimation = animation;
        action->m_pTarget = door;
        RunLnkAction(action);
    }
    int ZHM3LevelControlM05::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        // PC 0x6BF780. The base result is intentionally discarded.
        ZHM3LevelControl::Command(command, data);
        if (command == m_msgAddDeadBodyFound)
        {
            if (++m_iBodiesFound > m_iAllowedBodiesFound) GetMoreGuards();
        }
        else if (command == m_msgAddSuspiciousGuard)
        {
            if (++m_iSuspiciousGuards > m_iAllowedSuspiciousGuards) GetMoreGuards();
        }
        else if (command == m_msgAddThreateningGuard)
        {
            if (++m_iThreateningGuards > m_iAllowedThreateningGuards) GetMoreGuards();
        }
        else if (command == m_msgSubSuspiciousGuard)
        {
            if (--m_iSuspiciousGuards < 0) m_iSuspiciousGuards = 0;
        }
        else if (command == m_msgSubThreateningGuard)
        {
            if (--m_iThreateningGuards < 0) m_iThreateningGuards = 0;
        }
        else if (command == m_msgImmediateBackup) GetMoreGuards();
        else switch (command)
        {
        case 2238:
            m_pMusicController->EventMusic(23, 2);
            m_bBurnWife = true;
            m_fTimeBurnWife = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs + 22528) * 0.0009765625f;
            m_fTimeSmokeWife = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs + 33792) * 0.0009765625f;
            break;
        case 2240: m_bBurnWife = false; break;
        case 2239:
            if (m_bSwapWifeModel)
            {
                m_bWifeBurned = true;
                auto* wife = Glacier::ZGEOM::RefToPtr(m_rWitnessWife);
                m_bSwapWifeModel = false;
                auto* model = Glacier::ZGEOM::RefToPtr(m_rWifeBurnedModel);
                static_cast<Glacier::ZLNKOBJ*>(wife)->ChangeMesh(static_cast<Glacier::ZGROUP*>(model));
            }
            break;
        case 2241:
            if (m_rBBQ)
            {
                ZASSERT(m_pBaseGeom);
                m_pBaseGeom->SendCommandRecursive(m_rBBQ, Message("Activate"), nullptr);
            }
            break;
        case 2248: OpenGarage(); break;
        case 2249: CloseGarage(); break;
        case 2242:
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(m_rAirgun);
            const auto addItem = Message("MSG_ADDITEMTOINVENTORY");
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            auto* weapon = geom && (geom->GetObjectId() & Glacier::ZItemWeapon::m_Mask) == Glacier::ZItemWeapon::m_Id
                            ? static_cast<Glacier::ZItemWeapon*>(geom) : nullptr;
            if (!weapon) break;
            auto* ammoTemplate = weapon->GetAmmoTemplate();
            if (!ammoTemplate) break;
            // PC calls ammo slot174: replace the count with12, do not add12.
                        if (auto* ammo = hitman->GetInventoryAmmo(ammoTemplate)) ammo->SetNrProjectiles(12);
            else
            {
                auto* created = ammoTemplate->CreateItem(weapon, 'ITEM', false, false);
                static_cast<Glacier::ZItemAmmo*>(created)->SetNrProjectiles(12);
                hitman->SendCommand(addItem, reinterpret_cast<void*>(created->GetRef()), nullptr);
                created->Hide(true);
            }
            break;
        }
        case 2256:
        {
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            auto* refs = static_cast<Glacier::ZREF*>(data);
            auto* item = Glacier::ZGEOM::RefToPtr(refs[0]);
            auto* device = Glacier::ZGEOM::RefToPtr(refs[1]);
            if (hitman && item && device && (item->GetObjectId() & Glacier::ZItem::m_Mask) == Glacier::ZItem::m_Id)
                hitman->StartActionPourFluidOnDevice(static_cast<Glacier::ZItem*>(item), device);
            break;
        }
        case 2255:
        {
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            auto* door = Glacier::ZGEOM::RefToPtr(*static_cast<Glacier::ZREF*>(data));
            if (hitman && door)
                if (auto* animation = hitman->GetAnimHeaderFromHandleName("/_Special/UB_Knock_On_Door"))
                    hitman->StartActionKnockOnDoor(animation, door);
            break;
        }
        }
        return 0;
    }
}
