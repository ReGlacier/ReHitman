#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/RTP/Base.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
	/// Focal point smoothing damper (PC hm3camera.cpp).
	/// Standalone RTP-serializable POD embedded by ZHM3CameraConsole+0x144 and
	/// ZHM3CameraPositional+0x74. Update() integrates m_vCurrent towards a caller-supplied
	/// target with a per-tick exponential factor and writes the smoothed position back
	/// into the target reference.
	class ZHM3CameraSpring : public Glacier::RTP::cBase
	{
	public:
		//static
		STATIC_CLASS_VAR(ZHM3CameraSpring, Glacier::RTP::ZPropertyInfo, Info); // PC 0x8118E0
		static const Glacier::RTP::ZPropertyInfo& Properties();

		//vftable (pure RTP::cBase - LoadObject/SaveObject are inherited untouched)
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override; // PC 0x5E6650

		//methods
		ZHM3CameraSpring(); // PC 0x5E6620
		/// PC 0x5E6680. Integrates towards vTarget when enough frame time has passed and
		/// overwrites vTarget with the smoothed m_vCurrent (the out-write keeps PC
		/// 0x5E48D0's Y clamps meaningful).
		void Update(Glacier::Vector3& vTarget);
		/// PC 0x5E6550. Stamps m_dwLastFrame with the current frame time so the next
		/// Update() sees dt = 0 and the caller-side copy performs an instant snap.
		void ResetTimestamp();

		//data
		float m_fDist;                   //0x004 |target - m_vCurrent| of the last integration
		float m_fRestDist;               //0x008 rest length inside the damper (ctor 0)
		float m_fPrevDist;               //0x00C previous m_fDist
		float m_fDampCoef;               //0x010 velocity estimate (dist - prevDist) / dt
		float m_fCoeff;                  //0x014 per-tick follow factor (ctor 0.01; runtime 0.5 / 0.085)
		uint32_t m_eState;               //0x018 PC RTP types this as a ZSDOwner enum; runtime zeroes it and
		                                 //       feeds it through the damper term as a scalar
		Glacier::TIMETYPE m_dwLastFrame; //0x01C fixed-point frame stamp of the last Update
		Glacier::Vector3 m_vCurrent;     //0x020 smoothed position

	private:
		void Integrate(const Glacier::Vector3& vTarget, Glacier::Vector3& vCurrent, float dt); // PC 0x5E6570
	};
	RE_VERIFY_SIZE(ZHM3CameraSpring, 0x2C);
	RE_VERIFY_OFFSET(ZHM3CameraSpring, m_fDist, 0x004);
	RE_VERIFY_OFFSET(ZHM3CameraSpring, m_fRestDist, 0x008);
	RE_VERIFY_OFFSET(ZHM3CameraSpring, m_fPrevDist, 0x00C);
	RE_VERIFY_OFFSET(ZHM3CameraSpring, m_fDampCoef, 0x010);
	RE_VERIFY_OFFSET(ZHM3CameraSpring, m_fCoeff, 0x014);
	RE_VERIFY_OFFSET(ZHM3CameraSpring, m_eState, 0x018);
	RE_VERIFY_OFFSET(ZHM3CameraSpring, m_dwLastFrame, 0x01C);
	RE_VERIFY_OFFSET(ZHM3CameraSpring, m_vCurrent, 0x020);
}
