#include <Glacier/Geom/ZBloodStains.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/Prim/ZPrimAccessMesh.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <malloc.h>

namespace Glacier
{
    void ZBloodStains::SBloodStainData::Clear()
    {
        lp = ZVector3{0.0f, 0.0f, 0.0f};
        lPrim = 0;
        fSize = 0.0f;
        fRunTime = 0.0f;
        lFlags &= ~1u;
    }

    // PC 0x4F6410: authored settings and renderer-owned runtime arrays remain untouched.
    ZBloodStains::ZBloodStains(const char* name, ZBaseGeom* baseGeom)
        : ZProjectMarks(name, baseGeom), m_bMarksRestored(false)
    {
        for (auto& data : m_MarkData)
        {
            data.lFlags = 0;
            data.Clear();
        }
        m_pProjectMarksIds = m_ProjectMarksIds;
        m_pActivePrims = m_ActivePrims;
        m_pRemovePrims = m_RemovePrims;
        m_pStartFrame = m_StartFrame;
        m_lMaxNrMarks = MAX_NR_MARKS;
        m_lMaxNrMarksTypes = 1;
        m_lMaxPersistentMarks = 24;
        m_bStoreUV = true;
        m_PrimsArray = m_PreCalcPrims;
    }

    ZBloodStains::~ZBloodStains() = default;
    const RTP::ZPropertyInfo& ZBloodStains::GetProperties() const { return Info; }
    uint32_t ZBloodStains::GetObjectId() const { return m_Id; }
    void ZBloodStains::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    ZGEOMCLASSINFO* ZBloodStains::GetOldClassInfo() const { return m_OldClassInfo; }

    // PC 0x4F5330.
    void ZBloodStains::ClassInit()
    {
        int previous = 0;
        auto* scene = g_pSysInterface->m_pEngineData->GetSceneCom();
        scene->GetVal("rBloodStains", &previous);
        scene->SetVal("rBloodStains", GetRef(), CCOM_TYPE_GEOMREF);
        EnableClassCall(16);
        ZSTDOBJ::ClassInit();
    }

    // PC 0x4F53A0. The IDA label at 0x4F5D00 belongs to a material-property lookup.
    bool ZBloodStains::MakeBloodStainColiCheck(const float* position, COLI& collision)
    {
        collision.lp = ZVector3{position[0], position[1], position[2]};
        collision.ln = ZVector3{0.0f, -200.0f, 0.0f};
        return g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, GT_StdObjs, 3, -1, true, false);
    }

    namespace
    {
        // PC 0x4F4D60 dispatches through native slot 119.
        void BloodStainMarkCallBack(ZDecalCallBack* decal, void* data, uint32_t mark)
        {
            static_cast<ZBloodStains*>(data)->CallBack(decal, mark);
        }
    }

    // PC 0x4F65D0.
    uint32_t ZBloodStains::CreateBloodStain(const COLI* collision, uint32_t sourcePrim,
        float size, bool overrideVisibility)
    {
        if (!g_pSysInterface->m_bWantBlood)
            return 0;

        const uint32_t write = m_lWriteCount;
        const float uv[4]{0.0f, 0.0f, 0.0f, 0.0f};
        const uint32_t mark = CreateMark(collision, sourcePrim, size, size, uv, 0.0f);
        if (mark != static_cast<uint32_t>(-1))
            IDraw::Instance()->SetMarkCallBack(
                m_pProjectMarksIds[mark], BloodStainMarkCallBack, this, mark);

        if (m_bMakeVisible && IsTimeForSeeableDecal() && !overrideVisibility)
            ZCheckVisible::m_pCheckVisible->AddSeeableDecalIfNecessary(
                collision, m_fFade, 1, m_fMinDistBetweenSeeables);
        if (m_lWriteCount != write)
            m_fRunFrameTime[m_pActivePrims[write]] = 15.0f;

        // Native code also writes the saved record on AddMark failure. Do not index -1.
        if (mark != static_cast<uint32_t>(-1))
        {
            auto& data = m_MarkData[mark];
            data.lp = collision->lp;
            data.lPrim = sourcePrim;
            data.fSize = size;
            data.fRunTime = 15.0f;
            data.lFlags = (data.lFlags & ~1u) | (overrideVisibility ? 1u : 0u);
        }
        return mark;
    }

    // PC 0x4F5AD0.
    void ZBloodStains::RemoveMark(uint32_t mark)
    {
        ZProjectMarks::RemoveMark(mark);
        m_MarkData[mark].Clear();
    }

    // PC 0x4F5500.
    void ZBloodStains::RunMark(int mark)
    {
        if (!g_pSysInterface->m_pEngineData->m_bPause && m_fRunFrameTime[mark] > 0.0f)
        {
            const double remaining = static_cast<double>(m_fRunFrameTime[mark]) -
                g_pSysInterface->DeltaFrameTime;
            m_fRunFrameTime[mark] = remaining < 0.0 ? 0.0f : static_cast<float>(remaining);
            IDraw::Instance()->SetMarkCallBack(
                m_pProjectMarksIds[mark], BloodStainMarkCallBack, this, mark);
            m_MarkData[mark].fRunTime = m_fRunFrameTime[mark];
        }
    }

    // PC 0x4F5400: transform a temporary UV copy, never the stored original UVs.
    void ZBloodStains::CallBack(ZDecalCallBack* decal, uint32_t mark)
    {
        const double time = static_cast<double>(m_fRunFrameTime[mark]) * 0.06666667f;
        const double squared = time * time;
        const float scale = static_cast<float>(squared * squared * 10.0 + 1.0);
        for (uint32_t i = 0; i < decal->m_lNumEntries; ++i)
        {
            auto& entry = decal->m_pEntries[i];
            auto* mesh = entry.m_pEditableMesh;
            if (!mesh)
                continue;
            mesh->Lock(ZPrimAccess::LF_WRITEONLY);
            const uint32_t count = mesh->GetNumVertices();
            if (entry.m_pStoredUV)
            {
                auto* uv = static_cast<float*>(_alloca(2 * count * sizeof(float)));
                for (uint32_t component = 0; component < 2 * count; ++component)
                    uv[component] = static_cast<float>(
                        (static_cast<double>(entry.m_pStoredUV[component]) - 0.5) * scale + 0.5);
                mesh->SetTexCoords(0, count, uv);
            }
            mesh->Unlock();
            entry.m_pBaseGeom->SetAttachUpdate();
        }
    }

    // PC 0x4F6700: snapshot before recreation changes ring indices and saved records.
    void ZBloodStains::RestoreBloodStains()
    {
        SBloodStainData saved[MAX_NR_MARKS];
        for (uint32_t mark = 0; mark < MAX_NR_MARKS; ++mark)
        {
            saved[mark] = m_MarkData[mark];
            m_MarkData[mark].Clear();
        }
        for (const auto& data : saved)
        {
            if (data.fSize > 0.0f)
            {
                COLI collision;
                if (MakeBloodStainColiCheck(data.lp.Get(), collision))
                {
                    const uint32_t mark = CreateBloodStain(&collision, data.lPrim, data.fSize, true);
                    if (mark < MAX_NR_MARKS)
                    {
                        m_fRunFrameTime[mark] = data.fRunTime;
                        m_MarkData[mark].fRunTime = data.fRunTime;
                    }
                }
            }
        }
        EnableClassCall(16);
        // The current shared EnableClassCall API discards the native event return value.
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

    // PC 0x4F6EA0.
    void ZBloodStains::ClassFrameUpdate()
    {
        UpdateActiveMarks();
        if (!m_bMarksRestored)
            RestoreBloodStains();
    }

    // PC 0x4F6EC0: anonymous records; the base is ZGEOM, not a second marks exchange.
    void ZBloodStains::LoadSave(ISerializerStream& stream, bool saving)
    {
        ZGEOM::LoadSave(stream, saving);
        for (uint32_t mark = 0; mark < MAX_NR_MARKS; ++mark)
        {
            auto& data = m_MarkData[mark];
            const auto position = stream.GetToken("m_vPos");
            stream.BeginArray(position, 3);
            for (uint32_t axis = 0; axis < 3; ++axis)
                stream.Exchange(position, data.lp.Get()[axis]);
            stream.EndArray();
            stream.Exchange("m_lSourcePrim", data.lPrim);
            stream.Exchange("m_fSize", data.fSize);
            stream.Exchange("m_fRunFrameTime", data.fRunTime);
            if (saving)
                ZASSERT(m_fRunFrameTime[mark] == data.fRunTime);
            bool flag = (data.lFlags & 1u) != 0;
            stream.Exchange("m_bOverrideVisibility", flag);
            data.lFlags = (data.lFlags & ~1u) | (flag ? 1u : 0u);
        }
        if (!saving)
            EnableClassCall(256);
    }

    namespace BloodStainProperties
    {
        static RTP::ZDataProperty<float> MinDistance{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodStains, m_fMinDistBetweenSeeables)};
        static RTP::ZDataProperty<float> TimeBetween{
            {MinDistance, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodStains, m_fTimeBetweenVisibleMarks)};
        static RTP::ZDataProperty<bool> MakeVisible{
            {TimeBetween, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            CLASS_PROPERTY(ZBloodStains, m_bMakeVisible)};
        static RTP::ZDataProperty<uint32_t[32]> Prims{
            {MakeVisible, nullptr, 1}, &RTP::VirtualTables::Data_uint_32,
            CLASS_PROPERTY(ZBloodStains, m_PreCalcPrims)};
        static RTP::ZDataProperty<float> Remove{
            {Prims, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodStains, m_fRemove)};
        static RTP::ZDataProperty<float> Fade{
            {Remove, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodStains, m_fFade)};
        static RTP::ZDataProperty<uint32_t> MaxMarks{
            {Fade, nullptr, 1}, &RTP::VirtualTables::Data_uint,
            CLASS_PROPERTY(ZBloodStains, m_lMaxNrMarks)};
    }

    STATIC_CLASS_VAR_IMPL(ZBloodStains, const char*, FactoryName, 0x76E2E8, "ZBloodStains");
    STATIC_CLASS_VAR_IMPL(ZBloodStains, RTP::ZPropertyInfo, Info, 0x809440,
        (RTP::ZPropertyInfo{BloodStainProperties::MaxMarks, &ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZBloodStains, 0x973378, 0x97337C);
    REGISTER_GLACIER_GEOM_CLASS(ZBloodStains, ZSTDOBJ, 0x2000EFu, 0x973470);
}
