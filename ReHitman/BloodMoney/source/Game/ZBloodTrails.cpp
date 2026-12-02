#include <BloodMoney/Game/ZBloodTrails.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    using namespace Glacier;

    // PC 0x4F5B30. The native constructor leaves renderer-owned buffers untouched.
    ZBloodTrails::ZBloodTrails(const char* name, ZBaseGeom* baseGeom)
        : ZProjectMarks(name, baseGeom)
        , m_iBloodTrailsProperty(0)
        , m_bMarksRestored(false)
    {
        m_pProjectMarksIds = m_ProjectMarksIds;
        m_pActivePrims = m_ActivePrims;
        m_pRemovePrims = m_RemovePrims;
        m_pStartFrame = m_StartFrame;
        m_PrimsArray = m_PreCalcPrims;
        m_lMaxNrMarks = MAX_NR_MARKS;
        m_lMaxNrMarksTypes = 1;
        m_lMaxPersistentMarks = 24;
        m_bStoreUV = false;
        for (uint32_t mark = 0; mark < MAX_NR_MARKS; ++mark)
        {
            m_vTrailMarkPosition[mark] = ZVector3{0.0f, 0.0f, 0.0f};
            m_fTrailMarkAngle[mark] = 0.0f;
            m_fTrailMarkSize[mark] = 0.0f;
        }
    }

    ZBloodTrails::~ZBloodTrails() = default;
    const RTP::ZPropertyInfo& ZBloodTrails::GetProperties() const { return Info; }
    uint32_t ZBloodTrails::GetObjectId() const { return m_Id; }
    void ZBloodTrails::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    ZGEOMCLASSINFO* ZBloodTrails::GetOldClassInfo() const { return m_OldClassInfo; }

    // PC 0x4F5C20.
    void ZBloodTrails::ClassInit()
    {
        int previous = 0;
        auto* engine = g_pSysInterface->m_pEngineData;
        engine->GetSceneCom()->GetVal("rBloodTrails", &previous);
        engine->GetSceneCom()->SetVal("rBloodTrails", GetRef(), CCOM_TYPE_GEOMREF);
        EnableClassCall(16);
        ZSTDOBJ::ClassInit();
        auto& materials = BS_Runtime::ZMaterialDescriptionDB::Instance();
        ZASSERT(materials.m_ByteStream != nullptr);
        m_iBloodTrailsProperty = materials.GetPropertyId("BloodTrails");
    }

    // PC 0x4F53A0.
    bool ZBloodTrails::MakeBloodTrailColiCheck(const ZVector3& position, COLI& collision) const
    {
        collision.lp = position;
        collision.ln = ZVector3{0.0f, -200.0f, 0.0f};
        return g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, GT_StdObjs, 3, -1, true, false);
    }

    // PC 0x4F6870. Material resource references select the decal primitive.
    uint32_t ZBloodTrails::CreateBloodTrail(const COLI* collision, float size, float angle)
    {
        ZASSERT(size > 0.0f);
        const uint32_t write = m_lWriteCount;
        const uint32_t material = collision->m_iColiMaterialDescId ? collision->m_iColiMaterialDescId : 1;
        const ZREF resource = *BS_Runtime::ZMaterialDescriptionDB::Instance().GetProperty<ZREF>(
            BS_Runtime::PT_ResID_Scene, material, m_iBloodTrailsProperty);
        if (!resource)
            return 0;
        auto* geom = g_pSysInterface->m_pEngineData->GeomRefToPtr(resource);
        if (!geom)
            return 0;
        const float uv[4]{0.0f, -0.5f, -0.5f, 0.0f};
        const uint32_t mark = CreateMark(collision, geom->BaseGeom()->m_lPrim, size, size, uv, angle);
        if (m_lWriteCount != write)
            m_fRunFrameTime[m_pActivePrims[write]] = 15.0f;
        m_vTrailMarkPosition[mark] = collision->lp;
        m_fTrailMarkAngle[mark] = angle;
        m_fTrailMarkSize[mark] = size;
        return mark;
    }

    // PC 0x4F5590 / 0x4F5600.
    void ZBloodTrails::RemoveMark(uint32_t mark)
    {
        g_pGameData->OnDecalRemoval(mark);
        ZProjectMarks::RemoveMark(mark);
        m_vTrailMarkPosition[mark] = ZVector3{0.0f, 0.0f, 0.0f};
        m_fTrailMarkAngle[mark] = 0.0f;
        m_fTrailMarkSize[mark] = 0.0f;
    }

    void ZBloodTrails::RunMark(int mark)
    {
        if (!g_pSysInterface->m_pEngineData->m_bPause && m_fRunFrameTime[mark] > 0.0f)
        {
            m_fRunFrameTime[mark] -= g_pSysInterface->DeltaFrameTime;
            if (m_fRunFrameTime[mark] < 0.0f)
                m_fRunFrameTime[mark] = 0.0f;
        }
    }

    // PC 0x4F6980. Snapshot first: recreation can recycle a different ring slot.
    void ZBloodTrails::RestoreBloodTrails()
    {
        ZVector3 positions[MAX_NR_MARKS];
        float angles[MAX_NR_MARKS];
        float sizes[MAX_NR_MARKS];
        for (uint32_t mark = 0; mark < MAX_NR_MARKS; ++mark)
        {
            positions[mark] = m_vTrailMarkPosition[mark];
            angles[mark] = m_fTrailMarkAngle[mark];
            sizes[mark] = m_fTrailMarkSize[mark];
            m_vTrailMarkPosition[mark] = ZVector3{0.0f, 0.0f, 0.0f};
            m_fTrailMarkAngle[mark] = 0.0f;
            m_fTrailMarkSize[mark] = 0.0f;
        }
        for (uint32_t mark = 0; mark < MAX_NR_MARKS; ++mark)
        {
            if (sizes[mark] > 0.0f)
            {
                COLI collision;
                if (MakeBloodTrailColiCheck(positions[mark], collision))
                    CreateBloodTrail(&collision, sizes[mark], angles[mark]);
            }
        }

        // EnableClassCall's current project API discards the native event return value.
        // Recover that same class-call event through its named event-list interface.
        EnableClassCall(16);
        ZGeomEventListBuffers::ValueRun run{};
        m_pExData->_Events.InitValueRun(run);
        ZEventBase* classCall = nullptr;
        while (!run.m_bFin)
        {
            auto* event = ZEventBase::RefToPtr(m_pExData->_Events.GetValueFromValueRun(run));
            if (event && event->m_ClassCall)
            {
                classCall = event;
                break;
            }
            m_pExData->_Events.NextValueRun(run);
        }
        ZASSERT(classCall != nullptr);
        classCall->ActivateFrameUpdate(false);
        m_bMarksRestored = true;
    }

    // PC 0x4F6AC0.
    void ZBloodTrails::ClassFrameUpdate()
    {
        UpdateActiveMarks();
        if (!m_bMarksRestored)
            RestoreBloodTrails();
    }

    // PC 0x4F7090. The per-entry token strings and vector array boundaries are significant.
    void ZBloodTrails::LoadSave(ISerializerStream& stream, bool saving)
    {
        ZGEOM::LoadSave(stream, saving);
        for (uint32_t mark = 0; mark < MAX_NR_MARKS; ++mark)
        {
            const auto token = stream.GetToken("m_vTrailMarkPosition[i]");
            stream.BeginArray(token, 3);
            for (uint32_t axis = 0; axis < 3; ++axis)
                stream.Exchange(token, m_vTrailMarkPosition[mark].Get()[axis]);
            stream.EndArray();
            stream.Exchange("m_fTrailMarkAngle[i]", m_fTrailMarkAngle[mark]);
            stream.Exchange("m_fTrailMarkSize[i]", m_fTrailMarkSize[mark]);
        }
        if (!saving)
            EnableClassCall(256);
    }

    namespace BloodTrailsProperties
    {
        // PC offsets are relative to the ZSerializableBase subobject at +4.
        static RTP::ZDataProperty<float> Property2C{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodTrails, m_fMinDistBetweenSeeables)};
        static RTP::ZDataProperty<float> Property28{
            {Property2C, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodTrails, m_fTimeBetweenVisibleMarks)};
        static RTP::ZDataProperty<bool> Property24{
            {Property28, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            CLASS_PROPERTY(ZBloodTrails, m_bMakeVisible)};
        static RTP::ZDataProperty<uint32_t[32]> Property50C{
            {Property24, nullptr, 1}, &RTP::VirtualTables::Data_uint_32,
            CLASS_PROPERTY(ZBloodTrails, m_PreCalcPrims)};
        static RTP::ZDataProperty<float> Property20{
            {Property50C, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodTrails, m_fRemove)};
        static RTP::ZDataProperty<float> Property1C{
            {Property20, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodTrails, m_fFade)};
        static RTP::ZDataProperty<uint32_t> Property10{
            {Property1C, nullptr, 1}, &RTP::VirtualTables::Data_uint,
            CLASS_PROPERTY(ZBloodTrails, m_lMaxNrMarks)};
    }

    STATIC_CLASS_VAR_IMPL(ZBloodTrails, const char*, FactoryName, 0x76E2F8, "ZBloodTrails");
    STATIC_CLASS_VAR_IMPL(ZBloodTrails, RTP::ZPropertyInfo, Info, 0x809460,
        (RTP::ZPropertyInfo{BloodTrailsProperties::Property10, &ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZBloodTrails, 0x973380, 0x973384);
    REGISTER_GLACIER_GEOM_CLASS(ZBloodTrails, ZSTDOBJ, 0x200111u, 0x9734C0);
}
