#include <BloodMoney/Game/UI/ZContainerMenu.h>
#include <BloodMoney/Game/UI/ZActionMenuFade.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Elements/ZColorSet.h>
#include <Glacier/Items/ZItemAmmo.h>
#include <Glacier/Items/ZItemContainer.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>

namespace Hitman
{
    namespace ContainerMenuProperties
    {
        using namespace Glacier;
        static RTP::ZDataProperty<ZGEOMREF> ActiveLines{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZContainerMenu, m_rActiveLineObjectsGroup))};
        static RTP::ZDataProperty<ZGEOMREF> FocusBar{
            .m_Node = {.m_Next = ActiveLines, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZContainerMenu, m_rFocusBar))};
        static RTP::ZDataProperty<float> YPosition{
            .m_Node = {.m_Next = FocusBar, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZContainerMenu, m_fYPos)};
        static RTP::ZDataProperty<float> XPosition{
            .m_Node = {.m_Next = YPosition, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZContainerMenu, m_fXPos)};
    }
    DEFINE_ROUT_CLASS_NAMED(ZContainerMenu, ZWINDOW, ContainerMenu, 48, 1,
        0x8082D4, ContainerMenuProperties::XPosition, Glacier::ZEventBase, nullptr);

    namespace
    {
        Glacier::ZResourceManager& ContainerResources()
        {
            return *Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->GetResourceManager();
        }
    }

    ZContainerMenu::ZContainerMenu() : m_pGreyishColorset(ZUniMemory::New<Glacier::ZColorSet>())
    {
        m_pGreyishColorset->m_aiColors[0] = 0xFFECECECu;
    }

    const Glacier::RTP::ZPropertyInfo& ZContainerMenu::GetProperties() const { return Info; }
    ZContainerMenu::EEventPriority ZContainerMenu::GetEventPriority() { return PRIORITY_AboveNormal; }

    void ZContainerMenu::Init()
    {
        m_lCurrentFocused = 0;
        m_bPlaceItem = true;
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->Hide(true);
    }

    Glacier::ZLINEOBJ* ZContainerMenu::GetLineObject(bool outline)
    {
        auto* text = ContainerResources().GetLineObj({5.0f, 5.0f}, outline ? nullptr : m_pGreyishColorset,
            1, Glacier::FT_MENU, Glacier::ELEFT, false);
        m_pActiveLineObjectsGroup->AttachGeom(text, true);
        text->SetAlpha(254);
        return text;
    }

    void ZContainerMenu::SetEntryText(sEntry& entry, const char* text)
    {
        ZActionMenuFade::AppendUppercaseText(m_sScratchPad, text);
        entry.m_pText->SetText(m_sScratchPad.c_str());
        entry.m_pTextOutline->SetText(m_sScratchPad.c_str());
        entry.m_pText->m_bModified = true;
        entry.m_pTextOutline->m_bModified = true;
        m_sScratchPad.clear();
    }

    void ZContainerMenu::ReleaseEntryText(sEntry& entry)
    {
        entry.m_pText->Clear();
        entry.m_pTextOutline->Clear();
        for (auto* text : {entry.m_pText, entry.m_pTextOutline})
        {
            text->SetText("");
            text->RemoveGeometry();
            ContainerResources().m_pWinGroupLineObjs->AttachGeom(text, true);
        }
    }

    void ZContainerMenu::PostInit2()
    {
        m_pFocusBar = static_cast<Glacier::ZWINPIC*>(Glacier::ZGEOM::RefToPtr(m_rFocusBar));
        if (!m_pFocusBar) m_bDisabled = true;
        m_pActiveLineObjectsGroup = static_cast<Glacier::ZGROUP*>(Glacier::ZGEOM::RefToPtr(m_rActiveLineObjectsGroup));
        m_lCurrentFocused = 0;
        m_bMenuOpen = false;
        sEntry cancel{};
        cancel.m_pText = GetLineObject(false);
        cancel.m_pTextOutline = GetLineObject(true);
        cancel.m_eActionType = eCancel;
        SetEntryText(cancel, Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", "AllLevels/Interface/Cancel"));
        cancel.m_pText->SetColor(0xFFECECECu);
        m_Entries.Add(&cancel, 0.0f);
        m_pFocusBar->SetAlpha(254);
        ZASSERT(m_pBaseGeom);
        static_cast<Glacier::ZWINDOW*>(m_pBaseGeom)->m_lGroupCon |= 0x400u;
    }

    void ZContainerMenu::End()
    {
        ZUniMemory::Delete(m_pGreyishColorset);
        m_pGreyishColorset = nullptr;
    }

    void ZContainerMenu::Open(bool placeItem, Glacier::ZGEOM* container)
    {
        if (container && (container->GetObjectId() & Glacier::ZItemContainer::m_Mask) == Glacier::ZItemContainer::m_Id)
        {
            Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(4);
            m_pContainer = static_cast<Glacier::ZItemContainer*>(container);
            m_bPlaceItem = placeItem;
            m_bMenuOpen = true;
        }
        else
            m_bMenuOpen = false;
    }

    void ZContainerMenu::Close() { m_bMenuOpen = false; }

    bool ZContainerMenu::FocusUp()
    {
        if (!m_lCurrentFocused) return false;
        Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(4);
        --m_lCurrentFocused;
        return true;
    }

    bool ZContainerMenu::FocusDown()
    {
        if (m_lCurrentFocused + 1 >= m_Entries.Count()) return false;
        Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(4);
        ++m_lCurrentFocused;
        return true;
    }

    ZContainerMenu::sEntry ZContainerMenu::GetFocused()
    {
        if (!m_bMenuOpen) return {};
        sEntry selected = *m_Entries.Get(m_lCurrentFocused);
        if (selected.m_eActionType != eCancel)
        {
            m_Entries.Remove(m_lCurrentFocused);
            ReleaseEntryText(selected);
        }
        m_lCurrentFocused = 0;
        return selected;
    }

    void ZContainerMenu::AddItem(Glacier::ZREF reference)
    {
        if (m_Entries.Count() == 42) return;
        auto* item = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(reference));
        sEntry entry{};
        entry.m_pContainer = m_pContainer;
        entry.m_pItem = item;
        entry.m_eActionType = m_bPlaceItem ? ePlaceItem : eRetrieveItem;
        entry.m_pText = GetLineObject(false);
        entry.m_pTextOutline = GetLineObject(true);
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        Glacier::zstring key;
        key.format("AllLevels/Items/%s/Shortname", ZHM3ItemTool::GetHM3ItemName(hitman->GetItemType(item)));
        SetEntryText(entry, Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", key.c_str()));
        m_Entries.Add(&entry, 10.0f);
    }

    void ZContainerMenu::AddPlaceItems()
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        Glacier::REFTAB items(5, 0);
        auto* inventory = hitman->m_pInventory;
        if (inventory)
        {
            Glacier::RefRun run;
            inventory->RunInitNxtRef(&run);
            for (auto reference = inventory->RunNxtRef(&run); run; reference = inventory->RunNxtRef(&run))
            {
                auto* geom = Glacier::ZGEOM::RefToPtr(reference);
                if (!geom || (geom->GetObjectId() & Glacier::ZItem::m_Mask) != Glacier::ZItem::m_Id
                    || (geom->GetObjectId() & Glacier::ZItemAmmo::m_Mask) == Glacier::ZItemAmmo::m_Id)
                    continue;
                auto* item = static_cast<Glacier::ZItem*>(geom);
                if (item != m_pContainer && ZHM3ItemTool::GetHM3Type(item) != EHM3ItemType::eHM3CC_FiberWire_01
                    && m_pContainer->CanContainItem(item) && !items.Exists(reference))
                    items.Add(reference);
            }
        }
        Glacier::RefRun run;
        items.RunInitNxtRef(&run);
        for (auto reference = items.RunNxtRef(&run); run; reference = items.RunNxtRef(&run))
            AddItem(reference);
    }

    void ZContainerMenu::AddRetrieveItems()
    {
        auto* contained = m_pContainer->GetContainedItems();
        Glacier::REFTAB items(5, 0);
        if (contained)
        {
            const auto* source = contained;
            Glacier::RefRun run;
            source->RunInitNxtRef(&run);
            for (auto reference = source->RunNxtRef(&run); run; reference = source->RunNxtRef(&run))
            {
                auto* item = Glacier::ZGEOM::RefToPtr(reference);
                if (item && (item->GetObjectId() & Glacier::ZItem::m_Mask) == Glacier::ZItem::m_Id && !items.Exists(reference))
                    items.Add(reference);
            }
        }
        Glacier::RefRun run;
        items.RunInitNxtRef(&run);
        for (auto reference = items.RunNxtRef(&run); run; reference = items.RunNxtRef(&run))
            AddItem(reference);
    }

    void ZContainerMenu::FrameUpdate()
    {
        if (!m_bMenuOpen || m_Entries.IsEmpty()) return;
        while (m_Entries.Count() > 1)
        {
            ReleaseEntryText(*m_Entries.Get(0));
            m_Entries.Remove(0);
        }
        if (m_bPlaceItem) AddPlaceItems();
        else AddRetrieveItems();
        for (uint32_t index = 0; index < m_Entries.Count(); ++index)
            m_Entries.Get(index)->m_vPosition = {m_fXPos + 20.0f,
                static_cast<float>(index) * 16.0f + m_fYPos + 12.0f, 0.0f};
    }

    void ZContainerMenu::Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
        const Glacier::ZMat3x3& transform, const Glacier::ZVector3&)
    {
        if (!m_bMenuOpen) return;
        Glacier::ZMat3x3 identity;
        Glacier::mreset(identity);
        for (uint32_t index = 0; index < m_Entries.Count(); ++index)
        {
            const auto& entry = *m_Entries.Get(index);
            entry.m_pText->Draw(drawBuffer, cameraSpace, transform, entry.m_vPosition);
            Glacier::ZVector3 outline{entry.m_vPosition.x + 1.0f, entry.m_vPosition.y + 1.0f, 0.0f};
            entry.m_pTextOutline->Draw(drawBuffer, cameraSpace, transform, outline);
        }
        if (!m_Entries.IsEmpty())
        {
            Glacier::ZVector3 position{m_fXPos + 20.0f,
                static_cast<float>(m_lCurrentFocused) * 16.0f + m_fYPos - 1.0f, 0.0f};
            m_pFocusBar->Draw(drawBuffer, cameraSpace, identity, position);
        }
    }
}
