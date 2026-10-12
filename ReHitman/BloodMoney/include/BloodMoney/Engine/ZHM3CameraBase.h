#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/RTP/Base.h>
#include <Glacier/Runtime/Macro.h>
#include <BloodMoney/Engine/ZHM3CameraBaseFunc.h>

namespace Hitman
{
    class ZHM3Camera;

	/// Common state for every switchable HM3 camera mode (PC hm3camera.cpp).
	/// Sits on top of the ZHM3CameraBaseFunc mixin and its own RTP::cBase subobject.
	/// PC layout: BaseFunc [0x0..0x10), cBase vfptr @0x10, pose offset @0x14; size 0x20.
	/// Every derived camera re-declares its own `bool m_bActive` at 0x20 as its first field.
	class ZHM3CameraBase : public ZHM3CameraBaseFunc, public Glacier::RTP::cBase
	{
	public:
		//static
		STATIC_CLASS_VAR(ZHM3CameraBase, Glacier::RTP::ZPropertyInfo, Info);
		static ZHM3Camera* m_pMainCamera; // PC 0x9B0BE0

		//vftable
		// ZHM3CameraBaseFunc (CameraGeom, CameraCalcRotVector, GetCameraRotVector inherited)
		void LoadObject(Glacier::IInputSerializerStream& stream) override;
		void SaveObject(Glacier::IOutputSerializerStream& stream) override;
		virtual void Update() = 0;
		virtual void UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos) = 0;
		// ZHM3CameraBaseFunc
		Glacier::ZGEOM* CameraGeom() override; // PC 0x5E1240, shared by every mode camera
		virtual void Activate();
		virtual void Deactivate();
		virtual void UpdateInput();
		virtual void AddPoseOffset(Glacier::Vector3& vOffset);
		// RTP::cBase
		const Glacier::RTP::ZPropertyInfo& GetProperties() const override;

		//methods
		ZHM3CameraBase(ZHM3Camera* pMainCamera);
		void ReadTurnInput(Glacier::Vector3& vTurn);
		void GetCameraFocalPoint(Glacier::Vector3& vFocalPoint, bool bApplyPoseOffset);

		//data
		Glacier::Vector3 m_vPoseOffset; //0x14
	};
	RE_VERIFY_SIZE(ZHM3CameraBase, 0x20);
	RE_VERIFY_OFFSET(ZHM3CameraBase, m_vPoseOffset, 0x14);
}
