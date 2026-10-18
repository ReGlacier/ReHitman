#include <BloodMoney/Game/ZHM3ClipParticleControl.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Physics/CRigidBody.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/SRigidBodyVelocity.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <initializer_list>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    // PC producer 0x746A60, constructor 0x64B210, property node 0x80FC14.
    RE_VERIFY_SIZE(ZHM3ClipParticleControl, 0x6C);
    RE_VERIFY_OFFSET(ZHM3ClipParticleControl, m_iClipNr, 0x68);

    class ClipPropertyStream final : public ISerializerStream
    {
    public:
        explicit ClipPropertyStream(bool saving) : ISerializerStream(TYPE_DataOnly, CONTENT_SavedGame), Saving(saving) {}
        ~ClipPropertyStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); ++Tokens; return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType type) override { Type = type; ++Headers; }
        void ExchangeFooter(EPropertyType type) override { EXPECT_EQ(type, Type); ++Footers; }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override
        {
            ++Values;
            if (Saving) Value = value;
            else value = Value;
        }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool&) override { ADD_FAILURE(); }

        bool Saving;
        uint32_t Value = 0;
        EPropertyType Type = PT_RawData;
        int Tokens = 0;
        int Headers = 0;
        int Footers = 0;
        int Values = 0;
    };

    class ClipSceneRender final : public ZRender
    {
    public:
        ClipSceneRender() : ZRender(0, nullptr) {}
        void Flip() override { ADD_FAILURE() << "Headless clip tests must not present frames"; }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); }
        void RemoveBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); }
    };

    class ClipItemGameData final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override
        {
            ADD_FAILURE() << "Clip tests must not query ammunition";
            return {};
        }
        void AddItemOnGround(ZItem* item) override
        {
            EXPECT_EQ(Item, nullptr);
            Item = item;
        }
        void RemoveItemOnGround(ZItem* item) override
        {
            EXPECT_EQ(Item, item);
            Item = nullptr;
        }
        ZItem* Item = nullptr;
    };

    class ClipWeaponProbe final : public ZHM3ItemWeapon
    {
    public:
        ClipWeaponProbe(const char* name, ZBaseGeom* base) : ZHM3ItemWeapon(name, base)
        {
            // This reference is loaded by RTP, not initialized by the native weapon constructor.
            m_rMuzzleLight = 0;
        }
        uint32_t GetObjectId() const override { return ReportedId; }
        ZGEOM* GetItemOwner() const override { ++OwnerQueries; return Owner; }
        uint32_t ReportedId = ZHM3ItemWeapon::m_Id;
        mutable int OwnerQueries = 0;
        ZGEOM* Owner = nullptr;
    };

    // Only the identity/ZCINVIEW branch is exercised with this probe; no actor downcast is used.
    class ClipActorIdentityProbe final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        uint32_t GetObjectId() const override { return ZActor::m_Id; }
    };

    class ClipRigidBodyProbe final : public CRigidBody
    {
    public:
        ClipRigidBodyProbe() { InitBaseConRout(&CRigidBody::CRigidBody_Producer.m_Data); }
        using CRigidBody::SetVelocity;
        void SetVelocity(const SRigidBodyVelocity& velocity) override { Velocity = velocity; ++Velocities; }
        SRigidBodyVelocity Velocity{};
        int Velocities = 0;
    };

    class ClipShellProbe final : public ZAllocMany
    {
    public:
        using ZAllocMany::ZAllocMany;
        using ZAllocMany::SendCommandRecursive;
        void SetRootTM(const ZMat3x3& matrix, const ZVector3& position) override
        {
            Matrix = matrix;
            Position = position;
            ++Transforms;
        }
        void MakeActive() override { ++Activations; }
        ZEventBase* FindEvent(const char* name) const override
        {
            EXPECT_STREQ(name, "QRigidBody");
            ++Finds;
            return HasBody ? Body : nullptr;
        }
        ZBaseConRout* AddEvent(const char* name) override
        {
            EXPECT_STREQ(name, "ZGEOM_QRigidBody");
            HasBody = true;
            ++Adds;
            return Body;
        }
        void SendCommandRecursive(ZMSGID message, void* data, ZGEOM* target) override
        {
            EXPECT_EQ(target, nullptr);
            if (Commands < 2) Messages[Commands] = message;
            ++Commands;
            if (data)
            {
                EXPECT_STREQ(g_pEngineData->GetZMsgName(message), "setvelocity");
                // Keep the real Command -> pointer overload -> virtual SetVelocity dispatch.
                // Activation is recorded rather than running the unrelated physics solver.
                ASSERT_NE(Body, nullptr);
                Body->Command(message, data);
            }
            else
            {
                EXPECT_EQ(message, ActivateMessage);
            }
        }

        ClipRigidBodyProbe* Body = nullptr;
        bool HasBody = true;
        mutable int Finds = 0;
        int Adds = 0;
        int Transforms = 0;
        int Activations = 0;
        int Commands = 0;
        ZMSGID Messages[2]{};
        ZMSGID ActivateMessage = 0;
        ZMat3x3 Matrix;
        ZVector3 Position;
    };

    class ClipParticleControlTest : public Tests::EngineFixture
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
            PreviousGame = g_pGameData;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousSoundMaterial = CRigidBody::m_MaterialProperty_SoundMaterial;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            g_pGameData = nullptr;
            Window = ZUniMemory::New<ClipSceneRender>();
            // Match RH2OverlayTest: the geometry buffer owns the event buffer and event lists.
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 32, 65536, 8192, 0x10000);
            ASSERT_EQ(ZEventBuffer::m_Instance, EngineData().m_pGeomBuffer->m_pEventBuffer);
            ASSERT_NE(ZGeomEventList::m_pGeomEventListBuffers, nullptr);
            auto* rootBase = ZGeomBuffer::Instance().AllocGeom("ClipTestRoot", ZROOM::m_TypeId, nullptr);
            ASSERT_NE(rootBase, nullptr);
            Root = static_cast<ZROOM*>(rootBase->GetGeom());
            EngineData().m_pRoot = Root;
            Control = static_cast<ZHM3ClipParticleControl*>(Root->CreateGeom("ClipPool", ZHM3ClipParticleControl::m_TypeId, false));
            ASSERT_NE(Control, nullptr);

            MaterialStream.Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterialStream, Materials);
            MaterialStream.Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterialStream, Properties);
            MaterialStream.Root.m_EnumDefinition.Offset = offsetof(EmptyMaterialStream, Enums);
            MaterialStream.Root.m_StringDB.Offset = offsetof(EmptyMaterialStream, Strings);
            MaterialStream.Root.m_MaterialData.Offset = offsetof(EmptyMaterialStream, Data);
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
            // Only the resolvers examined before SetVelocity in CRigidBody::Command are rebound.
            for (auto& saved : Resolvers)
            {
                saved.Previous = saved.Resolver->m_MessageID;
                saved.Resolver->m_MessageID = Message(saved.Resolver->m_MessageName);
            }
            ResolversBound = true;
        }

        void TearDown() override
        {
            // ZItem destruction must unregister from the same game that accepted its construction.
            g_pGameData = ItemGame;
            ZUniMemory::Delete(Body);
            for (int i = ProbeCount - 1; i >= 0; --i)
            {
                auto* base = Probes[i]->BaseGeom();
                if (auto* parent = base->ParentGroup())
                    parent->DetachGeom(base, false);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Probes[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            if (Root) Root->Delete();
            EngineData().m_pRoot = nullptr;
            if (ItemGame) EXPECT_EQ(ItemGame->Item, nullptr);
            ZUniMemory::Delete(ItemGame);
            ItemGame = nullptr;
            g_pGameData = nullptr;
            if (ResolversBound)
                for (auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Previous;
            ZUniMemory::Delete(Window);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            g_pGameData = PreviousGame;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            CRigidBody::m_MaterialProperty_SoundMaterial = PreviousSoundMaterial;
        }

        template <typename T> T* MakeProbe(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* probe = ZUniMemory::New<T>(name, base);
            // The native extra-geom allocator supplies zeroed storage for these group links.
            probe->m_pGroupFirst = probe->m_pGroupLast = nullptr;
            probe->m_NrAttachGeom = 0;
            Probes[ProbeCount++] = probe;
            return probe;
        }

        void PrepareSpawn(bool existingBody = true)
        {
            // ZItem::ZItem unconditionally calls g_pGameData->AddItemOnGround(this).
            // Bind only for item lifecycle; spawn tests deliberately require no player/game lookup.
            ItemGame = ZUniMemory::New<ClipItemGameData>();
            g_pGameData = ItemGame;
            Weapon = MakeProbe<ClipWeaponProbe>("ClipWeapon");
            g_pGameData = nullptr;
            Weapon->Owner = Root;
            Shell = MakeProbe<ClipShellProbe>("ClipShell");
            Body = ZUniMemory::New<ClipRigidBodyProbe>();
            Shell->Body = Body;
            Shell->HasBody = existingBody;
            Control->m_msgActivate = Message("activate");
            Shell->ActivateMessage = Control->m_msgActivate;
            Control->m_iNumObjects = 1;
            Control->m_iNumFree = 1;
            Control->m_iFreeIndex = 0;
            Control->m_pFreeObjects = static_cast<ZAllocMany**>(ZUniMemory::Allocate(sizeof(ZAllocMany*)));
            Control->m_pFreeObjects[0] = Shell;
        }

        void Spawn(bool sixShooter = false)
        {
            Control->SpawnClipAtMatPosSpeed(Matrix, Position, Speed, Weapon, sixShooter);
        }

        RTP::ZDataProperty<uint32_t>* ClipProperty()
        {
            return reinterpret_cast<RTP::ZDataProperty<uint32_t>*>(Control->GetProperties().First);
        }

        void ExpectLaunch(float scale)
        {
            EXPECT_EQ(Shell->Transforms, 1);
            EXPECT_EQ(Shell->Activations, 1);
            EXPECT_EQ(Shell->Finds, 1);
            ASSERT_EQ(Shell->Commands, 2);
            EXPECT_EQ(Shell->Messages[0], Control->m_msgActivate);
            EXPECT_STREQ(EngineData().GetZMsgName(Shell->Messages[1]), "setvelocity");
            ASSERT_EQ(Body->Velocities, 1);
            EXPECT_TRUE(Body->m_bDoNotAddSoundEvent);
            EXPECT_NE(Shell->Control() & ZCDYNAMIC, 0u);
            EXPECT_NE(Shell->Control() & ZCROOMASSIGN, 0u);
            for (int i = 0; i < 9; ++i)
            {
                EXPECT_FLOAT_EQ(Shell->Matrix.Get()[i], Matrix.Get()[i]);
                EXPECT_FLOAT_EQ(Body->Velocity.m_mOldMat.Get()[i], Matrix.Get()[i]);
                EXPECT_FLOAT_EQ(Body->Velocity.m_mMat.Get()[i], Matrix.Get()[i]);
            }
            for (int i = 0; i < 3; ++i)
            {
                EXPECT_FLOAT_EQ(Shell->Position.Get()[i], Position.Get()[i]);
                EXPECT_FLOAT_EQ(Body->Velocity.m_vPos.Get()[i], Position.Get()[i]);
                EXPECT_FLOAT_EQ(Body->Velocity.m_vOldPos.Get()[i], Position.Get()[i] + Speed.Get()[i] * scale);
            }
            EXPECT_FLOAT_EQ(Body->Velocity.m_fTime, 0.1f);
            EXPECT_EQ(Control->m_iNumFree, 0);
            EXPECT_EQ(Control->m_iFreeIndex, 0);
        }

        ZMSGID Message(const char* name) { return EngineData().RegisterZMsg(name, 0, __FILE__, __LINE__); }

        ZROOM* Root = nullptr;
        ZHM3ClipParticleControl* Control = nullptr;
        ClipWeaponProbe* Weapon = nullptr;
        ClipShellProbe* Shell = nullptr;
        ClipRigidBodyProbe* Body = nullptr;
        ClipItemGameData* ItemGame = nullptr;
        // Non-identity rotation and signed, unequal components expose swapped/omitted operands.
        ZMat3x3 Matrix{0, 1, 0, -1, 0, 0, 0, 0, 1};
        ZVector3 Position{11.0f, -7.0f, 3.0f};
        ZVector3 Speed{2.0f, -4.0f, 0.5f};

    private:
        struct EmptyMaterialStream
        {
            BS_Runtime::SRoot Root{};
            BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
            BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
            BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
            BS_Runtime::ZStringDB Strings{};
            BS_Runtime::ZStream Data{};
        } MaterialStream;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Previous = 0; };
        SavedResolver Resolvers[6] = {
            {&CRigidBody::m_msgProjectileHit}, {&CRigidBody::m_msgExplodeBomb},
            {&CRigidBody::m_msgIKBomb_Explode}, {&CRigidBody::m_msgActivate},
            {&CRigidBody::m_msgSetPos}, {&CRigidBody::m_msgSetVelocity}};
        bool ResolversBound = false;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TAudioPropertyID PreviousSoundMaterial{};
        ZGEOM* Probes[8]{};
        int ProbeCount = 0;
        ClipSceneRender* Window = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
    };

    TEST_F(ClipParticleControlTest, FactoryMetadataMatchesPcProducer)
    {
        EXPECT_EQ(ZHM3ClipParticleControl::m_TypeId, 0x10044Eu);
        auto* producer = ZGEOM::GetFactory().Find(0x10044Eu);
        ASSERT_NE(producer, nullptr);
        EXPECT_EQ(producer->Size(), 0x6Cu);
        EXPECT_STREQ(producer->ClassInfoName(), "ZHM3ClipParticleControl");
        EXPECT_STREQ(producer->ParentClass(), "ZAllocMany");
        EXPECT_EQ(Control->GetGeomType(), 0x10044Eu);
        EXPECT_STREQ(Control->Name(), "ClipPool");
        EXPECT_EQ(Control->Parent(), Root);
    }

    TEST_F(ClipParticleControlTest, FactoryObjectDeletesOwnedPoolAndDetachesFromParent)
    {
        const auto children = Root->ChildCount();
        ZGEOM* geom = Root->CreateGeom("TemporaryClipPool", ZHM3ClipParticleControl::m_TypeId, false);
        ASSERT_NE(geom, nullptr);
        const auto ref = geom->GetRef();
        EXPECT_EQ(Root->ChildCount(), children + 1);
        // Deletion must reach ZAllocMany's owned-array destructor, not delete any pooled geometry.
        static_cast<ZHM3ClipParticleControl*>(geom)->m_pFreeObjects =
            static_cast<ZAllocMany**>(ZUniMemory::Allocate(sizeof(ZAllocMany*)));
        geom->Delete();
        EXPECT_EQ(ZGEOM::RefToPtr(ref), nullptr);
        EXPECT_EQ(Root->ChildCount(), children);
    }

    TEST_F(ClipParticleControlTest, IdentityOverridesDispatchThroughBasePointer)
    {
        ZGEOM* geom = Control;
        EXPECT_EQ(geom->GetObjectId(), ZHM3ClipParticleControl::m_Id);
        uint32_t id = 0, mask = 0;
        geom->GetObjectIdAndMask(id, mask);
        EXPECT_EQ(id, ZHM3ClipParticleControl::m_Id);
        EXPECT_EQ(mask, ZHM3ClipParticleControl::m_Mask);
        EXPECT_EQ(geom->GetOldClassInfo(), ZHM3ClipParticleControl::m_OldClassInfo);
        EXPECT_EQ(&geom->GetProperties(), &ZHM3ClipParticleControl::Info);
        EXPECT_EQ(geom->GetObjectId() & ZAllocMany::m_Mask, ZAllocMany::m_Id);
    }

    TEST_F(ClipParticleControlTest, ConstructorInitializesOnlyPcConfirmedPoolState)
    {
        // PC 0x64B210 -> 0x4FF670. Do not assert defaults for untouched +0x52/+0x58/+0x5C.
        EXPECT_EQ(Control->m_iClipNr, 0u);
        EXPECT_EQ(Control->m_iNumObjects, 0);
        EXPECT_EQ(Control->m_iNumFree, 0);
        EXPECT_EQ(Control->m_iFreeIndex, 0);
        EXPECT_EQ(Control->m_pOriginal, nullptr);
        EXPECT_FALSE(Control->m_bClone);
        EXPECT_TRUE(Control->m_bInitClones);
        EXPECT_EQ(Control->m_pFreeObjects, nullptr);
    }

    TEST_F(ClipParticleControlTest, OwnPropertyIsOneAnonymousSavedGameUintAtPcOffset)
    {
        EXPECT_EQ(ZHM3ClipParticleControl::Info.Name, nullptr);
        EXPECT_EQ(ZHM3ClipParticleControl::Info.Super, &ZAllocMany::Info);
        auto* property = ClipProperty();
        ASSERT_NE(property, nullptr);
        EXPECT_EQ(property->m_Node.m_Name, nullptr);
        EXPECT_EQ(property->m_Node.m_Next, nullptr);
        EXPECT_EQ(property->m_Node.m_Filter, 2u);
        EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_uint);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset),
            0x68u - RTP::SerializableSubobjectDelta<ZHM3ClipParticleControl>());
    }

    TEST_F(ClipParticleControlTest, PropertyLoadUsesSerializableSubobjectOrigin)
    {
        auto* property = ClipProperty();
        ASSERT_NE(property, nullptr);
        Control->m_rCloneGroup = 0x12345678u;
        ClipPropertyStream stream(false);
        stream.Value = 0xFEDCBA98u;
        property->m_VirtualTable->Load(property, stream, *Control);
        EXPECT_EQ(Control->m_iClipNr, 0xFEDCBA98u);
        EXPECT_EQ(Control->m_rCloneGroup, 0x12345678u);
        EXPECT_EQ(Control->m_pFreeObjects, nullptr);
        EXPECT_EQ(stream.Type, ISerializerStream::PT_UInt32);
        EXPECT_EQ(stream.Values, 1);
        EXPECT_EQ(stream.Headers, 1);
        EXPECT_EQ(stream.Footers, 1);
    }

    TEST_F(ClipParticleControlTest, PropertySavePreservesUnsignedClipNumber)
    {
        auto* property = ClipProperty();
        ASSERT_NE(property, nullptr);
        Control->m_iClipNr = 0xFEDCBA98u;
        ClipPropertyStream stream(true);
        property->m_VirtualTable->Save(property, stream, *Control);
        EXPECT_EQ(stream.Value, 0xFEDCBA98u);
        EXPECT_EQ(Control->m_iClipNr, 0xFEDCBA98u);
        EXPECT_EQ(stream.Type, ISerializerStream::PT_UInt32);
        EXPECT_EQ(stream.Values, 1);
        EXPECT_EQ(stream.Headers, 1);
        EXPECT_EQ(stream.Footers, 1);
    }

    TEST_F(ClipParticleControlTest, ClassInitIsNativeNoOp)
    {
        Control->m_iClipNr = 17;
        Control->m_iNumObjects = 3;
        Control->m_iNumFree = 2;
        Control->m_iFreeIndex = 1;
        Control->m_bInitClones = false;
        const auto control = Control->Control();
        static_cast<ZGEOM*>(Control)->ClassInit();
        EXPECT_EQ(Control->m_iClipNr, 17u);
        EXPECT_EQ(Control->m_iNumObjects, 3);
        EXPECT_EQ(Control->m_iNumFree, 2);
        EXPECT_EQ(Control->m_iFreeIndex, 1);
        EXPECT_FALSE(Control->m_bInitClones);
        EXPECT_EQ(Control->m_pFreeObjects, nullptr);
        EXPECT_EQ(Control->Control(), control);
    }

    TEST_F(ClipParticleControlTest, MissingWeaponOwnerDoesNotConsumePool)
    {
        PrepareSpawn();
        Weapon->Owner = nullptr;
        Spawn();
        EXPECT_EQ(Control->m_iNumFree, 1);
        EXPECT_EQ(Control->m_iFreeIndex, 0);
        EXPECT_EQ(Shell->Transforms, 0);
        EXPECT_EQ(Shell->Finds, 0);
        EXPECT_EQ(Body->Velocities, 0);
        EXPECT_FALSE(Body->m_bDoNotAddSoundEvent);
    }

    TEST_F(ClipParticleControlTest, InvalidWeaponIdentityReturnsBeforeOwnerLookupOrPoolConsumption)
    {
        PrepareSpawn();
        // PC 0x64CEF8 rejects the masked identity. This is a genuine weapon-derived object,
        // safely passed through its ZHM3ItemWeapon base; only the virtual identity is changed.
        Weapon->ReportedId = ZGROUP::m_Id;
        ASSERT_NE(Weapon->GetObjectId() & ZHM3ItemWeapon::m_Mask, ZHM3ItemWeapon::m_Id);
        Spawn();
        EXPECT_EQ(Weapon->OwnerQueries, 0);
        EXPECT_EQ(Control->m_iNumFree, 1);
        EXPECT_EQ(Control->m_iFreeIndex, 0);
        EXPECT_EQ(Shell->Transforms, 0);
        EXPECT_EQ(Shell->Finds, 0);
        EXPECT_EQ(Shell->Adds, 0);
        EXPECT_EQ(Shell->Commands, 0);
        EXPECT_EQ(Body->Velocities, 0);
        EXPECT_FALSE(Body->m_bDoNotAddSoundEvent);
    }

    TEST_F(ClipParticleControlTest, ActorWithoutZCINVIEWDoesNotConsumePool)
    {
        PrepareSpawn();
        auto* owner = MakeProbe<ClipActorIdentityProbe>("ActorIdentity");
        owner->BaseGeom()->m_lControl &= ~ZCINVIEW;
        Weapon->Owner = owner;
        ASSERT_EQ(owner->GetObjectId() & ZActor::m_Mask, ZActor::m_Id);
        // A null game singleton also verifies that this branch exits before player lookup.
        ASSERT_EQ(g_pGameData, nullptr);
        Spawn();
        EXPECT_EQ(Control->m_iNumFree, 1);
        EXPECT_EQ(Control->m_iFreeIndex, 0);
        EXPECT_EQ(Shell->Commands, 0);
        EXPECT_EQ(Body->Velocities, 0);
    }

    TEST_F(ClipParticleControlTest, NullPooledObjectStopsBeforeTransformOrEventLookup)
    {
        PrepareSpawn();
        Control->m_pFreeObjects[0] = nullptr;
        Spawn();
        EXPECT_EQ(Control->m_iNumFree, 0);
        EXPECT_EQ(Control->m_iFreeIndex, 0);
        EXPECT_EQ(Shell->Transforms, 0);
        EXPECT_EQ(Shell->Finds, 0);
        EXPECT_EQ(Shell->Adds, 0);
        EXPECT_EQ(Shell->Commands, 0);
        EXPECT_FALSE(Body->m_bDoNotAddSoundEvent);
    }

    TEST_F(ClipParticleControlTest, NonActorOwnerReusesRigidBodyAndDispatchesFiveTimesSpeed)
    {
        PrepareSpawn();
        ASSERT_EQ(g_pGameData, nullptr);
        Control->m_iClipNr = 23;
        Spawn();
        ExpectLaunch(5.0f);
        EXPECT_EQ(Shell->Adds, 0);
        EXPECT_EQ(Control->m_iClipNr, 23u);
    }

    TEST_F(ClipParticleControlTest, SixShooterAddsMissingRigidBodyAndDispatchesOnePointThreeTimesSpeed)
    {
        PrepareSpawn(false);
        Spawn(true);
        ExpectLaunch(1.3f);
        EXPECT_EQ(Shell->Adds, 1);
    }

    TEST_F(ClipParticleControlTest, SpawnWrapsPoolEvenWhenFreeCountHasReachedZero)
    {
        PrepareSpawn();
        Spawn();
        Spawn();
        EXPECT_EQ(Control->m_iNumFree, -1);
        EXPECT_EQ(Control->m_iFreeIndex, 0);
        EXPECT_EQ(Control->m_pFreeObjects[0], Shell);
        EXPECT_EQ(Shell->Transforms, 2);
        EXPECT_EQ(Shell->Commands, 4);
        EXPECT_EQ(Body->Velocities, 2);
    }

    TEST_F(ClipParticleControlTest, SpawnResetsOnlyDirectChildrenBeforeRootTransform)
    {
        PrepareSpawn();
        auto* sibling = MakeProbe<ZAllocMany>("ShellSibling");
        auto* first = MakeProbe<ZAllocMany>("ShellChildFirst");
        auto* second = MakeProbe<ZAllocMany>("ShellChildSecond");
        auto* grandchild = MakeProbe<ZAllocMany>("ShellGrandchild");
        // Group attachment prepends groups: put the sibling immediately after the shell.
        Root->AttachGeom(sibling, false);
        Root->AttachGeom(Shell, false);
        Shell->AttachGeom(second, false);
        Shell->AttachGeom(first, false);
        first->AttachGeom(grandchild, false);
        ASSERT_EQ(Shell->BaseGeom()->Next(), sibling->BaseGeom());
        ASSERT_EQ(Shell->m_pGroupFirst, first->BaseGeom());
        ASSERT_EQ(first->BaseGeom()->Next(), second->BaseGeom());
        ASSERT_EQ(second->BaseGeom()->Next(), nullptr);

        const ZVector3 shellPosition(20, 30, 40);
        const ZVector3 siblingPosition(-20, -30, -40);
        const ZVector3 grandchildPosition(70, -80, 90);
        Shell->BaseGeom()->m_vPos = shellPosition;
        sibling->BaseGeom()->m_vPos = siblingPosition;
        grandchild->BaseGeom()->m_vPos = grandchildPosition;
        first->BaseGeom()->m_vPos = ZVector3(1, 2, 3);
        second->BaseGeom()->m_vPos = ZVector3(-4, -5, -6);
        for (auto* geom : {static_cast<ZAllocMany*>(Shell), sibling, first, second, grandchild})
            geom->BaseGeom()->m_mMat = Matrix;

        Spawn();
        ZMat3x3 identity;
        mreset(identity.Get());
        // PC 0x64CFEB loads m_pGroupFirst (+0x3C); 0x64D025 resets each direct Next entry.
        // SetRootTM is intercepted, exposing exactly the state left by that preceding loop.
        for (auto* child : {first, second})
        {
            for (int i = 0; i < 3; ++i) EXPECT_FLOAT_EQ(child->BaseGeom()->m_vPos.Get()[i], 0.0f);
            for (int i = 0; i < 9; ++i)
                EXPECT_FLOAT_EQ(child->BaseGeom()->m_mMat.Get()[i], identity.Get()[i]);
        }
        for (int i = 0; i < 3; ++i)
        {
            EXPECT_FLOAT_EQ(Shell->BaseGeom()->m_vPos.Get()[i], shellPosition.Get()[i]);
            EXPECT_FLOAT_EQ(sibling->BaseGeom()->m_vPos.Get()[i], siblingPosition.Get()[i]);
            EXPECT_FLOAT_EQ(grandchild->BaseGeom()->m_vPos.Get()[i], grandchildPosition.Get()[i]);
        }
        for (auto* untouched : {static_cast<ZAllocMany*>(Shell), sibling, grandchild})
            for (int i = 0; i < 9; ++i)
                EXPECT_FLOAT_EQ(untouched->BaseGeom()->m_mMat.Get()[i], Matrix.Get()[i]);
        ExpectLaunch(5.0f);
    }
}
