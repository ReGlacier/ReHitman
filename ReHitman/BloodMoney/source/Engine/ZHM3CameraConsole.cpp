#include <BloodMoney/Engine/ZHM3CameraConsole.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3LevelCamAngles.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHitman3.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZTreeGroup.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniAssert.h>

#include <cctype>
#include <cmath>

namespace Hitman
{
	namespace
	{
		// PC 0x5E47A0 input constants.
		constexpr float kTurnSpeed = 0.08f;
		constexpr float kPi = 3.14159265f;
		constexpr float kTwoPi = 6.2831855f;
		constexpr float kPitchHumanShieldMin = -0.95993114f; // -55 deg with a human shield
		constexpr float kPitchHumanShieldMax = 0.61086524f;  // +35 deg with a human shield
		constexpr float kPitchMin = -1.0471976f;             // -60 deg
		constexpr float kPitchMax = 1.43117f;                // +82 deg

		// PC 0x5E48D0.
		constexpr float kFocalPullback = 100.0f;
		constexpr float kFocalRateMax = 5.0f;
		constexpr float kFastSpringCoeff = 0.085f;
		constexpr float kSpringCoeff = 0.5f;

		// PC 0x5E4A80 focal ray.
		constexpr float kFocalRayExtend = 10.0f;
		bool g_bDebugConsoleCameraRootPoint = false; // PC dword_9B0D50

		// PC 0x5E42B0 pitches (pi/8 default, pi/16 while climbing).
		constexpr float kDefaultPitch = 0.39269909f;
		constexpr float kLedgePitch = 0.19634955f;

		// PC 0x5E43C0 degree conversion.
		constexpr float kDegToRad = 0.017453292f;

		// PC ctor / 0x5E4A80 boom lengths (dword_80180C/801808/801810/801814).
		constexpr float kBoomHeightNormal = 17.0f;
		constexpr float kBoomDistNormal = 7.0f;
		constexpr float kBoomHeightSpecial = -1.0f;
		constexpr float kBoomDistSpecial = 15.0f;
		constexpr float kDefaultFocalLength = 250.0f;

		ZHitman3* GetHitman()
		{
			const auto* pGameData = static_cast<const ZHM3GameData*>(Glacier::g_pGameData);
			return pGameData ? pGameData->m_Hitman3 : nullptr;
		}

		bool EqualNoCase(const char* pszA, const char* pszB)
		{
			while (*pszA && std::tolower(static_cast<unsigned char>(*pszA)) == std::tolower(static_cast<unsigned char>(*pszB)))
			{
				++pszA;
				++pszB;
			}
			return *pszA == *pszB;
		}

		// PC 0x5E43C0 level table: M07 has no entry, and M00/M03/M06/M10/M13 store their
		// angles already in radians while the remaining levels use degrees.
		struct SLevelAngleEntry
		{
			const char* m_pLevel;
			bool ZHM3LevelCamAngles::* m_pAngleSet;
			float ZHM3LevelCamAngles::* m_pPitch;
			float ZHM3LevelCamAngles::* m_pYaw;
			bool m_bRadians;
		};

		constexpr SLevelAngleEntry kLevelAngleTable[] = {
			{"M00", &ZHM3LevelCamAngles::m_bM00AngleSet, &ZHM3LevelCamAngles::m_fM00Pitch, &ZHM3LevelCamAngles::m_fM00Yaw, true},
			{"M01", &ZHM3LevelCamAngles::m_bM01AngleSet, &ZHM3LevelCamAngles::m_fM01Pitch, &ZHM3LevelCamAngles::m_fM01Yaw, false},
			{"M02", &ZHM3LevelCamAngles::m_bM02AngleSet, &ZHM3LevelCamAngles::m_fM02Pitch, &ZHM3LevelCamAngles::m_fM02Yaw, false},
			{"M03", &ZHM3LevelCamAngles::m_bM03AngleSet, &ZHM3LevelCamAngles::m_fM03Pitch, &ZHM3LevelCamAngles::m_fM03Yaw, true},
			{"M04", &ZHM3LevelCamAngles::m_bM04AngleSet, &ZHM3LevelCamAngles::m_fM04Pitch, &ZHM3LevelCamAngles::m_fM04Yaw, false},
			{"M05", &ZHM3LevelCamAngles::m_bM05AngleSet, &ZHM3LevelCamAngles::m_fM05Pitch, &ZHM3LevelCamAngles::m_fM05Yaw, false},
			{"M06", &ZHM3LevelCamAngles::m_bM06AngleSet, &ZHM3LevelCamAngles::m_fM06Pitch, &ZHM3LevelCamAngles::m_fM06Yaw, true},
			{"M08", &ZHM3LevelCamAngles::m_bM08AngleSet, &ZHM3LevelCamAngles::m_fM08Pitch, &ZHM3LevelCamAngles::m_fM08Yaw, false},
			{"M09", &ZHM3LevelCamAngles::m_bM09AngleSet, &ZHM3LevelCamAngles::m_fM09Pitch, &ZHM3LevelCamAngles::m_fM09Yaw, false},
			{"M10", &ZHM3LevelCamAngles::m_bM10AngleSet, &ZHM3LevelCamAngles::m_fM10Pitch, &ZHM3LevelCamAngles::m_fM10Yaw, true},
			{"M11", &ZHM3LevelCamAngles::m_bM11AngleSet, &ZHM3LevelCamAngles::m_fM11Pitch, &ZHM3LevelCamAngles::m_fM11Yaw, false},
			{"M12", &ZHM3LevelCamAngles::m_bM12AngleSet, &ZHM3LevelCamAngles::m_fM12Pitch, &ZHM3LevelCamAngles::m_fM12Yaw, false},
			{"M13", &ZHM3LevelCamAngles::m_bM13AngleSet, &ZHM3LevelCamAngles::m_fM13Pitch, &ZHM3LevelCamAngles::m_fM13Yaw, true},
		};
	}

	namespace ConsoleProperties
	{
		// PC Info 0x81002C, nodes 0x810018..0x80FF28.
		Glacier::RTP::ZDataProperty<int> FocalStackCount{
			.m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraConsole, m_nFocalStackCount)};
		Glacier::RTP::ZDataProperty<int> ZoomStackCount{
			.m_Node = {.m_Next = FocalStackCount, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraConsole, m_nZoomStackCount)};
		Glacier::RTP::ZDataProperty<bool> Active{
			.m_Node = {.m_Next = ZoomStackCount, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraConsole, m_bActive)};
		Glacier::RTP::ZDataProperty<bool> FastSpring{
			.m_Node = {.m_Next = Active, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraConsole, m_bFastSpring)};
		Glacier::RTP::ZDataProperty<float> ModeBlend{
			.m_Node = {.m_Next = FastSpring, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraConsole, m_fModeBlend)};
		Glacier::RTP::ZDataProperty<float> FocalLength{
			.m_Node = {.m_Next = ModeBlend, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraConsole, m_fFocalLength)};
		Glacier::RTP::ZDataProperty<float> ZoomCurrent{
			.m_Node = {.m_Next = FocalLength, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraConsole, m_fZoomCurrent)};
		Glacier::RTP::ZDataProperty<float> BoomDist{
			.m_Node = {.m_Next = ZoomCurrent, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraConsole, m_fBoomDist)};
		Glacier::RTP::ZDataProperty<float> BoomHeight{
			.m_Node = {.m_Next = BoomDist, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraConsole, m_fBoomHeight)};
		Glacier::RTP::ZDataProperty<float[3]> ShoulderTarget{
			.m_Node = {.m_Next = BoomHeight, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
			.m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZHM3CameraConsole, m_vShoulderTarget))};
		Glacier::RTP::ZDataProperty<float[3]> FocalPoint{
			.m_Node = {.m_Next = ShoulderTarget, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
			.m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZHM3CameraConsole, m_vFocalPoint))};
		Glacier::RTP::ZDataProperty<ZHM3CameraSpring> Spring{
			.m_Node = {.m_Next = FocalPoint, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZHM3CameraSpring,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraConsole, m_Spring)};
		Glacier::RTP::ZDataProperty<ZHM3CameraColi> Coli{
			.m_Node = {.m_Next = Spring, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZHM3CameraColi,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraConsole, m_Coli)};
	}

	STATIC_CLASS_VAR_IMPL(ZHM3CameraConsole, Glacier::RTP::ZPropertyInfo, Info, 0x0081002C,
		(Glacier::RTP::ZPropertyInfo{ConsoleProperties::Coli, &ZHM3CameraBase::Info, nullptr}));

	const Glacier::RTP::ZPropertyInfo& ZHM3CameraConsole::Properties() { return Info; }
	const Glacier::RTP::ZPropertyInfo& ZHM3CameraConsole::GetProperties() const { return Info; }

	// PC 0x5E5060. Boom defaults come from dword_80180C/801808 (17/7); the stacks are
	// seeded with one entry each (focal length 250, zoom 1.0) and the eased values start
	// on those entries.
	ZHM3CameraConsole::ZHM3CameraConsole(ZHM3Camera* pMainCamera)
		: ZHM3CameraBase(pMainCamera)
		, m_Coli()
		, m_Spring()
		, m_vFocalPoint()
		, m_vShoulderTarget()
		, m_fBoomHeight(kBoomHeightNormal)
		, m_fBoomDist(kBoomDistNormal)
		, m_fZoomCurrent(1.0f)
		, m_fFocalLength(kDefaultFocalLength)
		, m_fModeBlend(0.0f)
		, m_bFastSpring(false)
		, m_bActive(false)
		, m_nZoomStackCount(1)
		, m_afZoomStack{1.0f, 0.0f, 0.0f, 0.0f, 0.0f}
		, m_nFocalStackCount(1)
		, m_afFocalLenStack{kDefaultFocalLength, 0.0f, 0.0f, 0.0f, 0.0f}
	{
	}

	// PC 0x4715C0 - the console camera has no per-frame Update body.
	void ZHM3CameraConsole::Update()
	{
	}


	// PC 0x5E5210.
	void ZHM3CameraConsole::Activate()
	{
		const ZHM3Camera* pMainCamera = m_pMainCamera;
		const int eMode = pMainCamera ? pMainCamera->m_eCameraMode : eCameraMode_None;

		if (!m_bActive)
		{
			switch (eMode)
			{
				case eCameraMode_None:
					ActivateLevelSpecific();
					break;
				case eCameraMode_Console:
					ActivateFollowAngles();
					break;
				case eCameraMode_HideCloset:
				case eCameraMode_Positional:
				case eCameraMode_Dialog:
					ActivateFollowGeomAngles();
					break;
				default:
					ActivateLookAtPoint();
					break;
			}
		}

		// PC 0x5E5210: modes 2/3/9 reuse the current look-at point as the pose offset.
		if (eMode == eCameraMode_1stPerson || eMode == eCameraMode_Scope || eMode == eCameraMode_Binocular)
		{
			if (pMainCamera)
				m_vPoseOffset = pMainCamera->m_vCurrentLookAtPoint;

			ZHitman3* pHitman = GetHitman();
			if (pHitman && pHitman->IsCrouching(true) && fabsf(m_vPoseOffset.y + 55.0f) < 3.0f)
				m_vPoseOffset.y = -32.0f;
		}

		UpdateFocalPoint();

		if (eMode != eCameraMode_Console)
		{
			// PC 0x5E5210 copies the fresh focal point into the spring's current vector
			// (0x164) and resets its frame stamp, snapping the camera onto the focal point.
			m_Spring.m_vCurrent = m_vFocalPoint;
			m_Spring.ResetTimestamp();
		}

		m_bActive = true;
	}

	// PC 0x5E42A0.
	void ZHM3CameraConsole::Deactivate()
	{
		m_bActive = false;
	}

	// PC 0x5E47A0.
	void ZHM3CameraConsole::UpdateInput()
	{
		Glacier::Vector3 vTurn;
		ZHM3CameraBase::ReadTurnInput(vTurn);
		m_fAngleYaw -= vTurn.x * kTurnSpeed;
		m_fAnglePitch += vTurn.y * kTurnSpeed;

		const ZHitman3* pHitman = GetHitman();
		if (pHitman && pHitman->m_pHumanShieldTarget)
			m_fAnglePitch = Glacier::clamp(m_fAnglePitch, kPitchHumanShieldMin, kPitchHumanShieldMax);
		else
			m_fAnglePitch = Glacier::clamp(m_fAnglePitch, kPitchMin, kPitchMax);

		// Wrap the yaw back into (-pi, pi].
		if (m_fAngleYaw > kPi)
			m_fAngleYaw -= kTwoPi;
		else if (m_fAngleYaw < -kPi)
			m_fAngleYaw += kTwoPi;

		if (g_bDebugConsoleCameraRootPoint)
		{
			Glacier::Vector3 vDebugRoot;
			CameraGeom()->GetRootPoint(vDebugRoot);
		}
	}

	// PC 0x5E5370.
	void ZHM3CameraConsole::UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos)
	{
		if (!m_pMainCamera || !m_pMainCamera->FollowGeom())
			return;

		UpdateInput();
		UpdateFocalPoint();

		Glacier::Vector3 vFocalPoint;
		CalculateCameraPosition(vPos, vFocalPoint);

		if (m_Coli.CheckColi(vFocalPoint, vPos))
		{
			// Pull the camera back along its boom by the accepted collision distance.
			Glacier::Vector3 vPull;
			Glacier::vsub(vPull, vPos, vFocalPoint);
			Glacier::vsetlen(vPull, m_Coli.GetShrinkDistance());
			Glacier::vadd(vPos, vFocalPoint, vPull);
		}

		CalcCameraMatFromPosPos(mMat, vPos, vFocalPoint);
	}

	// PC 0x5E48D0. vOutFocal receives the smoothed focal point (Y clamped between the raw
	// focal Y and focal Y - 100), vOutPos receives focal + forward * focalLength.
	void ZHM3CameraConsole::CalculateCameraPosition(Glacier::Vector3& vOutPos, Glacier::Vector3& vOutFocal)
	{
		vOutFocal = m_vFocalPoint;

		m_Spring.m_fCoeff = m_bFastSpring ? kFastSpringCoeff : kSpringCoeff;
		m_Spring.m_eState = 0;

		Glacier::Vector3 vTarget = vOutFocal;
		m_Spring.Update(vTarget); // integrates m_vCurrent and writes it back into vTarget

		// PC 0x5E48D0 clamps the smoothed Y against the raw focal Y and focal Y - 100.
		if (m_Spring.m_vCurrent.y < vOutFocal.y - kFocalPullback)
			m_Spring.m_vCurrent.y = vOutFocal.y - kFocalPullback;
		else if (m_Spring.m_vCurrent.y > vOutFocal.y)
			m_Spring.m_vCurrent.y = vOutFocal.y;
		vOutFocal.y = m_Spring.m_vCurrent.y;

		// Forward direction from the current yaw/pitch (PC calls vtable slot [1] with roll 0).
		CameraCalcRotVector(vOutPos, m_fAngleYaw, m_fAnglePitch, 0.0f);

		// Ease the focal length towards the focal-length stack top at twice the gap rate,
		// capped at 5 per frame.
		ZASSERT(m_nFocalStackCount > 0);
		if (m_nFocalStackCount > 0)
		{
			const float fTarget = m_afFocalLenStack[m_nFocalStackCount - 1];
			float fRate = 2.0f * fabsf(fTarget - m_fFocalLength);
			if (fRate > kFocalRateMax)
				fRate = kFocalRateMax;
			Glacier::PullToValue(m_fFocalLength, fTarget, fRate);
		}

		Glacier::vsetlen(vOutPos, m_fFocalLength);
		Glacier::v3add(vOutPos, vOutFocal);
	}

	// PC 0x5E4890 (virtual slot [11]). The bool argument is ignored.
	void ZHM3CameraConsole::GetCameraFocalPoint(Glacier::Vector3& vFocalPoint, bool bApplyPoseOffset)
	{
		(void)bApplyPoseOffset;
		vFocalPoint = m_vFocalPoint;
	}

	// PC 0x5E4A80.
	void ZHM3CameraConsole::UpdateFocalPoint()
	{
		ZHitman3* pHitman = GetHitman();

		// Blend the shoulder target in for the wall/climb style movements.
		float fBlendTarget = 0.0f;
		if (pHitman)
		{
			switch (pHitman->GetActiveMovementType())
			{
				case Glacier::HM3MC_CLIMBWALL:      // 10
				case Glacier::HM3MC_PULLUPONTOWALL: // 15
				case Glacier::HM3MC_CLIMBLADDER:    // 17
				case Glacier::HM3MC_CLIMBDRAINPIPE: // 18
				case Glacier::HM3MC_JUMPBALCONY:    // 23
					m_vShoulderTarget = Glacier::Vector3(0.0f, 180.0f, 25.0f);
					fBlendTarget = 1.0f;
					break;

				case Glacier::HM3MC_WALLHUG: // 11
				{
					m_vShoulderTarget = Glacier::Vector3(0.0f, 180.0f, -25.0f);
					Glacier::ZMovementBase* pMovement = pHitman->GetActiveMovement();
					ZASSERT(pMovement != nullptr && pMovement->m_lType == Glacier::HM3MC_WALLHUG);
					const auto* pHugWall = static_cast<const ZHM3MovementHugWall*>(pMovement);
					if (pHugWall->m_eStatus == eDismountToDrainPipe)
						m_vShoulderTarget.z = 0.0f;
					fBlendTarget = 1.0f;
					break;
				}

				default:
					fBlendTarget = 0.0f;
					break;
			}
		}
		Glacier::PullToValue(m_fModeBlend, fBlendTarget, Glacier::g_pSysInterface->DeltaFrameTime * 10.0f);

		// World-space shoulder target.
		Glacier::Vector3 vShoulderWorld = m_vShoulderTarget;
		if (pHitman)
			pHitman->GetRootPoint(vShoulderWorld);

		// Ease the zoom factor towards the zoom stack top.
		ZASSERT(m_nZoomStackCount > 0);
		if (m_nZoomStackCount > 0)
		{
			const float fTarget = m_afZoomStack[m_nZoomStackCount - 1];
			const float fRate = 2.0f * fabsf(fTarget - m_fZoomCurrent) * Glacier::g_pSysInterface->DeltaFrameTime;
			Glacier::PullToValue(m_fZoomCurrent, fTarget, fRate);
		}

		const bool bRestrictedBoom = pHitman
			&& (pHitman->HasWeaponInEitherHand() || pHitman->IsCameraBoomRestricted());
		const float fBoomHeightTarget = bRestrictedBoom ? kBoomHeightSpecial : kBoomHeightNormal;
		const float fBoomDistTarget = bRestrictedBoom ? kBoomDistSpecial : kBoomDistNormal;
		{
			const float fRate = Glacier::g_pSysInterface->DeltaFrameTime * 100.0f;
			Glacier::PullToValue(m_fBoomHeight, fBoomHeightTarget, fRate);
			Glacier::PullToValue(m_fBoomDist, fBoomDistTarget, fRate);
		}

		// Base focal point from the camera pipeline, then apply the boom in hitman space.
		Glacier::Vector3 vFocalRaw; // PC keeps this pre-offset copy as the ray origin
		ZHM3CameraBase::GetCameraFocalPoint(vFocalRaw, false);

		Glacier::Vector3 vFocal = vFocalRaw;
		Glacier::Vector3 vBoom;
		Glacier::vset(vBoom, cosf(m_fAngleYaw), 0.0f, sinf(m_fAngleYaw));
		Glacier::vsetlen(vBoom, -(m_fBoomDist * m_fZoomCurrent));
		vBoom.y = -(m_fZoomCurrent * m_fBoomHeight);
		Glacier::v3add(vFocal, vBoom);
		AddPoseOffset(vFocal);

		// Blend towards the world-space shoulder target.
		Glacier::Vector3 vTarget;
		Glacier::vpul(vTarget, vFocal, vShoulderWorld, m_fModeBlend);

		// Clip the focal ray (raw focal -> blended target, extended by 10) against the
		// level; the hitman's own collision bit is cleared for the cast (PC 0x5E4A80).
		Glacier::Vector3 vRayDir;
		Glacier::vsub(vRayDir, vTarget, vFocalRaw);
		const float fRayLen = Glacier::vlen(vRayDir);
		Glacier::vsetlen(vRayDir, fRayLen + kFocalRayExtend);

		Glacier::COLI coli;
		coli.lp = vFocalRaw;
		coli.ln = vRayDir;

		const bool bHitmanValid = pHitman && pHitman->BaseGeom() != nullptr;
		uint32_t lControl = 0;
		if (bHitmanValid)
		{
			lControl = pHitman->BaseGeom()->m_lControl & 2u;
			pHitman->BaseGeom()->SetControl(0, lControl);
		}

		const bool bHit = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
			&coli, Glacier::GT_StdObjs, 255, -1, true, false);

		if (bHitmanValid)
			pHitman->BaseGeom()->SetControl(lControl, 0);

		if (bHit)
		{
			Glacier::Vector3 vPull;
			Glacier::vsub(vPull, coli.cp, vFocalRaw);
			Glacier::vsetlen(vPull, (fRayLen + kFocalRayExtend) * coli.t - kFocalRayExtend);
			Glacier::vadd(vTarget, vFocalRaw, vPull);
		}

		m_vFocalPoint = vTarget;
	}

	// PC 0x5E4740 (mode 0): level specific setup with a follow-geometry fallback.
	void ZHM3CameraConsole::ActivateLevelSpecific()
	{
		if (ZHitman3* pHitman = GetHitman())
			static_cast<ZHM3MovementControl*>(pHitman)->m_vTurn = Glacier::ZVector2(0.0f, 0.0f);

		const auto* pGameData = static_cast<const ZHM3GameData*>(Glacier::g_pGameData);
		if (!pGameData)
		{
			ActivateFollowGeomAngles();
			return;
		}

		const char* pLevel = ZLevelLinking::LevelNumToName(pGameData->m_LevelLinking.GetCurrentLevelNum());
		if (pLevel && TryApplyLevelCamAngles(pLevel))
			return;

		ActivateFollowGeomAngles();
	}

	// PC 0x5E43C0.
	bool ZHM3CameraConsole::TryApplyLevelCamAngles(const char* pLevelName)
	{
		const ZHM3LevelCamAngles* pAngles = FindLevelCamAngles();
		if (!pAngles)
			return false;

		for (const SLevelAngleEntry& entry : kLevelAngleTable)
		{
			if (!EqualNoCase(pLevelName, entry.m_pLevel))
				continue;
			if (!(pAngles->*entry.m_pAngleSet))
				return false;

			m_fAnglePitch = pAngles->*entry.m_pPitch;
			m_fAngleYaw = pAngles->*entry.m_pYaw;
			if (!entry.m_bRadians)
			{
				m_fAnglePitch *= kDegToRad;
				m_fAngleYaw *= kDegToRad;
			}
			return true;
		}

		return false;
	}

	const ZHM3LevelCamAngles* ZHM3CameraConsole::FindLevelCamAngles()
	{
		if (!m_pMainCamera || !m_pMainCamera->m_pBaseGeom)
			return nullptr;

		Glacier::ZEventBase* pEvent = m_pMainCamera->m_pBaseGeom->FindEvent("ZHM3LevelCamAngles");
		return static_cast<const ZHM3LevelCamAngles*>(pEvent);
	}

	// PC 0x5E4380 (mode 1): adopt the main camera's stored angles.
	void ZHM3CameraConsole::ActivateFollowAngles()
	{
		if (!m_pMainCamera || !m_pMainCamera->FollowGeom())
			return;

		m_fAngleYaw = m_pMainCamera->m_fAngleYaw;     // +0x74
		m_fAnglePitch = m_pMainCamera->m_fAnglePitch; // +0x78
		m_fAngleRoll = m_pMainCamera->m_fAngleRoll;   // +0x7C
	}

	// PC 0x5E42B0 (modes 5/7/8 and the mode 0 fallback): derive yaw (and a climb pitch)
	// from the follow geometry's root X row.
	void ZHM3CameraConsole::ActivateFollowGeomAngles()
	{
		if (!m_pMainCamera)
			return;

		Glacier::ZGEOM* pFollow = m_pMainCamera->FollowGeom();
		if (!pFollow)
			return;

		Glacier::Matrix3x3 mRoot;
		Glacier::Vector3 vPos;
		pFollow->GetRootTM(mRoot, vPos);
		const float* pRoot = mRoot.Get();

		m_fAnglePitch = kDefaultPitch;

		ZHitman3* pHitman = GetHitman();
		if (pHitman && pHitman->GetActiveMovementType() == Glacier::HM3MC_CLIMBWINDOW)
		{
			if (pHitman->m_bLandingOnLedge)
			{
				pHitman->m_bLandingOnLedge = false;
				m_fAngleYaw = Glacier::GetAngle(-pRoot[2], pRoot[0]);
			}
			else
			{
				m_fAngleYaw = Glacier::GetAngle(pRoot[2], -pRoot[0]);
				m_fAnglePitch = kLedgePitch;
			}
		}
		else
		{
			m_fAngleYaw = Glacier::GetAngle(pRoot[2], -pRoot[0]);
		}
	}

	// PC 0x5E4670 (default): aim at the refreshed current look-at point.
	void ZHM3CameraConsole::ActivateLookAtPoint()
	{
		ZHM3Camera* pMainCamera = m_pMainCamera;
		if (!pMainCamera)
			return;

		Glacier::Vector3 vLookAt = pMainCamera->m_vCurrentLookAtPoint; // +0x8C

		pMainCamera->AlignToLookAtPoint(vLookAt);

		Glacier::Vector3 vDir;
		Glacier::vsub(vDir, vLookAt, m_vFocalPoint);
		Glacier::vnorm(vDir);

		m_fAnglePitch = -asinf(Glacier::clamp(vDir.y, -1.0f, 1.0f));
		m_fAngleYaw = Glacier::GetAngle(-vDir.z, vDir.x);
	}
}
