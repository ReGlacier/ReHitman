#include <Glacier/ZSpin.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZEngineGeomControl.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/Serializer/ZPackedOutput.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZSpin) == 0x6C);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZSpin>);
    static_assert(std::is_same_v<decltype(ZSpin::m_msgStartAnimation), uint16_t>);
    static_assert(std::is_same_v<decltype(ZSpin::m_msgStopAnimation), uint16_t>);
    static_assert(std::is_same_v<decltype(ZSpin::m_vRotation), float[3]>);
    static_assert(offsetof(ZSpin, m_msgStartAnimation) == 0x30);
    static_assert(offsetof(ZSpin, m_msgStopAnimation) == 0x32);
    static_assert(offsetof(ZSpin, m_vRotation) == 0x34);
    static_assert(offsetof(ZSpin, m_bStopping) == 0x40);
    static_assert(offsetof(ZSpin, m_bStarting) == 0x41);
    static_assert(offsetof(ZSpin, m_bStarted) == 0x42);
    static_assert(offsetof(ZSpin, m_tTransition) == 0x44);
    static_assert(offsetof(ZSpin, m_AxisProjection) == 0x48);
    static_assert(offsetof(ZSpin, m_PerpendicularLength) == 0x54);
    static_assert(offsetof(ZSpin, m_Axis) == 0x60);

    void ExpectVector(const float* actual, const float* expected, size_t count = 3)
    {
        for (size_t i = 0; i < count; ++i)
        {
            SCOPED_TRACE(i);
            EXPECT_NEAR(actual[i], expected[i], 0.00001f);
        }
    }

    struct SpinBytesOut final : IOutputStream
    {
        std::vector<char> Bytes;
        uint32_t Write(const void* address, uint32_t size) override
        {
            const auto* bytes = static_cast<const char*>(address);
            Bytes.insert(Bytes.end(), bytes, bytes + size);
            return size;
        }
    };

    struct SpinBytesIn final : ZInputStreamBase
    {
        explicit SpinBytesIn(const std::vector<char>& bytes) : Bytes(bytes)
        {
            m_ChangeEndianness = false;
        }
        uint32_t ReadRaw(char* address, uint32_t size) override
        {
            const auto count = std::min(size, static_cast<uint32_t>(Bytes.size() - Offset));
            if (count) std::memcpy(address, Bytes.data() + Offset, count);
            Offset += count;
            return count;
        }
        uint32_t ReadChangeEndianness(char* address, uint32_t size, uint32_t mask) override
        {
            uint32_t count = 0;
            while (count < size && Offset < Bytes.size())
            {
                address[count ^ mask] = Bytes[Offset++];
                ++count;
            }
            return count;
        }
        const std::vector<char>& Bytes;
        size_t Offset = 0;
    };

    template <typename T> void AppendSpinBytes(std::vector<char>& bytes, T value)
    {
        const auto* raw = reinterpret_cast<const char*>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(value));
    }

    // Independent wire fixture: an anonymous float[3] array followed by the virtual Bool.
    std::vector<char> SpinLevelWire(bool start)
    {
        static constexpr char signature[] = "IOPacked v0.1";
        std::vector<char> bytes(signature, signature + sizeof(signature));
        AppendSpinBytes<uint8_t>(bytes, 0);
        AppendSpinBytes<uint32_t>(bytes, ISerializerStream::TYPE_LevelFile);
        AppendSpinBytes<uint32_t>(bytes, ISerializerStream::CONTENT_LevelFile);
        AppendSpinBytes<uint32_t>(bytes, 0); // Last dictionary token.
        AppendSpinBytes<uint32_t>(bytes, 1);
        AppendSpinBytes<char>(bytes, '\0');
        AppendSpinBytes<uint32_t>(bytes, 0); // No object wrappers.
        AppendSpinBytes<uint8_t>(bytes, ZPackedStream::TAG_Array);
        AppendSpinBytes<uint32_t>(bytes, 3);
        for (float value : {90.0f, -45.0f, 12.5f})
        {
            AppendSpinBytes<uint8_t>(bytes, ZPackedStream::TAG_Float32);
            AppendSpinBytes<float>(bytes, value);
        }
        AppendSpinBytes<uint8_t>(bytes, ZPackedStream::TAG_EndArray);
        AppendSpinBytes<uint8_t>(bytes, ZPackedStream::TAG_Bool);
        AppendSpinBytes<uint8_t>(bytes, start ? 1 : 0);
        return bytes;
    }

    class SpinConstraintSpy final : public ZSpin
    {
    public:
        void ConstrainMatrix(ZMat3x3& matrix) override
        {
            ++Calls;
            Seen = matrix;
            CasesAtConstraint = m_lRoutCases;
            // A distinct result proves SetMat is called after the virtual constraint.
            matrix = ZMat3x3(0, 1, 0, 0, 0, 1, 1, 0, 0);
        }
        unsigned Calls = 0;
        uint32_t CasesAtConstraint = 0;
        ZMat3x3 Seen;
    };

    class SpinTest : public Tests::EngineFixture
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
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousStatus = ZEventBase::m_DefaultStatus;
            PreviousSerializationClass = RTP::GetSerializationClassContext();
            PreviousSerializationProperty = RTP::GetSerializationPropertyContext();
            PreviousChangeDetection = ZEngineGeomControl::GetInstance().GetChangeDetection();
            ZEngineGeomControl::GetInstance().SetChangeDetection(false);
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().DeltaFrameTime = 0.0f;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x40000, 4096, 0x10000);
            auto* base = EngineData().m_pGeomBuffer->AllocGeom("spin test host", ZSTDOBJ::m_TypeId, nullptr);
            ASSERT_NE(base, nullptr);
            Host = static_cast<ZSTDOBJ*>(base->GetGeom());
            ASSERT_NE(Host, nullptr);
            base->m_mMat.Reset();
            base->m_vPos = {11, 22, 33};
            auto* rootBase = EngineData().m_pGeomBuffer->AllocGeom("ROOT", ZROOM::m_TypeId, nullptr);
            ASSERT_NE(rootBase, nullptr);
            Root = static_cast<ZROOM*>(rootBase->GetGeom());
            ASSERT_NE(Root, nullptr);
            Root->m_pGroupFirst = Root->m_pGroupLast = base;
            Root->m_NrAttachGeom = 1;
            base->SetParent(rootBase);
            EngineData().m_pRoot = Root;
        }
        void TearDown() override
        {
            for (auto* event : Events) event->Delete();
            for (auto* event : HeapEvents) ZUniMemory::Delete(event);
            EngineData().m_pRoot = nullptr;
            if (Root)
            {
                Root->m_pGroupFirst = Root->m_pGroupLast = nullptr;
                Root->m_NrAttachGeom = 0;
            }
            if (Host)
            {
                Host->BaseGeom()->SetParent(nullptr);
                Host->Delete();
            }
            if (Root) Root->Delete();
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZEventBase::m_DefaultStatus = PreviousStatus;
            ZEngineGeomControl::GetInstance().SetChangeDetection(PreviousChangeDetection);
            RTP::ZPropertyInfo context{};
            context.Name = PreviousSerializationClass;
            RTP::BeginSerializationContext(context);
            RTP::SetSerializationPropertyContext(PreviousSerializationProperty);
        }
        ZSpin* Event(bool attach = false, const char* alias = "Spin")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events.push_back(event);
            auto* spin = dynamic_cast<ZSpin*>(event);
            if (spin)
            {
                Seed(*spin);
                if (attach) Host->AttachEvent(*spin);
            }
            return spin;
        }
        SpinConstraintSpy* Spy()
        {
            const auto* info = ZBaseConRout::GetFactory().Find("Spin");
            if (!info) return nullptr;
            auto* spin = ZUniMemory::New<SpinConstraintSpy>();
            HeapEvents.push_back(spin);
            spin->InitBaseConRout(info);
            Seed(*spin);
            Host->AttachEvent(*spin);
            return spin;
        }
        static void Seed(ZSpin& spin)
        {
            // Native construction intentionally leaves these members untouched.
            spin.m_msgStartAnimation = 0x710;
            spin.m_msgStopAnimation = 0x711;
            spin.m_bStopping = spin.m_bStarting = spin.m_bStarted = false;
            spin.m_tTransition.secs = 0;
            for (int i = 0; i < 3; ++i)
            {
                spin.m_vRotation[i] = 0;
                spin.m_Axis[i] = 0;
                spin.m_AxisProjection[i] = 0;
                spin.m_PerpendicularLength[i] = 1;
            }
        }
        ZSTDOBJ* Host = nullptr;
        ZROOM* Root = nullptr;
        std::vector<ZSpin*> HeapEvents;

    private:
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> Resolvers;
        std::vector<ZBaseConRout*> Events;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        uint32_t PreviousDirectRef = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousLock = false;
        bool PreviousChangeDetection = false;
        ZEventBase::EStatus PreviousStatus{};
        const char* PreviousSerializationClass = nullptr;
        const char* PreviousSerializationProperty = nullptr;
    };

    TEST_F(SpinTest, FactoryAliasesExposeNativeRoutMetadata)
    {
        for (const char* alias : {"Spin", "ZGEOM_Spin"})
        {
            SCOPED_TRACE(alias);
            const auto* info = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_Spin");
            EXPECT_STREQ(info->RoutName(), "Spin");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->Size(), 108u);
            EXPECT_EQ(info->RoutCases(), 32u);
            EXPECT_EQ(info->m_lPrio, 0);
            auto* spin = Event(false, alias);
            ASSERT_NE(spin, nullptr);
            EXPECT_EQ(spin->GetRoutClassInfo(), info);
            EXPECT_EQ(spin->m_lRoutCases, 32u);
            EXPECT_EQ(spin->m_lEventAllocSize, 27u);
            EXPECT_EQ(spin->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_STREQ(spin->EventName(), "Spin");
            EXPECT_EQ(ZEventBase::RefToPtr(spin->GetRef()), spin);
            EXPECT_EQ(spin->m_pBaseGeom, nullptr);
        }
    }

    TEST_F(SpinTest, ConstructorOnlyInitializesOwnTransitionTime)
    {
        const auto* info = ZBaseConRout::GetFactory().Find("Spin");
        ASSERT_NE(info, nullptr);
        alignas(ZSpin) unsigned char storage[sizeof(ZSpin)];
        std::memset(storage, 0xA5, sizeof(storage));
        auto* spin = znew_placement<ZSpin>(reinterpret_cast<ZSpin*>(storage));
        spin->InitBaseConRout(info); // Required by the real base destructor, not a fake ABI stub.
        EXPECT_EQ(spin->m_tTransition.secs, 0);
        for (size_t i = 0x30; i < sizeof(ZSpin); ++i)
        {
            SCOPED_TRACE(i);
            const bool timeByte = i >= 0x44 && i < 0x48;
            EXPECT_EQ(storage[i], timeByte ? 0 : 0xA5);
        }
        spin->~ZSpin();
    }

    TEST_F(SpinTest, SixAnonymousPropertiesUseSerializableRelativeOffsets)
    {
        auto* spin = Event();
        ASSERT_NE(spin, nullptr);
        const auto& info = spin->GetProperties();
        EXPECT_EQ(&info, &ZSpin::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        auto* owner = reinterpret_cast<uint8_t*>(spin);
        auto* serializable = reinterpret_cast<uint8_t*>(static_cast<ZSerializableBase*>(spin));
        ASSERT_EQ(serializable - owner, 4);
        struct Expected { uintptr_t Offset; uint32_t Filter; const void* Table; };
        const Expected expected[] = {
            {0x30, 3, &RTP::VirtualTables::Data_float_3},
            {0x3C, 2, &RTP::VirtualTables::Data_bool},
            {0x3D, 2, &RTP::VirtualTables::Data_bool},
            {0x3E, 2, &RTP::VirtualTables::Data_bool},
            {0x40, 2, &RTP::VirtualTables::Data_TIMETYPE},
        };
        auto* node = info.First;
        for (const auto& item : expected)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, item.Filter);
            auto* data = reinterpret_cast<RTP::ZDataProperty<uint8_t>*>(node);
            EXPECT_EQ(static_cast<const void*>(data->m_VirtualTable), item.Table);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(data->m_Offset), item.Offset);
            node = node->m_Next;
        }
        ASSERT_NE(node, nullptr);
        auto* property = reinterpret_cast<RTP::ZVirtualProperty<bool>*>(node);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, 1u);
        EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_bool);
        EXPECT_NE(property->m_Get.__pfn, nullptr);
        EXPECT_NE(property->m_Set.__pfn, nullptr);
        EXPECT_EQ(property->m_Get.__delta, -4);
        EXPECT_EQ(property->m_Set.__delta, -4);
        EXPECT_EQ(node->m_Next, nullptr);
    }

    TEST_F(SpinTest, StartSpinningGetterLeavesBothInputsAndSetterTrueDoesNothing)
    {
        auto* spin = Event(true);
        ASSERT_NE(spin, nullptr);
        for (bool initial : {false, true})
        {
            bool value = initial;
            spin->GetStartSpinning(value);
            EXPECT_EQ(value, initial);
        }
        spin->SetStartSpinning(true);
        EXPECT_EQ(spin->m_lRoutCases & 0x10u, 0u);
        spin->ActivateFrameUpdate(true);
        const auto activeCases = spin->m_lRoutCases;
        spin->m_bStopping = spin->m_bStarting = spin->m_bStarted = true;
        spin->m_tTransition.secs = 123;
        spin->SetStartSpinning(true);
        EXPECT_EQ(spin->m_lRoutCases, activeCases);
        spin->SetStartSpinning(false);
        EXPECT_EQ(spin->m_lRoutCases, activeCases & ~0x10u);
        EXPECT_TRUE(spin->m_bStopping);
        EXPECT_TRUE(spin->m_bStarting);
        EXPECT_TRUE(spin->m_bStarted);
        EXPECT_EQ(spin->m_tTransition.secs, 123);
    }

    TEST_F(SpinTest, InitTransformsDegreesAndBuildsAxisCachesAndGeometryFlags)
    {
        auto* spin = Event(true);
        ASSERT_NE(spin, nullptr);
        Host->BaseGeom()->m_mMat = ZMat3x3(1, 0, 0, 0, 1, 0, 0, 0, -1);
        spin->m_vRotation[0] = 90;
        spin->m_vRotation[1] = 120;
        spin->m_vRotation[2] = -180;
        spin->m_bStopping = spin->m_bStarting = spin->m_bStarted = true;
        spin->m_tTransition.secs = 12345;
        const auto cases = spin->m_lRoutCases;
        spin->Init();
        const float rotation[]{-3.141592654f, 2.094395102f, -1.570796327f};
        const float axis[]{-6 / std::sqrt(61.0f), 4 / std::sqrt(61.0f), -3 / std::sqrt(61.0f)};
        const float projections[]{-axis[2], axis[1], axis[0]};
        const float lengths[]{std::sqrt(52.0f / 61), std::sqrt(45.0f / 61), 5 / std::sqrt(61.0f)};
        ExpectVector(spin->m_vRotation, rotation);
        ExpectVector(spin->m_Axis, axis);
        ExpectVector(spin->m_AxisProjection, projections);
        ExpectVector(spin->m_PerpendicularLength, lengths);
        EXPECT_FALSE(spin->m_bStopping);
        EXPECT_FALSE(spin->m_bStarting);
        EXPECT_FALSE(spin->m_bStarted);
        EXPECT_EQ(spin->m_tTransition.secs, 12345);
        EXPECT_EQ(spin->m_lRoutCases, cases);
        EXPECT_EQ(spin->m_msgStartAnimation,
            EngineData().RegisterZMsg("MSG_StartAnimation", 0, __FILE__, __LINE__));
        EXPECT_EQ(spin->m_msgStopAnimation,
            EngineData().RegisterZMsg("MSG_StopAnimation", 0, __FILE__, __LINE__));
        EXPECT_NE(spin->m_msgStartAnimation, spin->m_msgStopAnimation);
        ASSERT_NE(Host->m_pExData, nullptr);
        EXPECT_EQ(Host->m_pExData->_lControl & 3, 3);
        EXPECT_EQ(ZCEXMOVINGOBJ, 2);
        EXPECT_EQ(ZCEXWANTCAMERAMSG, 1);
    }

    TEST_F(SpinTest, InitHandlesZeroAxisAndClampsOutOfRangeProjection)
    {
        auto* spin = Event(true);
        ASSERT_NE(spin, nullptr);
        spin->Init();
        const float zero[]{0, 0, 0};
        const float one[]{1, 1, 1};
        ExpectVector(spin->m_Axis, zero);
        ExpectVector(spin->m_AxisProjection, zero);
        ExpectVector(spin->m_PerpendicularLength, one);
        auto* exData = Host->m_pExData;
        ASSERT_NE(exData, nullptr);
        exData->_lControl |= 0x40;
        Host->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, 0, 1, 0, 2, 0, 0);
        spin->m_vRotation[0] = 90;
        spin->Init();
        const float axis[]{1, 0, 0};
        const float projection[]{2, 0, 0};
        const float lengths[]{0, 1, 1};
        ExpectVector(spin->m_Axis, axis);
        ExpectVector(spin->m_AxisProjection, projection);
        ExpectVector(spin->m_PerpendicularLength, lengths);
        EXPECT_EQ(Host->m_pExData, exData);
        EXPECT_EQ(exData->_lControl & 0x43, 0x43);
    }

    TEST_F(SpinTest, FrameUpdateUsesSixtyHzEulerRotationThenVirtualConstraintAndSetMat)
    {
        auto* spin = Spy();
        ASSERT_NE(spin, nullptr);
        Host->BaseGeom()->m_mMat = ZMat3x3(2, 3, 5, 7, 11, 13, 17, 19, 23);
        spin->m_vRotation[0] = 0.2f;
        spin->m_vRotation[1] = -0.3f;
        spin->m_vRotation[2] = 0.4f;
        SysInterface().DeltaFrameTime = 0.025f; // Euler angles (0.3, -0.45, 0.6), not radians/second.
        ZEventBase* event = spin;
        event->FrameUpdate();
        EXPECT_EQ(spin->Calls, 1u);
        // Independent numerical Z-then-X-then-Y rotations, in storage rows 0, 3, 6.
        const float expected[]{-2.58007033f, 1.96666577f, 5.24170419f,
            -7.46758327f, 8.60740774f, 14.46194082f,
            -9.83321662f, 17.35422708f, 27.94885782f};
        ExpectVector(spin->Seen.data, expected, 9);
        const float written[]{0, 1, 0, 0, 0, 1, 1, 0, 0};
        ExpectVector(Host->BaseGeom()->m_mMat.data, written, 9);
        EXPECT_EQ(Host->BaseGeom()->m_vPos, ZVector3(11, 22, 33));
    }

    TEST_F(SpinTest, OwnVirtualSlot36DispatchesToConstraintOverride)
    {
        auto* spin = Spy();
        ASSERT_NE(spin, nullptr);
        auto** table = *reinterpret_cast<void***>(static_cast<ZSpin*>(spin));
        using ConstraintSlot = void(__thiscall*)(ZSpin*, ZMat3x3&);
        ZMat3x3 matrix(2, 3, 5, 7, 11, 13, 17, 19, 23);
        reinterpret_cast<ConstraintSlot>(table[36])(spin, matrix);
        EXPECT_EQ(spin->Calls, 1u);
        const float seen[]{2, 3, 5, 7, 11, 13, 17, 19, 23};
        ExpectVector(spin->Seen.data, seen, 9);
        const float written[]{0, 1, 0, 0, 0, 1, 1, 0, 0};
        ExpectVector(matrix.data, written, 9);
    }

    TEST_F(SpinTest, ExpiryIsStrictAndStoppingWinsButExpiredCallStillRotates)
    {
        auto* spin = Spy();
        ASSERT_NE(spin, nullptr);
        spin->m_vRotation[1] = 0.25f;
        SysInterface().DeltaFrameTime = 1.0f / 60;
        spin->ActivateFrameUpdate(true);
        spin->m_bStopping = spin->m_bStarting = spin->m_bStarted = true;
        spin->m_tTransition.secs = 100;
        SysInterface().FrameTime.secs = 2148; // Exactly 2048 ticks.
        spin->FrameUpdate();
        EXPECT_TRUE(spin->m_bStopping);
        EXPECT_TRUE(spin->m_bStarting); // Not independently expired while stopping.
        EXPECT_NE(spin->m_lRoutCases & 0x10u, 0u);
        Host->BaseGeom()->m_mMat.Reset();
        SysInterface().FrameTime.secs = 2149;
        spin->FrameUpdate();
        EXPECT_FALSE(spin->m_bStopping);
        EXPECT_TRUE(spin->m_bStarting); // The expiry branch must not fall through to starting.
        EXPECT_TRUE(spin->m_bStarted);
        EXPECT_EQ(spin->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(spin->CasesAtConstraint & 0x10u, 0u);
        EXPECT_EQ(spin->Calls, 2u);
        const float rotated[]{0.24740396f, 0, 0.96891242f, 0, 1, 0, 0.96891242f, 0, -0.24740396f};
        ExpectVector(spin->Seen.data, rotated, 9);
        const float written[]{0, 1, 0, 0, 0, 1, 1, 0, 0};
        ExpectVector(Host->BaseGeom()->m_mMat.data, written, 9);
    }

    TEST_F(SpinTest, StartupExpiresOnlyAfter1024TicksAndKeepsStartedAndActivity)
    {
        auto* spin = Spy();
        ASSERT_NE(spin, nullptr);
        spin->ActivateFrameUpdate(false);
        spin->m_bStarting = spin->m_bStarted = true;
        spin->m_tTransition.secs = 500;
        SysInterface().FrameTime.secs = 1524;
        spin->FrameUpdate();
        EXPECT_TRUE(spin->m_bStarting);
        SysInterface().FrameTime.secs = 1525;
        spin->FrameUpdate();
        EXPECT_FALSE(spin->m_bStarting);
        EXPECT_TRUE(spin->m_bStarted);
        EXPECT_NE(spin->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(spin->m_tTransition.secs, 500);
        EXPECT_EQ(spin->Calls, 2u);
    }

    TEST_F(SpinTest, VisibilityCommandsToggleOnlyActivityAndDisablePausedUpdates)
    {
        auto* spin = Event(true);
        ASSERT_NE(spin, nullptr);
        spin->m_bStopping = spin->m_bStarting = spin->m_bStarted = true;
        spin->m_tTransition.secs = 314;
        spin->ActivateFrameUpdate(true);
        ASSERT_NE(spin->m_lRoutCases & 0x100u, 0u);
        EXPECT_EQ(spin->Command(0x805, nullptr), 0);
        EXPECT_EQ(spin->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(spin->Command(0x806, nullptr), 0);
        EXPECT_NE(spin->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(spin->m_lRoutCases & 0x100u, 0u);
        EXPECT_TRUE(spin->m_bStopping);
        EXPECT_TRUE(spin->m_bStarting);
        EXPECT_TRUE(spin->m_bStarted);
        EXPECT_EQ(spin->m_tTransition.secs, 314);
        const auto cases = spin->m_lRoutCases;
        EXPECT_EQ(spin->Command(0x7FFE, nullptr), 0);
        EXPECT_EQ(spin->m_lRoutCases, cases);
        EXPECT_EQ(spin->m_tTransition.secs, 314);
        EXPECT_TRUE(spin->m_bStopping);
        EXPECT_TRUE(spin->m_bStarting);
        EXPECT_TRUE(spin->m_bStarted);
    }

    TEST_F(SpinTest, StartMessageLatchesOnlyWhenBothFlagsAreClearAndPreservesStopping)
    {
        auto* spin = Event(true);
        ASSERT_NE(spin, nullptr);
        for (bool starting : {false, true})
        {
            for (bool started : {false, true})
            {
                SCOPED_TRACE(starting);
                SCOPED_TRACE(started);
                spin->DeactivateFrameUpdate();
                Host->BaseGeom()->m_lControl &= ~0x1000u;
                spin->m_bStarting = starting;
                spin->m_bStarted = started;
                spin->m_bStopping = true;
                spin->m_tTransition.secs = 17;
                SysInterface().FrameTime.secs = 9876;
                EXPECT_EQ(spin->Command(spin->m_msgStartAnimation, nullptr), 0);
                const bool latch = !starting && !started;
                EXPECT_EQ(spin->m_bStarting, starting || latch);
                EXPECT_EQ(spin->m_bStarted, started || latch);
                EXPECT_EQ(spin->m_tTransition.secs, latch ? 9876 : 17);
                EXPECT_TRUE(spin->m_bStopping);
                EXPECT_EQ(spin->m_lRoutCases & 0x10u, 0u);
                Host->BaseGeom()->m_lControl |= 0x1000;
                SysInterface().FrameTime.secs = 9999;
                EXPECT_EQ(spin->Command(spin->m_msgStartAnimation, nullptr), 0);
                EXPECT_NE(spin->m_lRoutCases & 0x10u, 0u);
                EXPECT_EQ(spin->m_lRoutCases & 0x100u, 0u);
                EXPECT_EQ(spin->m_tTransition.secs, latch ? 9876 : 17);
            }
        }
    }

    TEST_F(SpinTest, StopMessageCapturesEveryTimeAndDoesNotChangeActivity)
    {
        auto* spin = Event(true);
        ASSERT_NE(spin, nullptr);
        for (bool active : {false, true})
        {
            if (active) spin->ActivateFrameUpdate(true);
            else spin->DeactivateFrameUpdate();
            const auto cases = spin->m_lRoutCases;
            spin->m_bStarting = spin->m_bStarted = true;
            spin->m_bStopping = false;
            SysInterface().FrameTime.secs = 2468;
            EXPECT_EQ(spin->Command(spin->m_msgStopAnimation, nullptr), 0);
            EXPECT_TRUE(spin->m_bStopping);
            EXPECT_FALSE(spin->m_bStarting);
            EXPECT_FALSE(spin->m_bStarted);
            EXPECT_EQ(spin->m_tTransition.secs, 2468);
            EXPECT_EQ(spin->m_lRoutCases, cases);
            SysInterface().FrameTime.secs = 3000;
            EXPECT_EQ(spin->Command(spin->m_msgStopAnimation, nullptr), 0);
            EXPECT_EQ(spin->m_tTransition.secs, 3000);
            EXPECT_EQ(spin->m_lRoutCases, cases);
        }
    }

    TEST_F(SpinTest, ConstraintUsesResidualLengthNotSquaredLengthAndRebuildsFromRows0And3)
    {
        auto* spin = Event();
        ASSERT_NE(spin, nullptr);
        spin->m_Axis[2] = 1;
        const float projections[]{0.25f, -0.5f, 0.6f};
        const float lengths[]{0.9f, 0.8f, 0.7f};
        std::memcpy(spin->m_AxisProjection, projections, sizeof(projections));
        std::memcpy(spin->m_PerpendicularLength, lengths, sizeof(lengths));
        ZMat3x3 matrix(2, 1, 2, -1, 3, -2, 4, -2, 1);
        spin->ConstrainMatrix(matrix);
        // Offline vector calculation. Nonunit residuals distinguish /length from /length^2;
        // the final orthonormal basis uses corrected row0 as forward and row3 as up.
        const float expected[]{0.54312954f, 0.27156477f, 0.79452053f,
            0.05566732f, 0.93252524f, -0.35678822f,
            0.83780156f, -0.23801105f, -0.49136472f};
        ExpectVector(matrix.data, expected, 9);
        ZMat3x3 other(2, 1, 2, -1, 3, -2, -9, 4, 6);
        spin->ConstrainMatrix(other);
        ExpectVector(other.data, expected, 9);
        ExpectVector(spin->m_AxisProjection, projections);
        ExpectVector(spin->m_PerpendicularLength, lengths);
    }

    TEST_F(SpinTest, ConstraintHandlesZeroResidualWithoutDivisionByZero)
    {
        auto* spin = Event();
        ASSERT_NE(spin, nullptr);
        spin->m_Axis[2] = 1;
        spin->m_AxisProjection[0] = 1;
        spin->m_PerpendicularLength[0] = 0;
        ZMat3x3 matrix(1, 0, 0, 0, 1, 0, 0, 0, 1);
        spin->ConstrainMatrix(matrix);
        const float expected[]{1, 0, 0, 0, 1, 0, 0, 0, -1};
        ExpectVector(matrix.data, expected, 9);
    }

    TEST_F(SpinTest, RealPackedLevelLoadsOnlyRotationAndInvokesVirtualStartSetter)
    {
        auto* spin = Event(true);
        ASSERT_NE(spin, nullptr);
        for (bool start : {true, false})
        {
            spin->ActivateFrameUpdate(true);
            const auto cases = spin->m_lRoutCases;
            spin->m_bStopping = spin->m_bStarting = spin->m_bStarted = true;
            spin->m_tTransition.secs = 0x12345678;
            const auto wire = SpinLevelWire(start);
            SpinBytesIn bytes(wire);
            ZPackedInput input(&bytes);
            spin->LoadObject(input);
            EXPECT_EQ(bytes.Offset, wire.size());
            const float degrees[]{90, -45, 12.5f};
            ExpectVector(spin->m_vRotation, degrees);
            EXPECT_EQ(spin->m_lRoutCases, start ? cases : cases & ~0x10u);
            EXPECT_TRUE(spin->m_bStopping);
            EXPECT_TRUE(spin->m_bStarting);
            EXPECT_TRUE(spin->m_bStarted);
            EXPECT_EQ(spin->m_tTransition.secs, 0x12345678);
            EXPECT_EQ(spin->m_msgStartAnimation, 0x710);
            EXPECT_EQ(spin->m_msgStopAnimation, 0x711);
            const float zero[]{0, 0, 0};
            ExpectVector(spin->m_Axis, zero); // Loading must not run Init.
            input.End();
        }
    }

    TEST_F(SpinTest, OwnSavedGameRoundTripPreservesRawTimeAndExcludesRuntimeCachesAndVirtualBool)
    {
        auto* source = Event();
        auto* target = Event(true);
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_vRotation[0] = 1.25f;
        source->m_vRotation[1] = -2.5f;
        source->m_vRotation[2] = 3.75f;
        source->m_bStopping = true;
        source->m_bStarting = false;
        source->m_bStarted = true;
        source->m_tTransition.secs = -123456789;
        target->m_bStopping = false;
        target->m_bStarting = true;
        target->m_bStarted = false;
        target->m_msgStartAnimation = 123;
        target->m_msgStopAnimation = 456;
        for (int i = 0; i < 3; ++i)
        {
            target->m_Axis[i] = 10.0f + i;
            target->m_AxisProjection[i] = 20.0f + i;
            target->m_PerpendicularLength[i] = 30.0f + i;
        }
        target->ActivateFrameUpdate(true);
        const auto cases = target->m_lRoutCases;
        RTP::ZPropertyInfo own{ZSpin::Info.First, nullptr, nullptr};
        SpinBytesOut bytes;
        {
            ZPackedOutput output(bytes, nullptr, ISerializerStream::TYPE_Tags,
                ISerializerStream::CONTENT_SavedGame, false);
            RTP::SaveSerializable(source, &own, output);
            output.End();
        }
        SpinBytesIn memory(bytes.Bytes);
        ZPackedInput input(&memory);
        RTP::LoadSerializable(target, &own, input);
        input.End();
        ExpectVector(target->m_vRotation, source->m_vRotation);
        EXPECT_TRUE(target->m_bStopping);
        EXPECT_FALSE(target->m_bStarting);
        EXPECT_TRUE(target->m_bStarted);
        EXPECT_EQ(target->m_tTransition.secs, -123456789);
        EXPECT_EQ(target->m_msgStartAnimation, 123);
        EXPECT_EQ(target->m_msgStopAnimation, 456);
        EXPECT_EQ(target->m_lRoutCases, cases); // A wrongly included no-op getter would save false and deactivate.
        const float axis[]{10, 11, 12};
        const float projections[]{20, 21, 22};
        const float lengths[]{30, 31, 32};
        ExpectVector(target->m_Axis, axis);
        ExpectVector(target->m_AxisProjection, projections);
        ExpectVector(target->m_PerpendicularLength, lengths);
    }
}
