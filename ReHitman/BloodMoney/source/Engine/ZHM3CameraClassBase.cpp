#include <BloodMoney/Engine/ZHM3CameraClassBase.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{

    ZHM3CameraClassBase::ZHM3CameraClassBase(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : ZCAMERA(psName, pBaseGeom)
    {
        // PC 0x5E17C0: only 0x18C and 0x1A4 are initialized here; 0x190..0x1A0 stay
        // untouched until SetViewPort/ClassInit2.
        m_lGameDataLink = 0;
        m_pView = nullptr;
    }

    ZHM3CameraClassBase::~ZHM3CameraClassBase() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3CameraClassBase::GetProperties() const
    {
        return Info;
    }

    uint32_t ZHM3CameraClassBase::GetObjectId() const
    {
        return m_Id;
    }

    void ZHM3CameraClassBase::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        // PC 0x5E1850
        id = m_Id;
        mask = m_Mask;
    }

    Glacier::ZGEOMCLASSINFO* ZHM3CameraClassBase::GetOldClassInfo() const
    {
        return m_OldClassInfo;
    }

    void ZHM3CameraClassBase::CopyData(const Glacier::ZGEOM* Source)
    {
        // PC 0x5E1AD0: unlike ZCAMERA::CopyData this replaces the whole chain and copies
        // m_lGameDataLink only when the source object id matches this class id.
        if ((m_Mask & Source->GetObjectId()) != m_Id)
            return;

        m_lGameDataLink = static_cast<const ZHM3CameraClassBase*>(Source)->m_lGameDataLink;
    }

    void ZHM3CameraClassBase::ClassInit2()
    {
        // PC 0x5E1B10: ZCAMERA+0x40 is FOV, stored as the restore backup.
        m_fFovBackup = FOV;
        m_pHitmanGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
    }

    void ZHM3CameraClassBase::SetViewPort(float fX, float fY, float fWidth, float fHeight)
    {
        // PC 0x5E1720: stores the float rect and forwards the raw bits to the view.
        if (!m_pView)
            return;

        m_vViewPort[0] = static_cast<uint32_t>(fX);
        m_vViewPort[1] = static_cast<uint32_t>(fY);
        m_vViewPort[2] = static_cast<uint32_t>(fWidth);
        m_vViewPort[3] = static_cast<uint32_t>(fHeight);
        m_pView->SetViewport(m_vViewPort);
    }

#pragma region " --- RTTI --- "
    namespace cProperties
    {
        // PC chain 0x8077A8 -> 0x807794 -> null (head = offset 0x18C). Both nodes carry
        // filter 2; the PC m_Name pointers are null, the names below are project-invented.
        static Glacier::RTP::ZDataProperty<float> ViewPortRect{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_fViewPortHeight", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraClassBase, m_fViewPortHeightProperty)};

        static Glacier::RTP::ZDataProperty<int32_t> GameDataLink{
            .m_Node = {.m_Next = ViewPortRect, .m_Name = "m_lGameDataLink", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHM3CameraClassBase, m_lGameDataLink)};
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZHM3CameraClassBase,      // ClassName
        Glacier::ZCAMERA,         // BaseClass
        0x009B0C98,               // OldClassInfoAddr
        "ZHM3CameraClassBase",    // FactoryName
        0x005E17A0,               // FactoryAddr (documentation only; PC registrar sub_7455A0)
        cProperties::GameDataLink, // FirstProperty
        0x008079A8,               // PropertiesAddr (ZHM3CameraClassBase::Info)
        0x009B0BF4,               // IdAddr
        0x009B0BF8                // MaskAddr
    );
#pragma endregion
}
