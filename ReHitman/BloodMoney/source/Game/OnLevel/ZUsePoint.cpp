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
        const float randomX = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        const float x = randomX * size.x + position.x - size.x * 0.5f;
        const float randomZ = Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        // PC 0x5D07C0 and PS2 0x4DD738 both subtract half of size.y for Z.
        const float z = randomZ * size.z + position.z - size.y * 0.5f;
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

    DECLARE_GEOM_CLASS_IMPL(
        ZUsePoint, ZSTDOBJ, 0x009AF5F8, "ZUsePoint", 0x0078B4C4,
        UsePointProperties::Probability, 0x00811B28, 0x009AF5A8, 0x009AF5AC);
}
