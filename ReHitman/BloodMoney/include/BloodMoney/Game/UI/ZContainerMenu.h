#pragma once

#include <Glacier/GUI/CWinEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZStackArray.h>
#include <Glacier/ZSTL/zstring.h>
#include <BloodMoney/Game/Actions/EHM3Action.h>

namespace Glacier { class ZLINEOBJ; class ZWINPIC; class ZColorSet; class ZItemContainer; }
namespace Hitman
{
    class ZContainerMenu : public Glacier::CWinEvent<Glacier::ZWINDOW>
    {
    public:
        struct sEntry
        {
            Glacier::ZLINEOBJ* m_pText;
            Glacier::ZLINEOBJ* m_pTextOutline;
            Glacier::ZVector3 m_vPosition;
            EHM3Action m_eActionType;
            Glacier::ZItemContainer* m_pContainer;
            Glacier::ZItem* m_pItem;
        };
        DECLARE_ROUT_CLASS(ZContainerMenu);
        ZContainerMenu();
        ~ZContainerMenu() override = default;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void Init() override;
        void PostInit2() override;
        void FrameUpdate() override;
        void End() override;
        void Open(bool placeItem, Glacier::ZGEOM* container);
        void Close();
        bool FocusUp();
        bool FocusDown();
        sEntry GetFocused();
        void Draw(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
            const Glacier::ZMat3x3& transform, const Glacier::ZVector3& position);
        void AddItem(Glacier::ZREF item);
        void AddPlaceItems();
        void AddRetrieveItems();

        Glacier::ZStackArrayInsert<42, sEntry, float> m_Entries;
        bool m_bDisabled;
        RE_ADD_PADDING(3);
        bool m_bMenuOpen;
        uint32_t m_lCurrentFocused;
        Glacier::ZWINPIC* m_pFocusBar;
        bool m_bPlaceItem;
        Glacier::ZItemContainer* m_pContainer;
        Glacier::zstring m_sScratchPad;
        Glacier::ZGROUP* m_pActiveLineObjectsGroup;
        Glacier::ZColorSet* m_pGreyishColorset;
        float m_fXPos;
        float m_fYPos;
        Glacier::ZREF m_rFocusBar;
        Glacier::ZREF m_rActiveLineObjectsGroup;

    private:
        Glacier::ZLINEOBJ* GetLineObject(bool outline);
        void ReleaseEntryText(sEntry& entry);
        void SetEntryText(sEntry& entry, const char* text);
    };
    RE_VERIFY_SIZE(ZContainerMenu::sEntry, 0x20);
    RE_VERIFY_OFFSET(ZContainerMenu::sEntry, m_vPosition, 0x08);
    RE_VERIFY_OFFSET(ZContainerMenu::sEntry, m_eActionType, 0x14);
    RE_VERIFY_OFFSET(ZContainerMenu::sEntry, m_pContainer, 0x18);
    RE_VERIFY_OFFSET(ZContainerMenu::sEntry, m_pItem, 0x1C);
    RE_VERIFY_SIZE(ZContainerMenu, 0x658);
    RE_VERIFY_OFFSET(ZContainerMenu, m_Entries, 0x30);
    RE_VERIFY_OFFSET(ZContainerMenu, m_bDisabled, 0x61C);
    RE_VERIFY_OFFSET(ZContainerMenu, m_bMenuOpen, 0x620);
    RE_VERIFY_OFFSET(ZContainerMenu, m_lCurrentFocused, 0x624);
    RE_VERIFY_OFFSET(ZContainerMenu, m_pFocusBar, 0x628);
    RE_VERIFY_OFFSET(ZContainerMenu, m_bPlaceItem, 0x62C);
    RE_VERIFY_OFFSET(ZContainerMenu, m_pContainer, 0x630);
    RE_VERIFY_OFFSET(ZContainerMenu, m_sScratchPad, 0x634);
    RE_VERIFY_OFFSET(ZContainerMenu, m_pActiveLineObjectsGroup, 0x640);
    RE_VERIFY_OFFSET(ZContainerMenu, m_pGreyishColorset, 0x644);
    RE_VERIFY_OFFSET(ZContainerMenu, m_fXPos, 0x648);
    RE_VERIFY_OFFSET(ZContainerMenu, m_fYPos, 0x64C);
    RE_VERIFY_OFFSET(ZContainerMenu, m_rFocusBar, 0x650);
    RE_VERIFY_OFFSET(ZContainerMenu, m_rActiveLineObjectsGroup, 0x654);
}
