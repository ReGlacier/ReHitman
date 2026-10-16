#include <BloodMoney/Background/ZModifiableCloth.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    using Glacier::ZSTDOBJ;
    RE_VERIFY_OFFSET(ZHitman3, m_pHeadWear, 0x1348);
    RE_VERIFY_OFFSET(ZHitman3, m_pAttachedItem, 0x134C);
    RE_VERIFY_OFFSET(ZHitman3, m_aAccessoryGeoms, 0xFDC);
    RE_VERIFY_OFFSET(ZHitman3, m_pInventory, 0xB44);
    namespace
    {
        bool HasItem(ZHitman3* hitman, Glacier::ZREF reference, bool byTemplate)
        {
            if (!hitman->m_pInventory)
                return false;
            Glacier::RefRun run;
            hitman->m_pInventory->RunInitNxtRef(&run);
            for (auto ref = hitman->m_pInventory->RunNxtRef(&run); run; ref = hitman->m_pInventory->RunNxtRef(&run))
            {
                if (!byTemplate)
                {
                    if (ref == reference)
                        return true;
                }
                else if (auto* item = static_cast<Glacier::ZItem*>(Glacier::ZGEOM::RefToPtr(ref)))
                {
                    if (Glacier::ZGeomBuffer::Instance().GeomPtrToRef(item->GetItemTemplate()) == reference)
                        return true;
                }
            }
            return false;
        }
    }

    ZModifiableCloth::ZModifiableCloth(const char* name, Glacier::ZBaseGeom* baseGeom)
        : ZSTDOBJ(name, baseGeom), m_rCloth(0), m_rRequiredItem(0),
          m_rRequiredHeadwear(0), m_rRequiredAttachedItem(0)
    {
    }
    ZModifiableCloth::~ZModifiableCloth() = default;
    const Glacier::RTP::ZPropertyInfo& ZModifiableCloth::GetProperties() const { return Info; }
    uint32_t ZModifiableCloth::GetObjectId() const { return m_Id; }
    void ZModifiableCloth::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = m_Mask; }
    Glacier::ZGEOMCLASSINFO* ZModifiableCloth::GetOldClassInfo() const { return m_OldClassInfo; }
    uint32_t ZModifiableCloth::GetClassId() { return m_Id; }
    void ZModifiableCloth::ClassInit() { DisableClassCall(0x10); }
    // PC slot 104 is nullsub_4, not ZGEOM::CopyData.
    void ZModifiableCloth::CopyData(const Glacier::ZGEOM*) {}
    bool ZModifiableCloth::ClothGetFrisked() const { return m_bClothGetFrisked; }

    bool ZModifiableCloth::IsClothModifiedToValidCloth()
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (m_rRequiredItem)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(m_rRequiredItem);
            if (!geom || (geom->IsDerivedFrom<Glacier::ZItem>() && !HasItem(hitman, m_rRequiredItem, false)))
                return false;
            if (geom->IsDerivedFrom<Glacier::ZItemTemplate>() && !HasItem(hitman, m_rRequiredItem, true))
                return false;
        }
        if (m_rRequiredHeadwear)
        {
            // PC 0x5CF3D0 resolves m_rRequiredItem here, not the headwear requirement.
            auto* geom = Glacier::ZGEOM::RefToPtr(m_rRequiredItem);
            auto* headwear = hitman->m_pHeadWear;
            if (!geom || !headwear || (geom->IsDerivedFrom<Glacier::ZItem>() && headwear->GetRef() != m_rRequiredHeadwear))
                return false;
            if (geom->IsDerivedFrom<Glacier::ZItemTemplate>() &&
                Glacier::ZGeomBuffer::Instance().GeomPtrToRef(static_cast<Glacier::ZItem*>(headwear)->GetItemTemplate()) != m_rRequiredHeadwear)
                return false;
        }
        if (m_rRequiredAttachedItem)
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(m_rRequiredAttachedItem);
            auto* attachedItem = hitman->m_pAttachedItem;
            if (!geom || !attachedItem || (geom->IsDerivedFrom<Glacier::ZItem>() && attachedItem->GetRef() != m_rRequiredAttachedItem))
                return false;
            // PC compares the attached item's template against the headwear REF.
            if (geom->IsDerivedFrom<Glacier::ZItemTemplate>() &&
                Glacier::ZGeomBuffer::Instance().GeomPtrToRef(static_cast<Glacier::ZItem*>(attachedItem)->GetItemTemplate()) != m_rRequiredHeadwear)
                return false;
        }
        if (m_pRequiredAccessories && hitman->m_iNumAccessoryGeoms)
        {
            bool matched[3] = {};
            auto* list = m_pRequiredAccessories->m_pZList;
            if (list)
            {
                Glacier::RefRun run;
                list->RunInitNxtRef(&run);
                for (auto ref = list->RunNxtRef(&run); run; ref = list->RunNxtRef(&run))
                {
                    for (int i = 0; i < hitman->m_iNumAccessoryGeoms; ++i)
                    {
                        if (ref == hitman->m_aAccessoryGeoms[i].rGeom)
                        {
                            matched[i] = true;
                            int j = 0;
                            while (matched[j])
                            {
                                if (++j >= hitman->m_iNumAccessoryGeoms)
                                    return true;
                            }
                        }
                    }
                }
            }
            return false;
        }
        if (m_rForbiddenItem)
        {
            if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rForbiddenItem))
            {
                if (geom->IsDerivedFrom<Glacier::ZItem>())
                {
                    if (HasItem(hitman, m_rForbiddenItem, false))
                        return false;
                }
                else if (geom->IsDerivedFrom<Glacier::ZItemTemplate>() && HasItem(hitman, m_rForbiddenItem, true))
                    return false;
            }
        }
        return true;
    }

    namespace ModifiableClothProperties
    {
        using namespace Glacier;
        using namespace Glacier::RTP;
#define CLOTH_PROPERTY(Type, Name, Next, Table, Member) \
        static ZDataProperty<Type> Name{.m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = 1}, \
            .m_VirtualTable = &VirtualTables::Table, .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZModifiableCloth, Member))}
        CLOTH_PROPERTY(bool, GetFrisked, nullptr, Data_bool, m_bClothGetFrisked);
        CLOTH_PROPERTY(ZGEOMREF, ForbiddenItem, GetFrisked, Data_ZGEOMREF, m_rForbiddenItem);
        CLOTH_PROPERTY(ZGEOM*, Accessories, ForbiddenItem, Data_ZGEOM_ptr, m_pRequiredAccessories);
        CLOTH_PROPERTY(ZGEOMREF, AttachedItem, Accessories, Data_ZGEOMREF, m_rRequiredAttachedItem);
        CLOTH_PROPERTY(ZGEOMREF, Headwear, AttachedItem, Data_ZGEOMREF, m_rRequiredHeadwear);
        CLOTH_PROPERTY(ZGEOMREF, RequiredItem, Headwear, Data_ZGEOMREF, m_rRequiredItem);
        CLOTH_PROPERTY(ZGEOMREF, Cloth, RequiredItem, Data_ZGEOMREF, m_rCloth);
#undef CLOTH_PROPERTY
    }
    STATIC_CLASS_VAR_IMPL(ZModifiableCloth, const char*, FactoryName, 0x0078B27C, "ZModifiableCloth");
    STATIC_CLASS_VAR_IMPL(ZModifiableCloth, Glacier::RTP::ZPropertyInfo, Info, 0x0080A004,
        (Glacier::RTP::ZPropertyInfo{ModifiableClothProperties::Cloth, &ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZModifiableCloth, 0x009AF400, 0x009AF404);
    REGISTER_GLACIER_GEOM_CLASS(ZModifiableCloth, ZSTDOBJ, ZModifiableCloth::m_TypeId, 0x009AF4A8);
}
