#include <BloodMoney/Engine/ZHM3CameraSpring.h>

#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
	namespace
	{
		// PC 0x5E6680: fixed-point time scaling (1/1024) and the 2^-13 minimum delta.
		constexpr float kInvTicksPerSecond = 0.0009765625f;
		constexpr float kMinDelta = 0.00012207031f;
	}

	namespace SpringProperties
	{
		// PC Info head 0x8118E0, nodes 0x8118CC..0x811840.
		Glacier::RTP::ZDataProperty<float[3]> Current{
			.m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
			.m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraSpring, m_vCurrent))};
		Glacier::RTP::ZDataProperty<Glacier::TIMETYPE> LastFrame{
			.m_Node = {.m_Next = Current, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_TIMETYPE,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraSpring, m_dwLastFrame)};
		Glacier::RTP::ZDataProperty<uint32_t> State{
			.m_Node = {.m_Next = LastFrame, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraSpring, m_eState)};
		Glacier::RTP::ZDataProperty<float> Coeff{
			.m_Node = {.m_Next = State, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraSpring, m_fCoeff)};
		Glacier::RTP::ZDataProperty<float> DampCoef{
			.m_Node = {.m_Next = Coeff, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraSpring, m_fDampCoef)};
		Glacier::RTP::ZDataProperty<float> PrevDist{
			.m_Node = {.m_Next = DampCoef, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraSpring, m_fPrevDist)};
		Glacier::RTP::ZDataProperty<float> RestDist{
			.m_Node = {.m_Next = PrevDist, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraSpring, m_fRestDist)};
		Glacier::RTP::ZDataProperty<float> Dist{
			.m_Node = {.m_Next = RestDist, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraSpring, m_fDist)};
	}

	STATIC_CLASS_VAR_IMPL(ZHM3CameraSpring, Glacier::RTP::ZPropertyInfo, Info, 0,
		(Glacier::RTP::ZPropertyInfo{SpringProperties::Dist, &Glacier::RTP::cBase::Info, nullptr}));

	const Glacier::RTP::ZPropertyInfo& ZHM3CameraSpring::Properties() { return Info; }
	const Glacier::RTP::ZPropertyInfo& ZHM3CameraSpring::GetProperties() const { return Info; }

	// PC 0x5E6620.
	ZHM3CameraSpring::ZHM3CameraSpring()
	{
		m_fDist = 0.0f;
		m_fRestDist = 0.0f;
		m_fPrevDist = 0.0f;
		m_fDampCoef = 0.0f;
		m_fCoeff = 0.01f;
		m_eState = 0;
		m_dwLastFrame = Glacier::TIMETYPE{};
		m_vCurrent.Reset();
	}

	// PC 0x5E6570. Exponential per-tick follow: with the rest length and the damper term
	// at zero this reduces to current += coeff * (target - current).
	void ZHM3CameraSpring::Integrate(const Glacier::Vector3& vTarget, Glacier::Vector3& vCurrent, float dt)
	{
		Glacier::Vector3 vDelta;
		Glacier::vsub(vDelta, vTarget, vCurrent);
		const float fDist = Glacier::vlen(vDelta);
		m_fDist = fDist;

		if (fDist >= kMinDelta)
		{
			const float fPull = -((fDist - m_fRestDist) * m_fCoeff + static_cast<float>(m_eState) * m_fDampCoef) / fDist;
			Glacier::vscalar(vDelta, fPull);
			Glacier::vneg(vDelta);
			Glacier::v3add(vCurrent, vDelta);

			const float fDistDelta = m_fDist - m_fPrevDist;
			m_fPrevDist = m_fDist;
			m_fDampCoef = fDistDelta / dt;
		}
	}

	// PC 0x5E6680.
	void ZHM3CameraSpring::Update(Glacier::Vector3& vTarget)
	{
		const float dt = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs - m_dwLastFrame.secs) * kInvTicksPerSecond;
		if (dt >= kMinDelta)
		{
			Integrate(vTarget, m_vCurrent, dt);
			m_dwLastFrame = Glacier::g_pSysInterface->FrameTime;
			vTarget = m_vCurrent;
		}
	}

	// PC 0x5E6550.
	void ZHM3CameraSpring::ResetTimestamp()
	{
		m_dwLastFrame = Glacier::g_pSysInterface->FrameTime;
	}
}
