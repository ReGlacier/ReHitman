#include <Tests/EngineFixture.h>
#include <BloodMoney/Game/Doors/CDoor.h>
#include <BloodMoney/Game/Doors/CDoorAnim.h>
#include <BloodMoney/Game/Doors/CSwingDoorAnim.h>
#include <BloodMoney/Game/Doors/CMatPosDoorAnim.h>
#include <Glacier/ZSTL/CHUNKFILE.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <BloodMoney/Game/Doors/CMultiDoor.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/ZUniMemory.h>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;
    using Bytes = std::vector<char>;

    template <typename T> void Append(Bytes& bytes, const T& value)
    {
        const auto* data = reinterpret_cast<const char*>(&value);
        bytes.insert(bytes.end(), data, data + sizeof(value));
    }

    template <typename T> void Field(Bytes& bytes, ZPackedStream::ETag tag, const T& value)
    {
        Append<uint8_t>(bytes, static_cast<uint8_t>(tag));
        Append(bytes, value);
    }

    Bytes Header(ISerializerStream::EContent content)
    {
        Bytes bytes;
        static constexpr char signature[] = "IOPacked v0.1";
        bytes.insert(bytes.end(), signature, signature + sizeof(signature));
        Append<uint8_t>(bytes, 0);
        Append<uint32_t>(bytes, ISerializerStream::TYPE_Tags | ISerializerStream::TYPE_StringTable);
        Append<uint32_t>(bytes, content);
        static constexpr char words[] = "\0door_key";
        Append<uint32_t>(bytes, 1);
        Append<uint32_t>(bytes, sizeof(words));
        bytes.insert(bytes.end(), words, words + sizeof(words));
        Append<uint32_t>(bytes, 0);
        return bytes;
    }

    struct Input final : ZInputStreamBase
    {
        const Bytes& Data;
        size_t Offset = 0;
        explicit Input(const Bytes& bytes) : Data(bytes) { m_ChangeEndianness = false; }
        uint32_t ReadRaw(char* address, uint32_t size) override
        {
            const auto count = (std::min)(size, static_cast<uint32_t>(Data.size() - Offset));
            if (count)
                std::memcpy(address, Data.data() + Offset, count);
            Offset += count;
            return count;
        }
        uint32_t ReadChangeEndianness(char* address, uint32_t size, uint32_t mask) override
        {
            uint32_t count = 0;
            while (count < size && Offset < Data.size())
            {
                address[count ^ mask] = Data[Offset++];
                ++count;
            }
            return count;
        }
    };

    struct FinishInput
    {
        ZPackedInput& Stream;
        ~FinishInput() { Stream.End(); }
    };

    template <typename T> class InspectDoor : public T
    {
    public:
        using CDoorBase::m_eDoorType;
        using CDoorBase::m_eLockPickable;
        using CDoorBase::m_eOpenDirection;
        using CDoorBase::m_ePenetrableBy;
        using CDoorBase::m_eShotResponse;
        using CDoorBase::m_eStartSoundState;
        using CDoorBase::m_eStopSoundState;
        using CDoorBase::m_eDoorState;
        using CDoorBase::m_eSoundState;
        using CDoorBase::m_fOpenTime;
        using CDoorBase::m_fNormalOpenTime;
        using CDoorBase::m_fSlowOpenTime;
        using CDoorBase::m_fPauseEnd;
        using CDoorBase::m_fPercentOpen;
        using CDoorBase::m_fPickLockProgress;
        using CDoorBase::m_fSwingStartTime;
        using CDoorBase::m_fSoundInsulation;
        using CDoorBase::m_Flags;
        using CDoorBase::m_lOpenedDirection;
        using CDoorBase::m_NearbyUser;
        using CDoorBase::m_sndOpen;
        using CDoorBase::m_sndOpened;
        using CDoorBase::m_sndClose;
        using CDoorBase::m_sndClosed;
        using CDoorBase::m_sndOpenLoop;
        using CDoorBase::m_sndCloseLoop;
        using CDoorBase::m_szKeyCard;
        using ZOpeningBase::m_bNotifyGate;
        using ZOpeningBase::m_nReferenceAxis;
        using T::CreateAnimations;
        using CDoorBase::SetPercentOpen;
    };

    class DoorPipeline : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousEvents = ZEventBuffer::m_Instance;
            EngineFixture::SetUp();
            Events = ZUniMemory::New<ZEventBuffer>(0x400);
            SysInterface().FrameTime.secs = 10240;
            SysInterface().DeltaFrameTime = 0.25f;
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Events);
            EngineFixture::TearDown();
            ZEventBuffer::m_Instance = PreviousEvents;
        }

        template <typename T> void LoadPCLevelChain()
        {
            InspectDoor<T> door;
            if constexpr (std::is_same_v<T, CDoor>)
                door.InitBaseConRout(&CDoor::CDoor_Producer.m_Data);
            else
                door.InitBaseConRout(&CMultiDoor::CMultiDoor_Producer.m_Data);
            auto bytes = Header(ISerializerStream::CONTENT_LevelFile);
            // Independent PC chain, 0x80C034 / 0x80C1C4; NOT emitted from RTP metadata.
            Field<uint32_t>(bytes, ZPackedStream::TAG_Enum, 2); // InitialDoorState: locked
            for (uint8_t value : {0, 1, 1, 0, 1}) // AutoClose..KeyHole
                Field<uint8_t>(bytes, ZPackedStream::TAG_Bool, value);
            Field<uint8_t>(bytes, ZPackedStream::TAG_Bool, 1); // NotifyGate, not a float
            Field<uint32_t>(bytes, ZPackedStream::TAG_Enum, 3); // OpenDirection
            Field<uint32_t>(bytes, ZPackedStream::TAG_Int32, 11); // sndOpen
            Field<uint32_t>(bytes, ZPackedStream::TAG_Int32, 12); // sndClose
            Field<uint32_t>(bytes, ZPackedStream::TAG_String, 1); // key filename
            Field<uint32_t>(bytes, ZPackedStream::TAG_Enum, 2); // lockpick
            Field<uint32_t>(bytes, ZPackedStream::TAG_Enum, 2); // shot response
            for (uint32_t value : {13u, 14u, 15u, 16u}) // closed, opened, open/close loops
                Field<uint32_t>(bytes, ZPackedStream::TAG_Int32, value);
            Field<uint32_t>(bytes, ZPackedStream::TAG_Enum, 1); // start sound
            Field<uint32_t>(bytes, ZPackedStream::TAG_Enum, 0); // stop sound
            Field<uint32_t>(bytes, ZPackedStream::TAG_Enum, 1); // door type
            Field<float>(bytes, ZPackedStream::TAG_Float32, 0.375f); // only level float
            Field<uint32_t>(bytes, ZPackedStream::TAG_Enum, 2); // penetrable
            const auto sentinelOffset = bytes.size();
            Field<uint32_t>(bytes, ZPackedStream::TAG_Container, 0x12345678);
            Input raw(bytes);
            ZPackedInput input(&raw);
            FinishInput finish{input};
            auto properties = door.GetProperties();
            properties.Super = nullptr; // isolate own metadata from inherited scene state
            RTP::LoadSerializable(&door, &properties, input);
            EXPECT_EQ(raw.Offset, sentinelOffset);
            EXPECT_TRUE(door.IsLocked());
            bool value = true;
            door.GetAutoClose(value); EXPECT_FALSE(value);
            door.GetHideAction(value); EXPECT_TRUE(value);
            door.GetIgnoreBlockObj(value); EXPECT_TRUE(value);
            door.GetSyncSound(value); EXPECT_FALSE(value);
            door.GetKeyHole(value); EXPECT_TRUE(value);
            EXPECT_TRUE(door.m_bNotifyGate);
            EXPECT_EQ(door.m_eOpenDirection, EOpenDirection::Out);
            EXPECT_EQ(door.m_sndOpen, 11u);
            EXPECT_EQ(door.m_sndClose, 12u);
            EXPECT_STREQ(door.m_szKeyCard.c_str(), "door_key");
            EXPECT_EQ(door.m_eLockPickable, ELockPickable::Easy);
            EXPECT_EQ(door.m_eShotResponse, EShotResponse::Unlock);
            EXPECT_EQ(door.m_sndClosed, 13u);
            EXPECT_EQ(door.m_sndOpened, 14u);
            EXPECT_EQ(door.m_sndOpenLoop, 15u);
            EXPECT_EQ(door.m_sndCloseLoop, 16u);
            EXPECT_EQ(door.m_eStartSoundState, ESoundState::Parallel);
            EXPECT_EQ(door.m_eStopSoundState, ESoundState::Serial);
            EXPECT_EQ(door.m_eDoorType, EDoorType::MatPosAnim);
            EXPECT_FLOAT_EQ(door.m_fSoundInsulation, 0.375f);
            EXPECT_EQ(door.m_ePenetrableBy, EPenetrableBy::UpgradedAmmo);
            EXPECT_FLOAT_EQ(door.m_fOpenTime, 0.1f);
            EXPECT_FLOAT_EQ(door.m_fNormalOpenTime, 0.1f);
            EXPECT_FLOAT_EQ(door.m_fSlowOpenTime, 0.1f);
            uint32_t sentinel = 0;
            input.ExchangeContainer(ZToken::Void, &sentinel);
            EXPECT_EQ(sentinel, 0x12345678u);
            EXPECT_EQ(raw.Offset, bytes.size());
        }
    private:
        ZEventBuffer* PreviousEvents = nullptr;
        ZEventBuffer* Events = nullptr;
    };

    class DoorPrims final : public ZPrimControlWintel
    {
    public:
        DoorPrims() : ZPrimControlWintel(false) {}

        void Set(uint32_t prim, uint16_t type, uint32_t flags, uint32_t entries, uint32_t next = 0)
        {
            std::memcpy(Data[prim] + 0x2, &type, sizeof(type));
            std::memcpy(Data[prim] + 0x34, &flags, sizeof(flags));
            std::memcpy(Data[prim] + 0x8, &next, sizeof(next));
            Entries[prim] = entries;
            Next[prim] = next;
        }
        const void* GetPrimData(uint32_t prim) const override
        {
            DataCalls.push_back(prim);
            return Data[prim];
        }
        uint32_t GetNumEntries(uint32_t prim, uint32_t flags) override
        {
            EXPECT_EQ(flags, 1u);
            EntryCalls.push_back(prim);
            return Entries[prim];
        }
        uint32_t GetSubPrim(uint32_t prim, uint32_t index) override
        {
            EXPECT_EQ(index, 1u);
            SubCalls.push_back(prim);
            if (UseNativeSubPrims)
                return ZPrimControlBase::GetSubPrim(prim, index);
            return Next[prim];
        }
        // Independent PC runtime record bytes; deliberately not a packed SPrimObject.
        uint8_t Data[8][0x38]{};
        uint32_t Entries[8]{};
        uint32_t Next[8]{};
        bool UseNativeSubPrims = false;
        mutable std::vector<uint32_t> DataCalls;
        std::vector<uint32_t> EntryCalls;
        std::vector<uint32_t> SubCalls;
    };

    // Same empty, valid material stream used by RH4MovementIntegration.
    struct DoorMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};

        DoorMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(DoorMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(DoorMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(DoorMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(DoorMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(DoorMaterials, Data);
        }
    };

    class DoorGame final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
    };

    class DoorMovementPlayer final : public ZPlayer
    {
    public:
        DoorMovementPlayer(const char* name, ZBaseGeom* base) : ZPlayer(name, base)
        {
            // Complete the normal IK lifecycle without running full scene ClassInit.
            ZIKLNKOBJ::CreateActionDispatcher();
        }
        void ControlBody() override {}
        void GetCenterMatPos(float* matrix, float* position) override
        {
            ZMat3x3 identity;
            identity.Reset();
            std::memcpy(matrix, identity.data, sizeof(identity.data));
            position[0] = position[1] = position[2] = 0.0f;
        }
        void SendCommand(ZMSGID message, void* data, ZGEOM* target) override
        {
            EXPECT_EQ(message, static_cast<ZMSGID>(CDoorAnim::m_msgMoveModify));
            ++Calls;
            Target = target;
            auto& notify = *static_cast<ZMoveNotify*>(data);
            Notification = notify;
            notify.m_bDeny = Deny;
            notify.m_t = Fraction;
        }
        ZMoveNotify Notification;
        ZGEOM* Target = nullptr;
        int Calls = 0;
        bool Deny = true;
        float Fraction = 0.25f;
    };

    class DoorMatPosGeom final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        CHUNKFILE* GetChunkData(int name) const override
        {
            return name == 1262836051 ? Clip : ZSTDOBJ::GetChunkData(name);
        }
        CHUNKFILE* Clip = nullptr;
    };

    class DoorMovementAnim final : public CDoorAnim
    {
    public:
        using CDoorAnim::CDoorAnim;
        float GetAnimationTime() const override { return 1.0f; }
        float CheckAnimate(float, float) override { return 1.0f; }
        void Animate(float) override {}
    };

    // ZGeomBuffer owns this fixture's event buffer; DoorPipeline's standalone
    // buffer would be a second owner whose destructor sees the wrong singleton.
    class DoorCollisionPipeline : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousRender = g_pRenderDll;
            PreviousGame = g_pGameData;
            PreviousMoveMessage = CDoorAnim::m_msgMoveModify.m_MessageID;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousContactDust = ZIKLNKOBJ::ContactDepris;
            PreviousContactSound = ZLNKWHANDS::m_MaterialProperty_SoundContact;
            PreviousSoundMaterial = ZLNKWHANDS::m_MaterialProperty_SoundMaterial;
            PreviousCutSequenceEnd = ZLNKWHANDS::s_msgCutSequenceEnd;
            PreviousStaticAnimations = ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 10240;
            SysInterface().DeltaFrameTime = 0.25f;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x40000, 4096, 0x10000);
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Prims = ZUniMemory::New<DoorPrims>();
            Render->m_pPrimControl = Prims;
            g_pRenderDll = Render;
            Game = ZUniMemory::New<DoorGame>();
            g_pGameData = Game;
            CDoorAnim::m_msgMoveModify.m_MessageID = 0x777;
        }
        void TearDown() override
        {
            EXPECT_EQ(ZEventBuffer::m_Instance, EngineData().m_pGeomBuffer->m_pEventBuffer);
            Game->m_apPlayerIndex[0] = nullptr;
            for (auto* base : Bases)
            {
                if (base->IsDerivedFrom<ZGROUP>())
                {
                    auto* group = static_cast<ZGROUP*>(base->GetGeom());
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
                base->m_pParent = nullptr;
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
            }
            while (!Bases.empty())
                DestroyLastGeom();
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            EXPECT_EQ(ZEventBuffer::m_Instance, EngineData().m_pGeomBuffer->m_pEventBuffer);
            Render->m_pPrimControl = nullptr;
            ZUniMemory::Delete(Prims);
            ZUniMemory::Delete(Render);
            g_pRenderDll = PreviousRender;
            CDoorAnim::m_msgMoveModify.m_MessageID = PreviousMoveMessage;
            // EngineData destroys ZGeomBuffer and its active event buffer first.
            // Restore the enclosing context only after those owners are gone.
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousContactDust;
            ZLNKWHANDS::m_MaterialProperty_SoundContact = PreviousContactSound;
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial = PreviousSoundMaterial;
            ZLNKWHANDS::s_msgCutSequenceEnd = PreviousCutSequenceEnd;
            ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS = PreviousStaticAnimations;
        }
        ZBaseGeom* AllocateBase()
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            base->m_lControl = 0x20;
            base->m_vSize = ZVector3(1.0f, 1.0f, 1.0f);
            return base;
        }
        ZBaseGeom* MakeBase()
        {
            auto* base = AllocateBase();
            Bases.push_back(base);
            return base;
        }
        void DestroyLastGeom()
        {
            auto* base = Bases.back();
            Bases.pop_back();
            if (base->GetGeom() == Game->GetPlayer(0))
                Game->m_apPlayerIndex[0] = nullptr;
            base->m_lControl |= 0x80000000u;
            if (base->GetGeom())
                ZUniMemory::Delete(base->GetGeom());
            base->m_pExtraGeom = nullptr;
            base->~ZBaseGeom();
        }
        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = AllocateBase();
            auto* geom = ZUniMemory::New<T>(name, base);
            // A throwing geom constructor unwinds ZGEOM, which frees its base.
            // Only successfully constructed objects belong in fixture teardown.
            Bases.push_back(base);
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
            }
            return geom;
        }
        DoorMovementPlayer* MakePlayer()
        {
            auto* player = MakeGeom<DoorMovementPlayer>("door_player");
            Game->m_apPlayerIndex[0] = player;
            return player;
        }
        DoorPrims* Prims = nullptr;
    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        decltype(ZGeomEventList::m_pGeomEventListBuffers) PreviousLists = nullptr;
        decltype(ZGeomBuffer::m_lDeleteGeomType) PreviousDeleteType{};
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        ZGameData* PreviousGame = nullptr;
        uint32_t PreviousMoveMessage = 0;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousContactDust{};
        TAudioPropertyID PreviousContactSound{};
        TAudioPropertyID PreviousSoundMaterial{};
        ZMSGID PreviousCutSequenceEnd{};
        bool PreviousStaticAnimations = false;
        DoorMaterials MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        ZRenderBaseDll* Render = nullptr;
        DoorGame* Game = nullptr;
        std::vector<ZBaseGeom*> Bases;
    };

    TEST_F(DoorCollisionPipeline, GeomBufferOwnsTheActiveEventBuffer)
    {
        ASSERT_NE(EngineData().m_pGeomBuffer, nullptr);
        ASSERT_NE(EngineData().m_pGeomBuffer->m_pEventBuffer, nullptr);
        EXPECT_EQ(ZEventBuffer::m_Instance, EngineData().m_pGeomBuffer->m_pEventBuffer);
        EXPECT_EQ(&ZEventBuffer::Instance(), EngineData().m_pGeomBuffer->m_pEventBuffer);
    }

    TEST_F(DoorCollisionPipeline, NativeLinkedSubPrimTraversalResolvesHandlesRatherThanStepNumbers)
    {
        Prims->Set(1, 4, 0, 0, 2); // Unrelated record at the ordinal used by VerifyCollision.
        Prims->Set(3, 0, 0, 0, 5);
        Prims->Set(5, 6, 0, 0, 7);
        Prims->Set(7, 0, 0, 0);
        EXPECT_EQ(Prims->ZPrimControlBase::GetSubPrim(3, 0), 3);
        EXPECT_EQ(Prims->ZPrimControlBase::GetSubPrim(3, 1), 5);
        EXPECT_EQ(Prims->ZPrimControlBase::GetSubPrim(3, 2), 7);
        EXPECT_EQ(Prims->ZPrimControlBase::GetSubPrim(3, 3), 0);
        EXPECT_EQ(Prims->ZPrimControlBase::GetSubPrim(3, 4), 0);
        EXPECT_EQ(Prims->ZPrimControlBase::GetSubPrim(7, 1), 0);
        EXPECT_EQ(Prims->ZPrimControlBase::GetSubPrim(0, 1), 0);
    }

    TEST_F(DoorCollisionPipeline, ObjectHeaderSelectionThenNativeChainDoesNotReadTheOrdinalHandle)
    {
        auto* base = MakeGeom<ZSTDOBJ>("header_door_collision")->BaseGeom();
        base->m_lPrim = 3;
        Prims->UseNativeSubPrims = true;
        Prims->Set(1, 4, 0, 0, 2);
        Prims->Set(3, 7, 0, 0);
        Prims->Set(5, 0, 0x20, 128);
        Prims->Set(7, 6, 0x20, 128);
        const uint32_t count = 2;
        const uint32_t tableHandle = 4;
        const uint32_t objects[] = {5, 7};
        std::memcpy(Prims->Data[3] + 0x14, &count, sizeof(count));
        std::memcpy(Prims->Data[3] + 0x18, &tableHandle, sizeof(tableHandle));
        std::memcpy(Prims->Data[4], objects, sizeof(objects));
        EXPECT_EQ(Prims->ZPrimControlBase::GetSubPrim(3, 0), 5);
        EXPECT_EQ(Prims->ZPrimControlBase::GetSubPrim(3, 1), 7);
        EXPECT_EQ(Prims->ZPrimControlBase::GetSubPrim(3, 2), 0);
        Prims->DataCalls.clear();
        CDoorBase::VerifyCollision(base);
        EXPECT_EQ(Prims->EntryCalls, (std::vector<uint32_t>{7}));
        EXPECT_EQ(Prims->SubCalls, (std::vector<uint32_t>{3, 7}));
        for (const auto handle : Prims->DataCalls)
            EXPECT_NE(handle, 1);
    }

    TEST_F(DoorCollisionPipeline, VerifyCollisionWalksTheRealLinkedSubPrimImplementation)
    {
        auto* base = MakeGeom<ZSTDOBJ>("native_door_collision")->BaseGeom();
        base->m_lPrim = 3;
        Prims->UseNativeSubPrims = true;
        Prims->Set(1, 4, 0, 0, 2);
        Prims->Set(3, 0, 0x20, 128, 5);
        Prims->Set(5, 6, 0x20, 257);
        CDoorBase::VerifyCollision(base);
        EXPECT_EQ(Prims->EntryCalls, (std::vector<uint32_t>{3, 5}));
        EXPECT_EQ(Prims->SubCalls, (std::vector<uint32_t>{3, 5}));
        EXPECT_EQ(base->m_lControl & 0x20u, 0);
    }

    TEST_F(DoorCollisionPipeline, RuntimeCollisionFlagsAcceptOnlyTypesZeroAndSix)
    {
        for (uint16_t type : {0, 6, 1, 5, 7, 0xFFFF})
        {
            Prims->Set(1, type, 0xA5A50020u, 0);
            EXPECT_EQ(Prims->GetCollisionFlags(1), type == 0 || type == 6 ? 0xA5A50020u : 0u);
        }
        EXPECT_EQ(Prims->DataCalls.size(), 6u);
    }

    TEST_F(DoorCollisionPipeline, CollisionWalkSkipsUnflaggedAndUnsupportedPrimsAndAccepts128)
    {
        auto* base = MakeBase();
        base->m_lPrim = 1;
        Prims->Set(1, 0, 0, 999, 2);
        Prims->Set(2, 1, 0x20, 999, 3);
        Prims->Set(3, 6, 0x20, 128);
        EXPECT_NO_THROW(CDoorBase::VerifyCollision(base));
        EXPECT_EQ(base->m_lControl & 0x20u, 0x20u);
        EXPECT_EQ(Prims->EntryCalls, (std::vector<uint32_t>{3}));
        EXPECT_EQ(Prims->SubCalls, (std::vector<uint32_t>{1, 2, 3}));
    }

    TEST_F(DoorCollisionPipeline, Collision129And256KeepTheBitAndReturnBeforeFollowingSubprim)
    {
        auto* base = MakeGeom<ZSTDOBJ>("door_collision")->BaseGeom();
        base->m_lPrim = 1;
        for (uint32_t entries : {129u, 256u})
        {
            Prims->Set(1, 0, 0x20, entries, 2);
            Prims->Set(2, 6, 0x20, 257);
            EXPECT_NO_THROW(CDoorBase::VerifyCollision(base));
            EXPECT_EQ(base->m_lControl & 0x20u, 0x20u);
        }
        EXPECT_TRUE(Prims->SubCalls.empty());
        EXPECT_EQ(Prims->DataCalls, (std::vector<uint32_t>{1, 1}));
    }

    TEST_F(DoorCollisionPipeline, Collision257ClearsOnlyCollisionBitAndContinuesWalking)
    {
        auto* base = MakeGeom<ZSTDOBJ>("door_collision")->BaseGeom();
        base->m_lControl = 0xA0;
        base->m_lPrim = 1;
        Prims->Set(1, 6, 0x20, 257, 2);
        Prims->Set(2, 0, 0x20, 128);
        EXPECT_NO_THROW(CDoorBase::VerifyCollision(base));
        EXPECT_EQ(base->m_lControl, 0x80u);
        EXPECT_EQ(Prims->EntryCalls, (std::vector<uint32_t>{1, 2}));
        EXPECT_EQ(Prims->SubCalls, (std::vector<uint32_t>{1, 2}));
    }

    TEST_F(DoorCollisionPipeline, CollisionAbove128RequiresOriginalExtraGeomBeforeChangingControl)
    {
        auto* base = MakeBase();
        base->m_lPrim = 1;
        for (uint32_t entries : {129u, 256u, 257u})
        {
            Prims->Set(1, 0, 0x20, entries);
            EXPECT_THROW(CDoorBase::VerifyCollision(base), std::runtime_error);
            EXPECT_EQ(base->m_lControl & 0x20u, 0x20u);
        }
        EXPECT_TRUE(Prims->SubCalls.empty());
    }

    TEST_F(DoorCollisionPipeline, GroupCollisionChecksOwnersExtraGeomNotTheSelectedChilds)
    {
        auto* group = MakeGeom<ZGROUP>("door_group");
        auto* child = MakeBase();
        child->m_lPrim = 1;
        child->m_pParent = group->BaseGeom();
        group->m_pGroupFirst = group->m_pGroupLast = child;
        group->m_NrAttachGeom = 1;
        Prims->Set(1, 0, 0x20, 257);
        EXPECT_NO_THROW(CDoorBase::VerifyCollision(group->BaseGeom()));
        EXPECT_EQ(child->m_lControl & 0x20u, 0u);
        EXPECT_EQ(group->BaseGeom()->m_lControl & 0x20u, 0x20u);
    }

    TEST_F(DoorCollisionPipeline, CollisionRequiresASelectedObjectAndStillExaminesInitialZeroPrim)
    {
        auto* group = MakeGeom<ZGROUP>("empty_door");
        EXPECT_THROW(CDoorBase::VerifyCollision(group->BaseGeom()), std::runtime_error);
        EXPECT_TRUE(Prims->DataCalls.empty());
        auto* base = MakeBase();
        Prims->Set(0, 0, 0, 0);
        EXPECT_NO_THROW(CDoorBase::VerifyCollision(base));
        EXPECT_EQ(Prims->DataCalls, (std::vector<uint32_t>{0}));
        EXPECT_EQ(Prims->SubCalls, (std::vector<uint32_t>{0}));
    }

    TEST_F(DoorCollisionPipeline, PlayerConstructionAndCleanupKeepTheMaterialContextAlive)
    {
        auto* materials = &BS_Runtime::ZMaterialDescriptionDB::Instance();
        auto* player = MakePlayer();
        const auto ref = player->GetRef();
        EXPECT_EQ(g_pGameData->GetPlayer(0), player);
        EXPECT_EQ(player->m_pActionDispatcher, &player->m_StdActionDisplatcher);
        EXPECT_EQ(&BS_Runtime::ZMaterialDescriptionDB::Instance(), materials);
        DestroyLastGeom();
        EXPECT_EQ(g_pGameData->GetPlayer(0), nullptr);
        EXPECT_EQ(ZGeomBuffer::Instance().GeomRefToPtr(ref), nullptr);
        EXPECT_EQ(&BS_Runtime::ZMaterialDescriptionDB::Instance(), materials);
        EXPECT_EQ(ZEventBuffer::m_Instance, EngineData().m_pGeomBuffer->m_pEventBuffer);
    }

    TEST_F(DoorCollisionPipeline, DeniedMovementUsesAngularFallbackForOppositeForwardVectors)
    {
        auto* player = MakePlayer();
        auto* base = MakeGeom<ZSTDOBJ>("animated_door")->BaseGeom();
        base->m_pParent = MakeBase();
        DoorMovementAnim animation(base, base);
        const ZMat3x3 oldMat(0, 0, 1, 0, 1, 0, 1, 0, 0);
        ZMat3x3 newMat(0, 0, -1, 0, 1, 0, -1, 0, 0);
        const ZVector3 oldPos(0, 0, 0);
        ZVector3 newPos(8, 4, 0);
        EXPECT_FLOAT_EQ(animation.CheckMovement(oldMat, oldPos, newMat, newPos), 0.25f);
        EXPECT_EQ(player->Calls, 1);
        EXPECT_EQ(player->Target, base->GetGeom());
        EXPECT_FLOAT_EQ(player->Notification.m_fWeight, 0.0f);
        EXPECT_EQ(newPos, ZVector3(2, 1, 0));
        // PC vmtmul (0x435ED0) gives local (-1,0,0): GetAngle(-1,0) = pi.
        // Pulling that angle by 1/4 rotates the forward vector by pi/4.
        EXPECT_NEAR(newMat.data[0], -0.70710678f, 0.000001f);
        EXPECT_NEAR(newMat.data[2], 0.70710678f, 0.000001f);
        EXPECT_NEAR(newMat.data[6], 0.70710678f, 0.000001f);
        EXPECT_NEAR(newMat.data[8], 0.70710678f, 0.000001f);
        EXPECT_FLOAT_EQ(newMat.data[4], 1.0f);
    }

    TEST_F(DoorCollisionPipeline, AngularFallbackRestoresSourceWhenInterpolatedUpVectorDegenerates)
    {
        auto* player = MakePlayer();
        player->Fraction = 0.5f;
        auto* base = MakeGeom<ZSTDOBJ>("animated_door")->BaseGeom();
        base->m_pParent = MakeBase();
        DoorMovementAnim animation(base, base);
        const ZMat3x3 oldMat(0, 0, 1, 0, 1, 0, 1, 0, 0);
        ZMat3x3 newMat(0, 0, -1, 0, -1, 0, 1, 0, 0);
        const ZVector3 oldPos(0, 0, 0);
        ZVector3 newPos(4, 0, 0);
        EXPECT_FLOAT_EQ(animation.CheckMovement(oldMat, oldPos, newMat, newPos), 0.5f);
        EXPECT_EQ(std::memcmp(newMat.data, oldMat.data, sizeof(oldMat.data)), 0);
        EXPECT_EQ(newPos, ZVector3(2, 0, 0));
    }

    TEST_F(DoorCollisionPipeline, AllowedMovementPreservesTheRequestedTransform)
    {
        auto* player = MakePlayer();
        player->Deny = false;
        auto* base = MakeGeom<ZSTDOBJ>("animated_door")->BaseGeom();
        base->m_pParent = MakeBase();
        DoorMovementAnim animation(base, base);
        const ZMat3x3 oldMat(0, 0, 1, 0, 1, 0, 1, 0, 0);
        const ZMat3x3 requested(0, 0, -1, 0, 1, 0, -1, 0, 0);
        ZMat3x3 newMat = requested;
        const ZVector3 oldPos(0, 0, 0);
        ZVector3 newPos(4, 0, 0);
        EXPECT_FLOAT_EQ(animation.CheckMovement(oldMat, oldPos, newMat, newPos), 1.0f);
        EXPECT_EQ(player->Calls, 1);
        EXPECT_EQ(std::memcmp(newMat.data, requested.data, sizeof(requested.data)), 0);
        EXPECT_EQ(newPos, ZVector3(4, 0, 0));
    }

    TEST_F(DoorCollisionPipeline, MovementDistanceTransformsParentSpacePositionWithoutApplyingDoorTwice)
    {
        auto* player = MakePlayer();
        player->Deny = false;
        auto* parent = MakeBase();
        parent->m_vPos = ZVector3(1000, 0, 0);
        auto* base = MakeGeom<ZSTDOBJ>("translated_door")->BaseGeom();
        base->m_pParent = parent;
        base->m_vPos = ZVector3(1000, 0, 0);
        DoorMovementAnim animation(base, base);
        ZMat3x3 oldMat;
        oldMat.Reset();
        ZMat3x3 newMat = oldMat;
        const ZVector3 oldPos(-1001, 0, 0);
        ZVector3 newPos(-1000, 0, 0);

        EXPECT_FLOAT_EQ(animation.CheckMovement(oldMat, oldPos, newMat, newPos), 1.0f);
        ASSERT_EQ(player->Calls, 1);
        EXPECT_EQ(player->Notification.m_p0, oldPos);
        EXPECT_EQ(player->Notification.m_p1, newPos);
        EXPECT_EQ(base->m_vPos, ZVector3(1000, 0, 0));
    }

    TEST_F(DoorCollisionPipeline, MovementDistanceDoesNotMistakeDistantDoorForNearbyPlayer)
    {
        auto* player = MakePlayer();
        auto* parent = MakeBase();
        parent->m_vPos = ZVector3(1000, 0, 0);
        auto* base = MakeGeom<ZSTDOBJ>("distant_door")->BaseGeom();
        base->m_pParent = parent;
        base->m_vPos = ZVector3(-1000, 0, 0);
        DoorMovementAnim animation(base, base);
        ZMat3x3 oldMat;
        oldMat.Reset();
        ZMat3x3 newMat = oldMat;
        const ZVector3 oldPos(-1, 0, 0);
        ZVector3 newPos(0, 0, 0);

        EXPECT_FLOAT_EQ(animation.CheckMovement(oldMat, oldPos, newMat, newPos), 1.0f);
        EXPECT_EQ(player->Calls, 0);
        EXPECT_EQ(newPos, ZVector3(0, 0, 0));
    }

    TEST_F(DoorCollisionPipeline, MatPosLeavesUseTheirOwnClosedBasisUnderTranslatedParents)
    {
        auto* buffer = static_cast<uint8_t*>(ZUniMemory::Allocate(96));
        std::memset(buffer, 0, 96);
        for (int offset : {0, 8, 32, 40})
        {
            buffer[offset] = 8;
            buffer[offset + 1] = 1;
        }
        const int16_t quaternions[8] = {32512, 0, 0, 0, 32512, 0, 0, 0};
        const float positions[6] = {3, 4, 5, 13, 4, 5};
        std::memcpy(buffer + 16, quaternions, sizeof(quaternions));
        std::memcpy(buffer + 48, positions, sizeof(positions));
        EngineData().m_pStaticBuffer = buffer;
        EngineData().m_lStaticBufferLength = 96;
        struct
        {
            CHUNKFILE Chunk;
            int ExtraData[7];
        } clip{};
        clip.Chunk.m_lTotalSize = 8 + 40;
        const int wire[10] = {2, 0, 25, 25, 0, 8, 16, 32, 40, 48};
        std::memcpy(&clip.Chunk.type, wire, sizeof(wire));

        auto* room = MakeBase();
        room->m_pParent = MakeBase();
        room->m_vPos = ZVector3(100, 0, 200);
        auto* leftParent = MakeBase();
        auto* rightParent = MakeBase();
        leftParent->m_pParent = rightParent->m_pParent = room;
        leftParent->m_vPos = ZVector3(-96, 0, 0);
        rightParent->m_vPos = ZVector3(96, 0, 0);
        auto* leftGeom = MakeGeom<DoorMatPosGeom>("left_matpos");
        auto* rightGeom = MakeGeom<DoorMatPosGeom>("right_matpos");
        leftGeom->Clip = rightGeom->Clip = &clip.Chunk;
        auto* left = leftGeom->BaseGeom();
        auto* right = rightGeom->BaseGeom();
        left->m_pParent = leftParent;
        right->m_pParent = rightParent;
        right->m_mMat = ZMat3x3(0, 0, -1, 0, 1, 0, -1, 0, 0);
        CMatPosDoorAnim leftAnim(left, left);
        CMatPosDoorAnim rightAnim(right, right);

        EXPECT_FLOAT_EQ(leftAnim.GetAnimationTime(), 1.0f);
        EXPECT_FLOAT_EQ(rightAnim.GetAnimationTime(), 1.0f);
        EXPECT_FLOAT_EQ(leftAnim.CheckAnimate(0.25f, 0.5f), 0.5f);
        EXPECT_FLOAT_EQ(rightAnim.CheckAnimate(0.25f, 0.5f), 0.5f);
        for (float time : {0.5f, -0.5f})
        {
            leftAnim.Animate(time);
            rightAnim.Animate(time);
            // (0.5 - 1/8192) seconds truncates to 511 ticks on PC.
            EXPECT_NEAR(left->m_vPos.x, 4.990234375f, 0.00001f);
            EXPECT_NEAR(right->m_vPos.x, -4.990234375f, 0.00001f);
            EXPECT_NEAR(left->m_vPos.y, 0.0f, 0.00001f);
            EXPECT_NEAR(right->m_vPos.z, 0.0f, 0.00001f);
            EXPECT_FLOAT_EQ(left->m_mMat.data[6], 1.0f);
            EXPECT_FLOAT_EQ(right->m_mMat.data[6], -1.0f);
        }
        leftAnim.Animate(0.0f);
        rightAnim.Animate(0.0f);
        EXPECT_EQ(left->m_vPos, ZVector3(0, 0, 0));
        EXPECT_EQ(right->m_vPos, ZVector3(0, 0, 0));
    }

    TEST_F(DoorCollisionPipeline, MultiDoorSwingDirectionUsesLocalVectorNotTranslatedWorldPoint)
    {
        auto* group = MakeGeom<ZGROUP>("translated_double_door");
        auto* owner = group->BaseGeom();
        owner->m_pParent = MakeBase();
        owner->m_mMat = ZMat3x3(-1, 0, 0, 0, 1, 0, 0, 0, 1);
        owner->m_vPos = ZVector3(-11701, 500, -1);
        auto* left = MakeGeom<ZSTDOBJ>("D03")->BaseGeom();
        auto* right = MakeGeom<ZSTDOBJ>("D04")->BaseGeom();
        left->m_pParent = right->m_pParent = owner;
        left->m_vPos = ZVector3(-96, 0, 0);
        right->m_vPos = ZVector3(96, 0, 0);
        left->m_vCen = ZVector3(46, 125, 0);
        right->m_vCen = ZVector3(-46, 125, 0);
        left->SetNext(right);
        right->SetPrev(left);
        group->m_pGroupFirst = left;
        group->m_pGroupLast = right;
        group->m_NrAttachGeom = 2;
        InspectDoor<CMultiDoor> door;
        door.m_pBaseGeom = group;
        door.m_nReferenceAxis = 2;
        door.CreateAnimations(EDoorType::Normal);
        door.SetPercentOpen(0.5f);

        // PC 0x5B89F7 calls inverse-vector 0x431970 before constructing each
        // animation. Scene/hinge translations cannot change that direction.
        EXPECT_NEAR(left->m_mMat.data[0], -0.70710678f, 0.000001f);
        EXPECT_NEAR(right->m_mMat.data[0], 0.70710678f, 0.000001f);
        EXPECT_NEAR(left->m_mMat.data[8], 0.70710678f, 0.000001f);
        EXPECT_NEAR(right->m_mMat.data[8], -0.70710678f, 0.000001f);
        EXPECT_EQ(left->m_vPos, ZVector3(-96, 0, 0));
        EXPECT_EQ(right->m_vPos, ZVector3(96, 0, 0));
        door.End();
        door.m_pBaseGeom = nullptr;
    }

    TEST_F(DoorCollisionPipeline, SwingLeavesRotateOppositelyAroundTheirStoredHinges)
    {
        auto* parent = MakeBase();
        auto* left = MakeGeom<ZSTDOBJ>("left_swing")->BaseGeom();
        auto* right = MakeGeom<ZSTDOBJ>("right_swing")->BaseGeom();
        left->m_pParent = right->m_pParent = parent;
        left->m_vPos = ZVector3(-96, 0, 0);
        right->m_vPos = ZVector3(96, 0, 0);
        left->m_vCen = ZVector3(46, 125, 0);
        right->m_vCen = ZVector3(-46, 125, 0);
        CSwingDoorAnim leftAnim(left, left, ZVector3(0, 0, 1));
        CSwingDoorAnim rightAnim(right, right, ZVector3(0, 0, 1));

        leftAnim.Animate(0.5f);
        rightAnim.Animate(0.5f);
        EXPECT_NEAR(left->m_mMat.data[0], -0.70710678f, 0.000001f);
        EXPECT_NEAR(right->m_mMat.data[0], 0.70710678f, 0.000001f);
        EXPECT_NEAR(left->m_mMat.data[2], 0.70710678f, 0.000001f);
        EXPECT_NEAR(right->m_mMat.data[2], 0.70710678f, 0.000001f);
        EXPECT_NEAR(left->m_mMat.data[8], 0.70710678f, 0.000001f);
        EXPECT_NEAR(right->m_mMat.data[8], -0.70710678f, 0.000001f);
        EXPECT_EQ(left->m_vPos, ZVector3(-96, 0, 0));
        EXPECT_EQ(right->m_vPos, ZVector3(96, 0, 0));

        leftAnim.Animate(0.0f);
        rightAnim.Animate(0.0f);
        EXPECT_NEAR(left->m_mMat.data[0], 0.0f, 0.000001f);
        EXPECT_NEAR(right->m_mMat.data[0], 0.0f, 0.000001f);
        EXPECT_FLOAT_EQ(left->m_mMat.data[6], 1.0f);
        EXPECT_FLOAT_EQ(right->m_mMat.data[6], 1.0f);
    }

    TEST_F(DoorPipeline, AngularPullHasIndependentAngleAndLengthFactorsAndSupportsTargetAliasing)
    {
        const ZVector3 source(0, 0, 2);
        const ZVector3 target(0, 0, -4);
        // PC 0x437DF0 builds rows (-1,0,0), (0,1,0), (0,0,-1).
        // vmtmul uses rows +6/+3/+0, hence local source (-1,0,0), angle pi.
        // Analytic world result: L * (-sin(pi*a), 0, cos(pi*a)), L = 2 + 2*l.
        struct Sample
        {
            float AngleFactor;
            float LengthFactor;
            float X;
            float Z;
            float Length;
        };
        const Sample samples[] = {
            {0.25f, 0.75f, -3.5f * 0.70710678f, 3.5f * 0.70710678f, 3.5f},
            {0.25f, 0.0f, -2.0f * 0.70710678f, 2.0f * 0.70710678f, 2.0f},
            {0.5f, 0.75f, -3.5f, 0.0f, 3.5f},
        };
        for (const auto& sample : samples)
        {
            SCOPED_TRACE(testing::Message() << "angle=" << sample.AngleFactor
                << ", length=" << sample.LengthFactor);
            ZVector3 separate;
            ZVector3 aliased = target;
            vangularpul(separate, source, target, sample.AngleFactor, sample.LengthFactor);
            vangularpul(aliased, source, aliased, sample.AngleFactor, sample.LengthFactor);
            for (const auto& result : {separate, aliased})
            {
                EXPECT_NEAR(result.x, sample.X, 0.000002f);
                EXPECT_NEAR(result.y, 0.0f, 0.000001f);
                EXPECT_NEAR(result.z, sample.Z, 0.000002f);
                EXPECT_NEAR(vlen(result), sample.Length, 0.000002f);
            }
        }
    }

    TEST_F(DoorPipeline, AngularPullQuarterTurnUsesThePCWrappedAngle)
    {
        const ZVector3 source(0, 0, 2);
        ZVector3 result(4, 0, 0);
        // Here the rows are (0,0,-1), (0,1,0), (1,0,0), so local source
        // really is (0,0,-1): GetAngle(0,-1) wraps from 3*pi/2 to -pi/2.
        vangularpul(result, source, result, 0.25f, 0.75f);
        EXPECT_NEAR(result.x, 3.5f * 0.38268343f, 0.000002f);
        EXPECT_NEAR(result.y, 0.0f, 0.000001f);
        EXPECT_NEAR(result.z, 3.5f * 0.92387953f, 0.000002f);
        EXPECT_NEAR(vlen(result), 3.5f, 0.000002f);
    }

    TEST_F(DoorPipeline, SingleDoorLoadsIndependentPCLevelWireWithoutConsumingSavedFloats)
    {
        LoadPCLevelChain<CDoor>();
    }

    TEST_F(DoorPipeline, MultiDoorUsesTheSamePCLevelWireAndAdjustedVirtualProperties)
    {
        LoadPCLevelChain<CMultiDoor>();
    }

    TEST_F(DoorPipeline, SingleDoorMetadataHasPCOrderFiltersTypesAndSerializableRelativeOffsets)
    {
        const char* names[] = {"InitialDoorState", "AutoClose", "HideAction", "IgnoreBlockObj", "SyncSound", "KeyHole",
            "m_bNotifyGate", "m_eOpenDirection", "m_sndOpen", "m_sndClose", "m_szKeyCard", "m_eLockPickable",
            "m_eShotResponse", "m_sndClosed", "m_sndOpened", "m_sndOpenLoop", "m_sndCloseLoop",
            "m_eStartSoundState", "m_eStopSoundState", "m_eDoorType", "m_fSoundInsulation", "m_pAction",
            "m_pProtectors", "m_ePenetrableBy"};
        const uintptr_t offsets[] = {0x32, 0x104, 0x84, 0x8C, 0x5C, 0x108, 0x10C, 0x90, 0x88,
            0x94, 0x98, 0x114, 0x118, 0x110, 0x9C, 0x40, 0x64, 0x11C};
        const auto* node = CDoor::Info.First;
        for (size_t i = 0; i < std::size(names); ++i)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_STREQ(node->m_Name, names[i]);
            EXPECT_EQ(node->m_Filter, i == 21 || i == 22 ? 2u : 1u);
            if (i >= 6)
            {
                const auto* data = reinterpret_cast<const RTP::ZDataProperty<int>*>(node);
                EXPECT_EQ(reinterpret_cast<uintptr_t>(data->m_Offset), offsets[i - 6]);
            }
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(DoorPipeline, SavedStateLoadsAllThreeNearbyRecordsWithPCScalarTypes)
    {
        InspectDoor<CDoor> door;
        door.InitBaseConRout(&CDoor::CDoor_Producer.m_Data);
        auto bytes = Header(ISerializerStream::CONTENT_SavedGame);
        for (float value : {0.25f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f})
            Field(bytes, ZPackedStream::TAG_Float32, value);
        for (uint32_t value : {0u, 0u, 0u})
            Field(bytes, ZPackedStream::TAG_Int32, value);
        for (uint8_t value : {1, 1, 1, 0, 1, 1, 0, 1})
            Field(bytes, ZPackedStream::TAG_Bool, value);
        Field<int32_t>(bytes, ZPackedStream::TAG_Int32, -1);
        for (uint32_t value : {3u, 4u, 2u})
            Field(bytes, ZPackedStream::TAG_Int32, value);
        for (int32_t i = 0; i < 3; ++i)
        {
            Field<int32_t>(bytes, ZPackedStream::TAG_Int32, 100 + i);
            Field<uint32_t>(bytes, ZPackedStream::TAG_Int32, 200 + i);
            Field<uint8_t>(bytes, ZPackedStream::TAG_Bool, i & 1);
            Field<uint8_t>(bytes, ZPackedStream::TAG_Bool, !(i & 1));
        }
        Input raw(bytes);
        ZPackedInput input(&raw);
        FinishInput finish{input};
        door.CDoorBase::LoadObject(input);
        EXPECT_EQ(raw.Offset, bytes.size());
        EXPECT_FLOAT_EQ(door.m_fPercentOpen, 0.25f);
        EXPECT_FLOAT_EQ(door.m_fOpenTime, 1.0f);
        EXPECT_FLOAT_EQ(door.m_fNormalOpenTime, 2.0f);
        EXPECT_FLOAT_EQ(door.m_fSlowOpenTime, 3.0f);
        EXPECT_FLOAT_EQ(door.m_fSwingStartTime, 4.0f);
        EXPECT_FLOAT_EQ(door.m_fPickLockProgress, 5.0f);
        EXPECT_FLOAT_EQ(door.m_fPauseEnd, 6.0f);
        EXPECT_EQ(door.m_lOpenedDirection, -1);
        EXPECT_EQ(door.m_eDoorState, EDoorState::Closing);
        for (int i = 0; i < 3; ++i)
        {
            EXPECT_EQ(door.m_NearbyUser[i].m_lTime, 100 + i);
            EXPECT_EQ(door.m_NearbyUser[i].m_rActor, 200u + i);
            EXPECT_EQ(door.m_NearbyUser[i].m_lDirection & 1u, i & 1u);
            EXPECT_EQ(door.m_NearbyUser[i].m_bKeepDoorOpen & 1u, !(i & 1));
        }
    }

    TEST_F(DoorPipeline, PauseIsAbsoluteAndFrameUpdateAdvancesOpeningRatherThanOnlyExpiringUsers)
    {
        InspectDoor<CDoor> door;
        door.InitBaseConRout(&CDoor::CDoor_Producer.m_Data);
        door.m_eDoorState = EDoorState::Opening;
        door.m_eSoundState = ESoundState::Default;
        door.m_fOpenTime = 1.0f;
        door.m_lOpenedDirection = 1;
        door.m_fPercentOpen = 0.25f;
        door.SetPause(2.0f);
        EXPECT_FLOAT_EQ(door.m_fPauseEnd, 12.0f);
        door.FrameUpdate();
        EXPECT_FLOAT_EQ(door.m_fPercentOpen, 0.25f);
        door.UnPause();
        door.FrameUpdate();
        EXPECT_FLOAT_EQ(door.m_fPercentOpen, 0.5f);
    }
}
