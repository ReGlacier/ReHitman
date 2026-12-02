#pragma once

#include <Glacier/Runtime/Macro.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraColi.h>
#include <BloodMoney/Engine/ZHM3CameraSpring.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>

namespace Hitman
{
	/// PC hm3camera.cpp. SplitCam-style camera: position/look-at offsets attached to
	/// world geoms (optionally to an IK bone), with a spring damper and a collision
	/// boom that pulls the camera in when the segment is blocked.
	/// Primary vtable `0x78EC00` (11 slots), cBase vtable `0x78EBC8` (13 slots).
	class ZHM3CameraPositional : public ZHM3CameraBase
	{
	public:
		//static
		STATIC_CLASS_VAR(ZHM3CameraPositional, Glacier::RTP::ZPropertyInfo, Info);

		//vftable
		// Update (PC slot 5) is an empty stub 0x4715C0; pure in the project base,
		// so the empty override just reproduces it. UpdateInput (slot 9) stays inherited.
		void Update() override;
		void UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos) override;
		void Deactivate() override;
		// RTP::cBase
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override;

		//methods
		ZHM3CameraPositional(ZHM3Camera* pMainCamera);

		//data
		Glacier::ZGEOM* m_pGeom;       //0x20 followed geom (owning the camera position offset)
		Glacier::ZGEOM* m_pLookAtGeom; //0x24 look-at geom (owning the focus offset)
		int m_nNodeIndex;              //0x28 IK node index, 1023 = none (serialized as the ZSDOwner int property)
		Glacier::Vector3 m_vPositionPos; //0x2C camera position offset (local to m_pGeom / root)
		Glacier::Vector3 m_vFocusPos;    //0x38 focus (look-at) offset (local to m_pLookAtGeom / root)
		Glacier::Matrix3x3 m_mMat;       //0x44 cached matrix for the IK-bone mode freeze
		Glacier::Vector3 m_vPos;         //0x68 cached position for the IK-bone mode freeze
		ZHM3CameraSpring m_Spring;     //0x74 (0x2C)
		ZHM3CameraColi m_Coli;         //0xA0 (0x124)
		bool m_bModeFlag;              //0x1C4 last id popped from the external mode stack was 7
		bool m_bUseCollision;          //0x1C5 ctor: true, gates the CheckColi pull-in
		RE_ADD_PADDING(2);
		Glacier::Animation::ActiveAnimation* m_pModeAnimation; //0x1C8 animation frame gates cut pops
		ZHM3Camera::SCameraCutStack* m_pCameraCuts;            //0x1CC external camera-cut stack
	};
	RE_VERIFY_SIZE(ZHM3CameraPositional, 0x1D0);
	RE_VERIFY_OFFSET(ZHM3CameraPositional, m_nNodeIndex, 0x28);
	RE_VERIFY_OFFSET(ZHM3CameraPositional, m_vPositionPos, 0x2C);
	RE_VERIFY_OFFSET(ZHM3CameraPositional, m_vFocusPos, 0x38);
	RE_VERIFY_OFFSET(ZHM3CameraPositional, m_mMat, 0x44);
	RE_VERIFY_OFFSET(ZHM3CameraPositional, m_vPos, 0x68);
	RE_VERIFY_OFFSET(ZHM3CameraPositional, m_Spring, 0x74);
	RE_VERIFY_OFFSET(ZHM3CameraPositional, m_Coli, 0xA0);
	RE_VERIFY_OFFSET(ZHM3CameraPositional, m_bModeFlag, 0x1C4);
	RE_VERIFY_OFFSET(ZHM3CameraPositional, m_bUseCollision, 0x1C5);
	RE_VERIFY_OFFSET(ZHM3CameraPositional, m_pModeAnimation, 0x1C8);
	RE_VERIFY_OFFSET(ZHM3CameraPositional, m_pCameraCuts, 0x1CC);
}
