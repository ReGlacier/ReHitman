#include <BloodMoney/Engine/ZHM3CameraScope.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <Glacier/RTP/VirtualTables.h>
#include <BloodMoney/Engine/ZHM3OverlayCameraClass.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustomTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustomTemplate.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniAssert.h>

#undef PlaySound // Windows-macro collision with ZSDOwner::PlaySound

#include <cmath>

namespace Hitman
{
	namespace
	{
		// ---------------------------------------------------------------------------
		// File-local PC constants.
		// ---------------------------------------------------------------------------

		// PC dword_802B20: turn speed multiplier per zoom level (static default 1.0,
		// rewritten by ApplyZoomLevel and reset to 1.0 on deactivate).
		float s_fZoomTurnFactor = 1.0f;

		// PC unk_9B0E10 (BOOL-style, static -1): when zero the scope weapon sway is applied.
		int s_nScopeSwayEnabled = -1;

		// PC flt_9B112C / flt_9B1130: mouse delta accumulators maintained by the input
		// system (static -1.0). Thresholds in PC 0x5E57B0: 0.7 (gamepad) / 20.0 (mouse).
		float s_fMouseDeltaX = -1.0f;
		float s_fMouseDeltaY = -1.0f;

		// ---------------------------------------------------------------------------
		// File-local helpers.
		// ---------------------------------------------------------------------------

		ZHitman3* GetHitman()
		{
			return static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
		}

		Glacier::ZSDOwner* GetSoundDefOSD()
		{
			return static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pSoundDef_OSD;
		}

		Glacier::ZSoundDllBase* GetSoundDll()
		{
			return Glacier::g_pSysInterface->GetSoundDll();
		}

		void SetCamGeomDirty(Glacier::ZCAMERA* pCam)
		{
			ZASSERT(pCam);
			pCam->CameraCon |= 2u;
		}

		void SecondaryCamAdjustPlacement(Glacier::ZCAMERA* pSecondary, Glacier::ZMat3x3& mMat, Glacier::ZVector3& vPos)
		{
			pSecondary->SetRootTM(mMat, vPos); // PC vtable +156, ZGEOM::SetRootTM
		}

		void SecondaryCamSetFilterWindow(Glacier::ZCAMERA* pSecondary, const float afRect[4])
		{
			const Glacier::ZVector4 viewport(afRect[0], afRect[1], afRect[2], afRect[3]);
			pSecondary->SetViewport(&viewport); // PC vtable +516
		}

		void SecondaryCamBindSubWindow(Glacier::ZCAMERA* pSecondary, const Glacier::ZCAMERA* pGeom)
		{
			pSecondary->SetBackColor(static_cast<int>(pGeom->BackCol)); // PC vtable +480
		}

		void SecondaryCamUpdateViewport(Glacier::ZCAMERA* pSecondary)
		{
			pSecondary->ActivateCam(); // PC vtable +536
		}

		void SecondaryCamResetViewport(Glacier::ZCAMERA* pSecondary)
		{
			pSecondary->DeactivateCam(); // PC vtable +540
		}

		// PC 0x5E2720: notifies the overlay camera object (m_pMainCamera+0xBC) about a
		// zoom step - vtable slot 74 (0x128), then flags +0x220 byte and clears +0x224.
		void NotifyOverlayZoom(ZHM3Camera* pMainCamera)
		{
			ZHM3OverlayCameraClass* pOverlay = pMainCamera->m_pOverlayCamera;
			ZASSERT(pOverlay);

			pOverlay->SendCommand(pOverlay->m_pSniperShutter, pOverlay->m_msgActivate, nullptr);
			pOverlay->m_bZoomShutterActive = true;
			pOverlay->m_iChangeFOVStatus = 0;
		}

		// PC body of ZSDOwner::PlaySound on the right hand weapon template (ids 14/15).
		void PlayWeaponZoomSound(bool bZoomIn)
		{
			ZHitman3* pHitman = GetHitman();
			Glacier::ZItem* pItem = pHitman ? pHitman->GetRHandItem() : nullptr;
			ZHM3ItemTemplateWeapon* pTemplate = pItem ? ZHM3ItemTool::GetHM3ItemTemplateWeapon(pItem) : nullptr;
			if (pTemplate)
			{
				pTemplate->m_SoundDef.PlaySound(bZoomIn ? 14 : 15);
			}
		}

		// PC Audio::StopSound(handle*): stops the referenced sound object and clears it.
		void StopSoundHandle(Glacier::SREF& rHandle)
		{
			if (rHandle == 0)
			{
				return;
			}
			if (Glacier::ZSoundDllBase* pSoundDll = GetSoundDll())
			{
				if (Glacier::ZSoundObject* pSound = pSoundDll->SRefToPtr(rHandle))
				{
					pSound->Stop();
				}
			}
			rHandle = 0;
		}

		// PC 0x5E5740: weapon sway added on top of the requested yaw/pitch.
		void ApplyScopeSway(ZHM3CameraScope* pScope, float& fYaw, float& fPitch)
		{
			const float fT = static_cast<float>(Glacier::g_pSysInterface->FrameTime) * pScope->m_fSwayRate;

			fYaw += std::sin(std::sin(1.13f * fT)) * pScope->m_fSwayAmp * pScope->m_fSwayScale * 0.0040000002f;
			fPitch += std::sin(std::sin(fT)) * pScope->m_fSwayAmp * pScope->m_fSwayScale * 0.02f;
		}

		// PC 0x5E57B0: movement driven sway accumulation and clamping.
		void AccumulateScopeSway(ZHM3CameraScope* pScope, const Glacier::Vector3& vTurn)
		{
			const float fLimit = Glacier::g_pSysInterface->m_bUseGameController ? 0.69999999f : 20.0f;
			if (std::fabs(s_fMouseDeltaX) > fLimit || std::fabs(s_fMouseDeltaY) > fLimit)
			{
				float fMove = std::fabs(vTurn.y * 0.40000001f);
				const float fMoveY = std::fabs(vTurn.x * 0.53333336f);
				if (fMove <= fMoveY)
				{
					fMove = fMoveY;
				}
				pScope->m_fSwayScale += fMove * pScope->m_fSwayAmp;
			}

			pScope->m_fSwayScale *= pScope->m_fSwayDecay;

			float fMin = 1.0f;
			float fMax = 10.0f;
			if (ZHitman3* pHitman = GetHitman())
			{
				if ((pHitman->m_CurrentStatusExtended & 0x800u) != 0
					|| (pHitman->m_CurrentStatusExtended & 0x180000u) != 0)
				{
					fMin = 0.75f;
					fMax = 7.5f;
				}
			}

			if (pScope->m_fSwayScale >= fMax)
			{
				pScope->m_fSwayScale = fMax;
			}
			else if (pScope->m_fSwayScale <= fMin)
			{
				pScope->m_fSwayScale = fMin;
			}
		}
	}

	const Glacier::RTP::ZPropertyInfo& ZHM3CameraScope::GetProperties() const
	{
		return Info;
	}

#	pragma region " --- RTTI --- "
	// PC 0x813034 = { nullptr (empty property chain at 0x813030), &ZHM3Camera1stPerson::Info(0x813028) }.
	// The scope camera serializes no own RTP properties.
	STATIC_CLASS_VAR_IMPL(ZHM3CameraScope, Glacier::RTP::ZPropertyInfo, Info, 0x00813034,
		(Glacier::RTP::ZPropertyInfo{
			.First = nullptr,
			.Super = &ZHM3Camera1stPerson::Info,
			.Name = nullptr
		}));
#	pragma endregion

	ZHM3CameraScope::ZHM3CameraScope(ZHM3Camera* pMainCamera)
		: ZHM3Camera1stPerson(pMainCamera)
	{
		// PC 0x5E6280.
		m_iZoomLevel = 0;                       //0x34
		m_pPFSetEvent = nullptr;                //0x7C
		m_pPFCollectionEvent = nullptr;         //0x80
		m_iNumZoomLevels = 0;                   //0x68
		m_bUseSecondaryCamGeom = false;         //0x39
		m_afFilterRect[0] = 0.0f;               //0x3C
		m_afFilterRect[1] = 0.0f;               //0x40
		m_fSwayScale = 1.0f;                    //0x58
		m_fSwayRate = 1.0f;                     //0x5C
		m_fSwayAmp = 1.0f;                      //0x64
		m_fSwayDecay = 0.95f;                   //0x60
		m_fTurnMultiplier = 1.0f;               //0x6C
		m_fLastZoomTime = -0.2f;                //0x70
		m_afFilterRect[2] = 1.0f;               //0x44
		m_afFilterRect[3] = 1.0f;               //0x48
	}

	void ZHM3CameraScope::CameraCalcRotVector(Glacier::Vector3& vRotVec, float fYaw, float fPitch, float fRoll)
	{
		// PC 0x5E5B50: adds the weapon sway to the requested angles before rotating.
		if (s_nScopeSwayEnabled == 0)
		{
			ApplyScopeSway(this, fYaw, fPitch);
		}
		ZHM3CameraBaseFunc::CameraCalcRotVector(vRotVec, fYaw, fPitch, fRoll);
	}

	void ZHM3CameraScope::Update()
	{
		// PC 0x5E64F0. The PC prologue also evaluates hitman+0xFA0 * hitman+0x794 through
		// 0x5EF750 and discards the result (pure read, no side effects).
		UpdateInput();
		UpdateExitTimeout();

		if (m_pMainCamera->m_eActiveMode != eCameraMode_Scope)
		{
			return;
		}

		ZHitman3* pHitman = GetHitman();
		const bool bInputActive = pHitman && pHitman->m_bActive;
		ZHM3OverlayCameraClass* pOverlay = m_pMainCamera->m_pOverlayCamera;

		if (pOverlay && pOverlay->m_pSniperShutter)
		{
			if (pOverlay->m_bZoomShutterActive)
			{
				// Zoom steps were forwarded to the overlay camera; apply once it reports back.
				if (pOverlay->m_iChangeFOVStatus == 1)
				{
					ApplyZoomLevel(m_iZoomLevel);
				}
			}
			else if (bInputActive && pHitman->m_Camera.m_bCameraZoomIn)
			{
				if (m_iZoomLevel < m_iNumZoomLevels)
				{
					NotifyOverlayZoom(m_pMainCamera);
					++m_iZoomLevel;
					PlayWeaponZoomSound(true);
				}
			}
			else if (bInputActive && pHitman->m_Camera.m_bCameraZoomOut)
			{
				if (m_iZoomLevel > 0)
				{
					NotifyOverlayZoom(m_pMainCamera);
					--m_iZoomLevel;
					PlayWeaponZoomSound(false);
				}
			}
			else if (bInputActive && pHitman->m_Camera.m_bCameraZoom)
			{
				m_iZoomLevel = (m_iZoomLevel >= m_iNumZoomLevels) ? 0 : m_iZoomLevel + 1;
				NotifyOverlayZoom(m_pMainCamera);
			}
		}
		else if (m_iNumZoomLevels != 0)
		{
			// Rate limited path: at most one step per 0.2 seconds.
			if (Glacier::g_pSysInterface->FrameTime.secs >= static_cast<int>((m_fLastZoomTime + 0.2f) * 1024.0f))
			{
				const int iPrevLevel = m_iZoomLevel;

				if (bInputActive && pHitman->m_Camera.m_bCameraZoomIn)
				{
					if (m_iZoomLevel < m_iNumZoomLevels)
					{
						++m_iZoomLevel;
						m_fLastZoomTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625f;
						PlayWeaponZoomSound(true);
					}
				}
				else if (bInputActive && pHitman->m_Camera.m_bCameraZoomOut)
				{
					if (m_iZoomLevel > 0)
					{
						--m_iZoomLevel;
						m_fLastZoomTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625f;
						PlayWeaponZoomSound(false);
					}
				}
				else if (bInputActive && pHitman->m_Camera.m_bCameraZoom)
				{
					m_iZoomLevel = (m_iZoomLevel >= m_iNumZoomLevels) ? 0 : m_iZoomLevel + 1;
					m_fLastZoomTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625f;
				}

				if (iPrevLevel != m_iZoomLevel)
				{
					ApplyZoomLevel(m_iZoomLevel);
				}
			}
		}
	}

	void ZHM3CameraScope::UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos)
	{
		// PC 0x5E56F0 (shared with ZHM3CameraBinocular).
		ZHM3Camera1stPerson::UpdateCameraPosition(mMat, vPos);

		if (Glacier::ZCAMERA* pSecondary = m_pMainCamera->m_pSecondaryCamera)
		{
			SecondaryCamAdjustPlacement(pSecondary, mMat, vPos);
		}
	}

	void ZHM3CameraScope::ApplyZoomLevel(int iZoomLevel)
	{
		// PC 0x5E5D40.
		Glacier::ZCAMERA* pTarget = m_bUseSecondaryCamGeom
			? m_pMainCamera->m_pSecondaryCamera
			: static_cast<Glacier::ZCAMERA*>(CameraGeom());

		m_iZoomLevel = iZoomLevel;

		switch (iZoomLevel)
		{
			case 0:  s_fZoomTurnFactor = 0.5f; break;
			case 1:  s_fZoomTurnFactor = 0.40000001f; break;
			case 2:  s_fZoomTurnFactor = 0.30000001f; break;
			case 3:  s_fZoomTurnFactor = 0.2f; break;
			default: s_fZoomTurnFactor = 1.0f; break;
		}

		if (!pTarget)
		{
			return;
		}

		const float fFov = m_afZoomFov[m_iZoomLevel];
		pTarget->FOV = fFov;
		SetCamGeomDirty(pTarget);
		pTarget->m_TargetLen = 5.0f;

		float fProgress = (m_afZoomFov[0] - fFov) * 0.75f / (m_afZoomFov[0] - m_afZoomFov[3]);
		if (fProgress > 1.0f)
		{
			fProgress = 1.0f;
		}
		const float fTurnFactor = 1.0f - fProgress;

		m_fTurnMultiplier = fTurnFactor;
		if (ZHitman3* pHitman = GetHitman())
		{
			// PC movementControl turn multiplier pair (pad[12]/pad[16]).
			pHitman->m_vTurnMultiplier.x = fTurnFactor;
			pHitman->m_vTurnMultiplier.y = fTurnFactor;
		}
	}

	void ZHM3CameraScope::UpdateExitTimeout()
	{
		// PC 0x5E5C50: auto leave the scope 0.5s after activation when the UI asks for it.
		if (Glacier::g_pSysInterface->FrameTime.secs < static_cast<int>((m_fActivateTime + 0.5f) * 1024.0f))
		{
			return;
		}

		ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
		ZGui* pGui = pGameData->m_Gui;
		if (!pGui)
		{
			return;
		}
		unsigned char* pGuiBytes = reinterpret_cast<unsigned char*>(pGui);
		// PC 0x65C710(pGui + 0x10) refreshes the gui element at +0x10 from the global zoom
		// action handle (unk_9B2828); that helper is unreversed and therefore not emitted.

		if (pGuiBytes[0x2D])
		{
			if ((pGuiBytes[0x50] & 8) == 0)
			{
				if (m_pMainCamera->m_eActiveMode == eCameraMode_Scope)
				{
					ZHitman3* pHitman = pGameData->m_Hitman3;
					if (pHitman && pHitman->m_Flags.m_bFireWeapon)
					{
						// PC ZHM3WeaponsControl::IsFiringWeapon/ResetFireWeapon.
						pHitman->m_Flags.m_bFireWeapon = 0;
					}
					if (!Glacier::g_pSysInterface->m_bUseGameController)
					{
						m_pMainCamera->PopCameraMode(eCameraMode_None);
						pGuiBytes[0x2D] = 0;
						return;
					}
					m_pMainCamera->SetCameraMode(eCameraMode_Console); // PC 0x5E0F30(cam, 1)
				}
				pGuiBytes[0x2D] = 0;
			}
		}
	}

	void ZHM3CameraScope::InitSwayFromWeapon()
	{
		// PC 0x5E5E30.
		ZHitman3* pHitman = GetHitman();
		ZASSERT(pHitman);

		Glacier::ZItem* pItem = pHitman->GetRHandItem();
		ZHM3ItemTemplateWeapon* pTemplate = pItem ? ZHM3ItemTool::GetHM3ItemTemplateWeapon(pItem) : nullptr;
		ZASSERT(pTemplate); // PC asserts right hand item is a weapon with a weapon template.

		const bool bCustomTemplate = (ZHM3ItemWeaponCustomTemplate::m_Mask & pTemplate->GetObjectId())
			== ZHM3ItemWeaponCustomTemplate::m_Id;

		if (bCustomTemplate)
		{
			const int iType = static_cast<int>(ZHM3ItemTool::GetHM3Type(pItem));
			if (iType == 2 || iType == 3)
			{
				// Sniper rifles (PC HM3 types 2/3) get the strong fixed sway.
				m_fSwayAmp = 0.30000001f;
				m_fSwayRate = 0.30000001f;
				return;
			}

			m_fSwayAmp = 1.0f;
			if (void* pCustomData = static_cast<ZHM3ItemWeaponCustomTemplate*>(pTemplate)->GetCustomData())
			{
				// PC byte(customData + 16) holds the custom weapon feature bitfield.
				const Glacier::uchar nFeatureBits = reinterpret_cast<const Glacier::uchar*>(pCustomData)[0x10];
				if (nFeatureBits & 0x40)
				{
					m_fSwayAmp = 0.60000002f;
					m_fSwayRate = 0.75f;
				}
				if (static_cast<char>(nFeatureBits) < 0)
				{
					m_fSwayAmp *= 0.33333001f;
					m_fSwayRate *= 0.5f;
				}
			}
		}
		else
		{
			m_fSwayAmp = 0.64999998f;
			m_fSwayRate = 0.75f;
		}
	}

	void ZHM3CameraScope::SetupPostFilterEvents()
	{
		// PC 0x5E5960.
		Glacier::CCom* pSceneCom = Glacier::g_pSysInterface->m_pEngineData->GetSceneCom();
		ZASSERT(pSceneCom);

		Glacier::ZREF rCollectionRef = 0;
		pSceneCom->GetVal("InventoryPFCollection", reinterpret_cast<int*>(&rCollectionRef));
		ZASSERT(rCollectionRef);

		Glacier::ZGEOM* pCollectionGeom = Glacier::ZGEOM::RefToPtr(rCollectionRef);
		m_pPFCollectionEvent = static_cast<Glacier::ZPostFilterCollectionEvent*>(pCollectionGeom->FindEvent("PostFilterCollection"));
		ZASSERT(m_pPFCollectionEvent);

		Glacier::ZREF rSetRef = 0;
		pSceneCom->GetVal("InventoryPFSet", reinterpret_cast<int*>(&rSetRef));
		ZASSERT(rSetRef);

		Glacier::ZGEOM* pSetGeom = Glacier::ZGEOM::RefToPtr(rSetRef);
		m_pPFSetEvent = static_cast<Glacier::ZPostFilterSetEvent*>(pSetGeom->FindEvent("PostFilterSet"));
		if (m_pPFSetEvent)
		{
			m_pPFSetEvent->SetiPrim(m_pPFCollectionEvent->m_PrimIndex);                               // PC 0x536580
			m_pPFSetEvent->m_PostFilterInfo.m_Priority = static_cast<Glacier::ZPostFilterPriority>(2); // PC 0x69FE30 (+0x58)
			const float fBlend = 1.0f;
			m_pPFSetEvent->SetfPriorityBlend(fBlend);
		}
	}

	void ZHM3CameraScope::Activate()
	{
		// PC 0x5E6310.
		ZHM3Camera1stPerson::Activate();

		Glacier::ZCAMERA* pGeom = static_cast<Glacier::ZCAMERA*>(CameraGeom());
		m_fSavedTargetLen = pGeom->m_TargetLen;

		GetHitman()->m_bVisibleToCameraUpdate = false;

		const float fFovDeg = pGeom->FOV * 57.295776f;
		m_fSwayScale = 1.0f;
		m_fSwayRate = 1.0f;

		constexpr float kDegToRad = 0.017453292f;
		constexpr float kDefaultFactors[4] = { 0.40000001f, 0.13333334f, 0.06666667f, 0.039999999f };
		constexpr float kSecondaryFactors[4] = { 0.2f, 0.1f, 0.057142857f, 0.036363635f };

		const bool bUseSecondary = m_bUseSecondaryCamGeom && m_pMainCamera->m_pSecondaryCamera != nullptr;
		const float* pFactors = bUseSecondary ? kSecondaryFactors : kDefaultFactors;
		for (int i = 0; i < 4; ++i)
		{
			m_afZoomFov[i] = fFovDeg * pFactors[i] * kDegToRad;
		}

		InitSwayFromWeapon();

		if (bUseSecondary)
		{
			Glacier::ZCAMERA* pSecondary = m_pMainCamera->m_pSecondaryCamera;
			SecondaryCamSetFilterWindow(pSecondary, m_afFilterRect);
			SecondaryCamBindSubWindow(pSecondary, pGeom);
			SecondaryCamUpdateViewport(pSecondary);
			SetupPostFilterEvents();
		}

		ApplyZoomLevel(m_iZoomLevel);
		m_fActivateTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625f;

		if (Glacier::ZSDOwner* pSoundDef = GetSoundDefOSD())
		{
			pSoundDef->SetEnsureOneChannel(false);
			if (Glacier::ZSoundObject* pSound = pSoundDef->PlaySoundNow(16, GetHitman(), nullptr)) // PC 0x4C3A60(def 16, hitman)
			{
				if (Glacier::ZSoundDllBase* pSoundDll = GetSoundDll())
				{
					m_hSound = pSoundDll->SPtrToRef(pSound);
				}
			}
			pSoundDef->SetEnsureOneChannel(true);
		}
	}

	void ZHM3CameraScope::Deactivate()
	{
		// PC 0x5E5A60.
		ZHM3Camera1stPerson::Deactivate();

		StopSoundHandle(m_hSound);

		ZHitman3* pHitman = GetHitman();
		pHitman->m_bVisibleToCameraUpdate = true;
		pHitman->m_vTurnMultiplier.x = 1.0f;
		pHitman->m_vTurnMultiplier.y = 1.0f;

		Glacier::ZCAMERA* pGeom = static_cast<Glacier::ZCAMERA*>(CameraGeom());
		pGeom->m_TargetLen = m_fSavedTargetLen;
		SetCamGeomDirty(pGeom);

		ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
		if (pHitman && !pHitman->KeepScopeZoomLevel())
			m_iZoomLevel = 0;

		if (m_pMainCamera->m_pSecondaryCamera)
		{
			SecondaryCamResetViewport(m_pMainCamera->m_pSecondaryCamera);
			if (m_pPFSetEvent)
			{
				const float fBlend = 0.0f;
				m_pPFSetEvent->SetfPriorityBlend(fBlend);
				const int32_t iPrim = 0;
				m_pPFSetEvent->SetiPrim(iPrim);
			}
		}

		m_fActivateTime = 0.0f;
		if (pGameData->m_Gui)
			pGameData->m_Gui->m_bHolsterScopeRequested = false;
		s_fZoomTurnFactor = 1.0f;
	}

	void ZHM3CameraScope::UpdateInput()
	{
		// PC 0x5E5BD0.
		Glacier::Vector3 vTurn;
		ReadTurnInput(vTurn);

		m_fAnglePitch += vTurn.y * 0.039999999f;
		if (m_fAnglePitch > 1.5358897f)
		{
			m_fAnglePitch = 1.5358897f;
		}
		else if (m_fAnglePitch < -1.5358897f)
		{
			m_fAnglePitch = -1.5358897f;
		}

		AccumulateScopeSway(this, vTurn);
	}
}
