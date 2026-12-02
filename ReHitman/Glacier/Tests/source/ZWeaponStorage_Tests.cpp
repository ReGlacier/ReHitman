#include <BloodMoney/Game/ZWeaponStorage.h>
#include <BloodMoney/Game/ZHitmanWeaponStorage.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>
#include <cstddef>
#include <initializer_list>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(!std::is_abstract_v<ZSTDOBJ>);
    static_assert(sizeof(ZWeaponStorage) == 0xE8);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZWeaponStorage>);
    static_assert(std::is_same_v<decltype(&ZWeaponStorage::LoadObject), decltype(&ZBaseConRout::LoadObject)>);
    static_assert(std::is_same_v<decltype(&ZWeaponStorage::SaveObject), decltype(&ZBaseConRout::SaveObject)>);
    static_assert(std::is_same_v<decltype(&ZWeaponStorage::UnknownCommand), decltype(&ZBaseConRout::UnknownCommand)>);

    class StorageGame final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
        void AddItemOnGround(ZItem*) override {}
        void RemoveItemOnGround(ZItem*) override {}
    };

    class StorageTemplate final : public ZHM3ItemTemplateWeapon
    {
    public:
        using ZHM3ItemTemplateWeapon::ZHM3ItemTemplateWeapon;
        int GetWeaponType() override { return WeaponType; }
        ZItem* CreateItem(ZGROUP* group, unsigned int id, bool overrideVisible, bool visible) override
        {
            ++Creates;
            Group = group;
            GroupId = id;
            OverrideVisible = overrideVisible;
            Visible = visible;
            return Result;
        }
        int WeaponType = 1;
        int Creates = 0;
        ZItem* Result = nullptr;
        ZGROUP* Group = nullptr;
        unsigned int GroupId = 0;
        bool OverrideVisible = true;
        bool Visible = true;
    };

    class StorageWeapon final : public ZHM3ItemWeapon
    {
    public:
        StorageWeapon(const char* name, ZBaseGeom* base) : ZHM3ItemWeapon(name, base)
        {
            m_rMuzzleLight = 0;
        }
        ZItemTemplateWeapon* GetWeaponTemplate() override { return Template; }
        EHM3ItemType GetHM3ItemType() override { return Type; }
        ZGEOM* GetItemOwner() const override { return Owner; }
        void Place(const ZMat3x3& matrix, const ZVector3& position) override
        {
            ++Placements;
            Matrix = matrix;
            Position = position;
        }
        StorageTemplate* Template = nullptr;
        EHM3ItemType Type = static_cast<EHM3ItemType>(37);
        ZGEOM* Owner = nullptr;
        int Placements = 0;
        ZMat3x3 Matrix;
        ZVector3 Position;
    };

    class StorageInput : public IInputSerializerStream
    {
    public:
        bool Visit(ISerializerVisitor*) override { return true; }
    };

    // Uses the real input/output REF converters and RTP callbacks; only the wire is recorded.
    template <bool Saving>
    class StorageStream final : public std::conditional_t<Saving, IOutputSerializerStream, StorageInput>
    {
    public:
        using Type = ISerializerStream::EPropertyType;
        explicit StorageStream(ISerializerStream::EContent content = ISerializerStream::CONTENT_SavedGame)
        {
            this->m_Type = ISerializerStream::TYPE_TagsAndDictionary;
            this->m_Content = content;
        }
        ~StorageStream() override { this->End(); }

        void Skip() override { ++Unexpected; }
        void ExchangeContainer(ZToken, unsigned int*) override { ++Unexpected; }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ++Unexpected; }
        ZToken GetToken(const char* name) override
        {
            EXPECT_EQ(name, nullptr);
            return ZToken::Void;
        }
        void BeginArray(ZToken, unsigned int count) override { Arrays.push_back(count); }
        void EndArray() override { ++ArrayEnds; }
        void ExchangeHeader(ZToken, Type type) override { Types.push_back(type); }
        void ExchangeFooter(Type) override { ++Footers; }
        void ExchangeData(ZSerializable*) override { ++Unexpected; }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ++Unexpected; }
        void ExchangeData(void*, const ZEnumInfo*) override { ++Unexpected; }
        void ExchangeData(zstring&) override { ++Unexpected; }
        void ExchangeData(const char*& value) override
        {
            if constexpr (Saving) ++Unexpected;
            else { value = StringValue; ++StringCalls; }
        }
        void ExchangeData(double&) override { ++Unexpected; }
        void ExchangeData(float&) override { ++Unexpected; }
        void ExchangeData(uint8_t&) override { ++Unexpected; }
        void ExchangeData(int8_t&) override { ++Unexpected; }
        void ExchangeData(uint16_t&) override { ++Unexpected; }
        void ExchangeData(int16_t&) override { ++Unexpected; }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t& value) override { Number(value); }
        void ExchangeData(bool&) override { ++Unexpected; }
        template <typename T> void Number(T& value)
        {
            if constexpr (Saving)
                Values.push_back(static_cast<uint32_t>(value));
            else
            {
                ASSERT_LT(Cursor, Values.size());
                value = static_cast<T>(Values[Cursor++]);
            }
        }
        std::vector<uint32_t> Values;
        std::vector<unsigned int> Arrays;
        std::vector<Type> Types;
        const char* StringValue = nullptr;
        int StringCalls = 0;
        size_t Cursor = 0;
        int ArrayEnds = 0;
        int Footers = 0;
        int Unexpected = 0;
    };

    class WeaponStorageTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousGame = g_pGameData;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 64, 65536, 4096, 16384);
            Game = ZUniMemory::New<StorageGame>();
            g_pGameData = Game;
            Root = MakeGeom<ZSTDOBJ>();
            Host = MakeGeom<ZSTDOBJ>();
        }
        void TearDown() override
        {
            for (auto* event : Events)
            {
                event->m_pBaseGeom = nullptr;
                event->Delete();
            }
            for (auto it = Geoms.rbegin(); it != Geoms.rend(); ++it)
            {
                auto* base = (*it)->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(*it);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }
        template <typename T> T* MakeGeom()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("storage test", base);
            if (Root)
                base->SetParent(Root->BaseGeom());
            Geoms.push_back(geom);
            return geom;
        }
        ZWeaponStorage* Storage(const char* name = "ZWeaponStorage", bool init = true)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event) return nullptr;
            Events.push_back(event);
            auto* storage = dynamic_cast<ZWeaponStorage*>(event);
            if (storage)
            {
                storage->m_pBaseGeom = Host;
                if (init) storage->Init();
            }
            return storage;
        }
        StorageWeapon* Weapon(int weaponType = 1, int identity = 37)
        {
            auto* weapon = MakeGeom<StorageWeapon>();
            weapon->Template = MakeGeom<StorageTemplate>();
            weapon->Template->WeaponType = weaponType;
            weapon->Template->m_eHM3ItemType = static_cast<EHM3ItemType>(identity);
            weapon->Type = static_cast<EHM3ItemType>(identity);
            return weapon;
        }
        void Seed(ZWeaponStorage& storage, std::initializer_list<StorageWeapon*> weapons)
        {
            storage.m_iNrOfRiflesInBox = storage.m_iNrOfPistolsInBox = 0;
            int i = 0;
            for (auto* weapon : weapons)
            {
                storage.m_aWeapons[i++] = weapon;
                const int type = weapon->Template->WeaponType;
                if (type >= 2 && type <= 6) ++storage.m_iNrOfRiflesInBox;
                else ++storage.m_iNrOfPistolsInBox;
            }
        }
        ZGEOM* Root = nullptr;
        ZGEOM* Host = nullptr;
        std::vector<ZGEOM*> Geoms;
        std::vector<ZBaseConRout*> Events;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        ZGameData* PreviousGame = nullptr;
        StorageGame* Game = nullptr;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };

    TEST_F(WeaponStorageTest, HitmanStorageFactoryAndFivePropertySchemaMatchPc)
    {
        for (const char* alias : {"ZHitmanWeaponStorage", "ZGEOM_ZHitmanWeaponStorage"})
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            ASSERT_NE(event, nullptr);
            Events.push_back(event);
            auto* storage = dynamic_cast<ZHitmanWeaponStorage*>(event);
            ASSERT_NE(storage, nullptr);
            EXPECT_EQ(sizeof(*storage), 0x100u);
            EXPECT_EQ(storage->GetRoutClassInfo()->Size(), 0x100u);
            EXPECT_EQ(storage->GetRoutClassInfo()->RoutCases(), 0u);
            EXPECT_EQ(storage->GetRoutClassInfo()->m_lPrio, 0);
            EXPECT_STREQ(storage->EventName(), "ZHitmanWeaponStorage");
            EXPECT_EQ(storage->m_Storage.m_aLayers[0], 0);
            EXPECT_EQ(storage->m_Storage.m_aLayers[1], 0);
            EXPECT_EQ(storage->m_iNrOfRiflesInBox, 0);
            EXPECT_EQ(storage->m_iNrOfPistolsInBox, 0);
            EXPECT_FLOAT_EQ(storage->m_fAllowUpdateStorageTime, 0.0f);
            const auto& info = storage->GetProperties();
            EXPECT_EQ(&info, &ZHitmanWeaponStorage::Info);
            EXPECT_EQ(info.Name, nullptr);
            EXPECT_EQ(info.Super, &ZEventBase::Info);
            const uintptr_t offsets[] = {0x44, 0x84, 0x88, 0x8C, 0xFC};
            auto* node = info.First;
            for (unsigned i = 0; i < 5; ++i)
            {
                ASSERT_NE(node, nullptr);
                EXPECT_EQ(node->m_Name, nullptr);
                EXPECT_EQ(node->m_Filter, i == 0 ? 1u : 2u);
                auto* property = reinterpret_cast<RTP::ZDataProperty<uint8_t>*>(node);
                const auto* field = reinterpret_cast<const uint8_t*>(static_cast<ZSerializableBase*>(storage))
                    + reinterpret_cast<uintptr_t>(property->m_Offset);
                EXPECT_EQ(field, reinterpret_cast<const uint8_t*>(storage) + offsets[i]);
                node = node->m_Next;
            }
            EXPECT_EQ(node, nullptr);
            const auto* boxType = reinterpret_cast<RTP::ZEnumProperty*>(info.First);
            EXPECT_EQ(boxType->m_VirtualTable, &RTP::VirtualTables::Enum);
            ASSERT_NE(boxType->m_Info, nullptr);
            EXPECT_EQ(boxType->m_Info->m_Size, 4u);
        }
    }

    TEST_F(WeaponStorageTest, FactoryRegistersBothNamesAndNativeMetadata)
    {
        auto* storage = Storage("ZWeaponStorage", false);
        ASSERT_NE(storage, nullptr);
        EXPECT_EQ(storage->m_iNrOfRiflesInBox, 0);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 0);
        EXPECT_STREQ(storage->EventName(), "ZWeaponStorage");
        EXPECT_EQ(storage->GetEventPriority(), ZEventBase::PRIORITY_Normal);
        EXPECT_EQ(storage->GetRoutClassInfo()->RoutCases(), 0u);
        EXPECT_STREQ(storage->GetRoutClassInfo()->m_szGeomName, "ZGEOM");
        EXPECT_EQ(storage->GetRoutClassInfo()->m_lPrio, 0);
        EXPECT_EQ(&storage->GetProperties(), &ZWeaponStorage::Info);
        EXPECT_NE(Storage("ZGEOM_ZWeaponStorage"), nullptr);
        const auto ref = storage->m_Ref;
        EXPECT_EQ(ZEventBase::RefToPtr(ref), storage);
        storage->Init();
        auto* weapon = Weapon();
        Seed(*storage, {weapon});
        const auto weaponRef = weapon->GetRef();
        auto& buffer = ZEventBuffer::Instance();
        ASSERT_NE(ref, 0u);
                auto* refSlot = buffer.m_EventRefs->REF2Ptr(ref - 1);
        ASSERT_NE(refSlot, nullptr);
        const auto refsBefore = buffer.m_EventRefs->Count();
        const auto eventsBefore = buffer.m_lNrAllocatedEvents;
        const auto ramBefore = buffer.m_lAllocatedEventsRam;
        storage->m_pBaseGeom = nullptr;
        storage->Delete();
        Events.erase(Events.begin());
        EXPECT_EQ(buffer.m_lNrAllocatedEvents, eventsBefore - 1);
        EXPECT_EQ(buffer.m_lAllocatedEventsRam, ramBefore - sizeof(ZWeaponStorage));

        EXPECT_FALSE(buffer.m_EventRefs->IsAllocated(refSlot));
        EXPECT_EQ(buffer.m_EventRefs->Count(), refsBefore - 1);
        EXPECT_EQ(ZGEOM::RefToPtr(weaponRef), weapon);
    }

    TEST_F(WeaponStorageTest, InitClearsPointersButPreservesCountersAndReference)
    {
        Host->BaseGeom()->m_vPos = ZVector3(4, 5, 6);
        auto* storage = Storage();
        ASSERT_NE(storage, nullptr);
        auto* weapon = Weapon();
        for (auto& entry : storage->m_aWeapons) entry = weapon;
        storage->m_iNrOfRiflesInBox = 3;
        storage->m_iNrOfPistolsInBox = 4;
        storage->m_rStoragePosDir = Host->GetRef();
        storage->Init();
        for (auto* entry : storage->m_aWeapons) EXPECT_EQ(entry, nullptr);
        EXPECT_EQ(storage->m_iNrOfRiflesInBox, 3);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 4);
        EXPECT_EQ(storage->m_rStoragePosDir, Host->GetRef());
        EXPECT_EQ(storage->m_vPos, ZVector3(4, 5, 6));
        EXPECT_EQ(storage->m_vSize, ZVector3(50, 20, 25));
    }

    TEST_F(WeaponStorageTest, PostLoadRefreshesTransformWithoutErasingSavedWeapons)
    {
        auto* storage = Storage();
        ASSERT_NE(storage, nullptr);
        auto* weapon = Weapon(2);
        Seed(*storage, {weapon});
        Host->BaseGeom()->m_vPos = ZVector3(7, 8, 9);
        storage->m_vSize = ZVector3(1);
        StorageStream<false> stream;
        EXPECT_TRUE(storage->PostLoad(stream));
        EXPECT_EQ(storage->m_aWeapons[0], weapon);
        EXPECT_EQ(storage->m_iNrOfRiflesInBox, 1);
        EXPECT_EQ(storage->m_vPos, ZVector3(7, 8, 9));
        EXPECT_EQ(storage->m_vSize, ZVector3(50, 20, 25));
    }

    TEST_F(WeaponStorageTest, RepositionSeparatesRifleAndPistolSlotsAndRotatesAllRows)
    {
        auto* storage = Storage();
        ASSERT_NE(storage, nullptr);
        auto* r0 = Weapon(2);
        auto* p0 = Weapon(1);
        auto* r1 = Weapon(6);
        auto* p1 = Weapon(7);
        Seed(*storage, {r0, p0, r1, p1});
        storage->m_mMat = ZMat3x3(0, 0, 1, 0, 1, 0, -1, 0, 0);
        storage->m_vPos = ZVector3(100, 200, 300);
        storage->RepositionWeapons();
        const float step = 80.0f * 0.07692308f;
        EXPECT_EQ(r0->Position, ZVector3(140, 220, 301));
        EXPECT_EQ(p0->Position, ZVector3(140, 200, 317));
        EXPECT_FLOAT_EQ(r1->Position.x, 140 - step);
        EXPECT_FLOAT_EQ(p1->Position.x, 140 - step);
        const ZMat3x3 expected(1, 0, 0, 0, 0, -1, 0, 1, 0);
        for (auto* weapon : {r0, p0, r1, p1})
        {
            EXPECT_EQ(weapon->Placements, 1);
            EXPECT_EQ(weapon->Matrix, expected);
        }
    }

    TEST_F(WeaponStorageTest, RemovalSwapsLastEntryAndDoesNotReposition)
    {
        auto* storage = Storage();
        ASSERT_NE(storage, nullptr);
        auto* rifle = Weapon(6);
        auto* pistol = Weapon(1);
        auto* absent = Weapon(7);
        Seed(*storage, {rifle, pistol});
        EXPECT_FALSE(storage->RemoveWeapon(absent));
        EXPECT_TRUE(storage->RemoveWeapon(rifle));
        EXPECT_EQ(storage->m_aWeapons[0], pistol);
        EXPECT_EQ(storage->m_aWeapons[1], nullptr);
        EXPECT_EQ(storage->m_iNrOfRiflesInBox, 0);
        EXPECT_EQ(pistol->Placements, 0);
        EXPECT_TRUE(storage->RemoveWeapon(pistol));
        EXPECT_EQ(storage->m_aWeapons[0], nullptr);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 0);
        EXPECT_FALSE(storage->RemoveWeapon(pistol));
    }

    TEST_F(WeaponStorageTest, IdentityQueriesUseVirtualIdentityAndReturnFirstReference)
    {
        auto* storage = Storage();
        ASSERT_NE(storage, nullptr);
        auto* first = Weapon(2, 37);
        auto* second = Weapon(1, 37);
        auto* other = Weapon(7, 39);
        Seed(*storage, {first, second, other});
        const auto type = first->Type;
        EXPECT_EQ(storage->NrOfWeaponInStorage(type), 2);
        EXPECT_TRUE(storage->IsWeaponInStorage(type));
        EXPECT_EQ(storage->GetWeaponRefFromStorage(type), first->GetRef());
        const auto missing = static_cast<EHM3ItemType>(46);
        EXPECT_EQ(storage->NrOfWeaponInStorage(missing), 0);
        EXPECT_FALSE(storage->IsWeaponInStorage(missing));
        EXPECT_EQ(storage->GetWeaponRefFromStorage(missing), 0u);
    }

    TEST_F(WeaponStorageTest, UpdateKeepsEdgesIgnoresHeightAndSkipsSwappedReplacement)
    {
        auto* storage = Storage();
        ASSERT_NE(storage, nullptr);
        auto* edge = Weapon();
        edge->BaseGeom()->m_vPos = ZVector3(-51, 10000, 26);
        edge->BaseGeom()->m_vCen = ZVector3(1000);
        Seed(*storage, {edge});
        storage->UpdateStorage();
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 1);
        EXPECT_EQ(edge->Placements, 0);
        auto* outside = Weapon();
        outside->BaseGeom()->m_vPos = ZVector3(51.01f, 0, 0);
        auto* owned = Weapon();
        owned->Owner = Host;
        Seed(*storage, {outside, edge, owned});
        storage->UpdateStorage();
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 2);
        EXPECT_EQ(storage->m_aWeapons[0], owned);
        EXPECT_EQ(owned->Placements, 1);
        EXPECT_EQ(edge->Placements, 1);
        storage->UpdateStorage();
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 1);
        EXPECT_EQ(storage->m_aWeapons[0], edge);
    }

    TEST_F(WeaponStorageTest, PlacementAllowsDuplicatesAndOnlyEnforcesTotalCapacity)
    {
        auto* storage = Storage();
        ASSERT_NE(storage, nullptr);
        auto* rifle = Weapon(2);
        for (int i = 0; i < 28; ++i) storage->PlaceWeaponInStorage(rifle);
        EXPECT_EQ(storage->m_iNrOfRiflesInBox, 28);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 0);
        const int calls = rifle->Placements;
        storage->PlaceWeaponInStorage(rifle);
        EXPECT_EQ(storage->m_iNrOfRiflesInBox, 28);
        EXPECT_EQ(rifle->Placements, calls);
    }

    TEST_F(WeaponStorageTest, TransformOverrideNegatesFirstRowAndMissingReferencePreservesOutputs)
    {
        auto* storage = Storage();
        ASSERT_NE(storage, nullptr);
        ZVector3 position(1, 2, 3), direction(4, 5, 6);
        storage->m_rStoragePosDir = 0;
        storage->GetStoragePosDir(position, direction);
        EXPECT_EQ(position, ZVector3(1, 2, 3));
        EXPECT_EQ(direction, ZVector3(4, 5, 6));
        Host->BaseGeom()->m_vPos = ZVector3(7, 8, 9);
        Host->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, 0, 1, 0, -1, 0, 0);
        storage->m_rStoragePosDir = Host->GetRef();
        storage->GetStoragePosDir(position, direction);
        EXPECT_EQ(position, ZVector3(7, 8, 9));
        EXPECT_EQ(direction, ZVector3(0, 0, -1));
    }

    TEST_F(WeaponStorageTest, InitializationCreatesOnlyOneWeaponPerDeficitAndHandlesCreationFailure)
    {
        auto* storage = Storage();
        ASSERT_NE(storage, nullptr);
        auto* weapon = Weapon();
        auto* type = weapon->Template;
        type->Result = weapon;
        storage->InitializeStorageWithWeapon(type, 5);
        EXPECT_EQ(type->Creates, 1);
        EXPECT_EQ(type->Group, static_cast<ZGROUP*>(EngineData().m_pRoot));
        EXPECT_EQ(type->GroupId, ZItemTemplate::kItemGroupId);
        EXPECT_FALSE(type->OverrideVisible);
        EXPECT_FALSE(type->Visible);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 1);
        storage->InitializeStorageWithWeapon(type, 1);
        storage->InitializeStorageWithWeapon(type, -1);
        EXPECT_EQ(type->Creates, 1);
        type->Result = nullptr;
        storage->InitializeStorageWithWeapon(type, 2);
        EXPECT_EQ(type->Creates, 2);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 1);
    }

    TEST_F(WeaponStorageTest, LevelLoadOnlyExchangesThePositionReference)
    {
        auto* storage = Storage();
        ASSERT_NE(storage, nullptr);
        auto* weapon = Weapon(2);
        Seed(*storage, {weapon});
        storage->m_rStoragePosDir = Host->GetRef();
        auto info = storage->GetProperties();
        info.Super = nullptr;
        StorageStream<false> input(ISerializerStream::CONTENT_LevelFile);
        RTP::LoadSerializable(storage, &info, input);
        EXPECT_EQ(input.StringCalls, 1);
        EXPECT_EQ(input.Unexpected, 0);
        EXPECT_TRUE(input.Values.empty());
        EXPECT_TRUE(input.Arrays.empty());
        ASSERT_EQ(input.Types.size(), 1u);
        EXPECT_EQ(input.Types[0], ISerializerStream::PT_String);
        EXPECT_EQ(storage->m_rStoragePosDir, 0u);
        EXPECT_EQ(storage->m_iNrOfRiflesInBox, 1);
        EXPECT_EQ(storage->m_aWeapons[0], weapon);
    }

    TEST_F(WeaponStorageTest, AnonymousRtpChainPreservesOffsetsFiltersAndSavedGameRoundTrip)
    {
        auto* source = Storage();
        auto* target = Storage();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        auto* rifle = Weapon(2);
        auto* pistol = Weapon();
        Seed(*source, {rifle, pistol});
        source->m_rStoragePosDir = Host->GetRef();
        target->m_rStoragePosDir = 123;
        auto info = source->GetProperties();
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        const uintptr_t expectedOffsets[] = {
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZWeaponStorage, m_iNrOfRiflesInBox)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZWeaponStorage, m_iNrOfPistolsInBox)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZWeaponStorage, m_aWeapons)),
            reinterpret_cast<uintptr_t>(CLASS_PROPERTY(ZWeaponStorage, m_rStoragePosDir))};
        int index = 0;
        for (auto* node = info.First; node; node = node->m_Next, ++index)
        {
            ASSERT_LT(index, 4);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, index == 3 ? 1u : 2u);
            auto* property = reinterpret_cast<RTP::ZDataProperty<int>*>(node);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), expectedOffsets[index]);
        }
        EXPECT_EQ(index, 4);
        info.Super = nullptr;
        StorageStream<true> output;
        RTP::SaveSerializable(source, &info, output);
        ASSERT_EQ(output.Values.size(), 30u);
        EXPECT_EQ(output.Values[0], 1u);
        EXPECT_EQ(output.Values[1], 1u);
        EXPECT_EQ(output.Values[2], rifle->GetRef());
        EXPECT_EQ(output.Values[3], pistol->GetRef());
        for (size_t i = 4; i < output.Values.size(); ++i) EXPECT_EQ(output.Values[i], 0u);
        ASSERT_EQ(output.Arrays.size(), 1u);
        EXPECT_EQ(output.Arrays[0], 28u);
        EXPECT_EQ(output.ArrayEnds, 1);
        EXPECT_EQ(output.Unexpected, 0);
        ASSERT_EQ(output.Types.size(), 30u);
        for (size_t i = 0; i < output.Types.size(); ++i)
            EXPECT_EQ(output.Types[i], i < 2 ? ISerializerStream::PT_Int32 : ISerializerStream::PT_UInt32);
        StorageStream<false> input;
        input.Values = output.Values;
        RTP::LoadSerializable(target, &info, input);
        EXPECT_EQ(input.Cursor, 30u);
        EXPECT_EQ(input.Unexpected, 0);
        EXPECT_EQ(target->m_iNrOfRiflesInBox, 1);
        EXPECT_EQ(target->m_iNrOfPistolsInBox, 1);
        for (int i = 0; i < 28; ++i) EXPECT_EQ(target->m_aWeapons[i], source->m_aWeapons[i]);
        EXPECT_EQ(target->m_rStoragePosDir, 123u);
        StorageStream<true> repack(ISerializerStream::CONTENT_SimpleRepack);
        RTP::SaveSerializable(source, &info, repack);
        EXPECT_TRUE(repack.Values.empty());
    }
}
