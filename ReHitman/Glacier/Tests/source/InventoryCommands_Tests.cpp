#include <BloodMoney/Debug/InventoryCommands.h>
#include <BloodMoney/Game/CInventory.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Com/CCOMFormat.h>
#include <Glacier/Com/CCOMTypeCast.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Data/ZScene.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemAmmo.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZCompletionList.h>
#include <Glacier/ZSTL/ZPoolAllocLinkSortRefTab.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>
#include <cstddef>
#include <initializer_list>
#include <type_traits>

namespace Glacier
{
    extern CCOMTypeCast CCOMTypeTable[18];
}

namespace
{
    using namespace Glacier;
    using Hitman::CGiveCommand;
    using Hitman::CGiveAllCommand;

    static_assert(sizeof(CGiveCommand) == sizeof(ZDebugCommand));
    static_assert(sizeof(CGiveAllCommand) == sizeof(ZDebugCommand));

    template <typename T>
    class ScopedValue
    {
    public:
        ScopedValue(T& value, T replacement) : Value(value), Previous(value) { Value = replacement; }
        ~ScopedValue() { Value = Previous; }

        ScopedValue(const ScopedValue&) = delete;
        ScopedValue& operator=(const ScopedValue&) = delete;

    private:
        T& Value;
        T Previous;
    };

    // Player construction queries material property IDs even without a loaded scene.
    struct EmptyMaterialStream
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};

        EmptyMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Materials));
            Root.m_PropertyDefinition.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Properties));
            Root.m_EnumDefinition.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Enums));
            Root.m_StringDB.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Strings));
            Root.m_MaterialData.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Data));
        }
    };

    class InventoryGameData : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
    };

    class InventoryGeom : public ZGEOM
    {
    public:
        using ZGEOM::ZGEOM;
        void CalcCenSize() override {}
    };

    static_assert(!std::is_abstract_v<InventoryGeom>);

    class InventoryPlayer : public ZPlayer
    {
    public:
        using ZPlayer::ZPlayer;
        void ControlBody() override {}
        ZEventBase* FindEvent(const char*) const override { return Event; }
        ZEventBase* Event = nullptr;
    };

    class InventoryItem : public ZItem
    {
    public:
        using ZItem::ZItem;
        bool SetState(ITEMSTATE state, CCom*) override
        {
            m_lCurrentState = state;
            if (OnState)
                OnState(*this);
            return true;
        }
        void SetItemOwner(uint32_t owner, ZGROUP* group, bool transfer, bool update) override
        {
            m_rItemOwner = owner;
            OwnerGroup = group;
            Transfer = transfer;
            Update = update;
            ++OwnerCalls;
            if (OnOwner)
                OnOwner(*this);
        }
        void Delete() override { ++DeleteCalls; }
        ZGROUP* OwnerGroup = nullptr;
        bool Transfer = true;
        bool Update = false;
        int OwnerCalls = 0;
        int DeleteCalls = 0;
        void (*OnState)(InventoryItem&) = nullptr;
        void (*OnOwner)(InventoryItem&) = nullptr;
        InventoryPlayer* Player = nullptr;
        Hitman::CInventory* Target = nullptr;
        InventoryItem* Duplicate = nullptr;
        ZREF OtherOwner = 0;
        ZREF OtherTemplate = 0;
    };

    class InventoryAmmo : public ZItemAmmo
    {
    public:
        using ZItemAmmo::ZItemAmmo;
        bool SetState(ITEMSTATE state, CCom*) override
        {
            m_lCurrentState = state;
            return true;
        }
        void SetItemOwner(uint32_t owner, ZGROUP*, bool transfer, bool update) override
        {
            m_rItemOwner = owner;
            Transfer = transfer;
            Update = update;
            ++OwnerCalls;
            if (OnOwner)
                OnOwner(*this);
        }
        void AddNrProjectiles(int value) override
        {
            ZItemAmmo::AddNrProjectiles(value);
            if (OnAdd)
                OnAdd(*this);
        }
        void Delete() override { ++DeleteCalls; }
        int SetNrProjectiles(int value) override
        {
            if (OnRefill && value == 999)
                OnRefill(*this);
            return ZItemAmmo::SetNrProjectiles(value);
        }
        int DeleteCalls = 0;
        void (*OnRefill)(InventoryAmmo&) = nullptr;
        Hitman::CInventory* Inventory = nullptr;
        ZREF RemovedRef = 0;
        int OwnerCalls = 0;
        bool Transfer = true;
        bool Update = false;
        void (*OnAdd)(InventoryAmmo&) = nullptr;
        void (*OnOwner)(InventoryAmmo&) = nullptr;
        InventoryPlayer* Player = nullptr;
        ZREF OtherOwner = 0;
    };

    template <typename Base>
    class InventoryTemplate : public Base
    {
    public:
        using Base::Base;
        ZItem* CreateItem(ZGROUP* destination, unsigned int resource, bool overrideVisibility, bool visible) override
        {
            ++CreateCalls;
            Destination = destination;
            Resource = resource;
            OverrideVisibility = overrideVisibility;
            Visible = visible;
            if (OnCreate)
                OnCreate(*this);
            return Result;
        }
        uint32_t GetItemClassId() const override { return ClassId; }
        uint32_t ClassId = ZItem::m_TypeId;
        ZItem* Result = nullptr;
        int CreateCalls = 0;
        ZGROUP* Destination = nullptr;
        unsigned int Resource = 0;
        bool OverrideVisibility = true;
        bool Visible = true;
        void (*OnCreate)(InventoryTemplate&) = nullptr;
        void* FactoryContext = nullptr;
        ZGROUP* MutatedGroup = nullptr;
        ZBaseGeom* MutatedChild = nullptr;

    };

    using ItemTemplate = InventoryTemplate<ZItemTemplate>;
    using WeaponTemplate = InventoryTemplate<ZItemTemplateWeapon>;
    using AmmoTemplate = InventoryTemplate<ZItemTemplateAmmo>;

    class NativeItemPoolPressure
    {
    public:
        explicit NativeItemPoolPressure(ZPoolAllocator& pool) : Pool(pool), Held(16, 0) {}
        ~NativeItemPoolPressure() { Release(); }

        bool DenyNextItem()
        {
            const unsigned int constructorBytes =
                2 * (sizeof(ZPoolAllocLinkSortRefTab) + sizeof(ZPoolAllocator::ZAllocHeader))
                + 2 * (sizeof(ZPoolAllocRefTab) + sizeof(ZPoolAllocator::ZAllocHeader));
            while (ZItem::CanAllocateItemTables())
            {
                unsigned int largest = 0;
                const auto* end = reinterpret_cast<const ZPoolAllocator::ZBlockHeader*>(
                    Pool.m_pBuffer + Pool.m_iSize);
                for (auto* block = Pool.m_pBlockDataBegin; block < end; ++block)
                    if (block->size > largest)
                        largest = block->size;
                const unsigned int payload = largest > constructorBytes + sizeof(ZPoolAllocator::ZAllocHeader)
                    ? largest - constructorBytes - sizeof(ZPoolAllocator::ZAllocHeader) : 0;
                void* allocation = Pool.Alloc(payload);
                if (!allocation)
                    return false;
                Held.Add(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(allocation)));
            }
            return true;
        }

        void Release()
        {
            for (int i = Held.Count() - 1; i >= 0; --i)
                Pool.Free(reinterpret_cast<void*>(static_cast<uintptr_t>(Held.GetRefNr(i))));
            Held.Clear();
        }

    private:
        ZPoolAllocator& Pool;
        REFTAB Held;
    };

    class InventoryCommandsTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEventBuffer = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousGameData = g_pGameData;
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 64, 32768, 2048, 16384);
            GameData = ZUniMemory::New<InventoryGameData>();
            g_pGameData = GameData;
            Player = Make<InventoryPlayer>("hero");
            GameData->SetPlayer(Player, 0);
            Inventory = ZUniMemory::New<Hitman::CInventory>();
            Inventory->InitBaseConRout(&Hitman::CInventory::CInventory_Producer.m_Data);
            Inventory->m_pBaseGeom = Player;
            Player->Event = Inventory;
            Root = Make<ZROOM>("root");
            EngineData().m_pRoot = Root;
            Items = Make<ZGROUP>("items");
            Weapons = Make<ZGROUP>("weapons");
            Publish("ItemsGroup", Items);
            Publish("WeaponsGroup", Weapons);
        }

        void TearDown() override
        {
            Player->Event = nullptr;
            Inventory->m_pBaseGeom = nullptr;
            ZUniMemory::Delete(Inventory);
            for (int i = 0; i < NumOtherInventories; ++i)
            {
                OtherInventories[i]->m_pBaseGeom = nullptr;
                ZUniMemory::Delete(OtherInventories[i]);
            }
            EngineData().m_pRoot = nullptr;
            // These extra geoms use ZUniMemory, while their base slots belong to the real pool.
            for (int i = 0; i < NumGeoms; ++i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                if (auto* group = geom_cast<ZGROUP>(Geoms[i]))
                {
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
            }
            for (int i = NumGeoms - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(GameData);
            g_pGameData = PreviousGameData;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEventBuffer;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
        }

        template <typename T>
        T* Make(const char* name)
        {
            static_assert(!std::is_abstract_v<T>, "Inventory test geoms must be concrete");
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
            }
            Geoms[NumGeoms++] = geom;
            return geom;
        }

        void Publish(const char* name, ZGEOM* geom)
        {
            EngineData().GetSceneCom()->SetVal(name, static_cast<int>(geom->GetRef()));
        }

        void Append(ZGROUP* group, ZGEOM* geom)
        {
            auto* base = geom->BaseGeom();
            base->SetParent(group->BaseGeom());
            base->SetPrev(group->m_pGroupLast);
            if (group->m_pGroupLast)
                group->m_pGroupLast->SetNext(base);
            else
                group->m_pGroupFirst = base;
            group->m_pGroupLast = base;
            ++group->m_NrAttachGeom;
        }

        ItemTemplate* AddTemplate(ZGROUP* group, const char* name)
        {
            auto* itemTemplate = Make<ItemTemplate>(name);
            auto* item = Make<InventoryItem>(name);
            item->m_rItemTemplate = itemTemplate->GetRef();
            itemTemplate->Result = item;
            Append(group, itemTemplate);
            return itemTemplate;
        }

        Hitman::CInventory* MakeInventory()
        {
            auto* inventory = ZUniMemory::New<Hitman::CInventory>();
            inventory->InitBaseConRout(&Hitman::CInventory::CInventory_Producer.m_Data);
            inventory->m_pBaseGeom = Player;
            OtherInventories[NumOtherInventories++] = inventory;
            return inventory;
        }

        ItemTemplate* DeferredTemplate(ZGROUP* group, const char* name)
        {
            auto* itemTemplate = Make<ItemTemplate>(name);
            itemTemplate->FactoryContext = this;
            itemTemplate->OnCreate = &CreateNativeItem;
            Append(group, itemTemplate);
            return itemTemplate;
        }

        static void CreateNativeItem(ItemTemplate& itemTemplate)
        {
            auto& fixture = *static_cast<InventoryCommandsTest*>(itemTemplate.FactoryContext);
            auto* item = fixture.Make<InventoryItem>(itemTemplate.Name());
            item->m_rItemTemplate = itemTemplate.GetRef();
            itemTemplate.Result = item;
            if (fixture.CreationPressure)
                EXPECT_TRUE(fixture.CreationPressure->DenyNextItem());
        }

        void ExercisePartialCapacityBatch(bool locked)
        {
            auto* existing = AddTemplate(Items, "Existing");
            const ZREF existingRef = existing->Result->GetRef();
            Inventory->m_Inventory.Add(existingRef);
            auto* ammo = Make<InventoryAmmo>("PriorAmmo");
            ammo->SetNrProjectiles(7);
            const ZREF ammoRef = ammo->GetRef();
            Inventory->m_Inventory.Add(ammoRef);
            auto* first = DeferredTemplate(Items, "First");
            auto* rejected = DeferredTemplate(Items, "Rejected");
            auto* later = DeferredTemplate(Items, "Later");
            auto& pool = *existing->Result->m_pStateRemove->m_pAllocator;
            const unsigned int allocatedBefore = pool.m_iAllocated;
            const auto basesBefore = EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager->Count();
            NativeItemPoolPressure pressure(pool);
            CreationPressure = &pressure;
            SysInterface().m_bRefsLocked = locked;
            CGiveAllCommand all;
            all.Execute(0, nullptr);
            EXPECT_EQ(first->CreateCalls, 1);
            EXPECT_EQ(rejected->CreateCalls, 0);
            EXPECT_EQ(later->CreateCalls, 0);
            ASSERT_NE(first->Result, nullptr);
            EXPECT_TRUE(Inventory->m_Inventory.Exists(first->Result->GetRef()));
            EXPECT_TRUE(Inventory->m_Inventory.Exists(existingRef));
            EXPECT_TRUE(Inventory->m_Inventory.Exists(ammoRef));
            EXPECT_EQ(ZGEOM::RefToPtr(existingRef), existing->Result);
            EXPECT_EQ(Inventory->m_Inventory.Count(), 3);
            EXPECT_EQ(ammo->GetNrProjectiles(), 7); // No post-batch refill on a capacity stop.
            EXPECT_EQ(SysInterface().m_bRefsLocked, locked);
            EXPECT_EQ(EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager->Count(), basesBefore + 1);
            EXPECT_FALSE(ZItem::CanAllocateItemTables());

            CreationPressure = nullptr;
            pressure.Release();
            const unsigned int constructorBytes =
                2 * (sizeof(ZPoolAllocLinkSortRefTab) + sizeof(ZPoolAllocator::ZAllocHeader))
                + 2 * (sizeof(ZPoolAllocRefTab) + sizeof(ZPoolAllocator::ZAllocHeader));
            EXPECT_EQ(pool.m_iAllocated, allocatedBefore + constructorBytes);
            ASSERT_TRUE(ZItem::CanAllocateItemTables());
            all.Execute(0, nullptr);
            EXPECT_EQ(first->CreateCalls, 1);
            EXPECT_EQ(rejected->CreateCalls, 1);
            EXPECT_EQ(later->CreateCalls, 1);
            EXPECT_EQ(Inventory->m_Inventory.Count(), 5);
            EXPECT_EQ(pool.m_iAllocated, allocatedBefore + 3 * constructorBytes);
            EXPECT_EQ(ammo->GetNrProjectiles(), 999);
            EXPECT_EQ(SysInterface().m_bRefsLocked, locked);
        }

        void Give(const char* substring)
        {
            CGiveCommand command;
            const char* args[] = {"Give", substring};
            command.Execute(2, args);
        }

        NativeItemPoolPressure* CreationPressure = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEventBuffer = nullptr;
        uint32_t PreviousDeleteType = 0;
        ZGameData* PreviousGameData = nullptr;
        InventoryGameData* GameData = nullptr;
        InventoryPlayer* Player = nullptr;
        Hitman::CInventory* Inventory = nullptr;
        ZROOM* Root = nullptr;
        ZGROUP* Items = nullptr;
        ZGROUP* Weapons = nullptr;
        ZGEOM* Geoms[64]{};
        int NumGeoms = 0;
        Hitman::CInventory* OtherInventories[4]{};
        int NumOtherInventories = 0;

    private:
        EmptyMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        ScopedValue<BS_Runtime::ZMaterialDescriptionDB*> MaterialBinding{
            BS_Runtime::ZMaterialDescriptionDB::m_Instance, &MaterialDatabase};
        ScopedValue<TScenePropertyID> SavedContactDust{ZIKLNKOBJ::ContactDepris, ZIKLNKOBJ::ContactDepris};
        ScopedValue<TAudioPropertyID> SavedContactSound{
            ZLNKWHANDS::m_MaterialProperty_SoundContact, ZLNKWHANDS::m_MaterialProperty_SoundContact};
        ScopedValue<TAudioPropertyID> SavedSoundMaterial{
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial, ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        ScopedValue<ZMSGID> SavedCutSequenceEnd{ZLNKWHANDS::s_msgCutSequenceEnd, ZLNKWHANDS::s_msgCutSequenceEnd};
        ScopedValue<bool> SavedStaticAnims{
            ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS, ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        // Earlier CCom tests may replace the reference cast with a string cast.
        ScopedValue<CCOMTypeCast> ReferenceTypeCast{
            CCOMTypeTable[4], {('r' << 24) | (' ' << 16) | (' ' << 8) | ' ', 1,
                CCOM_TYPE_REF, 4, CCOM_FORMAT_int32}};
    };
}

TEST(InventoryCommands, ConstructorsPreserveNamesDescriptionsAndInheritedCompletion)
{
    CGiveCommand give;
    CGiveAllCommand all;
    EXPECT_STREQ(give.Name(), "Give");
    EXPECT_STREQ(give.Description(), "Gives an item to Hero");
    EXPECT_STREQ(all.Name(), "GiveAll");
    EXPECT_STREQ(all.Description(), "Gives all available items to Hero");
    CGiveCommand namedGive("GiveTest", "test description");
    CGiveAllCommand namedAll("AllTest", "all description");
    EXPECT_STREQ(namedGive.Name(), "GiveTest");
    EXPECT_STREQ(namedAll.Description(), "all description");
    ZCompletionList completion(128);
    completion.Add("existing");
    give.GetTabCompletionList(0, nullptr, &completion);
    all.GetTabCompletionList(0, nullptr, &completion);
    EXPECT_EQ(completion.Count(), 1);
    EXPECT_STREQ(completion.Get(0), "existing");
}

TEST_F(InventoryCommandsTest, GiveRejectsConstructorCapacityWithoutAllocatingAndRetriesAfterRelease)
{
    auto* existing = AddTemplate(Items, "Existing");
    const ZREF existingRef = existing->Result->GetRef();
    Inventory->m_Inventory.Add(existingRef);
    auto* target = DeferredTemplate(Items, "CapacityTarget");
    auto& pool = *existing->Result->m_pStateRemove->m_pAllocator;
    NativeItemPoolPressure pressure(pool);
    ASSERT_TRUE(pressure.DenyNextItem());
    ASSERT_FALSE(ZItem::CanAllocateItemTables());
    const unsigned int allocated = pool.m_iAllocated;
    const unsigned int highWater = pool.m_iHighWaterMark;
    const auto bases = EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager->Count();
    for (bool locked : {false, true})
    {
        SysInterface().m_bRefsLocked = locked;
        Give("CapacityTarget");
        EXPECT_EQ(target->CreateCalls, 0);
        EXPECT_EQ(target->Result, nullptr);
        EXPECT_EQ(pool.m_iAllocated, allocated);
        EXPECT_EQ(pool.m_iHighWaterMark, highWater);
        EXPECT_EQ(EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager->Count(), bases);
        EXPECT_EQ(Inventory->m_Inventory.Count(), 1);
        EXPECT_TRUE(Inventory->m_Inventory.Exists(existingRef));
        EXPECT_EQ(ZGEOM::RefToPtr(existingRef), existing->Result);
        EXPECT_EQ(SysInterface().m_bRefsLocked, locked);
    }
    pressure.Release();
    ASSERT_TRUE(ZItem::CanAllocateItemTables());
    Give("CapacityTarget");
    EXPECT_EQ(target->CreateCalls, 1);
    ASSERT_NE(target->Result, nullptr);
    EXPECT_TRUE(Inventory->m_Inventory.Exists(target->Result->GetRef()));
    EXPECT_EQ(Inventory->m_Inventory.Count(), 2);
    EXPECT_TRUE(SysInterface().m_bRefsLocked);
}

TEST_F(InventoryCommandsTest, GiveAllCapacityStopKeepsPartialBatchAndRestoresLockedRefs)
{
    ExercisePartialCapacityBatch(true);
}

TEST_F(InventoryCommandsTest, GiveAllCapacityStopKeepsPartialBatchAndRestoresUnlockedRefs)
{
    ExercisePartialCapacityBatch(false);
}

TEST_F(InventoryCommandsTest, GiveRejectsMissingArgumentsWithoutReadingArgvOne)
{
    auto* itemTemplate = AddTemplate(Items, "Eagle");
    CGiveCommand command;
    const char* commandOnly[] = {"Give"};
    const char* nullArgument[] = {"Give", nullptr};
    command.Execute(0, nullptr);
    command.Execute(1, commandOnly);
    command.Execute(2, nullptr);
    command.Execute(2, nullArgument);
    EXPECT_EQ(itemTemplate->CreateCalls, 0);
}

TEST_F(InventoryCommandsTest, MissingRuntimeScenePlayerOrInventoryIsHarmless)
{
    auto* itemTemplate = AddTemplate(Items, "Eagle");
    CGiveAllCommand all;
    auto* sys = g_pSysInterface;
    g_pSysInterface = nullptr;
    all.Execute(0, nullptr);
    Give("Eagle");
    g_pSysInterface = sys;
    auto* engine = sys->m_pEngineData;
    sys->m_pEngineData = nullptr;
    all.Execute(0, nullptr);
    Give("Eagle");
    sys->m_pEngineData = engine;
    EngineData().m_pRoot = nullptr;
    all.Execute(0, nullptr);
    Give("Eagle");
    EngineData().m_pRoot = Root;
    auto* scene = EngineData().m_pScene;
    EngineData().m_pScene = nullptr;
    all.Execute(0, nullptr);
    Give("Eagle");
    EngineData().m_pScene = scene;
    g_pGameData = nullptr;
    all.Execute(0, nullptr);
    Give("Eagle");
    g_pGameData = GameData;
    Player->Event = nullptr;
    all.Execute(0, nullptr);
    Give("Eagle");
    Player->Event = Inventory;
    GameData->m_apPlayerIndex[0] = nullptr;
    all.Execute(0, nullptr);
    Give("Eagle");
    GameData->m_apPlayerIndex[0] = Player;
    EXPECT_EQ(itemTemplate->CreateCalls, 0);
}

TEST_F(InventoryCommandsTest, GiveMatchesSubstringsRecursivelyAcrossAllFourGroups)
{
    auto* nested = Make<ZGROUP>("nested");
    Append(Weapons, nested);
    auto* weapon = AddTemplate(nested, "DesertEagle");
    auto* item = AddTemplate(Items, "EAGLEBadge");
    auto* equipmentGroup = Make<ZGROUP>("equipment");
    auto* containerGroup = Make<ZGROUP>("containers");
    Publish("EquipmentsGroup", equipmentGroup);
    Publish("ContainersGroup", containerGroup);
    auto* equipment = AddTemplate(equipmentGroup, "eagleEquipment");
    auto* container = AddTemplate(containerGroup, "eagleContainer");
    auto* other = AddTemplate(Items, "Unrelated");
    Give("eAgLe");
    EXPECT_EQ(weapon->CreateCalls, 1);
    EXPECT_EQ(item->CreateCalls, 1);
    EXPECT_EQ(equipment->CreateCalls, 1);
    EXPECT_EQ(container->CreateCalls, 1);
    EXPECT_EQ(other->CreateCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 4);
}

TEST_F(InventoryCommandsTest, GiveUsesTemplateIdentityNotNamesAndDoesNotStealWorldItems)
{
    auto* first = AddTemplate(Items, "Eagle");
    auto* second = AddTemplate(Weapons, "Eagle");
    auto* worldItem = Make<InventoryItem>("Eagle");
    worldItem->m_rItemTemplate = first->GetRef();
    worldItem->m_rItemOwner = Weapons->GetRef();
    Append(Items, worldItem);
    Give("Eagle");
    Give("Eagle");
    EXPECT_EQ(first->CreateCalls, 1);
    EXPECT_EQ(second->CreateCalls, 1);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 2);
    EXPECT_EQ(worldItem->m_rItemOwner, Weapons->GetRef());
    EXPECT_EQ(worldItem->OwnerCalls, 0);
    EXPECT_FALSE(Inventory->m_Inventory.Exists(worldItem->GetRef()));
    auto* item = static_cast<InventoryItem*>(first->Result);
    EXPECT_EQ(item->m_rItemOwner, Player->GetRef());
    EXPECT_EQ(item->m_lCurrentState, IS_HIDE);
    EXPECT_FALSE(item->Transfer);
    EXPECT_TRUE(item->Update);
    EXPECT_EQ(first->Destination, Root);
    EXPECT_EQ(first->Resource, ZItemTemplate::kItemGroupId);
    EXPECT_FALSE(first->OverrideVisibility);
    EXPECT_FALSE(first->Visible);
}

TEST_F(InventoryCommandsTest, ExistingInvalidInventoryRefsAndWrongGroupTypesAreSkipped)
{
    auto* itemTemplate = AddTemplate(Items, "Eagle");
    auto* baseOnly = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
    Inventory->m_Inventory.Add(0);
    Inventory->m_Inventory.Add(0xFFFFFFFFu);
    Inventory->m_Inventory.Add(baseOnly->GetRef());
    Inventory->m_Inventory.Add(Items->GetRef());
    auto* wrongGroup = Make<InventoryGeom>("not a group");
    Publish("WeaponsGroup", wrongGroup);
    EngineData().GetSceneCom()->SetVal("EquipmentsGroup", -1);
    Give("Eagle");
    EXPECT_EQ(itemTemplate->CreateCalls, 1);
    EXPECT_TRUE(Inventory->m_Inventory.Exists(itemTemplate->Result->GetRef()));
    baseOnly->~ZBaseGeom();
}

TEST_F(InventoryCommandsTest, GiveItemsInGroupCountsMatchesRatherThanSuccessfulInsertions)
{
    auto* existing = AddTemplate(Items, "Eagle");
    Inventory->m_Inventory.Add(existing->Result->GetRef());
    auto* failed = Make<ItemTemplate>("EagleFailed");
    Append(Items, failed);
    CGiveCommand command;
    EXPECT_EQ(command.GiveItemsInGroup(Items, "eAgLe"), 2u);
    EXPECT_EQ(existing->CreateCalls, 0);
    EXPECT_EQ(failed->CreateCalls, 1);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 1);
    EXPECT_EQ(command.GiveItemsInGroup(Items, "unmatched"), 0u);
    EXPECT_EQ(command.GiveItemsInGroup(nullptr, "Eagle"), 0u);
    EXPECT_EQ(command.GiveItemsInGroup(Items, nullptr), 0u);
}

TEST_F(InventoryCommandsTest, GiveAllHandlesMissingGroupsAndRestoresBothLockStates)
{
    EngineData().GetSceneCom()->SetVal("ItemsGroup", -1);
    EngineData().GetSceneCom()->SetVal("WeaponsGroup", 0);
    CGiveAllCommand all;
    for (bool locked : {false, true})
    {
        SysInterface().m_bRefsLocked = locked;
        all.Execute(0, nullptr);
        EXPECT_EQ(SysInterface().m_bRefsLocked, locked);
    }
}

TEST_F(InventoryCommandsTest, GiveAllSkipsNullWeaponAmmoAndFailedCreation)
{
    auto* weapon = Make<WeaponTemplate>("NoAmmoWeapon");
    auto* item = Make<InventoryItem>("NoAmmoWeapon");
    item->m_rItemTemplate = weapon->GetRef();
    weapon->Result = item;
    Append(Weapons, weapon);
    auto* failed = Make<ItemTemplate>("Failed");
    Append(Items, failed);
    CGiveAllCommand all;
    all.Execute(0, nullptr);
    EXPECT_EQ(weapon->CreateCalls, 1);
    EXPECT_EQ(failed->CreateCalls, 1);
    EXPECT_TRUE(Inventory->m_Inventory.Exists(item->GetRef()));
    EXPECT_EQ(Inventory->m_Inventory.Count(), 1);
}

TEST_F(InventoryCommandsTest, GiveAllAddsWeaponAmmoOnceAndRefillsExistingAmmoTo999)
{
    auto* weapon = Make<WeaponTemplate>("Weapon");
    auto* weaponItem = Make<InventoryItem>("Weapon");
    weaponItem->m_rItemTemplate = weapon->GetRef();
    weapon->Result = weaponItem;
    auto* ammoTemplate = Make<AmmoTemplate>("Ammo");
    auto* ammo = Make<InventoryAmmo>("Ammo");
    ammo->m_rItemTemplate = ammoTemplate->GetRef();
    ammoTemplate->m_lProjectilesPerMagazine = 12;
    ammoTemplate->Result = ammo;
    weapon->m_AmmoTemplate.Add(ammoTemplate->GetRef());
    Append(Weapons, weapon);
    Append(Items, ammoTemplate);
    CGiveAllCommand all;
    all.Execute(0, nullptr);
    EXPECT_EQ(ammoTemplate->CreateCalls, 1);
    EXPECT_EQ(ammo->GetNrProjectiles(), 999);
    EXPECT_EQ(ammo->m_rItemOwner, Player->GetRef());
    ammo->SetNrProjectiles(3);
    all.Execute(0, nullptr);
    EXPECT_EQ(weapon->CreateCalls, 1);
    EXPECT_EQ(ammoTemplate->CreateCalls, 1);
    EXPECT_EQ(ammo->GetNrProjectiles(), 999);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 2);
}

TEST_F(InventoryCommandsTest, GiveDoesNotAddWeaponAmmoOrRefillAmmo)
{
    auto* weapon = Make<WeaponTemplate>("Eagle");
    auto* item = Make<InventoryItem>("Eagle");
    item->m_rItemTemplate = weapon->GetRef();
    weapon->Result = item;
    auto* ammoTemplate = Make<AmmoTemplate>("Ammo");
    auto* ammo = Make<InventoryAmmo>("Ammo");
    ammo->m_rItemTemplate = ammoTemplate->GetRef();
    ammoTemplate->Result = ammo;
    weapon->m_AmmoTemplate.Add(ammoTemplate->GetRef());
    Append(Weapons, weapon);
    Give("Eagle");
    EXPECT_EQ(weapon->CreateCalls, 1);
    EXPECT_EQ(ammoTemplate->CreateCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 1);
}

TEST_F(InventoryCommandsTest, GiveAllSnapshotsGroupsBeforeCreationMutatesSiblings)
{
    auto* first = AddTemplate(Items, "First");
    auto* second = AddTemplate(Items, "Second");
    first->MutatedGroup = Items;
    first->MutatedChild = second->BaseGeom();
    first->OnCreate = [](ItemTemplate& itemTemplate)
    {
        // Simulate a script detaching the next template while giving the current one.
        itemTemplate.BaseGeom()->SetNext(nullptr);
        itemTemplate.MutatedChild->SetParent(nullptr);
        itemTemplate.MutatedGroup->m_pGroupLast = itemTemplate.BaseGeom();
    };
    CGiveAllCommand all;
    all.Execute(0, nullptr);
    EXPECT_EQ(first->CreateCalls, 1);
    EXPECT_EQ(second->CreateCalls, 1);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 2);
}

TEST_F(InventoryCommandsTest, GiveAllRevalidatesTemplatesDeletedDuringCreation)
{
    auto* first = AddTemplate(Items, "First");
    auto* second = AddTemplate(Items, "Second");
    first->MutatedChild = second->BaseGeom();
    first->OnCreate = [](ItemTemplate& itemTemplate)
    {
        // A live base-only slot must not assert in ZGEOM::RefToPtr.
        itemTemplate.MutatedChild->m_pExtraGeom = nullptr;
    };
    CGiveAllCommand all;
    all.Execute(0, nullptr);
    EXPECT_EQ(first->CreateCalls, 1);
    EXPECT_EQ(second->CreateCalls, 0);
    second->BaseGeom()->m_pExtraGeom = second;
}

TEST_F(InventoryCommandsTest, GiveAllDoesNotIncludeEquipmentOrContainerGroups)
{
    auto* equipment = Make<ZGROUP>("equipment");
    auto* containers = Make<ZGROUP>("containers");
    Publish("EquipmentsGroup", equipment);
    Publish("ContainersGroup", containers);
    auto* item = AddTemplate(equipment, "Equipment");
    auto* container = AddTemplate(containers, "Container");
    CGiveAllCommand all;
    all.Execute(0, nullptr);
    EXPECT_EQ(item->CreateCalls, 0);
    EXPECT_EQ(container->CreateCalls, 0);
}

TEST_F(InventoryCommandsTest, GiveAllRefillUsesSnapshotWhenAmmoCallbackRemovesAnEntry)
{
    auto* first = Make<InventoryAmmo>("first ammo");
    auto* second = Make<InventoryAmmo>("second ammo");
    auto* third = Make<InventoryAmmo>("third ammo");
    Inventory->m_Inventory.Add(first->GetRef());
    Inventory->m_Inventory.Add(second->GetRef());
    Inventory->m_Inventory.Add(third->GetRef());
    first->Inventory = Inventory;
    first->RemovedRef = second->GetRef();
    first->OnRefill = [](InventoryAmmo& ammo)
    {
        ammo.Inventory->m_Inventory.Remove(ammo.RemovedRef);
    };
    CGiveAllCommand all;
    all.Execute(0, nullptr);
    EXPECT_EQ(first->GetNrProjectiles(), 999);
    EXPECT_NE(second->GetNrProjectiles(), 999);
    EXPECT_EQ(third->GetNrProjectiles(), 999);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 2);
}

TEST_F(InventoryCommandsTest, GiveAllSkipsUnregisteredItemClassesAndLockedCreation)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    itemTemplate->ClassId = 0xFFFFFFFFu;
    ASSERT_EQ(ZGEOM::GetFactory().Find(itemTemplate->ClassId), nullptr);
    CGiveAllCommand all;
    all.Execute(0, nullptr);
    EXPECT_EQ(itemTemplate->CreateCalls, 0);
    itemTemplate->ClassId = ZGROUP::m_TypeId;
    all.Execute(0, nullptr);
    EXPECT_EQ(itemTemplate->CreateCalls, 0);
    itemTemplate->ClassId = ZItem::m_TypeId;
    EngineData().m_pGeomBuffer->LockGeomCreation();
    all.Execute(0, nullptr);
    EngineData().m_pGeomBuffer->UnlockGeomCreation();
    EXPECT_EQ(itemTemplate->CreateCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, GiveAllSkipsInvalidAmmoReferenceAndKeepsTheWeapon)
{
    auto* weapon = Make<WeaponTemplate>("Weapon");
    auto* item = Make<InventoryItem>("Weapon");
    item->m_rItemTemplate = weapon->GetRef();
    weapon->Result = item;
    weapon->m_AmmoTemplate.Add(0xFFFFFFFFu);
    Append(Weapons, weapon);
    CGiveAllCommand all;
    all.Execute(0, nullptr);
    EXPECT_EQ(weapon->CreateCalls, 1);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 1);
}

TEST_F(InventoryCommandsTest, GiveRecognizesExistingTemplateThroughDirectOffsetRef)
{
    auto* itemTemplate = AddTemplate(Items, "Eagle");
    auto* existing = Make<InventoryItem>("existing Eagle");
    const uint32_t index = ZBaseGeom::GetBaseGeomOffsetFromPtr(itemTemplate->BaseGeom()) - 1;
    // ZGeomBuffer's original direct-reference encoding, not an absolute address.
    existing->m_rItemTemplate = 0x40000000u | (index * sizeof(ZBaseGeom));
    Inventory->m_Inventory.Add(existing->GetRef());
    Give("Eagle");
    EXPECT_EQ(itemTemplate->CreateCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 1);
}

TEST_F(InventoryCommandsTest, GiveEmptySubstringMatchesAllButNoMatchLeavesInventoryUnchanged)
{
    auto* itemTemplate = AddTemplate(Items, "Eagle");
    SysInterface().m_bRefsLocked = true;
    Give("unmatched");
    EXPECT_EQ(itemTemplate->CreateCalls, 0);
    EXPECT_TRUE(SysInterface().m_bRefsLocked);
    Give("");
    EXPECT_EQ(itemTemplate->CreateCalls, 1);
    EXPECT_TRUE(SysInterface().m_bRefsLocked);
}

TEST_F(InventoryCommandsTest, CreationCanInvalidateReturnedItemWithoutAnotherDereference)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    itemTemplate->OnCreate = [](ItemTemplate& source)
    {
        source.Result->BaseGeom()->m_pExtraGeom = nullptr;
    };
    Give("Item");
    EXPECT_EQ(item->OwnerCalls, 0);
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
    item->BaseGeom()->m_pExtraGeom = item;
}

TEST_F(InventoryCommandsTest, CreationCanInvalidateCurrentTemplateAndPendingItemIsCleaned)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    itemTemplate->OnCreate = [](ItemTemplate& source)
    {
        source.BaseGeom()->m_pExtraGeom = nullptr;
    };
    Give("Item");
    EXPECT_EQ(item->DeleteCalls, 1);
    EXPECT_EQ(item->OwnerCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
    itemTemplate->BaseGeom()->m_pExtraGeom = itemTemplate;
}

TEST_F(InventoryCommandsTest, CreationAdoptionDoesNotHideStealOrDeleteTheItem)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    item->OtherOwner = Weapons->GetRef();
    itemTemplate->OnCreate = [](ItemTemplate& source)
    {
        auto* item = static_cast<InventoryItem*>(source.Result);
        item->m_rItemOwner = item->OtherOwner;
    };
    Give("Item");
    EXPECT_EQ(item->m_lCurrentState, eIS_NORMAL);
    EXPECT_EQ(item->m_rItemOwner, Weapons->GetRef());
    EXPECT_EQ(item->OwnerCalls, 0);
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, CreationTargetChangeCleansUnownedPendingItem)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    item->Player = Player;
    itemTemplate->OnCreate = [](ItemTemplate& source)
    {
        static_cast<InventoryItem*>(source.Result)->Player->Event = nullptr;
    };
    Give("Item");
    EXPECT_EQ(item->DeleteCalls, 1);
    EXPECT_EQ(item->OwnerCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, StateCallbackTargetReplacementCleansHiddenPendingItem)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    item->Player = Player;
    item->Target = MakeInventory();
    item->OnState = [](InventoryItem& item) { item.Player->Event = item.Target; };
    Give("Item");
    EXPECT_EQ(item->m_lCurrentState, IS_HIDE);
    EXPECT_EQ(item->DeleteCalls, 1);
    EXPECT_EQ(item->OwnerCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
    EXPECT_EQ(item->Target->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, StateCallbackCurrentItemDeletionStopsFurtherUse)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    item->OnState = [](InventoryItem& item) { item.BaseGeom()->m_pExtraGeom = nullptr; };
    Give("Item");
    EXPECT_EQ(item->OwnerCalls, 0);
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
    item->BaseGeom()->m_pExtraGeom = item;
}

TEST_F(InventoryCommandsTest, StateCallbackTemplateDeletionCleansPendingItem)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    item->OnState = [](InventoryItem& item)
    {
        ZGEOM::RefToPtr(item.m_rItemTemplate)->BaseGeom()->m_pExtraGeom = nullptr;
    };
    Give("Item");
    EXPECT_EQ(item->DeleteCalls, 1);
    EXPECT_EQ(item->OwnerCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
    itemTemplate->BaseGeom()->m_pExtraGeom = itemTemplate;
}

TEST_F(InventoryCommandsTest, StateCallbackAdoptionIntoAnotherInventoryWithoutOwnerIsPreserved)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    item->Target = MakeInventory();
    item->OnState = [](InventoryItem& item) { item.Target->m_Inventory.Add(item.GetRef()); };
    Give("Item");
    EXPECT_EQ(item->m_rItemOwner, 0u);
    EXPECT_EQ(item->OwnerCalls, 0);
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_TRUE(item->Target->m_Inventory.Exists(item->GetRef()));
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, StateCallbackRepurposedItemIsNotDeleted)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* replacementTemplate = Make<ItemTemplate>("Replacement");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    item->OtherTemplate = replacementTemplate->GetRef();
    item->OnState = [](InventoryItem& item) { item.m_rItemTemplate = item.OtherTemplate; };
    Give("Item");
    EXPECT_EQ(item->m_rItemTemplate, replacementTemplate->GetRef());
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_EQ(item->OwnerCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, OwnershipCallbackAdoptionIsNotStolenOrDeleted)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    item->OtherOwner = Weapons->GetRef();
    item->OnOwner = [](InventoryItem& item) { item.m_rItemOwner = item.OtherOwner; };
    Give("Item");
    EXPECT_EQ(item->OwnerCalls, 1);
    EXPECT_EQ(item->m_rItemOwner, Weapons->GetRef());
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, OwnershipCallbackDuplicateIsRecheckedImmediatelyBeforeInsertion)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    auto* duplicate = Make<InventoryItem>("Duplicate");
    duplicate->m_rItemTemplate = itemTemplate->GetRef();
    item->Duplicate = duplicate;
    item->Target = Inventory;
    item->OnOwner = [](InventoryItem& item) { item.Target->m_Inventory.Add(item.Duplicate->GetRef()); };
    Give("Item");
    EXPECT_EQ(item->DeleteCalls, 1);
    EXPECT_EQ(duplicate->DeleteCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 1);
    EXPECT_TRUE(Inventory->m_Inventory.Exists(duplicate->GetRef()));
    EXPECT_FALSE(Inventory->m_Inventory.Exists(item->GetRef()));
}

TEST_F(InventoryCommandsTest, OwnershipCallbackTargetChangeCleansOnlyCommandOwnedPending)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    item->Player = Player;
    item->OnOwner = [](InventoryItem& item) { item.Player->Event = nullptr; };
    Give("Item");
    EXPECT_EQ(item->OwnerCalls, 1);
    EXPECT_EQ(item->DeleteCalls, 1);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, AmmoInitializationCallbackAbortCleansUnownedPending)
{
    auto* itemTemplate = Make<AmmoTemplate>("Ammo");
    auto* item = Make<InventoryAmmo>("Ammo");
    item->m_rItemTemplate = itemTemplate->GetRef();
    itemTemplate->Result = item;
    itemTemplate->m_lProjectilesPerMagazine = 12;
    item->Player = Player;
    item->OnAdd = [](InventoryAmmo& item) { item.Player->Event = nullptr; };
    Append(Items, itemTemplate);
    Give("Ammo");
    EXPECT_EQ(item->DeleteCalls, 1);
    EXPECT_EQ(item->OwnerCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, AmmoOwnershipCallbackAdoptionRollsBackOnlyCommandMembership)
{
    auto* itemTemplate = Make<AmmoTemplate>("Ammo");
    auto* item = Make<InventoryAmmo>("Ammo");
    item->m_rItemTemplate = itemTemplate->GetRef();
    itemTemplate->Result = item;
    itemTemplate->m_lProjectilesPerMagazine = 12;
    item->OtherOwner = Weapons->GetRef();
    item->OnOwner = [](InventoryAmmo& item) { item.m_rItemOwner = item.OtherOwner; };
    Append(Items, itemTemplate);
    Give("Ammo");
    EXPECT_EQ(item->m_rItemOwner, Weapons->GetRef());
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_EQ(item->OwnerCalls, 1);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, AmmoOwnershipCallbackTargetChangeCleansPendingAndItsMembership)
{
    auto* itemTemplate = Make<AmmoTemplate>("Ammo");
    auto* item = Make<InventoryAmmo>("Ammo");
    item->m_rItemTemplate = itemTemplate->GetRef();
    itemTemplate->Result = item;
    itemTemplate->m_lProjectilesPerMagazine = 12;
    item->Player = Player;
    item->OnOwner = [](InventoryAmmo& item) { item.Player->Event = nullptr; };
    Append(Items, itemTemplate);
    Give("Ammo");
    EXPECT_EQ(item->DeleteCalls, 1);
    EXPECT_EQ(item->OwnerCalls, 1);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, StateCallbackOwnerAdoptionIsNotOverwritten)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    item->OtherOwner = Weapons->GetRef();
    item->OnState = [](InventoryItem& item) { item.m_rItemOwner = item.OtherOwner; };
    Give("Item");
    EXPECT_EQ(item->m_rItemOwner, Weapons->GetRef());
    EXPECT_EQ(item->OwnerCalls, 0);
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, OwnershipCallbackCanAdoptPendingItemIntoTheTargetInventory)
{
    auto* itemTemplate = AddTemplate(Items, "Item");
    auto* item = static_cast<InventoryItem*>(itemTemplate->Result);
    item->Target = Inventory;
    item->OnOwner = [](InventoryItem& item) { item.Target->m_Inventory.Add(item.GetRef()); };
    Give("Item");
    EXPECT_EQ(item->OwnerCalls, 1);
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 1);
    EXPECT_TRUE(Inventory->m_Inventory.Exists(item->GetRef()));
}

TEST_F(InventoryCommandsTest, AmmoOwnershipCallbackForeignInventoryAdoptionIsPreserved)
{
    auto* itemTemplate = Make<AmmoTemplate>("Ammo");
    auto* item = Make<InventoryAmmo>("Ammo");
    item->m_rItemTemplate = itemTemplate->GetRef();
    itemTemplate->Result = item;
    itemTemplate->m_lProjectilesPerMagazine = 12;
    item->Inventory = MakeInventory();
    item->OtherOwner = Weapons->GetRef();
    item->OnOwner = [](InventoryAmmo& item)
    {
        item.Inventory->m_Inventory.Add(item.GetRef());
        item.m_rItemOwner = item.OtherOwner;
    };
    Append(Items, itemTemplate);
    Give("Ammo");
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_EQ(item->m_rItemOwner, Weapons->GetRef());
    EXPECT_TRUE(item->Inventory->m_Inventory.Exists(item->GetRef()));
    EXPECT_EQ(Inventory->m_Inventory.Count(), 0);
}

TEST_F(InventoryCommandsTest, GiveAmmoPreservesPcInitializationAndInsertionBeforeOwnership)
{
    auto* itemTemplate = Make<AmmoTemplate>("Ammo");
    auto* item = Make<InventoryAmmo>("Ammo");
    item->m_rItemTemplate = itemTemplate->GetRef();
    itemTemplate->Result = item;
    itemTemplate->m_lProjectilesPerMagazine = 12;
    item->Inventory = Inventory;
    item->OnOwner = [](InventoryAmmo& item)
    {
        EXPECT_EQ(item.m_lCurrentState, IS_HIDE);
        EXPECT_EQ(item.GetNrProjectiles(), 12);
        EXPECT_TRUE(item.Inventory->m_Inventory.Exists(item.GetRef()));
        EXPECT_FALSE(item.Transfer);
        EXPECT_TRUE(item.Update);
    };
    Append(Items, itemTemplate);
    Give("Ammo");
    EXPECT_EQ(item->m_rItemOwner, Player->GetRef());
    EXPECT_EQ(item->OwnerCalls, 1);
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 1);
    EXPECT_EQ(item->GetNrProjectiles(), 12);
}

TEST_F(InventoryCommandsTest, AmmoOwnershipCallbackDuplicateDoesNotLeaveDuplicatePendingEntry)
{
    auto* itemTemplate = Make<AmmoTemplate>("Ammo");
    auto* item = Make<InventoryAmmo>("Ammo");
    auto* duplicate = Make<InventoryAmmo>("Duplicate");
    item->m_rItemTemplate = duplicate->m_rItemTemplate = itemTemplate->GetRef();
    itemTemplate->Result = item;
    itemTemplate->m_lProjectilesPerMagazine = 12;
    item->Inventory = Inventory;
    item->RemovedRef = duplicate->GetRef();
    item->OnOwner = [](InventoryAmmo& item) { item.Inventory->m_Inventory.Add(item.RemovedRef); };
    Append(Items, itemTemplate);
    Give("Ammo");
    EXPECT_EQ(item->DeleteCalls, 1);
    EXPECT_EQ(duplicate->DeleteCalls, 0);
    EXPECT_EQ(Inventory->m_Inventory.Count(), 1);
    EXPECT_TRUE(Inventory->m_Inventory.Exists(duplicate->GetRef()));
    EXPECT_FALSE(Inventory->m_Inventory.Exists(item->GetRef()));
}

TEST_F(InventoryCommandsTest, AmmoOwnershipCallbackRepurposedItemKeepsItsAdoptedMembership)
{
    auto* itemTemplate = Make<AmmoTemplate>("Ammo");
    auto* replacement = Make<AmmoTemplate>("Replacement");
    auto* item = Make<InventoryAmmo>("Ammo");
    item->m_rItemTemplate = itemTemplate->GetRef();
    itemTemplate->Result = item;
    itemTemplate->m_lProjectilesPerMagazine = 12;
    item->RemovedRef = replacement->GetRef();
    item->OnOwner = [](InventoryAmmo& item) { item.m_rItemTemplate = item.RemovedRef; };
    Append(Items, itemTemplate);
    Give("Ammo");
    EXPECT_EQ(item->DeleteCalls, 0);
    EXPECT_EQ(item->m_rItemTemplate, replacement->GetRef());
    EXPECT_EQ(item->m_rItemOwner, Player->GetRef());
    EXPECT_TRUE(Inventory->m_Inventory.Exists(item->GetRef()));
}

TEST_F(InventoryCommandsTest, GiveAllSkipsStaleCuiAndRestoresRefsAfterCreationFailure)
{
    Inventory->m_rCUI = 0xFFFFFFFFu;
    auto* item = AddTemplate(Items, "Item");
    auto* failed = Make<ItemTemplate>("Failed");
    Append(Items, failed);
    SysInterface().m_bRefsLocked = true;
    CGiveAllCommand all;
    all.Execute(0, nullptr);
    EXPECT_TRUE(SysInterface().m_bRefsLocked);
    EXPECT_EQ(item->CreateCalls, 1);
    EXPECT_EQ(failed->CreateCalls, 1);
    EXPECT_TRUE(Inventory->m_Inventory.Exists(item->Result->GetRef()));
}
