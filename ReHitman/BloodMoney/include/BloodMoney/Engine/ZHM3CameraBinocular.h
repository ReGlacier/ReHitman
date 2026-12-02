#pragma once

#include <BloodMoney/Engine/ZHM3Camera1stPerson.h>

namespace Glacier
{
	class ZPostFilterSetEvent;
	class ZPostFilterCollectionEvent;
}

namespace Hitman
{
	/// Binoculars HM3 camera (PC hm3camera.cpp).
	/// Primary vtable 0x78EC6C (12 slots), cBase vtable 0x78EC34.
	/// RTP property chain @0x8135D0 holds 18 own properties (see the dossier).
	class ZHM3CameraBinocular : public ZHM3Camera1stPerson
	{
	public:
		//static
		STATIC_CLASS_VAR(ZHM3CameraBinocular, Glacier::RTP::ZPropertyInfo, Info); // PC 0x8135D0

		//vftable
		void CameraCalcRotVector(Glacier::Vector3& vRotVec, float fYaw, float fPitch, float fRoll) override; // PC 0x5E6F40 (adds sway)
		float GetQuality() override;                           // PC 0x5E6DD0: m_fCurFov / m_fBaseFov
		void Update() override;                                // PC 0x5E7630
		void UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos) override; // PC 0x5E56F0 (ICF-shared with Scope)
		void Activate() override;                              // PC 0x5E73C0
		void Deactivate() override;                            // PC 0x5E6DE0
		void UpdateInput() override;                           // PC 0x5E6F80
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override; // PC 0x5E73B0
		// (UpdateCameraPosition is ICF-shared with ZHM3CameraScope at PC 0x5E56F0.)

		//methods
		ZHM3CameraBinocular(ZHM3Camera* pMainCamera);          // PC 0x5E7350

		void ApplyFovAndMoveFactor();                          // PC 0x5E72B0
		void UpdateZoomSounds();                               // PC 0x5E7080
		void UpdateExitTimeout();                              // PC 0x5E7000
		// PC 0x5E6EE0: sway defaults plus the binocular overlay id from the suitcase item 266.
		void InitSwayAndOverlay();
		// PC 0x5E6CE0: binds the "InventoryPFCollection"/"InventoryPFSet" post filter events.
		void SetupPostFilterEvents();

		//data
		bool m_bUseSecondaryCamGeom;               //0x24 zoom FOV target override
		RE_ADD_PADDING(3);
		float m_afFilterRect[4];                   //0x28 post filter window {0,0,1,1}
		float m_fSavedTargetLen;                   //0x38 ZCAMERA::m_TargetLen saved on activate
		Glacier::REFTAB* m_pFilterResource;        //0x3C RTP REFTAB*; runtime stores 0/3
		float m_fSwayScale;                        //0x40
		float m_fSwayRate;                         //0x44
		float m_fSwayDecay;                        //0x48
		float m_fSwayAmp;                          //0x4C
		Glacier::REFTAB* m_pZoomOverlayResource;   //0x50 RTP REFTAB*; zoom gate (non-zero)
		float m_fBaseFov;                          //0x54
		float m_fCurFov;                           //0x58
		float m_fZoomVel;                          //0x5C
		float m_fMinFov;                           //0x60
		float m_fMaxFov;                           //0x64
		Glacier::SREF m_hSoundActivate;            //0x68 (RTP float32 in the PC chain)
		Glacier::uint m_hSoundZoomOut;             //0x6C (RTP uint32)
		Glacier::uint m_hSoundZoomIn;              //0x70 (RTP uint32)
		float m_fActivateTime;                     //0x74
		Glacier::ZPostFilterSetEvent* m_pPFSetEvent;                  //0x78
		Glacier::ZPostFilterCollectionEvent* m_pPFCollectionEvent;    //0x7C
	};

	RE_VERIFY_SIZE(ZHM3CameraBinocular, 0x80);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_bUseSecondaryCamGeom, 0x24);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_afFilterRect, 0x28);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_fSavedTargetLen, 0x38);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_pFilterResource, 0x3C);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_fSwayScale, 0x40);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_fSwayAmp, 0x4C);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_pZoomOverlayResource, 0x50);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_fBaseFov, 0x54);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_fCurFov, 0x58);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_fMinFov, 0x60);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_fMaxFov, 0x64);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_hSoundZoomOut, 0x6C);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_fActivateTime, 0x74);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_pPFSetEvent, 0x78);
	RE_VERIFY_OFFSET(ZHM3CameraBinocular, m_pPFCollectionEvent, 0x7C);
}
