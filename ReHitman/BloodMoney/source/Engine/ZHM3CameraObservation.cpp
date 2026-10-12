#include <BloodMoney/Engine/ZHM3CameraObservation.h>

#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    namespace
    {
        // PC reads the camera UI sound owner from g_pGameData + 0xA34. The member is not
        // named in ZHM3GameData yet, so resolve it by the PC offset.
        Glacier::ZSDOwner* GameDataSoundOwner()
        {
            return Glacier::g_pGameData ? &Glacier::g_pGameData->GetAudioOSDInterface() : nullptr;
        }
    }

    const Glacier::RTP::ZPropertyInfo& ZHM3CameraObservation::GetProperties() const
    {
        return Info;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        // PC Info chain root 0x813958, walk order: 0x813958 (base ref) -> 0x813944 ->
        // 0x813930 -> 0x81391C -> 0x813908 -> 0x8138F4 -> 0x8138E0 -> 0x8138CC (end).
        // Node names are null on PC, filter 2. The base-class chain node is expressed
        // through ZPropertyInfo::Super here.
        static Glacier::RTP::ZDataProperty<uint32_t> Sound{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = reinterpret_cast<uint32_t*>(CLASS_PROPERTY(ZHM3CameraObservation, m_pSound))};

        static Glacier::RTP::ZDataProperty<float> YawMax{
            .m_Node = {.m_Next = Sound, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraObservation, m_fYawMax)};

        static Glacier::RTP::ZDataProperty<float> YawMin{
            .m_Node = {.m_Next = YawMax, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraObservation, m_fYawMin)};

        static Glacier::RTP::ZDataProperty<float> PitchMax{
            .m_Node = {.m_Next = YawMin, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraObservation, m_fPitchMax)};

        static Glacier::RTP::ZDataProperty<float> PitchMin{
            .m_Node = {.m_Next = PitchMax, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraObservation, m_fPitchMin)};

        static Glacier::RTP::ZDataProperty<float[9]> Mat{
            .m_Node = {.m_Next = PitchMin, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_9,
            .m_Offset = reinterpret_cast<float (*)[9]>(CLASS_PROPERTY(ZHM3CameraObservation, m_mMat))};

        static Glacier::RTP::ZDataProperty<float[3]> Pos{
            .m_Node = {.m_Next = Mat, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraObservation, m_vPos))};
    }

    STATIC_CLASS_VAR_IMPL(
        ZHM3CameraObservation,
        Glacier::RTP::ZPropertyInfo,
        Info,
        0x813958,
        (Glacier::RTP::ZPropertyInfo {
            .First = cProperties::Pos,
            .Super = &ZHM3CameraBase::Info,
            .Name = nullptr
        }));
#   pragma endregion

    ZHM3CameraObservation::ZHM3CameraObservation(ZHM3Camera* pMainCamera)
        : ZHM3CameraBase(pMainCamera)
    {
        // PC ctor 0x5E5670 resets the look angles after the base ctor; the angle clamps
        // are the +-20 / +-25 degree constants from the property chain.
        m_fAngleYaw = 0.0f;
        m_fAnglePitch = 0.0f;
    }

    void ZHM3CameraObservation::Update()
    {
        // PC slot 5 = 0x594FD0, a thunk calling this->UpdateInput() (slot 9).
        UpdateInput();
    }

    void ZHM3CameraObservation::UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos)
    {
        // PC 0x5E55D0.
        Glacier::Vector3 vDir;
        CameraCalcRotVector(vDir, m_fAngleYaw, m_fAnglePitch, 0.0f);
        Glacier::TransformRootVector(vDir, m_mMat); // GetRootVec_Asm
        Glacier::vneg(vDir);

        Glacier::Matrix3x3 mLook;
        Glacier::createmat(mLook, vDir, nullptr);

        vPos = m_vPos;
        mMat = mLook;
    }

    void ZHM3CameraObservation::Activate()
    {
        // PC 0x5E5580: mute the shared sound owner, start the event-16 loop sound and
        // keep the resulting handle for Deactivate. PC resolved the returned name through
        // the sound dll (0x45B2B0) into a handle; here the sound object is kept directly.
        Glacier::ZSDOwner* pSdOwner = GameDataSoundOwner();
        if (!pSdOwner)
            return;

        pSdOwner->m_bEnsureOneChannel = false;
        m_pSound = pSdOwner->PlaySound(16);
        pSdOwner->m_bEnsureOneChannel = true;
    }

    void ZHM3CameraObservation::Deactivate()
    {
        // PC 0x5E5490: reset the look angles and stop the activation sound (0x4C3CA0).
        m_fAngleYaw = 0.0f;
        m_fAnglePitch = 0.0f;

        if (m_pSound)
        {
            m_pSound->Stop();
            m_pSound = nullptr;
        }
    }

    void ZHM3CameraObservation::UpdateInput()
    {
        // PC 0x5E54B0: mouse look with the property-driven clamps.
        Glacier::Vector3 vTurn;
        ReadTurnInput(vTurn);

        m_fAngleYaw = Glacier::clamp(m_fAngleYaw - vTurn.x * 0.04f, m_fYawMin, m_fYawMax);
        m_fAnglePitch = Glacier::clamp(m_fAnglePitch + vTurn.y * 0.04f, m_fPitchMin, m_fPitchMax);
    }
}
