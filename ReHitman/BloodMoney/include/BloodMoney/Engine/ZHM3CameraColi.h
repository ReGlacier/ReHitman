#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/RTP/Base.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
	/// Camera boom collision helper (PC hm3camera.cpp).
	/// Standalone RTP-serializable POD that is never routed: it only ever lives as an
	/// embedded member (ZHM3CameraConsole+0x20, ZHM3CameraPositional+0xA0). CheckColi casts
	/// five rays from the focal point towards the camera (view ray + four corner rays) and
	/// reports the closest world hit so the console camera can pull itself off the wall.
	class ZHM3CameraColi : public Glacier::RTP::cBase
	{
	public:
		//static
		STATIC_CLASS_VAR(ZHM3CameraColi, Glacier::RTP::ZPropertyInfo, Info); // PC 0x810A54
		static const Glacier::RTP::ZPropertyInfo& Properties();

		//vftable (pure RTP::cBase - LoadObject/SaveObject are inherited untouched)
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override; // PC 0x5E1FD0

		//methods
		ZHM3CameraColi(); // PC 0x5E1F70
		/// PC 0x5E2000. Casts the five rays and updates m_fBestDist/m_bHit/m_iHitRay.
		bool CheckColi(const Glacier::Vector3& vFocalPoint, const Glacier::Vector3& vCamPos);
		/// PC 0x5E5370 consumer: bestDist - rayExtend, clamped at zero.
		float GetShrinkDistance() const;

		/// One cast ray (52 bytes): origin/direction in, hit data out.
		struct TRayRecord
		{
			Glacier::Vector3 m_vOrigin;   // +0x00
			Glacier::Vector3 m_vDir;      // +0x0C
			Glacier::Vector3 m_vHitPoint; // +0x18
			float m_fT;                   // +0x24 ray parameter along (extended) m_vDir
			float m_fNormalX;             // +0x28 hit face normal X
			float m_fHitDist;             // +0x2C |hitPoint - origin|, 1e38 on miss
			bool m_bHit;                  // +0x30
			RE_ADD_PADDING(3);
		};

		//data
		TRayRecord m_rays[5];                 //0x004 ray 0 = view ray, rays 1..4 = corner rays
		float m_fBestDist;                    //0x108 closest hit of the last CheckColi
		bool m_bHit;                          //0x10C
		RE_ADD_PADDING(3);
		float m_fRayExtend;                   //0x110 rays are lengthened by this (ctor 15.0)
		uint32_t m_dwReserved;                //0x114
		int m_iHitRay;                        //0x118 winning ray index (-1..4)
		float m_fAcceptedDist;                //0x11C hysteresis threshold (ctor 1e38)
		Glacier::TIMETYPE m_dwLastAcceptTime; //0x120

	private:
		void SetupRays(const Glacier::Vector3& vFocalPoint, const Glacier::Vector3& vCamPos); // PC 0x5E1CF0
		void UpdateAcceptedDist();                                                            // PC 0x5E1EE0
	};
	RE_VERIFY_SIZE(ZHM3CameraColi, 0x124);
	RE_VERIFY_OFFSET(ZHM3CameraColi, m_rays, 0x004);
	RE_VERIFY_OFFSET(ZHM3CameraColi, m_fBestDist, 0x108);
	RE_VERIFY_OFFSET(ZHM3CameraColi, m_bHit, 0x10C);
	RE_VERIFY_OFFSET(ZHM3CameraColi, m_fRayExtend, 0x110);
	RE_VERIFY_OFFSET(ZHM3CameraColi, m_iHitRay, 0x118);
	RE_VERIFY_OFFSET(ZHM3CameraColi, m_fAcceptedDist, 0x11C);
	RE_VERIFY_OFFSET(ZHM3CameraColi, m_dwLastAcceptTime, 0x120);
}
