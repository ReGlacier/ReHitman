#include <Glacier/Geom/ZBulletMarks.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    // PC 0x4F4F20 leaves array contents and authored visibility settings untouched.
    ZBulletMarks::ZBulletMarks(const char* name, ZBaseGeom* baseGeom)
        : ZProjectMarks(name, baseGeom)
    {
        m_pProjectMarksIds = m_ProjectMarksIds;
        m_pActivePrims = m_ActivePrims;
        m_pRemovePrims = m_RemovePrims;
        m_pStartFrame = m_StartFrame;
        m_PrimsArray = m_PreCalcPrims;
        m_lMaxNrMarks = MAX_NR_MARKS;
        m_lMaxNrMarksTypes = MAX_NR_MARK_TYPES;
        m_lMaxPersistentMarks = 32;
        m_lArrayIndex = 0xFFFFFFFFu;
    }

    ZBulletMarks::~ZBulletMarks() = default;
    const RTP::ZPropertyInfo& ZBulletMarks::GetProperties() const { return Info; }
    uint32_t ZBulletMarks::GetObjectId() const { return m_Id; }
    void ZBulletMarks::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    ZGEOMCLASSINFO* ZBulletMarks::GetOldClassInfo() const { return m_OldClassInfo; }

    // PC 0x4F4FB0.
    void ZBulletMarks::ClassInit()
    {
        int previous = 0;
        auto* scene = g_pSysInterface->m_pEngineData->GetSceneCom();
        scene->GetVal("rBulletMarks", &previous);
        scene->SetVal("rBulletMarks", GetRef(), CCOM_TYPE_GEOMREF);
        EnableClassCall(16);
        ZSTDOBJ::ClassInit();
    }

    // PC 0x4F5D30: visibility processing is independent of renderer allocation success.
    void ZBulletMarks::CreateBulletMark(const COLI* collision, uint32_t sourcePrim, float size, float rotation)
    {
        const float uv[4]{0.0f, 0.0f, 0.0f, 0.0f};
        CreateMark(collision, sourcePrim, size, size, uv, rotation);
        if (m_bMakeVisible && IsTimeForSeeableDecal())
            ZCheckVisible::m_pCheckVisible->AddSeeableDecalIfNecessary(
                collision, m_fFade, 4, m_fMinDistBetweenSeeables);
    }

    namespace BulletMarkProperties
    {
        static RTP::ZDataProperty<uint32_t[64]> Prims{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Data_uint_64,
            CLASS_PROPERTY(ZBulletMarks, m_PreCalcPrims)};
        static RTP::ZDataProperty<float> MinDistance{
            {Prims, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBulletMarks, m_fMinDistBetweenSeeables)};
        static RTP::ZDataProperty<float> TimeBetween{
            {MinDistance, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBulletMarks, m_fTimeBetweenVisibleMarks)};
        static RTP::ZDataProperty<bool> MakeVisible{
            {TimeBetween, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            CLASS_PROPERTY(ZBulletMarks, m_bMakeVisible)};
        static RTP::ZDataProperty<float> Remove{
            {MakeVisible, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBulletMarks, m_fRemove)};
        static RTP::ZDataProperty<float> Fade{
            {Remove, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBulletMarks, m_fFade)};
        static RTP::ZDataProperty<uint32_t> MaxMarks{
            {Fade, nullptr, 1}, &RTP::VirtualTables::Data_uint,
            CLASS_PROPERTY(ZBulletMarks, m_lMaxNrMarks)};
    }

    STATIC_CLASS_VAR_IMPL(ZBulletMarks, const char*, FactoryName, 0x76E2C8, "ZBulletMarks");
    STATIC_CLASS_VAR_IMPL(ZBulletMarks, RTP::ZPropertyInfo, Info, 0x809400,
        (RTP::ZPropertyInfo{BulletMarkProperties::MaxMarks, &ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZBulletMarks, 0x973368, 0x97336C);
    REGISTER_GLACIER_GEOM_CLASS(ZBulletMarks, ZSTDOBJ, ZBulletMarks::m_TypeId, 0x9733D0);
}
