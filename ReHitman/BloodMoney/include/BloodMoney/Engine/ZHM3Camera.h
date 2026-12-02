#pragma once

#include <Glacier/Camera/ZBaseCamera.h>
#include <Glacier/RTP/PropertyTypes.h>

namespace Hitman
{
    // fwds
    class ZHM3CameraBase;
    class ZHM3CameraScope;
    class ZHM3Camera1stPerson;
    class ZHM3CameraConsole;
    class ZHM3CameraObservation;
    class ZHM3CameraBullet;
    class ZHM3CameraPositional;
    class ZHM3CameraDialog;
    class ZHM3CameraBinocular;
    class ZHM3OverlayCameraClass;

	/// Camera mode ids (PC hm3camera.cpp ECameraMode).
	/// 1 = console/3rd person, 2 = 1st person, 3 = scope, 4 = keyhole observation,
	/// 5 = hide-closet observation, 6 = bullet, 7 = positional, 8 = dialog, 9 = binoculars.
	enum ECameraMode : int
	{
		eCameraMode_None = 0,
		eCameraMode_Console = 1,
		eCameraMode_1stPerson = 2,
		eCameraMode_Scope = 3,
		eCameraMode_Keyhole = 4,
		eCameraMode_HideCloset = 5,
		eCameraMode_Bullet = 6,
		eCameraMode_Positional = 7,
		eCameraMode_Dialog = 8,
		eCameraMode_Binocular = 9,
	};

	/// The main HM3 camera controller event (PC hm3camera.cpp).
	/// Owns the eight switchable sub-cameras plus the overlay/secondary camera objects and
	/// drives the active camera mode stack. See ZHM3CameraBase-derived classes for the modes.
	class ZHM3Camera : public Glacier::ZBaseCamera
	{
	public:
		// RTTI
		DECLARE_ROUT_CLASS(ZHM3Camera, ZCAMERA, HM3Camera, 304, 1001);

		// vftable
		void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
		void Init() override;
		void Init2() override;
		void PostInit2() override;
		void FrameUpdate() override;
		void End() override;
		// ZBaseCamera
		bool Is1stPerson() override;
		void ActivateCamera(int eCameraMode);
		void DeactivateCamera() override;
		// ZHM3Camera
		virtual bool IsActive();

		// methods
		ZHM3Camera();
		void CreateSubCameras();
		void ActivateCurrentCameraMode();
		void DeactivateCurrentCameraMode();
		void SetCameraMode(ECameraMode eMode);
		void PushCameraMode(ECameraMode eMode);
		void PopCameraMode(ECameraMode eMode);
		Glacier::ZGEOM* FollowGeom();
		void GetFollowGeomRootPoint(Glacier::Vector3& vOut, bool bArg);
		void GetCameraFocalPoint(Glacier::Vector3& vFocalPoint);
		void SetObservationMatPos(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos);
		int SetupDialogCamera(Glacier::ZREF listenerRef, Glacier::ZREF speakerRef); // PC 0x5DEEE0
		void SwapDialogCameraActors(); // PC 0x5DEF00
		void PushFOV(float fFov);
		void PopFOV();
		void HandleRemoveActorsFromCameraView(Glacier::Vector3& vPos);
		void RemoveAlwaysDrawGeom();
		void SetPositionalCameraFocusPos(Glacier::Vector3& vFocusPos);
		void SetPositionalCameraPositionPos(Glacier::Vector3& vPositionPos);
		void SetAndActivatePositionalCamera(Glacier::Vector3& vPositionPos, Glacier::Vector3& vFocusPos);
		void SetAndActivatePositionalCameraFollowCameraBone(Glacier::ZLNKOBJ* pGeom, Glacier::Animation::ActiveAnimation* pAnim);
		void ActivateOverlay(int eOverlay);
		void DeactivateOverlay();
		void RejectCameraReferenceRead(Glacier::ZGEOMREF& reference);
		void SetOverlayCameraProperty(const Glacier::ZGEOMREF& reference);
		void SetScopeCameraClassGeomProperty(const Glacier::ZGEOMREF& reference);
		void ApplyCameraTransform();
		void AlignToLookAtPoint(const Glacier::Vector3& vLookAtPoint); // PC 0x5EF6B0

		struct SCameraFovStack
		{
			uint32_t m_nCount;
			float m_aValues[5];
			float m_aSortValues[5];
		};
		RE_VERIFY_SIZE(SCameraFovStack, 0x2C);
		RE_VERIFY_OFFSET(SCameraFovStack, m_nCount, 0x00);
		RE_VERIFY_OFFSET(SCameraFovStack, m_aValues, 0x04);
		RE_VERIFY_OFFSET(SCameraFovStack, m_aSortValues, 0x18);

		struct SCameraCutStack
		{
			int32_t m_nCount;
			int32_t m_aModes[5];
			float m_aFrames[5];
		};
		RE_VERIFY_SIZE(SCameraCutStack, 0x2C);
		RE_VERIFY_OFFSET(SCameraCutStack, m_nCount, 0x00);
		RE_VERIFY_OFFSET(SCameraCutStack, m_aModes, 0x04);
		RE_VERIFY_OFFSET(SCameraCutStack, m_aFrames, 0x18);

		// members
		Glacier::Vector3 m_vPos;                    //0x40
		Glacier::Matrix3x3 m_mMat;                  //0x4C
		int m_eCameraMode;                          //0x70 camera behavior selector consulted by the sub-cameras
		float m_fAngleYaw;                          //0x74
		float m_fAnglePitch;                        //0x78
		float m_fAngleRoll;                         //0x7C
		Glacier::Vector3 m_vPoseOffset;             //0x80
		Glacier::Vector3 m_vCurrentLookAtPoint;     //0x8C
		ZHM3CameraBase* m_pActiveSubCamera;         //0x98
		ZHM3CameraScope* m_pCameraScope;            //0x9C
		ZHM3Camera1stPerson* m_pCamera1stPerson;    //0xA0
		ZHM3CameraConsole* m_pCameraConsole;        //0xA4
		ZHM3CameraObservation* m_pCameraObservation; //0xA8
		ZHM3CameraBullet* m_pCameraBullet;          //0xAC
		ZHM3CameraPositional* m_pCameraPositional;  //0xB0
		ZHM3CameraDialog* m_pCameraDialog;          //0xB4
		ZHM3CameraBinocular* m_pCameraBinocular;    //0xB8
		ZHM3OverlayCameraClass* m_pOverlayCamera;   //0xBC
		Glacier::ZCAMERA* m_pSecondaryCamera;       //0xC0 optional second camera geom (scope/binocular zoom target)
		bool m_bIsActive;                           //0xC4
		bool m_bOverlayDisabled;                    //0xC5
		Glacier::uint m_dwSnapFlags;                //0xC8 (byte1 = restore geom TM on mode exit)
		const char* m_pszTag;                       //0xCC
		ECameraMode m_eActiveMode;                  //0xD0 current camera mode (ctor: eCameraMode_Console)
		int m_aModeStack[4];                        //0xD4 LIFO of pushed modes (top at [0])
		SCameraFovStack m_CameraFovStack;           //0xE4
		SCameraCutStack m_CameraCuts;               //0x110
		Glacier::ZMSGID m_MsgCameraModeExit;        //0x13C
		Glacier::ZGEOM* m_pModeExitDispatcher;      //0x140 dispatches m_MsgCameraModeExit on mode change
		Glacier::ZBaseGeom* m_pAlwaysDrawGeom;      //0x144 positional camera-bone geom
		float m_fExitTimer;                         //0x148 (ctor: -1.0)
	};
	RE_VERIFY_SIZE(ZHM3Camera, 0x14C);
	RE_VERIFY_OFFSET(ZHM3Camera, m_vPos, 0x40);
	RE_VERIFY_OFFSET(ZHM3Camera, m_mMat, 0x4C);
	RE_VERIFY_OFFSET(ZHM3Camera, m_eCameraMode, 0x70);
	RE_VERIFY_OFFSET(ZHM3Camera, m_fAngleYaw, 0x74);
	RE_VERIFY_OFFSET(ZHM3Camera, m_fAnglePitch, 0x78);
	RE_VERIFY_OFFSET(ZHM3Camera, m_fAngleRoll, 0x7C);
	RE_VERIFY_OFFSET(ZHM3Camera, m_vPoseOffset, 0x80);
	RE_VERIFY_OFFSET(ZHM3Camera, m_vCurrentLookAtPoint, 0x8C);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pActiveSubCamera, 0x98);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pCameraScope, 0x9C);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pCamera1stPerson, 0xA0);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pCameraConsole, 0xA4);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pCameraObservation, 0xA8);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pCameraBullet, 0xAC);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pCameraPositional, 0xB0);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pCameraDialog, 0xB4);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pCameraBinocular, 0xB8);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pOverlayCamera, 0xBC);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pSecondaryCamera, 0xC0);
	RE_VERIFY_OFFSET(ZHM3Camera, m_bIsActive, 0xC4);
	RE_VERIFY_OFFSET(ZHM3Camera, m_bOverlayDisabled, 0xC5);
	RE_VERIFY_OFFSET(ZHM3Camera, m_dwSnapFlags, 0xC8);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pszTag, 0xCC);
	RE_VERIFY_OFFSET(ZHM3Camera, m_eActiveMode, 0xD0);
	RE_VERIFY_OFFSET(ZHM3Camera, m_aModeStack, 0xD4);
	RE_VERIFY_OFFSET(ZHM3Camera, m_CameraFovStack, 0xE4);
	RE_VERIFY_OFFSET(ZHM3Camera, m_CameraCuts, 0x110);
	RE_VERIFY_OFFSET(ZHM3Camera, m_MsgCameraModeExit, 0x13C);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pModeExitDispatcher, 0x140);
	RE_VERIFY_OFFSET(ZHM3Camera, m_pAlwaysDrawGeom, 0x144);
	RE_VERIFY_OFFSET(ZHM3Camera, m_fExitTimer, 0x148);
}
