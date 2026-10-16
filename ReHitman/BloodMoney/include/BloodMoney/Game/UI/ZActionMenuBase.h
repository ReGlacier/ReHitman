#pragma once

#include <BloodMoney/Game/UI/ZActionMenuFade.h>
#include <BloodMoney/Game/Actions/EHM3Action.h>
#include <Glacier/ZSTL/ZStackArray.h>

namespace Glacier { class ZColorSet; }

namespace Hitman
{
    class ZActionMenuBase : public ZActionMenuFade
    {
    public:
        struct sActionEntry
        {
            Glacier::ZLINEOBJ* m_pText;
            Glacier::ZLINEOBJ* m_pTextOutline;
            float m_fPrio;
            Glacier::ZVector3 m_v3Position;
            Glacier::ZAction* pAction;
            Glacier::ZGEOM* pActionObject;
            EHM3Action m_eActionType;
            Glacier::ZItem* pExtra;
        };

        ZActionMenuBase() = default;
        ~ZActionMenuBase() override = default;
        EEventPriority GetEventPriority() override;
        void Init() override;
        void PostInit() override;
        void PostInit2() override;
        void FrameUpdate() override;
        void End() override;
        void SetModified(bool modified) override;
        virtual void UpdateEntryList() = 0;
        virtual void CheckSetRemainingActions() = 0;

        void ClearLastRetrieved();
        void Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
            const float* transform, const float* position);
        void Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
            const Glacier::ZMat3x3& transform, const Glacier::ZVector3& position);
        bool Open();
        void Close();
        bool FocusUp();
        bool FocusDown();
        sActionEntry GetFocused(bool force);
        Glacier::ZAction* GetFastPickup();

        Glacier::ZStackArrayInsert<42, sActionEntry, float> m_ActionEntrys;
        bool m_bChanged;
        Glacier::ZMSGID m_msgAction_GetActionList;
        bool m_bSkipFrame;
        bool m_bInitDraw;
        Glacier::ZColorSet* m_pGreyishColorset;
        Glacier::ZREF m_rActiveLineObjectsGroup;
        Glacier::ZGROUP* m_pActiveLineObjectsGroup;
        Glacier::ZREF m_rMoreSymbol;
        Glacier::ZREF m_rFocusBar;
        Glacier::ZREF m_rButtonSymbol;
        Glacier::ZREF m_rBigButtonSymbol_PcOnly;
        Glacier::ZREF m_rButtonSymbolChar_PcOnly;
        Glacier::ZREF m_rButtonSymbolChar_PcOnlyOutline;
        float m_fXPos;
        float m_fYPos;
        float m_fAddActionMenuOffsetFromSymbol;
        uint32_t m_lCurrentFocused;
        int32_t m_lFocusYOffset;
        sActionEntry m_LastRetrievedEntry;
        bool m_bActionMenuThis;

    protected:
        void ConvertInputRefs();
        void UpdateAllEntryPos();
        bool IgnoreObject(Glacier::ZGEOM* object);
        virtual bool IgnoreAction(Glacier::ZAction* action) = 0;
        Glacier::ZLINEOBJ* GetLineObject(bool outline);
        void ReleaseEntryText(sActionEntry& entry);
        void SetEntryText(sActionEntry& entry, const char* text);

    private:
        void SetVisibility(float visibility) override;
    };
    RE_VERIFY_SIZE(ZActionMenuBase::sActionEntry, 0x28);
    RE_VERIFY_OFFSET(ZActionMenuBase::sActionEntry, m_pText, 0x00);
    RE_VERIFY_OFFSET(ZActionMenuBase::sActionEntry, m_pTextOutline, 0x04);
    RE_VERIFY_OFFSET(ZActionMenuBase::sActionEntry, m_fPrio, 0x08);
    RE_VERIFY_OFFSET(ZActionMenuBase::sActionEntry, m_v3Position, 0x0C);
    RE_VERIFY_OFFSET(ZActionMenuBase::sActionEntry, pAction, 0x18);
    RE_VERIFY_OFFSET(ZActionMenuBase::sActionEntry, pActionObject, 0x1C);
    RE_VERIFY_OFFSET(ZActionMenuBase::sActionEntry, m_eActionType, 0x20);
    RE_VERIFY_OFFSET(ZActionMenuBase::sActionEntry, pExtra, 0x24);
    RE_VERIFY_SIZE(ZActionMenuBase, 0x808);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_ActionEntrys, 0x60);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_bChanged, 0x79C);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_msgAction_GetActionList, 0x79E);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_bSkipFrame, 0x7A0);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_bInitDraw, 0x7A1);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_pGreyishColorset, 0x7A4);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_rActiveLineObjectsGroup, 0x7A8);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_pActiveLineObjectsGroup, 0x7AC);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_rMoreSymbol, 0x7B0);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_rFocusBar, 0x7B4);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_rButtonSymbol, 0x7B8);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_rBigButtonSymbol_PcOnly, 0x7BC);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_rButtonSymbolChar_PcOnly, 0x7C0);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_rButtonSymbolChar_PcOnlyOutline, 0x7C4);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_fXPos, 0x7C8);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_fYPos, 0x7CC);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_fAddActionMenuOffsetFromSymbol, 0x7D0);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_lCurrentFocused, 0x7D4);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_lFocusYOffset, 0x7D8);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_LastRetrievedEntry, 0x7DC);
    RE_VERIFY_OFFSET(ZActionMenuBase, m_bActionMenuThis, 0x804);
}
