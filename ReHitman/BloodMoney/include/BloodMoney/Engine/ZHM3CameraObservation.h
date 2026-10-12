#pragma once

#include <Glacier/Runtime/Macro.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>

namespace Hitman
{
	/// PC hm3camera.cpp. Fixed observation-point camera with clamped mouse look
	/// (yaw +-25 deg, pitch +-20 deg) and a looping activation sound.
	/// Primary vtable `0x78EAB0` (11 slots), cBase vtable `0x78EA78` (13 slots).
	class ZHM3CameraObservation : public ZHM3CameraBase
	{
	public:
		//static
		STATIC_CLASS_VAR(ZHM3CameraObservation, Glacier::RTP::ZPropertyInfo, Info);

		//vftable
		void Update() override;
		void UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos) override;
		void Activate() override;
		void Deactivate() override;
		void UpdateInput() override;
		// RTP::cBase
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override;

		//methods
		ZHM3CameraObservation(ZHM3Camera* pMainCamera);

		//data
		Glacier::Vector3 m_vPos;    //0x20 observation position
		Glacier::Matrix3x3 m_mMat;  //0x2C base orientation the yaw/pitch look direction is built in
		float m_fPitchMin;          //0x50 ctor: -0.3490659 (-20 deg)
		float m_fPitchMax;          //0x54 ctor: +0.3490659 (+20 deg)
		float m_fYawMin;            //0x58 ctor: -0.4363323 (-25 deg)
		float m_fYawMax;            //0x5C ctor: +0.4363323 (+25 deg)
		Glacier::ZSoundObject* m_pSound; //0x60 loop sound started in Activate, stopped in Deactivate
	};
	RE_VERIFY_SIZE(ZHM3CameraObservation, 0x64);
	RE_VERIFY_OFFSET(ZHM3CameraObservation, m_vPos, 0x20);
	RE_VERIFY_OFFSET(ZHM3CameraObservation, m_mMat, 0x2C);
	RE_VERIFY_OFFSET(ZHM3CameraObservation, m_fPitchMin, 0x50);
	RE_VERIFY_OFFSET(ZHM3CameraObservation, m_fYawMin, 0x58);
	RE_VERIFY_OFFSET(ZHM3CameraObservation, m_pSound, 0x60);
}
