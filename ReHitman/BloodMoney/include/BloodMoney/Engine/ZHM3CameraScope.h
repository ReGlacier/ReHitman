#pragma once

#include <BloodMoney/Engine/ZHM3Camera1stPerson.h>

namespace Glacier
{
	class ZPostFilterSetEvent;
	class ZPostFilterCollectionEvent;
}

namespace Hitman
{
	/// Scope HM3 camera (sniper rifling zoom, PC hm3camera.cpp).
	/// Primary vtable 0x78EB50 (12 slots), cBase vtable 0x78EB18.
	/// RTP property chain is EMPTY: Info @0x813034 = { nullptr, &ZHM3Camera1stPerson::Info }.
	class ZHM3CameraScope : public ZHM3Camera1stPerson
	{
	public:
		//static
		STATIC_CLASS_VAR(ZHM3CameraScope, Glacier::RTP::ZPropertyInfo, Info); // PC 0x813034

		//vftable
		void CameraCalcRotVector(Glacier::Vector3& vRotVec, float fYaw, float fPitch, float fRoll) override; // PC 0x5E5B50 (adds weapon sway)
		void Update() override;                                              // PC 0x5E64F0
		void UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos) override; // PC 0x5E56F0 (shared with Binocular)
		void Activate() override;                                            // PC 0x5E6310
		void Deactivate() override;                                          // PC 0x5E5A60
		void UpdateInput() override;                                         // PC 0x5E5BD0
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override;   // PC 0x5E62E0
		// slot 11 GetQuality stays inherited (PC 0x6F80C0).

		//methods
		ZHM3CameraScope(ZHM3Camera* pMainCamera);                            // PC 0x5E6280

		void ApplyZoomLevel(int iZoomLevel);                                 // PC 0x5E5D40
		void UpdateExitTimeout();                                            // PC 0x5E5C50
		// PC 0x5E5E30: sway amplitude/rate from the equipped weapon template.
		void InitSwayFromWeapon();
		// PC 0x5E5960: binds the "InventoryPFCollection"/"InventoryPFSet" post filter events.
		void SetupPostFilterEvents();

		//data
		float m_afZoomFov[4];                    //0x24 per level FOV (radians)
		int m_iZoomLevel;                        //0x34
		RE_ADD_PADDING(1);
		bool m_bUseSecondaryCamGeom;             //0x39 zoom FOV target override
		RE_ADD_PADDING(2);
		float m_afFilterRect[4];                 //0x3C post filter window {0,0,1,1}
		RE_ADD_PADDING(4);
		float m_fSavedTargetLen;                 //0x50 ZCAMERA::m_TargetLen saved on activate
		RE_ADD_PADDING(4);
		float m_fSwayScale;                      //0x58
		float m_fSwayRate;                       //0x5C
		float m_fSwayDecay;                      //0x60
		float m_fSwayAmp;                        //0x64
		int m_iNumZoomLevels;                    //0x68 (fed by the weapon template)
		float m_fTurnMultiplier;                 //0x6C cached turn speed multiplier
		float m_fLastZoomTime;                   //0x70 (ctor: -0.2)
		Glacier::SREF m_hSound;                  //0x74 activation zoom sound
		float m_fActivateTime;                   //0x78
		Glacier::ZPostFilterSetEvent* m_pPFSetEvent; //0x7C
		Glacier::ZPostFilterCollectionEvent* m_pPFCollectionEvent; //0x80
	};

	RE_VERIFY_SIZE(ZHM3CameraScope, 0x84);
	RE_VERIFY_OFFSET(ZHM3CameraScope, m_afZoomFov, 0x24);
	RE_VERIFY_OFFSET(ZHM3CameraScope, m_iZoomLevel, 0x34);
	RE_VERIFY_OFFSET(ZHM3CameraScope, m_bUseSecondaryCamGeom, 0x39);
	RE_VERIFY_OFFSET(ZHM3CameraScope, m_afFilterRect, 0x3C);
	RE_VERIFY_OFFSET(ZHM3CameraScope, m_fSavedTargetLen, 0x50);
	RE_VERIFY_OFFSET(ZHM3CameraScope, m_fSwayScale, 0x58);
	RE_VERIFY_OFFSET(ZHM3CameraScope, m_iNumZoomLevels, 0x68);
	RE_VERIFY_OFFSET(ZHM3CameraScope, m_fActivateTime, 0x78);
	RE_VERIFY_OFFSET(ZHM3CameraScope, m_pPFSetEvent, 0x7C);
	RE_VERIFY_OFFSET(ZHM3CameraScope, m_pPFCollectionEvent, 0x80);
}
