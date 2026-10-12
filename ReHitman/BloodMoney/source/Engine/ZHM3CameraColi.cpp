#include <BloodMoney/Engine/ZHM3CameraColi.h>

#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Geom/ZTreeGroup.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Physics/ZCollisionBox.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
	namespace
	{
		// PC 0x5E2000 comparison epsilon (2^-13).
		constexpr float kColiEpsilon = 0.00012207031f;
		// PC miss distance (float bits 0x7E967699) and ctor value of m_fAcceptedDist.
		constexpr float kNoHitDistance = 1.0e38f;
	}

	namespace ColiProperties
	{
		// PC Info head 0x810A54 carries exactly two nodes: a float-typed node for the
		// m_iHitRay dword and an enum-typed node for the m_fAcceptedDist float. Names are
		// null and the filter is 2. Stored offsets keep the shipped -4 RTP delta, which
		// CLASS_PROPERTY reproduces from the +4 ZSerializableBase subobject.
		// The PC vtable for the second node was RTP::ZDataProperty<ZSDOwner> (an int-sized
		// enum exchange in the shipped binary); this project's ZSDOwner is a 16 byte audio
		// struct, so the plain int32 data table is used to keep the 4 byte exchange.
		Glacier::RTP::ZDataProperty<int> AcceptedDist{
			.m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
			.m_Offset = reinterpret_cast<int*>(CLASS_PROPERTY(ZHM3CameraColi, m_fAcceptedDist))};
		Glacier::RTP::ZDataProperty<float> HitRay{
			.m_Node = {.m_Next = AcceptedDist, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
			.m_Offset = reinterpret_cast<float*>(CLASS_PROPERTY(ZHM3CameraColi, m_iHitRay))};
	}

	STATIC_CLASS_VAR_IMPL(ZHM3CameraColi, Glacier::RTP::ZPropertyInfo, Info, 0,
		(Glacier::RTP::ZPropertyInfo{ColiProperties::HitRay, &Glacier::RTP::cBase::Info, nullptr}));

	const Glacier::RTP::ZPropertyInfo& ZHM3CameraColi::Properties() { return Info; }
	const Glacier::RTP::ZPropertyInfo& ZHM3CameraColi::GetProperties() const { return Info; }

	// PC 0x5E1F70.
	ZHM3CameraColi::ZHM3CameraColi()
	{
		for (TRayRecord& ray : m_rays)
		{
			ray.m_vOrigin.Reset();
			ray.m_vDir.Reset();
			ray.m_vHitPoint.Reset();
			ray.m_fT = 0.0f;
			ray.m_fNormalX = 0.0f;
			ray.m_fHitDist = 0.0f;
			ray.m_bHit = false;
		}
		m_fBestDist = 0.0f;
		m_bHit = false;
		m_fRayExtend = 15.0f;
		m_dwReserved = 0;
		m_iHitRay = 0;
		m_fAcceptedDist = kNoHitDistance;
		m_dwLastAcceptTime = Glacier::TIMETYPE{};
	}

	// PC 0x5E1CF0. Ray 0 runs from the focal point towards the camera, lengthened by
	// m_fRayExtend. Rays 1..4 start at the focal point too but aim at the four corners of
	// a +-m_fRayExtend square around the camera position, rotated into world space by the
	// matrix built from the view direction and the world up axis.
	void ZHM3CameraColi::SetupRays(const Glacier::Vector3& vFocalPoint, const Glacier::Vector3& vCamPos)
	{
		m_rays[0].m_vOrigin = vFocalPoint;

		Glacier::Vector3 vDir;
		Glacier::vsub(vDir, vCamPos, vFocalPoint);
		const float fLen = Glacier::vnorm(vDir);
		Glacier::vsetlen(vDir, fLen + m_fRayExtend);
		m_rays[0].m_vDir = vDir;

		Glacier::Matrix3x3 mRot;
		const Glacier::Vector3 vUp(0.0f, 1.0f, 0.0f);
		Glacier::createmat(mRot, vDir, vUp);

		constexpr float kCornerSigns[4][2] = {
			{1.0f, 1.0f},
			{-1.0f, 1.0f},
			{-1.0f, -1.0f},
			{1.0f, -1.0f},
		};

		for (int i = 0; i < 4; ++i)
		{
			TRayRecord& ray = m_rays[i + 1];
			ray.m_vOrigin = vFocalPoint;

			Glacier::Vector3 vCorner(kCornerSigns[i][0] * m_fRayExtend, kCornerSigns[i][1] * m_fRayExtend, 0.0f);
			Glacier::vmmul(vCorner, mRot);
			Glacier::v3add(vCorner, vCamPos);
			Glacier::vsub(vCorner, vFocalPoint);
			ray.m_vDir = vCorner;
		}
	}

	// PC 0x5E1EE0. A shorter hit distance is accepted immediately; a farther one only
	// passes the hysteresis gate after a five second cooldown (5120 fixed-point ticks).
	void ZHM3CameraColi::UpdateAcceptedDist()
	{
		constexpr int kAcceptDelayTicks = 5120;

		if (m_fBestDist + kColiEpsilon > m_fAcceptedDist)
		{
			if (m_dwLastAcceptTime.secs + kAcceptDelayTicks < Glacier::g_pSysInterface->FrameTime.secs)
			{
				m_fAcceptedDist = m_fBestDist;
				m_dwLastAcceptTime = Glacier::g_pSysInterface->FrameTime;
			}
		}
		else
		{
			m_fAcceptedDist = m_fBestDist;
			m_dwLastAcceptTime = Glacier::g_pSysInterface->FrameTime;
		}
	}

	// PC 0x5E2000.
	bool ZHM3CameraColi::CheckColi(const Glacier::Vector3& vFocalPoint, const Glacier::Vector3& vCamPos)
	{
		SetupRays(vFocalPoint, vCamPos);

		// AABB over every ray origin and its origin + dir endpoint (PC 0x5E2000 loop).
		Glacier::Vector3 vMin(m_rays[0].m_vOrigin);
		Glacier::Vector3 vMax(m_rays[0].m_vOrigin);
		Glacier::Vector3 vEnd;
		for (const TRayRecord& ray : m_rays)
		{
			Glacier::vmax(vMax, ray.m_vOrigin);
			Glacier::vmin(vMin, ray.m_vOrigin);
			Glacier::vadd(vEnd, ray.m_vOrigin, ray.m_vDir);
			Glacier::vmax(vMax, vEnd);
			Glacier::vmin(vMin, vEnd);
		}

		Glacier::Vector3 vCenter;
		Glacier::vadd(vCenter, vMin, vMax);
		Glacier::vscalar(vCenter, 0.5f);
		Glacier::Vector3 vHalf;
		Glacier::vsub(vHalf, vMax, vMin);
		Glacier::vscalar(vHalf, 0.5f);

		Glacier::Matrix3x3 mIdentity;
		Glacier::mreset(mIdentity);

		char aColiBuffer[102400];
		Glacier::ZCollisionBase* pCollision = Glacier::ZCollisionBase::s_pCollisionBase;
		Glacier::ZCollisionBox* pBox = pCollision->LockCollisionBox(aColiBuffer, sizeof(aColiBuffer));
		pBox->SetBox(mIdentity.Get(), vCenter.Get(), vHalf.Get());
		pBox->GetStrips(64);

		for (int i = 0; i < 5; ++i)
		{
			TRayRecord& ray = m_rays[i];

			Glacier::SExtendedImpactInfo impact;
			if (pBox->CalcLineCollision(&impact, ray.m_vOrigin, ray.m_vDir, true))
			{
				Glacier::vscalar(ray.m_vHitPoint, ray.m_vDir, impact.fPercent);
				Glacier::v3add(ray.m_vHitPoint, ray.m_vOrigin);
				ray.m_fHitDist = Glacier::vdist(ray.m_vHitPoint, ray.m_vOrigin);
				ray.m_fT = impact.fPercent;
				ray.m_bHit = true;

				// PC stored the raycast output slot holding the face normal X; the project
				// raycast exposes the hit triangle instead, so rebuild the normal from it.
				Glacier::Vector3 vNormal;
				Glacier::CalcNormal(vNormal, impact.vP1, impact.vP2, impact.vP3);
				ray.m_fNormalX = vNormal.x;
			}
			else
			{
				ray.m_fHitDist = kNoHitDistance;
				ray.m_fT = 1.0f;
				ray.m_bHit = false;
				ray.m_fNormalX = 0.0f;
			}
		}

		pCollision->UnlockCollisionBox(pBox);

		m_fBestDist = kNoHitDistance;
		m_bHit = false;
		m_iHitRay = -1;
		for (int i = 0; i < 5; ++i)
		{
			if (m_rays[i].m_fHitDist < m_fBestDist - kColiEpsilon)
			{
				m_fBestDist = m_rays[i].m_fHitDist;
				m_iHitRay = i;
				m_bHit = true;
			}
		}

		UpdateAcceptedDist();
		return m_bHit;
	}

	float ZHM3CameraColi::GetShrinkDistance() const
	{
		const float fShrink = m_fBestDist - m_fRayExtend;
		return (fShrink > 0.0f) ? fShrink : 0.0f;
	}
}
