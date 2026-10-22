#include <BloodMoney/Game/UI/ZHM3InventoryMenu.h>
#include <BloodMoney/Game/UI/ZGUITool.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustomTemplate.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>
#include <cstring>

#ifdef PlaySound
#   undef PlaySound
#endif

namespace Hitman
{
    namespace
    {
        constexpr float TwoPi = 6.2831855f;
        constexpr float HalfPi = 1.5707964f;

        ZHM3GameData& InventoryGame()
        {
            return *static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        }

        float ActualSeconds()
        {
            return static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->m_fActualTime.secs) / 1024.0);
        }

        float ElapsedSeconds(float start)
        {
            const auto ticks = static_cast<int64_t>(static_cast<double>(start) * 1024.0);
            const auto elapsed = static_cast<int32_t>(
                static_cast<uint32_t>(Glacier::g_pSysInterface->m_fActualTime.secs) - static_cast<uint32_t>(ticks));
            return static_cast<float>(static_cast<double>(elapsed) / 1024.0);
        }

        void PlayInventorySound(int sound)
        {
            auto& owner = InventoryGame().GetAudioOSDInterface();
            owner.SetEnsureOneChannel(false);
            owner.PlaySound(sound);
            owner.SetEnsureOneChannel(true);
        }

        bool HasWeaponInfo(EHM3ItemType type)
        {
            // PC 0x650F90 classifies names, not the inventory-cycle categories.
            const char* name = ZHM3ItemTool::GetHM3ItemName(type);
            return name && (!std::strncmp(name, "Gun_", 4) || !std::strncmp(name, "Custom_", 7) ||
                !std::strncmp(name, "Rifle_", 6) || !std::strncmp(name, "Sniper", 6) ||
                !std::strncmp(name, "SMG_", 4));
        }
    }

    ZHM3InventoryMenu::ZHM3InventoryMenu()
    {
        m_msgGetInventoryListPtr = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "MSG_GETINVENTORYLISTPTR", 0, __FILE__, __LINE__);
        m_lFocusedInventoryEntry = 0;
        m_bSpinning = false;
        m_bInventoryActive = false;
        m_iPendingTurns = 0;
        m_fItemRotationTime = 0.0f;
        m_lRotatingInventoryEntry = 0;
        m_bInitItemView = true;
    }

    Glacier::ZGUIElementLink ZHM3InventoryMenu::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        using namespace Glacier;
        auto& game = InventoryGame();
        auto* system = game.m_pMenuElements->m_pXMLGUISystem;
        system->AddRecieveAllInput(this);
        game.GetAudioOSDInterface().PlaySound(9);
        system->GetSystem()->SetShowMouse(false);
        m_pInventoryParent = parent;
        m_pInventoryResources = resources;
        m_fOpenTime = ActualSeconds();
        m_vInfoOrigin[0] = position[0];
        m_vInfoOrigin[1] = position[1];
        auto* highlight = game.m_pMenuElements->GetColorSet("LightBluegreen");
        ZVector2 textPosition{};
        for (int row = 0; row < 9; ++row)
        {
            if (row == 0)
                textPosition = {position[0] + 84.0f, position[1] + 12.0f};
            else if (row == 1)
                textPosition = {position[0] + 178.0f, position[1] + 12.0f};
            else
            {
                if (row == 2)
                {
                    // The PC creates this at the previous text position; UpdateItemInfo repositions it.
                    m_pDescription = resources->GetTextGroup(textPosition, m_pColorSet, parent,
                        128, FT_TEXT, true, Glacier::ELEFT);
                }
                textPosition = {position[0] + (row < 6 ? 76.0f : 286.0f),
                    position[1] + (row < 6 ? row - 2 : row - 6) * 18.0f + 36.0f};
            }
            m_apInfoValues[row] = resources->GetTextGroup(textPosition, row == 1 ? highlight : m_pColorSet,
                parent, 128, FT_MENU, true, Glacier::ELEFT);
            if (row >= 2)
                m_apInfoLabels[row - 2] = resources->GetTextGroup(textPosition, highlight,
                    parent, 128, FT_MENU, true, Glacier::ELEFT);
        }
        InitInventoryList();
        UpdateItemInfo();
        m_bInventoryActive = true;
        auto& audio = game.GetAudioOSDInterface();
        audio.StopCurrentSound();
        if (auto* sound = audio.PlaySound(9)) sound->SetActive(false);
        return ZNavigator::Setup(position, resources, parent);
    }

    void ZHM3InventoryMenu::Update(bool)
    {
        if (!m_bInventoryActive) return;
        SpinCircle(false);
        UpdateItemView();
    }

    void ZHM3InventoryMenu::Click(Glacier::eZWUserEvents event, int, Glacier::ZXMLGUISystem*)
    {
        if (!m_bInventoryActive) return;
        if (m_fOpenTime != 0.0f &&
            static_cast<int32_t>(static_cast<int64_t>((static_cast<double>(m_fOpenTime) + 0.1) * 1024.0)) <
                Glacier::g_pSysInterface->m_fActualTime.secs)
            m_fOpenTime = 0.0f;
        if (m_fOpenTime != 0.0f) return;
        switch (event)
        {
        case Glacier::eZW_LEFT:
        case Glacier::eZW_MWHEELUP:
            TurnRight(1);
            break;
        case Glacier::eZW_RIGHT:
        case Glacier::eZW_MWHEELDOWN:
            TurnLeft(1);
            break;
        default:
            return;
        }
        UpdateItemInfo();
    }

    void ZHM3InventoryMenu::ReleaseResources(Glacier::ZResourceManager* resources)
    {
        m_bInventoryActive = false;
        InventoryGame().m_pMenuElements->m_pXMLGUISystem->RemoveRecieveAllInput(this);
        CloseInventoryMenu();
        CloseItemView();
        for (int row = 0; row < 9; ++row)
        {
            resources->ReleaseTextGroup(m_apInfoValues[row]);
            m_apInfoValues[row] = nullptr;
            if (row >= 2)
            {
                resources->ReleaseTextGroup(m_apInfoLabels[row - 2]);
                m_apInfoLabels[row - 2] = nullptr;
            }
        }
        resources->ReleaseTextGroup(m_pDescription);
        ZNavigator::ReleaseResources(resources);
    }

    void ZHM3InventoryMenu::InitInventoryList()
    {
        using namespace Glacier;
        auto* hitman = InventoryGame().m_Hitman3;
        if (m_bInitItemView)
        {
            auto* com = g_pSysInterface->m_pEngineData->GetSceneCom();
            int reference = 0;
            com->GetVal("ItemViewGroup", &reference);
            m_pItemViewGroup = static_cast<ZGROUP*>(ZGEOM::RefToPtr(reference));
            reference = 0;
            com->GetVal("ItemViewCamera", &reference);
            m_pItemViewCamera = static_cast<ZCAMERA*>(ZGEOM::RefToPtr(reference));
            if (m_pItemViewCamera) m_pItemViewCamera->DeactivateCam();
        }
        m_lFocusedInventoryEntry = 0;
        m_iPendingTurns = 0;
        m_bSpinning = false;
        m_InventoryEntries.Clear();
        m_fWeaponPriority = 1000.0f;
        m_fToolPriority = 0.0f;
        auto* equipped = hitman->GetRHandItem();
        if (equipped && hitman->m_pDualWeaponsPickupItem) equipped = hitman->m_pDualWeaponsPickupItem;
        bool hasCoin = false;
        bool hasHolster = false;
        bool hasFiberWire = false;
        float fiberWirePriority = 0.0f;
        if (equipped)
        {
            SInventoryEntry entry{};
            entry.m_eItemType = ZHM3ItemTool::GetHM3Type(equipped);
            entry.m_iEntryType = 1;
            entry.m_pItem = equipped;
            m_InventoryEntries.Add(&entry, m_fWeaponPriority--);
            m_eLastItemType = entry.m_eItemType;
            hasCoin = entry.m_eItemType == EHM3ItemType::eHM3ItemCoin;
            hasFiberWire = entry.m_eItemType == EHM3ItemType::eHM3CC_FiberWire_01;
            entry = {};
            entry.m_iEntryType = 2;
            m_InventoryEntries.Add(&entry, m_fWeaponPriority--);
            hasHolster = true;
        }
        auto* leftItem = hitman->GetLHandItem();
        if (hitman->IsCarryingSuitcase(false))
        {
            if (!hasFiberWire) fiberWirePriority = m_fToolPriority++;
            SInventoryEntry entry{};
            entry.m_eItemType = ZHM3ItemTool::GetHM3Type(leftItem);
            entry.m_iEntryType = 3;
            entry.m_pItem = leftItem;
            m_InventoryEntries.Add(&entry, m_fToolPriority++);
        }
        auto& inventory = static_cast<ZHM3Inventory&>(*hitman);
        if (!inventory.IsItemInInventory(ZHM3ItemTool::GetHM3ItemName(m_eLastItemType), true))
        {
            if (m_eLastItemType == EHM3ItemType::eHM3ItemCoin) hasCoin = false;
            else m_eLastItemType = EHM3ItemType::eHM3CC_FiberWire_01;
        }
        if (inventory.m_pInventory)
        {
            RefRun cursor{};
            inventory.m_pInventory->RunInitNxtRef(&cursor);
            for (auto reference = inventory.m_pInventory->RunNxtRef(&cursor); cursor;
                reference = inventory.m_pInventory->RunNxtRef(&cursor))
            {
                auto* geom = ZGEOM::RefToPtr(reference);
                if (!geom || !geom->IsDerivedFrom<ZItem>() || geom == equipped) continue;
                auto* item = static_cast<ZItem*>(geom);
                bool coin = item->IsDerivedFrom<ZHM3Item>() &&
                    static_cast<ZHM3Item*>(item)->GetHM3ItemType() == EHM3ItemType::eHM3ItemCoin;
                if (coin)
                {
                    if (!hasCoin)
                    {
                        hasCoin = true;
                        AddInventoryItem(item, -1.0f);
                    }
                    if (m_bInitItemView && hitman->m_lostBodyState < 10)
                        hitman->m_lostBodyGeoms[hitman->m_lostBodyState++] = item;
                }
                if (item->IsDerivedFrom<ZHM3ItemWeapon>() &&
                    static_cast<ZHM3ItemWeapon*>(item)->GetHM3ItemType() == EHM3ItemType::eHM3CC_FiberWire_01 &&
                    !hasFiberWire)
                    AddInventoryItem(item, fiberWirePriority);
                else if (!coin)
                    AddInventoryItem(item, -1.0f);
                if (!equipped && !hasHolster && ZHM3ItemTool::GetHM3Type(item) != EHM3ItemType::eHM3NoType &&
                    m_eLastItemType == ZHM3ItemTool::GetHM3Type(item))
                {
                    SInventoryEntry entry{};
                    entry.m_iEntryType = 2;
                    m_InventoryEntries.Add(&entry, m_fWeaponPriority--);
                    hasHolster = true;
                }
            }
            if (!hasCoin) RestoreNextCoin();
        }
        const auto focusType = equipped ? ZHM3ItemTool::GetHM3Type(equipped) : m_eLastItemType;
        if (focusType != EHM3ItemType::eHM3NoType)
        {
            for (uint32_t index = 0; index < m_InventoryEntries.Count(); ++index)
            {
                if (m_InventoryEntries.Get(index)->m_eItemType == focusType)
                {
                    m_lFocusedInventoryEntry = index;
                    break;
                }
            }
        }
        else if (equipped)
        {
            for (uint32_t index = 0; index < m_InventoryEntries.Count(); ++index)
            {
                if (m_InventoryEntries.Get(index)->m_iEntryType == 1)
                {
                    m_lFocusedInventoryEntry = index;
                    break;
                }
            }
        }
        InitItemView();
    }

    void ZHM3InventoryMenu::PositionViewItem(SInventoryEntry& entry)
    {
        entry.m_vViewPosition[0] = static_cast<float>(std::cos(static_cast<double>(entry.m_fAngle)) *
            (static_cast<double>(m_fCircleRadius) * 0.60000002));
        entry.m_vViewPosition[1] = 0.0f;
        entry.m_vViewPosition[2] = static_cast<float>(-(std::sin(-static_cast<double>(entry.m_fAngle)) + 1.0) *
            (static_cast<double>(m_fCircleRadius) * 2.0));
        if (!entry.m_pViewItem) return;
        Glacier::ZVector3 center{}, size{};
        ZGUITool::GetCenSize(entry.m_pViewItem, center, size);
        entry.m_vViewPosition[0] -= center.x;
        entry.m_vViewPosition[1] -= center.y;
        entry.m_vViewPosition[2] -= center.z;
    }

    void ZHM3InventoryMenu::InitItemView()
    {
        using namespace Glacier;
        // PC 0x680B50: create independent template instances in the scene's item-view group.
        if (m_pItemViewCamera && m_pItemViewGroup)
        {
            m_fCircleRadius = static_cast<float>(m_InventoryEntries.Count()) * 17.0f + 10.0f;
            ZMat3x3 matrix;
            mrotaxis(matrix, -55.0f, 0.0f, 1.0f, 0.0f);
            auto index = m_lFocusedInventoryEntry;
            for (uint32_t ordinal = 0; ordinal < m_InventoryEntries.Count(); ++ordinal)
            {
                auto& entry = *m_InventoryEntries.Get(index);
                entry.m_pViewItem = nullptr;
                if (entry.m_iEntryType != 2)
                {
                    auto* itemTemplate = entry.m_pItem->GetItemTemplate();
                    auto* engine = g_pSysInterface->m_pEngineData;
                    engine->DisableResources();
                    entry.m_pViewItem = itemTemplate->CreateItemAndActuallyUseDestinationParameter(
                        m_pItemViewGroup, ZItemTemplate::kItemGroupId, true, false);
                    entry.m_pViewItem->MakeDynamic(true);
                    entry.m_pViewItem->SetAutoRoomAssign(false);
                    engine->EnableResources();
                    engine->UnlockMinMax();
                    // PC 0x680C90 calls the shared empty stub 0x4715C0, not DoInit.
                    engine->LockMinMax();
                    if (itemTemplate->IsDerivedFrom<ZHM3ItemWeaponCustomTemplate>())
                        static_cast<ZHM3ItemWeaponCustom*>(entry.m_pViewItem)->ApplyUpgrades(false);
                    entry.m_fAngle = static_cast<float>(static_cast<double>(ordinal) /
                        m_InventoryEntries.Count() * TwoPi + HalfPi);
                    PositionViewItem(entry);
                    entry.m_pViewItem->SetMatPos(matrix, ZVector3(entry.m_vViewPosition));
                }
                index = (index + 1) % m_InventoryEntries.Count();
            }
        }
        // PC 0x6807C0 stores this reflected basis explicitly, not Glacier's mreset identity.
        const float initialMatrix[9] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, -1.0f};
        std::memcpy(m_mItemView, initialMatrix, sizeof(initialMatrix));
        if (m_bInitItemView && m_pItemViewCamera)
        {
            g_pSysInterface->WindowFirst->FindView(666)->AddCamera(m_pItemViewCamera);
            auto* root = m_pItemViewCamera->m_baseGeom->ParentGroup();
            root->m_baseGeom->ParentGroup()->Hide(true);
            root->m_lGroupCon |= 0x400;
            m_pItemViewCamera->SetCameraRoot(root->GetRef());
            m_pItemViewCamera->CameraCon |= 0x290000;
            m_pItemViewCamera->CameraType = 5;
            m_bInitItemView = false;
        }
    }

    void ZHM3InventoryMenu::CloseItemView()
    {
        if (!m_pItemViewGroup || !m_pItemViewCamera) return;
        m_pItemViewCamera->DeactivateCam();
        for (uint32_t index = 0; index < m_InventoryEntries.Count(); ++index)
        {
            auto& entry = *m_InventoryEntries.Get(index);
            if (entry.m_pViewItem) entry.m_pViewItem->Delete();
            entry.m_pViewItem = nullptr;
        }
        m_InventoryEntries.Clear();
    }

    void ZHM3InventoryMenu::CloseInventoryMenu()
    {
        auto* hitman = InventoryGame().m_Hitman3;
        auto& weapons = static_cast<ZHM3WeaponsControl&>(*hitman);
        if (weapons.IsFiringWeapon()) weapons.ResetFireWeapon();
        if (m_InventoryEntries.IsEmpty()) return;
        const auto& entry = *m_InventoryEntries.Get(m_lFocusedInventoryEntry);
        if (entry.m_iEntryType == 2 || m_bCloseRequested)
        {
            m_bCloseRequested = false;
            PlayInventorySound(8);
        }
        else if (entry.m_iEntryType == 1)
            hitman->UseItem(nullptr);
        else if (entry.m_iEntryType == 0 || entry.m_iEntryType == 3 || entry.m_iEntryType == 4)
        {
            hitman->UseItem(static_cast<ZHM3Inventory&>(*hitman).GetItemInInventory(entry.m_eItemType));
            if (entry.m_eItemType == EHM3ItemType::eHM3ItemCoin) m_eLastItemType = entry.m_eItemType;
        }
    }

    void ZHM3InventoryMenu::UpdateItemView()
    {
        using namespace Glacier;
        const ZVector3 cameraPosition(0.0f, 50.0f, 140.0f);
        const ZVector3 target(0.0f, (g_pSysInterface->m_lResolution[1] - 448.0f) * 0.033333335f - 5.0f, 0.0f);
        auto direction = target - cameraPosition;
        vnorm(direction);
        ZMat3x3 cameraMatrix;
        createmat(cameraMatrix, direction, nullptr);
        if (m_pItemViewCamera)
        {
            m_pItemViewCamera->SetMatPos(cameraMatrix, cameraPosition);
            m_pItemViewCamera->SetFOV(50.0f);
        }
        const float step = ElapsedSeconds(m_fSpinTime) * 0.80000001f;
        if (m_iPendingTurns)
        {
            const int sign = m_iPendingTurns > 0 ? 1 : -1;
            for (uint32_t index = 0; index < m_InventoryEntries.Count(); ++index)
            {
                auto& entry = *m_InventoryEntries.Get(index);
                entry.m_fAngle += sign * step;
                if ((sign > 0 && entry.m_fAngle >= entry.m_fTargetAngle) ||
                    (sign < 0 && entry.m_fAngle <= entry.m_fTargetAngle))
                {
                    for (uint32_t snap = 0; snap < m_InventoryEntries.Count(); ++snap)
                    {
                        auto& item = *m_InventoryEntries.Get(snap);
                        item.m_fAngle = item.m_fTargetAngle;
                        PositionViewItem(item);
                        if (item.m_pViewItem) item.m_pViewItem->SetPos(ZVector3(item.m_vViewPosition));
                    }
                    m_iPendingTurns -= sign;
                    m_bSpinning = false;
                    m_fItemRotationTime = ActualSeconds();
                    break;
                }
                PositionViewItem(entry);
                if (entry.m_pViewItem) entry.m_pViewItem->SetPos(ZVector3(entry.m_vViewPosition));
            }
            if (!m_bSpinning && m_iPendingTurns) SpinCircle(true);
        }
        else if (!m_InventoryEntries.IsEmpty())
        {
            const float elapsed = ElapsedSeconds(m_fItemRotationTime);
            m_fItemRotationTime = ActualSeconds();
            auto* preview = m_InventoryEntries.Get(m_lFocusedInventoryEntry)->m_pViewItem;
            if (preview)
            {
                if (m_lFocusedInventoryEntry != m_lRotatingInventoryEntry)
                {
                    std::memcpy(m_mItemView, preview->Mat().data, sizeof(m_mItemView));
                    m_lRotatingInventoryEntry = m_lFocusedInventoryEntry;
                }
                const ZVector3 turn(0.0f, elapsed, 0.0f);
                vrot(m_mItemView + 6, turn);
                vrot(m_mItemView + 3, turn);
                vrot(m_mItemView, turn);
                preview->SetMat(ZMat3x3(m_mItemView));
            }
        }
        if (m_pItemViewCamera && !m_pItemViewCamera->IsActive()) m_pItemViewCamera->ActivateCam();
    }

    void ZHM3InventoryMenu::SpinCircle(bool continuation)
    {
        if (m_bSpinning) return;
        if (!continuation) m_fSpinTime = ActualSeconds();
        if (!m_iPendingTurns || m_InventoryEntries.IsEmpty()) return;
        m_bSpinning = true;
        const float angle = (m_iPendingTurns > 0 ? TwoPi : -TwoPi) / m_InventoryEntries.Count();
        for (uint32_t index = 0; index < m_InventoryEntries.Count(); ++index)
        {
            auto& entry = *m_InventoryEntries.Get(index);
            entry.m_fTargetAngle = entry.m_fAngle + angle;
            if (entry.m_fTargetAngle > TwoPi)
            {
                entry.m_fTargetAngle -= TwoPi;
                entry.m_fAngle -= TwoPi;
            }
            if (entry.m_fTargetAngle < -TwoPi)
            {
                entry.m_fTargetAngle += TwoPi;
                entry.m_fAngle += TwoPi;
            }
        }
    }

    void ZHM3InventoryMenu::TurnLeft(uint32_t count)
    {
        if (m_InventoryEntries.IsEmpty() || m_iPendingTurns > 0 || !m_bInventoryActive) return;
        PlayInventorySound(10);
        m_lFocusedInventoryEntry = (count + m_lFocusedInventoryEntry) % m_InventoryEntries.Count();
        --m_iPendingTurns;
    }

    void ZHM3InventoryMenu::TurnRight(uint32_t count)
    {
        if (m_InventoryEntries.IsEmpty() || m_iPendingTurns < 0 || !m_bInventoryActive) return;
        PlayInventorySound(10);
        if (m_lFocusedInventoryEntry >= count) m_lFocusedInventoryEntry -= count;
        else m_lFocusedInventoryEntry = m_InventoryEntries.Count() + m_lFocusedInventoryEntry - count;
        ++m_iPendingTurns;
    }

    void ZHM3InventoryMenu::UpdateItemInfo()
    {
        using namespace Glacier;
        if (m_InventoryEntries.IsEmpty()) return;
        const auto& entry = *m_InventoryEntries.Get(m_lFocusedInventoryEntry);
        const bool weaponInfo = HasWeaponInfo(entry.m_eItemType);
        auto* weapon = weaponInfo && entry.m_pItem->IsDerivedFrom<ZHM3ItemWeapon>()
            ? static_cast<ZHM3ItemWeapon*>(entry.m_pItem) : nullptr;
        for (int row = 0; row < 9; ++row)
        {
            m_apInfoValues[row]->SetText("");
            if (row >= 2) m_apInfoLabels[row - 2]->SetText("");
            m_pDescription->SetText("");
        }
        auto* locale = g_pSysInterface->m_pEngineData->m_pLocaleResources;
        const char* name = ZHM3ItemTool::GetHM3ItemName(entry.m_eItemType);
        zstring text, label;
        bool description = false;
        for (int row = 0; row < 9; ++row)
        {
            text.clear();
            switch (row)
            {
            case 0:
                if (entry.m_iEntryType == 2) text.format("AllLevels/Interface/Cancel");
                else
                {
                    text.format("AllLevels/Items/%s/Shortname", name);
                    if (!locale->HasResource(text.c_str())) text.format("AllLevels/Items/%s/Longname", name);
                }
                break;
            case 1:
            {
                ZVector3 position;
                GetRightPosOfTextGroup(m_apInfoValues[0], &position, 5);
                m_apInfoValues[1]->SetPos(position);
                if (entry.m_iEntryType == 1) text.format("AllLevels/Interface/Holster");
                else if (entry.m_iEntryType == 4) text.format("AllLevels/Interface/Use");
                else if (entry.m_iEntryType == 3 && entry.m_pItem->IsDerivedFrom<ZHM3ItemContainer>())
                {
                    auto* contained = static_cast<ZHM3ItemContainer*>(entry.m_pItem)->GetContainedItems();
                    if (contained && contained->Count()) text.format("AllLevels/Interface/Unpack");
                }
                else
                {
                    text.format("AllLevels/Items/%s/Type", name);
                    if (!locale->HasResource(text.c_str())) text.clear();
                }
                break;
            }
            case 2:
                text.format("AllLevels/Items/%s/Description", name);
                if (locale->HasResource(text.c_str())) description = true;
                else
                {
                    label.clear();
                    text.clear();
                    if (weapon)
                    {
                        label.format("AllLevels/Interface/AmmoLeft");
                        auto* hitman = InventoryGame().m_Hitman3;
                        auto* ammo = hitman->GetInventoryAmmoFor(weapon);
                        int count = ammo ? ammo->GetNrProjectiles() : 0;
                        if (hitman->m_pDualWeaponsPickupItem)
                        {
                            if (auto* item = static_cast<ZItemWeapon*>(hitman->GetLHandItem()))
                                count += item->GetProjectilesInMagazine();
                            if (auto* item = static_cast<ZItemWeapon*>(hitman->GetRHandItem()))
                                count += item->GetProjectilesInMagazine();
                        }
                        else count += weapon->GetProjectilesInMagazine();
                        text.format("%d", count);
                    }
                    else if (entry.m_eItemType != EHM3ItemType::eHM3NoType)
                    {
                        text.format("AllLevels/Items/%s/Longname", name);
                        description = locale->HasResource(text.c_str());
                    }
                    else description = false;
                }
                break;
            case 3:
                label.format("AllLevels/Interface/AmmoType");
                if (static_cast<int>(entry.m_eItemType) >= 2 && static_cast<int>(entry.m_eItemType) <= 7)
                {
                    ZWeaponUpgradeUtils upgrades;
                    EUpgradeType upgrade;
                    bool first = true;
                    while (upgrades.GetNextEnabledUpgrade(entry.m_eItemType, upgrade, first))
                    {
                        first = false;
                        const char* upgradeName = ZWeaponUpgradeUtils::UpgradeTypeToName(upgrade);
                        if (_strnicmp(upgradeName, "Ammo", 4) == 0)
                        {
                            text.format("AllLevels/Items/%s/%s", name, upgradeName);
                            break;
                        }
                    }
                }
                if (text.empty() || !locale->HasResource(text.c_str()))
                    text.format("AllLevels/Items/%s/Caliber", name);
                break;
            case 4:
                label.format("AllLevels/Interface/Capacity");
                if (weapon && weapon->GetAmmoTemplate()) text.format("%d", weapon->GetProjectilesPerMagazine());
                break;
            case 5:
                label.format("AllLevels/Interface/Length");
                text.format("AllLevels/Items/%s/Length", name);
                break;
            case 6:
                label.format("AllLevels/Interface/Weight");
                text.format("AllLevels/Items/%s/Weight", name);
                break;
            case 7:
                label.format("AllLevels/Interface/Concealable");
                text.format("AllLevels/Interface/%s", weapon->GetItemTemplate()->GetItemSize() == eITEMSIZE_SMALL ? "Yes" : "No");
                break;
            case 8:
                label.format("AllLevels/Interface/TwoHanded");
                text.format("AllLevels/Interface/%s", weapon->GetItemTemplate()->GetItemHands() == IH_TWOHANDED ||
                    ZHM3ItemTool::GetHM3Type(entry.m_pItem) == static_cast<EHM3ItemType>(3) ? "Yes" : "No");
                break;
            }
            if (row >= 2 && weaponInfo && !description)
            {
                m_apInfoLabels[row - 2]->SetText(label.empty() ? "" : locale->GetResourceText("", label.c_str()));
                ZVector3 position;
                GetRightPosOfTextGroup(m_apInfoLabels[row - 2], &position, 5);
                m_apInfoValues[row]->SetPos(position);
            }
            if (text.empty()) m_apInfoValues[row]->SetText("");
            else if (description)
            {
                SetLineWidth(m_pDescription, 300);
                SetLineSpace(m_pDescription, -4);
                m_pDescription->SetPos(ZVector3(m_vInfoOrigin[0] + 76.0f, m_vInfoOrigin[1] + 36.0f, 0.0f));
                if (entry.m_eItemType == EHM3ItemType::eHM3Binoculars)
                {
                    sSuitcaseItem item;
                    if (InventoryGame().m_LevelLinking.GetSuitcaseItem(entry.m_eItemType, item) &&
                        (item.m_lUpgradeMask & 2) != 0)
                    {
                        zstring improved("AllLevels/Items/Equip_ImprovedBinocularOptics/Description");
                        if (locale->HasResource(improved.c_str())) text = improved;
                    }
                }
                m_pDescription->SetText(locale->GetResourceText("", text.c_str()));
            }
            else m_apInfoValues[row]->SetText(locale->GetResourceText("", text.c_str()));
            if (row > 1 && (description || !weaponInfo)) break;
        }
    }
}
