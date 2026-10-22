#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/GUI/ZWINDOW.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <vector>
#include <type_traits>

namespace
{
    using namespace Glacier;

    class ZWindowSystemTest : public Tests::EngineFixture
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
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});

            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x10000, 4096, 0x10000);
            SysInterface().FrameTime.secs = 0;
        }

        void TearDown() override
        {
            if (Display)
            {
                Display->m_pBaseGeom = nullptr;
                Display->Delete();
                Display = nullptr;
            }
            for (int index = GeomCount - 1; index >= 0; --index)
                DestroyGeom(Geoms[index]);

            EngineFixture::TearDown();
            // Engine destruction clears process-wide message bindings.
            for (const auto& saved : ResolverIds)
                saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* MakeGeom()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("WindowSystemTest", base);
            geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
            geom->m_NrAttachGeom = 0;
            geom->m_LightList = 0;
            if constexpr (std::is_base_of_v<ZWINDOW, T>)
                geom->m_rWindows = 0;
            Geoms[GeomCount++] = geom;
            EXPECT_NE(geom->GetRef(), 0u);
            EXPECT_EQ(ZGEOM::RefToPtr(geom->GetRef()), geom);
            return geom;
        }

        void DestroyGeom(ZGROUP* geom)
        {
            if (!geom)
                return;
            for (int index = 0; index < GeomCount; ++index)
                if (Geoms[index] == geom)
                    Geoms[index] = nullptr;
            auto* base = geom->BaseGeom();
            if (auto* parent = geom->Parent())
                parent->DetachGeom(base, true);
            base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(geom);
            base->m_pExtraGeom = nullptr;
            base->~ZBaseGeom();
        }

        void SetSceneWindows(ZWINDOWS* windows)
        {
            EngineData().GetSceneCom()->SetVal("rWindows",
                windows ? windows->GetRef() : 0u, CCOM_TYPE_REF);
        }

        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
        ZGROUP* Geoms[8]{};
        int GeomCount = 0;
        Hitman::ZWeaponDisplay* Display = nullptr;
    };

    TEST_F(ZWindowSystemTest, ExplicitReferenceTakesPriorityOverSceneParentAndCachedSystem)
    {
        auto* explicitSystem = MakeGeom<ZWINDOWS>();
        auto* otherSystem = MakeGeom<ZWINDOWS>();
        auto* window = MakeGeom<ZWINDOW>();
        otherSystem->AttachGeom(window, false);
        window->m_rWindows = explicitSystem->GetRef();
        window->m_pSystem = otherSystem;
        SetSceneWindows(otherSystem);

        EXPECT_EQ(window->GetSystem(), explicitSystem);
        EXPECT_EQ(window->m_rWindows, explicitSystem->GetRef());
        EXPECT_EQ(window->m_pSystem, otherSystem);
    }

    TEST_F(ZWindowSystemTest, SceneFallbackWorksWithPlainGroupParent)
    {
        auto* system = MakeGeom<ZWINDOWS>();
        auto* parent = MakeGeom<ZGROUP>();
        auto* window = MakeGeom<ZWINDOW>();
        parent->AttachGeom(window, false);
        SetSceneWindows(system);

        ASSERT_EQ(window->Parent(), parent);
        ASSERT_FALSE(parent->IsDerivedFrom<ZWINGROUP>());
        ASSERT_EQ(window->m_rWindows, 0u);
        ASSERT_EQ(window->m_pSystem, nullptr);
        EXPECT_EQ(window->GetSystem(), system);
        EXPECT_EQ(window->m_pSystem, nullptr);
    }

    TEST_F(ZWindowSystemTest, SceneFallbackWorksWithoutParent)
    {
        auto* system = MakeGeom<ZWINDOWS>();
        auto* window = MakeGeom<ZWINDOW>();
        SetSceneWindows(system);

        ASSERT_EQ(window->Parent(), nullptr);
        EXPECT_EQ(window->GetSystem(), system);
        EXPECT_EQ(window->m_pSystem, nullptr);
    }

    TEST_F(ZWindowSystemTest, SceneChangesAreObservedWithoutCaching)
    {
        auto* first = MakeGeom<ZWINDOWS>();
        auto* second = MakeGeom<ZWINDOWS>();
        auto* window = MakeGeom<ZWINDOW>();
        SetSceneWindows(first);
        EXPECT_EQ(window->GetSystem(), first);
        EXPECT_EQ(window->m_pSystem, nullptr);

        SetSceneWindows(second);
        EXPECT_EQ(window->GetSystem(), second);
        EXPECT_EQ(window->m_pSystem, nullptr);

        SetSceneWindows(nullptr);
        EXPECT_EQ(window->GetSystem(), nullptr);
        EXPECT_EQ(window->m_rWindows, 0u);
        EXPECT_EQ(window->m_pSystem, nullptr);
    }

    TEST_F(ZWindowSystemTest, SceneFallbackIgnoresAndPreservesCachedSystem)
    {
        auto* cached = MakeGeom<ZWINDOWS>();
        auto* sceneSystem = MakeGeom<ZWINDOWS>();
        auto* window = MakeGeom<ZWINDOW>();
        window->m_pSystem = cached;
        SetSceneWindows(sceneSystem);

        EXPECT_EQ(window->GetSystem(), sceneSystem);
        EXPECT_EQ(window->m_pSystem, cached);
        SetSceneWindows(nullptr);
        EXPECT_EQ(window->GetSystem(), nullptr);
        EXPECT_EQ(window->m_pSystem, cached);
    }

    TEST_F(ZWindowSystemTest, SceneFallbackDoesNotResolveParentSystem)
    {
        auto* parentSystem = MakeGeom<ZWINDOWS>();
        auto* sceneSystem = MakeGeom<ZWINDOWS>();
        auto* window = MakeGeom<ZWINDOW>();
        parentSystem->AttachGeom(window, false);
        SetSceneWindows(sceneSystem);

        EXPECT_EQ(window->GetSystem(), sceneSystem);
        EXPECT_EQ(window->m_pSystem, nullptr);
        EXPECT_EQ(parentSystem->m_pSystem, nullptr);
        SetSceneWindows(nullptr);
        EXPECT_EQ(window->GetSystem(), nullptr);
        EXPECT_EQ(window->m_pSystem, nullptr);
        EXPECT_EQ(parentSystem->m_pSystem, nullptr);
    }

    TEST_F(ZWindowSystemTest, StaleNonzeroExplicitReferenceSuppressesSceneFallback)
    {
        auto* retired = MakeGeom<ZWINDOWS>();
        auto* sceneSystem = MakeGeom<ZWINDOWS>();
        auto* window = MakeGeom<ZWINDOW>();
        const ZREF staleReference = retired->GetRef();
        DestroyGeom(retired);
        ASSERT_NE(staleReference, 0u);
        ASSERT_EQ(ZGEOM::RefToPtr(staleReference), nullptr);
        SetSceneWindows(sceneSystem);
        window->m_rWindows = staleReference;

        EXPECT_EQ(window->GetSystem(), nullptr);
        EXPECT_EQ(window->m_rWindows, staleReference);
        EXPECT_EQ(window->m_pSystem, nullptr);
        window->m_rWindows = 0;
        EXPECT_EQ(window->GetSystem(), sceneSystem);
    }

    TEST_F(ZWindowSystemTest, ZeroSceneReferenceReturnsNull)
    {
        auto* window = MakeGeom<ZWINDOW>();
        SetSceneWindows(nullptr);
        ASSERT_TRUE(EngineData().GetSceneCom()->Exists("rWindows", 0));

        EXPECT_EQ(window->GetSystem(), nullptr);
        EXPECT_EQ(window->m_pSystem, nullptr);
    }

    TEST_F(ZWindowSystemTest, MissingSceneReferenceReturnsNullAfterSuccessfulLookup)
    {
        auto* system = MakeGeom<ZWINDOWS>();
        auto* window = MakeGeom<ZWINDOW>();
        SetSceneWindows(system);
        EXPECT_EQ(window->GetSystem(), system);
        ASSERT_TRUE(EngineData().GetSceneCom()->RemoveVal("rWindows", 0));
        ASSERT_FALSE(EngineData().GetSceneCom()->Exists("rWindows", 0));

        EXPECT_EQ(window->GetSystem(), nullptr);
        EXPECT_EQ(window->GetSystem(), nullptr);
        EXPECT_EQ(window->m_rWindows, 0u);
        EXPECT_EQ(window->m_pSystem, nullptr);
    }

    TEST_F(ZWindowSystemTest, WinGroupPointerDispatchesToWindowOverride)
    {
        auto* explicitSystem = MakeGeom<ZWINDOWS>();
        auto* sceneSystem = MakeGeom<ZWINDOWS>();
        auto* window = MakeGeom<ZWINDOW>();
        ZWINGROUP* group = window;
        SetSceneWindows(sceneSystem);

        EXPECT_EQ(group->GetSystem(), sceneSystem);
        window->m_rWindows = explicitSystem->GetRef();
        EXPECT_EQ(group->GetSystem(), explicitSystem);
        EXPECT_EQ(window->m_pSystem, nullptr);
    }

    TEST_F(ZWindowSystemTest, WeaponDisplayEventDelegatesThroughVirtualWinGroupGetSystem)
    {
        auto* explicitSystem = MakeGeom<ZWINDOWS>();
        auto* sceneSystem = MakeGeom<ZWINDOWS>();
        auto* parent = MakeGeom<ZGROUP>();
        auto* window = MakeGeom<ZWINDOW>();
        parent->AttachGeom(window, false);
        auto* event = ZBaseConRout::GetFactory().Create("WeaponDisplay");
        ASSERT_NE(event, nullptr);
        Display = static_cast<Hitman::ZWeaponDisplay*>(event);
        Display->m_pBaseGeom = window;
        CWinEvent<ZWINGROUP>* winEvent = Display;
        SetSceneWindows(sceneSystem);

        EXPECT_EQ(winEvent->GetSystem(), sceneSystem);
        window->m_rWindows = explicitSystem->GetRef();
        EXPECT_EQ(winEvent->GetSystem(), explicitSystem);
        window->m_rWindows = 0;
        SetSceneWindows(explicitSystem);
        EXPECT_EQ(winEvent->GetSystem(), explicitSystem);
        EngineData().GetSceneCom()->RemoveVal("rWindows", 0);
        EXPECT_EQ(winEvent->GetSystem(), nullptr);
        EXPECT_EQ(window->m_pSystem, nullptr);
    }
}
