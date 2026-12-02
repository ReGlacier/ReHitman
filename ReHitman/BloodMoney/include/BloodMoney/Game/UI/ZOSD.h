#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Render/Sprite/SSpriteArray.h>
#include <Glacier/Render/Sprite/SSpriteArrayElementRaw.h>
#include <Glacier/Render/Sprite/SSpriteArrayElementUV.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>
#include <BloodMoney/Game/UI/ZActionMenuBase.h>

namespace Glacier
{
    class ZLINEOBJ;
    class ZWINPIC;
    class ZItemContainer;
}

namespace Hitman
{
    class ZCheatMenu;
    class ZContainerMenu;
    class ZActionMenu;
    class ZDropDisplay;
    class ZInfoDisplay;
    class ZWeaponDisplay;

    class ZOSD : public Glacier::ZSTDOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZOSD, 0x200427u);

        enum OSD_ELEMENT : int32_t
        {
            ACTION_MENU, COMPASS, WEAPON_DISPLAY, HEALTH_BAR, TICKOFF_MARK, INFO_DISPLAY, NONE
        };

        // PC resource records are also supplied by ZSpriteCreator (+0x210).
        struct SSpriteResource
        {
            uint32_t m_lPrimitive;
            int32_t m_iWidth;
            int32_t m_iHeight;
        };

        ZOSD(const char* name, Glacier::ZBaseGeom* baseGeom);
        ~ZOSD() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        void ClassInit() override;
        void ClassInit2() override;
        void ClassFrameUpdate() override;
        bool WantDrawBufferControl() const override;
        bool DrawBufferViewUpdate(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace) override;

        void LoadInit();
        void LoadInit2();
        void LoadInit3();
        void InitElementPositions();
        void CreateSprites();
        void CreateSprite(int spriteId, Glacier::SSpriteArray& array,
            Glacier::SSpriteArrayElementRaw& sprite, float width, float height, char count);
        void UpdateTension();
        void UpdateDisguiseBar();
        void UpdateVisibilityBar();
        void UpdateCompass();
        void UpdateCrosshair();
        void UpdateSubtitles();
        void DrawCompass(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace);
        void DrawDisguiseBar(Glacier::ZDrawBuffer* drawBuffer);
        void UpdateSecOverlay(Glacier::ZDrawBuffer* drawBuffer);
        void SetSecOverlay(float left, float top, float right, float bottom);
        void SetCrosshair(int type, uint32_t color);
        void ShowCrosshair(bool visible);
        void SetCrosshairVisible(bool visible) { ShowCrosshair(visible); }
        void DrawOSD(bool draw, bool lockDrawing, bool force);
        void Disable(bool keepActionMenu);
        void Enable();
        bool ShowPickupMenu(bool show);
        bool ShowActionMenu(bool show);
        bool ShowContainerMenu(bool show, bool placeItem, Glacier::ZItemContainer* container);
        void ShowCheatsMenu(bool show);
        void UserInputCheats(int input);
        void ShowMap(bool show);
        void ShowWeaponDisplay(bool show);
        void UpdateWeaponBullets(int bullets, int spareBullets);
        void ClearWeapon();
        void ForceBriefing();
        void PIPTriedToStartUp(int eventCameraType);
        void EnableOSDElement(int element);
        void AddInfo(const char* message, bool playSound);
        void AddWarning(const char* message, bool playSound);
        void AddHint(const char* message, bool addToQueue, bool playSound, int osdElement, bool notify, const char* tutorialId);
        bool SetSubtitle(const char* text, float duration);
        void ClearSubtitle();
        void SetTension(int interestLevel);
        void SetTensionf(float tension);
        void IncreaseTension(int interestLevel, float amount);
        void ReleaseTension(int interestLevel);
        void AddTickoffMark();
        ZWeaponDisplay* GetWeaponDisplay();
        ZInfoDisplay* GetInfoDisplay() { return m_pInfoDisplay; }
        void ActionGetItem(EHM3ItemType itemType);
        void ActionGetItem(Glacier::ZItem* item);
        void ActionDropItem(Glacier::ZItem* item);
        void ActionPutItem(Glacier::ZItem* item);
        int SetHitpoints(int hitpoints);


        STATIC_CLASS_VAR(ZOSD, int32_t, m_lShowCrosshair);

        bool m_bInitProjection;                         // 0x010
        RE_ADD_PADDING(1);
        bool m_bDrawOSD;
        bool m_bSubtitlesActive;
        bool m_bCrosshairVisible;
        uint8_t m_aReservedVisibility[2];                // 0x015, no PC consumers
        bool m_bDrawPickupMenu;
        bool m_bDrawCheatMenu;
        bool m_bDrawStatus;
        bool m_bShowWeaponDisplay;
        RE_ADD_PADDING(2);
        bool m_bRefreshActionPrompts;                   // 0x01D
        bool m_bDrawActionMenu;
        bool m_bDrawContainerMenu;
        bool m_bForceHideCrosshair;
        bool m_bDrawingLocked;
        RE_ADD_PADDING(2);
        float m_fTopOffset;                             // 0x024
        RE_ADD_PADDING(4);
        float m_fScreenWidth;
        float m_fScreenHeight;
        bool m_bEventsInitialized;
        bool m_bHideCompass;
        RE_ADD_PADDING(2);
        Glacier::ZCAMERA* m_pOSDCamera;
        Glacier::ZGEOM* m_pCompassCamera;
        Glacier::ZVector3 m_vSubtitlePosition;           // 0x040
        Glacier::ZREF m_rSubtitles;
        Glacier::ZREF m_rSubtitleOutline;
        Glacier::ZLINEOBJ* m_pSubtitles;
        Glacier::ZLINEOBJ* m_pSubtitleOutline;
        float m_fSubtitleFade;
        float m_fSubtitleDuration;
        float m_fSubtitleStartTime;
        bool m_bSubtitleFadingIn;
        bool m_bSubtitleAutoClear;
        bool m_bForcedBriefingIsOver;
        RE_ADD_PADDING(1);
        Glacier::ZVector3 m_vCrosshairPosition;          // 0x06C
        Glacier::ZREF m_rUnusedSceneObject;                // retained scene property, not resolved by PC LoadInit
        RE_ADD_PADDING(4);
        Glacier::ZVector3 m_vWeaponDisplayPosition;      // 0x080
        Glacier::ZVector3 m_vWeaponSpritePosition;
        Glacier::ZREF m_rWeaponDisplay;
        ZWeaponDisplay* m_pWeaponDisplay;
        bool m_bNonWeaponItemEquipped;                  // 0x0A0
        RE_ADD_PADDING(3);
        int32_t m_iWeaponSprite;
        Glacier::ZVector3 m_pInfoPos;
        Glacier::ZREF m_rInfoDisplay;
        ZInfoDisplay* m_pInfoDisplay;
        float m_fCurrentHitpointsFactor;
        Glacier::ZREF m_rHealthFrame;
        Glacier::ZWINPIC* m_pHealthFrame;
        Glacier::ZREF m_rCompassFrame;
        Glacier::ZREF m_arCompassLabels[8];             // 0x0CC, front/outline scene references
        Glacier::ZLINEOBJ* m_apCompassLabels[4];        // 0x0EC, reordered in InitElementPositions
        Glacier::ZLINEOBJ* m_apCompassOutlines[4];
        Glacier::ZVector3 m_avCompassLabelPositions[4]; // 0x10C
        float m_fCompassCenterX;
        Glacier::ZWINPIC* m_pCompassFrame;
        Glacier::ZVector3 m_vCompassPosition;
        Glacier::ZVector3 m_vCompassFramePosition;
        float m_fCompassTextureOffset;
        bool m_bDisguiseTensionCapped;
        RE_ADD_PADDING(3);
        float m_fDisplayedTension;
        float m_fTargetTension;
        bool m_bTensionDecaying;
        RE_ADD_PADDING(3);
        int32_t m_aActorTensionLevels[6];
        float m_fTargetDisguise;
        float m_fDisplayedDisguise;
        float m_fTargetVisibility;
        float m_fDisplayedVisibility;
        Glacier::ZREF m_rMapWindow;
        Glacier::ZVector3 m_pCheatsPos;
        Glacier::ZREF m_rCheatsMenu;
        ZCheatMenu* m_pCheatsMenu;
        Glacier::ZVector3 m_pPickupMenuPos;
        Glacier::ZREF m_rPickupMenu;
        ZActionMenuBase* m_pPickupMenu;
        Glacier::ZVector3 m_pDropDisplayPos;
        Glacier::ZREF m_rDropDisplay;
        ZDropDisplay* m_pDropDisplay;
        Glacier::ZVector3 m_pActionMenuPos;
        Glacier::ZREF m_rActionMenu;
        ZActionMenu* m_pActionMenu;
        Glacier::ZVector3 m_pContainerMenuPos;
        Glacier::ZREF m_rContainerMenu;
        ZContainerMenu* m_pContainerMenu;
        Glacier::ZSDOwner m_SoundDef;                    // 0x200
        SSpriteResource m_aSpriteResources[17];          // 0x210
        const SSpriteResource* m_pSpriteResources;       // 0x2DC, borrowed or inline
        Glacier::SSpriteArray m_WeaponSpriteArray;       // 0x2E0
        Glacier::SSpriteArrayElementUV m_WeaponSprite;
        Glacier::SSpriteArray m_HealthSpriteArray;       // 0x314
        Glacier::SSpriteArrayElementRaw m_HealthSprite;
        Glacier::ZVector3 m_vHealthPosition;             // 0x394
        Glacier::ZVector3 m_vHealthFramePosition;
        Glacier::SSpriteArray m_DisguiseSpriteArray;     // 0x3AC
        Glacier::SSpriteArrayElementRaw m_DisguiseSprite;
        Glacier::ZVector3 m_vDisguisePosition;           // 0x42C
        float m_fLastTensionDecreaseTime;
        Glacier::SSpriteArray m_CompassSpriteArray;      // 0x43C
        Glacier::SSpriteArrayElementRaw m_CompassSprite;
        Glacier::SSpriteArray m_SecOverlaySpriteArray;   // 0x4BC
        Glacier::SSpriteArrayElementRaw m_SecOverlaySprite;
        Glacier::SSpriteArray m_StatusSpriteArray;       // 0x53C
        Glacier::SSpriteArrayElementRaw m_StatusSprite;
        Glacier::SSpriteArray m_VisibilitySpriteArray;   // 0x5BC
        Glacier::SSpriteArrayElementRaw m_VisibilitySprite;
        Glacier::SSpriteArray m_CrosshairSpriteArray;    // 0x63C
        Glacier::SSpriteArrayElementRaw m_CrosshairSprite;
        uint32_t m_aSpriteTextures[128];                 // 0x6BC, RTP uint[128]
        Glacier::ZVector3 m_vProjectionOrigin;          // 0x8BC
        float m_fHealthBarScaleX;
        float m_fHealthBarScaleY;
        float m_fPixelScaleX;
        float m_fPixelScaleY;
        float m_fDrawBufferWidth;
        float m_fDrawBufferHeight;
        float m_fSecOverlayLeft;
        float m_fSecOverlayTop;
        float m_fSecOverlayRight;
        float m_fSecOverlayBottom;
        int32_t m_iTutorialHighlightType;
        float m_fTutorialBlinkTime;
        bool m_bTutorialBlinkOn;
        bool m_bClearTutorialHint;
        RE_ADD_PADDING(2);

    private:
        Glacier::ZVector3 ProjectOSDPosition(const Glacier::ZVector3& position) const;
        void DrawHealthBar(Glacier::ZDrawBuffer* drawBuffer);
        void DrawWeaponSprite(Glacier::ZDrawBuffer* drawBuffer, int spriteId);
        void DrawActionMenus(Glacier::ZDrawBuffer* drawBuffer, Glacier::ZCameraSpace* cameraSpace,
            const Glacier::ZMat3x3& transform);
    };

    RE_VERIFY_SIZE(ZOSD::SSpriteResource, 0xC);
    RE_VERIFY_OFFSET(ZOSD, m_bDrawOSD, 0x12);
    RE_VERIFY_OFFSET(ZOSD, m_bRefreshActionPrompts, 0x1D);
    RE_VERIFY_OFFSET(ZOSD, m_bDrawingLocked, 0x21);
    RE_VERIFY_OFFSET(ZOSD, m_pOSDCamera, 0x38);
    RE_VERIFY_OFFSET(ZOSD, m_pSubtitles, 0x54);
    RE_VERIFY_OFFSET(ZOSD, m_fSubtitleDuration, 0x60);
    RE_VERIFY_OFFSET(ZOSD, m_bSubtitleFadingIn, 0x68);
    RE_VERIFY_OFFSET(ZOSD, m_vWeaponDisplayPosition, 0x80);
    RE_VERIFY_OFFSET(ZOSD, m_pWeaponDisplay, 0x9C);
    RE_VERIFY_OFFSET(ZOSD, m_iWeaponSprite, 0xA4);
    RE_VERIFY_OFFSET(ZOSD, m_apCompassLabels, 0xEC);
    RE_VERIFY_OFFSET(ZOSD, m_avCompassLabelPositions, 0x10C);
    RE_VERIFY_OFFSET(ZOSD, m_fDisplayedTension, 0x164);
    RE_VERIFY_OFFSET(ZOSD, m_fTargetTension, 0x168);
    RE_VERIFY_OFFSET(ZOSD, m_bTensionDecaying, 0x16C);
    RE_VERIFY_OFFSET(ZOSD, m_aActorTensionLevels, 0x170);
    RE_VERIFY_OFFSET(ZOSD, m_fTargetDisguise, 0x188);
    RE_VERIFY_OFFSET(ZOSD, m_pPickupMenu, 0x1C0);
    RE_VERIFY_OFFSET(ZOSD, m_pDropDisplay, 0x1D4);
    RE_VERIFY_OFFSET(ZOSD, m_pActionMenu, 0x1E8);
    RE_VERIFY_OFFSET(ZOSD, m_SoundDef, 0x200);
    RE_VERIFY_OFFSET(ZOSD, m_aSpriteResources, 0x210);
    RE_VERIFY_OFFSET(ZOSD, m_pSpriteResources, 0x2DC);
    RE_VERIFY_OFFSET(ZOSD, m_WeaponSpriteArray, 0x2E0);
    RE_VERIFY_OFFSET(ZOSD, m_HealthSpriteArray, 0x314);
    RE_VERIFY_OFFSET(ZOSD, m_DisguiseSpriteArray, 0x3AC);
    RE_VERIFY_OFFSET(ZOSD, m_fLastTensionDecreaseTime, 0x438);
    RE_VERIFY_OFFSET(ZOSD, m_CompassSpriteArray, 0x43C);
    RE_VERIFY_OFFSET(ZOSD, m_SecOverlaySpriteArray, 0x4BC);
    RE_VERIFY_OFFSET(ZOSD, m_CrosshairSpriteArray, 0x63C);
    RE_VERIFY_OFFSET(ZOSD, m_aSpriteTextures, 0x6BC);
    RE_VERIFY_OFFSET(ZOSD, m_vProjectionOrigin, 0x8BC);
    RE_VERIFY_OFFSET(ZOSD, m_fHealthBarScaleX, 0x8C8);
    RE_VERIFY_OFFSET(ZOSD, m_iTutorialHighlightType, 0x8F0);
    RE_VERIFY_SIZE(ZOSD, 0x8FC);
}
