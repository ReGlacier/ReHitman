#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZEngineGeomControl.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/ZSTL/ZPoolAllocRefTab.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

namespace
{
    using namespace Glacier;

    class CommandCountingEvent final : public ZEventBase
    {
    public:
        int DoEvent(int type, uint16_t message, void* data) override
        {
            EXPECT_EQ(type, 0x20);
            return Command(message, data);
        }

        int Command(ZMSGID message, ZDATA data) override
        {
            ++Calls;
            LastMessage = message;
            LastData = data;
            return 0;
        }

        uint32_t Calls = 0;
        ZMSGID LastMessage = 0;
        void* LastData = nullptr;
    };

    class GeomCommandDispatchTest : public Tests::EngineFixture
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
                sizeof(ZBaseGeom) * 8, 32768, 2048, 8192);
            ItemStateCreate = EngineData().RegisterZMsg("MSG_ITEMSTATECREATE", 0, __FILE__, __LINE__);

            auto* rootBase = Buffer().AllocGeom("command root", ZGROUP::m_TypeId, nullptr);
            ASSERT_NE(rootBase, nullptr);
            Root = static_cast<ZGROUP*>(rootBase->GetGeom());
            Child = static_cast<ZGROUP*>(Root->CreateGeom("command child", ZGROUP::m_TypeId, false));
            ASSERT_NE(Child, nullptr);
            Grandchild = Child->CreateGeom("command grandchild", ZSTDOBJ::m_TypeId, false);
            ASSERT_NE(Grandchild, nullptr);
            ASSERT_EQ(Child->BaseGeom()->ParentGroup(), Root);
            ASSERT_EQ(Grandchild->BaseGeom()->ParentGroup(), Child);
            ASSERT_EQ(Root->ChildCount(), 1u);
            ASSERT_EQ(Child->ChildCount(), 1u);

            ZGEOM* nodes[] = {Root, Child, Grandchild};
            for (uint32_t i = 0; i < 3; ++i)
            {
                Events[i] = ZUniMemory::New<CommandCountingEvent>();
                Events[i]->m_Status = ZEventBase::STATUS_OK;
                nodes[i]->AttachEvent(*Events[i]);
            }
        }

        void TearDown() override
        {
            // These events are heap-owned, not owned by the event arena.
            for (auto* event : Events)
                ZUniMemory::Delete(event);

            if (EngineData().m_pGeomBuffer)
            {
                auto* memory = Buffer().m_BaseGeomMemoryManager;
                // Unlink first: the buffer owns every geometry allocation independently.
                for (auto it = memory->Begin(); it != memory->End(); ++it)
                {
                    auto* base = *it;
                    if (auto* parent = base->ParentGroup())
                        parent->DetachGeom(base, true);
                }
                while (memory->Count())
                {
                    auto* base = *memory->Begin();
                    if (auto* geom = base->GetGeom())
                        geom->Delete();
                    else
                        base->~ZBaseGeom();
                }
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

        void ExpectCalls(uint32_t rootCalls, uint32_t childCalls, uint32_t grandchildCalls)
        {
            const uint32_t expected[] = {rootCalls, childCalls, grandchildCalls};
            for (uint32_t i = 0; i < 3; ++i)
            {
                SCOPED_TRACE(i);
                EXPECT_EQ(Events[i]->Calls, expected[i]);
                if (expected[i])
                {
                    EXPECT_EQ(Events[i]->LastMessage, ItemStateCreate);
                    EXPECT_EQ(Events[i]->LastData, &Payload);
                }
            }
        }

        ZGROUP* Root = nullptr;
        ZGROUP* Child = nullptr;
        ZGEOM* Grandchild = nullptr;
        CommandCountingEvent* Events[3]{};
        ZMSGID ItemStateCreate = 0;
        int Payload = 42;

    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousChangeDetection = false;
        ZGEOM::EStatus PreviousStatus = ZGEOM::STATUS_OK;
    };
}

TEST_F(GeomCommandDispatchTest, DirectSendCommandOnlyDeliversToSelf)
{
    Root->BaseGeom()->SendCommand(ItemStateCreate, &Payload, Root);
    ExpectCalls(1, 0, 0);

    Child->BaseGeom()->SendCommand(ItemStateCreate, &Payload, Root);
    ExpectCalls(1, 1, 0);

    Grandchild->BaseGeom()->SendCommand(ItemStateCreate, &Payload, Root);
    ExpectCalls(1, 1, 1);
}

TEST_F(GeomCommandDispatchTest, ExplicitSubtreeTraversalDeliversItemStateCreateOncePerNode)
{
    uint32_t visited = 0;
    for (auto* current = Root->BaseGeom(); current; Root->RecurGetNext(&current))
    {
        ASSERT_LT(visited, 3u);
        current->SendCommand(ItemStateCreate, &Payload, Root);
        ++visited;
    }

    EXPECT_EQ(visited, 3u);
    ExpectCalls(1, 1, 1);
}

TEST_F(GeomCommandDispatchTest, SendCommandRecursiveStillDescends)
{
    Root->BaseGeom()->SendCommandRecursive(ItemStateCreate, &Payload, Root);
    ExpectCalls(1, 1, 1);

    Child->BaseGeom()->SendCommandRecursive(ItemStateCreate, &Payload, Root);
    ExpectCalls(1, 2, 2);
}
