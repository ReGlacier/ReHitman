#include <Tests/EngineFixture.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZUniMemory.h>

#include <cstddef>
#include <initializer_list>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZHM3Actor) == 0xB60);
    static_assert(sizeof(ZActor) == 0x900);
    static_assert(std::is_same_v<decltype(&ZHM3Actor::GetCurrentUBAnim),
        Animation::Header* (ZHM3Actor::*)(ZItem*, ZItem*, bool&)>);

    template <typename T> struct SavedUpperBodyValue
    {
        T& Value;
        T Previous;
        explicit SavedUpperBodyValue(T& value) : Value(value), Previous(value) {}
        ~SavedUpperBodyValue() { Restore(); }
        void Restore()
        {
            if (!Restored)
            {
                Value = Previous;
                Restored = true;
            }
        }
        bool Restored = false;
    };

    struct UpperBodyMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        UpperBodyMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(UpperBodyMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(UpperBodyMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(UpperBodyMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(UpperBodyMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(UpperBodyMaterials, Data);
        }
    };

    // The real constructor publishes the game to menu/save constructors, which
    // read profile bytes before the derived constructor has initialized them.
    class ConstructedUpperBodyGame
    {
    public:
        ConstructedUpperBodyGame() : Storage{} { znew_placement(&Data); }
        ~ConstructedUpperBodyGame()
        {
            auto* menus = static_cast<ZHM3MenuElements*>(Data.m_pMenuElements);
            if (menus)
            {
                if (menus->m_pHM3MenuFactory)
                {
                    auto*& online = menus->m_pHM3MenuFactory->m_pOnlineLevelStats;
                    ZUniMemory::Delete(static_cast<ZOnlineLevelStats*>(online));
                    online = nullptr;
                }
                for (int i = 0; i < menus->m_iNumOfMenuFactories; ++i)
                {
                    auto*& factory = menus->m_apMenuFactory[i];
                    if (factory != menus->m_pStandardFactory && factory != menus->m_pHM3MenuFactory)
                    {
                        ZUniMemory::Delete(static_cast<ZOnlineElements*>(factory));
                        factory = nullptr;
                    }
                }
            }
            Data.~ZHM3GameData();
        }
        union
        {
            uint8_t Storage[sizeof(ZHM3GameData)];
            ZHM3GameData Data;
        };
    };

    class UpperBodyTemplate final : public ZHM3ItemTemplate
    {
    public:
        using ZHM3ItemTemplate::ZHM3ItemTemplate;
        EHM3ItemType GetHM3ItemType() override
        {
            ++TypeQueries;
            return ZHM3ItemTemplate::GetHM3ItemType();
        }
        unsigned TypeQueries = 0;
    };

    class UpperBodyItem final : public ZHM3Item
    {
    public:
        using ZHM3Item::ZHM3Item;
        ZItemTemplate* GetItemTemplate() override { return Template; }
        UpperBodyTemplate* Template = nullptr;
    };

    class UpperBodyWeapon final : public ZItemWeapon
    {
    public:
        using ZItemWeapon::ZItemWeapon;
        ZItemTemplate* GetItemTemplate() override { return Template; }
        ZItemTemplateWeapon* GetWeaponTemplate() override { return Template; }
        ZItemTemplateWeapon* Template = nullptr;
    };

    class UpperBodyActor final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        Animation::Header* GetItemAssignedUBAnim(ZItem* item) override
        {
            if (AssignmentQueries < 4)
                QueriedItems[AssignmentQueries] = item;
            ++AssignmentQueries;
            return ZHM3Actor::GetItemAssignedUBAnim(item);
        }
        ZItem* QueriedItems[4]{};
        unsigned AssignmentQueries = 0;
    };

    class DoorUpperBodyTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            g_pGameData = nullptr;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            Actor = Make<UpperBodyActor>("upper body actor");
            // Menu/options construction requires a configuration even without
            // loading configuration files in this isolated fixture.
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                SavedUpperBodyValue<bool> savedInitialize(CConfiguration::m_bInitConfig);
                CConfiguration::m_bInitConfig = false;
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            // Keep the actor/boid independent of the game pool, but provide the
            // real registration owner required by ZHM3ItemTemplate's constructor.
            Game = ZUniMemory::New<ConstructedUpperBodyGame>();
            RightTemplate = Make<UpperBodyTemplate>("right template");
            LeftTemplate = Make<UpperBodyTemplate>("left template");
            Right = Make<UpperBodyItem>("right item");
            Left = Make<UpperBodyItem>("left item");
            Right->Template = RightTemplate;
            Left->Template = LeftTemplate;
            RightTemplate->m_nActorHoldAnimIdx = 0;
            LeftTemplate->m_nActorHoldAnimIdx = 1;
            RightTemplate->m_eHM3ItemType = EHM3ItemType::eHM3NoType;
            LeftTemplate->m_eHM3ItemType = EHM3ItemType::eHM3NoType;
            Actor->m_pUB_Hold_Toolbox = &RightAnimation;
            Actor->m_pUB_Hold_Suitcase = &LeftAnimation;
            Actor->m_pScriptUbAnim = &ScriptAnimation;
            Actor->m_bUBHoldAnimsEnabled = true;
            Actor->m_Flags.m_LoadSaveMask = 0;
            Actor->m_Flags.m_bLockUbAnim = true;
            Actor->m_rDragTarget = 0;
            Actor->m_Path.m_Size = 0;
            Actor->m_AimTarget.Enable(false);
        }

        void TearDown() override
        {
            if (Actor)
            {
                auto* boid = Actor->m_pkBoid;
                Actor->m_pkBoid = nullptr;
                ZUniMemory::Delete(boid);
            }
            while (GeomCount)
            {
                --GeomCount;
                auto* geom = Geoms[GeomCount];
                auto* base = BaseGeoms[GeomCount];
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lPrim = 0;
                base->m_lControl = 0x80000000u;
                if (geom)
                    ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Game);
            Game = nullptr;
            g_pGameData = nullptr;
            if (Configuration)
            {
                SysInterface().m_pConfiguration = PreviousConfiguration;
                ZUniMemory::Delete(Configuration);
                Configuration = nullptr;
            }
            EngineFixture::TearDown();
            SavedGame.Restore();
            SavedBuffer.Restore();
            SavedEvents.Restore();
            SavedLists.Restore();
            SavedDeleteType.Restore();
            SavedName.Restore();
            SavedBase.Restore();
            SavedMaterials.Restore();
            SavedAnimation.Restore();
            SavedDust.Restore();
            SavedContact.Restore();
            SavedSound.Restore();
        }

        template <typename T> T* Make(const char* name)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            const unsigned index = GeomCount++;
            BaseGeoms[index] = base;
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms[index] = geom;
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = nullptr;
                geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
            }
            return geom;
        }

        UpperBodyWeapon* Rifle()
        {
            auto* itemTemplate = Make<ZItemTemplateWeapon>("rifle template");
            itemTemplate->m_eWeaponType = WT_RIFLE;
            auto* weapon = Make<UpperBodyWeapon>("rifle");
            weapon->Template = itemTemplate;
            Actor->m_pAnimUBHoldRifle = &RifleAnimation;
            return weapon;
        }

        SavedUpperBodyValue<ZGameData*> SavedGame{g_pGameData};
        SavedUpperBodyValue<ZGeomBuffer*> SavedBuffer{ZGeomBuffer::m_Instance};
        SavedUpperBodyValue<ZEventBuffer*> SavedEvents{ZEventBuffer::m_Instance};
        SavedUpperBodyValue<ZGeomEventListBuffers*> SavedLists{ZGeomEventList::m_pGeomEventListBuffers};
        SavedUpperBodyValue<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        SavedUpperBodyValue<const char*> SavedName{g_pGeomName};
        SavedUpperBodyValue<ZBaseGeom*> SavedBase{g_pBaseGeom};
        SavedUpperBodyValue<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        SavedUpperBodyValue<Animation::Manager*> SavedAnimation{Animation::instance};
        SavedUpperBodyValue<TScenePropertyID> SavedDust{ZIKLNKOBJ::ContactDepris};
        SavedUpperBodyValue<TAudioPropertyID> SavedContact{ZLNKWHANDS::m_MaterialProperty_SoundContact};
        SavedUpperBodyValue<TAudioPropertyID> SavedSound{ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        UpperBodyMaterials MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        ZGEOM* Geoms[16]{};
        ZBaseGeom* BaseGeoms[16]{};
        unsigned GeomCount = 0;
        ConstructedUpperBodyGame* Game = nullptr;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        UpperBodyActor* Actor = nullptr;
        UpperBodyItem* Right = nullptr;
        UpperBodyItem* Left = nullptr;
        UpperBodyTemplate* RightTemplate = nullptr;
        UpperBodyTemplate* LeftTemplate = nullptr;
        Animation::Header RightAnimation{}, LeftAnimation{}, ScriptAnimation{}, RifleAnimation{};
    };

    // PC 0x632C83..0x632CB8: gates precede even an active script animation.
    TEST_F(DoorUpperBodyTest, DragAndDisabledHoldAnimationsSuppressEverySelectionBranch)
    {
        for (unsigned flags = 0; flags < 4; ++flags)
        {
            Actor->m_Flags.m_bLockUbAnim = (flags & 1) != 0;
            Actor->m_Flags.m_bScriptUbAnimActive = (flags & 2) != 0;
            for (unsigned gate = 0; gate < 3; ++gate)
            {
                Actor->m_rDragTarget = gate != 0 ? 123 : 0;
                Actor->m_bUBHoldAnimsEnabled = gate == 1;
                for (bool initial : {false, true})
                {
                    bool mirror = initial;
                    EXPECT_EQ(Actor->GetCurrentUBAnim(Right, Left, mirror), nullptr);
                    EXPECT_EQ(mirror, initial);
                }
            }
        }
        EXPECT_EQ(Actor->AssignmentQueries, 0u);
        EXPECT_EQ(RightTemplate->TypeQueries, 0u);
    }

    TEST_F(DoorUpperBodyTest, LockedActiveScriptReturnsItsPointerIncludingNullWithoutChangingMirror)
    {
        Actor->m_Flags.m_bScriptUbAnimActive = true;
        for (auto* animation : {&ScriptAnimation, static_cast<Animation::Header*>(nullptr)})
        {
            Actor->m_pScriptUbAnim = animation;
            for (bool initial : {false, true})
            {
                bool mirror = initial;
                EXPECT_EQ(Actor->GetCurrentUBAnim(Right, Left, mirror), animation);
                EXPECT_EQ(mirror, initial);
            }
        }
        EXPECT_EQ(Actor->AssignmentQueries, 0u);
        EXPECT_EQ(RightTemplate->TypeQueries, 0u);
    }

    TEST_F(DoorUpperBodyTest, UnlockedBranchIgnoresScriptAndAssignmentsAndUsesRightHandBaseFallback)
    {
        auto* rifle = Rifle();
        Actor->m_Flags.m_bLockUbAnim = false;
        Actor->m_Flags.m_bScriptUbAnimActive = true;
        bool mirror = true;
        EXPECT_EQ(Actor->GetCurrentUBAnim(rifle, Left, mirror), &RifleAnimation);
        EXPECT_FALSE(mirror);
        mirror = true;
        EXPECT_EQ(Actor->GetCurrentUBAnim(nullptr, rifle, mirror), nullptr);
        EXPECT_TRUE(mirror);
        EXPECT_EQ(Actor->AssignmentQueries, 0u);
    }

    TEST_F(DoorUpperBodyTest, LeftAssignmentWinsAndLeavesMirrorUntouched)
    {
        for (bool initial : {false, true})
        {
            bool mirror = initial;
            EXPECT_EQ(Actor->GetCurrentUBAnim(Right, Left, mirror), &LeftAnimation);
            EXPECT_EQ(mirror, initial);
        }
        ASSERT_EQ(Actor->AssignmentQueries, 2u);
        EXPECT_EQ(Actor->QueriedItems[0], Left);
        EXPECT_EQ(Actor->QueriedItems[1], Left);
        EXPECT_EQ(RightTemplate->TypeQueries, 0u);
        EXPECT_EQ(LeftTemplate->TypeQueries, 0u);
    }

    TEST_F(DoorUpperBodyTest, FailedLeftAssignmentQueriesRightNextAndSetsMirror)
    {
        LeftTemplate->m_nActorHoldAnimIdx = -1;
        bool mirror = false;
        EXPECT_EQ(Actor->GetCurrentUBAnim(Right, Left, mirror), &RightAnimation);
        EXPECT_TRUE(mirror);
        ASSERT_EQ(Actor->AssignmentQueries, 2u);
        EXPECT_EQ(Actor->QueriedItems[0], Left);
        EXPECT_EQ(Actor->QueriedItems[1], Right);
        EXPECT_EQ(RightTemplate->TypeQueries, 3u);
    }

    // PC compares 257, 211, 212 in this order, with a separate type query each time.
    TEST_F(DoorUpperBodyTest, RightAssignmentCameraExceptionsPreserveNativeTypeQueryOrder)
    {
        const EHM3ItemType types[] = {
            EHM3ItemType::eHM3ItemScopeVideoCamera,
            EHM3ItemType::eHM3ItemScopeSLRCamera,
            EHM3ItemType::eHM3ItemScopeSLRCameraFlash,
            EHM3ItemType::eHM3NoType};
        for (unsigned i = 0; i < 4; ++i)
        {
            RightTemplate->m_eHM3ItemType = types[i];
            for (bool initial : {false, true})
            {
                RightTemplate->TypeQueries = 0;
                bool mirror = initial;
                EXPECT_EQ(Actor->GetCurrentUBAnim(Right, nullptr, mirror), &RightAnimation);
                EXPECT_EQ(mirror, i == 3);
                EXPECT_EQ(RightTemplate->TypeQueries, i < 3 ? i + 1 : 3u);
            }
        }
    }

    TEST_F(DoorUpperBodyTest, MissingAssignmentsFallBackToBaseWithOriginalHandOrder)
    {
        auto* rifle = Rifle();
        LeftTemplate->m_nActorHoldAnimIdx = -1;
        bool mirror = true;
        EXPECT_EQ(Actor->GetCurrentUBAnim(rifle, Left, mirror), &RifleAnimation);
        EXPECT_FALSE(mirror);
        ASSERT_EQ(Actor->AssignmentQueries, 2u);
        EXPECT_EQ(Actor->QueriedItems[0], Left);
        EXPECT_EQ(Actor->QueriedItems[1], rifle);
        EXPECT_EQ(RightTemplate->TypeQueries, 0u);
    }

    TEST_F(DoorUpperBodyTest, MissingHandsAndUnassignedItemsLeaveMirrorUntouchedOnNullFallback)
    {
        RightTemplate->m_nActorHoldAnimIdx = -1;
        LeftTemplate->m_nActorHoldAnimIdx = -1;
        for (bool initial : {false, true})
        {
            bool mirror = initial;
            EXPECT_EQ(Actor->GetCurrentUBAnim(nullptr, nullptr, mirror), nullptr);
            EXPECT_EQ(mirror, initial);
            EXPECT_EQ(Actor->GetCurrentUBAnim(Right, Left, mirror), nullptr);
            EXPECT_EQ(mirror, initial);
        }
        EXPECT_EQ(Actor->AssignmentQueries, 4u);
        EXPECT_EQ(RightTemplate->TypeQueries, 0u);
    }

    TEST_F(DoorUpperBodyTest, ExistingFlagNamesMatchPcLockAndScriptBits)
    {
        Actor->m_Flags.m_LoadSaveMask = 0;
        Actor->m_Flags.m_bLockUbAnim = true;
        EXPECT_EQ(Actor->m_Flags.m_LoadSaveMask, 0x40u);
        Actor->m_Flags.m_bScriptUbAnimActive = true;
        EXPECT_EQ(Actor->m_Flags.m_LoadSaveMask, 0x41u);
    }
}
