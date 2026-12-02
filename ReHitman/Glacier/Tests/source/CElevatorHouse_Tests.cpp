#include <BloodMoney/Game/Elevator/CElevatorHouse.h>
#include <BloodMoney/Game/Elevator/CElevatorButton.h>
#include <BloodMoney/Game/Elevator/CElevatorPanel.h>
#include <BloodMoney/Game/Elevator/CElevatorShaft.h>
#include <BloodMoney/Game/Elevator/CElevatorTarget.h>
#include "../../../BloodMoney/source/Game/Elevator/ElevatorSerialization.h"
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZELEVATORBOUND.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(CElevatorHouse) == 0x778);
    static_assert(sizeof(sRequest) == 0xC);
    static_assert(sizeof(sElevCell) == 0x10);
    static_assert(sizeof(CRequestElevatorManager) == 0x270);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, CElevatorHouse>);
    static_assert(std::is_same_v<decltype(CElevatorHouse::m_sCells), ZStackArray<64, sElevCell>>);
    static_assert(std::is_same_v<decltype(CRequestElevatorManager::m_RequestArray), ZStackArray<50, sRequest>>);
    static_assert(std::is_same_v<decltype(CElevatorHouse::m_pElevatorBound), ZELEVATORBOUND*>);
    static_assert(std::is_same_v<decltype(&CElevatorHouse::End), decltype(&ZEventBase::End)>);

    TEST(ElevatorHouseLayout, AllPcMemberOffsets)
    {
#define ELEVATOR_OFFSET(member, offset) EXPECT_EQ(offsetof(CElevatorHouse, member), offset)
    ELEVATOR_OFFSET(m_fSpeed, 0x30);
    ELEVATOR_OFFSET(m_iShortDistance, 0x34);
    ELEVATOR_OFFSET(m_Doors, 0x38);
    ELEVATOR_OFFSET(m_Buttons, 0x54);
    ELEVATOR_OFFSET(m_dwMoveToMsg, 0x70);
    ELEVATOR_OFFSET(m_dwStopMsg, 0x72);
    ELEVATOR_OFFSET(m_iStartSound, 0x74);
    ELEVATOR_OFFSET(m_iMovingSound, 0x78);
    ELEVATOR_OFFSET(m_iStopSound, 0x7C);
    ELEVATOR_OFFSET(m_rSoundEmitter, 0x80);
    ELEVATOR_OFFSET(m_eElevatorType, 0x84);
    ELEVATOR_OFFSET(m_fWaitTime, 0x88);
    ELEVATOR_OFFSET(m_rMovingSound, 0x8C);
    ELEVATOR_OFFSET(m_rtObservers, 0x90);
    ELEVATOR_OFFSET(m_rPanel, 0xAC);
    ELEVATOR_OFFSET(m_rHiddenPanelAction, 0xB0);
    ELEVATOR_OFFSET(m_rMoveToLocation, 0xB4);
    ELEVATOR_OFFSET(m_vDestination, 0xB8);
    ELEVATOR_OFFSET(m_pAction, 0xC4);
    ELEVATOR_OFFSET(m_ReqManager, 0xC8);
    ELEVATOR_OFFSET(m_CurrentRequest, 0x338);
    ELEVATOR_OFFSET(m_tWaitStart, 0x344);
    ELEVATOR_OFFSET(m_sCells, 0x348);
    ELEVATOR_OFFSET(m_nHatchCellIdx, 0x74C);
    ELEVATOR_OFFSET(m_fPivotDelta, 0x750);
    ELEVATOR_OFFSET(m_bMovementStarted, 0x754);
    ELEVATOR_OFFSET(m_pElevatorBound, 0x758);
    ELEVATOR_OFFSET(rActorRequester, 0x75C);
    ELEVATOR_OFFSET(rRequestedFloor, 0x760);
    ELEVATOR_OFFSET(m_fDeltaY, 0x764);
    ELEVATOR_OFFSET(m_rMainDoor, 0x768);
    ELEVATOR_OFFSET(m_eState, 0x76C);
    ELEVATOR_OFFSET(m_eTmpState, 0x770);
    ELEVATOR_OFFSET(m_bActive, 0x774);
#undef ELEVATOR_OFFSET
    }

    struct ExpectedProperty
    {
        uintptr_t Offset;
        uint32_t Filter;
        const void* Table;
    };

    void ExpectInfo(const RTP::ZPropertyInfo& info, const RTP::ZPropertyInfo* super)
    {
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, super);
    }

    template <typename T, size_t N>
    void ExpectSchema(T& object, const RTP::ZPropertyInfo& info,
        const ExpectedProperty (&expected)[N], const RTP::ZPropertyInfo* super)
    {
        ExpectInfo(info, super);
        auto* node = info.First;
        auto* owner = reinterpret_cast<uint8_t*>(&object);
        auto* serializable = reinterpret_cast<uint8_t*>(static_cast<ZSerializableBase*>(&object));
        for (size_t i = 0; i < N; ++i)
        {
            SCOPED_TRACE(i);
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, expected[i].Filter);
            // Data and enum properties share this prefix, including the offset.
            auto* property = reinterpret_cast<RTP::ZDataProperty<uint8_t>*>(node);
            EXPECT_EQ(static_cast<const void*>(property->m_VirtualTable), expected[i].Table);
            EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(property->m_Offset),
                owner + expected[i].Offset);
            if (expected[i].Table == &RTP::VirtualTables::Enum)
            {
                auto* enumeration = reinterpret_cast<RTP::ZEnumProperty*>(node);
                ASSERT_NE(enumeration->m_Info, nullptr);
                EXPECT_EQ(enumeration->m_Info->m_Size, 4u);
            }
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr) << "Unexpected extra own property";
    }

    class ElevatorInput : public IInputSerializerStream
    {
    public:
        bool Visit(ISerializerVisitor*) override { return false; }
    };

    // Only transports primitive data and raw blocks. Production RTP callbacks perform all traversal,
    // including the manager's PT_Object dispatch and the counted request/cell arrays.
    template <bool Saving>
    class ElevatorStream final : public std::conditional_t<Saving, IOutputSerializerStream, ElevatorInput>
    {
    public:
        explicit ElevatorStream(ISerializerStream::EContent content)
        {
            this->m_Type = ISerializerStream::TYPE_TagsAndDictionary;
            this->m_Content = content;
        }
        ~ElevatorStream() override { this->End(); }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken token, void* data, unsigned int size) override
        {
            EXPECT_EQ(token, ZToken::Void);
            ASSERT_NE(data, nullptr);
            if constexpr (Saving)
            {
                const auto* bytes = static_cast<const uint8_t*>(data);
                RawBlocks.emplace_back(bytes, bytes + size);
                RawOffsets.emplace_back(Numbers.size(), Counts.size());
            }
            else
            {
                ASSERT_LT(RawCursor, RawBlocks.size());
                ASSERT_LT(RawCursor, RawOffsets.size());
                EXPECT_EQ(std::make_pair(NumberCursor, CountCursor), RawOffsets[RawCursor]);
                const auto& bytes = RawBlocks[RawCursor++];
                ASSERT_EQ(size, bytes.size());
                std::memcpy(data, bytes.data(), size);
            }
        }
        void ExchangeContainer(ZToken token, unsigned int* count) override
        {
            EXPECT_EQ(token, ZToken::Void);
            if constexpr (Saving) Counts.push_back(*count);
            else
            {
                ASSERT_LT(CountCursor, Counts.size());
                *count = Counts[CountCursor++];
            }
        }
        ZToken GetToken(const char* name) override
        {
            Names.emplace_back(name ? name : "<anonymous>");
            return ZToken::Void;
        }
        void BeginArray(ZToken token, unsigned int count) override
        {
            EXPECT_EQ(token, ZToken::Void);
            Arrays.push_back(count);
        }
        void EndArray() override { ++ArrayEnds; }
        void ExchangeHeader(ZToken, ISerializerStream::EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(ISerializerStream::EPropertyType type) override { Footers.push_back(type); }
        void ExchangeData(ZSerializable* object) override
        {
            ASSERT_NE(object, nullptr);
            EXPECT_NE(dynamic_cast<CRequestElevatorManager*>(object), nullptr);
            ++Objects;
            if constexpr (Saving) object->SaveObject(*this);
            else object->LoadObject(*this);
        }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void* value, const ZEnumInfo* info) override
        {
            ASSERT_NE(info, nullptr);
            ASSERT_EQ(info->m_Size, sizeof(int32_t));
            Number(*static_cast<int32_t*>(value));
        }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*& value) override
        {
            if constexpr (Saving) Strings.emplace_back(value ? value : "");
            else
            {
                ASSERT_LT(StringCursor, Strings.size());
                value = Strings[StringCursor++].c_str();
            }
        }
        void ExchangeData(double& value) override { Number(value); }
        void ExchangeData(float& value) override { Number(value); }
        void ExchangeData(uint8_t& value) override { Number(value); }
        void ExchangeData(int8_t& value) override { Number(value); }
        void ExchangeData(uint16_t& value) override { Number(value); }
        void ExchangeData(int16_t& value) override { Number(value); }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t& value) override { Number(value); }
        void ExchangeData(bool& value) override { Number(value); }
        template <typename T> void Number(T& value)
        {
            if constexpr (Saving) Numbers.push_back(static_cast<double>(value));
            else
            {
                ASSERT_LT(NumberCursor, Numbers.size());
                value = static_cast<T>(Numbers[NumberCursor++]);
            }
        }
        std::vector<double> Numbers;
        std::vector<uint32_t> Counts;
        std::vector<std::vector<uint8_t>> RawBlocks;
        std::vector<std::pair<size_t, size_t>> RawOffsets;
        std::vector<std::string> Strings;
        std::vector<std::string> Names;
        std::vector<ISerializerStream::EPropertyType> Types;
        std::vector<ISerializerStream::EPropertyType> Footers;
        std::vector<uint32_t> Arrays;
        size_t NumberCursor = 0;
        size_t CountCursor = 0;
        size_t RawCursor = 0;
        size_t StringCursor = 0;
        unsigned Objects = 0;
        unsigned ArrayEnds = 0;
    };

    struct ElevatorPackedBytes final : ZInputStreamBase
    {
        std::vector<char> Bytes;
        size_t Offset = 0;

        explicit ElevatorPackedBytes(std::vector<char> bytes) : Bytes(std::move(bytes))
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
    };

    template <typename T>
    void AppendElevatorBytes(std::vector<char>& bytes, T value)
    {
        const auto* raw = reinterpret_cast<const char*>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(T));
    }

    template <size_t N>
    std::vector<char> ElevatorLevelWirePrefix(const char (&strings)[N], uint32_t lastToken)
    {
        static constexpr char signature[] = "IOPacked v0.1";
        std::vector<char> bytes(signature, signature + sizeof(signature));
        AppendElevatorBytes<uint8_t>(bytes, 0);
        AppendElevatorBytes<uint32_t>(bytes, ISerializerStream::TYPE_LevelFile);
        AppendElevatorBytes<uint32_t>(bytes, ISerializerStream::CONTENT_LevelFile);
        AppendElevatorBytes<uint32_t>(bytes, lastToken);
        AppendElevatorBytes<uint32_t>(bytes, N);
        bytes.insert(bytes.end(), strings, strings + N);
        AppendElevatorBytes<uint32_t>(bytes, 0); // LoadObject reads the RTP body, not an object wrapper.
        return bytes;
    }

    // Independent tagged PC level body: no production writer or RTP table is used
    // to choose its tags. In particular, +0x80 is a geometry-name String, not UInt32.
    std::vector<char> ElevatorLevelWire()
    {
        static constexpr char signature[] = "IOPacked v0.1";
        static constexpr char strings[] =
            "\0TestElevatorMove\0TestElevatorStop\0elevator test host\0E_FOODELEVATOR";
        std::vector<char> bytes(signature, signature + sizeof(signature));
        AppendElevatorBytes<uint8_t>(bytes, 0); // Little endian.
        AppendElevatorBytes<uint32_t>(bytes, ISerializerStream::TYPE_LevelFile);
        AppendElevatorBytes<uint32_t>(bytes, ISerializerStream::CONTENT_LevelFile);
        AppendElevatorBytes<uint32_t>(bytes, 4); // Largest string token; token 0 is empty.
        AppendElevatorBytes<uint32_t>(bytes, sizeof(strings));
        bytes.insert(bytes.end(), strings, strings + sizeof(strings));
        AppendElevatorBytes<uint32_t>(bytes, 0); // No object wrappers; load the RTP body.
        AppendElevatorBytes<uint8_t>(bytes, ZPackedStream::TAG_Float32);
        AppendElevatorBytes<float>(bytes, 8.5f);
        AppendElevatorBytes<uint8_t>(bytes, ZPackedStream::TAG_Int32);
        AppendElevatorBytes<int32_t>(bytes, 17);
        // Empty doors/buttons are container headers plus counts, without a footer
        // or skip marker. The following String must be consumed as the move message.
        AppendElevatorBytes<uint8_t>(bytes, ZPackedStream::TAG_Container);
        AppendElevatorBytes<uint32_t>(bytes, 0);
        AppendElevatorBytes<uint8_t>(bytes, ZPackedStream::TAG_Container);
        AppendElevatorBytes<uint32_t>(bytes, 0);
        AppendElevatorBytes<uint8_t>(bytes, ZPackedStream::TAG_String);
        AppendElevatorBytes<uint32_t>(bytes, 1); // Move message.
        AppendElevatorBytes<uint8_t>(bytes, ZPackedStream::TAG_String);
        AppendElevatorBytes<uint32_t>(bytes, 2); // Stop message.
        // Packed UInt32 and Int32 share TAG_Int32, but retain unsigned payloads.
        AppendElevatorBytes<uint8_t>(bytes, ZPackedStream::TAG_Int32);
        AppendElevatorBytes<uint32_t>(bytes, 0xFEDCBA98u);
        AppendElevatorBytes<uint8_t>(bytes, ZPackedStream::TAG_Int32);
        AppendElevatorBytes<uint32_t>(bytes, 102);
        AppendElevatorBytes<uint8_t>(bytes, ZPackedStream::TAG_Int32);
        AppendElevatorBytes<uint32_t>(bytes, 103);
        AppendElevatorBytes<uint8_t>(bytes, ZPackedStream::TAG_String);
        AppendElevatorBytes<uint32_t>(bytes, 3); // Emitter geometry name, never a numeric REF.
        AppendElevatorBytes<uint8_t>(bytes, ZPackedStream::TAG_Enum);
        AppendElevatorBytes<uint32_t>(bytes, 4); // TYPE_LevelFile enables string enums.
        return bytes;
    }

    class ElevatorHouseTest : public Tests::EngineFixture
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
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x40000, 4096, 0x10000);
            auto* base = EngineData().m_pGeomBuffer->AllocGeom("elevator test host", ZSTDOBJ::m_TypeId, nullptr);
            ASSERT_NE(base, nullptr);
            Host = static_cast<ZSTDOBJ*>(base->GetGeom());
            ASSERT_NE(Host, nullptr);
            base->m_mMat.Reset();
            base->m_vPos = {11.0f, 22.0f, 33.0f};
            auto* rootBase = EngineData().m_pGeomBuffer->AllocGeom("ROOT", ZROOM::m_TypeId, nullptr);
            ASSERT_NE(rootBase, nullptr);
            Root = static_cast<ZROOM*>(rootBase->GetGeom());
            Root->m_pGroupFirst = Root->m_pGroupLast = base;
            Root->m_NrAttachGeom = 1;
            base->SetParent(rootBase);
            EngineData().m_pRoot = Root;
        }
        void TearDown() override
        {
            for (auto* event : Events) event->Delete();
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
            RTP::ZPropertyInfo context{};
            context.Name = PreviousSerializationClass;
            RTP::BeginSerializationContext(context);
            RTP::SetSerializationPropertyContext(PreviousSerializationProperty);
        }
        CElevatorHouse* Event(bool attach = false, const char* alias = "ElevatorHouse")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events.push_back(event);
            auto* elevator = dynamic_cast<CElevatorHouse*>(event);
            if (elevator && attach) Host->AttachEvent(*elevator);
            return elevator;
        }
        void Seed(CElevatorHouse& elevator)
        {
            elevator.m_TimerInterval = 0.75f;
            elevator.m_fTimePassed.secs = 1234;
            elevator.m_lRoutCases = 48;
            elevator.m_ClassCall = 0;
            elevator.m_fSpeed = 9.5f;
            elevator.m_iShortDistance = 73;
            elevator.m_dwMoveToMsg.m_Value = 0;
            elevator.m_dwStopMsg.m_Value = 0;
            elevator.m_iStartSound = 0xF1234567u;
            elevator.m_iMovingSound = 102;
            elevator.m_iStopSound = 103;
            elevator.m_rSoundEmitter = 104;
            elevator.m_eElevatorType = E_NORMAL;
            elevator.m_fWaitTime = 7.25f;
            elevator.m_rMovingSound = 201;
            elevator.m_rPanel = 202;
            elevator.m_rHiddenPanelAction = 203;
            elevator.m_rMoveToLocation = 204;
            elevator.m_vDestination = {1.25f, -2.5f, 3.75f};
            elevator.m_pAction = nullptr;
            elevator.m_ReqManager.m_RequestArray.Clear();
            elevator.m_ReqManager.m_sHitmanRequest.rRequester = 401;
            elevator.m_ReqManager.m_sHitmanRequest.rTargetFloor = 402;
            elevator.m_ReqManager.m_sHitmanRequest.nDirection = -1;
            elevator.m_ReqManager.m_rElevatorHouse = 403;
            elevator.m_CurrentRequest.rRequester = 501;
            elevator.m_CurrentRequest.rTargetFloor = 502;
            elevator.m_CurrentRequest.nDirection = 1;
            elevator.m_tWaitStart.secs = 0x12345678;
            elevator.m_sCells.Clear();
            elevator.m_nHatchCellIdx = 63;
            elevator.m_fPivotDelta = -12.5f;
            elevator.m_bMovementStarted = true;
            elevator.m_pElevatorBound = nullptr;
            elevator.rActorRequester = 601;
            elevator.rRequestedFloor = 602;
            elevator.m_fDeltaY = -6.5f;
            elevator.m_rMainDoor = 603;
            elevator.m_eState = ES_MOVING_DOWN;
            elevator.m_eTmpState = ES_PAUSED;
            elevator.m_bActive = false;
        }
        ZSTDOBJ* Host = nullptr;
        ZROOM* Root = nullptr;
        std::vector<ZBaseConRout*> Events;

    private:
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> Resolvers;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        uint32_t PreviousDirectRef = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousLock = false;
        ZEventBase::EStatus PreviousStatus{};
        const char* PreviousSerializationClass = nullptr;
        const char* PreviousSerializationProperty = nullptr;
    };

    TEST_F(ElevatorHouseTest, FactoryFindsBothNativeNamesWithoutUsingAnonymousPropertyInfoName)
    {
        EXPECT_EQ(CElevatorHouse::Info.Name, nullptr);
        for (const char* alias : {"ElevatorHouse", "ZGEOM_ElevatorHouse"})
        {
            SCOPED_TRACE(alias);
            const auto* registration = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(registration, nullptr) << "Factory aliases must come from the rout registration, not Info.Name";
            EXPECT_STREQ(registration->ClassInfoName(), "ZGEOM_ElevatorHouse");
            EXPECT_STREQ(registration->RoutName(), "ElevatorHouse");
            EXPECT_STREQ(registration->m_szGeomName, "ZGEOM");
            EXPECT_EQ(registration->Size(), 0x778u);
            EXPECT_EQ(registration->RoutCases(), 48u);
            EXPECT_EQ(registration->m_lPrio, 5);
            auto* elevator = Event(false, alias);
            ASSERT_NE(elevator, nullptr);
            EXPECT_EQ(elevator->GetRoutClassInfo(), registration);
            EXPECT_STREQ(elevator->EventName(), "ElevatorHouse");
            EXPECT_EQ(static_cast<int>(elevator->GetEventPriority()), 2);
            EXPECT_EQ(elevator->m_lRoutCases, 48u);
            EXPECT_EQ(elevator->m_lEventAllocSize, 0x778u / 4u);
            EXPECT_EQ(ZEventBase::RefToPtr(elevator->GetRef()), elevator);
            EXPECT_EQ(elevator->m_pBaseGeom, nullptr);
            EXPECT_EQ(elevator->m_sCells.TotalNrEntries(), 64u);
            EXPECT_EQ(elevator->m_ReqManager.m_RequestArray.TotalNrEntries(), 50u);
        }
    }

    TEST_F(ElevatorHouseTest, OwnSchemaMatchesAll31AnonymousPcNodesInOrder)
    {
        auto* elevator = Event();
        ASSERT_NE(elevator, nullptr);
        EXPECT_EQ(&elevator->GetProperties(), &CElevatorHouse::Info);
        EXPECT_EQ(&CElevatorHouse::Properties(), &CElevatorHouse::Info);
        const ExpectedProperty expected[] = {
            {0x30, 3, &RTP::VirtualTables::Data_float},
            {0x34, 1, &RTP::VirtualTables::Data_int},
            {0x38, 1, &RTP::VirtualTables::Data_REFTAB},
            {0x54, 1, &RTP::VirtualTables::Data_REFTAB},
            {0x70, 1, &RTP::VirtualTables::Data_ZMsg},
            {0x72, 1, &RTP::VirtualTables::Data_ZMsg},
            {0x74, 1, &RTP::VirtualTables::Data_uint},
            {0x78, 1, &RTP::VirtualTables::Data_uint},
            {0x7C, 1, &RTP::VirtualTables::Data_uint},
            {0x80, 1, &RTP::VirtualTables::Data_ZGEOMREF},
            {0x84, 1, &RTP::VirtualTables::Enum},
            {0x88, 2, &RTP::VirtualTables::Data_float},
            {0x8C, 2, &RTP::VirtualTables::Data_ZGEOMREF},
            {0x90, 2, &RTP::VirtualTables::Data_REFTAB},
            {0xB0, 2, &RTP::VirtualTables::Data_ZGEOMREF},
            {0xB4, 2, &RTP::VirtualTables::Data_ZGEOMREF},
            {0xB8, 2, &RTP::VirtualTables::Data_float_3},
            {0xC4, 2, &RTP::VirtualTables::Data_ZAction_ptr},
            {0xC8, 2, &ElevatorSerialization::Manager},
            {0x338, 2, &ElevatorSerialization::Request},
            {0x344, 2, &RTP::VirtualTables::Data_TIMETYPE},
            {0x348, 2, &ElevatorSerialization::Cells},
            {0x74C, 2, &RTP::VirtualTables::Data_int},
            {0x750, 2, &RTP::VirtualTables::Data_float},
            {0x754, 2, &RTP::VirtualTables::Data_bool},
            {0x75C, 2, &RTP::VirtualTables::Data_ZGEOMREF},
            {0x760, 2, &RTP::VirtualTables::Data_ZGEOMREF},
            {0x764, 2, &RTP::VirtualTables::Data_float},
            {0x76C, 2, &RTP::VirtualTables::Enum},
            {0x770, 2, &RTP::VirtualTables::Enum},
            {0x774, 2, &RTP::VirtualTables::Data_bool},
        };
        ExpectSchema(*elevator, elevator->GetProperties(), expected, &ZEventBase::Info);
    }

    TEST_F(ElevatorHouseTest, RequestCellAndManagerSchemasAreAnonymousSavedGameOnly)
    {
        sRequest request;
        sElevCell cell;
        CRequestElevatorManager manager;
        const ExpectedProperty requests[] = {
            {0x0, 2, &RTP::VirtualTables::Data_ZGEOMREF},
            {0x4, 2, &RTP::VirtualTables::Data_ZGEOMREF},
            {0x8, 2, &RTP::VirtualTables::Data_int},
        };
        const ExpectedProperty cells[] = {
            {0x0, 2, &RTP::VirtualTables::Data_float_3},
            {0xC, 2, &RTP::VirtualTables::Data_bool},
            {0xD, 2, &RTP::VirtualTables::Data_bool},
        };
        const ExpectedProperty managers[] = {
            {0x4, 2, &ElevatorSerialization::RequestArray},
            {0x260, 2, &ElevatorSerialization::Request},
            {0x26C, 2, &RTP::VirtualTables::Data_ZGEOMREF},
        };
        ExpectSchema(request, sRequest::Info, requests, nullptr);
        ExpectSchema(cell, sElevCell::Info, cells, nullptr);
        ExpectSchema(manager, CRequestElevatorManager::Info, managers, &RTP::cBase::Info);
    }

    TEST_F(ElevatorHouseTest, ButtonOwnSchemaMatchesFiveAnonymousPcNodes)
    {
        auto* event = ZBaseConRout::GetFactory().Create("ElevatorButton");
        ASSERT_NE(event, nullptr);
        Events.push_back(event);
        auto* button = dynamic_cast<CElevatorButton*>(event);
        ASSERT_NE(button, nullptr);
        EXPECT_EQ(&button->GetProperties(), &CElevatorButton::Info);
        // PC 0x8088B8; object offsets are encoded offsets + the serializable delta (4).
        const ExpectedProperty expected[] = {
            {0x30, 1, &RTP::VirtualTables::Data_ZMsg},
            {0x34, 1, &RTP::VirtualTables::Data_uint},
            {0x38, 1, &RTP::VirtualTables::Data_ZGEOMREF},
            {0x3C, 1, &RTP::VirtualTables::Data_ZGEOMREF},
            {0x48, 2, &RTP::VirtualTables::Data_ZAction_ptr},
        };
        ExpectSchema(*button, button->GetProperties(), expected, &ZEventBase::Info);
    }

    TEST_F(ElevatorHouseTest, TargetOwnSchemaMatchesAnonymousPcFilenameNode)
    {
        auto* event = ZBaseConRout::GetFactory().Create("ElevatorTarget");
        ASSERT_NE(event, nullptr);
        Events.push_back(event);
        auto* target = dynamic_cast<CElevatorTarget*>(event);
        ASSERT_NE(target, nullptr);
        EXPECT_EQ(&target->GetProperties(), &CElevatorTarget::Info);
        // PC 0x808920 uses ZFILENAME even though the storage member is ZRTString.
        const ExpectedProperty expected[] = {{0x30, 1, &RTP::VirtualTables::Data_ZFILENAME}};
        ExpectSchema(*target, target->GetProperties(), expected, &ZEventBase::Info);
    }

    TEST_F(ElevatorHouseTest, ShaftOwnSchemaIncludesAnonymousSavedGameHouseReference)
    {
        auto* event = ZBaseConRout::GetFactory().Create("ElevatorShaft");
        ASSERT_NE(event, nullptr);
        Events.push_back(event);
        auto* shaft = dynamic_cast<CElevatorShaft*>(event);
        ASSERT_NE(shaft, nullptr);
        EXPECT_EQ(&shaft->GetProperties(), &CElevatorShaft::Info);
        // PC 0x808940 has one own node, not an empty property chain.
        const ExpectedProperty expected[] = {{0x30, 2, &RTP::VirtualTables::Data_ZGEOMREF}};
        ExpectSchema(*shaft, shaft->GetProperties(), expected, &ZEventBase::Info);
    }

    TEST_F(ElevatorHouseTest, ElevatorBoundPcInfoIsAnonymousWithoutOwnProperties)
    {
        // PC 0x80FE3C inherits geometry serialization, not event serialization.
        ExpectInfo(ZELEVATORBOUND::Info, &ZSTDOBJ::Info);
        EXPECT_EQ(ZELEVATORBOUND::Info.First, nullptr);
    }

    TEST_F(ElevatorHouseTest, RealPackedButtonLevelLoadsGeometryNamesAfterUnsignedSound)
    {
        auto* event = ZBaseConRout::GetFactory().Create("ElevatorButton");
        ASSERT_NE(event, nullptr);
        Events.push_back(event);
        auto* button = dynamic_cast<CElevatorButton*>(event);
        ASSERT_NE(button, nullptr);
        button->m_dwCallMsg.m_Value = 0;
        button->m_rSound = 0;
        button->m_rTarget = button->m_rElevatorHouse = 0;
        button->m_pszActionName = "unchanged action";
        button->m_rKeyCardReader = 0x12345678u;
        button->m_pAction = nullptr;
        ASSERT_EQ(EngineData().GetREFByName("elevator test host"), Host->GetRef());
        ASSERT_EQ(EngineData().GetREFByName("ROOT"), Root->GetRef());
        ASSERT_NE(Host->GetRef(), Root->GetRef());

        static constexpr char strings[] = "\0TestElevatorButtonCall\0elevator test host\0ROOT";
        auto wire = ElevatorLevelWirePrefix(strings, 3);
        AppendElevatorBytes<uint8_t>(wire, ZPackedStream::TAG_String);
        AppendElevatorBytes<uint32_t>(wire, 1); // ZMsg name.
        AppendElevatorBytes<uint8_t>(wire, ZPackedStream::TAG_Int32);
        AppendElevatorBytes<uint32_t>(wire, 0xFEDCBA98u); // Sound index is UInt32.
        AppendElevatorBytes<uint8_t>(wire, ZPackedStream::TAG_String);
        AppendElevatorBytes<uint32_t>(wire, 2); // Target geometry, not UInt32.
        AppendElevatorBytes<uint8_t>(wire, ZPackedStream::TAG_String);
        AppendElevatorBytes<uint32_t>(wire, 3); // House geometry, not UInt32.
        ElevatorPackedBytes bytes(std::move(wire));
        ZPackedInput input(&bytes);
        button->LoadObject(input);
        EXPECT_EQ(bytes.Offset, bytes.Bytes.size());
        EXPECT_EQ(button->m_dwCallMsg.m_Value,
            EngineData().RegisterZMsg("TestElevatorButtonCall", 0, __FILE__, __LINE__));
        EXPECT_EQ(button->m_rSound, 0xFEDCBA98u);
        EXPECT_EQ(button->m_rTarget, Host->GetRef());
        EXPECT_EQ(button->m_rElevatorHouse, Root->GetRef());
        EXPECT_STREQ(button->m_pszActionName, "unchanged action");
        EXPECT_EQ(button->m_rKeyCardReader, 0x12345678u);
        EXPECT_EQ(button->m_pAction, nullptr);
        EXPECT_EQ(button->m_pBaseGeom, nullptr);
        input.End();
    }

    TEST_F(ElevatorHouseTest, RealPackedTargetLevelLoadsFilenameWithoutRunningInit)
    {
        auto* event = ZBaseConRout::GetFactory().Create("ElevatorTarget");
        ASSERT_NE(event, nullptr);
        Events.push_back(event);
        auto* target = dynamic_cast<CElevatorTarget*>(event);
        ASSERT_NE(target, nullptr);
        target->m_szName = "stale filename";
        target->m_dwGetNameMsg.m_Value = 0x7EED;
        static constexpr char strings[] = "\0elevators/floor_02.target";
        auto wire = ElevatorLevelWirePrefix(strings, 1);
        AppendElevatorBytes<uint8_t>(wire, ZPackedStream::TAG_String);
        AppendElevatorBytes<uint32_t>(wire, 1);
        ElevatorPackedBytes bytes(std::move(wire));
        ZPackedInput input(&bytes);
        target->LoadObject(input);
        EXPECT_EQ(bytes.Offset, bytes.Bytes.size());
        EXPECT_STREQ(target->m_szName.c_str(), "elevators/floor_02.target");
        EXPECT_EQ(target->m_dwGetNameMsg.m_Value, 0x7EED);
        EXPECT_EQ(target->m_pBaseGeom, nullptr);
        input.End();
    }

    TEST_F(ElevatorHouseTest, RealPackedPanelLevelLoadsVirtualTargetsThenHouseAndMessage)
    {
        auto* event = ZBaseConRout::GetFactory().Create("ElevatorPanel");
        ASSERT_NE(event, nullptr);
        Events.push_back(event);
        auto* panel = dynamic_cast<CElevatorPanel*>(event);
        ASSERT_NE(panel, nullptr);
        panel->m_rSound = 0;
        panel->m_pTargetList = nullptr;
        panel->m_rElevatorHouse = 0;
        panel->m_dwCallMsg.m_Value = 0;
        ASSERT_EQ(EngineData().GetREFByName("elevator test host"), Host->GetRef());
        static constexpr char strings[] = "\0elevator test host\0TestElevatorPanelCall";
        auto wire = ElevatorLevelWirePrefix(strings, 2);
        AppendElevatorBytes<uint8_t>(wire, ZPackedStream::TAG_Int32);
        AppendElevatorBytes<uint32_t>(wire, 0xFEDCBA98u);
        AppendElevatorBytes<uint8_t>(wire, ZPackedStream::TAG_String);
        AppendElevatorBytes<uint32_t>(wire, 0); // Empty virtual Targets reference, not a container.
        AppendElevatorBytes<uint8_t>(wire, ZPackedStream::TAG_String);
        AppendElevatorBytes<uint32_t>(wire, 1); // House follows the virtual setter.
        AppendElevatorBytes<uint8_t>(wire, ZPackedStream::TAG_String);
        AppendElevatorBytes<uint32_t>(wire, 2); // ZMsg follows the house reference.
        ElevatorPackedBytes bytes(std::move(wire));
        ZPackedInput input(&bytes);
        panel->LoadObject(input);
        EXPECT_EQ(bytes.Offset, bytes.Bytes.size());
        EXPECT_EQ(panel->m_rSound, 0xFEDCBA98u);
        EXPECT_EQ(panel->m_pTargetList, nullptr);
        EXPECT_EQ(panel->m_Targets.Count(), 0);
        EXPECT_EQ(panel->m_rElevatorHouse, Host->GetRef());
        EXPECT_EQ(panel->m_dwCallMsg.m_Value,
            EngineData().RegisterZMsg("TestElevatorPanelCall", 0, __FILE__, __LINE__));
        EXPECT_EQ(panel->m_pBaseGeom, nullptr);
        input.End();
    }

    TEST_F(ElevatorHouseTest, ShaftHouseReferenceRoundTripsOnlyInSavedGames)
    {
        auto* sourceEvent = ZBaseConRout::GetFactory().Create("ElevatorShaft");
        ASSERT_NE(sourceEvent, nullptr);
        Events.push_back(sourceEvent);
        auto* targetEvent = ZBaseConRout::GetFactory().Create("ElevatorShaft");
        ASSERT_NE(targetEvent, nullptr);
        Events.push_back(targetEvent);
        auto* source = dynamic_cast<CElevatorShaft*>(sourceEvent);
        auto* target = dynamic_cast<CElevatorShaft*>(targetEvent);
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_rElevatorHouse = Host->GetRef();
        target->m_rElevatorHouse = Root->GetRef();
        ASSERT_NE(source->m_rElevatorHouse, target->m_rElevatorHouse);
        RTP::ZPropertyInfo own{CElevatorShaft::Info.First, nullptr, nullptr};
        ElevatorStream<true> output(ISerializerStream::CONTENT_SavedGame);
        RTP::SaveSerializable(source, &own, output);
        EXPECT_EQ(output.Numbers, (std::vector<double>{static_cast<double>(Host->GetRef())}));
        EXPECT_EQ(output.Names, (std::vector<std::string>{"<anonymous>"}));
        EXPECT_EQ(output.Types, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_UInt32}));
        EXPECT_EQ(output.Footers, output.Types);
        EXPECT_TRUE(output.Strings.empty());
        EXPECT_TRUE(output.Counts.empty());

        ElevatorStream<false> input(ISerializerStream::CONTENT_SavedGame);
        input.Numbers = output.Numbers;
        RTP::LoadSerializable(target, &own, input);
        EXPECT_EQ(target->m_rElevatorHouse, source->m_rElevatorHouse);
        EXPECT_EQ(input.NumberCursor, input.Numbers.size());
        EXPECT_EQ(input.Names, output.Names);
        EXPECT_EQ(input.Types, output.Types);
        EXPECT_EQ(input.Footers, input.Types);
        EXPECT_EQ(input.StringCursor, 0u);
        EXPECT_EQ(input.CountCursor, 0u);

        target->m_rElevatorHouse = Root->GetRef();
        ElevatorStream<false> level(ISerializerStream::CONTENT_LevelFile);
        RTP::LoadSerializable(target, &own, level);
        EXPECT_EQ(target->m_rElevatorHouse, Root->GetRef());
        EXPECT_TRUE(level.Names.empty());
        EXPECT_TRUE(level.Types.empty());
        EXPECT_TRUE(level.Footers.empty());
        EXPECT_EQ(level.NumberCursor, 0u);
        EXPECT_EQ(level.StringCursor, 0u);
        EXPECT_EQ(level.CountCursor, 0u);
    }

    TEST_F(ElevatorHouseTest, LevelPropertyLoadUsesIndependentWireAndDoesNotRunInit)
    {
        auto* elevator = Event();
        ASSERT_NE(elevator, nullptr);
        Seed(*elevator);
        elevator->m_fSpeed = -99.0f;
        elevator->m_iShortDistance = -99;
        elevator->m_iStartSound = elevator->m_iMovingSound = elevator->m_iStopSound = 0;
        elevator->m_rSoundEmitter = 0;
        elevator->m_eElevatorType = E_NORMAL;
        // Deliberately omit the base chain: this is the class's level property wire,
        // specified independently of SaveObject (which cannot save level ZMsg data).
        RTP::ZPropertyInfo own{CElevatorHouse::Info.First, nullptr, nullptr};
        ElevatorStream<false> input(ISerializerStream::CONTENT_LevelFile);
        input.Numbers = {8.5, 17, 0xFEDCBA98u, 102, 103, E_FOODELEVATOR};
        input.Counts = {1, 1};
        input.Strings = {"elevator test host", "elevator test host", "TestElevatorMove", "TestElevatorStop",
            "elevator test host"};
        RTP::LoadSerializable(elevator, &own, input);
        EXPECT_FLOAT_EQ(elevator->m_fSpeed, 8.5f);
        EXPECT_EQ(elevator->m_iShortDistance, 17);
        ASSERT_EQ(elevator->m_Doors.Count(), 1u);
        ASSERT_EQ(elevator->m_Buttons.Count(), 1u);
        EXPECT_EQ(*elevator->m_Doors.begin(), Host->GetRef());
        EXPECT_EQ(*elevator->m_Buttons.begin(), Host->GetRef());
        EXPECT_EQ(elevator->m_dwMoveToMsg.m_Value,
            EngineData().RegisterZMsg("TestElevatorMove", 0, __FILE__, __LINE__));
        EXPECT_EQ(elevator->m_dwStopMsg.m_Value,
            EngineData().RegisterZMsg("TestElevatorStop", 0, __FILE__, __LINE__));
        EXPECT_EQ(elevator->m_iStartSound, 0xFEDCBA98u);
        EXPECT_EQ(elevator->m_iMovingSound, 102u);
        EXPECT_EQ(elevator->m_iStopSound, 103u);
        EXPECT_EQ(elevator->m_rSoundEmitter, Host->GetRef());
        EXPECT_EQ(elevator->m_eElevatorType, E_FOODELEVATOR);
        EXPECT_EQ(input.NumberCursor, input.Numbers.size());
        EXPECT_EQ(input.CountCursor, input.Counts.size());
        EXPECT_EQ(input.StringCursor, input.Strings.size());
        EXPECT_EQ(input.Names, std::vector<std::string>(11, "<anonymous>"));
        EXPECT_EQ(input.Types, (std::vector<ISerializerStream::EPropertyType>{
            ISerializerStream::PT_Float32, ISerializerStream::PT_Int32,
            ISerializerStream::PT_String, ISerializerStream::PT_String,
            ISerializerStream::PT_String, ISerializerStream::PT_String,
            ISerializerStream::PT_UInt32, ISerializerStream::PT_UInt32,
            ISerializerStream::PT_UInt32, ISerializerStream::PT_String, ISerializerStream::PT_Enum}));
        EXPECT_EQ(input.Footers, input.Types);
        EXPECT_EQ(input.Objects, 0u);
        EXPECT_TRUE(input.Arrays.empty());
        EXPECT_EQ(elevator->m_pBaseGeom, nullptr);
        EXPECT_FLOAT_EQ(elevator->m_TimerInterval, 0.75f);
        EXPECT_FLOAT_EQ(elevator->m_fWaitTime, 7.25f);
        EXPECT_EQ(elevator->m_rMovingSound, 201u);
        EXPECT_EQ(elevator->m_rHiddenPanelAction, 203u);
        EXPECT_EQ(elevator->m_rMoveToLocation, 204u);
        EXPECT_EQ(elevator->m_CurrentRequest.rRequester, 501u);
        EXPECT_EQ(elevator->m_CurrentRequest.rTargetFloor, 502u);
        EXPECT_EQ(elevator->m_CurrentRequest.nDirection, 1);
        EXPECT_EQ(elevator->m_ReqManager.m_rElevatorHouse, 403u);
        EXPECT_EQ(elevator->m_tWaitStart.secs, 0x12345678);
        EXPECT_EQ(elevator->m_nHatchCellIdx, 63);
        EXPECT_FLOAT_EQ(elevator->m_fPivotDelta, -12.5f);
        EXPECT_TRUE(elevator->m_bMovementStarted);
        EXPECT_EQ(elevator->rActorRequester, 601u);
        EXPECT_EQ(elevator->rRequestedFloor, 602u);
        EXPECT_FLOAT_EQ(elevator->m_fDeltaY, -6.5f);
        EXPECT_EQ(elevator->m_eState, ES_MOVING_DOWN);
        EXPECT_EQ(elevator->m_eTmpState, ES_PAUSED);
        EXPECT_FALSE(elevator->m_bActive);
    }

    TEST_F(ElevatorHouseTest, RealTaggedPackedLevelBodyLoadsEmitterAsGeometryNameInsteadOfUInt32)
    {
        auto* elevator = Event();
        ASSERT_NE(elevator, nullptr);
        Seed(*elevator);
        elevator->m_fSpeed = -99.0f;
        elevator->m_iShortDistance = -99;
        elevator->m_iStartSound = elevator->m_iMovingSound = elevator->m_iStopSound = 0;
        elevator->m_rSoundEmitter = 0;
        elevator->m_eElevatorType = E_NORMAL;
        elevator->m_Doors.Add(Host->GetRef());
        elevator->m_Buttons.Add(Host->GetRef());
        ASSERT_EQ(EngineData().GetREFByName("elevator test host"), Host->GetRef());
        ASSERT_NE(Host->GetRef(), 0u);

        ElevatorPackedBytes bytes(ElevatorLevelWire());
        ZPackedInput input(&bytes);
        // Exercise the actual class Info through LoadObject, including level filters.
        // A Data_uint emitter callback asserts on the independently encoded TAG_String.
        elevator->LoadObject(input);
        EXPECT_EQ(bytes.Offset, bytes.Bytes.size());
        EXPECT_FLOAT_EQ(elevator->m_fSpeed, 8.5f);
        EXPECT_EQ(elevator->m_iShortDistance, 17);
        EXPECT_EQ(elevator->m_Doors.Count(), 0);
        EXPECT_EQ(elevator->m_Buttons.Count(), 0);
        EXPECT_EQ(elevator->m_dwMoveToMsg.m_Value,
            EngineData().RegisterZMsg("TestElevatorMove", 0, __FILE__, __LINE__));
        EXPECT_EQ(elevator->m_dwStopMsg.m_Value,
            EngineData().RegisterZMsg("TestElevatorStop", 0, __FILE__, __LINE__));
        EXPECT_EQ(elevator->m_iStartSound, 0xFEDCBA98u);
        EXPECT_EQ(elevator->m_iMovingSound, 102u);
        EXPECT_EQ(elevator->m_iStopSound, 103u);
        EXPECT_EQ(elevator->m_rSoundEmitter, Host->GetRef());
        EXPECT_EQ(elevator->m_eElevatorType, E_FOODELEVATOR);
        EXPECT_FLOAT_EQ(elevator->m_TimerInterval, 0.75f);
        EXPECT_FLOAT_EQ(elevator->m_fWaitTime, 7.25f);
        EXPECT_EQ(elevator->m_rMovingSound, 201u);
        EXPECT_EQ(elevator->m_eState, ES_MOVING_DOWN);
        EXPECT_FALSE(elevator->m_bActive);
        EXPECT_EQ(elevator->m_pBaseGeom, nullptr);
        input.End();
    }

    TEST_F(ElevatorHouseTest, InitUsesActualHostAndResetsRuntimeStateWithoutResettingConfiguration)
    {
        auto* elevator = Event(true);
        ASSERT_NE(elevator, nullptr);
        Seed(*elevator);
        elevator->m_Doors.Add(Host->GetRef());
        elevator->m_Buttons.Add(Host->GetRef());
        elevator->m_rtObservers.Add(Host->GetRef());
        sElevCell cell;
        cell.vCenter = {9.0f, 8.0f, 7.0f};
        cell.bReserved = true;
        elevator->m_sCells.Push(cell);
        elevator->m_ReqManager.m_RequestArray.Push(elevator->m_CurrentRequest);
        elevator->m_pAction = reinterpret_cast<ZAction*>(Host);
        elevator->m_pElevatorBound = reinterpret_cast<ZELEVATORBOUND*>(Host);
        ASSERT_EQ(elevator->m_pBaseGeom, Host);
        elevator->Init();
        EXPECT_EQ(elevator->m_eState, ES_STOPPED);
        EXPECT_EQ(elevator->m_rMovingSound, 0u);
        EXPECT_EQ(elevator->m_rMoveToLocation, 0u);
        EXPECT_TRUE(elevator->m_bActive);
        EXPECT_EQ(elevator->rActorRequester, 0u);
        EXPECT_EQ(elevator->rRequestedFloor, 0u);
        EXPECT_FLOAT_EQ(elevator->m_fDeltaY, 0.0f);
        EXPECT_EQ(elevator->m_CurrentRequest.rRequester, 0u);
        EXPECT_EQ(elevator->m_CurrentRequest.rTargetFloor, 0u);
        EXPECT_EQ(elevator->m_CurrentRequest.nDirection, 0);
        EXPECT_EQ(elevator->m_tWaitStart.secs, 0);
        EXPECT_EQ(elevator->m_ReqManager.m_rElevatorHouse, Host->GetRef());
        EXPECT_FLOAT_EQ(elevator->m_fSpeed, 3.0f);
        EXPECT_EQ(elevator->m_rMainDoor, 0u);
        EXPECT_EQ(elevator->m_rPanel, 0u);
        EXPECT_EQ(elevator->m_rHiddenPanelAction, 0u);
        EXPECT_EQ(elevator->m_pAction, nullptr);
        EXPECT_FALSE(elevator->m_bMovementStarted);
        EXPECT_EQ(elevator->m_pElevatorBound, nullptr);
        EXPECT_FLOAT_EQ(elevator->m_fWaitTime, 2.0f);
        EXPECT_EQ(elevator->m_nHatchCellIdx, -1);
        EXPECT_FLOAT_EQ(elevator->m_fPivotDelta, -1.0f);
        EXPECT_EQ(elevator->m_iShortDistance, 73);
        EXPECT_EQ(elevator->m_iStartSound, 0xF1234567u);
        EXPECT_EQ(elevator->m_iMovingSound, 102u);
        EXPECT_EQ(elevator->m_iStopSound, 103u);
        EXPECT_EQ(elevator->m_rSoundEmitter, 104u);
        EXPECT_EQ(elevator->m_Doors.Count(), 1u);
        EXPECT_EQ(elevator->m_Buttons.Count(), 1u);
        EXPECT_EQ(elevator->m_rtObservers.Count(), 1u);
        EXPECT_EQ(elevator->m_eTmpState, ES_PAUSED);
        EXPECT_FLOAT_EQ(elevator->m_vDestination.x, 1.25f);
        EXPECT_FLOAT_EQ(elevator->m_vDestination.y, -2.5f);
        EXPECT_FLOAT_EQ(elevator->m_vDestination.z, 3.75f);
        ASSERT_EQ(elevator->m_sCells.Count(), 1u);
        EXPECT_TRUE(*elevator->m_sCells.Get(0) == cell);
        ASSERT_EQ(elevator->m_ReqManager.m_RequestArray.Count(), 1u);
        EXPECT_EQ(elevator->m_ReqManager.m_RequestArray.Get(0)->rRequester, 501u);
        EXPECT_EQ(elevator->m_ReqManager.m_sHitmanRequest.rRequester, 401u);
    }

    TEST_F(ElevatorHouseTest, InitClampsOnlyNormalSpeedsAboveThree)
    {
        struct Case { EElevatorType Type; float Speed; float Expected; };
        for (const Case test : {Case{E_NORMAL, 8.5f, 3.0f}, Case{E_NORMAL, 3.0f, 3.0f},
            Case{E_NORMAL, 1.25f, 1.25f}, Case{E_NORMAL, -2.0f, -2.0f},
            Case{E_FOODELEVATOR, 8.5f, 8.5f}})
        {
            SCOPED_TRACE(test.Type);
            SCOPED_TRACE(test.Speed);
            auto* elevator = Event(true);
            ASSERT_NE(elevator, nullptr);
            Seed(*elevator);
            elevator->m_eElevatorType = test.Type;
            elevator->m_fSpeed = test.Speed;
            elevator->Init();
            EXPECT_FLOAT_EQ(elevator->m_fSpeed, test.Expected);
            EXPECT_EQ(elevator->m_eElevatorType, test.Type);
            EXPECT_EQ(elevator->m_eState, ES_STOPPED);
            EXPECT_EQ(elevator->m_ReqManager.m_rElevatorHouse, Host->GetRef());
        }
    }

    TEST_F(ElevatorHouseTest, SavedGameRoundTripIncludes50ManagerRequestsCurrentRequestAnd64Cells)
    {
        auto* source = Event();
        auto* target = Event(false, "ZGEOM_ElevatorHouse");
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        Seed(*source);
        Seed(*target);
        source->m_rtObservers.Add(0xF0000001u);
        source->m_rtObservers.Add(0xF0000002u);
        target->m_rtObservers.Add(999);
        for (uint32_t i = 0; i < 50; ++i)
        {
            sRequest request;
            request.rRequester = 0xF1000000u + i;
            request.rTargetFloor = 0xE1000000u + i;
            request.nDirection = static_cast<int32_t>(i % 3) - 1;
            source->m_ReqManager.m_RequestArray.Push(request);
        }
        for (uint32_t i = 0; i < 64; ++i)
        {
            sElevCell cell;
            cell.vCenter = {static_cast<float>(i) + 0.25f, -static_cast<float>(i), static_cast<float>(i) + 0.5f};
            cell.bReserved = (i % 2) != 0;
            cell.bOccupied = (i % 3) == 0;
            source->m_sCells.Push(cell);
        }
        // Level-only fields and nonserialized native pointers/references must survive loading.
        target->m_iShortDistance = -91;
        target->m_Doors.Add(Host->GetRef());
        target->m_Buttons.Add(Host->GetRef());
        target->m_dwMoveToMsg.m_Value = 0x1234;
        target->m_dwStopMsg.m_Value = 0x5678;
        target->m_iStartSound = 900;
        target->m_iMovingSound = 901;
        target->m_iStopSound = 902;
        target->m_rSoundEmitter = 903;
        target->m_eElevatorType = E_FOODELEVATOR;
        target->m_rPanel = 904;
        target->m_rMainDoor = 905;
        target->m_pElevatorBound = reinterpret_cast<ZELEVATORBOUND*>(Host);
        target->m_TimerInterval = 0.0f;
        target->m_fTimePassed.secs = 0;
        target->m_lRoutCases = 32;
        target->m_ClassCall = 1;
        target->m_fSpeed = -1.0f;
        target->m_fWaitTime = -1.0f;
        target->m_rMovingSound = 0;
        target->m_rHiddenPanelAction = 0;
        target->m_rMoveToLocation = 0;
        target->m_vDestination = {0.0f, 0.0f, 0.0f};
        target->m_pAction = reinterpret_cast<ZAction*>(Host);
        target->m_CurrentRequest.rRequester = 0;
        target->m_CurrentRequest.rTargetFloor = 0;
        target->m_CurrentRequest.nDirection = -1;
        target->m_ReqManager.m_sHitmanRequest.rRequester = 0;
        target->m_ReqManager.m_sHitmanRequest.rTargetFloor = 0;
        target->m_ReqManager.m_sHitmanRequest.nDirection = 1;
        target->m_ReqManager.m_rElevatorHouse = 0;
        target->m_tWaitStart.secs = 0;
        target->m_nHatchCellIdx = -1;
        target->m_fPivotDelta = 0.0f;
        target->m_bMovementStarted = false;
        target->rActorRequester = 0;
        target->rRequestedFloor = 0;
        target->m_fDeltaY = 0.0f;
        target->m_eState = ES_NOTINIT;
        target->m_eTmpState = ES_NOTINIT;
        target->m_bActive = true;
        const auto targetRef = target->GetRef();

        ElevatorStream<true> output(ISerializerStream::CONTENT_SavedGame);
        static_cast<ZSerializable*>(source)->SaveObject(output);
        std::vector<double> expected{0.75, 1234, 48, 0, 9.5, 7.25, 201,
            203, 204, 1.25, -2.5, 3.75, 0};
        for (uint32_t i = 0; i < 50; ++i)
        {
            expected.push_back(0xF1000000u + i);
            expected.push_back(0xE1000000u + i);
            expected.push_back(static_cast<int32_t>(i % 3) - 1);
        }
        expected.insert(expected.end(), {401, 402, -1, 403, 501, 502, 1, 0x12345678});
        for (uint32_t i = 0; i < 64; ++i)
            expected.insert(expected.end(), {i + 0.25, -static_cast<double>(i), i + 0.5,
                static_cast<double>((i % 2) != 0), static_cast<double>((i % 3) == 0)});
        expected.insert(expected.end(), {63, -12.5, 1, 601, 602, -6.5, ES_MOVING_DOWN, ES_PAUSED, 0});
        EXPECT_EQ(output.Numbers, expected);
        EXPECT_EQ(output.Counts, (std::vector<uint32_t>{2, 50, 64}));
        EXPECT_EQ(output.RawBlocks, (std::vector<std::vector<uint8_t>>{
            {0x01, 0x00, 0x00, 0xF0}, {0x02, 0x00, 0x00, 0xF0}}));
        EXPECT_EQ(output.RawOffsets, (std::vector<std::pair<size_t, size_t>>{{7, 1}, {7, 1}}));
        EXPECT_TRUE(output.Strings.empty());
        EXPECT_EQ(output.Objects, 1u);
        EXPECT_EQ(std::count(output.Types.begin(), output.Types.end(), ISerializerStream::PT_Object), 1);
        EXPECT_EQ(std::count(output.Types.begin(), output.Types.end(), ISerializerStream::PT_Enum), 2);
        EXPECT_EQ(output.Arrays, std::vector<uint32_t>(65, 3));
        EXPECT_EQ(output.ArrayEnds, 65u);
        EXPECT_EQ(output.Names.size(), 372u);
        ASSERT_GE(output.Names.size(), 4u);
        EXPECT_EQ((std::vector<std::string>(output.Names.begin(), output.Names.begin() + 4)),
            (std::vector<std::string>{"m_TimeInterval", "m_fTimePassed", "m_lRoutCases", "m_ClassCall"}));
        EXPECT_TRUE(std::all_of(output.Names.begin() + 4, output.Names.end(),
            [](const std::string& name) { return name == "<anonymous>"; }));

        ElevatorStream<false> input(ISerializerStream::CONTENT_SavedGame);
        input.Numbers = output.Numbers;
        input.Counts = output.Counts;
        input.RawBlocks = output.RawBlocks;
        input.RawOffsets = output.RawOffsets;
        input.Strings = output.Strings;
        static_cast<ZSerializable*>(target)->LoadObject(input);
        EXPECT_EQ(input.NumberCursor, expected.size());
        EXPECT_EQ(input.CountCursor, 3u);
        EXPECT_EQ(input.RawCursor, input.RawBlocks.size());
        EXPECT_EQ(input.StringCursor, 0u);
        EXPECT_EQ(input.Names, output.Names);
        EXPECT_EQ(input.Types, output.Types);
        EXPECT_EQ(input.Footers, output.Footers);
        EXPECT_EQ(input.Arrays, output.Arrays);
        EXPECT_EQ(input.Objects, 1u);
        EXPECT_FLOAT_EQ(target->m_TimerInterval, 0.75f);
        EXPECT_EQ(target->m_fTimePassed.secs, 1234);
        EXPECT_EQ(target->m_lRoutCases, 48u);
        EXPECT_EQ(target->m_ClassCall, 0u);
        EXPECT_FLOAT_EQ(target->m_fSpeed, 9.5f);
        EXPECT_FLOAT_EQ(target->m_fWaitTime, 7.25f);
        EXPECT_EQ(target->m_rMovingSound, 201u);
        ASSERT_EQ(target->m_rtObservers.Count(), 2u);
        auto observer = target->m_rtObservers.begin();
        EXPECT_EQ(*observer, 0xF0000001u);
        ++observer;
        EXPECT_EQ(*observer, 0xF0000002u);
        EXPECT_EQ(target->m_rHiddenPanelAction, 203u);
        EXPECT_EQ(target->m_rMoveToLocation, 204u);
        EXPECT_FLOAT_EQ(target->m_vDestination.x, 1.25f);
        EXPECT_FLOAT_EQ(target->m_vDestination.y, -2.5f);
        EXPECT_FLOAT_EQ(target->m_vDestination.z, 3.75f);
        EXPECT_EQ(target->m_pAction, nullptr);
        ASSERT_EQ(target->m_ReqManager.m_RequestArray.Count(), 50u);
        for (uint32_t i = 0; i < 50; ++i)
        {
            SCOPED_TRACE(i);
            EXPECT_TRUE(*target->m_ReqManager.m_RequestArray.Get(i) == *source->m_ReqManager.m_RequestArray.Get(i));
        }
        EXPECT_TRUE(target->m_ReqManager.m_sHitmanRequest == source->m_ReqManager.m_sHitmanRequest);
        EXPECT_EQ(target->m_ReqManager.m_rElevatorHouse, 403u);
        EXPECT_TRUE(target->m_CurrentRequest == source->m_CurrentRequest);
        EXPECT_EQ(target->m_tWaitStart.secs, 0x12345678);
        ASSERT_EQ(target->m_sCells.Count(), 64u);
        for (uint32_t i = 0; i < 64; ++i)
        {
            SCOPED_TRACE(i);
            EXPECT_TRUE(*target->m_sCells.Get(i) == *source->m_sCells.Get(i));
        }
        EXPECT_EQ(target->m_nHatchCellIdx, 63);
        EXPECT_FLOAT_EQ(target->m_fPivotDelta, -12.5f);
        EXPECT_TRUE(target->m_bMovementStarted);
        EXPECT_EQ(target->rActorRequester, 601u);
        EXPECT_EQ(target->rRequestedFloor, 602u);
        EXPECT_FLOAT_EQ(target->m_fDeltaY, -6.5f);
        EXPECT_EQ(target->m_eState, ES_MOVING_DOWN);
        EXPECT_EQ(target->m_eTmpState, ES_PAUSED);
        EXPECT_FALSE(target->m_bActive);
        EXPECT_EQ(target->GetRef(), targetRef);
        EXPECT_EQ(target->m_pBaseGeom, nullptr);
        EXPECT_EQ(target->m_iShortDistance, -91);
        EXPECT_EQ(target->m_Doors.Count(), 1u);
        EXPECT_EQ(target->m_Buttons.Count(), 1u);
        EXPECT_EQ(target->m_dwMoveToMsg.m_Value, 0x1234);
        EXPECT_EQ(target->m_dwStopMsg.m_Value, 0x5678);
        EXPECT_EQ(target->m_iStartSound, 900u);
        EXPECT_EQ(target->m_iMovingSound, 901u);
        EXPECT_EQ(target->m_iStopSound, 902u);
        EXPECT_EQ(target->m_rSoundEmitter, 903u);
        EXPECT_EQ(target->m_eElevatorType, E_FOODELEVATOR);
        EXPECT_EQ(target->m_rPanel, 904u);
        EXPECT_EQ(target->m_rMainDoor, 905u);
        EXPECT_EQ(target->m_pElevatorBound, reinterpret_cast<ZELEVATORBOUND*>(Host));
    }

    TEST_F(ElevatorHouseTest, SavedGameEmptyCountedArraysReplaceExistingEntries)
    {
        auto* source = Event();
        auto* target = Event();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        Seed(*source);
        Seed(*target);
        target->m_rtObservers.Add(123);
        target->m_ReqManager.m_RequestArray.Push(target->m_CurrentRequest);
        sElevCell stale;
        stale.bReserved = true;
        stale.bOccupied = true;
        target->m_sCells.Push(stale);
        ElevatorStream<true> output(ISerializerStream::CONTENT_SavedGame);
        static_cast<ZSerializable*>(source)->SaveObject(output);
        EXPECT_EQ(output.Counts, (std::vector<uint32_t>{0, 0, 0}));
        EXPECT_EQ(output.Objects, 1u);
        EXPECT_EQ(output.Arrays, (std::vector<uint32_t>{3}));
        ElevatorStream<false> input(ISerializerStream::CONTENT_SavedGame);
        input.Numbers = output.Numbers;
        input.Counts = output.Counts;
        static_cast<ZSerializable*>(target)->LoadObject(input);
        EXPECT_EQ(input.NumberCursor, output.Numbers.size());
        EXPECT_EQ(input.CountCursor, 3u);
        EXPECT_EQ(target->m_rtObservers.Count(), 0);
        EXPECT_EQ(target->m_ReqManager.m_RequestArray.Count(), 0u);
        EXPECT_EQ(target->m_sCells.Count(), 0u);
        EXPECT_TRUE(target->m_CurrentRequest == source->m_CurrentRequest);
        EXPECT_TRUE(target->m_ReqManager.m_sHitmanRequest == source->m_ReqManager.m_sHitmanRequest);
        EXPECT_EQ(target->m_nHatchCellIdx, 63);
        EXPECT_EQ(target->m_eState, ES_MOVING_DOWN);
    }
}
