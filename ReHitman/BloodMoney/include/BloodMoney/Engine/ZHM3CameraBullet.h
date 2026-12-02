#pragma once

#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <BloodMoney/Engine/ZHM3CameraBase.h>

namespace Hitman
{
	/// PC hm3camera.cpp. Bullet-time camera: follows the shot target geom while the
	/// global time multiplier is ramped down (see Activate).
	/// Primary vtable `0x78E8C0` (11 slots), cBase vtable `0x78E888` (13 slots).
	class ZHM3CameraBullet : public ZHM3CameraBase
	{
	public:
		//static
		STATIC_CLASS_VAR(ZHM3CameraBullet, Glacier::RTP::ZPropertyInfo, Info);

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
		ZHM3CameraBullet(ZHM3Camera* pMainCamera);

		//data
		Glacier::ZGEOMREF m_rTargetGeom;   //0x20 target geometry reference
		Glacier::Vector3 m_vLastTargetPos; //0x24 target root point captured on the previous update
		float m_fSavedTimeMultiplier;      //0x30 time multiplier captured in Activate, restored in Deactivate
		int m_nActivateTime;               //0x34 TIMETYPE tick stamp used as the wobble phase origin
	};
	RE_VERIFY_SIZE(ZHM3CameraBullet, 0x38);
	RE_VERIFY_OFFSET(ZHM3CameraBullet, m_vLastTargetPos, 0x24);
	RE_VERIFY_OFFSET(ZHM3CameraBullet, m_fSavedTimeMultiplier, 0x30);
	RE_VERIFY_OFFSET(ZHM3CameraBullet, m_nActivateTime, 0x34);
}
