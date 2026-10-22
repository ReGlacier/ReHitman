#include <BloodMoney/Game/ZHitmanAnim.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC 0x658150.
    ZHitmanAnim::ZHitmanAnim(const char* name, Glacier::ZBaseGeom* baseGeom)
        : Glacier::ZSTDOBJ(name, baseGeom)
    {
        static_cast<Glacier::ZRTString&>(m_AnimCollection) = nullptr;
    }

    // PC 0x658250: release the collection before base destruction.
    ZHitmanAnim::~ZHitmanAnim() = default;

    const Glacier::RTP::ZPropertyInfo& ZHitmanAnim::GetProperties() const { return Info; }
    uint32_t ZHitmanAnim::GetObjectId() const { return m_Id; }
    void ZHitmanAnim::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    Glacier::ZGEOMCLASSINFO* ZHitmanAnim::GetOldClassInfo() const { return m_OldClassInfo; }

    // PC 0x6582D0: this is the typed overload, not ZGEOM's CopyData override.
    void ZHitmanAnim::CopyData(const ZHitmanAnim* source)
    {
        if (source->IsDerivedFrom<ZHitmanAnim>())
            m_AnimCollection = source->m_AnimCollection;
        Glacier::ZGEOM::CopyData(source);
    }

    // PC 0x658310: no base PostLoad call or stream access in this body.
    bool ZHitmanAnim::PostLoad(Glacier::ISerializerStream&)
    {
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        ZASSERT(game->m_Hitman3);
        const char* collection = m_AnimCollection.c_str();
        if (collection && *collection)
            game->m_Hitman3->SetAnimCollectionProperty(m_AnimCollection);
        static_cast<Glacier::ZRTString&>(m_AnimCollection) = nullptr;
        return true;
    }

    namespace
    {
        Glacier::RTP::ZDataProperty<Glacier::ZANIM> AnimCollection{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZANIM,
            .m_Offset = CLASS_PROPERTY(ZHitmanAnim, m_AnimCollection)};
    }

    // PC registrar 0x7472E0, producer 0x9B24E8, size 0x14 and ID 0x200448.
    using Glacier::ZSTDOBJ;
    DECLARE_GEOM_CLASS_IMPL(ZHitmanAnim, ZSTDOBJ, 0x9B2530, "ZHitmanAnim", 0x79E108,
        AnimCollection, 0x813748, 0x9B24E0, 0x9B24E4);
}
