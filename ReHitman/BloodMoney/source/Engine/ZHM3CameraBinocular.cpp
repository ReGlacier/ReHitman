#include <BloodMoney/Engine/ZHM3CameraBinocular.h>

#include <Glacier/RTP/VirtualTables.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZItemUpgradeSelector.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Audio/ZSDOwner.h>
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
		// PC constants of 0x5E73C0/0x5E7630.
		constexpr float kBinocularMinFovFactor = 0.022222223f; // ~45x zoom
		constexpr float kBinocularMaxFovFactor = 0.5f;         // 2x zoom

		// ---------------------------------------------------------------------------
		// File-local helpers.
		// ---------------------------------------------------------------------------

		ZHitman3* GetHitman()
		{
			return static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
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

		void SecondaryCamSetFilterWindow(Glacier::ZCAMERA* pSecondary, const float afRect[4])
		{
			const Glacier::ZVector4 viewport(afRect[0], afRect[1], afRect[2], afRect[3]);
			pSecondary->SetViewport(&viewport); // PC vtable +516
		}

		void SecondaryCamUpdateViewport(Glacier::ZCAMERA* pSecondary)
		{
			pSecondary->ActivateCam(); // PC vtable +536
		}

		void SecondaryCamResetViewport(Glacier::ZCAMERA* pSecondary)
		{
			pSecondary->DeactivateCam(); // PC vtable +540
		}

		Glacier::ZSoundObject* ResolveSoundRef(Glacier::SREF hSound)
		{
			if (hSound == 0)
			{
				return nullptr;
			}
			Glacier::ZSoundDllBase* pSoundDll = GetSoundDll();
			return pSoundDll ? pSoundDll->SRefToPtr(hSound) : nullptr;
		}

		Glacier::SREF SoundRefOf(Glacier::ZSoundObject* pSound)
		{
			Glacier::ZSoundDllBase* pSoundDll = GetSoundDll();
			return (pSoundDll && pSound) ? pSoundDll->SPtrToRef(pSound) : 0;
		}

		// PC ZSoundObject::SetFadeOut(0.2, 0, 0) + handle clear.
		void FadeOutSound(Glacier::SREF& rHandle)
		{
			if (Glacier::ZSoundObject* pSound = ResolveSoundRef(rHandle))
			{
				pSound->SetFadeOut(0.2f, 0.0f, 0.0f);
			}
			rHandle = 0;
		}

		// PC Audio::StopSound(handle*).
		void StopSoundHandle(Glacier::SREF& rHandle)
		{
			if (Glacier::ZSoundObject* pSound = ResolveSoundRef(rHandle))
			{
				pSound->Stop();
			}
			rHandle = 0;
		}

		void SetLoopSpeed(Glacier::ZSoundObject* pSound, bool bSlow)
		{
			const int iPitch = pSound->GetPitch();
			if (bSlow)
			{
				pSound->SetPitch(0);
				pSound->SetDeltaPitch(-iPitch);
			}
			else
			{
				pSound->SetDeltaPitch(50 - iPitch);
				pSound->SetPitch(50);
			}
		}

		// PC 0x5E6BF0: binocular weapon sway.
		void ApplyBinocularSway(ZHM3CameraBinocular* pScope, float& fYaw, float& fPitch)
		{
			const float fT = static_cast<float>(Glacier::g_pSysInterface->FrameTime) * pScope->m_fSwayRate;

			fYaw += std::sin(std::sin(1.13f * fT)) * pScope->m_fSwayAmp * pScope->m_fSwayScale * 0.0040000002f;
			fPitch += std::sin(std::sin(fT)) * pScope->m_fSwayAmp * pScope->m_fSwayScale * 0.02f;
		}

		// PC 0x5E6C60: movement driven sway accumulation, clamped to [2.0 .. 12.0].
		void AccumulateBinocularSway(ZHM3CameraBinocular* pScope, const Glacier::Vector3& vTurn)
		{
			float fMove = std::fabs(vTurn.x * 0.66666669f);
			const float fMoveY = std::fabs(vTurn.y * 0.8888889f);
			if (fMove <= fMoveY)
			{
				fMove = fMoveY;
			}

			const float fScaled = (fMove * pScope->m_fSwayAmp + pScope->m_fSwayScale) * pScope->m_fSwayDecay;
			if (fScaled < 12.0f)
			{
				pScope->m_fSwayScale = (fScaled <= 2.0f) ? 2.0f : fScaled;
			}
			else
			{
				pScope->m_fSwayScale = 12.0f;
			}
		}
	}

	const Glacier::RTP::ZPropertyInfo& ZHM3CameraBinocular::GetProperties() const
	{
		return Info;
	}

#	pragma region " --- RTTI --- "
	namespace cProperties
	{
		// PC chain of ZHM3CameraBinocular::Info (head 0x8135BC ... terminal 0x813468).
		// All node names are nullptr in the shipped binary; every node uses filter 2.
		// Property order follows the PC "Next" links; stored offsets are layout-neutral
		// (CLASS_PROPERTY) - the PC blob stored memberOffset - 0x14.
		using Glacier::RTP::ZDataProperty;

		static ZDataProperty<float> ActivateTime{
			.m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_fActivateTime)};

		static ZDataProperty<Glacier::uint> SoundZoomIn{
			.m_Node = {.m_Next = &ActivateTime.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__6,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_hSoundZoomIn)};

		static ZDataProperty<Glacier::uint> SoundZoomOut{
			.m_Node = {.m_Next = &SoundZoomIn.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__6,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_hSoundZoomOut)};

		// PC types this node float32 (vtable 0x806404) although it stores a sound handle.
		static ZDataProperty<float> SoundActivate{
			.m_Node = {.m_Next = &SoundZoomOut.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = reinterpret_cast<float*>(CLASS_PROPERTY(ZHM3CameraBinocular, m_hSoundActivate))};

		static ZDataProperty<float> MaxFov{
			.m_Node = {.m_Next = &SoundActivate.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_fMaxFov)};

		static ZDataProperty<float> MinFov{
			.m_Node = {.m_Next = &MaxFov.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_fMinFov)};

		static ZDataProperty<float> ZoomVel{
			.m_Node = {.m_Next = &MinFov.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_fZoomVel)};

		static ZDataProperty<float> CurFov{
			.m_Node = {.m_Next = &ZoomVel.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_fCurFov)};

		static ZDataProperty<float> BaseFov{
			.m_Node = {.m_Next = &CurFov.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_fBaseFov)};

		// PC vtable 0x8064C4 = RTP::ZDataProperty<REFTAB*>; runtime stores 0/3 ids.
		static ZDataProperty<Glacier::REFTAB*> ZoomOverlayResource{
			.m_Node = {.m_Next = &BaseFov.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB_ptr,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_pZoomOverlayResource)};

		static ZDataProperty<float> SwayAmp{
			.m_Node = {.m_Next = &ZoomOverlayResource.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_fSwayAmp)};

		static ZDataProperty<float> SwayDecay{
			.m_Node = {.m_Next = &SwayAmp.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_fSwayDecay)};

		static ZDataProperty<float> SwayRate{
			.m_Node = {.m_Next = &SwayDecay.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_fSwayRate)};

		static ZDataProperty<float> SwayScale{
			.m_Node = {.m_Next = &SwayRate.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_fSwayScale)};

		static ZDataProperty<Glacier::REFTAB*> FilterResource{
			.m_Node = {.m_Next = &SwayScale.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB_ptr,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_pFilterResource)};

		static ZDataProperty<float> SavedTargetLen{
			.m_Node = {.m_Next = &FilterResource.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__11,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_fSavedTargetLen)};

		// PC vtable 0x8064D4 = float[4] exchange (header type 4 + 4 x float32).
		static ZDataProperty<float[4]> FilterRect{
			.m_Node = {.m_Next = &SavedTargetLen.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__24,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_afFilterRect)};

		static ZDataProperty<bool> UseSecondaryCamGeom{
			.m_Node = {.m_Next = &FilterRect.m_Node, .m_Name = nullptr, .m_Filter = 2},
			.m_VirtualTable = VirtualTable_DP__1,
			.m_Offset = CLASS_PROPERTY(ZHM3CameraBinocular, m_bUseSecondaryCamGeom)};
	}

	// PC 0x8135D0 = { &Property_C(0x8135BC), &ZHM3Camera1stPerson::Info(0x813028) }.
	STATIC_CLASS_VAR_IMPL(ZHM3CameraBinocular, Glacier::RTP::ZPropertyInfo, Info, 0x008135D0,
		(Glacier::RTP::ZPropertyInfo{
			.First = &cProperties::UseSecondaryCamGeom.m_Node,
			.Super = &ZHM3Camera1stPerson::Info,
			.Name = nullptr
		}));
#	pragma endregion

	ZHM3CameraBinocular::ZHM3CameraBinocular(ZHM3Camera* pMainCamera)
		: ZHM3Camera1stPerson(pMainCamera)
	{
		// PC 0x5E7350.
		m_fCurFov = 0.0f;                   //0x58
		m_fZoomVel = 0.0f;                  //0x5C
		m_fActivateTime = 0.0f;             //0x74
		m_pPFSetEvent = nullptr;            //0x78
		m_pPFCollectionEvent = nullptr;     //0x7C
		m_bUseSecondaryCamGeom = false;     //0x24
		m_afFilterRect[0] = 0.0f;           //0x28
		m_afFilterRect[1] = 0.0f;           //0x2C
		m_hSoundActivate = 0;               //0x68
		m_hSoundZoomOut = 0;                //0x6C
		m_hSoundZoomIn = 0;                 //0x70
		m_fSwayScale = 1.0f;                //0x40
		m_fSwayRate = 1.0f;                 //0x44
		m_fSwayAmp = 1.0f;                  //0x4C
		m_fSwayDecay = 0.95f;               //0x48
		m_afFilterRect[2] = 1.0f;           //0x30
		m_afFilterRect[3] = 1.0f;           //0x34
	}

	void ZHM3CameraBinocular::CameraCalcRotVector(Glacier::Vector3& vRotVec, float fYaw, float fPitch, float fRoll)
	{
		// PC 0x5E6F40: always adds the sway, then rotates as usual.
		ApplyBinocularSway(this, fYaw, fPitch);
		ZHM3CameraBaseFunc::CameraCalcRotVector(vRotVec, fYaw, fPitch, fRoll);
	}

	void ZHM3CameraBinocular::UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos)
	{
		// PC 0x5E56F0 (ICF-shared with ZHM3CameraScope::UpdateCameraPosition).
		ZHM3Camera1stPerson::UpdateCameraPosition(mMat, vPos);

		if (Glacier::ZCAMERA* pSecondary = m_pMainCamera->m_pSecondaryCamera)
		{
			pSecondary->SetRootTM(mMat, vPos); // PC vtable +156, ZGEOM::SetRootTM
		}
	}

	float ZHM3CameraBinocular::GetQuality()
	{
		// PC 0x5E6DD0: zoom factor accessor (1.0 when not zoomed).
		return m_fCurFov / m_fBaseFov;
	}

	void ZHM3CameraBinocular::ApplyFovAndMoveFactor()
	{
		// PC 0x5E72B0.
		Glacier::ZCAMERA* pTarget = m_bUseSecondaryCamGeom
			? m_pMainCamera->m_pSecondaryCamera
			: static_cast<Glacier::ZCAMERA*>(CameraGeom());
		if (!pTarget)
		{
			return;
		}

		pTarget->FOV = m_fCurFov;
		SetCamGeomDirty(pTarget);
		pTarget->m_TargetLen = 5.0f;

		float fProgress = (m_fMaxFov - m_fCurFov) * 0.94999999f / (m_fMaxFov - m_fMinFov);
		if (fProgress > 1.0f)
		{
			fProgress = 1.0f;
		}
		const float fMoveFactor = 1.0f - fProgress;

		if (ZHitman3* pHitman = GetHitman())
		{
			// PC movementControl turn multiplier pair (pad[12]/pad[16]).
			pHitman->m_vTurnMultiplier.x = fMoveFactor;
			pHitman->m_vTurnMultiplier.y = fMoveFactor;
		}
	}

	void ZHM3CameraBinocular::UpdateZoomSounds()
	{
		// PC 0x5E7080.
		if (m_fZoomVel == 0.0f)
		{
			FadeOutSound(m_hSoundZoomOut);
			FadeOutSound(m_hSoundZoomIn);
			return;
		}

		const bool bZoomOut = m_fZoomVel < 0.0f;
		FadeOutSound(bZoomOut ? m_hSoundZoomIn : m_hSoundZoomOut);

		Glacier::SREF& rPlayHandle = bZoomOut ? m_hSoundZoomOut : m_hSoundZoomIn;
		Glacier::ZSoundObject* pSound = ResolveSoundRef(rPlayHandle);
		if (!pSound)
		{
			if (Glacier::ZSDOwner* pOwner = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pSoundDef_OSD)
			{
				if (Glacier::ZSoundObject* pNewSound = pOwner->PlaySound(bZoomOut ? 20 : 21))
				{
					rPlayHandle = SoundRefOf(pNewSound);
					pSound = pNewSound;
				}
			}
		}

		if (pSound)
		{
			SetLoopSpeed(pSound, std::fabs(m_fZoomVel) <= 0.5f);
		}
	}

	void ZHM3CameraBinocular::UpdateExitTimeout()
	{
		// PC 0x5E7000: auto leave the binoculars 0.5s after activation on UI request.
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
				if (m_pMainCamera->m_eActiveMode == eCameraMode_Binocular)
				{
					m_pMainCamera->PopCameraMode(eCameraMode_None);
				}
				pGuiBytes[0x2D] = 0;
			}
		}
	}

	void ZHM3CameraBinocular::InitSwayAndOverlay()
	{
		// PC 0x5E6EE0.
		m_pZoomOverlayResource = nullptr;

		ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
		sSuitcaseItem item;
		if (pGameData->m_LevelLinking.GetAvailableItem(266, item))
		{
			// PC checks dword(out + 8) & 2 == upgrade mask bit 1.
			if ((item.m_lUpgradeMask & 2) != 0)
			{
				m_pZoomOverlayResource = reinterpret_cast<Glacier::REFTAB*>(3);
			}
		}
		ZASSERT(reinterpret_cast<Glacier::uint>(m_pZoomOverlayResource) < 4);

		m_fSwayAmp = 0.05f;    // PC 1028443341 (0x3D4CCCCD)
		m_fSwayRate = 1.0f;
	}

	void ZHM3CameraBinocular::SetupPostFilterEvents()
	{
		// PC 0x5E6CE0 (binocular counterpart of ZHM3CameraScope::SetupPostFilterEvents).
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
			m_pPFSetEvent->SetiPrim(m_pPFCollectionEvent->m_PrimIndex);                                // PC 0x536580
			m_pPFSetEvent->m_PostFilterInfo.m_Priority = static_cast<Glacier::ZPostFilterPriority>(2); // PC 0x69FE30 (+0x58)
			const float fBlend = 1.0f;
			m_pPFSetEvent->SetfPriorityBlend(fBlend);
		}
	}

	void ZHM3CameraBinocular::Update()
	{
		// PC 0x5E7630.
		UpdateInput();
		UpdateExitTimeout();

		if (m_pMainCamera->m_eActiveMode != eCameraMode_Binocular || m_pZoomOverlayResource == nullptr)
		{
			return;
		}

		ZHitman3* pHitman = GetHitman();
		const bool bInputActive = pHitman && pHitman->m_bActive;

		if (bInputActive && pHitman->m_Camera.m_bCameraZoomIn && m_fCurFov > m_fMinFov)
		{
			m_fZoomVel -= 0.5f;
			if (m_fZoomVel < -1.0f)
			{
				m_fZoomVel = -1.0f;
			}
		}
		else if (bInputActive && pHitman->m_Camera.m_bCameraZoomOut && m_fCurFov < m_fMaxFov)
		{
			m_fZoomVel += 0.5f;
			if (m_fZoomVel > 1.0f)
			{
				m_fZoomVel = 1.0f;
			}
		}

		UpdateZoomSounds();

		// Exponential approach: speed scales with the remaining distance (+0.1 slack).
		if (m_fZoomVel == 0.0f)
		{
			return;
		}
		m_fCurFov += (m_fCurFov - m_fMinFov + 0.1f) * Glacier::g_pSysInterface->m_fActualTimeDelta * m_fZoomVel;

		if (m_fZoomVel < 0.0f)
		{
			if (m_fCurFov > m_fMinFov)
			{
				ApplyFovAndMoveFactor();
				return;
			}
			m_fCurFov = m_fMinFov;
		}
		else
		{
			m_fCurFov = m_fMaxFov;
		}

		m_fZoomVel = 0.0f;
		UpdateZoomSounds();
		ApplyFovAndMoveFactor();
	}

	void ZHM3CameraBinocular::Activate()
	{
		// PC 0x5E73C0.
		ZHM3Camera1stPerson::Activate();

		Glacier::ZCAMERA* pGeom = static_cast<Glacier::ZCAMERA*>(CameraGeom());
		m_fSavedTargetLen = pGeom->m_TargetLen;

		GetHitman()->m_bVisibleToCameraUpdate = false;

		m_fBaseFov = pGeom->FOV;
		m_fZoomVel = 0.0f;
		m_fMinFov = m_fBaseFov * kBinocularMinFovFactor;
		m_fMaxFov = m_fBaseFov * kBinocularMaxFovFactor;
		m_fCurFov = m_fMaxFov;

		ApplyFovAndMoveFactor();

		m_fSwayScale = 1.0f;
		m_fSwayRate = 1.0f;

		InitSwayAndOverlay();

		const bool bUseSecondary = m_bUseSecondaryCamGeom && m_pMainCamera->m_pSecondaryCamera != nullptr;
		if (bUseSecondary)
		{
			Glacier::ZCAMERA* pSecondary = m_pMainCamera->m_pSecondaryCamera;
			SecondaryCamSetFilterWindow(pSecondary, m_afFilterRect);
			SecondaryCamUpdateViewport(pSecondary);
			SetupPostFilterEvents();
		}

		ZHitman3* pHitman = GetHitman();
		pHitman->m_bControlUseOneAloneDisabled = true;
		pHitman->m_bEnableControlUseOneAloneNextFrame = false;

		ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
		if (pGameData->m_OSD)
			pGameData->m_OSD->m_bForceHideCrosshair = true;

		if (Glacier::ZSDOwner* pSoundDef = pGameData->m_pSoundDef_OSD)
		{
			pSoundDef->SetEnsureOneChannel(false);
			if (Glacier::ZSoundObject* pSound = pSoundDef->PlaySoundNow(16, pHitman, nullptr)) // PC 0x4C3A60(def 16, hitman)
			{
				m_hSoundActivate = SoundRefOf(pSound);
			}
			pSoundDef->SetEnsureOneChannel(true);
		}

		UpdateZoomSounds();
		m_fActivateTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625f;
	}

	void ZHM3CameraBinocular::Deactivate()
	{
		// PC 0x5E6DE0.
		ZHM3Camera1stPerson::Deactivate();

		StopSoundHandle(m_hSoundActivate);
		StopSoundHandle(m_hSoundZoomOut);
		StopSoundHandle(m_hSoundZoomIn);

		ZHitman3* pHitman = GetHitman();
		pHitman->m_bVisibleToCameraUpdate = true;
		pHitman->m_vTurnMultiplier.x = 1.0f;
		pHitman->m_vTurnMultiplier.y = 1.0f;

		Glacier::ZCAMERA* pGeom = static_cast<Glacier::ZCAMERA*>(CameraGeom());
		pGeom->m_TargetLen = m_fSavedTargetLen;
		SetCamGeomDirty(pGeom);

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

		pHitman->m_bEnableControlUseOneAloneNextFrame = true;

		ZHM3GameData* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
		if (pGameData->m_OSD)
			pGameData->m_OSD->m_bForceHideCrosshair = false;
		if (pGameData->m_Gui)
			pGameData->m_Gui->m_bHolsterScopeRequested = false;

		m_fActivateTime = 0.0f;
		m_fCurFov = m_fMaxFov;
	}

	void ZHM3CameraBinocular::UpdateInput()
	{
		// PC 0x5E6F80.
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

		AccumulateBinocularSway(this, vTurn);
	}
}
