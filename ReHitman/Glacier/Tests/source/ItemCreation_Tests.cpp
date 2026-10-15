#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Runtime/ZFactory.h>
#include <Glacier/ZSTL/ZOffsetAlloc.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

namespace
{
    using namespace Glacier;

    struct CreationCallbacks
    {
        void (*OnSetTemplate)(ZItem&) = nullptr;
        void (*OnInit)(ZItem&) = nullptr;
        void (*OnGround)(ZItem&) = nullptr;
        uint32_t ClassId = ZItem::m_TypeId;
        ZGameData* NextGame = nullptr;
        int InitCalls = 0;
        bool InitResult = true;
        ZREF OriginalRef = 0;
        ZREF ReplacementRef = 0;
        ZBaseGeom* OriginalBase = nullptr;
        ZBaseGeom* ReplacementBase = nullptr;
        ZBaseGeom* Reserved[32]{};
        int ReservedCount = 0;
    } callbacks;

    // Keep the factory's real allocation size and teardown metadata unchanged.
    class CallbackItem : public ZItem
    {
    public:
        using ZItem::ZItem;
        void SetItemTemplate(ZREF ref) override
        {
            ZItem::SetItemTemplate(ref);
            if (callbacks.OnSetTemplate)
                callbacks.OnSetTemplate(*this);
        }
        bool DoInit() override
        {
            ++callbacks.InitCalls;
            if (callbacks.OnInit)
                callbacks.OnInit(*this);
            return callbacks.InitResult;
        }
    };
    static_assert(sizeof(CallbackItem) == sizeof(ZItem));

    class CreationTemplate : public ZItemTemplate
    {
    public:
        using ZItemTemplate::ZItemTemplate;
        uint32_t GetItemClassId() const override { return callbacks.ClassId; }
    };
    static_assert(sizeof(CreationTemplate) == sizeof(ZItemTemplate));

    class CreationGameData : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
        void AddItemOnGround(ZItem* item) override
        {
            Ground.AddUnique(item->GetRef());
            if (item->m_rItemTemplate)
            {
                ++CompletedAdds;
                if (callbacks.OnGround)
                    callbacks.OnGround(*item);
            }
            else
                ++ConstructorAdds;
        }
        void RemoveItemOnGround(ZItem* item) override { Ground.RemoveIfExists(item->GetRef()); }
        REFTAB Ground{16, 0};
        int ConstructorAdds = 0;
        int CompletedAdds = 0;
    };

    void ReserveUnusedBases()
    {
        auto& buffer = ZGeomBuffer::Instance();
        while (auto* base = buffer.AllocBaseGeom())
            callbacks.Reserved[callbacks.ReservedCount++] = base;
    }

    void ReplaceItem(ZItem& item)
    {
        auto& buffer = ZGeomBuffer::Instance();
        ReserveUnusedBases();
        callbacks.OriginalRef = buffer.GeomPtrToRef(&item);
        callbacks.OriginalBase = item.BaseGeom();
        item.Delete();
        auto* replacement = buffer.AllocGeom("replacement item", ZItem::m_TypeId, nullptr);
        ASSERT_NE(replacement, nullptr);
        callbacks.ReplacementBase = replacement;
        callbacks.ReplacementRef = buffer.GeomPtrToRef(replacement);
    }

    void ReplaceTemplate(ZItem& item)
    {
        auto& buffer = ZGeomBuffer::Instance();
        auto* itemTemplate = geom_cast<ZItemTemplate>(buffer.GeomRefToPtr(item.m_rItemTemplate));
        ASSERT_NE(itemTemplate, nullptr);
        ReserveUnusedBases();
        callbacks.OriginalRef = buffer.GeomPtrToRef(itemTemplate);
        callbacks.OriginalBase = itemTemplate->BaseGeom();
        itemTemplate->Delete();
        auto* replacement = buffer.AllocGeom("replacement template", ZItemTemplate::m_TypeId, nullptr);
        ASSERT_NE(replacement, nullptr);
        callbacks.ReplacementBase = replacement;
        callbacks.ReplacementRef = buffer.GeomPtrToRef(replacement);
    }

    class ItemCreationTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousGame = g_pGameData;
            PreviousVisibility = ZCheckVisible::m_pCheckVisible;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            callbacks = {};
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 32768, 2048, 16384);
            Game = ZUniMemory::New<CreationGameData>();
            g_pGameData = Game;
            Visibility = ZUniMemory::New<ZCheckVisible>();
            // Direct heap construction bypasses the event factory's routine metadata initialization.
            Visibility->InitBaseConRout(&ZCheckVisible::ZCheckVisible_Producer.m_Data);
            Visibility->m_Space.m_vLow = ZVector3(0.0f);
            Visibility->m_Space.m_vHigh = ZVector3(16.0f, 1.0f, 16.0f);
            Visibility->m_Space.m_vCellSize = ZVector3(1.0f);
            Visibility->m_Space.m_vCellSizeInv = ZVector3(1.0f);

            auto* itemProducer = ZGEOM::GetFactory().Find(ZItem::m_TypeId);
            auto* templateProducer = ZGEOM::GetFactory().Find(ZItemTemplate::m_TypeId);
            ASSERT_NE(itemProducer, nullptr);
            ASSERT_NE(templateProducer, nullptr);
            PreviousItemCreator = itemProducer->m_pCreator;
            PreviousTemplateCreator = templateProducer->m_pCreator;
            itemProducer->m_pCreator = [](const ZGEOMCLASSINFO& info) -> ZGEOM*
            {
                return ZGEOM::ZGeomCreator::Create::Do<CallbackItem>(info);
            };
            templateProducer->m_pCreator = [](const ZGEOMCLASSINFO& info) -> ZGEOM*
            {
                return ZGEOM::ZGeomCreator::Create::Do<CreationTemplate>(info);
            };

            auto* groupBase = Buffer().AllocGeom("destination", ZGROUP::m_TypeId, nullptr);
            auto* templateBase = Buffer().AllocGeom("item template", ZItemTemplate::m_TypeId, nullptr);
            ASSERT_NE(groupBase, nullptr);
            ASSERT_NE(templateBase, nullptr);
            DestinationRef = Buffer().GeomPtrToRef(groupBase);
            TemplateRef = Buffer().GeomPtrToRef(templateBase);
        }

        void TearDown() override
        {
            callbacks.OnSetTemplate = callbacks.OnInit = callbacks.OnGround = nullptr;
            g_pGameData = Game;
            for (int i = 0; i < callbacks.ReservedCount; ++i)
                Buffer().FreeBaseGeom(callbacks.Reserved[i]);
            auto* memory = Buffer().m_BaseGeomMemoryManager;
            while (memory->Count())
            {
                auto* base = *memory->Begin();
                if (auto* geom = base->GetGeom())
                    geom->Delete();
                else
                    base->~ZBaseGeom();
            }
            ZGEOM::GetFactory().Find(ZItem::m_TypeId)->m_pCreator = PreviousItemCreator;
            ZGEOM::GetFactory().Find(ZItemTemplate::m_TypeId)->m_pCreator = PreviousTemplateCreator;
            ZUniMemory::Delete(Visibility);
            ZCheckVisible::m_pCheckVisible = PreviousVisibility;
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        ZGeomBuffer& Buffer() { return *EngineData().m_pGeomBuffer; }
        ZItemTemplate* Template() { return geom_cast<ZItemTemplate>(Buffer().GeomRefToPtr(TemplateRef)); }
        ZGROUP* Destination() { return geom_cast<ZGROUP>(Buffer().GeomRefToPtr(DestinationRef)); }
        ZItem* Create(bool overrideVisibility = false, bool visible = false)
        {
            return Template()->CreateItem(Destination(), ZItemTemplate::kItemGroupId, overrideVisibility, visible);
        }
        void ExpectReusedGenerationSurvives()
        {
            EXPECT_EQ(callbacks.OriginalBase, callbacks.ReplacementBase);
            EXPECT_NE(callbacks.OriginalRef, callbacks.ReplacementRef);
            EXPECT_EQ(Buffer().GeomRefToBasePtr(callbacks.OriginalRef), nullptr);
            EXPECT_EQ(Buffer().GeomRefToBasePtr(callbacks.ReplacementRef), callbacks.ReplacementBase);
            EXPECT_EQ(Game->CompletedAdds, 0);
        }

        using Creator = ZFactory<ZGEOM>::ProducerData::CreatorFunction_t;
        Creator PreviousItemCreator = nullptr;
        Creator PreviousTemplateCreator = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        ZGameData* PreviousGame = nullptr;
        ZCheckVisible* PreviousVisibility = nullptr;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        CreationGameData* Game = nullptr;
        ZCheckVisible* Visibility = nullptr;
        ZREF DestinationRef = 0;
        ZREF TemplateRef = 0;
    };
}

TEST_F(ItemCreationTest, PositiveCreationPreservesTemplateInitializationAndGroundRegistration)
{
    auto* item = Create();
    ASSERT_NE(item, nullptr);
    EXPECT_EQ(item->m_rItemTemplate, TemplateRef);
    EXPECT_EQ(item->BaseGeom()->ParentGroup(), Destination());
    EXPECT_FALSE(item->m_bVisibleToNPCs);
    EXPECT_EQ(callbacks.InitCalls, 1);
    EXPECT_EQ(Game->ConstructorAdds, 1);
    EXPECT_EQ(Game->CompletedAdds, 1);
    EXPECT_TRUE(Game->Ground.Exists(item->GetRef()));
}

TEST_F(ItemCreationTest, PositiveCreationRespectsNpcVisibilityOverrideAndTemplateFlag)
{
    Template()->m_bIsVisibleToNPCs = true;
    auto* inherited = Create();
    ASSERT_NE(inherited, nullptr);
    EXPECT_TRUE(inherited->m_bVisibleToNPCs);
    auto* overridden = Create(true, false);
    ASSERT_NE(overridden, nullptr);
    EXPECT_FALSE(overridden->m_bVisibleToNPCs);
    Template()->m_bIsVisibleToNPCs = false;
    auto* enabled = Create(true, true);
    ASSERT_NE(enabled, nullptr);
    EXPECT_TRUE(enabled->m_bVisibleToNPCs);
    EXPECT_EQ(Game->CompletedAdds, 3);
}

TEST_F(ItemCreationTest, MissingOrNonItemClassAndCreationLockFailBeforeAllocating)
{
    const uint32_t bases = Buffer().m_BaseGeomMemoryManager->Count();
    const int extra = Buffer().m_pExtraGeomElems->m_pOffsetAlloc->GetFreeTotal();
    callbacks.ClassId = 0xFFFFFFFFu;
    EXPECT_EQ(Create(), nullptr);
    callbacks.ClassId = ZGROUP::m_TypeId;
    EXPECT_EQ(Create(), nullptr);
    callbacks.ClassId = ZItem::m_TypeId;
    Buffer().LockGeomCreation();
    EXPECT_EQ(Create(), nullptr);
    Buffer().UnlockGeomCreation();
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), bases);
    EXPECT_EQ(Buffer().m_pExtraGeomElems->m_pOffsetAlloc->GetFreeTotal(), extra);
    EXPECT_EQ(Game->ConstructorAdds, 0);
    EXPECT_NE(Create(), nullptr);
}

TEST_F(ItemCreationTest, ActualExtraExhaustionReturnsNullWithoutLeakingBaseAndCanRetry)
{
    auto* extra = Buffer().m_pExtraGeomElems;
    const uint32_t size = extra->m_pOffsetAlloc->GetLargestFreeBlock();
    auto* reserved = Buffer().AllocExtraGeom(size);
    ASSERT_NE(reserved, nullptr);
    const uint32_t bases = Buffer().m_BaseGeomMemoryManager->Count();
    EXPECT_EQ(Create(), nullptr);
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), bases);
    EXPECT_EQ(Game->ConstructorAdds, 0);
    extra->Remove(reserved, size);
    EXPECT_NE(Create(), nullptr);
}

TEST_F(ItemCreationTest, SetItemTemplateDeletingAndReusingItemDoesNotInitializeReplacement)
{
    callbacks.OnSetTemplate = ReplaceItem;
    EXPECT_EQ(Create(), nullptr);
    ExpectReusedGenerationSurvives();
    EXPECT_EQ(callbacks.InitCalls, 0);
    EXPECT_FALSE(Game->Ground.Exists(callbacks.OriginalRef));
    EXPECT_TRUE(Game->Ground.Exists(callbacks.ReplacementRef));
}

TEST_F(ItemCreationTest, DoInitDeletingAndReusingItemDoesNotRegisterReplacement)
{
    callbacks.OnInit = ReplaceItem;
    EXPECT_EQ(Create(), nullptr);
    ExpectReusedGenerationSurvives();
    EXPECT_EQ(callbacks.InitCalls, 1);
    EXPECT_FALSE(Game->Ground.Exists(callbacks.OriginalRef));
    EXPECT_TRUE(Game->Ground.Exists(callbacks.ReplacementRef));
}

TEST_F(ItemCreationTest, SetItemTemplateDeletingAndReusingTemplateCleansPendingItem)
{
    callbacks.OnSetTemplate = ReplaceTemplate;
    EXPECT_EQ(Create(), nullptr);
    ExpectReusedGenerationSurvives();
    EXPECT_EQ(callbacks.InitCalls, 0);
    EXPECT_EQ(Game->Ground.Count(), 0);
}

TEST_F(ItemCreationTest, DoInitDeletingAndReusingTemplateCleansPendingItem)
{
    callbacks.OnInit = ReplaceTemplate;
    EXPECT_EQ(Create(), nullptr);
    ExpectReusedGenerationSurvives();
    EXPECT_EQ(callbacks.InitCalls, 1);
    EXPECT_EQ(Game->Ground.Count(), 0);
}

TEST_F(ItemCreationTest, FailedCreationDoesNotDeleteCallbackAdoptedItem)
{
    callbacks.OnInit = [](ZItem& item)
    {
        callbacks.OriginalRef = item.GetRef();
        item.m_rItemOwner = item.BaseGeom()->ParentGroup()->GetRef();
        g_pGameData->RemoveItemOnGround(&item);
        auto* itemTemplate = geom_cast<ZItemTemplate>(ZGeomBuffer::Instance().GeomRefToPtr(item.m_rItemTemplate));
        ASSERT_NE(itemTemplate, nullptr);
        itemTemplate->Delete();
    };
    EXPECT_EQ(Create(), nullptr);
    auto* adopted = geom_cast<ZItem>(Buffer().GeomRefToPtr(callbacks.OriginalRef));
    ASSERT_NE(adopted, nullptr);
    EXPECT_EQ(adopted->m_rItemOwner, DestinationRef);
    EXPECT_EQ(Game->CompletedAdds, 0);
    EXPECT_EQ(Game->Ground.Count(), 0);
}

TEST_F(ItemCreationTest, InvalidDirectTemplateReferenceFromCallbackDoesNotAssert)
{
    callbacks.OnInit = [](ZItem& item) { item.m_rItemTemplate = 0xFFFFFFFFu; };
    EXPECT_EQ(Create(), nullptr);
    EXPECT_EQ(Game->CompletedAdds, 0);
    EXPECT_EQ(Game->Ground.Count(), 0);
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), 2u);
}

TEST_F(ItemCreationTest, ContextChangeStopsBeforeGroundRegistrationWithoutDeletingOldContextItem)
{
    auto* otherGame = ZUniMemory::New<CreationGameData>();
    callbacks.NextGame = otherGame;
    callbacks.OnInit = [](ZItem& item)
    {
        callbacks.OriginalRef = item.GetRef();
        g_pGameData = callbacks.NextGame;
    };
    EXPECT_EQ(Create(), nullptr);
    EXPECT_EQ(Game->CompletedAdds, 0);
    EXPECT_EQ(otherGame->CompletedAdds, 0);
    g_pGameData = Game;
    EXPECT_NE(Buffer().GeomRefToPtr(callbacks.OriginalRef), nullptr);
    ZUniMemory::Delete(otherGame);
}

TEST_F(ItemCreationTest, FailedInitializationCleansUnownedPendingItem)
{
    callbacks.InitResult = false;
    EXPECT_EQ(Create(), nullptr);
    EXPECT_EQ(Game->CompletedAdds, 0);
    EXPECT_EQ(Game->Ground.Count(), 0);
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), 2u);
}

TEST_F(ItemCreationTest, CallbackLockingCreationStopsBeforeFurtherInitialization)
{
    callbacks.OnSetTemplate = [](ZItem&) { ZGeomBuffer::Instance().LockGeomCreation(); };
    EXPECT_EQ(Create(), nullptr);
    EXPECT_EQ(callbacks.InitCalls, 0);
    EXPECT_TRUE(Buffer().GeomCreationLocked());
    Buffer().UnlockGeomCreation();
    EXPECT_EQ(Game->CompletedAdds, 0);
    EXPECT_EQ(Game->Ground.Count(), 0);
    EXPECT_EQ(Buffer().m_BaseGeomMemoryManager->Count(), 2u);
}

TEST_F(ItemCreationTest, SystemChangeStopsWithoutDereferencingOrDeletingOldContext)
{
    auto* system = g_pSysInterface;
    callbacks.OnInit = [](ZItem& item)
    {
        callbacks.OriginalRef = item.GetRef();
        g_pSysInterface = nullptr;
    };
    EXPECT_EQ(Create(), nullptr);
    g_pSysInterface = system;
    EXPECT_EQ(Game->CompletedAdds, 0);
    EXPECT_NE(Buffer().GeomRefToPtr(callbacks.OriginalRef), nullptr);
}

TEST_F(ItemCreationTest, BufferChangeStopsWithoutResolvingOldContextRefs)
{
    auto* buffer = &Buffer();
    callbacks.OnInit = [](ZItem& item)
    {
        callbacks.OriginalRef = item.GetRef();
        ZGeomBuffer::m_Instance = nullptr;
    };
    EXPECT_EQ(Create(), nullptr);
    ZGeomBuffer::m_Instance = buffer;
    EXPECT_EQ(Game->CompletedAdds, 0);
    EXPECT_NE(Buffer().GeomRefToPtr(callbacks.OriginalRef), nullptr);
}

TEST_F(ItemCreationTest, SceneChangeStopsBeforeGroundRegistration)
{
    auto* scene = EngineData().m_pScene;
    callbacks.OnInit = [](ZItem& item)
    {
        callbacks.OriginalRef = item.GetRef();
        g_pEngineData->m_pScene = nullptr;
    };
    EXPECT_EQ(Create(), nullptr);
    EngineData().m_pScene = scene;
    EXPECT_EQ(Game->CompletedAdds, 0);
    EXPECT_NE(Buffer().GeomRefToPtr(callbacks.OriginalRef), nullptr);
}

TEST_F(ItemCreationTest, ActualBaseExhaustionReturnsNullAndCanRetry)
{
    ReserveUnusedBases();
    const int freeExtra = Buffer().m_pExtraGeomElems->m_pOffsetAlloc->GetFreeTotal();
    EXPECT_EQ(Create(), nullptr);
    EXPECT_EQ(Buffer().m_pExtraGeomElems->m_pOffsetAlloc->GetFreeTotal(), freeExtra);
    EXPECT_EQ(Game->ConstructorAdds, 0);
    Buffer().FreeBaseGeom(callbacks.Reserved[--callbacks.ReservedCount]);
    EXPECT_NE(Create(), nullptr);
}

TEST_F(ItemCreationTest, CallbackDirectOffsetAliasOfOriginalTemplateIsAccepted)
{
    callbacks.OnInit = [](ZItem& item)
    {
        auto& buffer = ZGeomBuffer::Instance();
        auto* base = buffer.GeomRefToBasePtr(item.m_rItemTemplate);
        const uint32_t index = buffer.m_BaseGeomMemoryManager->Address2Index(base);
        item.m_rItemTemplate = 0x40000000u | (index * sizeof(ZBaseGeom));
    };
    EXPECT_NE(Create(), nullptr);
    EXPECT_EQ(Game->CompletedAdds, 1);
}

TEST_F(ItemCreationTest, GroundRegistrationCallbackCannotReturnDeletedItem)
{
    callbacks.OnGround = [](ZItem& item)
    {
        callbacks.OriginalRef = item.GetRef();
        item.Delete();
    };
    EXPECT_EQ(Create(), nullptr);
    EXPECT_EQ(Game->CompletedAdds, 1);
    EXPECT_EQ(Game->Ground.Count(), 0);
    EXPECT_EQ(Buffer().GeomRefToBasePtr(callbacks.OriginalRef), nullptr);
}
