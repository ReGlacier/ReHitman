#include <BloodMoney/Engine/ZHM3Camera1stPerson.h>

#include <Glacier/RTP/VirtualTables.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>

namespace Hitman
{
	namespace
	{
		// ---------------------------------------------------------------------------
		// File-local PC constants (read from the PC .data section).
		// ---------------------------------------------------------------------------

		// PC unk_8017B8 (int 80 converted to float): FOV value pushed by Activate.
		constexpr float kActivateFov = 80.0f;
		// PC dword_8017BC: focal distance used by UpdateCameraPosition (5.0 in scope mode).
		constexpr float kFocalDistance = 15.0f;
		// PC flt_8017C0: vertical focal offset factor multiplied with sin(pitch).
		constexpr float kFocalYFactor = -20.0f;

		// PC 0x5E3920/0x5E3BA0 angle limits.
		constexpr float kPitchLimit = 1.2217305f;          // +-70 deg
		constexpr float kPitchLimitPassObstacle = 0.95993114f; // 55 deg while PC movement type 13
		constexpr float kPitchLimitUpdateCam = 0.87266463f;    // 50 deg (upper clamp only)

		// ---------------------------------------------------------------------------
		// File-local helpers (PC equivalents).
		// ---------------------------------------------------------------------------

		// PC Hitman() accessor.
		ZHitman3* GetHitman()
		{
			return static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
		}

		bool HitmanHasCameraPoseState(const ZHitman3* pHitman, bool bCheckAimStates)
		{
			if (!pHitman)
				return false;
			return (pHitman->m_CurrentStatusExtended & 0x800u) != 0
				|| (bCheckAimStates && (pHitman->m_CurrentStatusExtended & 0x180000u) != 0);
		}

		// PC 0x428BB0: re-orthonormalizes the createmat() basis (row0 = forward).
		void OrthonormalizeMatrix(Glacier::Matrix3x3& mMat)
		{
			Glacier::vcross(mMat.data, &mMat.data[6], &mMat.data[3]);
			Glacier::vnorm(mMat.data);
			Glacier::vcross(&mMat.data[6], &mMat.data[3], mMat.data);
			Glacier::vnorm(&mMat.data[6]);
			Glacier::vcross(&mMat.data[3], mMat.data, &mMat.data[6]);
		}
	}

	//static
	// Defined through STATIC_CLASS_VAR_IMPL below (PC 0x813028).

	const Glacier::RTP::ZPropertyInfo& ZHM3Camera1stPerson::GetProperties() const
	{
		return Info;
	}

#	pragma region " --- RTTI --- "
	namespace cProperties
	{
		// PC 0x813014: single own property node of ZHM3Camera1stPerson::Info.
		// Name/token is nullptr in the shipped binary; type bool via vtable 0x806664,
		// stored offset 0xC (relative to the serializable base; member sits at 0x20).
		static Glacier::RTP::ZDataProperty<bool> Active{
			.m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__1,
			.m_Offset = CLASS_PROPERTY(ZHM3Camera1stPerson, m_bActive)
		};
	}

	// PC 0x813028 = { &Property_C(0x813014), &ZHM3CameraBase::Info(0x808A0C) }.
	STATIC_CLASS_VAR_IMPL(ZHM3Camera1stPerson, Glacier::RTP::ZPropertyInfo, Info, 0x00813028,
		(Glacier::RTP::ZPropertyInfo{
			.First = &cProperties::Active.m_Node,
			.Super = &ZHM3CameraBase::Info,
			.Name = nullptr
		}));
#	pragma endregion

	ZHM3Camera1stPerson::ZHM3Camera1stPerson(ZHM3Camera* pMainCamera)
		: ZHM3CameraBase(pMainCamera)
	{
		m_bActive = false;
	}

	Glacier::ZGEOM* ZHM3Camera1stPerson::CameraGeom()
	{
		// PC 0x5E1240: returns *(m_pMainCamera + 0x24) - the controller's base geom,
		// which for HM3 is the ZCAMERA event object (the PC body asserts the ZCAMERA id/mask).
		ZHM3Camera* pMainCamera = m_pMainCamera;
		ZASSERT(pMainCamera);
		return pMainCamera->GetGeom();
	}

	void ZHM3Camera1stPerson::GetCameraRotVector(Glacier::Vector3& vRotVec)
	{
		// PC 0x5E5B90: forward row (data[0..2]) of the camera geom root matrix.
		Glacier::Matrix3x3 mMat;
		Glacier::ZVector3 vDummyPos;
		Glacier::mreset(mMat.data);
		if (Glacier::ZGEOM* pGeom = CameraGeom())
		{
			pGeom->GetRootMatPos(mMat, vDummyPos);
		}
		vRotVec.x = mMat.data[0];
		vRotVec.y = mMat.data[1];
		vRotVec.z = mMat.data[2];
	}

	float ZHM3Camera1stPerson::GetQuality()
	{
		// PC 0x6F80C0 (default vtable slot 11 stub shared across the engine).
		return 0.0f;
	}

	void ZHM3Camera1stPerson::Update()
	{
		// PC 0x594FD0: tail-dispatch into the virtual UpdateInput.
		UpdateInput();
	}

	void ZHM3Camera1stPerson::UpdateInput()
	{
		// PC 0x5E3920.
		Glacier::Vector3 vTurn;
		ReadTurnInput(vTurn);

		m_fAnglePitch += vTurn.y * 0.039999999f;

		ZHitman3* pHitman = GetHitman();
		if (pHitman && pHitman->GetActiveMovementType() == Glacier::HM3MC_PASSOBSTACLE)
		{
			// Hanging from an obstacle: upper limit drops to 55 degrees.
			if (m_fAnglePitch > kPitchLimitPassObstacle)
			{
				m_fAnglePitch = kPitchLimitPassObstacle;
			}
			else if (m_fAnglePitch < -kPitchLimit)
			{
				m_fAnglePitch = -kPitchLimit;
			}
		}
		else
		{
			if (m_fAnglePitch > kPitchLimit)
			{
				m_fAnglePitch = kPitchLimit;
			}
			else if (m_fAnglePitch < -kPitchLimit)
			{
				m_fAnglePitch = -kPitchLimit;
			}
		}
	}

	void ZHM3Camera1stPerson::Deactivate()
	{
		// PC 0x5E3900.
		m_pMainCamera->PopFOV();
		m_bActive = false;
	}

	void ZHM3Camera1stPerson::Activate()
	{
		// PC 0x5E3EC0.
		if (!m_bActive)
		{
			m_fAnglePitch = 0.0f;

			const ECameraMode eMode = static_cast<ECameraMode>(m_pMainCamera->m_eCameraMode);
			if (eMode == eCameraMode_Dialog)
			{
				// PC mode 8: reuse the already computed camera placement.
				Glacier::Matrix3x3 mMat;
				Glacier::Vector3 vPos;
				UpdateCameraPosition(mMat, vPos);
			}
			else
			{
				InitFromCamera();
			}

			if (eMode == eCameraMode_Console)
			{
				// PC mode 1: adopt the controller pose offset, snapping to the known
				// stand/crouch poses when the candidate height matches them.
				ZHitman3* pHitman = GetHitman();
				const Glacier::Vector3 vCandidate = m_pMainCamera->m_vPoseOffset;
				bool bSnap = false;
				if (HitmanHasCameraPoseState(pHitman, true))
				{
					if (pHitman->IsCrouching(true))
					{
						if (std::fabs(vCandidate.y - (-32.0)) < 3.0)
						{
							m_vPoseOffset = Glacier::Vector3(0.0f, -55.0f, 0.0f);
							bSnap = true;
						}
					}
					else if (std::fabs(vCandidate.y - (-12.0)) < 3.0)
					{
						m_vPoseOffset = Glacier::Vector3(0.0f, -12.0f, 0.0f);
						bSnap = true;
					}
				}
				else if (std::fabs(vCandidate.y) < 3.0)
				{
					m_vPoseOffset = Glacier::Vector3(0.0f, 0.0f, 0.0f);
					bSnap = true;
				}

				if (!bSnap)
				{
					m_vPoseOffset = vCandidate;
				}
			}
			else if (eMode == eCameraMode_1stPerson)
			{
				// PC mode 2: unconditional adoption of the controller pose offset.
				m_vPoseOffset = m_pMainCamera->m_vPoseOffset;
			}
		}

		// PC label_18: shared tail for the first activation and every re-activation.
		m_pMainCamera->PushFOV(kActivateFov);
		m_bActive = true;
	}

	void ZHM3Camera1stPerson::InitFromCamera()
	{
		// PC 0x5E39F0.
		ZHM3Camera* pMainCamera = m_pMainCamera;
		ZHitman3* pHitman = GetHitman();
		ZASSERT(pHitman);

		const Glacier::Vector3 vOldCamPos = pMainCamera->m_vPos;                  // +0x40
		const Glacier::Vector3 vLookAt = pMainCamera->m_vCurrentLookAtPoint;      // +0x8C

		Glacier::Vector3 vHitmanPos;
		vHitmanPos.Reset();
		pHitman->GetRootPoint(vHitmanPos);

		// Face the hitman away from the previous camera position (look direction preserved).
		Glacier::Vector3 vDir;
		Glacier::vsub(vDir.Get(), vLookAt.Get(), vOldCamPos.Get());
		vDir.y = 0.0f;
		Glacier::vnorm(vDir.Get());
		Glacier::vneg(vDir.Get());

		Glacier::Matrix3x3 mMat;
		Glacier::createmat(mMat.data, vDir.Get(), nullptr);
		OrthonormalizeMatrix(mMat);
		pHitman->SetRootTMParent(mMat.data, vHitmanPos.Get());

		// Derive yaw/pitch from the desired focal point with the reset angles.
		Glacier::Matrix3x3 mNewMat;
		Glacier::Vector3 vNewPos;
		UpdateCameraPosition(mNewMat, vNewPos);

		Glacier::Vector3 vAim;
		Glacier::vsub(vAim.Get(), vLookAt.Get(), vNewPos.Get());
		Glacier::vnorm(vAim.Get());

		float fAimY = vAim.y;
		if (fAimY > 1.0f)
		{
			m_fAnglePitch = -1.5707964f; // asin(1)
		}
		else if (fAimY < -1.0f)
		{
			m_fAnglePitch = 1.5707964f;  // asin(-1)
		}
		else
		{
			m_fAnglePitch = -std::asin(fAimY);
		}

		float fAimZ = vAim.z;
		if (fAimZ > 1.0f)
		{
			m_fAngleYaw = 0.0f;          // acos(1)
		}
		else if (fAimZ < -1.0f)
		{
			m_fAngleYaw = 3.1415927f;    // acos(-1)
		}
		else
		{
			m_fAngleYaw = std::acos(fAimZ);
		}
	}

	void ZHM3Camera1stPerson::UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos)
	{
		// PC 0x5E3BA0.
		ZHitman3* pHitman = GetHitman();
		ZASSERT(pHitman);

		Glacier::ZMat3x3 mHitmanMat;
		Glacier::ZVector3 vHitmanPos;
		pHitman->GetRootTM(mHitmanMat, vHitmanPos);

		// Forward vector from the current pitch, rotated by the hitman root.
		Glacier::Vector3 vForward;
		CameraCalcRotVector(vForward, 0.0f, m_fAnglePitch, 0.0f);
		Glacier::TransformRootVector(vForward, mHitmanMat);
		Glacier::vneg(vForward.Get());

		Glacier::Matrix3x3 mCamMat;
		Glacier::createmat(mCamMat.data, vForward.Get(), nullptr);
		OrthonormalizeMatrix(mCamMat);

		float fPitch = m_fAnglePitch;
		if (fPitch > kPitchLimitUpdateCam)
		{
			fPitch = kPitchLimitUpdateCam;
		}

		const bool bScopeMode = m_pMainCamera->m_eActiveMode == eCameraMode_Scope;
		const float fFocusDistance = bScopeMode ? 5.0f : kFocalDistance;

		Glacier::Vector3 vFocusOffset;
		vFocusOffset.x = 0.0f;
		vFocusOffset.y = std::cos(fPitch) * fFocusDistance;
		vFocusOffset.z = -std::sin(fPitch) * fFocusDistance;

		Glacier::Vector3 vFocalPoint;
		GetCameraFocalPoint(vFocalPoint, false);
		pHitman->GetLocalPoint(vFocalPoint);

		Glacier::Vector3 vBodyOffset;
		vBodyOffset.x = 0.0f;
		vBodyOffset.y = bScopeMode ? -30.0f : (42.0f - kFocalDistance - 80.0f);
		vBodyOffset.z = bScopeMode ? 15.0f : 0.0f;

		Glacier::v3add(vFocalPoint.Get(), vBodyOffset.Get());
		Glacier::v3add(vFocalPoint.Get(), vFocusOffset.Get());
		vFocalPoint.y += std::sin(fPitch) * kFocalYFactor;

		pHitman->GetRootPoint(vFocalPoint);
		vPos = vFocalPoint;
		mMat = mCamMat;

		if (fPitch > 0.0f)
		{
			// Lean the pelvis while looking upward (PC: hitman->lnkObj.m_fPelvisBoneOffset).
			pHitman->m_fPelvisBoneOffset = fPitch * 1.1459156f * 25.0f;
		}
	}

	void ZHM3Camera1stPerson::AddPoseOffset(Glacier::Vector3& vOffset)
	{
		// PC 0x5E3DA0 (shared by 1stPerson/Scope/Binocular).
		ZHitman3* pHitman = GetHitman();

		if (HitmanHasCameraPoseState(pHitman, true))
		{
			if (pHitman->IsCrouching(true))
			{
				// Relax toward the crouch pose {0, -55, 0} at 5% per frame.
				const Glacier::ZVector3 vTarget(0.0f, -55.0f, 0.0f);
				Glacier::ZVector3 vPulled;
				Glacier::vpul(vPulled.Get(), m_vPoseOffset.Get(), vTarget.Get(), 0.050000001f);
				m_vPoseOffset = vPulled;
			}
			else
			{
				// Relax toward the stand pose {0, -12, 0} at 10% per frame.
				const Glacier::ZVector3 vTarget(0.0f, -12.0f, 0.0f);
				Glacier::ZVector3 vPulled;
				Glacier::vpul(vPulled.Get(), m_vPoseOffset.Get(), vTarget.Get(), 0.1f);
				m_vPoseOffset = vPulled;
			}
		}
		else if (m_vPoseOffset.Length() != 0.0f)
		{
			// No special state: collapse the offset entirely at 40% per frame.
			const Glacier::ZVector3 vTarget(0.0f, 0.0f, 0.0f);
			Glacier::ZVector3 vPulled;
			Glacier::vpul(vPulled.Get(), m_vPoseOffset.Get(), vTarget.Get(), 0.40000001f);
			m_vPoseOffset = vPulled;
		}

		Glacier::v3add(vOffset.Get(), m_vPoseOffset.Get());
	}
}
