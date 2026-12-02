#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cstddef>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    template <typename T> struct AttachmentSaved
    {
        T& Value;
        T Previous;
        explicit AttachmentSaved(T& value) : Value(value), Previous(value) {}
        ~AttachmentSaved() { Value = Previous; }
    };
    struct AttachmentMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        AttachmentMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(AttachmentMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(AttachmentMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(AttachmentMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(AttachmentMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(AttachmentMaterials, Data);
        }
    };
    class AttachmentInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };
    class AttachmentHitman final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        ZItem* GetRHandItem() const override { ++HandQueries; return Right; }
        ZItem* GetLHandItem() const override { ++HandQueries; return Left; }
        ZItem* Right = nullptr;
        ZItem* Left = nullptr;
        mutable unsigned HandQueries = 0;
    };
    class AttachmentDraw final : public ZRenderDraw
    {
    public:
        IView* FindView(uint32_t) override { ADD_FAILURE(); return nullptr; }
        void RemoveBaseGeom(ZBaseGeom* geom, bool decals) override
        {
            EXPECT_TRUE(decals);
            Removed.push_back(geom);
        }
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override
        { ADD_FAILURE(); return nullptr; }
        stlp::vector<ZBaseGeom*> Removed;
    };
    class AttachmentWindow final : public ZRender
    {
    public:
        AttachmentWindow() : ZRender(0, nullptr) {}
        ZRenderDrawBase* GetDrawBase() override { return Draw; }
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
        AttachmentDraw* Draw = nullptr;
    };

    class RH4AttachmentPredicates : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().m_bUseGameController = false;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                AttachmentSaved<bool> saved(CConfiguration::m_bInitConfig);
                CConfiguration::m_bInitConfig = false;
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialData));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            Input = ZUniMemory::New<AttachmentInput>();
            SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1);
            Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 64, 0x40000, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = nullptr;
            Game->m_pUsedWeaponPrims = nullptr;
            Game->m_pBigWeaponPrims = nullptr;
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            Hero = ZUniMemory::New<AttachmentHitman>("attachment_hero", base);
            Hero->ZIKLNKOBJ::CreateActionDispatcher();
            PreviousBones = Hero->m_pBoneModify;
            Bones = ZUniMemory::New<ZBoneModifyBase>(1);
            Hero->m_pBoneModify = Bones;
            Hero->m_iNumAccessoryGeoms = 0;
            Draw = ZUniMemory::New<AttachmentDraw>();
            Window = ZUniMemory::New<AttachmentWindow>();
            Window->Draw = Draw;
            PreviousWindow = SysInterface().WindowFirst;
            SysInterface().WindowFirst = Window;
        }
        void TearDown() override
        {
            Hero->m_pBoneModify = PreviousBones;
            auto* base = Hero->BaseGeom();
            auto* console = static_cast<ZHitman3ControlConsoleStrafe*>(Hero->m_pControlConsoleStrafe);
            base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(Hero);
            base->m_pExtraGeom = nullptr;
            base->~ZBaseGeom();
            ZUniMemory::Delete(console);
            ZUniMemory::Delete(Bones);
            for (auto* geom : Roots)
                geom->Delete();
            SysInterface().WindowFirst = PreviousWindow;
            ZUniMemory::Delete(Window);
            ZUniMemory::Delete(Draw);
            ZUniMemory::Delete(Game);
            ZUniMemory::Delete(Actions);
            ++ZActionManager::m_iSeq;
            ZUniMemory::Delete(Input);
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
        }
        template <typename T> T* MakeGeom(const char* name, ZGROUP* parent = nullptr)
        {
            auto* base = ZGeomBuffer::Instance().AllocGeom(name, T::m_TypeId, nullptr);
            auto* geom = static_cast<T*>(base->GetGeom());
            if (parent)
                parent->AttachGeom(geom, false);
            else
                Roots.push_back(geom);
            return geom;
        }
        void Attach(ZGEOM* geom)
        {
            ZBoneModifyBase::ZAttachGeom attachment{};
            attachment.m_rBaseGeom = geom->GetRef();
            Bones->m_AttachedGeoms.Push(attachment);
        }
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        AttachmentSaved<ZGeomBuffer*> Buffer{ZGeomBuffer::m_Instance};
        AttachmentSaved<ZEventBuffer*> Events{ZEventBuffer::m_Instance};
        AttachmentSaved<ZGeomEventListBuffers*> Lists{ZGeomEventList::m_pGeomEventListBuffers};
        AttachmentSaved<uint32_t> DeleteType{ZGeomBuffer::m_lDeleteGeomType};
        AttachmentSaved<const char*> GeomName{g_pGeomName};
        AttachmentSaved<ZBaseGeom*> Base{g_pBaseGeom};
        AttachmentSaved<ZGameData*> SavedGame{g_pGameData};
        AttachmentSaved<SysInput::ZInterface*> SavedInput{SysInput::instance};
        AttachmentSaved<ZActionManager*> SavedActions{Action::instance};
        AttachmentSaved<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        stlp::vector<SavedResolver> Resolvers;
        stlp::vector<ZGEOM*> Roots;
        AttachmentMaterials MaterialData;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        AttachmentInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        ZHM3GameData* Game = nullptr;
        AttachmentHitman* Hero = nullptr;
        ZBoneModifyBase* Bones = nullptr;
        ZBoneModifyBase* PreviousBones = nullptr;
        AttachmentDraw* Draw = nullptr;
        AttachmentWindow* Window = nullptr;
        ZRender* PreviousWindow = nullptr;
    };

    TEST_F(RH4AttachmentPredicates, EmptyAttachmentAndAccessoryListsDoNotQueryHands)
    {
        Hero->Right = MakeGeom<ZItem>("unattached_hand_item");
        Hero->Left = Hero->Right;
        Hero->InvalidateAttachedItems();
        EXPECT_TRUE(Draw->Removed.empty());
        EXPECT_EQ(Hero->HandQueries, 0u);
    }

    TEST_F(RH4AttachmentPredicates, BoneAttachedItemOutsideEitherHandTraversesItsWholeTree)
    {
        auto* item = MakeGeom<ZItem>("attached_item");
        auto* child = MakeGeom<ZBoxPrimitive>("attached_mesh", item);
        auto* group = MakeGeom<ZGROUP>("nested_group", item);
        auto* nested = MakeGeom<ZBoxPrimitive>("nested_mesh", group);
        Attach(item);
        Hero->InvalidateAttachedItems();
        ASSERT_EQ(Draw->Removed.size(), 2u);
        EXPECT_EQ(Draw->Removed[0], nested->BaseGeom());
        EXPECT_EQ(Draw->Removed[1], child->BaseGeom());
        EXPECT_EQ(Hero->HandQueries, 0u);
    }

    TEST_F(RH4AttachmentPredicates, BareStandardObjectChildrenUseTheNativeBaseGeometryFallback)
    {
        auto* item = MakeGeom<ZItem>("bare_child_item");
        auto* mesh = MakeGeom<ZBoxPrimitive>("bare_child_mesh", item);
        auto* base = mesh->BaseGeom();
        AttachmentSaved<ZGEOM*> saved(base->m_pExtraGeom);
        base->m_pExtraGeom = nullptr;
        Attach(item);
        Hero->InvalidateAttachedItems();
        ASSERT_EQ(Draw->Removed.size(), 1u);
        EXPECT_EQ(Draw->Removed[0], base);
    }

    TEST_F(RH4AttachmentPredicates, NonItemBoneAttachmentsDoNotTraverseEvenStandardObjectChildren)
    {
        auto* group = MakeGeom<ZGROUP>("non_item_attachment");
        MakeGeom<ZBoxPrimitive>("non_item_mesh", group);
        Attach(group);
        Attach(MakeGeom<ZBoxPrimitive>("direct_non_item_mesh"));
        Hero->InvalidateAttachedItems();
        EXPECT_TRUE(Draw->Removed.empty());
    }

    TEST_F(RH4AttachmentPredicates, BoneAttachmentOrderAndDuplicatesArePreserved)
    {
        auto* first = MakeGeom<ZItem>("first_item");
        auto* firstMesh = MakeGeom<ZBoxPrimitive>("first_mesh", first);
        auto* second = MakeGeom<ZItem>("second_item");
        auto* secondMesh = MakeGeom<ZBoxPrimitive>("second_mesh", second);
        Attach(second);
        Attach(first);
        Attach(second);
        Hero->InvalidateAttachedItems();
        ASSERT_EQ(Draw->Removed.size(), 3u);
        EXPECT_EQ(Draw->Removed[0], secondMesh->BaseGeom());
        EXPECT_EQ(Draw->Removed[1], firstMesh->BaseGeom());
        EXPECT_EQ(Draw->Removed[2], secondMesh->BaseGeom());
    }

    TEST_F(RH4AttachmentPredicates, AllThreeAccessoriesInvalidateOnlyTheirOwnBaseWithoutTypeFiltering)
    {
        auto* group = MakeGeom<ZGROUP>("accessory_group");
        MakeGeom<ZBoxPrimitive>("accessory_child_not_traversed", group);
        auto* item = MakeGeom<ZItem>("accessory_item");
        auto* mesh = MakeGeom<ZBoxPrimitive>("accessory_mesh");
        Hero->m_aAccessoryGeoms[0].rGeom = group->GetRef();
        Hero->m_aAccessoryGeoms[1].rGeom = item->GetRef();
        Hero->m_aAccessoryGeoms[2].rGeom = mesh->GetRef();
        Hero->m_iNumAccessoryGeoms = 3;
        Hero->InvalidateAttachedItems();
        ASSERT_EQ(Draw->Removed.size(), 3u);
        EXPECT_EQ(Draw->Removed[0], group->BaseGeom());
        EXPECT_EQ(Draw->Removed[1], item->BaseGeom());
        EXPECT_EQ(Draw->Removed[2], mesh->BaseGeom());
    }

    TEST_F(RH4AttachmentPredicates, AccessoriesFollowBoneItemsAndDoNotDeduplicateSharedGeometry)
    {
        auto* item = MakeGeom<ZItem>("shared_item");
        auto* mesh = MakeGeom<ZBoxPrimitive>("shared_mesh", item);
        Attach(item);
        Hero->m_aAccessoryGeoms[0].rGeom = mesh->GetRef();
        Hero->m_aAccessoryGeoms[1].rGeom = mesh->GetRef();
        Hero->m_iNumAccessoryGeoms = 2;
        Hero->InvalidateAttachedItems();
        ASSERT_EQ(Draw->Removed.size(), 3u);
        for (auto* removed : Draw->Removed)
            EXPECT_EQ(removed, mesh->BaseGeom());
    }

    TEST_F(RH4AttachmentPredicates, NegativeSignedAccessoryCountDoesNotResolveUnusedEntries)
    {
        Hero->m_iNumAccessoryGeoms = -1;
        Hero->m_aAccessoryGeoms[0].rGeom = 0;
        Hero->InvalidateAttachedItems();
        EXPECT_TRUE(Draw->Removed.empty());
    }
}
