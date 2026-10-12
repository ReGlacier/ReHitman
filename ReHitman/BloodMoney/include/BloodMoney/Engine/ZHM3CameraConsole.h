#pragma once

#include <BloodMoney/Engine/ZHM3CameraBase.h>
#include <BloodMoney/Engine/ZHM3CameraColi.h>
#include <BloodMoney/Engine/ZHM3CameraSpring.h>

namespace Hitman
{
	class ZHM3LevelCamAngles;

	/// Third person "console" camera mode (PC hm3cameraconsole.cpp).
	/// PC layout: ZHM3CameraBase [0x0..0x20), ZHM3CameraColi @0x20 (0x124),
	/// ZHM3CameraSpring @0x144 (0x2C), focal/boom state @0x170..0x1A0 and two five slot
	/// stacks at the tail. Constructed directly by ZHM3Camera (PC 0x5DF600) - there is no
	/// ZROUTCLASSINFO registrar for it.
	class ZHM3CameraConsole : public ZHM3CameraBase
	{
	public:
		//static
		STATIC_CLASS_VAR(ZHM3CameraConsole, Glacier::RTP::ZPropertyInfo, Info); // PC 0x81002C
		static const Glacier::RTP::ZPropertyInfo& Properties();

		//vftable
		void Update() override;               // PC 0x4715C0, empty body
		void UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos) override; // PC 0x5E5370
		void Activate() override;             // PC 0x5E5210
		void Deactivate() override;           // PC 0x5E42A0
		void UpdateInput() override;          // PC 0x5E47A0
		// New terminal virtual slot [11]. Shadows the non-virtual base helper of the same
		// name (PC keeps both: ZHM3CameraBase::GetCameraFocalPoint 0x5E12F0 stays
		// non-virtual, this override lives in the extra vtable slot).
		virtual void GetCameraFocalPoint(Glacier::Vector3& vFocalPoint, bool bApplyPoseOffset); // PC 0x5E4890
		// RTP::cBase
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override; // PC 0x5E51B0

		//methods
		ZHM3CameraConsole(ZHM3Camera* pMainCamera); // PC 0x5E5060
		void CalculateCameraPosition(Glacier::Vector3& vOutPos, Glacier::Vector3& vOutFocal); // PC 0x5E48D0
		void UpdateFocalPoint();                                                              // PC 0x5E4A80

	private:
		void ActivateLevelSpecific();                             // PC 0x5E4740 (mode 0)
		bool TryApplyLevelCamAngles(const char* pLevelName);      // PC 0x5E43C0
		static const ZHM3LevelCamAngles* FindLevelCamAngles();
		void ActivateFollowAngles();                              // PC 0x5E4380 (mode 1)
		void ActivateFollowGeomAngles();                          // PC 0x5E42B0 (modes 5/7/8 + fallback)
		void ActivateLookAtPoint();                               // PC 0x5E4670 (everything else)

	public:
		//data
		ZHM3CameraColi m_Coli;              //0x020
		ZHM3CameraSpring m_Spring;          //0x144
		Glacier::Vector3 m_vFocalPoint;     //0x170 smoothed focal point returned by GetCameraFocalPoint
		Glacier::Vector3 m_vShoulderTarget; //0x17C hitman-space shoulder offset target {0, 180, +-25}
		float m_fBoomHeight;                //0x188 vertical boom (17.0 normal / -1.0 special)
		float m_fBoomDist;                  //0x18C horizontal boom (7.0 normal / 15.0 special)
		float m_fZoomCurrent;               //0x190 eased zoom stack top (ctor 1.0)
		float m_fFocalLength;               //0x194 eased focal length (ctor 250.0)
		float m_fModeBlend;                 //0x198 0 = pose focal, 1 = shoulder target
		bool m_bFastSpring;                 //0x19C selects the 0.085 spring factor
		bool m_bActive;                     //0x19D
		RE_ADD_PADDING(2);
		int m_nZoomStackCount;              //0x1A0
		float m_afZoomStack[5];             //0x1A4 (ctor pushes 1.0)
		int m_nFocalStackCount;             //0x1B8
		float m_afFocalLenStack[5];         //0x1BC (ctor pushes 250.0)
	};
	RE_VERIFY_SIZE(ZHM3CameraConsole, 0x1D0);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_Coli, 0x020);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_Spring, 0x144);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_vFocalPoint, 0x170);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_vShoulderTarget, 0x17C);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_fBoomHeight, 0x188);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_fBoomDist, 0x18C);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_fZoomCurrent, 0x190);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_fFocalLength, 0x194);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_fModeBlend, 0x198);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_bFastSpring, 0x19C);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_bActive, 0x19D);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_nZoomStackCount, 0x1A0);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_afZoomStack, 0x1A4);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_nFocalStackCount, 0x1B8);
	RE_VERIFY_OFFSET(ZHM3CameraConsole, m_afFocalLenStack, 0x1BC);
}
