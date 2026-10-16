#pragma once

#include <BloodMoney/Engine/ZGuiInputControl.h>
#include <BloodMoney/Game/UI/EHM3Menu.h>
#include <BloodMoney/Game/UI/ZActionMenuBase.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <cstdint>

namespace Glacier
{
    class ZPostFilterCollectionEvent;
    class ZPostFilterEvent;
    class ZPostFilterSetEvent;
}

namespace Hitman
{
    class ZHM3InventoryMenu;
    class ZOSD;
    class ZGui : public ZGuiInputControl, public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZGui, 0x200430u);

        ZGui(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZGui() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void ClassInit2() override;
        void ClassFrameUpdate() override;
        void MenuOpened(bool opened, EHM3Menu menu);
        void CancelContainerMenu(ZOSD* osd); // PC 0x671640
        void Disable(bool bKeepSecondaryActionMenu); // PC 0x671560
        void Enable();                               // PC 0x671580
        bool IsMapOpen() const { return (m_MenuOpenFlags & 0x08u) != 0; }

        bool CanProcessGameplayInput() const; // PC 0x6715C0
        static bool IsMovementGuiAllowed();   // PC 0x6715F0
        static bool HasSelectableInventoryItem(); // PC 0x671790

        void SetupPostFilterEvents();        // PC 0x670F10
        void ResetMenuPostFilter();          // PC 0x671040
        void BeginMenuPostFilter(bool bUseFirstFilter); // PC 0x671070
        void RestoreMenuPostFilter();        // PC 0x6710E0
        void UpdateMenuPostFilter();         // PC 0x6718A0, postfilter block only

        RE_ADD_PADDING(0x06); // PC +0x2E..+0x33, not accessed by the recovered methods
        Glacier::ZPostFilterCollectionEvent* m_pPostFilterCollection; //0x34
        Glacier::ZPostFilterEvent* m_pCameraPostFilter; //0x38
        Glacier::ZPostFilterSetEvent* m_pMenuPostFilter; //0x3C
        int32_t m_iSavedPostFilterPrim;              //0x40
        float m_fPostFilterBlend;                   //0x44
        float m_fPostFilterFadeDirection;           //0x48
        bool m_bInputBlocked;                       //0x4C
        bool m_bDisabled;                            //0x4D
        bool m_bCameraModeTransition;                //0x4E
        bool m_bMapDisabled;                         //0x4F, PC Hideout::Init
        uint8_t m_MenuOpenFlags = 0;                 //0x50, native menu-open flags
        uint8_t m_TutorialMenuFlags = 0;             //0x51, bit 0 is TutorialMenu
        Glacier::ZMSGID m_msgGetInventoryListPtr;    //0x52
        RE_ADD_PADDING(0x08);
        ZHM3InventoryMenu* m_pInventoryMenu;          //0x5C
        float m_fEnableTime;                         //0x60
        bool m_bPostMenuInputSuppressed;             //0x64
        float m_fPostMenuInputTime;                  //0x68
        bool m_bBlockedLinkAction;                  //0x6C
        float m_fContainerOpenTime;                  //0x70
        float m_fContainerCloseTime;                 //0x74
        float m_fDisabledInputTime;                  //0x78

    private:
        void ResetInputAfterMenu();
        void BeginBriefing();
        void EndBriefing();
        void OpenBriefing(bool activateBeforeEffects);
        void CloseBriefing(bool disabled);
        void CloseIngameMenu();
        void ExecuteAction(const ZActionMenuBase::sActionEntry& entry, bool combine);
        bool OpenContainerMenu(ZOSD* osd, const ZActionMenuBase::sActionEntry& entry);
        void UpdateDisabledMenus(ZOSD* osd);
        void UpdateClosedMenus(ZOSD* osd);
        void UpdateOpenMenus(ZOSD* osd, bool trcOpen);
    };
    RE_VERIFY_OFFSET(ZGui, m_bHolsterScopeRequested, 0x2D);
    RE_VERIFY_OFFSET(ZGui, m_bDisabled, 0x4D);
    RE_VERIFY_OFFSET(ZGui, m_bCameraModeTransition, 0x4E);
    RE_VERIFY_OFFSET(ZGui, m_bMapDisabled, 0x4F);
    RE_VERIFY_OFFSET(ZGui, m_MenuOpenFlags, 0x50);
    RE_VERIFY_OFFSET(ZGui, m_pPostFilterCollection, 0x34);
    RE_VERIFY_OFFSET(ZGui, m_pCameraPostFilter, 0x38);
    RE_VERIFY_OFFSET(ZGui, m_pMenuPostFilter, 0x3C);
    RE_VERIFY_OFFSET(ZGui, m_iSavedPostFilterPrim, 0x40);
    RE_VERIFY_OFFSET(ZGui, m_fPostFilterBlend, 0x44);
    RE_VERIFY_OFFSET(ZGui, m_fPostFilterFadeDirection, 0x48);
    RE_VERIFY_OFFSET(ZGui, m_bInputBlocked, 0x4C);
    RE_VERIFY_OFFSET(ZGui, m_TutorialMenuFlags, 0x51);
    RE_VERIFY_OFFSET(ZGui, m_pInventoryMenu, 0x5C);
    RE_VERIFY_OFFSET(ZGui, m_fEnableTime, 0x60);
    RE_VERIFY_OFFSET(ZGui, m_msgGetInventoryListPtr, 0x52);
    RE_VERIFY_OFFSET(ZGui, m_bPostMenuInputSuppressed, 0x64);
    RE_VERIFY_OFFSET(ZGui, m_fPostMenuInputTime, 0x68);
    RE_VERIFY_OFFSET(ZGui, m_bBlockedLinkAction, 0x6C);
    RE_VERIFY_OFFSET(ZGui, m_fContainerOpenTime, 0x70);
    RE_VERIFY_OFFSET(ZGui, m_fContainerCloseTime, 0x74);
    RE_VERIFY_OFFSET(ZGui, m_fDisabledInputTime, 0x78);
    RE_VERIFY_SIZE(ZGui, 0x7C);
}
