#include <BloodMoney/Game/ZHM3AccessoryGeom.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    namespace
    {
        Glacier::RTP::ZDataProperty<bool> OnHitman{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3AccessoryGeom, m_bOnHitman)};
    }
    DECLARE_GEOM_CLASS_IMPL(ZHM3AccessoryGeom, Glacier::ZLNKOBJ, 0x9B2610,
        "ZHM3AccessoryGeom", 0x79E594, &OnHitman.m_Node, 0x80A994, 0x9B25C0, 0x9B25C4);

    ZHM3AccessoryGeom::ZHM3AccessoryGeom(const char* name, Glacier::ZBaseGeom* base)
        : Glacier::ZLNKOBJ(name, base), m_bOnHitman(false) {}
    ZHM3AccessoryGeom::~ZHM3AccessoryGeom() = default;
    const Glacier::RTP::ZPropertyInfo& ZHM3AccessoryGeom::GetProperties() const { return Info; }
    uint32_t ZHM3AccessoryGeom::GetObjectId() const { return m_Id; }
    void ZHM3AccessoryGeom::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    { id = m_Id; mask = m_Mask; }
    Glacier::ZGEOMCLASSINFO* ZHM3AccessoryGeom::GetOldClassInfo() const { return m_OldClassInfo; }
    bool ZHM3AccessoryGeom::WantViewPrimHideUnhideRequest() const { return true; }
    bool ZHM3AccessoryGeom::WantViewPrimHide(uint8_t, bool) const
    {
        const auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        return m_bOnHitman && (hitman->IsFirstPersonCamera()
            || (hitman->m_CurrentStatusExtended & 0x40000u) != 0);
    }
    bool ZHM3AccessoryGeom::WantViewPrimHideMirrors(uint8_t) const { return false; }
}
