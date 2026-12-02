#include <BloodMoney/Game/Items/ZHM3Item.h>

#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC 0x64AFF0
    ZHM3Item::ZHM3Item(const char* psName, Glacier::ZBaseGeom* pBaseGeom)
        : Glacier::ZItem(psName, pBaseGeom)
        , m_eOverriddenType(EHM3ItemType::eHM3NoType)
        , m_ItemProperties(0)
    {
    }

    // vtbl slot 12 (RTTI)  PC 0x649C40
    const Glacier::RTP::ZPropertyInfo& ZHM3Item::GetProperties() const
    {
        return ZHM3Item::Info;
    }

    // vtbl slot 13 (RTTI)  PC 0x64B290
    uint32_t ZHM3Item::GetObjectId() const
    {
        return ZHM3Item::m_Id;
    }

    // vtbl slot 14 (RTTI)  PC 0x64B2A0
    void ZHM3Item::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZHM3Item::m_Id;
        mask = ZHM3Item::m_Mask;
    }

    // vtbl slot 15 (RTTI)  PC 0x649C50 -> &ZHM3Item::m_OldClassInfo
    Glacier::ZGEOMCLASSINFO* ZHM3Item::GetOldClassInfo() const
    {
        return ZHM3Item::m_OldClassInfo;
    }

    // PC 0x649D00 -> 0x4257B0 -> 0x4715C0: deliberately bypasses ZItem initialization.
    void ZHM3Item::ClassInit()
    {
        Glacier::ZGEOM::ClassInit();
    }

    // PC 0x649CB0
    void ZHM3Item::PostClassInit()
    {
        Glacier::ZItem::PostClassInit();
        m_pGround = static_cast<Glacier::ZLNKOBJ*>(FindGeom("Ground*", nullptr));
        if (m_pGround != nullptr)
        {
            m_pAnimUse = m_pGround->GetAnimHeaderFromHandleName("/Movement/Use");
            if (m_pAnimUse == nullptr)
                m_pGround->DisableClassCall(48);
        }
    }

    // PC 0x64B890, slot 158.
    bool ZHM3Item::VerifyItemTemplate(const Glacier::ZItemTemplate* itemTemplate)
    {
        if (itemTemplate == nullptr)
            return false;
        return (itemTemplate->GetObjectId() & ZHM3ItemTemplate::m_Mask) == ZHM3ItemTemplate::m_Id ||
            Glacier::ZItem::VerifyItemTemplate(itemTemplate);
    }

    // PC 0x649B80
    void ZHM3Item::EnablePickup(bool bEnable)
    {
        Glacier::ZItem::EnablePickup(bEnable && !m_bForceUnpickable);
    }

    // PC 0x649C60
    const char* ZHM3Item::Name() const
    {
        return m_eOverriddenType != EHM3ItemType::eHM3NoType
            ? ZHM3ItemTool::GetHM3ItemName(m_eOverriddenType)
            : Glacier::ZGEOM::Name();
    }

    // PC 0x649D30
    uint32_t ZHM3Item::RemoveBite()
    {
        Glacier::ZItemTemplate* pTemplate = GetItemTemplate();
        const uint32_t numBites = pTemplate != nullptr
            ? static_cast<ZHM3ItemTemplate*>(pTemplate)->m_iNumBites : 0u;
        if (m_iNumBitesRemoved < numBites)
            ++m_iNumBitesRemoved;
        return m_iNumBitesRemoved;
    }

    // PC 0x649D70
    uint32_t ZHM3Item::GetNumBites()
    {
        Glacier::ZItemTemplate* pTemplate = GetItemTemplate();
        const uint32_t numBites = pTemplate != nullptr
            ? static_cast<ZHM3ItemTemplate*>(pTemplate)->m_iNumBites : 0u;
        return numBites - m_iNumBitesRemoved;
    }

    // PC 0x649A80 / 0x649AA0 / 0x649AC0
    void ZHM3Item::GetPropertyPoisonInfected(bool& value) { value = (m_ItemProperties & 1u) != 0; }
    void ZHM3Item::GetPropertyAnasteticInfected(bool& value) { value = (m_ItemProperties & 2u) != 0; }
    void ZHM3Item::GetPropertyAphrodiciacInfected(bool& value) { value = (m_ItemProperties & 8u) != 0; }

    // PC 0x649AE0 / 0x649B10 / 0x649B40
    void ZHM3Item::SetPropertyPoisonInfected(const bool& value)
    {
        m_ItemProperties = value ? m_ItemProperties | 1u : m_ItemProperties & ~1u;
    }
    void ZHM3Item::SetPropertyAnasteticInfected(const bool& value)
    {
        m_ItemProperties = value ? m_ItemProperties | 2u : m_ItemProperties & ~2u;
    }
    void ZHM3Item::SetPropertyAphrodiciacInfected(const bool& value)
    {
        m_ItemProperties = value ? m_ItemProperties | 8u : m_ItemProperties & ~8u;
    }

    // PC 0x649B70
    void ZHM3Item::ClearInfection()
    {
        m_ItemProperties &= ~0xBu;
    }

    // PC 0x64B8D0
    EHM3ItemType ZHM3Item::GetHM3ItemType()
    {
        if (m_eOverriddenType != EHM3ItemType::eHM3NoType)
            return m_eOverriddenType;

        // The override wins; otherwise the type is asked from the HM3 item template.
        Glacier::ZItemTemplate* pTemplate = GetItemTemplate();
        if (pTemplate != nullptr &&
            (ZHM3ItemTemplate::m_Mask & pTemplate->GetObjectId()) == ZHM3ItemTemplate::m_Id)
        {
            return static_cast<ZHM3ItemTemplate*>(pTemplate)->GetHM3ItemType();
        }

        return EHM3ItemType::eHM3NoType;
    }

    // PC 0x6D1400
    void ZHM3Item::OverrideItemType(EHM3ItemType itemType)
    {
        m_eOverriddenType = itemType;
    }

    // PC 0x649DE0
    void ZHM3Item::UseItemActivateAnimation()
    {
        if (m_pGround != nullptr && m_pAnimUse != nullptr)
            m_pGround->ActivateAnim(m_pAnimUse, 1);
    }

    // PC 0x649DA0
    void ZHM3Item::RestoreBites(uint32_t numBites)
    {
        Glacier::ZItemTemplate* pTemplate = GetItemTemplate();
        const uint32_t lNumBites = pTemplate != nullptr
            ? static_cast<ZHM3ItemTemplate*>(pTemplate)->m_iNumBites
            : 0u;

        if (numBites != 0 && numBites <= lNumBites)
            m_iNumBitesRemoved = numBites;
        else
            m_iNumBitesRemoved = 0;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        // The PC chain is laid out tail-first; the head (m_iNumBitesRemoved) is the FirstProperty
        // passed to DECLARE_GEOM_CLASS_IMPL. Game offset -> class offset = +4
        // (ZHM3Item::Info.First is 0x80F68C).
        // PC chain: 0x8165F8 -> 0x8159C0 -> 0x816C10; filter 3 on all three.
        static Glacier::RTP::ZVirtualProperty<bool> AphrodiciacInfected{
            .m_Node = {.m_Next = nullptr, .m_Name = "AphrodiciacInfected", .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZHM3Item::GetPropertyAphrodiciacInfected,
            .m_Set = &ZHM3Item::SetPropertyAphrodiciacInfected};
        static Glacier::RTP::ZVirtualProperty<bool> PoisonInfected{
            .m_Node = {.m_Next = AphrodiciacInfected, .m_Name = "PoisonInfected", .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZHM3Item::GetPropertyPoisonInfected,
            .m_Set = &ZHM3Item::SetPropertyPoisonInfected};
        static Glacier::RTP::ZVirtualProperty<bool> AnasteticInfected{
            .m_Node = {.m_Next = PoisonInfected, .m_Name = "AnasteticInfected", .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZHM3Item::GetPropertyAnasteticInfected,
            .m_Set = &ZHM3Item::SetPropertyAnasteticInfected};

        static Glacier::RTP::ZDataProperty<bool> ForceUnpickable{
            .m_Node = {.m_Next = AnasteticInfected, .m_Name = "m_bForceUnpickable", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3Item, m_bForceUnpickable)};

        static Glacier::RTP::ZDataProperty<uint32_t> NumBitesRemoved{
            .m_Node = {.m_Next = ForceUnpickable, .m_Name = "m_iNumBitesRemoved", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZHM3Item, m_iNumBitesRemoved)};
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZHM3Item,              // ClassName
        Glacier::ZItem,        // BaseClass
        0x009B1658,            // OldClassInfoAddr
        "ZHM3Item",            // FactoryName
        0x0,                   // FactoryNameAddr (documentation only; not bound by the macro)
        cProperties::NumBitesRemoved, // FirstProperty
        0x0080F6A0,            // PropertiesAddr (ZHM3Item::Info)
        0x009B1500,            // IdAddr (ZHM3Item::m_Id)
        0x009B1504             // MaskAddr (ZHM3Item::m_Mask)
    );
#   pragma endregion
}
