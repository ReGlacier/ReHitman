#pragma once

#include <BloodMoney/Game/CMapIconDraw.h>
#include <BloodMoney/Game/SIconBase.h>
#include <BloodMoney/Game/SMapGroup.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/GUI/CWinEvent.h>
#include <Glacier/GUI/ZWINDOW.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class ISerializerStream;
    class ZGEOM;
    struct ZGEOMREF;
}

namespace Hitman
{
    struct SMapGroup;

    class CIngameMap : public Glacier::CWinEvent<Glacier::ZWINDOW>
    {
    public:
        DECLARE_ROUT_CLASS(CIngameMap, ZWINDOW, IngameMap, 32, 0);

        CIngameMap();
        ~CIngameMap() override;

        bool PostLoad(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void CopyData(const Glacier::ZEventBase* source) override;
        void PostInit() override;
        void Init2() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        void FrameUpdate() override;
        void End() override;

        bool OnCommand(uint32_t command) override;
        bool OnWindowOpen(uint32_t windowId, bool push) override;
        bool OnWindowClose(uint32_t windowId, bool pop) override;
        bool OnKeyDown(uint32_t key) override;
        bool OnKeyUp(uint32_t key) override;

        virtual void AddMapGroup(uint32_t worldGroup, const char* name, uint32_t mapGroup);
        virtual void OpenMap();
        virtual void CloseMap();
        virtual void AddIcon(SIconInstance* icon, bool ignoreDifficulty);
        virtual SIconInstance* GetIcon(uint32_t geomRef);
        virtual void RemoveIcon(SIconInstance* icon);
        virtual SMapText* AddText(const SMapText* text);
        virtual void RemoveText(const SMapText* text);
        virtual void NotifyUpdate(uint32_t hintObject);

        void LoadSaveSelfOnly(Glacier::ISerializerStream& stream, bool saving);
        void ReassignCurrentMapAfterLoad();

    public:
        void GetLegendGroup(Glacier::ZGEOMREF& group);
        void SetLegendGroup(const Glacier::ZGEOMREF& group);

    private:
        void PositionUpdate();
        void ActivateIcons(bool active);
        void InitMapButtons();
        void MapZoomIn();
        void MapZoomOut();
        void MapMove(const Glacier::ZVector2& mousePosition);
        void CloseMapList();
        void OpenMapList();
        void UpdateMapPosition(float x, float y, float scale, bool centerMouse);
        void UpdateIconPositions(float scale);
        bool IsIconVisible(const SIconBase* icon, SMapGroup* mapGroup);
        SMapGroup* GetCurrentMap() const;
        void SetCurrentMap(SMapGroup* mapGroup, bool legend);
        SMapGroup* FindMapGroup(Glacier::ZGEOM* geom);
        void HideAll();
        void SetButtonTextId(uint32_t buttonIndex, const char* textId);
        void InitZoomPanLimits();
        void ScaleSubs();
        void ShowMouse(bool show);

    public:
        Glacier::Action::ZHandle m_ahLegend;
        Glacier::Action::ZHandle m_ahSelect;
        Glacier::Action::ZHandle m_ahCamLeft;
        Glacier::Action::ZHandle m_ahCamRight;
        Glacier::Action::ZHandle m_ahCamUp;
        Glacier::Action::ZHandle m_ahCamDown;
        Glacier::Action::ZHandle m_ahMoveUp;
        Glacier::Action::ZHandle m_ahMoveDown;
        Glacier::Action::ZHandle m_ahPrev;
        Glacier::Action::ZHandle m_ahNext;
        Glacier::Action::ZHandle m_ahMenu;
        Glacier::Action::ZHandle m_ahMap;
        Glacier::ZREF m_rBackgroundCamera;
        Glacier::ZREF m_rMapCamera;
        Glacier::ZREF m_rOverlayCamera;
        Glacier::ZREF m_rIconCamera;
        Glacier::ZREF m_rIconGroup;
        Glacier::ZREF m_rReferenceCamera;
        Glacier::ZREF m_rZoomCursor;
        Glacier::ZREF m_rPanCursor;
        Glacier::ZREF m_rBackgroundGroup;
        Glacier::ZREF m_rOverlayGroup;
        Glacier::ZREF m_rZoomBox;
        Glacier::ZREF m_rSelectionList;
        Glacier::ZREF m_rCurrentMapTitle;
        Glacier::ZREF m_rLegendButton;
        Glacier::REFTAB32 m_rtButtons;
        Glacier::ZREF m_rCompass;
        ::Hitman::SMapGroup* m_pLegendGroup;
        Glacier::ZREF m_rReferenceMap;
        Glacier::REFTAB m_rtGroups;
        int32_t m_iCurrentMapIndexOffset;
        CMapIconDraw* m_pDraw;
        Glacier::REFTAB m_rtIcons;
        Glacier::REFTAB m_rtTexts;
        Glacier::ZVector2 m_v2MapPosition;
        Glacier::ZVector2 m_v2MousePosition;
        Glacier::ZVector3 m_vOldCamPos;
        Glacier::ZVector3 m_vOldZoomBoxPos;
        Glacier::ZVector3 m_vZoomPanMin;
        Glacier::ZVector3 m_vZoomPanMax;
        Glacier::ZMat3x3 m_mBoxMat;
        float m_fZoomBoxStartScale;
        float m_fZoomBoxEndScale;
        float m_fCurrentScale;
        float m_fScalePul;
        Glacier::ZVector2 m_v2SubScale;
        Glacier::ZVector2 m_v2MouseStartPosition;
        float m_fMouseDownTime;
        Glacier::ZGROUP* m_pCurSniperOverlay;
        bool m_bMapListOpen;
        bool m_bShowingLegend;
        bool m_bScopecameraDeactivatedOnWindowOpen;
        bool m_bMouseInside;
        bool m_bMouseMoving;
        bool m_bLMouseDown;
        bool m_bCrossHack;
        bool m_bWasEnable4_3CutOff;
        bool m_bZoom_Pressed;
        bool m_bPan_Pressed;
        RE_ADD_PADDING(2);
        Glacier::ZREF m_sound_Moving;
        uint32_t m_lRemMaxFrameInterval;
        ::Hitman::SMapGroup* m_pCurrentMap;
        ::Hitman::SMapGroup* m_pLastMap;
        Glacier::ZREF m_rTmpMapGroup;
        Glacier::ZREF m_rTmpWorldGroup;
        Glacier::ZREF m_rHintObject;
        Glacier::TIMETYPE m_fHintTimeout;
    };

    RE_VERIFY_SIZE(CIngameMap, 0x2C4);
}
