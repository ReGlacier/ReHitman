#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZBaseGeomRoomList.h>
#include <Glacier/Geom/ZENVIRONMENT.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZRoomGeomVolumes.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <array>
#include <cstdint>

namespace
{
    using namespace Glacier;

    class RoomEnvironmentLightingTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            Room = MakeGeom<ZROOM>("lighting room");
            Environment = MakeGeom<ZENVIRONMENT>("room environment");
            CharacterEnvironment = MakeGeom<ZENVIRONMENT>("room_env_character");
            Linked = MakeGeom<ZLNKOBJ>("linked object");
            ASSERT_NE(Room, nullptr);
            ASSERT_NE(Environment, nullptr);
            ASSERT_NE(CharacterEnvironment, nullptr);
            ASSERT_NE(Linked, nullptr);
            Room->m_pEnvironment = Environment->BaseGeom();
            Environment->m_pCharacterLight = CharacterEnvironment;
            Linked->BaseGeom()->m_pParent = Room->BaseGeom();
        }

        void TearDown() override
        {
            if (DynamicBase)
                Room->m_lDynamicGeomsDrawList = Buffer().RemoveGeoms(
                    Room->m_lDynamicGeomsDrawList, DynamicBase, DynamicBase);
            for (uint32_t i = 0; i < NumGeoms; ++i)
            {
                auto* geom = Geoms[i];
                auto* base = geom->BaseGeom();
                if (base->m_lControl & ZCHASDYNAMICPARENT)
                    base->RemoveDynamicParent();
                if (base->m_lControl & ZCDYNAMIC)
                {
                    if (auto* rooms = base->GetRoomListPtr())
                    {
                        base->SetRoomList(nullptr);
                        Buffer().FreeRoomList(rooms);
                    }
                    base->m_lControl &= ~ZCDYNAMIC;
                }
                base->m_pParent = nullptr;
                if (geom->IsDerivedFrom<ZGROUP>())
                {
                    auto* group = static_cast<ZGROUP*>(geom);
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
            }
            while (NumGeoms)
                Geoms[--NumGeoms]->Delete();
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* MakeGeom(const char* name)
        {
            EXPECT_NE(T::m_Id, 0u);
            auto* base = Buffer().AllocGeom(name, T::m_TypeId, nullptr);
            EXPECT_NE(base, nullptr);
            if (!base)
                return nullptr;
            auto* geom = static_cast<T*>(base->GetGeom());
            Geoms[NumGeoms++] = geom;
            return geom;
        }

        ZGeomBuffer& Buffer() { return *EngineData().m_pGeomBuffer; }

        void SetRecursiveChild(ZBaseGeom* child)
        {
            child->m_pParent = Room->BaseGeom();
            child->SetPrev(nullptr);
            child->SetNext(nullptr);
            Room->m_pGroupFirst = Room->m_pGroupLast = child;
            Room->m_NrAttachGeom = 1;
        }

        void SetDynamicRange(ZBaseGeom* base)
        {
            DynamicBase = base;
            Room->m_lDynamicGeomsDrawList = Buffer().AddGeoms(0, base, base);
            ASSERT_NE(Room->m_lDynamicGeomsDrawList, 0u);
        }

        uint32_t Collect(bool exitsEnabled)
        {
            ZRoomGeomVolumes volumes;
            return volumes.GetGeomsInRoom(&NumLights, &NumEnvironments,
                Collected.data(), Environments.data(), Room, exitsEnabled);
        }

        void ExpectEnvironmentTail(uint32_t first, bool hasCharacterEnvironment)
        {
            EXPECT_EQ(Collected[first], Environment->BaseGeom());
            EXPECT_EQ(Environments[first], nullptr);
            if (hasCharacterEnvironment)
            {
                EXPECT_EQ(Collected[first + 1], CharacterEnvironment->BaseGeom());
                EXPECT_EQ(Environments[first + 1], nullptr);
            }
        }

        std::array<ZBaseGeom*, 4096> Collected{};
        std::array<ZBaseGeom*, 4096> Environments{};
        uint32_t NumLights = 0;
        uint32_t NumEnvironments = 0;
        ZROOM* Room = nullptr;
        ZENVIRONMENT* Environment = nullptr;
        ZENVIRONMENT* CharacterEnvironment = nullptr;
        ZLNKOBJ* Linked = nullptr;
        ZBaseGeom* DynamicBase = nullptr;
        ZGEOM* Geoms[16]{};
        uint32_t NumGeoms = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };
}

TEST_F(RoomEnvironmentLightingTest, RecursiveLinkedObjectReceivesTheCharacterEnvironment)
{
    SetRecursiveChild(Linked->BaseGeom());

    ASSERT_EQ(Collect(false), 3u);

    EXPECT_EQ(Collected[0], Linked->BaseGeom());
    EXPECT_EQ(Environments[0], CharacterEnvironment->BaseGeom());
    EXPECT_EQ(NumEnvironments, 2u);
    EXPECT_EQ(NumLights, 2u);
    ExpectEnvironmentTail(1, true);
}

TEST_F(RoomEnvironmentLightingTest, RecursiveLinkedObjectUsesTheRoomDefaultAndDoesNotDuplicateIt)
{
    Environment->m_pCharacterLight = Environment;
    SetRecursiveChild(Linked->BaseGeom());

    ASSERT_EQ(Collect(false), 2u);

    EXPECT_EQ(Environments[0], Environment->BaseGeom());
    EXPECT_EQ(NumEnvironments, 1u);
    EXPECT_EQ(NumLights, 1u);
    ExpectEnvironmentTail(1, false);
}

TEST_F(RoomEnvironmentLightingTest, DynamicLinkedObjectReceivesTheCharacterEnvironment)
{
    SetDynamicRange(Linked->BaseGeom());

    ASSERT_EQ(Collect(true), 3u);

    EXPECT_EQ(Collected[0], Linked->BaseGeom());
    EXPECT_EQ(Environments[0], CharacterEnvironment->BaseGeom());
    EXPECT_EQ(NumEnvironments, 2u);
    EXPECT_EQ(NumLights, 2u);
    ExpectEnvironmentTail(1, true);
}

TEST_F(RoomEnvironmentLightingTest, DynamicLinkedObjectWithNoRoomEnvironmentDoesNotDereferenceNull)
{
    Room->m_pEnvironment = nullptr;
    SetDynamicRange(Linked->BaseGeom());

    ASSERT_EQ(Collect(true), 1u);

    EXPECT_EQ(Collected[0], Linked->BaseGeom());
    EXPECT_EQ(Environments[0], nullptr);
    EXPECT_EQ(NumEnvironments, 0u);
    EXPECT_EQ(NumLights, 0u);
}

TEST_F(RoomEnvironmentLightingTest, OrdinaryDynamicDescendantKeepsTheCollectingRoomsEnvironment)
{
    auto* ownerRoom = MakeGeom<ZROOM>("different owner room");
    auto* ownerEnvironment = MakeGeom<ZENVIRONMENT>("different environment");
    auto* parent = MakeGeom<ZGROUP>("dynamic parent");
    auto* object = MakeGeom<ZSTDOBJ>("ordinary object");
    ASSERT_NE(ownerRoom, nullptr);
    ASSERT_NE(ownerEnvironment, nullptr);
    ASSERT_NE(parent, nullptr);
    ASSERT_NE(object, nullptr);
    ownerRoom->m_pEnvironment = ownerEnvironment->BaseGeom();
    auto* rooms = Buffer().AllocRoomList();
    ASSERT_NE(rooms, nullptr);
    ASSERT_TRUE(rooms->Add(ownerRoom));
    parent->BaseGeom()->m_lControl |= ZCDYNAMIC;
    parent->BaseGeom()->SetRoomList(rooms);
    object->BaseGeom()->m_pParent = parent->BaseGeom();
    object->BaseGeom()->SetDynamicParent(parent->BaseGeom());
    ASSERT_EQ(object->BaseGeom()->GetOwnerRoom(), ownerRoom);
    SetDynamicRange(object->BaseGeom());

    ASSERT_EQ(Collect(true), 3u);

    EXPECT_EQ(Collected[0], object->BaseGeom());
    EXPECT_EQ(Environments[0], Environment->BaseGeom());
    EXPECT_NE(Environments[0], ownerEnvironment->BaseGeom());
    ExpectEnvironmentTail(1, true);
}
