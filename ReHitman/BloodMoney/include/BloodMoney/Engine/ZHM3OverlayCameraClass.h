#pragma once

#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class IView;
    class ZGROUP;
    class ZWINPIC;
}

namespace Hitman
{
    class ZSaveGame;
    class ZLoadGame;

    class ZHM3ScopeNumberDisplay;

    class ZHM3OverlayCameraClass : public Glacier::ZCAMERA
    {
    public:
        enum EOverlayType : int32_t
        {
            eOverlay_Sniper = 1,
            eOverlay_Binocular = 2,
            eOverlay_Keyhole = 3,
            eOverlay_Closet = 4,
            eOverlay_EventCamera = 5,
        };

        enum EBorderType : int32_t
        {
            eBorder_Horizontal = 0,
            eBorder_Vertical = 1,
        };

        virtual bool Save(ZSaveGame* pSaveGame);
        virtual bool Load(ZLoadGame* pLoadGame);

        void ActivateOverlay(EOverlayType eOverlay, Glacier::IView* pView);
        void DeactivateOverlay(Glacier::IView* pView);
        void SetViewSize(float fX, float fY, float fWidth, float fHeight);
        void SetOverlaySurfaceHidden(bool bHidden);
        void SetOverlaySurfaceSize(float fWidth, float fHeight);

        RE_ADD_PADDING(4);
        Glacier::ZMSGID m_msgGetFrameNr;          //0x190
        Glacier::ZMSGID m_msgActivate;            //0x192
        Glacier::ZGROUP* m_pActiveOverlay;        //0x194
        bool m_bUseEaseIn;                        //0x198
        RE_ADD_PADDING(3);
        float m_fOverlayDistance;                 //0x19C
        float m_fOverlayEaseInDistance;           //0x1A0
        float m_fOverlayBumpDistance;             //0x1A4
        Glacier::ZGROUP* m_pSniperOverlay;        //0x1A8
        Glacier::ZGROUP* m_pKeyholeOverlay;       //0x1AC
        Glacier::ZGROUP* m_pBinocularOverlay;     //0x1B0
        Glacier::ZGROUP* m_pClosetOverlay;        //0x1B4
        Glacier::ZGROUP* m_pEventCameraOverlay;   //0x1B8
        uint32_t m_ViewSize[4];                   //0x1BC
        Glacier::ZWINPIC* m_pBorderSeparator;     //0x1CC
        Glacier::ZWINPIC* m_pBorderTopLeft;       //0x1D0
        Glacier::ZWINPIC* m_pBorderBottomRight;   //0x1D4
        EBorderType m_eBorderType;                //0x1D8
        Glacier::ZGROUP* m_pShutter;              //0x1DC
        Glacier::ZGROUP* m_pSniperShutter;        //0x1E0
        Glacier::ZGROUP* m_pRotateGroup;          //0x1E4
        ZHM3ScopeNumberDisplay* m_pDistanceDigitsGroup; //0x1E8
        ZHM3ScopeNumberDisplay* m_pZoomDigitsGroup;     //0x1EC
        Glacier::ZMat3x3 m_mShutterOffset;        //0x1F0
        Glacier::ZVector3 m_vShutterOffset;       //0x214
        bool m_bZoomShutterActive;                //0x220
        RE_ADD_PADDING(3);
        int32_t m_iChangeFOVStatus;               //0x224
    };

    RE_VERIFY_SIZE(ZHM3OverlayCameraClass, 0x228);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_msgGetFrameNr, 0x190);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_msgActivate, 0x192);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pActiveOverlay, 0x194);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_bUseEaseIn, 0x198);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_fOverlayDistance, 0x19C);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_fOverlayEaseInDistance, 0x1A0);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_fOverlayBumpDistance, 0x1A4);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pSniperOverlay, 0x1A8);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pKeyholeOverlay, 0x1AC);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pBinocularOverlay, 0x1B0);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pClosetOverlay, 0x1B4);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pEventCameraOverlay, 0x1B8);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_ViewSize, 0x1BC);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pBorderSeparator, 0x1CC);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pBorderTopLeft, 0x1D0);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pBorderBottomRight, 0x1D4);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_eBorderType, 0x1D8);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pShutter, 0x1DC);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pSniperShutter, 0x1E0);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pRotateGroup, 0x1E4);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pDistanceDigitsGroup, 0x1E8);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_pZoomDigitsGroup, 0x1EC);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_mShutterOffset, 0x1F0);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_vShutterOffset, 0x214);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_bZoomShutterActive, 0x220);
    RE_VERIFY_OFFSET(ZHM3OverlayCameraClass, m_iChangeFOVStatus, 0x224);
}
