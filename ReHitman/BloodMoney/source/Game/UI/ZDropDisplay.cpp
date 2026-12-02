#include <BloodMoney/Game/UI/ZDropDisplay.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Movement.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    namespace DropDisplayProperties
    {
        using namespace Glacier;
        static RTP::ZDataProperty<float> YPosition{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZDropDisplay, m_fYPos)};
        static RTP::ZDataProperty<float> XPosition{
            .m_Node = {.m_Next = YPosition, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZDropDisplay, m_fXPos)};
        static RTP::ZDataProperty<ZGEOMREF> CharacterOutline{
            .m_Node = {.m_Next = XPosition, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZDropDisplay, m_rButtonSymbolChar_PcOnlyOutline))};
        static RTP::ZDataProperty<ZGEOMREF> Character{
            .m_Node = {.m_Next = CharacterOutline, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZDropDisplay, m_rButtonSymbolChar_PcOnly))};
        static RTP::ZDataProperty<ZGEOMREF> LargeButton{
            .m_Node = {.m_Next = Character, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZDropDisplay, m_rBigButtonSymbol_PcOnly))};
        static RTP::ZDataProperty<ZGEOMREF> Button{
            .m_Node = {.m_Next = LargeButton, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZDropDisplay, m_rButtonSymbol))};
        static RTP::ZDataProperty<ZGEOMREF> FocusBar{
            .m_Node = {.m_Next = Button, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZDropDisplay, m_rFocusBar))};
        static RTP::ZDataProperty<ZGEOMREF> TextOutline{
            .m_Node = {.m_Next = FocusBar, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZDropDisplay, m_rTextOutline))};
        static RTP::ZDataProperty<ZGEOMREF> Text{
            .m_Node = {.m_Next = TextOutline, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZDropDisplay, m_rText))};
    }

    DEFINE_ROUT_CLASS_NAMED(ZDropDisplay, ZWINGROUP, DropDisplay, 16, 1,
        0x808278, DropDisplayProperties::Text, Glacier::ZEventBase, nullptr);

    const Glacier::RTP::ZPropertyInfo& ZDropDisplay::GetProperties() const { return Info; }
    ZDropDisplay::EEventPriority ZDropDisplay::GetEventPriority() { return PRIORITY_AboveNormal; }

    void ZDropDisplay::Init()
    {
        ZActionMenuFade::Init();
        m_pBaseGeom->Hide(true);
        m_bHasLabel = false;
        m_bDropBody = false;
        m_pCachedRightHandItem = nullptr;
        m_pCachedLeftHandItem = nullptr;
        m_fLabelSeparation = 0.0f;
    }

    void ZDropDisplay::ConvertInputRefs()
    {
        using namespace Glacier;
        m_pFocusBar = static_cast<ZWINPIC*>(ZGEOM::RefToPtr(m_rFocusBar));
        m_pButtonSymbolChar_PcOnly = static_cast<ZLINEOBJ*>(ZGEOM::RefToPtr(m_rButtonSymbolChar_PcOnly));
        m_pButtonSymbolChar_PcOnly->SetPriority(13);
        m_pButtonSymbolChar_PcOnly->SetColor(0xFFECECECu);
        m_pButtonSymbolChar_PcOnly->SetAlignment(1);
        m_pButtonSymbolChar_PcOnlyOutline = static_cast<ZLINEOBJ*>(ZGEOM::RefToPtr(m_rButtonSymbolChar_PcOnlyOutline));
        m_pButtonSymbolChar_PcOnlyOutline->SetPriority(12);
        m_pButtonSymbolChar_PcOnlyOutline->SetColor(0);
        m_pButtonSymbolChar_PcOnlyOutline->SetAlignment(1);
        m_pBigButtonSymbol_PcOnly = static_cast<ZWINPIC*>(ZGEOM::RefToPtr(m_rBigButtonSymbol_PcOnly));
        m_fLabelSeparation = 20.0f;
        m_pButtonSymbol = static_cast<ZWINPIC*>(ZGEOM::RefToPtr(m_rButtonSymbol));
        m_pText = static_cast<ZCHAROBJ*>(ZGEOM::RefToPtr(m_rText));
        m_pText->SetPriority(13);
        m_pText->SetColor(0xFFECECECu);
        m_pTextOutline = static_cast<ZCHAROBJ*>(ZGEOM::RefToPtr(m_rTextOutline));
        m_pTextOutline->SetPriority(12);
        m_pTextOutline->SetColor(0);
        m_pText->SetAlignment(1);
        m_pTextOutline->SetAlignment(1);
    }

    void ZDropDisplay::Init2() { LoadInit(); }

    void ZDropDisplay::LoadInit()
    {
        ConvertInputRefs();
        m_pFocusBar->SetAlpha(254);
        if (m_pButtonSymbol) m_pButtonSymbol->SetAlpha(140);
        if (m_pBigButtonSymbol_PcOnly) m_pBigButtonSymbol_PcOnly->SetAlpha(0);
        m_pButtonSymbolChar_PcOnly->SetAlpha(140);
        m_pButtonSymbolChar_PcOnlyOutline->SetAlpha(140);
        m_pText->Clear();
        m_vFocusBarPosition = {m_fLabelSeparation + m_fXPos + 32.0f, m_fYPos, 0.0f};
        m_vLabelPosition = {m_fLabelSeparation + m_fXPos + 32.0f, m_fYPos + 13.0f, 0.0f};
        m_vButtonPosition = {m_fXPos, m_fYPos, 0.0f};
        m_vButtonCharacterPosition = {m_fXPos + 4.0f, m_fYPos + 14.0f, 0.0f};
        m_bInitsDone = true;
    }

    void ZDropDisplay::SetVisibility(float visibility)
    {
        const auto alpha = static_cast<uint8_t>(static_cast<int64_t>(static_cast<double>(visibility) * (m_bHasLabel ? 254.0 : 140.0)));
        auto* button = m_bUseBigButtonSymbol_PcOnly ? m_pBigButtonSymbol_PcOnly : m_pButtonSymbol;
        if (button) button->SetAlpha(alpha);
        m_pButtonSymbolChar_PcOnly->SetAlpha(alpha);
        m_pButtonSymbolChar_PcOnlyOutline->SetAlpha(alpha);
        m_pFocusBar->SetAlpha(alpha);
        m_pText->SetAlpha(alpha);
        m_pTextOutline->SetAlpha(alpha);
    }

    void ZDropDisplay::SetModified(bool modified)
    {
        if (!m_bInitsDone) return;
        m_pFocusBar->m_bModified = modified;
        auto* button = m_bUseBigButtonSymbol_PcOnly ? m_pBigButtonSymbol_PcOnly : m_pButtonSymbol;
        if (button) button->m_bModified = modified;
        m_pText->m_bModified = modified;
        m_pTextOutline->m_bModified = modified;
        m_pButtonSymbolChar_PcOnly->m_bModified = modified;
        m_pButtonSymbolChar_PcOnlyOutline->m_bModified = modified;
    }

    void ZDropDisplay::Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
        const Glacier::ZMat3x3&, const Glacier::ZVector3&)
    {
        if (m_bDisabled) return;
        Glacier::ZMat3x3 identity;
        Glacier::mreset(identity);
        if (m_bHasLabel)
        {
            m_pFocusBar->Draw(drawBuffer, cameraSpace, identity, m_vFocusBarPosition);
            m_pText->Draw(drawBuffer, cameraSpace, identity, m_vLabelPosition);
            auto outline = m_vLabelPosition;
            outline.x += 1.0f;
            outline.y += 1.0f;
            outline.z = 0.0f;
            m_pTextOutline->Draw(drawBuffer, cameraSpace, identity, outline);
        }
        auto* button = m_bUseBigButtonSymbol_PcOnly ? m_pBigButtonSymbol_PcOnly : m_pButtonSymbol;
        if (button) button->Draw(drawBuffer, cameraSpace, identity, m_vButtonPosition);
        m_pButtonSymbolChar_PcOnly->Draw(drawBuffer, cameraSpace, identity, m_vButtonCharacterPosition);
        auto outline = m_vButtonCharacterPosition;
        outline.x += 1.0f;
        outline.y += 1.0f;
        outline.z = 0.0f;
        m_pButtonSymbolChar_PcOnlyOutline->Draw(drawBuffer, cameraSpace, identity, outline);
    }

    void ZDropDisplay::FrameUpdate()
    {
        if (m_fVisibility == 1.0f) SetVisibility(1.0f);
        ZActionMenuFade::FrameUpdate();
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        Glacier::zstring resourceKey;
        bool clearLabel = false;
        if ((hitman->m_CurrentStatus & 0x800u) != 0 || hitman->m_pHumanShieldTarget)
        {
            if (hitman->m_pHumanShieldTarget
                && static_cast<ZHM3MovementHumanShield*>(hitman->GetMovement(Glacier::HM3MC_HUMANSHIELD))->m_bReloadFocalStackPushed)
                clearLabel = true;
            else
            {
                m_bDropBody = true;
                m_pCachedRightHandItem = nullptr;
                m_pCachedLeftHandItem = nullptr;
                resourceKey = "AllLevels/Actions/DropBody";
            }
        }
        else
        {
            m_bDropBody = false;
            auto* item = hitman->GetRHandItem();
            if (item && hitman->IsDropThrowItemAllowed(item))
            {
                const bool unchanged = m_pCachedRightHandItem == item;
                m_pCachedLeftHandItem = nullptr;
                if (unchanged) return;
                m_pCachedRightHandItem = item;
            }
            else
            {
                item = hitman->GetLHandItem();
                if (item && hitman->IsDropThrowItemAllowed(item))
                {
                    const bool unchanged = m_pCachedLeftHandItem == item;
                    m_pCachedRightHandItem = nullptr;
                    if (unchanged) return;
                    m_pCachedLeftHandItem = item;
                }
                else
                    clearLabel = true;
            }
            if (!clearLabel)
            {
                if (!hitman->IsDropThrowItemAllowed(item)) return;
                auto* itemTemplate = item->GetItemTemplate();
                if (!itemTemplate) return;
                const char* name = itemTemplate->BaseGeom()->m_Name;
                resourceKey.format("AllLevels/Items/%s/Shortname", name ? name : "<NONAME>");
            }
        }
        if (clearLabel)
        {
            m_pText->Clear();
            m_pCachedRightHandItem = nullptr;
            m_pCachedLeftHandItem = nullptr;
            m_bDropBody = false;
            m_bHasLabel = false;
            return;
        }
        const char* text = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText("", resourceKey.c_str());
        AppendUppercaseText(m_sScratchPad, text);
        m_pText->SetText(m_sScratchPad.c_str());
        m_pTextOutline->SetText(m_sScratchPad.c_str());
        m_sScratchPad.clear();
        m_bHasLabel = true;
    }
}
