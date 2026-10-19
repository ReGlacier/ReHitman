#pragma once

#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZREF.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>

namespace Hitman
{
	/// PC hm3camera.cpp. Actor-based dialog camera with collision-tested shot selection.
	/// UpdateCameraPosition reports the prepared listener-to-speaker shot; switching
	/// speakers exchanges the actor refs and recomputes both shot transforms.
	/// Primary vtable `0x78ECDC` (11 slots), cBase vtable `0x78ECA4` (13 slots).
	class ZHM3CameraDialog : public ZHM3CameraBase
	{
	public:
		//static
		STATIC_CLASS_VAR(ZHM3CameraDialog, Glacier::RTP::ZPropertyInfo, Info);

		//vftable
		// Update (PC slot 5) is an empty stub 0x4715C0; pure in the project base,
		// so the empty override just reproduces it. UpdateInput (slot 9) stays inherited.
		void Update() override;
		void UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos) override;
		void Activate() override;
		void Deactivate() override;
		// RTP::cBase
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override;

		//methods
		ZHM3CameraDialog(ZHM3Camera* pMainCamera);
		void CalculateCameraPlacement(); // PC 0x5E7CC0
		void SwapActors(bool bRecalculate); // PC 0x5E8160

		//data
		bool m_bActive;                 //0x20 set by Activate/Deactivate
		RE_ADD_PADDING(3);
		RE_ADD_PADDING(8);              //0x24..0x2B unused on PC (no property, never written)
		Glacier::ZREF m_rListener;      //0x2C actor ref, zeroed by the PC ctor
		Glacier::ZREF m_rSpeaker;       //0x30 actor ref, zeroed by the PC ctor
		Glacier::Vector3 m_vPathPoint1; //0x34 serialized vector; not used by PC placement
		Glacier::Vector3 m_vPathPoint2; //0x40
		Glacier::Vector3 m_vPathPoint3; //0x4C
		Glacier::Vector3 m_vPathPoint4; //0x58
		Glacier::Matrix3x3 m_mMat;        //0x64 current shot orientation
		Glacier::Matrix3x3 m_mReverseMat; //0x88 reverse shot orientation
		Glacier::Vector3 m_vPos;          //0xAC current shot position
		Glacier::Vector3 m_vReversePos;   //0xB8 reverse shot position, not a look-at point
		float m_fBlend1;                //0xC4
		float m_fBlend2;                //0xC8
		float m_fBlend3;                //0xCC
		float m_fBlend4;                //0xD0
	};
	RE_VERIFY_SIZE(ZHM3CameraDialog, 0xD4);
	RE_VERIFY_OFFSET(ZHM3CameraDialog, m_rListener, 0x2C);
		RE_VERIFY_OFFSET(ZHM3CameraDialog, m_rSpeaker, 0x30);
	RE_VERIFY_OFFSET(ZHM3CameraDialog, m_vPathPoint1, 0x34);
	RE_VERIFY_OFFSET(ZHM3CameraDialog, m_mMat, 0x64);
	RE_VERIFY_OFFSET(ZHM3CameraDialog, m_mReverseMat, 0x88);
	RE_VERIFY_OFFSET(ZHM3CameraDialog, m_vPos, 0xAC);
	RE_VERIFY_OFFSET(ZHM3CameraDialog, m_vReversePos, 0xB8);
	RE_VERIFY_OFFSET(ZHM3CameraDialog, m_fBlend1, 0xC4);
	RE_VERIFY_OFFSET(ZHM3CameraDialog, m_fBlend2, 0xC8);
		RE_VERIFY_OFFSET(ZHM3CameraDialog, m_fBlend3, 0xCC);
		RE_VERIFY_OFFSET(ZHM3CameraDialog, m_fBlend4, 0xD0);
}
