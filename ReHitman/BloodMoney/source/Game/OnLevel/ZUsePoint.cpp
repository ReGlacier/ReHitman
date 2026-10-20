#include <BloodMoney/Game/OnLevel/ZUsePoint.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Hitman
{
    using Glacier::ZSTDOBJ;

    ZUsePoint::ZUsePoint(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : ZSTDOBJ(psName, pBaseGeom)
        , m_fProbability(1.0f)
        , m_bLocked(false)
        , m_rRelocBox(0)
        , m_pRelocBox(nullptr)
    {
    }

    ZUsePoint::~ZUsePoint() = default;

    bool ZUsePoint::PostLoad(Glacier::ISerializerStream& stream)
    {
        m_pRelocBox = Glacier::ZGEOM::RefToPtr(m_rRelocBox);
        return true;
    }

    const Glacier::RTP::ZPropertyInfo& ZUsePoint::GetProperties() const
    {
        return Info;
    }

    uint32_t ZUsePoint::GetObjectId() const
    {
        return m_Id;
    }

    void ZUsePoint::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }

    Glacier::ZGEOMCLASSINFO* ZUsePoint::GetOldClassInfo() const
    {
        return m_OldClassInfo;
    }

    uint32_t ZUsePoint::GetClassId()
    {
        return m_Id;
    }

    void ZUsePoint::CopyData(const Glacier::ZGEOM* pSource)
    {
        if (pSource->IsDerivedFrom<ZUsePoint>())
            m_fProbability = static_cast<const ZUsePoint*>(pSource)->m_fProbability;
        Glacier::ZGEOM::CopyData(pSource);
    }

    void ZUsePoint::Relocate()
    {
        if (!m_pRelocBox)
            return;

        Glacier::ZVector3 size, position;
        m_pRelocBox->GetSize(size);
        m_pRelocBox->GetWorldPosition(position);
        // PC 0x5D07C0 retains x87 intermediates until the final coordinate stores.
        const double randomX = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        const float x = static_cast<float>(randomX * size.x + (position.x - static_cast<double>(size.x) * 0.5));
        const double randomZ = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        // The native Z calculation deliberately subtracts half of size.y, not size.z.
        const float z = static_cast<float>(randomZ * size.z + (position.z - static_cast<double>(size.y) * 0.5));
        SetWorldPosition({ x, position.y, z });
    }

    namespace UsePointProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> RelocBox{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(ZUsePoint, m_rRelocBox))};
        static Glacier::RTP::ZDataProperty<bool> Locked{
            .m_Node = {.m_Next = RelocBox, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZUsePoint, m_bLocked)};
        static Glacier::RTP::ZDataProperty<float> Probability{
            .m_Node = {.m_Next = Locked, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZUsePoint, m_fProbability)};
    }

    const char* ZUsePoint::FactoryName = "ZUsePoint";
    STATIC_CLASS_VAR_IMPL(ZUsePoint, Glacier::RTP::ZPropertyInfo, Info, 0x00811B28,
        (Glacier::RTP::ZPropertyInfo{.First = UsePointProperties::Probability, .Super = &ZSTDOBJ::Info, .Name = nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZUsePoint, 0x009AF5A8, 0x009AF5AC);
    REGISTER_GLACIER_GEOM_CLASS(ZUsePoint, ZSTDOBJ, 0x200445u, 0x009AF5F8);
}
