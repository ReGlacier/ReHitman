#include <BloodMoney/Engine/ZHM3CameraBaseFunc.h>

namespace Hitman
{
    ZHM3CameraBaseFunc::ZHM3CameraBaseFunc()
    {
        m_fAngleYaw = 0.0f;
        m_fAnglePitch = 0.0f;
        m_fAngleRoll = 0.0f;
    }

    void ZHM3CameraBaseFunc::CameraCalcRotVector(Glacier::Vector3& vRotVec, float fYaw, float fPitch, float fRoll)
    {
        float aRot[3];
        aRot[0] = -fPitch;
        aRot[1] = -fYaw;
        aRot[2] = fRoll;

        vRotVec.x = 0.0f;
        vRotVec.y = 0.0f;
        vRotVec.z = 1.0f;
        Glacier::vrot(vRotVec, aRot);
    }

    void ZHM3CameraBaseFunc::GetCameraRotVector(Glacier::Vector3& vRotVec)
    {
        CameraCalcRotVector(vRotVec, m_fAngleYaw, m_fAnglePitch, m_fAngleRoll);
    }

    void ZHM3CameraBaseFunc::CalcCameraMatFromPosPos(Glacier::Matrix3x3& mOutMat, const Glacier::Vector3& vPos, const Glacier::Vector3& vLookAtPos)
    {
        Glacier::Vector3 vDir;
        Glacier::vsub(vDir, vLookAtPos, vPos);
        Glacier::createmat(mOutMat, vDir, nullptr);
    }

    void ZHM3CameraBaseFunc::LoadSaveRotAngles(Glacier::ISerializerStream& stream)
    {
        if (!stream.TestStreamFilter(1u << Glacier::ISerializerStream::CONTENT_SavedGame))
            return;

        stream.Exchange("m_fAngleYaw", m_fAngleYaw);
        stream.Exchange("m_fAnglePitch", m_fAnglePitch);
        stream.Exchange("m_fAngleRoll", m_fAngleRoll);
    }

    void ZHM3CameraBaseFunc::LoadObject(Glacier::IInputSerializerStream& stream)
    {
        LoadSaveRotAngles(stream);
    }

    void ZHM3CameraBaseFunc::SaveObject(Glacier::IOutputSerializerStream& stream)
    {
        LoadSaveRotAngles(stream);
    }
}
