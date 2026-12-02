#pragma once

#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <BloodMoney/Engine/ZHM3CameraClass.h>
#include <BloodMoney/Engine/ZHM3CameraBaseFunc.h>

namespace Glacier::Animation
{
    struct ActiveAnimation;
}

namespace Hitman
{
    class ZHM3OverlayCameraClass;

    enum EEventCameraType : int32_t
    {
        eEventCamera_TwoActor = 1,
        eEventCamera_OrbitLeft = 2,
        eEventCamera_Follow = 3,
        eEventCamera_OrbitRight = 4,
        eEventCamera_Overlay = 5,
        eEventCamera_GeomTransform = 6,
        eEventCamera_LookBetween = 7,
        eEventCamera_TimedFollow = 8,
        eEventCamera_Descending = 9,
        eEventCamera_Forward = 10,
        eEventCamera_FollowCenter = 11,
    };

    enum EViewPosition : uint8_t
    {
        eViewPosition_Default = 0,
        eViewPosition_Horizontal = 1,
        eViewPosition_Vertical = 2,
    };

    struct SEventCamEntry
    {
        EEventCameraType m_eType;       //0x00
        int32_t m_iId;                  //0x04
        Glacier::ZGEOM* m_pGeom;        //0x08
        Glacier::ZGEOM* m_pGeom2;       //0x0C
        Glacier::ZVector3 m_vPosition;  //0x10
        int32_t m_iBoneId;              //0x1C
        EViewPosition m_eViewPosition;  //0x20
        RE_ADD_PADDING(3);
        float m_fEventActivateTime;     //0x24
        float m_fEventDeactivateTime;   //0x28
        float m_fCurDist;               //0x2C
        float m_fAnglePitch;            //0x30
        float m_fAngleYaw;              //0x34
        float m_fFov;                   //0x38
        bool m_bSecOverlay;             //0x3C
        RE_ADD_PADDING(3);
        Glacier::ZVector3 m_vCamera;     //0x40
        Glacier::ZMat3x3 m_mCamera;     //0x4C
    };

    RE_VERIFY_SIZE(SEventCamEntry, 0x70);
    RE_VERIFY_OFFSET(SEventCamEntry, m_eType, 0x00);
    RE_VERIFY_OFFSET(SEventCamEntry, m_iId, 0x04);
    RE_VERIFY_OFFSET(SEventCamEntry, m_pGeom, 0x08);
    RE_VERIFY_OFFSET(SEventCamEntry, m_pGeom2, 0x0C);
    RE_VERIFY_OFFSET(SEventCamEntry, m_vPosition, 0x10);
    RE_VERIFY_OFFSET(SEventCamEntry, m_iBoneId, 0x1C);
    RE_VERIFY_OFFSET(SEventCamEntry, m_eViewPosition, 0x20);
    RE_VERIFY_OFFSET(SEventCamEntry, m_fEventActivateTime, 0x24);
    RE_VERIFY_OFFSET(SEventCamEntry, m_fEventDeactivateTime, 0x28);
    RE_VERIFY_OFFSET(SEventCamEntry, m_fCurDist, 0x2C);
    RE_VERIFY_OFFSET(SEventCamEntry, m_fAnglePitch, 0x30);
    RE_VERIFY_OFFSET(SEventCamEntry, m_fAngleYaw, 0x34);
    RE_VERIFY_OFFSET(SEventCamEntry, m_fFov, 0x38);
    RE_VERIFY_OFFSET(SEventCamEntry, m_bSecOverlay, 0x3C);
    RE_VERIFY_OFFSET(SEventCamEntry, m_vCamera, 0x40);
    RE_VERIFY_OFFSET(SEventCamEntry, m_mCamera, 0x4C);

    class ZHM3CameraEventCameraClass : public ZHM3CameraClass, public ZHM3CameraBaseFunc
    {
    public:
        DECLARE_GEOM_CLASS(ZHM3CameraEventCameraClass, 0x400443u);

        ~ZHM3CameraEventCameraClass() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void CopyData(const Glacier::ZGEOM* Source) override;
        void ClassInit2() override;
        void PostClassInit2() override;
        void ClassFrameUpdate() override;
        void InitializeView() override;
        bool IsActive() override;
        void AddAlwaysDrawGeom(const Glacier::ZBaseGeom* pBaseGeom) override;
        Glacier::ZGEOM* CameraGeom() override;

        virtual void PushEvent();
        virtual int32_t PushEvent(Glacier::ZGEOM* pGeom);
        virtual int32_t PushEvent(Glacier::ZGEOM* pGeom, EEventCameraType eType,
            Glacier::Animation::ActiveAnimation* pAnim, Glacier::ZGEOM* pGeom2,
            const Glacier::ZVector3* pPosition, EViewPosition eViewPosition);
        virtual int32_t PopEventById(int32_t iEventId);

        ZHM3CameraEventCameraClass(const char* psName, Glacier::ZBaseGeom* pBaseGeom);
        void HideEventCamera();
        void ClearEvents(); // PC 0x5E9BF0 thunk / 0x5E9B80 body
        void ShowEventCamera();
        bool IsEventCameraActive() const;
        void SetPipCamEnabled(bool bEnabled);

        void GetOverlayCameraProperty(Glacier::ZGEOMREF& rOverlayCamera);
        void SetOverlayCameraProperty(const Glacier::ZGEOMREF& rOverlayCamera);

    private:
        void ActivateEventCamera();
        void ApplyPipViewport(float fX, float fY, float fWidth, float fHeight);
        void ApplyStackEntry(const SEventCamEntry& entry);
        void ApplyPreparedStackEntry(SEventCamEntry& entry);
        void PrepareStackEntry(SEventCamEntry& entry);
        bool AvoidCameraCollision(Glacier::ZGEOM* pGeom, const Glacier::ZVector3& vLookAt,
            Glacier::ZVector3& vCamera, int32_t iDepth);
        void CleanupPoppedEntry(const SEventCamEntry& entry);
        void DebugDrawPipRect(float fX, float fY, float fWidth, float fHeight);
        void ExchangeStackEntry(Glacier::ISerializerStream& stream, SEventCamEntry& entry);
        void HideAllEvents();
        int32_t FindStackEntryById(int32_t iId) const;
        int32_t PushStackEntry(const SEventCamEntry& entry, float fPriority);
        void RemoveStackEntryAt(int32_t iIndex);
        void RepushActiveEvent();
        void SetCameraTransform(const Glacier::ZMat3x3& mMat, const Glacier::ZVector3& vPos);
        void SetCameraLookAt(const Glacier::ZVector3& vCamera, const Glacier::ZVector3& vLookAt);
        void UpdatePipAnimation();
        bool EventAnimationFinished(Glacier::Animation::ActiveAnimation* pAnimation,
            float fTime, float fWeight, unsigned int iEventId);

    public:
        union
        {
            struct
            {
                uint8_t m_bEventCameraActive;  //0x1BC
                bool m_bPipCamEnabled;         //0x1BD
                RE_ADD_PADDING(2);
            };
            int32_t m_lEventCameraState;
        };
        int32_t m_lNextEventId;        //0x1C0
        union
        {
            Glacier::IView* m_pEventView;  //0x1C4
            int32_t m_lEventViewHandle;
        };
        union
        {
            uint32_t m_ViewPort[4];        //0x1C8
            struct
            {
                int32_t m_iViewportX;
                int32_t m_iViewportY;
                int32_t m_iViewportRight;
                int32_t m_iViewportBottom;
            };
        };
        int32_t m_lPipAnimStartTime;       //0x1D8
        int32_t m_lEventDeactivateTime;    //0x1DC
        float m_fCurrentDistance;          //0x1E0
        ZHM3OverlayCameraClass* m_pOverlayCamera; //0x1E4
        Glacier::ZBaseGeom* m_pCameraAddAlwaysDrawGeom; //0x1E8
        EViewPosition m_ePipAnimMode;  //0x1EC
        RE_ADD_PADDING(3);
        int32_t m_lStackSize;          //0x1F0
        SEventCamEntry m_Stack[10];    //0x1F4
        union
        {
            float m_fStackPrio[10];        //0x654
            struct
            {
                float m_aStackPriorityPrefix[9];
                float m_fLastStackPriority;
            };
        };
        union
        {
            float m_vPipRect[4];           //0x67C
            struct
            {
                float m_fPipLeft;
                float m_fPipTop;
                float m_fPipRight;
                float m_fPipBottom;
            };
        };
        float m_fPipAnimProgress;      //0x68C
        uint8_t m_bDebugShowPipRect;   //0x690
        bool m_bHidden;                //0x691
        RE_ADD_PADDING(2);
        int32_t m_lHiddenCounter;      //0x694
        uint32_t m_ScissorRect[4];     //0x698
    };

    RE_VERIFY_SIZE(ZHM3CameraEventCameraClass, 0x6A8);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_fAngleYaw, 0x1B0);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_fAnglePitch, 0x1B4);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_fAngleRoll, 0x1B8);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_lEventCameraState, 0x1BC);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_bEventCameraActive, 0x1BC);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_bPipCamEnabled, 0x1BD);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_lNextEventId, 0x1C0);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_pEventView, 0x1C4);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_lEventViewHandle, 0x1C4);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_ViewPort, 0x1C8);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_iViewportX, 0x1C8);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_iViewportY, 0x1CC);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_iViewportRight, 0x1D0);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_iViewportBottom, 0x1D4);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_lPipAnimStartTime, 0x1D8);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_lEventDeactivateTime, 0x1DC);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_fCurrentDistance, 0x1E0);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_pOverlayCamera, 0x1E4);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_pCameraAddAlwaysDrawGeom, 0x1E8);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_ePipAnimMode, 0x1EC);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_lStackSize, 0x1F0);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_Stack, 0x1F4);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_fStackPrio, 0x654);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_aStackPriorityPrefix, 0x654);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_fLastStackPriority, 0x678);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_vPipRect, 0x67C);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_fPipLeft, 0x67C);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_fPipTop, 0x680);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_fPipRight, 0x684);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_fPipBottom, 0x688);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_fPipAnimProgress, 0x68C);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_bDebugShowPipRect, 0x690);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_bHidden, 0x691);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_lHiddenCounter, 0x694);
    RE_VERIFY_OFFSET(ZHM3CameraEventCameraClass, m_ScissorRect, 0x698);
}
