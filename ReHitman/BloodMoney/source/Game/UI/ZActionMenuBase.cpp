#include <BloodMoney/Game/UI/ZActionMenuBase.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/Elements/ZColorSet.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        Glacier::ZResourceManager& MenuResources()
        {
            return *Glacier::g_pGameData->m_pMenuElements->m_pXMLGUISystem->GetResourceManager();
        }

        void ReturnLineObject(Glacier::ZLINEOBJ* text)
        {
            if (!text) return;
            text->SetText("");
            text->RemoveGeometry();
            MenuResources().m_pWinGroupLineObjs->AttachGeom(text, true);
        }
    }

    ZActionMenuBase::EEventPriority ZActionMenuBase::GetEventPriority() { return PRIORITY_AboveNormal; }

    void ZActionMenuBase::Init()
    {
        ZActionMenuFade::Init();
        m_bSkipFrame = false;
        m_bInitDraw = false;
        m_bChanged = true;
        m_fAddActionMenuOffsetFromSymbol = 0.0f;
        m_msgAction_GetActionList = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "Action_GetActionList", 0, __FILE__, __LINE__);
        m_lCurrentFocused = 0;
        m_pBaseGeom->Hide(true);
        ClearLastRetrieved();
        m_pGreyishColorset = ZUniMemory::New<Glacier::ZColorSet>();
        m_pGreyishColorset->m_aiColors[0] = 0xFFECECECu;
    }

    void ZActionMenuBase::ConvertInputRefs()
    {
        using namespace Glacier;
        m_pMoreSymbol = static_cast<ZWINPIC*>(ZGEOM::RefToPtr(m_rMoreSymbol));
        m_pFocusBar = static_cast<ZWINPIC*>(ZGEOM::RefToPtr(m_rFocusBar));
        m_pActiveLineObjectsGroup = static_cast<ZGROUP*>(ZGEOM::RefToPtr(m_rActiveLineObjectsGroup));
        m_pButtonSymbolChar_PcOnly = static_cast<ZLINEOBJ*>(ZGEOM::RefToPtr(m_rButtonSymbolChar_PcOnly));
        m_pButtonSymbolChar_PcOnly->SetPriority(13);
        m_pButtonSymbolChar_PcOnly->SetAlignment(1);
        m_pButtonSymbolChar_PcOnlyOutline = static_cast<ZLINEOBJ*>(ZGEOM::RefToPtr(m_rButtonSymbolChar_PcOnlyOutline));
        m_pButtonSymbolChar_PcOnlyOutline->SetPriority(12);
        m_pButtonSymbolChar_PcOnlyOutline->SetAlignment(1);
        m_pBigButtonSymbol_PcOnly = static_cast<ZWINPIC*>(ZGEOM::RefToPtr(m_rBigButtonSymbol_PcOnly));
        m_fAddActionMenuOffsetFromSymbol = 20.0f;
        m_pButtonSymbol = static_cast<ZWINPIC*>(ZGEOM::RefToPtr(m_rButtonSymbol));
        if (!m_pMoreSymbol || !m_pFocusBar || !m_pButtonSymbol)
            m_bDisabled = true;
    }

    void ZActionMenuBase::PostInit()
    {
        ConvertInputRefs();
        Glacier::ZLINEOBJ* lines[125];
        uint32_t count = 0;
        for (auto* child = m_pActiveLineObjectsGroup->FirstChild(); child; child = child->Next())
        {
            auto* geom = child->GetGeom();
            if (geom && (geom->GetObjectId() & Glacier::ZLINEOBJ::m_Mask) == Glacier::ZLINEOBJ::m_Id && count < 125)
                lines[count++] = static_cast<Glacier::ZLINEOBJ*>(geom);
        }
        for (uint32_t index = 0; index < count; ++index)
            ReturnLineObject(lines[index]);
    }

    Glacier::ZLINEOBJ* ZActionMenuBase::GetLineObject(bool outline)
    {
        auto* text = MenuResources().GetLineObj({5.0f, 5.0f}, outline ? nullptr : m_pGreyishColorset,
            1, Glacier::FT_MENU, Glacier::ELEFT, false);
        text->SetAlpha(static_cast<uint8_t>(m_fCurrentAlpha));
        m_pActiveLineObjectsGroup->AttachGeom(text, true);
        return text;
    }

    void ZActionMenuBase::SetEntryText(sActionEntry& entry, const char* text)
    {
        AppendUppercaseText(m_sScratchPad, text);
        entry.m_pText->SetText(m_sScratchPad.c_str());
        entry.m_pTextOutline->SetText(m_sScratchPad.c_str());
        entry.m_pText->m_bModified = true;
        entry.m_pTextOutline->m_bModified = true;
        m_sScratchPad.clear();
    }

    void ZActionMenuBase::ReleaseEntryText(sActionEntry& entry)
    {
        if (entry.m_pText) entry.m_pText->Clear();
        if (entry.m_pTextOutline) entry.m_pTextOutline->Clear();
        ReturnLineObject(entry.m_pText);
        ReturnLineObject(entry.m_pTextOutline);
    }

    void ZActionMenuBase::PostInit2()
    {
        m_lCurrentFocused = 0;
        m_bMenuOpen = false;
        sActionEntry cancel{};
        cancel.m_pText = GetLineObject(false);
        cancel.m_pTextOutline = GetLineObject(true);
        cancel.m_eActionType = eCancel;
        SetEntryText(cancel, Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", "AllLevels/Interface/Cancel"));
        cancel.m_pText->SetColor(0xFFECECECu);
        m_ActionEntrys.Add(&cancel, 0.0f);
        m_bInitDraw = true;
        m_pFocusBar->SetAlpha(254);
        m_pMoreSymbol->SetAlpha(254);
        if (m_pButtonSymbol) m_pButtonSymbol->SetAlpha(140);
        if (m_pBigButtonSymbol_PcOnly) m_pBigButtonSymbol_PcOnly->SetAlpha(140);
        m_pButtonSymbolChar_PcOnly->SetAlpha(140);
        m_pButtonSymbolChar_PcOnlyOutline->SetAlpha(140);
        m_bInitsDone = true;
    }

    void ZActionMenuBase::End()
    {
        m_ActionEntrys.Clear();
        ZUniMemory::Delete(m_pGreyishColorset);
        m_pGreyishColorset = nullptr;
    }

    bool ZActionMenuBase::Open()
    {
        if (m_ActionEntrys.Count() <= 1) return false;
        Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(4);
        m_lCurrentFocused = 0;
        m_bMenuOpen = true;
        m_lFadeAllInstances = -1;
        return true;
    }

    void ZActionMenuBase::Close()
    {
        m_bMenuOpen = false;
        m_lFadeAllInstances = 1;
    }

    bool ZActionMenuBase::FocusUp()
    {
        if (!m_lCurrentFocused) return false;
        Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(4);
        --m_lCurrentFocused;
        return true;
    }

    bool ZActionMenuBase::FocusDown()
    {
        if (m_lCurrentFocused + 1 >= m_ActionEntrys.Count()) return false;
        Glacier::g_pGameData->GetAudioOSDInterface().PlaySound(4);
        ++m_lCurrentFocused;
        return true;
    }

    ZActionMenuBase::sActionEntry ZActionMenuBase::GetFocused(bool force)
    {
        if (!m_bMenuOpen && !force) return {};
        if (!force && m_lCurrentFocused >= m_ActionEntrys.Count())
            m_lCurrentFocused = m_ActionEntrys.Count() - 1;
        sActionEntry selected = *m_ActionEntrys.Get(m_lCurrentFocused);
        if (selected.m_eActionType != eCancel)
        {
            m_LastRetrievedEntry = selected;
            ReleaseEntryText(selected);
            m_ActionEntrys.Remove(m_lCurrentFocused);
            ClearLastRetrieved();
        }
        m_bSkipFrame = true;
        m_lCurrentFocused = 0;
        return selected;
    }

    Glacier::ZAction* ZActionMenuBase::GetFastPickup()
    {
        if (m_ActionEntrys.Count() <= 1)
            return nullptr;
        m_lCurrentFocused = 0;
        auto* action = GetFocused(true).pAction;
        ClearLastRetrieved();
        return action;
    }

    bool ZActionMenuBase::IgnoreObject(Glacier::ZGEOM* object)
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        return hitman->GetRHandItem() == object || hitman->GetLHandItem() == object
            || (object->BaseGeom()->m_lControl & 0x800u) != 0
            || ((object->GetObjectId() & Glacier::ZItem::m_Mask) == Glacier::ZItem::m_Id
                && static_cast<Glacier::ZItem*>(object)->GetItemOwner() == hitman);
    }

    void ZActionMenuBase::UpdateAllEntryPos()
    {
        for (uint32_t index = 0; index < m_ActionEntrys.Count(); ++index)
            m_ActionEntrys.Get(index)->m_v3Position = {
                m_fAddActionMenuOffsetFromSymbol + m_fXPos + 32.0f,
                static_cast<float>(index) * 16.0f + m_fYPos + 12.0f, 0.0f};
    }

    void ZActionMenuBase::SetVisibility(float visibility)
    {
        m_fCurrentAlpha = static_cast<float>(static_cast<int64_t>(static_cast<double>(visibility) * 254.0));
        const auto alpha = static_cast<uint8_t>(m_fCurrentAlpha);
        m_pMoreSymbol->SetAlpha(alpha);
        m_pFocusBar->SetAlpha(alpha);
        const auto buttonAlpha = static_cast<uint8_t>(static_cast<int64_t>(static_cast<double>(visibility) * 140.0));
        auto* button = m_bUseBigButtonSymbol_PcOnly ? m_pBigButtonSymbol_PcOnly : m_pButtonSymbol;
        if (button) button->SetAlpha(buttonAlpha);
        m_pButtonSymbolChar_PcOnly->SetAlpha(buttonAlpha);
        m_pButtonSymbolChar_PcOnlyOutline->SetAlpha(buttonAlpha);
        for (uint32_t index = 0; index < m_ActionEntrys.Count(); ++index)
        {
            auto& entry = *m_ActionEntrys.Get(index);
            entry.m_pText->SetAlpha(alpha);
            entry.m_pTextOutline->SetAlpha(alpha);
        }
    }

    void ZActionMenuBase::SetModified(bool modified)
    {
        ZActionMenuFade::SetModified(modified);
        // PC 0x66B410 intentionally marks foreground entries even when modified is false.
        for (uint32_t index = 0; index < m_ActionEntrys.Count(); ++index)
            m_ActionEntrys.Get(index)->m_pText->m_bModified = true;
    }

    void ZActionMenuBase::FrameUpdate()
    {
        if (m_bSkipFrame)
        {
            m_bSkipFrame = false;
            return;
        }
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (hitman) hitman->UpdateActionControl();
        UpdateEntryList();
        if (m_bChanged)
        {
            if (m_fVisibility == 1.0f)
            {
                const uint8_t alpha = m_ActionEntrys.Count() == 1 ? 140 : 254;
                auto* button = m_bUseBigButtonSymbol_PcOnly ? m_pBigButtonSymbol_PcOnly : m_pButtonSymbol;
                if (button) button->SetAlpha(alpha);
                m_pButtonSymbolChar_PcOnly->SetAlpha(alpha);
                m_pButtonSymbolChar_PcOnlyOutline->SetAlpha(alpha);
            }
            if (!m_bActionMenuThis) UpdateAllEntryPos();
        }
        ZActionMenuFade::FrameUpdate();
        m_bChanged = false;
    }

    void ZActionMenuBase::Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
        const float* transform, const float*)
    {
        Glacier::ZMat3x3 matrix;
        std::memcpy(&matrix, transform, sizeof(matrix));
        Draw(drawBuffer, cameraSpace, matrix, Glacier::ZVector3{});
    }

    void ZActionMenuBase::Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
        const Glacier::ZMat3x3& transform, const Glacier::ZVector3&)
    {
        if (m_bDisabled) return;
        Glacier::ZMat3x3 identity;
        Glacier::mreset(identity);
        const auto count = m_ActionEntrys.Count();
        if (count > 1)
        {
            const uint32_t drawCount = m_bMenuOpen ? count : 1;
            for (uint32_t index = 0; index < drawCount; ++index)
            {
                const auto& entry = *m_ActionEntrys.Get(index);
                entry.m_pText->Draw(drawBuffer, cameraSpace, transform, entry.m_v3Position);
                Glacier::ZVector3 outline{entry.m_v3Position.x + 1.0f, entry.m_v3Position.y + 1.0f, 0.0f};
                entry.m_pTextOutline->Draw(drawBuffer, cameraSpace, transform, outline);
            }
        }
        Glacier::ZVector3 position{m_fXPos, m_fYPos - 1.0f, 0.0f};
        auto* button = m_bUseBigButtonSymbol_PcOnly ? m_pBigButtonSymbol_PcOnly : m_pButtonSymbol;
        if (button) button->Draw(drawBuffer, cameraSpace, identity, position);
        position = {m_fXPos + 4.0f, m_fYPos + 13.0f, 0.0f};
        m_pButtonSymbolChar_PcOnly->Draw(drawBuffer, cameraSpace, identity, position);
        position = {m_fXPos + 5.0f, m_fYPos + 14.0f, 0.0f};
        m_pButtonSymbolChar_PcOnlyOutline->Draw(drawBuffer, cameraSpace, identity, position);
        if (count > 1)
        {
            position = {m_fAddActionMenuOffsetFromSymbol + m_fXPos + 32.0f,
                static_cast<float>(m_lCurrentFocused) * 16.0f + m_fYPos - 1.0f, 0.0f};
            auto* bar = !m_bMenuOpen && count > 2 ? m_pMoreSymbol : m_pFocusBar;
            bar->Draw(drawBuffer, cameraSpace, identity, position);
        }
        m_bInitDraw = false;
    }
    void ZActionMenuBase::ClearLastRetrieved()
    {
        // PC 0x669480 deliberately leaves the presentation fields and pExtra unchanged.
        m_LastRetrievedEntry.pAction = nullptr;
        m_LastRetrievedEntry.pActionObject = nullptr;
        m_LastRetrievedEntry.m_eActionType = eNone;
    }
}
