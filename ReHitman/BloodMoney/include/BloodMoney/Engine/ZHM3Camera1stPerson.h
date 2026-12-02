#pragma once

#include <BloodMoney/Engine/ZHM3CameraBase.h>

namespace Hitman
{
	/// First person HM3 camera (PC hm3camera.cpp).
	/// Primary vtable 0x78E854 (12 slots), cBase vtable 0x78E81C.
	/// Base chain: ZHM3CameraBaseFunc (0x0..0x10) -> ZHM3CameraBase (cBase vfptr @0x10,
	/// m_vPoseOffset @0x14). m_bActive is declared per derived class at 0x20.
	class ZHM3Camera1stPerson : public ZHM3CameraBase
	{
	public:
		//static
		STATIC_CLASS_VAR(ZHM3Camera1stPerson, Glacier::RTP::ZPropertyInfo, Info); // PC 0x813028

		//vftable
		// ZHM3CameraBaseFunc slot 1 (CameraCalcRotVector) stays inherited (0x5E11A0);
		// slots 0/2 are overridden here and shared with Scope/Binocular (same PC targets).
		Glacier::ZGEOM* CameraGeom() override;                                     // PC 0x5E1240
		void GetCameraRotVector(Glacier::Vector3& vRotVec) override;               // PC 0x5E5B90
		// slots 3/4 (LoadObject/SaveObject 0x5E1670/0x5E16A0) and slot 10 stay inherited
		/// PC vtable slot 11 (0x6F80C0) - quality/zoom factor accessor, 0.0 default.
		virtual float GetQuality();
		void Update() override;                                                    // PC 0x594FD0
		void UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos) override; // PC 0x5E3BA0
		void Activate() override;                                                  // PC 0x5E3EC0
		void Deactivate() override;                                                // PC 0x5E3900
		void UpdateInput() override;                                               // PC 0x5E3920
		void AddPoseOffset(Glacier::Vector3& vOffset) override;                    // PC 0x5E3DA0 (shared with Scope/Binocular)
		// RTP::cBase
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override;         // PC 0x5E3EB0

		//methods
		ZHM3Camera1stPerson(ZHM3Camera* pMainCamera);                              // PC 0x5E3E80
		// PC 0x5E39F0: snaps the hitman to face the previous camera look direction
		// and derives yaw/pitch from the desired focal point.
		void InitFromCamera();

		//data
		bool m_bActive; //0x20
	};

	RE_VERIFY_SIZE(ZHM3Camera1stPerson, 0x24);
	RE_VERIFY_OFFSET(ZHM3Camera1stPerson, m_bActive, 0x20);
	RE_VERIFY_OFFSET(ZHM3Camera1stPerson, m_vPoseOffset, 0x14);
}
