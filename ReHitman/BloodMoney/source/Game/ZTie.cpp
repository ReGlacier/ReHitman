#include <BloodMoney/Game/ZTie.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    using Glacier::ZCloth;

    ZTie::ZTie(const char* name, Glacier::ZBaseGeom* baseGeom)
        : ZCloth(name, baseGeom)
        , m_bHidden(false)
        , m_bHiddenInMirror(false)
    {
    }

    ZTie::~ZTie() = default;

    const Glacier::RTP::ZPropertyInfo& ZTie::GetProperties() const { return Info; }
    uint32_t ZTie::GetObjectId() const { return m_Id; }
    void ZTie::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    Glacier::ZGEOMCLASSINFO* ZTie::GetOldClassInfo() const { return m_OldClassInfo; }


    bool ZTie::WantViewPrimHideUnhideRequest() const { return true; }
    bool ZTie::WantViewPrimHide(uint8_t, bool) const { return m_bHidden; }
    bool ZTie::WantViewPrimHideMirrors(uint8_t) const { return m_bHiddenInMirror; }

    void ZTie::HideTie(bool hidden) { m_bHidden = hidden; }
    void ZTie::HideTieInMirror(bool hidden) { m_bHiddenInMirror = hidden; }

    namespace TieProperties
    {
        static Glacier::RTP::ZDataProperty<bool> HiddenInMirror{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZTie, m_bHiddenInMirror)};
        static Glacier::RTP::ZDataProperty<bool> Hidden{
            .m_Node = {.m_Next = HiddenInMirror, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZTie, m_bHidden)};
    }

    STATIC_CLASS_VAR_IMPL(ZTie, const char*, FactoryName, 0x782AD0, "ZTie");
    STATIC_CLASS_VAR_IMPL(ZTie, Glacier::RTP::ZPropertyInfo, Info, 0x80ED2C,
        (Glacier::RTP::ZPropertyInfo{TieProperties::Hidden, &ZCloth::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZTie, 0x9A3B60, 0x9A3B64);
    REGISTER_GLACIER_GEOM_CLASS(ZTie, ZCloth, ZTie::m_TypeId, 0x9A3C18);
}
