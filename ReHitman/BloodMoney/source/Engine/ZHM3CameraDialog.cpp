#include <BloodMoney/Engine/ZHM3CameraDialog.h>

#include <Glacier/RTP/VirtualTables.h>
#include <BloodMoney/Engine/ZHM3Camera.h>

namespace Hitman
{
    const Glacier::RTP::ZPropertyInfo& ZHM3CameraDialog::GetProperties() const
    {
        return Info;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        // PC Info chain root 0x80CC10, walk order: 0x80CC10 (base ref) -> 0x80CBFC ->
        // 0x80CBE8 -> 0x80CBD4 -> 0x80CBC0 -> 0x80CBAC -> 0x80CB98 -> 0x80CB84 ->
        // 0x80CB70 -> 0x80CB5C -> 0x80CB48 -> 0x80CB34 -> 0x80CB20 -> 0x80CB0C ->
        // 0x80CAF8 -> 0x80CAE4 (end). Node names are null on PC, filter 2. The
        // base-class chain node is expressed through ZPropertyInfo::Super here.
        static Glacier::RTP::ZDataProperty<float> Blend4{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraDialog, m_fBlend4)};

        static Glacier::RTP::ZDataProperty<float> Blend3{
            .m_Node = {.m_Next = Blend4, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraDialog, m_fBlend3)};

        static Glacier::RTP::ZDataProperty<float> Blend2{
            .m_Node = {.m_Next = Blend3, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraDialog, m_fBlend2)};

        static Glacier::RTP::ZDataProperty<float> Blend1{
            .m_Node = {.m_Next = Blend2, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraDialog, m_fBlend1)};

        static Glacier::RTP::ZDataProperty<float[3]> LookPos{
            .m_Node = {.m_Next = Blend1, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vLookPos))};

        static Glacier::RTP::ZDataProperty<float[3]> Pos{
            .m_Node = {.m_Next = LookPos, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vPos))};

        static Glacier::RTP::ZDataProperty<float[9]> EndMat{
            .m_Node = {.m_Next = Pos, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_9,
            .m_Offset = reinterpret_cast<float (*)[9]>(CLASS_PROPERTY(ZHM3CameraDialog, m_mEndMat))};

        static Glacier::RTP::ZDataProperty<float[9]> StartMat{
            .m_Node = {.m_Next = EndMat, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_9,
            .m_Offset = reinterpret_cast<float (*)[9]>(CLASS_PROPERTY(ZHM3CameraDialog, m_mStartMat))};

        static Glacier::RTP::ZDataProperty<float[3]> PathPoint4{
            .m_Node = {.m_Next = StartMat, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vPathPoint4))};

        static Glacier::RTP::ZDataProperty<float[3]> PathPoint3{
            .m_Node = {.m_Next = PathPoint4, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vPathPoint3))};

        static Glacier::RTP::ZDataProperty<float[3]> PathPoint2{
            .m_Node = {.m_Next = PathPoint3, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vPathPoint2))};

        static Glacier::RTP::ZDataProperty<float[3]> PathPoint1{
            .m_Node = {.m_Next = PathPoint2, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float (*)[3]>(CLASS_PROPERTY(ZHM3CameraDialog, m_vPathPoint1))};

        // PC exchange 0x6A13C0 is ISerializerStream::Exchange<char const*> (name ref).
        static Glacier::RTP::ZDataProperty<Glacier::ZRTString> Id2{
            .m_Node = {.m_Next = PathPoint1, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZRTString,
            .m_Offset = reinterpret_cast<Glacier::ZRTString*>(CLASS_PROPERTY(ZHM3CameraDialog, m_szId2))};

        static Glacier::RTP::ZDataProperty<Glacier::ZRTString> Id1{
            .m_Node = {.m_Next = Id2, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZRTString,
            .m_Offset = reinterpret_cast<Glacier::ZRTString*>(CLASS_PROPERTY(ZHM3CameraDialog, m_szId1))};

        static Glacier::RTP::ZDataProperty<bool> Active{
            .m_Node = {.m_Next = Id1, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraDialog, m_bActive)};
    }

    STATIC_CLASS_VAR_IMPL(
        ZHM3CameraDialog,
        Glacier::RTP::ZPropertyInfo,
        Info,
        0x80CC10,
        (Glacier::RTP::ZPropertyInfo {
            .First = cProperties::Active,
            .Super = &ZHM3CameraBase::Info,
            .Name = nullptr
        }));
#   pragma endregion

    ZHM3CameraDialog::ZHM3CameraDialog(ZHM3Camera* pMainCamera)
        : ZHM3CameraBase(pMainCamera)
    {
        // PC ctor 0x5E79D0 only nulls the two id refs (0x2C / 0x30); the cutscene data
        // behind the remaining fields is written externally.
    }

    void ZHM3CameraDialog::Update()
    {
        // PC slot 5 = 0x4715C0 (empty stub).
    }

    void ZHM3CameraDialog::UpdateCameraPosition(Glacier::Matrix3x3& mMat, Glacier::Vector3& vPos)
    {
        // PC 0x5E76F0: report the externally maintained matrix/position pair.
        vPos = m_vPos;
        mMat = m_mStartMat;
    }

    void ZHM3CameraDialog::Activate()
    {
        // PC 0x5E7660: mark active and push the 81.0 FOV (PushFOV stores the previous one).
        m_bActive = true;
        if (m_pMainCamera)
            m_pMainCamera->PushFOV(81.0f);
    }

    void ZHM3CameraDialog::Deactivate()
    {
        // PC 0x5E3900 (ICF-folded with ZHM3Camera1stPerson::Deactivate): restore the FOV
        // and clear the flag.
        if (m_pMainCamera)
            m_pMainCamera->PopFOV();
        m_bActive = false;
    }
}
