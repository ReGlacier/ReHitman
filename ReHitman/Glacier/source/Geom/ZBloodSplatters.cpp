#include <Glacier/Geom/ZBloodSplatters.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/Prim/ZPrimAccessMesh.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Glacier
{
    void ZBloodSplatters::SBloodSplatterData::Clear()
    {
        m_vStartPos = ZVector3{0.0f, 0.0f, 0.0f};
        m_vDirAndLength = ZVector3{0.0f, 0.0f, 0.0f};
        m_lSourcePrim = 0;
        m_fSize = 0.0f;
        m_fSlideCount = 0.0f;
        m_bFadeDown = false;
        m_bSlide = false;
        m_bOverrideVisibility = false;
    }

    // PC 0x4F5DD0: runtime arrays and the frame-dependent slide factor are not initialized here.
    ZBloodSplatters::ZBloodSplatters(const char* name, ZBaseGeom* baseGeom)
        : ZProjectMarks(name, baseGeom), m_bMarksRestored(false)
    {
        for (auto& data : m_MarkData)
            data.Clear();
        m_pProjectMarksIds = m_ProjectMarksIds;
        m_pActivePrims = m_ActivePrims;
        m_pRemovePrims = m_RemovePrims;
        m_pStartFrame = m_StartFrame;
        m_lMaxNrMarks = MAX_NR_MARKS;
        m_lMaxNrMarksTypes = 4;
        m_lMaxPersistentMarks = 16;
        m_bStoreUV = true;
        m_PrimsArray = m_PreCalcPrims;
    }

    ZBloodSplatters::~ZBloodSplatters() = default;
    const RTP::ZPropertyInfo& ZBloodSplatters::GetProperties() const { return Info; }
    uint32_t ZBloodSplatters::GetObjectId() const { return m_Id; }
    void ZBloodSplatters::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    ZGEOMCLASSINFO* ZBloodSplatters::GetOldClassInfo() const { return m_OldClassInfo; }

    // PC 0x4F5020.
    void ZBloodSplatters::ClassInit()
    {
        int previous = 0;
        auto* scene = g_pSysInterface->m_pEngineData->GetSceneCom();
        scene->GetVal("rBloodSplatters", &previous);
        scene->SetVal("rBloodSplatters", GetRef(), CCOM_TYPE_GEOMREF);
        EnableClassCall(16);
        ZSTDOBJ::ClassInit();
    }

    // PC 0x4F5090.
    bool ZBloodSplatters::MakeBloodSplatterColiCheck(const ZVector3& position,
        const ZVector3& direction, COLI& collision)
    {
        collision.lp = position;
        collision.ln = direction;
        return g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, GT_StdObjs, 6, -1, true, false);
    }

    // PC 0x4F5FE0; the raw x87 comparison is abs(root-space normal.y) < 0.3f.
    uint32_t ZBloodSplatters::CreateBloodSplatter(const COLI* collision,
        uint32_t sourcePrim, float size, bool fadeDown, bool slide, bool overrideVisibility)
    {
        if (!g_pSysInterface->m_bWantBlood)
            return 0;
        if (size < 15.0f)
            size = 15.0f;
        const uint32_t write = m_lWriteCount;
        ZVector3 edge0 = collision->vP2 - collision->vP1;
        ZVector3 edge1 = collision->vP3 - collision->vP1;
        ZVector3 normal;
        vcross(normal.Get(), edge1.Get(), edge0.Get());
        // PC 0x4280A0 retains the reciprocal length at x87 precision until each component store.
        if (normal.x != 0.0f || normal.y != 0.0f || normal.z != 0.0f)
        {
            const double inverseLength = 1.0 / std::sqrt(
                static_cast<double>(normal.x) * normal.x +
                static_cast<double>(normal.y) * normal.y +
                static_cast<double>(normal.z) * normal.z);
            normal.x = static_cast<float>(normal.x * inverseLength);
            normal.y = static_cast<float>(normal.y * inverseLength);
            normal.z = static_cast<float>(normal.z * inverseLength);
        }
        ZASSERT(ZGeomBuffer::m_Instance != nullptr);
        ZGeomBuffer::m_Instance->GeomRefToBasePtr(collision->ColiRef)->GetRootVect(normal);
        const bool wall = std::fabs(normal.y) < 0.3f;
        const float wallUV[4]{0.0f, 0.5f, 0.0f, 0.0f};
        const float groundUV[4]{0.0f, 0.0f, 0.0f, 0.0f};
        const uint32_t mark = wall
            ? CreateMark(collision, sourcePrim, size * 0.6f, size * 1.5f, wallUV, 0.0f)
            : CreateMark(collision, sourcePrim, size * 0.75f, size * 0.75f, groundUV, 0.0f);
        if (!overrideVisibility && m_bMakeVisible && IsTimeForSeeableDecal())
            ZCheckVisible::m_pCheckVisible->AddSeeableDecalIfNecessary(
                collision, m_fFade, 2, m_fMinDistBetweenSeeables);
        if (m_lWriteCount != write)
            m_fSlideCount[m_pActivePrims[write]] = wall && slide ? 0.5f : 0.0f;

        // Native creation records the old write-slot's slide count even when the ring did not advance.
        auto& data = m_MarkData[mark];
        data.m_vStartPos = collision->lp;
        data.m_vDirAndLength = collision->ln;
        data.m_lSourcePrim = sourcePrim;
        data.m_fSize = size;
        data.m_fSlideCount = m_fSlideCount[m_pActivePrims[write]];
        data.m_bFadeDown = fadeDown;
        data.m_bSlide = slide;
        data.m_bOverrideVisibility = overrideVisibility;
        if (m_lWriteCount != write)
        {
            const uint32_t active = m_pActivePrims[write];
            m_fFadeDownSize[active] = fadeDown ? size : 0.0f;
            if (fadeDown)
                FadeMark(active, 0.0f);
        }
        return mark;
    }

    // PC 0x4F50F0.
    void ZBloodSplatters::FadeMark(uint32_t mark, float fade)
    {
        if (m_fFadeDownSize[mark] > 60.0f)
            fade = static_cast<float>((static_cast<double>(m_fFadeDownSize[mark]) - 60.0) *
                            static_cast<double>(0.025f) * 0.5 + fade);
        if (fade > 1.0f)
            fade = 1.0f;
        IDraw::Instance()->ModifyMark(m_pProjectMarksIds[mark], fade);
    }

    // PC 0x4F5A60.
    void ZBloodSplatters::RemoveMark(uint32_t mark)
    {
        ZProjectMarks::RemoveMark(mark);
        m_MarkData[mark].Clear();
    }

    namespace
    {
        // PC MarkCallBack 0x4F4D60 dispatches through the native callback slot 119.
        void SplatterMarkCallBack(ZDecalCallBack* decal, void* data, uint32_t mark)
        {
            static_cast<ZBloodSplatters*>(data)->CallBack(decal, mark);
        }
    }

    // PC 0x4F5270.
    void ZBloodSplatters::RunMark(int mark)
    {
        if (!g_pSysInterface->m_pEngineData->m_bPause && m_fSlideCount[mark] > 0.01f)
            IDraw::Instance()->SetMarkCallBack(
                m_pProjectMarksIds[mark], SplatterMarkCallBack, this, mark);
    }

    // PC 0x4F5160. Raw bytes scale odd UV components (V), not U as Hex-Rays suggests.
    void ZBloodSplatters::CallBack(ZDecalCallBack* decal, uint32_t mark)
    {
        for (uint32_t i = 0; i < decal->m_lNumEntries; ++i)
        {
            auto& entry = decal->m_pEntries[i];
            auto* mesh = entry.m_pEditableMesh;
            if (!mesh)
                continue;
            mesh->Lock(ZPrimAccess::LF_WRITEONLY);
            if (entry.m_pStoredUV)
            {
                const uint32_t count = mesh->GetNumVertices();
                const float previous = m_fSlideCount[mark];
                const double next = static_cast<double>(m_fSlideFactor) * previous;
                m_fSlideCount[mark] = static_cast<float>(next);
                const float ratio = static_cast<float>((next + 1.0) / (previous + 1.0));
                for (uint32_t vertex = 0; vertex < count; ++vertex)
                    entry.m_pStoredUV[2 * vertex + 1] *= ratio;
                mesh->SetTexCoords(0, count, entry.m_pStoredUV);
            }
            mesh->Unlock();
            entry.m_pBaseGeom->SetAttachUpdate();
            m_MarkData[mark].m_fSlideCount = m_fSlideCount[mark];
        }
    }

    // PC 0x4F6260: snapshot because recreation may choose different ring indices.
    void ZBloodSplatters::RestoreBloodSplatters()
    {
        SBloodSplatterData saved[MAX_NR_MARKS];
        for (uint32_t mark = 0; mark < MAX_NR_MARKS; ++mark)
        {
            saved[mark] = m_MarkData[mark];
            m_MarkData[mark].Clear();
        }
        for (const auto& data : saved)
        {
            if (data.m_fSize > 0.0f)
            {
                COLI collision;
                if (MakeBloodSplatterColiCheck(data.m_vStartPos, data.m_vDirAndLength, collision))
                {
                    const uint32_t mark = CreateBloodSplatter(&collision, data.m_lSourcePrim,
                        data.m_fSize, data.m_bFadeDown, data.m_bSlide, true);
                    if (mark < MAX_NR_MARKS)
                    {
                        m_fSlideCount[mark] = data.m_fSlideCount;
                        m_MarkData[mark].m_fSlideCount = data.m_fSlideCount;
                    }
                }
            }
        }
        EnableClassCall(16);
        // The project API discards EnableClassCall's native event return value.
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

    // PC 0x4F6BB0.
    void ZBloodSplatters::ClassFrameUpdate()
    {
        m_fSlideFactor = static_cast<float>(std::pow(0.9900000095367432,
            static_cast<double>(g_pSysInterface->DeltaFrameTime) * 60.0));
        UpdateActiveMarks();
        if (!m_bMarksRestored)
            RestoreBloodSplatters();
    }

    // PC 0x4F6BF0: anonymous records, two vector arrays then three scalars and three bools.
    void ZBloodSplatters::LoadSave(ISerializerStream& stream, bool saving)
    {
        ZGEOM::LoadSave(stream, saving);
        for (auto& data : m_MarkData)
        {
            const auto start = stream.GetToken("m_vStartPos");
            stream.BeginArray(start, 3);
            for (uint32_t axis = 0; axis < 3; ++axis)
                stream.Exchange(start, data.m_vStartPos.Get()[axis]);
            stream.EndArray();
            const auto direction = stream.GetToken("m_vDirAndLength");
            stream.BeginArray(direction, 3);
            for (uint32_t axis = 0; axis < 3; ++axis)
                stream.Exchange(direction, data.m_vDirAndLength.Get()[axis]);
            stream.EndArray();
            stream.Exchange("m_lSourcePrim", data.m_lSourcePrim);
            stream.Exchange("m_fSize", data.m_fSize);
            stream.Exchange("m_fSlideCount", data.m_fSlideCount);
            bool flag = data.m_bFadeDown;
            stream.Exchange("m_bFadeDown", flag);
            data.m_bFadeDown = flag;
            flag = data.m_bSlide;
            stream.Exchange("m_bSlide", flag);
            data.m_bSlide = flag;
            flag = data.m_bOverrideVisibility;
            stream.Exchange("m_bOverrideVisibility", flag);
            data.m_bOverrideVisibility = flag;
        }
        if (!saving)
            EnableClassCall(256);
    }

    namespace BloodSplatterProperties
    {
        static RTP::ZDataProperty<float> MinDistance{
            {nullptr, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodSplatters, m_fMinDistBetweenSeeables)};
        static RTP::ZDataProperty<float> TimeBetween{
            {MinDistance, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodSplatters, m_fTimeBetweenVisibleMarks)};
        static RTP::ZDataProperty<bool> MakeVisible{
            {TimeBetween, nullptr, 1}, &RTP::VirtualTables::Data_bool,
            CLASS_PROPERTY(ZBloodSplatters, m_bMakeVisible)};
        static RTP::ZDataProperty<uint32_t[32]> Prims{
            {MakeVisible, nullptr, 1}, &RTP::VirtualTables::Data_uint_32,
            CLASS_PROPERTY(ZBloodSplatters, m_PreCalcPrims)};
        static RTP::ZDataProperty<float> Remove{
            {Prims, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodSplatters, m_fRemove)};
        static RTP::ZDataProperty<float> Fade{
            {Remove, nullptr, 1}, &RTP::VirtualTables::Data_float,
            CLASS_PROPERTY(ZBloodSplatters, m_fFade)};
        static RTP::ZDataProperty<uint32_t> MaxMarks{
            {Fade, nullptr, 1}, &RTP::VirtualTables::Data_uint,
            CLASS_PROPERTY(ZBloodSplatters, m_lMaxNrMarks)};
    }

    STATIC_CLASS_VAR_IMPL(ZBloodSplatters, const char*, FactoryName, 0x76E2D8, "ZBloodSplatters");
    STATIC_CLASS_VAR_IMPL(ZBloodSplatters, RTP::ZPropertyInfo, Info, 0x809420,
        (RTP::ZPropertyInfo{BloodSplatterProperties::MaxMarks, &ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZBloodSplatters, 0x973370, 0x973374);
    REGISTER_GLACIER_GEOM_CLASS(ZBloodSplatters, ZSTDOBJ, 0x2000F1u, 0x973420);
}
