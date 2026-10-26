#include <Tests/EngineFixture.h>

#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Audio/ZSoundSplineFollow.h>
#include <Glacier/Audio/ZSoundSpline.h>
#include <Glacier/Geom/ZEditorSpline.h>
#include <Glacier/Geom/ZEngineGeomControl.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Runtime/ZGEOMCLASSINFO.h>
#include <Glacier/ZUniMemory.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(SPoint) == 12);
    static_assert(sizeof(SWayPoint) == 24);
    static_assert(sizeof(ZEditorSpline) == 0x20);
    static_assert(offsetof(ZEditorSpline, m_iNumPoints) == 0x10);
    static_assert(offsetof(ZEditorSpline, m_pPoints) == 0x14);
    static_assert(offsetof(ZEditorSpline, m_eSplineMode) == 0x18);
    static_assert(offsetof(ZEditorSpline, m_pTangents) == 0x1C);
    static_assert(smLines == 0 && smAuto == 1 && smManual == 2 && smAutoLooping == 3);

    SWayPoint WayPoint(float x, float y = 0, float z = 0,
        const char* name = "point", float facing = 0, float radius = 0)
    {
        SWayPoint point{};
        point.vPosition = ZVector3(x, y, z);
        point.fFacing = facing;
        point.fRadius = radius;
        point.szName = name;
        return point;
    }

    void ExpectVector(const ZVector3& actual, const ZVector3& expected, float tolerance = 0.00001f)
    {
        EXPECT_NEAR(actual.x, expected.x, tolerance);
        EXPECT_NEAR(actual.y, expected.y, tolerance);
        EXPECT_NEAR(actual.z, expected.z, tolerance);
    }

    // PC 0x522B60: three header words, 24-byte records, packed names, then
    // 2 * (count - 1) vectors in manual mode. Names need not align the vectors.
    template <size_t Count>
    void MakeRawData(ZRawData& raw, const SWayPoint (&points)[Count], ESplineMode mode,
        const ZVector3* tangents = nullptr)
    {
        uint32_t nameBytes = 0;
        for (const auto& point : points)
            nameBytes += static_cast<uint32_t>(std::strlen(point.szName) + 1);
        const uint32_t tangentBytes = mode == smManual ? 24u * (Count - 1u) : 0u;
        raw.SetSize(12u + sizeof(points) + nameBytes + tangentBytes);
        auto* bytes = static_cast<unsigned char*>(raw.m_Data);
        const uint32_t header[]{0x57505431u, static_cast<uint32_t>(Count), static_cast<uint32_t>(mode)};
        std::memcpy(bytes, header, sizeof(header));
        // The serialized pointer slots are deliberately not the packed-name addresses.
        std::memcpy(bytes + sizeof(header), points, sizeof(points));
        auto* names = bytes + sizeof(header) + sizeof(points);
        for (const auto& point : points)
        {
            const size_t length = std::strlen(point.szName) + 1;
            std::memcpy(names, point.szName, length);
            names += length;
        }
        if (tangentBytes)
            std::memcpy(names, tangents, tangentBytes);
    }

    template <size_t Count>
    void Load(ZEditorSpline& spline, const SWayPoint (&points)[Count], ESplineMode mode,
        const ZVector3* tangents = nullptr)
    {
        ZRawData raw;
        MakeRawData(raw, points, mode, tangents);
        spline.SetPointData(raw);
    }

    struct SoundSplineSampleAccess
    {
        using Method = void (ZSoundSpline::*)();
        friend Method SampleMethod(SoundSplineSampleAccess);
    };
    template <SoundSplineSampleAccess::Method Method>
    struct SoundSplineSampleMember
    {
        friend SoundSplineSampleAccess::Method SampleMethod(SoundSplineSampleAccess) { return Method; }
    };
    template struct SoundSplineSampleMember<&ZSoundSpline::SampleSplines>;

    class ZEditorSplineTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousChangeDetection = ZEngineGeomControl::GetInstance().GetChangeDetection();
            PreviousStatus = ZGEOM::m_PreferedStatus;
            EngineFixture::SetUp();
            ZEngineGeomControl::GetInstance().SetChangeDetection(false);
            ZGEOM::m_PreferedStatus = ZGEOM::STATUS_OK;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 2048, 8192);
        }

        void TearDown() override
        {
            if (FollowEvent)
            {
                FollowEvent->m_pBaseGeom = nullptr;
                FollowEvent->Delete();
            }
            auto* memory = Buffer().m_BaseGeomMemoryManager;
            while (memory->Count())
            {
                auto* spline = static_cast<ZEditorSpline*>((*memory->Begin())->GetGeom());
                auto* tangents = spline->m_pTangents;
                spline->Delete();
                // PC 0x522A60 deliberately leaks this external allocation. Release it
                // only after the native geometry/event destruction path has finished.
                ZUniMemory::Free(tangents);
            }
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEngineGeomControl::GetInstance().SetChangeDetection(PreviousChangeDetection);
            ZGEOM::m_PreferedStatus = PreviousStatus;
        }

        ZGeomBuffer& Buffer() { return *EngineData().m_pGeomBuffer; }

        ZEditorSpline* Create()
        {
            auto* base = Buffer().AllocGeom("editor spline test", ZEditorSpline::m_TypeId, nullptr);
            if (!base)
                return nullptr;
            auto* spline = static_cast<ZEditorSpline*>(base->GetGeom());
            // Native construction does not initialize this authored field.
            spline->m_eSplineMode = smLines;
            return spline;
        }

        ZEditorSpline* CreateLinearManual()
        {
            auto* spline = Create();
            if (spline)
            {
                const SWayPoint points[]{WayPoint(0), WayPoint(10), WayPoint(30)};
                const ZVector3 tangents[]{{10, 0, 0}, {-10, 0, 0}, {20, 0, 0}, {-20, 0, 0}};
                Load(*spline, points, smManual, tangents);
            }
            return spline;
        }

        ZSoundSplineFollow* CreateFollower(const char* alias = "SoundSplineFollow")
        {
            FollowEvent = dynamic_cast<ZSoundSplineFollow*>(ZBaseConRout::GetFactory().Create(alias));
            return FollowEvent;
        }

    private:
        ZSoundSplineFollow* FollowEvent = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousChangeDetection = false;
        ZGEOM::EStatus PreviousStatus{};
    };

    TEST_F(ZEditorSplineTest, SoundSplineSamplesAfterHalfStepAndTransformsToRoot)
    {
        auto* spline = Create();
        ASSERT_NE(spline, nullptr);
        const SWayPoint points[]{WayPoint(0), WayPoint(300)};
        Load(*spline, points, smLines);
        spline->BaseGeom()->m_mMat.Reset();
        spline->BaseGeom()->m_vPos = {10.0f, 20.0f, 30.0f};
        auto* event = dynamic_cast<ZSoundSpline*>(ZBaseConRout::GetFactory().Create("SoundSpline"));
        ASSERT_NE(event, nullptr);
        event->m_fSampleSpacing = 1.0f;
        event->m_Splines.Add(spline->GetRef());
        (event->*SampleMethod(SoundSplineSampleAccess{}))();
        EXPECT_EQ(event->m_lSampleCount, 3u);
        if (event->m_lSampleCount == 3 && event->m_pSamples)
        {
            // Arc-length inversion is approximate even for a linear segment.
            SSplineMover mover;
            spline->ResetMover(&mover);
            spline->MoveForward(&mover, 50.0f);
            for (unsigned i = 0; i < 3; ++i)
            {
                EXPECT_GT(spline->MoveForward(&mover, 100.0f), 0.0f);
                ZVector3 position;
                spline->GetPos(&mover, position);
                spline->GetRootPoint(position);
                ExpectVector(event->m_pSamples[i], position);
            }
            ExpectVector(event->m_pSamples[2], {310.0f, 20.0f, 30.0f}, 0.1f);
        }
        event->Delete();
    }

    TEST_F(ZEditorSplineTest, SoundSplineFollowFactoryAndSchemaMatchPc)
    {
        const auto* full = ZBaseConRout::GetFactory().Find("ZSNDOBJ_SoundSplineFollow");
        ASSERT_NE(full, nullptr);
        EXPECT_EQ(full->Size(), 152u);
        EXPECT_EQ(full->RoutCases(), 16u);
        EXPECT_EQ(full->m_lPrio, 0);
        EXPECT_STREQ(full->m_szGeomName, "ZSNDOBJ");
        auto* event = CreateFollower();
        ASSERT_NE(event, nullptr);
        EXPECT_EQ(sizeof(*event), 0x98u);
        EXPECT_STREQ(event->EventName(), "SoundSplineFollow");
        EXPECT_FLOAT_EQ(event->m_Mover.Curve.m_fLen, -1.0f);
        const auto& info = event->GetProperties();
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        const uintptr_t offsets[]{0x84, 0x88, 0x8C, 0x90, 0x94};
        const void* tables[]{&RTP::VirtualTables::Data_ZGEOMREF, &RTP::VirtualTables::Enum,
            &RTP::VirtualTables::Data_float, &RTP::VirtualTables::Data_int, &RTP::VirtualTables::Data_bool};
        auto* node = info.First;
        for (unsigned i = 0; i < 5; ++i)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 3u);
            const auto* property = reinterpret_cast<RTP::ZDataProperty<uint8_t>*>(node);
            EXPECT_EQ(static_cast<const void*>(property->m_VirtualTable), tables[i]);
            const auto* field = reinterpret_cast<const uint8_t*>(static_cast<ZSerializableBase*>(event))
                + reinterpret_cast<uintptr_t>(property->m_Offset);
            EXPECT_EQ(field, reinterpret_cast<const uint8_t*>(event) + offsets[i]);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(ZEditorSplineTest, SoundSplineFollowSamplesAndMovesRealSplineButPingpongIsInert)
    {
        auto* spline = Create();
        auto* host = Create();
        ASSERT_NE(spline, nullptr);
        ASSERT_NE(host, nullptr);
        const SWayPoint points[]{WayPoint(0), WayPoint(500)};
        Load(*spline, points, smLines);
        spline->BaseGeom()->m_mMat.Reset();
        spline->BaseGeom()->m_vPos = {};
        host->BaseGeom()->m_mMat.Reset();
        host->BaseGeom()->m_vPos = {};
        auto* event = CreateFollower("ZSNDOBJ_SoundSplineFollow");
        ASSERT_NE(event, nullptr);
        event->m_pBaseGeom = host;
        event->m_rSpline = spline->GetRef();
        event->m_eType = ZSoundSplineFollow::LOOPING;
        event->m_fSpeed = -1.0f;
        event->m_iPositions = 4;
        event->m_bWhilePlaying = false;
        event->PostInit();
        EXPECT_EQ(event->m_lLengthSteps, 5u);
        EXPECT_FLOAT_EQ(event->m_fPositionSpacing, 125.0f);
        EXPECT_FLOAT_EQ(event->m_fSpeed, 1.0f);
        EXPECT_TRUE(event->m_bRandomizePosition);
        g_pSysInterface = &SysInterface();
        SysInterface().DeltaFrameTime = 0.1f;
        event->FrameUpdate();
        ZVector3 position;
        host->ZGEOM::GetPos(position);
        // The native mover uses approximate inverse arc-length evaluation.
        EXPECT_NEAR(position.x, 10.0f, 0.05f);
        event->m_eType = ZSoundSplineFollow::PINGPONG;
        event->FrameUpdate();
        ZVector3 after;
        host->ZGEOM::GetPos(after);
        ExpectVector(after, position);
    }

    void ExpectMoverState(const SSplineMover& mover, const SSplineMover& expected)
    {
        EXPECT_FLOAT_EQ(mover.t, expected.t);
        EXPECT_FLOAT_EQ(mover.fDone, expected.fDone);
        EXPECT_FLOAT_EQ(mover.fLen, expected.fLen);
        EXPECT_EQ(mover.iCurv, expected.iCurv);
        ExpectVector(mover.Curve.m_vA, expected.Curve.m_vA);
        ExpectVector(mover.Curve.m_vB, expected.Curve.m_vB);
        ExpectVector(mover.Curve.m_vC, expected.Curve.m_vC);
        ExpectVector(mover.Curve.m_vD, expected.Curve.m_vD);
        EXPECT_FLOAT_EQ(mover.Curve.m_fLen, expected.Curve.m_fLen);
    }

    // Independent Simpson integration for the authored Hermite curve used below:
    // x(t) = -14t^3 + 22t^2, y(t) = 24t^3 - 48t^2 + 24t.
    double CurvedArcLength(double t)
    {
        constexpr int Steps = 2048;
        const double h = t / Steps;
        double sum = 0;
        for (int i = 0; i <= Steps; ++i)
        {
            const double u = i * h;
            const double dx = -42 * u * u + 44 * u;
            const double dy = 72 * u * u - 96 * u + 24;
            const int weight = i == 0 || i == Steps ? 1 : (i % 2 ? 4 : 2);
            sum += weight * std::sqrt(dx * dx + dy * dy);
        }
        return sum * h / 3;
    }
}

TEST_F(ZEditorSplineTest, RegistrationAndIdentityMatchPc)
{
    auto* registration = ZGEOM::GetFactory().Find(0x2000CFu);
    ASSERT_NE(registration, nullptr);
    EXPECT_EQ(ZEditorSpline::m_TypeId, 0x2000CFu);
    EXPECT_STREQ(ZEditorSpline::FactoryName, "ZEditorSpline");
    EXPECT_STREQ(registration->m_szClassInfoName, "ZEditorSpline");
    EXPECT_STREQ(registration->ParentClass(), "ZSTDOBJ");
    EXPECT_EQ(registration->m_lSize, 0x20u);
    EXPECT_EQ(registration->m_lType, 0x2000CFu);
    EXPECT_EQ(registration, ZEditorSpline::m_OldClassInfo);
    EXPECT_TRUE(registration->IsDerivedFrom(ZSTDOBJ::m_OldClassInfo));

    auto* spline = Create();
    ASSERT_NE(spline, nullptr);
    EXPECT_EQ(spline->GetOldClassInfo(), registration);
    EXPECT_EQ(spline->GetObjectId(), ZEditorSpline::m_Id);
    EXPECT_EQ(ZEditorSpline::GetClassId(), ZEditorSpline::m_Id);
    uint32_t id = 0, mask = 0;
    spline->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, ZEditorSpline::m_Id);
    EXPECT_EQ(mask, ZEditorSpline::m_Mask);
    EXPECT_EQ(id & ZSTDOBJ::m_Mask, ZSTDOBJ::m_Id);
    EXPECT_EQ(&spline->GetProperties(), &ZEditorSpline::Info);
    EXPECT_EQ(spline->m_iNumPoints, 0u);
    EXPECT_EQ(spline->m_pPoints, nullptr);
    EXPECT_EQ(spline->m_pTangents, nullptr);
    EXPECT_EQ(spline->GetPointPtr(0), nullptr);
}

TEST_F(ZEditorSplineTest, ConstructorPreservesPoisonedModeBytes)
{
    auto* base = znew_placement(Buffer().AllocBaseGeom());
    ASSERT_NE(base, nullptr);
    alignas(ZEditorSpline) unsigned char storage[sizeof(ZEditorSpline)];
    std::memset(storage, 0xA5, sizeof(storage));
    auto* spline = znew_placement(reinterpret_cast<ZEditorSpline*>(storage), "poison spline", base);
    uint32_t modeBytes = 0;
    std::memcpy(&modeBytes, storage + 0x18, sizeof(modeBytes));
    EXPECT_EQ(modeBytes, 0xA5A5A5A5u);
    EXPECT_EQ(spline->m_iNumPoints, 0u);
    EXPECT_EQ(spline->m_pPoints, nullptr);
    EXPECT_EQ(spline->m_pTangents, nullptr);
    // Never evaluate the uninitialized enum; explicit destruction also returns its base.
    spline->~ZEditorSpline();
}

TEST_F(ZEditorSplineTest, RtpHasAnonymousRawAndDebugNodesAndDebugAccessorsAreNoOps)
{
    EXPECT_EQ(ZEditorSpline::Info.Super, &ZSTDOBJ::Info);
    EXPECT_EQ(ZEditorSpline::Info.Name, nullptr);
    const auto* raw = reinterpret_cast<const RTP::ZVirtualProperty<ZRawData>*>(ZEditorSpline::Info.First);
    ASSERT_NE(raw, nullptr);
    EXPECT_EQ(raw->m_Node.m_Name, nullptr);
    EXPECT_EQ(raw->m_Node.m_Filter, 5u);
    EXPECT_EQ(raw->m_VirtualTable, &RTP::VirtualTables::Virtual_ZRawData);
    EXPECT_NE(raw->m_Get.__pfn, nullptr);
    EXPECT_NE(raw->m_Set.__pfn, nullptr);
    const auto* debug = reinterpret_cast<const RTP::ZVirtualProperty<ZGEOMREF>*>(raw->m_Node.m_Next);
    ASSERT_NE(debug, nullptr);
    EXPECT_EQ(debug->m_Node.m_Name, nullptr);
    EXPECT_EQ(debug->m_Node.m_Filter, 1u);
    EXPECT_EQ(debug->m_VirtualTable, &RTP::VirtualTables::Virtual_ZGEOMREF);
    EXPECT_NE(debug->m_Get.__pfn, nullptr);
    EXPECT_NE(debug->m_Set.__pfn, nullptr);
    EXPECT_EQ(debug->m_Node.m_Next, nullptr);
    auto* spline = Create();
    ASSERT_NE(spline, nullptr);
    ZGEOMREF output{0x12345678u};
    spline->SetDebugObject(ZGEOMREF{0x87654321u});
    spline->GetDebugObject(output);
    EXPECT_EQ(output.m_Value, 0x12345678u);
    EXPECT_EQ(spline->GetNumPoints(), 0u);
}

TEST_F(ZEditorSplineTest, AnonymousRawPropertySetterPmfLoadsManualData)
{
    auto* spline = Create();
    ASSERT_NE(spline, nullptr);
    const auto* property = reinterpret_cast<const RTP::ZVirtualProperty<ZRawData>*>(
        spline->GetProperties().First);
    ASSERT_NE(property, nullptr);
    EXPECT_EQ(property->m_Node.m_Name, nullptr);
    EXPECT_EQ(property->m_Node.m_Filter, 5u);
    ASSERT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_ZRawData);
    ASSERT_NE(property->m_Set.__pfn, nullptr);

    // Match LoadVirtualProperty's adjustment from the serializable subobject,
    // then invoke the registered PMF rather than calling SetPointData directly.
    auto* serializable = static_cast<ZSerializableBase*>(spline);
    auto* receiver = reinterpret_cast<ZSerializableBase*>(
        reinterpret_cast<unsigned char*>(serializable) + property->m_Set.__delta);
    ASSERT_EQ(static_cast<void*>(receiver), static_cast<void*>(spline));
    const SWayPoint points[]{WayPoint(1, 2, 3, "start", -1.5f, 2.5f),
        WayPoint(8, 9, 10, "finish", 3.5f, 4.5f)};
    const ZVector3 tangents[]{{5, 6, 7}, {-8, -9, -10}};
    ZRawData raw;
    MakeRawData(raw, points, smManual, tangents);
    (receiver->*(property->m_Set.__pfn))(raw);

    EXPECT_EQ(spline->GetSplineMode(), smManual);
    EXPECT_EQ(spline->m_iNumPoints, 2u);
    ASSERT_NE(spline->m_pPoints, nullptr);
    ASSERT_NE(spline->m_pTangents, nullptr);
    EXPECT_NE(static_cast<void*>(spline->m_pPoints), raw.m_Data);
    const char* name = reinterpret_cast<const char*>(spline->m_pPoints + 2);
    for (int i = 0; i < 2; ++i)
    {
        ExpectVector(spline->m_pPoints[i].vPosition, points[i].vPosition);
        EXPECT_FLOAT_EQ(spline->m_pPoints[i].fFacing, points[i].fFacing);
        EXPECT_FLOAT_EQ(spline->m_pPoints[i].fRadius, points[i].fRadius);
        EXPECT_EQ(spline->m_pPoints[i].szName, name);
        EXPECT_STREQ(spline->m_pPoints[i].szName, points[i].szName);
        ExpectVector(spline->m_pTangents[i], tangents[i]);
        name += std::strlen(points[i].szName) + 1;
    }
    auto* loadedPoints = spline->m_pPoints;
    auto* loadedTangents = spline->m_pTangents;
    raw.SetSize(0);
    (receiver->*(property->m_Set.__pfn))(raw);
    EXPECT_EQ(spline->m_pPoints, loadedPoints);
    EXPECT_EQ(spline->m_pTangents, loadedTangents);
    EXPECT_EQ(spline->m_iNumPoints, 2u);
    EXPECT_EQ(spline->GetSplineMode(), smManual);
    EXPECT_STREQ(spline->m_pPoints[1].szName, "finish");
    ExpectVector(spline->m_pTangents[1], tangents[1]);
}

TEST_F(ZEditorSplineTest, PointDataGetterAssertsWithoutChangingOutputDirectlyOrThroughRtpPmf)
{
    auto* spline = CreateLinearManual();
    ASSERT_NE(spline, nullptr);
    const auto* property = reinterpret_cast<const RTP::ZVirtualProperty<ZRawData>*>(
        spline->GetProperties().First);
    ASSERT_NE(property, nullptr);
    EXPECT_EQ(property->m_Node.m_Name, nullptr);
    ASSERT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_ZRawData);
    ASSERT_NE(property->m_Get.__pfn, nullptr);
    auto* serializable = static_cast<ZSerializableBase*>(spline);
    auto* receiver = reinterpret_cast<ZSerializableBase*>(
        reinterpret_cast<unsigned char*>(serializable) + property->m_Get.__delta);
    ASSERT_EQ(static_cast<void*>(receiver), static_cast<void*>(spline));

    ZRawData output;
    output.SetSize(16);
    auto* originalData = output.m_Data;
    std::memset(output.m_Data, 0xA5, output.m_Size);
    auto* points = spline->m_pPoints;
    auto* tangents = spline->m_pTangents;
    const auto expectUnchanged = [&]
    {
        ASSERT_EQ(output.m_Data, originalData);
        ASSERT_EQ(output.m_Size, 16u);
        const auto* bytes = static_cast<const unsigned char*>(output.m_Data);
        for (uint32_t i = 0; i < output.m_Size; ++i)
            EXPECT_EQ(bytes[i], 0xA5u) << "output byte " << i;
        EXPECT_EQ(spline->m_pPoints, points);
        EXPECT_EQ(spline->m_pTangents, tangents);
        EXPECT_EQ(spline->m_iNumPoints, 3u);
        EXPECT_EQ(spline->GetSplineMode(), smManual);
    };
    EXPECT_THROW(spline->GetPointData(output), std::runtime_error);
    expectUnchanged();
    EXPECT_THROW((receiver->*(property->m_Get.__pfn))(output), std::runtime_error);
    expectUnchanged();
}

TEST_F(ZEditorSplineTest, RawLoaderCopiesRecordsRebasesPackedNamesAndLoadsEveryMode)
{
    const SWayPoint points[]{WayPoint(1, 2, 3, "a", -1.25f, 2.5f),
        WayPoint(-4, 5, -6, "second", 0.75f, 9), WayPoint(7, -8, 9, "end", 3, 4)};
    const ZVector3 tangents[]{{1, 2, 3}, {4, -5, 6}, {-7, 8, 9}, {10, 11, -12}};
    for (ESplineMode mode : {smLines, smAuto, smManual, smAutoLooping})
    {
        SCOPED_TRACE(static_cast<uint32_t>(mode));
        auto* spline = Create();
        ASSERT_NE(spline, nullptr);
        ZRawData raw;
        MakeRawData(raw, points, mode, tangents);
        spline->SetPointData(raw);
        ASSERT_NE(spline->m_pPoints, nullptr);
        EXPECT_NE(static_cast<void*>(spline->m_pPoints), raw.m_Data);
        EXPECT_EQ(spline->m_iNumPoints, 3u);
        EXPECT_EQ(spline->GetSplineMode(), mode);
        EXPECT_EQ(spline->GetNumPoints(), mode == smAutoLooping ? 4u : 3u);
        const char* expectedName = reinterpret_cast<const char*>(spline->m_pPoints + 3);
        for (int i = 0; i < 3; ++i)
        {
            const auto& actual = spline->m_pPoints[i];
            ExpectVector(actual.vPosition, points[i].vPosition);
            EXPECT_FLOAT_EQ(actual.fFacing, points[i].fFacing);
            EXPECT_FLOAT_EQ(actual.fRadius, points[i].fRadius);
            EXPECT_EQ(actual.szName, expectedName);
            EXPECT_NE(actual.szName, points[i].szName);
            EXPECT_STREQ(actual.szName, points[i].szName);
            expectedName += std::strlen(points[i].szName) + 1;
        }
        if (mode == smManual)
        {
            ASSERT_NE(spline->m_pTangents, nullptr);
            EXPECT_NE(static_cast<const void*>(spline->m_pTangents), static_cast<const void*>(expectedName));
            for (int i = 0; i < 4; ++i)
                ExpectVector(spline->m_pTangents[i], tangents[i]);
        }
        else
            EXPECT_EQ(spline->m_pTangents, nullptr);
        // Simulate the serializer releasing its temporary raw storage.
        raw.SetSize(0);
        EXPECT_STREQ(spline->m_pPoints[1].szName, "second");
        ExpectVector(spline->m_pPoints[2].vPosition, ZVector3(7, -8, 9));
    }
}

TEST_F(ZEditorSplineTest, EmptyRawDataLeavesExistingManualDataUntouched)
{
    auto* spline = CreateLinearManual();
    ASSERT_NE(spline, nullptr);
    auto* points = spline->m_pPoints;
    auto* tangents = spline->m_pTangents;
    const char* name = points[0].szName;
    ZRawData empty;
    spline->SetPointData(empty);
    EXPECT_EQ(spline->m_iNumPoints, 3u);
    EXPECT_EQ(spline->GetSplineMode(), smManual);
    EXPECT_EQ(spline->m_pPoints, points);
    EXPECT_EQ(spline->m_pTangents, tangents);
    EXPECT_EQ(points[0].szName, name);
    ExpectVector(tangents[3], ZVector3(-20, 0, 0));
}

TEST_F(ZEditorSplineTest, CopyDataDuplicatesRecordsAndManualTangentsButNotNames)
{
    for (ESplineMode mode : {smAuto, smManual})
    {
        SCOPED_TRACE(static_cast<uint32_t>(mode));
        auto* source = Create();
        auto* copy = Create();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(copy, nullptr);
        const SWayPoint points[]{WayPoint(1, 2, 3, "source", 1.5f, 2.5f),
            WayPoint(4, 5, 6, "destination", -3.5f, 4.5f)};
        const ZVector3 tangents[]{{3, 6, 9}, {-12, -15, -18}};
        Load(*source, points, mode, tangents);
        copy->CopyData(source);
        EXPECT_EQ(copy->m_iNumPoints, 2u);
        EXPECT_EQ(copy->GetSplineMode(), mode);
        ASSERT_NE(copy->m_pPoints, nullptr);
        EXPECT_NE(copy->m_pPoints, source->m_pPoints);
        for (int i = 0; i < 2; ++i)
        {
            ExpectVector(copy->m_pPoints[i].vPosition, points[i].vPosition);
            EXPECT_FLOAT_EQ(copy->m_pPoints[i].fFacing, points[i].fFacing);
            EXPECT_FLOAT_EQ(copy->m_pPoints[i].fRadius, points[i].fRadius);
            EXPECT_EQ(copy->m_pPoints[i].szName, source->m_pPoints[i].szName);
        }
        source->m_pPoints[0].vPosition.x = 99;
        source->m_pPoints[0].fFacing = 100;
        EXPECT_FLOAT_EQ(copy->m_pPoints[0].vPosition.x, 1);
        EXPECT_FLOAT_EQ(copy->m_pPoints[0].fFacing, 1.5f);
        // The source stays alive: copied name pointers do not own their storage.
        auto* sourceName = const_cast<char*>(source->m_pPoints[0].szName);
        sourceName[0] = 'S';
        EXPECT_STREQ(copy->m_pPoints[0].szName, "Source");
        if (mode == smManual)
        {
            ASSERT_NE(copy->m_pTangents, nullptr);
            EXPECT_NE(copy->m_pTangents, source->m_pTangents);
            ExpectVector(copy->m_pTangents[0], tangents[0]);
            ExpectVector(copy->m_pTangents[1], tangents[1]);
            source->m_pTangents[0].x = 99;
            EXPECT_FLOAT_EQ(copy->m_pTangents[0].x, 3);
        }
        else
            EXPECT_EQ(copy->m_pTangents, nullptr);
    }
}

TEST_F(ZEditorSplineTest, LinesHaveZeroTangentsButUseSmoothstepHermiteParameterization)
{
    auto* spline = Create();
    ASSERT_NE(spline, nullptr);
    const SWayPoint points[]{WayPoint(2, 3, 4), WayPoint(10, 7, 6)};
    Load(*spline, points, smLines);
    for (int point = 0; point < 2; ++point)
        for (int selector = 0; selector < 2; ++selector)
        {
            ZVector3 tangent(99, 98, 97);
            spline->GetTangent(&tangent, point, selector);
            ExpectVector(tangent, ZVector3(0, 0, 0));
        }
    ParametricCurve curve;
    spline->GetCurve(&curve, 0);
    ExpectVector(curve.m_vA, ZVector3(-16, -8, -4));
    ExpectVector(curve.m_vB, ZVector3(24, 12, 6));
    ExpectVector(curve.m_vC, ZVector3(0, 0, 0));
    ExpectVector(curve.m_vD, ZVector3(2, 3, 4));
    SSplineMover mover{};
    spline->ResetMover(&mover);
    mover.t = 0.25f;
    ZVector3 position, velocity;
    spline->GetPos(&mover, position);
    spline->GetSpeed(&mover, velocity);
    ExpectVector(position, ZVector3(3.25f, 3.625f, 4.3125f));
    ExpectVector(velocity, ZVector3(9, 4.5f, 2.25f));
}

TEST_F(ZEditorSplineTest, AutoEndpointsPreserveUnusedIncomingAndHalfScaleUsedTangents)
{
    auto* spline = Create();
    ASSERT_NE(spline, nullptr);
    const SWayPoint points[]{WayPoint(1, 2, 3), WayPoint(5, 8, 11)};
    Load(*spline, points, smAuto);
    ZVector3 tangent(17, 19, 23);
    spline->GetTangent(&tangent, 0, 0);
    ExpectVector(tangent, ZVector3(17, 19, 23)); // PC 0x522950 writes only outgoing here.
    spline->GetTangent(&tangent, 0, 1);
    ExpectVector(tangent, ZVector3(2, 3, 4));
    spline->GetTangent(&tangent, 1, 0);
    ExpectVector(tangent, ZVector3(-2, -3, -4));
    spline->GetTangent(&tangent, 1, 1);
    ExpectVector(tangent, ZVector3(0, 0, 0));
    ParametricCurve curve;
    spline->GetCurve(&curve, 0);
    ExpectVector(curve.m_vC, ZVector3(2, 3, 4));
    ZVector3 endVelocity;
    curve.GetSplineVelocity(reinterpret_cast<float(*)[3]>(endVelocity.Get()), 1);
    ExpectVector(endVelocity, ZVector3(2, 3, 4));
}

TEST_F(ZEditorSplineTest, AutoInteriorBisectsUnitDirectionsAndRetainsUnequalEdgeLengths)
{
    auto* spline = Create();
    ASSERT_NE(spline, nullptr);
    const SWayPoint points[]{WayPoint(0), WayPoint(4), WayPoint(4, 0, 8)};
    Load(*spline, points, smAuto);
    const float unit = 1.0f / std::sqrt(2.0f);
    ZVector3 tangent;
    spline->GetTangent(&tangent, 1, 0);
    ExpectVector(tangent, ZVector3(-4 * unit, 0, -4 * unit));
    spline->GetTangent(&tangent, 1, 1);
    ExpectVector(tangent, ZVector3(8 * unit, 0, 8 * unit));
}

TEST_F(ZEditorSplineTest, LoopAddsOnlyAClosingAliasAndMatchesSeamTangents)
{
    auto* spline = Create();
    ASSERT_NE(spline, nullptr);
    const SWayPoint points[]{WayPoint(0), WayPoint(4), WayPoint(0, 3)};
    Load(*spline, points, smAutoLooping);
    EXPECT_EQ(spline->m_iNumPoints, 3u);
    EXPECT_EQ(spline->GetNumPoints(), 4u);
    const ZEditorSpline& constant = *spline;
    for (int i = 0; i < 3; ++i)
    {
        EXPECT_EQ(spline->GetPointPtr(i), static_cast<SPoint*>(spline->m_pPoints + i));
        EXPECT_EQ(constant.GetPointPtr(i), spline->GetPointPtr(i));
        EXPECT_EQ(spline->GetPointIndex(spline->GetPointPtr(i)), i);
    }
    EXPECT_EQ(spline->GetPointPtr(3), spline->GetPointPtr(0));
    EXPECT_EQ(constant.GetPointPtr(3), constant.GetPointPtr(0));
    EXPECT_EQ(spline->GetPointIndex(spline->GetPointPtr(3)), 0);
    // Native validates the quotient, not record alignment (PC 0x522B10).
    const auto* interior = reinterpret_cast<const SPoint*>(
        reinterpret_cast<const unsigned char*>(spline->m_pPoints + 1) + 4);
    EXPECT_EQ(spline->GetPointIndex(interior), 1);
    const float unit = 1.0f / std::sqrt(2.0f);
    for (int selector = 0; selector < 2; ++selector)
    {
        ZVector3 first, closing;
        spline->GetTangent(&first, 0, selector);
        spline->GetTangent(&closing, 3, selector);
        ExpectVector(first, selector ? ZVector3(4 * unit, -4 * unit, 0)
                                    : ZVector3(-3 * unit, 3 * unit, 0));
        ExpectVector(closing, first);
    }
    SSplineMover mover{};
    spline->MoveToPoint(&mover, 2);
    ZVector3 position;
    spline->GetPos(&mover, position);
    ExpectVector(position, ZVector3(0, 3, 0));
    mover.t = 1;
    spline->GetPos(&mover, position);
    ExpectVector(position, ZVector3(0, 0, 0));
}

TEST_F(ZEditorSplineTest, ManualSelectorsAddressOutgoingIncomingPairsAndNegateIncomingForCurve)
{
    auto* spline = Create();
    ASSERT_NE(spline, nullptr);
    const SWayPoint points[]{WayPoint(1, 2, 3), WayPoint(5, 6, 7), WayPoint(9, 10, 11)};
    const ZVector3 tangents[]{{2, 3, 4}, {-5, -6, -7}, {8, 9, 10}, {-11, -12, -13}};
    Load(*spline, points, smManual, tangents);
    ZVector3 tangent(17, 19, 23);
    spline->GetTangent(&tangent, 0, 0);
    ExpectVector(tangent, ZVector3(17, 19, 23));
    for (int segment = 0; segment < 2; ++segment)
    {
        spline->GetTangent(&tangent, segment, 1);
        ExpectVector(tangent, tangents[2 * segment]);
        spline->GetTangent(&tangent, segment + 1, 0);
        ExpectVector(tangent, tangents[2 * segment + 1]);
        SSplineMover mover{};
        spline->MoveToPoint(&mover, segment);
        ZVector3 velocity;
        spline->GetSpeed(&mover, velocity);
        ExpectVector(velocity, tangents[2 * segment]);
        mover.t = 1;
        spline->GetSpeed(&mover, velocity);
        ExpectVector(velocity, -1.0f * tangents[2 * segment + 1]);
    }
    spline->GetTangent(&tangent, 2, 1);
    ExpectVector(tangent, ZVector3(0, 0, 0));
}

TEST_F(ZEditorSplineTest, AutoHandlesCoincidentReversingAndTinyNonzeroEdges)
{
    const SWayPoint cases[][3]{
        {WayPoint(0), WayPoint(0), WayPoint(4)},
        {WayPoint(0), WayPoint(4), WayPoint(0)},
        {WayPoint(0), WayPoint(0.000001f), WayPoint(0.000003f)}};
    const ZVector3 incoming[]{{0, 0, 0}, {0, 0, 0}, {-0.000001f, 0, 0}};
    const ZVector3 outgoing[]{{4, 0, 0}, {0, 0, 0}, {0.000002f, 0, 0}};
    for (int i = 0; i < 3; ++i)
    {
        SCOPED_TRACE(i);
        auto* spline = Create();
        ASSERT_NE(spline, nullptr);
        Load(*spline, cases[i], smAuto);
        ZVector3 tangent;
        spline->GetTangent(&tangent, 1, 0);
        ExpectVector(tangent, incoming[i], 0.000000001f);
        spline->GetTangent(&tangent, 1, 1);
        ExpectVector(tangent, outgoing[i], 0.000000001f);
    }
}

TEST_F(ZEditorSplineTest, ResetAndMoveToPointClearProgressAndReplaceCurve)
{
    auto* spline = CreateLinearManual();
    ASSERT_NE(spline, nullptr);
    SSplineMover mover{};
    mover.t = 0.7f;
    mover.fDone = 0.6f;
    mover.fLen = 12;
    mover.iCurv = -7;
    spline->MoveToPoint(&mover, 1);
    EXPECT_FLOAT_EQ(mover.t, 0);
    EXPECT_FLOAT_EQ(mover.fDone, 0);
    EXPECT_FLOAT_EQ(mover.fLen, 0);
    EXPECT_EQ(mover.iCurv, 1);
    EXPECT_NEAR(mover.Curve.m_fLen, 20, 0.00001f);
    ZVector3 position, velocity;
    spline->GetPos(&mover, position);
    spline->GetSpeed(&mover, velocity);
    ExpectVector(position, ZVector3(10, 0, 0));
    ExpectVector(velocity, ZVector3(20, 0, 0));
    mover.t = 0.25f;
    spline->GetPos(&mover, position);
    ExpectVector(position, ZVector3(15, 0, 0));
    spline->ResetMover(&mover);
    EXPECT_EQ(mover.iCurv, 0);
    EXPECT_FLOAT_EQ(mover.t, 0);
    EXPECT_FLOAT_EQ(mover.fDone, 0);
    EXPECT_FLOAT_EQ(mover.fLen, 0);
    spline->GetPos(&mover, position);
    spline->GetSpeed(&mover, velocity);
    ExpectVector(position, ZVector3(0, 0, 0));
    ExpectVector(velocity, ZVector3(10, 0, 0));
}

TEST_F(ZEditorSplineTest, SignedMovementReturnsPositiveDistanceAndUpdatesIndependentProgressFields)
{
    auto* spline = CreateLinearManual();
    ASSERT_NE(spline, nullptr);
    SSplineMover mover{};
    spline->ResetMover(&mover);
    EXPECT_NEAR(spline->MoveForward(&mover, 4), 4, 0.00001f);
    EXPECT_NEAR(mover.t, 0.4f, 0.00001f);
    EXPECT_NEAR(mover.fDone, 0.4f, 0.00001f);
    EXPECT_NEAR(mover.fLen, 4, 0.00001f);
    EXPECT_NEAR(spline->MoveForward(&mover, -1), 1, 0.00001f);
    EXPECT_EQ(mover.iCurv, 0);
    EXPECT_NEAR(mover.t, 0.3f, 0.00001f);
    EXPECT_NEAR(mover.fDone, 0.3f, 0.00001f);
    EXPECT_NEAR(mover.fLen, 3, 0.00001f);
    ZVector3 position;
    spline->GetPos(&mover, position);
    ExpectVector(position, ZVector3(3, 0, 0));
}

TEST_F(ZEditorSplineTest, ZeroAndStrictFractionThresholdLeaveMoverUntouchedInBothDirections)
{
    auto* spline = CreateLinearManual();
    ASSERT_NE(spline, nullptr);
    SSplineMover mover{};
    spline->ResetMover(&mover);
    mover.t = mover.fDone = 0.5f;
    mover.fLen = 5;
    const SSplineMover original = mover;
    constexpr float epsilon = 1.0f / 8192.0f;
    const float threshold = mover.Curve.m_fLen * epsilon;
    for (float distance : {0.0f, -0.0f, threshold * 0.5f, threshold, -threshold * 0.5f, -threshold})
    {
        EXPECT_FLOAT_EQ(spline->MoveForward(&mover, distance), 0);
        ExpectMoverState(mover, original);
    }
    for (float direction : {1.0f, -1.0f})
    {
        mover = original;
        const float distance = direction * threshold * 1.01f;
        EXPECT_NEAR(spline->MoveForward(&mover, distance), std::fabs(distance), 0.000001f);
        EXPECT_GT((mover.t - original.t) * direction, 0);
    }
}

TEST_F(ZEditorSplineTest, InvalidSegmentIndicesRejectMovementWithoutTouchingState)
{
    auto* spline = CreateLinearManual();
    ASSERT_NE(spline, nullptr);
    SSplineMover mover{};
    spline->ResetMover(&mover);
    for (int index : {-1, 2, 3})
    {
        mover.iCurv = index;
        const SSplineMover original = mover;
        EXPECT_FLOAT_EQ(spline->MoveForward(&mover, 5), 0);
        ExpectMoverState(mover, original);
        EXPECT_FLOAT_EQ(spline->MoveForward(&mover, -5), 0);
        ExpectMoverState(mover, original);
    }
}

TEST_F(ZEditorSplineTest, ForwardCrossingUsesNewSegmentLengthAndExactEndAdvancesSegment)
{
    auto* spline = CreateLinearManual();
    ASSERT_NE(spline, nullptr);
    SSplineMover mover{};
    spline->ResetMover(&mover);
    EXPECT_NEAR(spline->MoveForward(&mover, 15), 15, 0.00001f);
    EXPECT_EQ(mover.iCurv, 1);
    EXPECT_NEAR(mover.t, 0.25f, 0.00001f);
    EXPECT_NEAR(mover.fDone, 0.25f, 0.00001f);
    EXPECT_NEAR(mover.fLen, 5, 0.00001f);
    ZVector3 position;
    spline->GetPos(&mover, position);
    ExpectVector(position, ZVector3(15, 0, 0));
    spline->ResetMover(&mover);
    EXPECT_NEAR(spline->MoveForward(&mover, 10), 10, 0.00001f);
    EXPECT_EQ(mover.iCurv, 1);
    EXPECT_NEAR(mover.t, 0, 0.00001f);
    EXPECT_NEAR(mover.fLen, 0, 0.00001f);
}

TEST_F(ZEditorSplineTest, BackwardCrossingStartsPreviousSegmentAtItsEndAndStopsBeforeFirst)
{
    auto* spline = CreateLinearManual();
    ASSERT_NE(spline, nullptr);
    SSplineMover mover{};
    spline->MoveToPoint(&mover, 1);
    EXPECT_NEAR(spline->MoveForward(&mover, 4), 4, 0.00001f);
    EXPECT_NEAR(spline->MoveForward(&mover, -6), 6, 0.00001f);
    EXPECT_EQ(mover.iCurv, 0);
    EXPECT_NEAR(mover.t, 0.8f, 0.00001f);
    EXPECT_NEAR(mover.fDone, 0.8f, 0.00001f);
    EXPECT_NEAR(mover.fLen, 8, 0.00001f);
    EXPECT_NEAR(spline->MoveForward(&mover, -12), 8, 0.00001f);
    EXPECT_EQ(mover.iCurv, -1);
    EXPECT_FLOAT_EQ(mover.t, 0);
    EXPECT_FLOAT_EQ(mover.fLen, 0);
    const SSplineMover stopped = mover;
    EXPECT_FLOAT_EQ(spline->MoveForward(&mover, 1), 0);
    ExpectMoverState(mover, stopped);
}

TEST_F(ZEditorSplineTest, CurvedMovementInvertsArcLengthRatherThanUsingFractionAsParameter)
{
    auto* spline = Create();
    ASSERT_NE(spline, nullptr);
    const SWayPoint points[]{WayPoint(0), WayPoint(8)};
    const ZVector3 tangents[]{{0, 24, 0}, {-2, 0, 0}};
    Load(*spline, points, smManual, tangents);
    SSplineMover mover{};
    spline->ResetMover(&mover);
    const float requested = 0.3f * mover.Curve.m_fLen;
    EXPECT_NEAR(spline->MoveForward(&mover, requested), requested, 0.00001f);
    EXPECT_EQ(mover.iCurv, 0);
    EXPECT_NEAR(mover.fDone, 0.3f, 0.00001f);
    EXPECT_NEAR(mover.fLen, requested, 0.00001f);
    EXPECT_GT(std::fabs(mover.t - mover.fDone), 0.05f);
    // Native inversion is approximate (0.01 tolerance); this oracle does not call
    // CalcVal, CalcLen or another copy of the production inverse routine.
    EXPECT_NEAR(CurvedArcLength(mover.t), requested, 0.02);
    ZVector3 position, velocity;
    spline->GetPos(&mover, position);
    spline->GetSpeed(&mover, velocity);
    const float t = mover.t;
    ExpectVector(position, ZVector3((-14 * t + 22) * t * t, ((24 * t - 48) * t + 24) * t, 0));
    ExpectVector(velocity, ZVector3((-42 * t + 44) * t, (72 * t - 96) * t + 24, 0));
}

TEST_F(ZEditorSplineTest, FinalSegmentContinuesNativeDistanceLoopInsteadOfReturningAtFirstClamp)
{
    auto* spline = Create();
    ASSERT_NE(spline, nullptr);
    const SWayPoint points[]{WayPoint(0), WayPoint(10)};
    Load(*spline, points, smLines);
    SSplineMover mover{};
    spline->ResetMover(&mover);
    const float length = mover.Curve.m_fLen;
    ASSERT_GT(length, 0);
    // PC 0x5233EB continues after iCurv reaches the segment count. Combined with
    // the inverse routine's old-fraction speed seed this finite smoothstep case
    // eventually consumes MORE than requested. Do not substitute constant-speed
    // overshoot here: native can fail to make progress indefinitely in that case.
    const float travelled = spline->MoveForward(&mover, 2 * length);
    EXPECT_EQ(mover.iCurv, 6);
    EXPECT_FLOAT_EQ(mover.t, 1);
    EXPECT_NEAR(mover.fDone, 7, 0.0001f);
    EXPECT_NEAR(mover.fLen, 7 * length, 0.001f);
    EXPECT_NEAR(travelled, 7 * length, 0.001f);
    ZVector3 position;
    spline->GetPos(&mover, position);
    ExpectVector(position, ZVector3(10, 0, 0));
    const SSplineMover stopped = mover;
    EXPECT_FLOAT_EQ(spline->MoveForward(&mover, -1), 0);
    ExpectMoverState(mover, stopped);
}

TEST_F(ZEditorSplineTest, DegenerateCurveSupportsEvaluationAndZeroMoveWithoutDividingByLength)
{
    auto* spline = Create();
    ASSERT_NE(spline, nullptr);
    const SWayPoint points[]{WayPoint(2, 3, 4), WayPoint(2, 3, 4)};
    Load(*spline, points, smLines);
    SSplineMover mover{};
    spline->ResetMover(&mover);
    EXPECT_FLOAT_EQ(mover.Curve.m_fLen, 0);
    ZVector3 position, velocity;
    spline->GetPos(&mover, position);
    spline->GetSpeed(&mover, velocity);
    ExpectVector(position, ZVector3(2, 3, 4));
    ExpectVector(velocity, ZVector3(0, 0, 0));
    const SSplineMover original = mover;
    EXPECT_FLOAT_EQ(spline->MoveForward(&mover, 0), 0);
    ExpectMoverState(mover, original);
    // Nonzero motion on a zero-length segment is not a supported native input.
}
