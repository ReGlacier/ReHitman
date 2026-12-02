#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>

namespace Hitman
{
	/// Helper mixin shared by every first person style HM3 camera (PC hm3camera.cpp).
	/// Holds the yaw/pitch/roll rotation state and the derived helpers around it.
	/// The PC build folds LoadObject/SaveObject into one exchange routine (0x5E1540).
	class ZHM3CameraBaseFunc
	{
	public:
		//vftable
		virtual Glacier::ZGEOM* CameraGeom() = 0;
		virtual void CameraCalcRotVector(Glacier::Vector3& vRotVec, float fYaw, float fPitch, float fRoll);
		virtual void GetCameraRotVector(Glacier::Vector3& vRotVec);
		virtual void LoadObject(Glacier::IInputSerializerStream& stream);
		virtual void SaveObject(Glacier::IOutputSerializerStream& stream);

		//methods
		ZHM3CameraBaseFunc();
		void CalcCameraMatFromPosPos(Glacier::Matrix3x3& mOutMat, const Glacier::Vector3& vPos, const Glacier::Vector3& vLookAtPos);
		// Shared body of LoadObject/SaveObject (PC 0x5E1540, one folded function).
		void LoadSaveRotAngles(Glacier::ISerializerStream& stream);

		//data
		float m_fAngleYaw;   //0x4
		float m_fAnglePitch; //0x8
		float m_fAngleRoll;  //0xC
	};
	RE_VERIFY_SIZE(ZHM3CameraBaseFunc, 0x10);

}
