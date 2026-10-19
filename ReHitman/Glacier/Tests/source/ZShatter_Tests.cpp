#include <BloodMoney/Game/ZShatter.h>
#include <BloodMoney/Game/ZRoomShatterList.h>
#include <BloodMoney/Game/Physics/CRigidBody.h>
#include <BloodMoney/Game/Physics/ZRigidBodyPoolManager.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Component/ZComponentGlobalList.h>
#include <Glacier/Component/ZComponentManagerProducer.h>
#include <Glacier/Component/ZComponentProducer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/SHitInfo.h>
#include <Glacier/Physics/SExplosionInfo.h>
#include <Glacier/Physics/SRigidBodyVelocity.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZShatter) == 84);
    static_assert(offsetof(ZShatter, m_Flags) == 0x30);
    static_assert(offsetof(ZShatter, m_fCollisionThreshold) == 0x50);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZShatter>);
    static_assert(std::is_same_v<decltype(&ZShatter::DoEvent), decltype(&ZBaseConRout::DoEvent)>);

    template <typename T> struct ShatterSaved
    {
        explicit ShatterSaved(T& slot) : Slot(slot), Value(slot) {}
        ~ShatterSaved() { Slot = Value; }
        T& Slot;
        T Value;
    };

    // A real BS_Runtime byte stream with a resolvable audio property, not a DB mock.
    struct ShatterMaterialStream
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{1};
        BS_Runtime::SPropertyDef SoundMaterial{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZReference<BS_Runtime::ZStringData> StringRef{};
        char Name[14] = "SoundMaterial";
        BS_Runtime::ZStream Data{};

        ShatterMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = offsetof(ShatterMaterialStream, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(ShatterMaterialStream, Properties);
            Root.m_EnumDefinition.Offset = offsetof(ShatterMaterialStream, Enums);
            Root.m_StringDB.Offset = offsetof(ShatterMaterialStream, Strings);
            Root.m_MaterialData.Offset = offsetof(ShatterMaterialStream, Data);
            Root.m_MaterialSize = 4;
            SoundMaterial.m_Name.ID = 0;
            SoundMaterial.m_Type = BS_Runtime::PT_ResID_Audio;
            SoundMaterial.m_Offset = 0;
            SoundMaterial.m_EnumIndex = -1;
            Strings.StringTable.m_Size = 1;
            StringRef.Offset = offsetof(ShatterMaterialStream, Name);
        }
    };

    class ShatterRender final : public ZRender
    {
    public:
        ShatterRender() : ZRender(0, nullptr) {}
        void Flip() override { ADD_FAILURE() << "Unexpected presentation"; }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); }
        void RemoveBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); }
    };

    // These probes record external effects while the real ZShatter code executes.
    class ShatterGroup : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void MakeActive() override { ++Activations; BaseGeom()->m_lControl &= ~ZCINACTIVE; }
        void MakeInactive() override { ++Deactivations; BaseGeom()->m_lControl |= ZCINACTIVE; }
        void Freeze(bool value) override { Freezes.push_back(value); }
        void Hide(bool value) override { Hidden = value; }
        void SetRootTM(const ZMat3x3& matrix, const ZVector3& position) override
        {
            ++Transforms; Matrix = matrix; Position = position;
        }
        ZEventBase* FindEvent(const char* name) const override
        {
            if (std::strcmp(name, "QRigidBody") == 0 || std::strcmp(name, "ZGEOM_QRigidBody") == 0)
                return HasBody ? Body : nullptr;
            return ZGROUP::FindEvent(name);
        }
        ZBaseConRout* AddEvent(const char* name) override
        {
            if (std::strcmp(name, "ZGEOM_QRigidBody") == 0)
            {
                EXPECT_NE(Body, nullptr);
                ++BodyAdds;
                HasBody = true;
                return Body;
            }
            return ZGROUP::AddEvent(name);
        }
        int32_t ClassCommand(ZMSGID message, void* data) override
        {
            Messages.push_back(message);
            if (message == ZShatter::m_msgSetMaterial.m_MessageID)
            {
                ASSERT_DATA(data);
                Material = *static_cast<uint32_t*>(data);
            }
            if (message == ZShatter::m_msgSetVelocity.m_MessageID)
            {
                ASSERT_DATA(data);
                const auto& velocity = *static_cast<SRigidBodyVelocity*>(data);
                // Native callers leave m_fTime unwritten; never read that field.
                Velocity.m_mMat = velocity.m_mMat;
                Velocity.m_mOldMat = velocity.m_mOldMat;
                Velocity.m_vPos = velocity.m_vPos;
                Velocity.m_vOldPos = velocity.m_vOldPos;
            }
            if (message == ZShatter::m_msgExplodeBomb.m_MessageID)
            {
                ASSERT_DATA(data);
                Explosion = *static_cast<SExplosionInfo*>(data);
            }
            return 0;
        }
        bool Saw(const ZMessageResolver& resolver) const
        {
            for (auto message : Messages)
                if (message == resolver.m_MessageID) return true;
            return false;
        }
        int Activations = 0, Deactivations = 0, BodyAdds = 0, Transforms = 0;
        bool Hidden = false, HasBody = false;
        CRigidBody* Body = nullptr;
        uint32_t Material = 0;
        std::vector<bool> Freezes;
        std::vector<ZMSGID> Messages;
        SRigidBodyVelocity Velocity{};
        SExplosionInfo Explosion{};
        ZMat3x3 Matrix;
        ZVector3 Position;

    private:
        static void ASSERT_DATA(void* data) { EXPECT_NE(data, nullptr); }
    };

    class ShatterWeapon final : public ZItemWeapon
    {
    public:
        using ZItemWeapon::ZItemWeapon;
        ZItemTemplateWeapon* GetWeaponTemplate() override { return Template; }
        ZItemTemplateWeapon* Template = nullptr;
    };
    class ShatterWeaponTemplate final : public ZItemTemplateWeapon
    {
    public:
        using ZItemTemplateWeapon::ZItemTemplateWeapon;
        double CalcDamage(const ZItemWeapon*, float distance) override { Range = distance; ++DamageCalls; return Damage; }
        double CalcImpact(const ZItemWeapon*, float distance) override { Range = distance; ++ImpactCalls; return Impact; }
        double Damage = 1, Impact = 2;
        float Range = 0;
        int DamageCalls = 0, ImpactCalls = 0;
    };
    class ShatterGame final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override
        {
            ADD_FAILURE() << "Shatter tests must not query ammunition";
            return {};
        }
        void AddItemOnGround(ZItem*) override { ++Items; }
        void RemoveItemOnGround(ZItem*) override { --Items; }
        int Items = 0;
    };

    // Raw property reader for callback tests. Full level reference-name conversion
    // is exercised separately through the real packed reader and root lookup.
    class ShatterPropertyInput final : public ISerializerStream
    {
    public:
        ShatterPropertyInput() : ISerializerStream(TYPE_LevelFileRelease, CONTENT_LevelFile) {}
        ~ShatterPropertyInput() override { End(); }
        bool IsSaving() const override { return false; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void* data, unsigned int size) override { Read(data, size); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB* refs) override
        {
            refs->Clear();
            for (auto ref : Refs) refs->Add(ref);
            ++RefTables;
        }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override {}
        void EndArray() override {}
        void ExchangeHeader(ZToken, EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double& value) override { Read(&value, sizeof(value)); }
        void ExchangeData(float& value) override { Read(&value, sizeof(value)); }
        void ExchangeData(uint8_t& value) override { Read(&value, sizeof(value)); }
        void ExchangeData(int8_t& value) override { Read(&value, sizeof(value)); }
        void ExchangeData(uint16_t& value) override { Read(&value, sizeof(value)); }
        void ExchangeData(int16_t& value) override { Read(&value, sizeof(value)); }
        void ExchangeData(uint32_t& value) override { Read(&value, sizeof(value)); }
        void ExchangeData(int32_t& value) override { Read(&value, sizeof(value)); }
        void ExchangeData(bool& value) override { Read(&value, sizeof(value)); }
        template <typename T> void Supply(const T& value)
        {
            const auto* bytes = reinterpret_cast<const uint8_t*>(&value);
            Bytes.assign(bytes, bytes + sizeof(T)); Cursor = 0;
        }
        void Read(void* destination, size_t size)
        {
            ASSERT_LE(Cursor + size, Bytes.size());
            std::memcpy(destination, Bytes.data() + Cursor, size); Cursor += size;
        }
        std::vector<uint8_t> Bytes;
        std::vector<uint32_t> Refs;
        std::vector<EPropertyType> Types;
        size_t Cursor = 0;
        int RefTables = 0;
    };

    class ShatterPackedBytes final : public ZInputStreamBase
    {
    public:
        ShatterPackedBytes() { m_ChangeEndianness = false; }
        uint32_t ReadRaw(char* output, uint32_t size) override
        {
            if (Offset + size > Bytes.size())
            {
                ADD_FAILURE() << "Packed shatter input overrun";
                return 0;
            }
            std::memcpy(output, Bytes.data() + Offset, size);
            Offset += size;
            return size;
        }
        uint32_t ReadChangeEndianness(char* output, uint32_t size, uint32_t mask) override
        {
            if (Offset + size > Bytes.size())
            {
                ADD_FAILURE() << "Packed shatter input overrun";
                return 0;
            }
            for (uint32_t i = 0; i < size; ++i) output[i ^ mask] = Bytes[Offset++];
            return size;
        }
        template <typename T> void Append(const T& value)
        {
            const auto* data = reinterpret_cast<const char*>(&value);
            Bytes.insert(Bytes.end(), data, data + sizeof(T));
        }
        std::vector<char> Bytes;
        size_t Offset = 0;
    };

    RTP::cNode* ShatterNode(size_t index)
    {
        auto* node = ZShatter::Info.First;
        while (node && index--) node = node->m_Next;
        return node;
    }
    template <typename T> auto* DataProperty(size_t index)
    {
        return reinterpret_cast<RTP::ZDataProperty<T>*>(ShatterNode(index));
    }
    template <typename T> auto* VirtualProperty(size_t index)
    {
        return reinterpret_cast<RTP::ZVirtualProperty<T>*>(ShatterNode(index));
    }
    template <typename T> void LoadData(ZShatter& event, size_t index, const T& value)
    {
        ShatterPropertyInput stream;
        stream.Supply(value);
        auto* property = DataProperty<T>(index);
        property->m_VirtualTable->Load(property, stream, event);
        EXPECT_EQ(stream.Cursor, sizeof(T));
    }
    void LoadSavedGeomRef(ZShatter& event, size_t index, uint32_t value)
    {
        ShatterPropertyInput stream;
        stream.m_Content = ISerializerStream::CONTENT_SavedGame;
        stream.Supply(value);
        auto* property = DataProperty<ZGEOMREF>(index);
        property->m_VirtualTable->Load(property, stream, event);
        EXPECT_EQ(stream.Cursor, sizeof(value));
        const std::vector<ISerializerStream::EPropertyType> expected{ISerializerStream::PT_UInt32};
        EXPECT_EQ(stream.Types, expected);
    }
    void LoadBool(ZShatter& event, size_t index, bool value)
    {
        ShatterPropertyInput stream;
        stream.Supply(value);
        auto* property = VirtualProperty<bool>(index);
        property->m_VirtualTable->Load(property, stream, event);
        EXPECT_EQ(stream.Cursor, sizeof(bool));
    }

    class ShatterTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            ZGeomBuffer::m_Instance = nullptr;
            ZEventBuffer::m_Instance = nullptr;
            ZGeomEventList::m_pGeomEventListBuffers = nullptr;
            ZRigidBodyPoolManager::m_pInstance = nullptr;
            ZShatter::m_pShardPool = nullptr;
            ZShatter::m_lTotalShards = ZShatter::m_lMaxShards = ZShatter::m_lShatterCount = 0;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DirectRef = 0;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            Render = ZUniMemory::New<ShatterRender>();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 96, 65536, 8192, 65536);
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            Manager = ZUniMemory::New<ZRigidBodyPoolManager>();
            Game = ZUniMemory::New<ShatterGame>();
            g_pGameData = Game;
            ZMessageResolver::ResolveAll();
            Root = MakeGeom<ZROOM>("ShatterTestRoot");
            EngineData().m_pRoot = Root;
            SysInterface().DeltaFrameTime = 0.02f;
        }
        void TearDown() override
        {
            for (auto* event : Events)
            {
                // Direct lifecycle tests account explicitly through End; suppress a
                // second End during teardown while retaining virtual destruction.
                event->m_Status = ZEventBase::STATUS_New;
                event->m_pBaseGeom = nullptr;
                event->Delete();
            }
            for (auto it = Geoms.rbegin(); it != Geoms.rend(); ++it)
            {
                auto* geom = *it;
                auto* base = geom->BaseGeom();
                if (auto* parent = base->ParentGroup())
                {
                    if (base->GetPrev()) base->GetPrev()->SetNext(base->Next());
                    else parent->m_pGroupFirst = base->Next();
                    if (base->Next()) base->Next()->SetPrev(base->GetPrev());
                    else parent->m_pGroupLast = base->GetPrev();
                    --parent->m_NrAttachGeom;
                }
                base->SetParent(nullptr); base->SetPrev(nullptr); base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineData().m_pRoot = nullptr;
            EXPECT_EQ(Game->Items, 0);
            ZUniMemory::Delete(Game);
            g_pGameData = nullptr;
            ZUniMemory::Delete(Manager);
            ZShatter::m_pShardPool = nullptr;
            ZUniMemory::Delete(Render);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
        }
        template <typename T> T* MakeGeom(const char* name, ZGROUP* parent = nullptr)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
            geom->m_NrAttachGeom = 0;
            Geoms.push_back(geom);
            if (parent) Link(parent, geom);
            return geom;
        }
        static void Link(ZGROUP* parent, ZGEOM* child)
        {
            auto* base = child->BaseGeom();
            base->SetParent(parent->BaseGeom());
            base->SetPrev(parent->m_pGroupLast);
            base->SetNext(nullptr);
            if (parent->m_pGroupLast) parent->m_pGroupLast->SetNext(base);
            else parent->m_pGroupFirst = base;
            parent->m_pGroupLast = base;
            ++parent->m_NrAttachGeom;
        }
        ZShatter* MakeEvent(ZGEOM* owner = nullptr, const char* alias = "Shatter")
        {
            auto* event = dynamic_cast<ZShatter*>(ZBaseConRout::GetFactory().Create(alias));
            EXPECT_NE(event, nullptr);
            if (!event) return nullptr;
            Events.push_back(event);
            event->m_pBaseGeom = owner;
            // These are level-file fields, not native constructor defaults.
            event->m_rShards = event->m_rShatterSound = event->m_rCollisionSoundMapping = event->m_rShardMaterial = 0;
            event->m_fCollisionThreshold = 0;
            return event;
        }
        CRigidBody* MakeBody()
        {
            auto* body = ZUniMemory::New<CRigidBody>();
            body->InitBaseConRout(&CRigidBody::CRigidBody_Producer.m_Data);
            Events.push_back(body);
            return body;
        }
        ZShatter* Scene(uint32_t children = 2, ZGROUP* parent = nullptr)
        {
            Owner = MakeGeom<ShatterGroup>("ShatterOwner", parent ? parent : Root);
            Shards = MakeGeom<ShatterGroup>("ShatterTemplate", Root);
            auto* event = MakeEvent(Owner);
            event->m_rShards = Shards->GetRef();
            for (uint32_t i = 0; i < children; ++i)
            {
                auto* shard = MakeGeom<ShatterGroup>("Shard", Shards);
                shard->Body = MakeBody();
                Children.push_back(shard);
            }
            event->m_lShardCount = children;
            return event;
        }
        ZROOM* Root = nullptr;
        ShatterGroup* Owner = nullptr;
        ShatterGroup* Shards = nullptr;
        std::vector<ShatterGroup*> Children;
        std::vector<ZEventBase*> Events;
        ZRigidBodyPoolManager* Manager = nullptr;

    private:
        ShatterSaved<ZGeomBuffer*> SaveGeoms{ZGeomBuffer::m_Instance};
        ShatterSaved<ZEventBuffer*> SaveEvents{ZEventBuffer::m_Instance};
        ShatterSaved<ZGeomEventListBuffers*> SaveLists{ZGeomEventList::m_pGeomEventListBuffers};
        ShatterSaved<uint32_t> SaveDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        ShatterSaved<const char*> SaveName{g_pGeomName};
        ShatterSaved<ZBaseGeom*> SaveBase{g_pBaseGeom};
        ShatterSaved<ZGameData*> SaveGame{g_pGameData};
        ShatterSaved<BS_Runtime::ZMaterialDescriptionDB*> SaveMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        ShatterSaved<ZRigidBodyPoolManager*> SaveManager{ZRigidBodyPoolManager::m_pInstance};
        ShatterSaved<ZRigidBodyPool*> SavePool{ZShatter::m_pShardPool};
        ShatterSaved<uint32_t> SaveTotal{ZShatter::m_lTotalShards};
        ShatterSaved<uint32_t> SaveMaximum{ZShatter::m_lMaxShards};
        ShatterSaved<uint32_t> SaveCount{ZShatter::m_lShatterCount};
        ShatterSaved<TAudioPropertyID> SaveSound{ZShatter::m_SoundMaterial};
        ShatterSaved<TAudioPropertyID> SaveRigidSound{CRigidBody::m_MaterialProperty_SoundMaterial};
        ShatterSaved<ZEventBase::EStatus> SaveStatus{ZEventBase::m_DefaultStatus};
        ShatterSaved<bool> SaveLock{ZEventBase::m_LockCreation};
        ShatterSaved<uint32_t> SaveDirect{ZEventBase::m_DirectRef};
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> Resolvers;
        std::vector<ZGEOM*> Geoms;
        ShatterMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        ShatterRender* Render = nullptr;
        ShatterGame* Game = nullptr;
    };
}

TEST(ZShatterStartup, RuntimeProducerCreatesPoolManagerBeforeSceneEvents)
{
    auto& components = ZComponentGlobalList::Instance();
    ShatterSaved<ZComponentProducerData*> savedFirst{components.m_pFirst};
    ShatterSaved<uint32_t> savedRefs0{components.m_RefCounts[0]};
    ShatterSaved<uint32_t> savedRefs1{components.m_RefCounts[1]};
    ShatterSaved<uint32_t> savedRefs2{components.m_RefCounts[2]};
    ShatterSaved<uint32_t> savedRefs3{components.m_RefCounts[3]};
    ShatterSaved<ZComponentManager<ZRuntimeComponentBase>*> savedFamily{
        ZComponentManager<ZRuntimeComponentBase>::m_pInstance};
    ShatterSaved<ZRigidBodyPoolManager*> savedPoolManager{ZRigidBodyPoolManager::m_pInstance};
    components.m_pFirst = nullptr;
    for (auto& count : components.m_RefCounts) count = 0;
    ZComponentManager<ZRuntimeComponentBase>::m_pInstance = nullptr;
    ZRigidBodyPoolManager::m_pInstance = nullptr;

    // Auto-registration is disabled in GlacierTest; exercise the same PC producer
    // through startup, rather than directly constructing the manager as fixtures do.
    ZComponentManagerProducer<ZRuntimeComponentBase> familyProducer("");
    char parameters[] = "";
    ZComponentProducer<ZRigidBodyPoolManager> poolProducer("ZRigidBodyPoolManager", parameters);
    struct DestroyRuntimeComponents
    {
        ZComponentGlobalList& Components;
        ~DestroyRuntimeComponents()
        {
            if (Components.m_RefCounts[0]) Components.DestroyComponents(0);
        }
    } cleanup{components};
    EXPECT_FALSE(ZRigidBodyPoolManager::Exists());
    EXPECT_EQ(components.Find("ZRigidBodyPoolManager"), &poolProducer);
    EXPECT_EQ(poolProducer.GetComponentGroup(), 0);
    ASSERT_EQ(poolProducer.DependencySize(), 1u);
    EXPECT_STREQ(poolProducer.GetDependency(0), "ZRuntimeComponentBase");

    components.CreateComponents(0);
    ASSERT_TRUE(ZRigidBodyPoolManager::Exists());
    auto& manager = ZRigidBodyPoolManager::Instance();
    EXPECT_EQ(poolProducer.GetComponent(), &manager);
    EXPECT_EQ(ZComponentManager<ZRuntimeComponentBase>::Instance().m_pFirst, &manager);
    auto* shardPool = manager.Add("ShardPool");
    ASSERT_NE(shardPool, nullptr);
    EXPECT_EQ(manager["ShardPool"], shardPool);
    EXPECT_EQ(manager.Count(), 1u);

    components.DestroyComponents(0);
    EXPECT_FALSE(ZRigidBodyPoolManager::Exists());
    EXPECT_EQ(ZComponentManager<ZRuntimeComponentBase>::m_pInstance, nullptr);
}

TEST(ZShatterMetadata, BothFactoriesHaveExactPcMetadata)
{
    const char* aliases[] = {"ZGEOM_Shatter", "Shatter"};
    for (const char* alias : aliases)
    {
        const auto* info = ZBaseConRout::GetFactory().Find(alias);
        ASSERT_NE(info, nullptr);
        EXPECT_EQ(info->Size(), 84u);
        EXPECT_EQ(info->RoutCases(), 0x20u);
        EXPECT_EQ(info->m_lPrio, 0);
        EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_Shatter");
        EXPECT_STREQ(info->RoutName(), "Shatter");
        EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
    }
    EXPECT_EQ(ZShatter::Info.Name, nullptr);
    EXPECT_EQ(ZShatter::Info.Super, &ZEventBase::Info);
}

TEST(ZShatterMetadata, AnonymousTwelveNodeChainPreservesFiltersTypesAndOffsets)
{
    const uint32_t filters[] = {2, 3, 1, 1, 1, 3, 3, 3, 3, 1, 1, 1};
    auto* node = ZShatter::Info.First;
    for (auto filter : filters)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, filter);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
    const int delta = RTP::SerializableSubobjectDelta<ZShatter>();
    auto expectData = [delta]<typename T>(size_t index, T* RTP::ZDataProperty<T>::* member,
                                         RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, size_t offset)
    {
        const auto* property = DataProperty<T>(index);
        EXPECT_EQ(property->m_VirtualTable, table);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->*member), offset - delta);
    };
    expectData(0, &RTP::ZDataProperty<uint8_t>::m_Offset, &RTP::VirtualTables::Data_uchar, 0x30);
    expectData(1, &RTP::ZDataProperty<ZGEOMREF>::m_Offset, &RTP::VirtualTables::Data_ZGEOMREF, 0x40);
    expectData(5, &RTP::ZDataProperty<ZAUDIOREF>::m_Offset, &RTP::VirtualTables::Data_ZAUDIOREF, 0x44);
    expectData(6, &RTP::ZDataProperty<ZAUDIOREF>::m_Offset, &RTP::VirtualTables::Data_ZAUDIOREF, 0x48);
    expectData(7, &RTP::ZDataProperty<uint32_t>::m_Offset, &RTP::VirtualTables::Data_uint, 0x4C);
    expectData(8, &RTP::ZDataProperty<float>::m_Offset, &RTP::VirtualTables::Data_float, 0x50);
    for (size_t index : {4u, 9u, 10u, 11u})
    {
        auto* property = VirtualProperty<bool>(index);
        EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_bool);
        EXPECT_NE(property->m_Get.__pfn, nullptr);
        EXPECT_NE(property->m_Set.__pfn, nullptr);
        EXPECT_EQ(property->m_Get.__delta, -delta);
        EXPECT_EQ(property->m_Set.__delta, -delta);
    }
    for (size_t index : {2u, 3u})
    {
        auto* property = VirtualProperty<REFTAB32>(index);
        EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_REFTAB32);
        EXPECT_NE(property->m_Get.__pfn, nullptr);
        EXPECT_NE(property->m_Set.__pfn, nullptr);
        EXPECT_EQ(property->m_Get.__delta, -delta);
        EXPECT_EQ(property->m_Set.__delta, -delta);
    }
}

TEST(ZShatterMetadata, AccessorCallbacksMatchAllSixNativeGetterSetterPairs)
{
    auto expectCallbacks = []<typename T>(size_t index, void (ZShatter::*get)(T&),
                                          void (ZShatter::*set)(const T&))
    {
        using Property = RTP::ZVirtualProperty<T>;
        const typename Property::GetPMF expectedGet{get};
        const typename Property::SetPMF expectedSet{set};
        const auto* property = VirtualProperty<T>(index);
        EXPECT_EQ(property->m_Get.__pfn, expectedGet.__pfn);
        EXPECT_EQ(property->m_Get.__delta, expectedGet.__delta);
        EXPECT_EQ(property->m_Set.__pfn, expectedSet.__pfn);
        EXPECT_EQ(property->m_Set.__delta, expectedSet.__delta);
    };
    expectCallbacks(2, &ZShatter::GetRemovals, &ZShatter::SetRemovals);
    expectCallbacks(3, &ZShatter::GetRemains, &ZShatter::SetRemains);
    expectCallbacks(4, &ZShatter::GetAlignPivot, &ZShatter::SetAlignPivot);
    expectCallbacks(9, &ZShatter::GetProjectileHit, &ZShatter::SetProjectileHit);
    expectCallbacks(10, &ZShatter::GetFrozen, &ZShatter::SetFrozen);
    expectCallbacks(11, &ZShatter::GetVital, &ZShatter::SetVital);
}

TEST_F(ShatterTest, FactoriesConstructSharedNamedPoolAndPcConfirmedDefaults)
{
    for (const char* alias : {"Shatter", "ZGEOM_Shatter"})
    {
        auto* event = MakeEvent(nullptr, alias);
        ASSERT_NE(event, nullptr);
        EXPECT_EQ(event->m_Flags, 0);
        EXPECT_EQ(event->m_lShardCount, 0u);
        EXPECT_EQ(event->m_pRemovals, nullptr);
        EXPECT_EQ(event->m_pRemains, nullptr);
        EXPECT_EQ(&event->GetProperties(), &ZShatter::Info);
        EXPECT_EQ(event->GetRoutClassInfo(), ZBaseConRout::GetFactory().Find(alias));
    }
    EXPECT_EQ(ZShatter::m_SoundMaterial.m_Value, 0);
    EXPECT_EQ(Manager->Count(), 1u);
    EXPECT_EQ(ZShatter::m_pShardPool, (*Manager)["ShardPool"]);
    EXPECT_EQ(ZShatter::m_pShardPool->Count(), 0u);
}

TEST_F(ShatterTest, PropertyCallbacksLoadSavedRefsAndPreserveUnrelatedFlagBits)
{
    auto* event = MakeEvent();
    LoadData(*event, 0, uint8_t{0xA0});
    LoadSavedGeomRef(*event, 1, 0x12345678u);
    LoadData(*event, 5, ZAUDIOREF{71});
    LoadData(*event, 6, ZAUDIOREF{92});
    LoadData(*event, 7, uint32_t{0x87654321});
    LoadData(*event, 8, 12.5f);
    for (size_t index : {4u, 9u, 10u, 11u}) LoadBool(*event, index, true);
    EXPECT_EQ(event->m_Flags, 0xAF);
    EXPECT_EQ(event->m_rShards, 0x12345678u);
    EXPECT_EQ(event->m_rShardMaterial, 0x87654321u);
    EXPECT_EQ(event->m_rShatterSound, 71u);
    EXPECT_EQ(event->m_rCollisionSoundMapping, 92u);
    EXPECT_FLOAT_EQ(event->m_fCollisionThreshold, 12.5f);
    const uint8_t bits[] = {ZShatter::AlignPivot, ZShatter::ProjectileHit, ZShatter::Frozen, ZShatter::Vital};
    const size_t indices[] = {4, 9, 10, 11};
    uint8_t expected = 0xAF;
    for (size_t i = 0; i < 4; ++i)
    {
        LoadBool(*event, indices[i], false);
        expected &= ~bits[i];
        EXPECT_EQ(event->m_Flags, expected);
    }
}

TEST_F(ShatterTest, PackedLevelLoadReadsShardNameThenNumericSoundMappingAndMaterial)
{
    auto* event = Scene(0);
    ASSERT_NE(Shards->GetRef(), 0u);
    ASSERT_EQ(Root->FindGeom("ShatterTemplate", nullptr), Shards);
    for (const auto type : {ISerializerStream::TYPE_LevelFile, ISerializerStream::TYPE_LevelFileRelease})
    {
        SCOPED_TRACE(static_cast<int>(type));
        event->m_Flags = 0xA0;
        ShatterPackedBytes bytes;
        const char signature[] = "IOPacked v0.1";
        bytes.Bytes.insert(bytes.Bytes.end(), signature, signature + sizeof(signature));
        bytes.Append(uint8_t{0});
        bytes.Append(static_cast<uint32_t>(type));
        bytes.Append(uint32_t{ISerializerStream::CONTENT_LevelFile});
        const char words[] = "\0ShatterTemplate";
        bytes.Append(uint32_t{1}); // Empty and shard-group name tokens; material stays numeric.
        bytes.Append(static_cast<uint32_t>(sizeof(words)));
        bytes.Bytes.insert(bytes.Bytes.end(), words, words + sizeof(words));
        bytes.Append(uint32_t{0}); // Object count.
        const auto field = [&](ZPackedStream::ETag tag, const auto& value)
        {
            if (type & ISerializerStream::TYPE_Tags)
                bytes.Append(static_cast<uint8_t>(tag));
            bytes.Append(value);
        };
        // Wire types independently verified against hideout_main.PRP Shatter payloads.
        field(ZPackedStream::TAG_String, uint32_t{1}); // Shard-group REF-name token.
        field(ZPackedStream::TAG_Container, uint32_t{2}); // Removals.
        field(ZPackedStream::TAG_String, uint32_t{0});
        field(ZPackedStream::TAG_String, uint32_t{0});
        field(ZPackedStream::TAG_Container, uint32_t{1}); // Remains.
        field(ZPackedStream::TAG_String, uint32_t{0});
        field(ZPackedStream::TAG_Bool, uint8_t{1}); // Align pivot.
        field(ZPackedStream::TAG_Int32, uint32_t{71}); // Sound.
        field(ZPackedStream::TAG_Int32, uint32_t{92}); // Collision mapping.
        field(ZPackedStream::TAG_Int32, uint32_t{0x2F0F0}); // Numeric material, deliberately not a valid string-table index.
        field(ZPackedStream::TAG_Float32, 12.5f);
        field(ZPackedStream::TAG_Bool, uint8_t{1}); // Projectile hit.
        field(ZPackedStream::TAG_Bool, uint8_t{0}); // Frozen.
        field(ZPackedStream::TAG_Bool, uint8_t{1}); // Vital.
        ZPackedInput input(&bytes);
        event->LoadObject(input);
        EXPECT_EQ(bytes.Offset, bytes.Bytes.size());
        EXPECT_EQ(event->m_Flags, 0xAE);
        EXPECT_EQ(event->m_rShardMaterial, 0x2F0F0u);
        EXPECT_EQ(event->m_rShards, Shards->GetRef());
        EXPECT_EQ(event->m_rShatterSound, 71u);
        EXPECT_EQ(event->m_rCollisionSoundMapping, 92u);
        EXPECT_FLOAT_EQ(event->m_fCollisionThreshold, 12.5f);
        ASSERT_NE(event->m_pRemovals, nullptr);
        ASSERT_NE(event->m_pRemains, nullptr);
        EXPECT_EQ(event->m_pRemovals[0], 2u);
        EXPECT_EQ(event->m_pRemovals[1], 0u);
        EXPECT_EQ(event->m_pRemovals[2], 0u);
        EXPECT_EQ(event->m_pRemains[0], 1u);
        EXPECT_EQ(event->m_pRemains[1], 0u);
        input.End();
    }
}

TEST_F(ShatterTest, ReferenceCallbacksPackIndependentCountPrefixedListsAndReplaceThem)
{
    auto* event = MakeEvent();
    for (size_t index : {2u, 3u})
    {
        ShatterPropertyInput stream;
        stream.Refs = {11, 29, 11};
        auto* property = VirtualProperty<REFTAB32>(index);
        property->m_VirtualTable->Load(property, stream, *event);
        EXPECT_EQ(stream.RefTables, 1);
        auto* packed = index == 2 ? event->m_pRemovals : event->m_pRemains;
        ASSERT_NE(packed, nullptr);
        EXPECT_EQ(packed[0], 3u);
        EXPECT_EQ(packed[1], 11u);
        EXPECT_EQ(packed[2], 29u);
        EXPECT_EQ(packed[3], 11u);
    }
    EXPECT_NE(event->m_pRemovals, event->m_pRemains);
    REFTAB32 replacement;
    replacement.Add(73);
    event->SetRemovals(replacement);
    EXPECT_EQ(event->m_pRemovals[0], 1u);
    EXPECT_EQ(event->m_pRemovals[1], 73u);
    EXPECT_EQ(event->m_pRemains[0], 3u);
    REFTAB32 empty;
    event->SetRemovals(empty);
    event->SetRemains(empty);
    EXPECT_EQ(event->m_pRemovals, nullptr);
    EXPECT_EQ(event->m_pRemains, nullptr);
}

TEST_F(ShatterTest, CopyDataCopiesOnlyFiveNativeFields)
{
    auto* source = MakeEvent();
    auto* destination = MakeEvent();
    source->m_Flags = 0xA7;
    source->m_rShards = 17;
    source->m_rShatterSound = 18;
    source->m_rCollisionSoundMapping = 19;
    source->m_fCollisionThreshold = -7.5f;
    source->m_rShardMaterial = 20;
    source->m_lShardCount = 21;
    destination->m_rShardMaterial = 93;
    destination->m_lShardCount = 94;
    REFTAB32 refs;
    refs.Add(55);
    destination->SetRemovals(refs);
    destination->SetRemains(refs);
    auto* removals = destination->m_pRemovals;
    auto* remains = destination->m_pRemains;
    destination->CopyData(source);
    EXPECT_EQ(destination->m_Flags, source->m_Flags);
    EXPECT_EQ(destination->m_rShards, 17u);
    EXPECT_EQ(destination->m_rShatterSound, 18u);
    EXPECT_EQ(destination->m_rCollisionSoundMapping, 19u);
    EXPECT_FLOAT_EQ(destination->m_fCollisionThreshold, -7.5f);
    EXPECT_EQ(destination->m_rShardMaterial, 93u);
    EXPECT_EQ(destination->m_lShardCount, 94u);
    EXPECT_EQ(destination->m_pRemovals, removals);
    EXPECT_EQ(destination->m_pRemains, remains);
    EXPECT_EQ(destination->m_pBaseGeom, nullptr);
}

TEST_F(ShatterTest, InitializeCountsOnlyChildrenWithoutBodiesHidesTemplateAndRemains)
{
    auto* event = Scene(3);
    Children[1]->HasBody = true;
    auto* remains = MakeGeom<ShatterGroup>("Remains", Root);
    REFTAB32 refs;
    refs.Add(remains->GetRef());
    event->SetRemains(refs);
    event->m_fCollisionThreshold = -9;
    EXPECT_EQ(event->InitializeShards(), 2u);
    EXPECT_TRUE(Shards->Hidden);
    EXPECT_EQ(remains->Deactivations, 1);
    EXPECT_FLOAT_EQ(event->m_fCollisionThreshold, 0);
    EXPECT_EQ(Root->FindEvent("RoomShatterList"), nullptr);
}

TEST_F(ShatterTest, InitializeSameOwnerDoesNotHideItAndInvalidTemplateRemovesEvent)
{
    auto* event = Scene(1);
    event->m_pBaseGeom = Shards;
    EXPECT_EQ(event->InitializeShards(), 1u);
    EXPECT_FALSE(Shards->Hidden);
    auto* invalid = MakeEvent(Owner);
    EXPECT_EQ(invalid->InitializeShards(), 0u);
    EXPECT_EQ(invalid->m_Status, ZEventBase::STATUS_End);
}

TEST_F(ShatterTest, InitTracksCountsAndInit2UsesMaximumOfLargestAndEightTimesAverage)
{
    auto* event = Scene(3);
    event->Init();
    EXPECT_EQ(event->m_lShardCount, 3u);
    EXPECT_EQ(ZShatter::m_lTotalShards, 3u);
    EXPECT_EQ(ZShatter::m_lMaxShards, 3u);
    EXPECT_EQ(ZShatter::m_lShatterCount, 1u);
    event->Init2();
    EXPECT_EQ(ZShatter::m_pShardPool->Count(), 3u);
    ZShatter::m_pShardPool->CleanUp();
    ZShatter::m_lTotalShards = 100;
    ZShatter::m_lShatterCount = 20;
    ZShatter::m_lMaxShards = 7;
    event->Init2();
    EXPECT_EQ(ZShatter::m_pShardPool->Count(), 40u);
    ZShatter::m_pShardPool->CleanUp();
    ZShatter::m_lMaxShards = 60;
    event->Init2();
    EXPECT_EQ(ZShatter::m_pShardPool->Count(), 60u);
    ZShatter::m_lTotalShards = 200;
    event->Init2();
    EXPECT_EQ(ZShatter::m_pShardPool->Count(), 60u);
}

TEST_F(ShatterTest, Init2DoesNothingForAnEmptyPopulation)
{
    auto* event = MakeEvent();
    event->Init2();
    EXPECT_EQ(ZShatter::m_pShardPool->Count(), 0u);
}

TEST_F(ShatterTest, RoomMembershipIsUniqueNearestNonRootAndEndCleansLastPool)
{
    auto* room = MakeGeom<ZROOM>("ShatterRoom", Root);
    auto* intermediate = MakeGeom<ShatterGroup>("RoomGroup", room);
    auto* event = Scene(2, intermediate);
    event->Init();
    auto* list = dynamic_cast<ZRoomShatterList*>(room->FindEvent("RoomShatterList"));
    ASSERT_NE(list, nullptr);
    event->UpdateRoomList(false);
    EXPECT_EQ(list->m_List.Count(), 1);
    EXPECT_TRUE(list->m_List.Exists(Owner->GetRef()));
    event->Init2();
    EXPECT_EQ(ZShatter::m_pShardPool->Count(), 2u);
    event->End();
    EXPECT_EQ(list->m_List.Count(), 0);
    EXPECT_EQ(ZShatter::m_lTotalShards, 0u);
    EXPECT_EQ(ZShatter::m_lShatterCount, 0u);
    EXPECT_EQ(ZShatter::m_pShardPool->Count(), 0u);
    EXPECT_EQ(ZShatter::m_pShardPool->m_pPool, nullptr);
    EXPECT_EQ(ZShatter::m_pShardPool->m_pActive, nullptr);
}

TEST_F(ShatterTest, EndRetainsSharedPoolUntilTheLastShardPopulationEnds)
{
    auto* first = Scene(2);
    first->Init();
    auto* second = MakeEvent(Owner);
    second->m_lShardCount = 3;
    ZShatter::m_lTotalShards += 3;
    ++ZShatter::m_lShatterCount;
    ZShatter::m_lMaxShards = 3;
    ASSERT_TRUE(ZShatter::m_pShardPool->Create(5));
    first->End();
    EXPECT_EQ(ZShatter::m_lTotalShards, 3u);
    EXPECT_EQ(ZShatter::m_lShatterCount, 1u);
    EXPECT_EQ(ZShatter::m_lMaxShards, 3u);
    EXPECT_EQ(ZShatter::m_pShardPool->Count(), 5u);
    second->End();
    EXPECT_EQ(ZShatter::m_lTotalShards, 0u);
    EXPECT_EQ(ZShatter::m_lShatterCount, 0u);
    EXPECT_EQ(ZShatter::m_pShardPool->Count(), 0u);
    EXPECT_EQ(ZShatter::m_lMaxShards, 3u);
}

TEST_F(ShatterTest, PostLoadDeactivatesOnlyADifferentGroupTemplate)
{
    auto* event = Scene(0);
    ShatterPropertyInput stream;
    EXPECT_TRUE(event->PostLoad(stream));
    EXPECT_EQ(Shards->Deactivations, 1);
    event->m_pBaseGeom = Shards;
    EXPECT_TRUE(event->PostLoad(stream));
    EXPECT_EQ(Shards->Deactivations, 1);
    event->m_rShards = 0;
    EXPECT_TRUE(event->PostLoad(stream));
}

TEST_F(ShatterTest, CommandsFreezeThawAndOnlyWritePenetrabilityByteEight)
{
    auto* event = MakeEvent();
    event->m_Flags = 0xAE;
    EXPECT_EQ(event->Command(ZShatter::m_msgFreeze, nullptr), 0);
    EXPECT_EQ(event->m_Flags, 0xAF);
    EXPECT_EQ(event->Command(ZShatter::m_msgThaw, nullptr), 0);
    EXPECT_EQ(event->m_Flags, 0xAE);
    std::array<uint8_t, 20> query;
    query.fill(0xA5);
    EXPECT_EQ(event->Command(ZShatter::m_msgCanPenetrate, query.data()), 0);
    for (size_t i = 0; i < query.size(); ++i) EXPECT_EQ(query[i], i == 8 ? 1 : 0xA5);
    EXPECT_EQ(event->Command(0, nullptr), 0);
    EXPECT_EQ(event->m_Flags, 0xAE);
}

TEST_F(ShatterTest, FrozenAndProjectileGatesDoNotConsultMissingSceneOrPool)
{
    auto* event = MakeEvent();
    event->m_Flags = ZShatter::Frozen | ZShatter::ProjectileHit;
    EXPECT_EQ(event->Command(ZShatter::m_msgActivate, nullptr), 0);
    SExplosionInfo explosion{};
    EXPECT_EQ(event->Command(ZShatter::m_msgExplodeBomb, &explosion), 0);
    SHitInfo hit{};
    EXPECT_EQ(event->Command(ZShatter::m_msgProjectileHit, &hit), 0);
    event->m_Flags = 0;
    event->HandleProjectileHit(&hit);
    event->HandleProjectileHit(nullptr);
    event->HandleCollision(nullptr);
    event->HandleExplodeBomb(nullptr);
    event->m_Flags = ZShatter::ProjectileHit;
    event->HandleProjectileHit(&hit);
    EXPECT_EQ(event->m_Status, ZEventBase::STATUS_New);
}

TEST_F(ShatterTest, PrepareRejectsExhaustedNonVitalAndInsufficientVitalPoolsBeforeResolving)
{
    auto* event = MakeEvent();
    ZGROUP* output = nullptr;
    ZArray<ZGEOM*> leftovers;
    EXPECT_FALSE(event->PrepareShards(output, 2, leftovers));
    event->m_Flags = ZShatter::Vital;
    EXPECT_FALSE(event->PrepareShards(output, 2, leftovers));
    EXPECT_EQ(output, nullptr);
    EXPECT_EQ(leftovers.Count(), 0u);
}

TEST_F(ShatterTest, PrepareAssignsRealPoolSlotsAndReturnsUnassignedChildren)
{
    auto* event = Scene(3);
    ASSERT_TRUE(ZShatter::m_pShardPool->Create(1));
    ZGROUP* output = nullptr;
    ZArray<ZGEOM*> leftovers;
    EXPECT_TRUE(event->PrepareShards(output, 3, leftovers));
    EXPECT_EQ(output, Shards);
    EXPECT_EQ(ZShatter::m_pShardPool->Unused(), 0u);
    EXPECT_EQ(leftovers.Count(), 2u);
    ASSERT_EQ(Shards->Freezes.size(), 1u);
    EXPECT_TRUE(Shards->Freezes[0]);
    EXPECT_EQ(Shards->Activations, 1);
    int assigned = 0;
    for (auto* child : Children) assigned += child->BodyAdds;
    EXPECT_EQ(assigned, 1);
}

TEST_F(ShatterTest, ShatterAppliesMaterialThawTransformsRemovalsRemainsAndLeftovers)
{
    auto* event = Scene(2);
    event->m_Flags = ZShatter::AlignPivot;
    event->m_rShardMaterial = 0xCAFEBABE;
    Owner->BaseGeom()->m_vPos = ZVector3(11, -7, 3);
    auto* removed = MakeGeom<ShatterGroup>("Removed", Root);
    auto* remains = MakeGeom<ShatterGroup>("Remains", Root);
    REFTAB32 removals;
    removals.Add(0); removals.Add(Owner->GetRef()); removals.Add(removed->GetRef());
    event->SetRemovals(removals);
    REFTAB32 remainRefs;
    remainRefs.Add(0); remainRefs.Add(Owner->GetRef()); remainRefs.Add(remains->GetRef());
    event->SetRemains(remainRefs);
    ZArray<ZGEOM*> leftovers;
    leftovers.Add(Children[1]);
    event->Shatter(Shards, nullptr, nullptr, 0, &leftovers);
    EXPECT_EQ(Owner->Deactivations, 1);
    ASSERT_EQ(Owner->Freezes.size(), 1u);
    EXPECT_TRUE(Owner->Freezes[0]);
    EXPECT_EQ(Shards->Transforms, 1);
    EXPECT_FLOAT_EQ(Shards->Position.x, 11);
    EXPECT_FLOAT_EQ(Shards->Position.y, -7);
    EXPECT_FLOAT_EQ(Shards->Position.z, 3);
    EXPECT_EQ(removed->Deactivations, 1);
    EXPECT_EQ(remains->Activations, 1);
    EXPECT_TRUE(remains->Saw(ZShatter::m_msgActivate));
    for (auto* child : Children)
    {
        EXPECT_EQ(child->Material, 0xCAFEBABEu);
        EXPECT_TRUE(child->Saw(ZShatter::m_msgSetMaterial));
        EXPECT_TRUE(child->Saw(ZShatter::m_msgThaw));
        EXPECT_TRUE(child->Saw(ZShatter::m_msgActivate));
        EXPECT_FALSE(child->Saw(ZShatter::m_msgSetVelocity));
        EXPECT_FALSE(child->BaseGeom()->Control() & ZCHIDDEN);
    }
    EXPECT_EQ(Children[1]->Deactivations, 1);
    EXPECT_EQ(event->m_Status, ZEventBase::STATUS_End);
}

TEST_F(ShatterTest, ShatterSameGeometryDoesNotFreezeDeactivateOrAlignOwner)
{
    auto* event = Scene(1);
    event->m_pBaseGeom = Shards;
    event->m_Flags = ZShatter::AlignPivot;
    event->Shatter(Shards, nullptr, nullptr, 0, nullptr);
    EXPECT_EQ(Shards->Deactivations, 0);
    EXPECT_EQ(Shards->Transforms, 0);
    ASSERT_EQ(Shards->Freezes.size(), 1u);
    EXPECT_FALSE(Shards->Freezes[0]);
    EXPECT_FALSE(Children[0]->Saw(ZShatter::m_msgSetMaterial));
}

TEST_F(ShatterTest, ActivateSuccessfullyPreparesAndShattersThroughCommandDispatch)
{
    auto* event = Scene(2);
    ASSERT_TRUE(ZShatter::m_pShardPool->Create(2));
    EXPECT_EQ(event->DoEvent(0x20, ZShatter::m_msgActivate, nullptr), 0);
    EXPECT_EQ(ZShatter::m_pShardPool->Unused(), 0u);
    EXPECT_EQ(Owner->Deactivations, 1);
    EXPECT_EQ(event->m_Status, ZEventBase::STATUS_End);
    for (auto* child : Children) EXPECT_TRUE(child->Saw(ZShatter::m_msgActivate));
}

TEST_F(ShatterTest, CollisionThresholdRejectsBelowAndNanButAcceptsEqualityEvenWhenFrozen)
{
    auto* event = Scene(1);
    ASSERT_TRUE(ZShatter::m_pShardPool->Create(1));
    event->m_Flags = ZShatter::Frozen;
    event->m_fCollisionThreshold = 8;
    COLI collision;
    collision.t = 7.9f;
    event->HandleCollision(&collision);
    collision.t = std::numeric_limits<float>::quiet_NaN();
    event->HandleCollision(&collision);
    EXPECT_EQ(Owner->Deactivations, 0);
    collision.t = 8;
    collision.lp = ZVector3(2, -3, 4);
    collision.cp = ZVector3(10, 20, 30);
    collision.ln = ZVector3(0, 1, 0);
    event->HandleCollision(&collision);
    EXPECT_EQ(Owner->Deactivations, 1);
    auto* child = Children[0];
    EXPECT_TRUE(child->Saw(ZShatter::m_msgSetVelocity));
    EXPECT_TRUE(child->Saw(ZShatter::m_msgExplodeBomb));
    EXPECT_FALSE(child->Saw(ZShatter::m_msgActivate));
    EXPECT_FLOAT_EQ(child->Velocity.m_vPos.x, 2);
    EXPECT_FLOAT_EQ(child->Velocity.m_vPos.y, -3);
    EXPECT_FLOAT_EQ(child->Explosion.m_vector.y, 22);
    EXPECT_FLOAT_EQ(child->Explosion.m_velocity, 0);
    const std::vector<ZMSGID> expected{
        static_cast<ZMSGID>(ZShatter::m_msgThaw),
        static_cast<ZMSGID>(ZShatter::m_msgSetVelocity),
        static_cast<ZMSGID>(ZShatter::m_msgExplodeBomb)};
    EXPECT_EQ(child->Messages, expected);
}

TEST_F(ShatterTest, CollisionUsesThresholdDifferenceAndCopiesVelocityPose)
{
    auto* event = Scene(1);
    ASSERT_TRUE(ZShatter::m_pShardPool->Create(1));
    event->m_fCollisionThreshold = 3;
    COLI collision;
    collision.t = 13;
    collision.lp = ZVector3(5, 6, 7);
    collision.cp = ZVector3(1, 2, 3);
    collision.ln = ZVector3(1, 0, 0);
    event->Command(ZShatter::m_msgCollision, &collision);
    EXPECT_FLOAT_EQ(Children[0]->Explosion.m_velocity, 10 * (0.02f * 0.085f + 0.0003f));
    EXPECT_FLOAT_EQ(Children[0]->Explosion.m_vector.x, 3);
    EXPECT_FLOAT_EQ(Children[0]->Velocity.m_vOldPos.x, 0);
    EXPECT_FLOAT_EQ(Children[0]->Velocity.m_vPos.z, 7);
    ZMat3x3 identity;
    identity.Reset();
    EXPECT_EQ(Children[0]->Velocity.m_mMat, identity);
    EXPECT_EQ(Children[0]->Velocity.m_mOldMat, identity);
}

TEST_F(ShatterTest, ExplosionUsesFlattenedDirectionDistanceAndDoesNotMutateInput)
{
    auto* event = Scene(1);
    ASSERT_TRUE(ZShatter::m_pShardPool->Create(1));
    Owner->BaseGeom()->m_vPos = ZVector3(3, 40, 0);
    SExplosionInfo explosion{ZVector3(0, 0, 0), 2};
    event->Command(ZShatter::m_msgExplodeBomb, &explosion);
    auto* child = Children[0];
    EXPECT_TRUE(child->Saw(ZShatter::m_msgSetVelocity));
    EXPECT_TRUE(child->Saw(ZShatter::m_msgExplodeBomb));
    EXPECT_FLOAT_EQ(child->Velocity.m_vPos.x, 0.6f);
    EXPECT_FLOAT_EQ(child->Velocity.m_vPos.y, 0.8f);
    EXPECT_FLOAT_EQ(child->Velocity.m_vPos.z, 0);
    EXPECT_FLOAT_EQ(child->Explosion.m_velocity, (5.39f - 5 * 0.0078f) * 2 * (0.02f * 80 + 0.5f));
    EXPECT_FLOAT_EQ(explosion.m_velocity, 2);
    EXPECT_FLOAT_EQ(explosion.m_vector.y, 0);
}

TEST_F(ShatterTest, ProjectileRequiresTemplateAndPositiveDamageThenUsesRangeAndImpact)
{
    auto* event = Scene(1);
    ASSERT_TRUE(ZShatter::m_pShardPool->Create(1));
    event->m_Flags = ZShatter::ProjectileHit;
    auto* weapon = MakeGeom<ShatterWeapon>("ShatterWeapon", Root);
    auto* itemTemplate = MakeGeom<ShatterWeaponTemplate>("ShatterWeaponTemplate", Root);
    COLI collision;
    collision.ln = ZVector3(0, 3, 4);
    collision.cp = ZVector3(7, 8, 9);
    SHitInfo hit{&collision, 0, weapon->GetRef(), 0, 0, 27.5f};
    event->HandleProjectileHit(&hit);
    EXPECT_EQ(Owner->Deactivations, 0);
    weapon->Template = itemTemplate;
    for (double damage : {0.0, -1.0, std::numeric_limits<double>::quiet_NaN()})
    {
        itemTemplate->Damage = damage;
        event->HandleProjectileHit(&hit);
    }
    EXPECT_EQ(itemTemplate->ImpactCalls, 0);
    EXPECT_EQ(Owner->Deactivations, 0);
    itemTemplate->Damage = 1;
    event->Command(ZShatter::m_msgProjectileHit, &hit);
    EXPECT_EQ(itemTemplate->ImpactCalls, 1);
    EXPECT_FLOAT_EQ(itemTemplate->Range, 27.5f);
    EXPECT_EQ(Owner->Deactivations, 1);
    auto* child = Children[0];
    const float speed = (0.02f * 980 - 2.5f) * 2;
    EXPECT_NEAR(child->Velocity.m_vPos.y, 0.6f * speed, 0.0001f);
    EXPECT_NEAR(child->Velocity.m_vPos.z, 0.8f * speed, 0.0001f);
    EXPECT_FLOAT_EQ(child->Explosion.m_velocity, (0.02f * 9 + 0.03f) * 2);
    EXPECT_FLOAT_EQ(child->Explosion.m_vector.x, 7);
}
