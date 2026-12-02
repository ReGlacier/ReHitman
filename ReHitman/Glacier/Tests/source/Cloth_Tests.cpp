#include <BloodMoney/Game/ZTie.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/ZCloth.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/ZSTL/MYSTR.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <type_traits>

namespace
{
    using namespace Glacier;
    static_assert(sizeof(ZCloth) == 0xB0);
    static_assert(sizeof(ZCloth::ClothConstraint) == 0x10);
    static_assert(sizeof(ClothPositionPtr) == 0x10);
    static_assert(std::is_same_v<decltype(&ZCloth::DrawIt),
        void (ZCloth::*)(const ZMat3x3&, const ZVector3&)>);

    struct PackedCloth
    {
        struct Header
        {
            uint8_t State = 0;
            uint8_t Padding[3]{};
            float ActiveTime = 0;
            uint32_t Prims = 1;
            uint32_t Particles = 2;
            uint32_t Constraints = 1;
            uint32_t CopyLength = 2;
            uint32_t Triangles = 1;
        } Data;
        uint32_t PrimIndices[2]{};
        ZVector3 Rest[2];
        float Mass[2]{};
        float InvMass[2]{};
        ZCloth::ClothConstraint Constraints[1]{};
        uint16_t Copy[2]{0, 1};
        uint16_t Triangles[3]{0, 1, 1};
        uint16_t Align = 0;
        ClothPositionPtr Slots[2]{};
        ZVector3 Positions[8];
    };
    static_assert(sizeof(PackedCloth::Header) == 0x1C);

    class PerlinSystem final : public ZSysInterface
    {
    public:
        PerlinSystem() : ZSysInterface(0) {}
        void Init() override {}
        void PrintStatus() override {}
        bool WindowDoMessages(void*) override { return false; }
        void CloseDownMain() override {}
        void CloseAllWindows() override {}
        void ReloadDLLs() override {}
        void EditorMessage(int, void*, int) override {}
        ZDllBase* AddDll(const char*) override { return nullptr; }
        bool RemoveDll(ZDllBase*) override { return false; }
        void ReloadRender() override {}
        void CloseForRestart() override {}
        void InitConfiguration() override {}
        void SetGameName(const char*) override {}
        void SetEngineData(ZEngineDataBase* data) override { m_pEngineData = data; }
        MYSTR ConvertFileName(const char* name) override { return MYSTR(name ? name : ""); }
        void RunMain(char*) override {}
        bool RunMainOnce(bool) override { return false; }
        void DumpAutoShots() override {}
        TIMETYPE StepTime() override { return TIMETYPE(0); }
        void StillFrame() override {}
        void ClearTime() override {}
        void ResetTime() override {}
        void CalcCycSec() override {}
        void Sleep(float) override {}
        int64_t TimeStampCounter(const char*, int) override { return 0; }
        float FRand(char*, int) override
        {
            ++RandomCalls;
            // Uniform gradients make the noise independent of the CRT permutation shuffle.
            return 0.5f;
        }
        float FRand1(char*, int) override
        {
            ++SignedRandomCalls;
            ADD_FAILURE() << "These DrawIt tests must not initialize or collide particles";
            return 0;
        }
        unsigned RandomCalls = 0;
        unsigned SignedRandomCalls = 0;
    };

    class ClothProbe final : public ZCloth
    {
    public:
        using ZCloth::ZCloth;
        void HandleTensions(float* positions) override
        {
            ++Tensions;
            LastPositions = positions;
        }
        unsigned Tensions = 0;
        float* LastPositions = nullptr;
    };
    class ClothBox final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        bool CheckPointInsideBound(ZVector3& point) override
        {
            ++Tests;
            Point = point;
            return Anchors;
        }
        bool Anchors = true;
        unsigned Tests = 0;
        ZVector3 Point;
    };
    // ZPlayer's base constructors query material property IDs without loading a scene.
    struct ClothMaterialStream
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};

        ClothMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = static_cast<uint32_t>(offsetof(ClothMaterialStream, Materials));
            Root.m_PropertyDefinition.Offset = static_cast<uint32_t>(offsetof(ClothMaterialStream, Properties));
            Root.m_EnumDefinition.Offset = static_cast<uint32_t>(offsetof(ClothMaterialStream, Enums));
            Root.m_StringDB.Offset = static_cast<uint32_t>(offsetof(ClothMaterialStream, Strings));
            Root.m_MaterialData.Offset = static_cast<uint32_t>(offsetof(ClothMaterialStream, Data));
        }
    };

    class ClothPlayer final : public ZPlayer
    {
    public:
        using ZPlayer::ZPlayer;
        void ControlBody() override {}
    };
    class ClothGameData final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return {}; }
    };
    class ClothSceneRender final : public ZRender
    {
    public:
        ClothSceneRender() : ZRender(0, nullptr) {}
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
    };
    class ClothPrimControl final : public ZPrimControlWintel
    {
    public:
        ClothPrimControl() : ZPrimControlWintel(false) {}
        const void* GetPrimData(uint32_t prim) const override
        {
            EXPECT_EQ(prim, 17u);
            ++Calls;
            return Block;
        }
        PackedCloth* Block = nullptr;
        mutable unsigned Calls = 0;
    };
    class ClothCollision final : public ZCollisionWintel
    {
    public:
        ClothCollision() : ZCollisionWintel(false) {}
        uint32_t GetGeomsInBox(ZBaseGeom** begin, ZBaseGeom** end, eGlobalTreeType type,
            const float* matrix, const float* center, const float* size, int mask,
            bool checkStatic, bool checkDynamic, bool exact) override
        {
            ++Calls;
            EXPECT_EQ(end - begin, 4);
            EXPECT_EQ(type, GT_StdObjs);
            EXPECT_EQ(mask, 2);
            EXPECT_FALSE(checkStatic);
            EXPECT_TRUE(checkDynamic);
            EXPECT_TRUE(exact);
            EXPECT_EQ(ZMat3x3(matrix), Identity);
            Center = center;
            Size = size;
            begin[0] = Actor;
            return Actor ? 1u : 0u;
        }
        unsigned Calls = 0;
        ZBaseGeom* Actor = nullptr;
        ZMat3x3 Identity = ZMat3x3().Reset();
        ZVector3 Center;
        ZVector3 Size;
    };

    class ClothPropertyStream final : public ISerializerStream
    {
    public:
        explicit ClothPropertyStream(bool saving = false)
            : ISerializerStream(TYPE_DataOnly, CONTENT_LevelFile), Saving(saving) {}
        ~ClothPropertyStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB* refs) override
        {
            ++ReftabCalls;
            for (unsigned i = 0; i < RefCount; ++i)
                refs->Add(Refs[i]);
        }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken::Void; }
        void BeginArray(ZToken, unsigned int size) override { EXPECT_EQ(size, 3u); ++Arrays; }
        void EndArray() override { ++ArrayEnds; }
        void ExchangeHeader(ZToken, EPropertyType) override { ++Headers; }
        void ExchangeFooter(EPropertyType) override { ++Footers; }
        void ExchangeData(uint32_t& value) override
        {
            ++UIntCalls;
            Address = &value;
            if (Saving) UInt = value;
            else value = UInt;
        }
        void ExchangeData(float& value) override
        {
            ASSERT_LT(FloatCalls, 3u);
            if (Saving) Floats[FloatCalls] = value;
            else value = Floats[FloatCalls];
            ++FloatCalls;
        }
        void ExchangeData(void* value, const ZEnumInfo* info) override
        {
            EXPECT_EQ(info->GetSize(), 4u);
            EnumInfo = info;
            if (Saving) UInt = *static_cast<uint32_t*>(value);
            else *static_cast<uint32_t*>(value) = UInt;
        }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool&) override { ADD_FAILURE(); }

        bool Saving;
        uint32_t UInt = 0;
        float Floats[3]{};
        uint32_t Refs[4]{};
        unsigned RefCount = 0;
        unsigned ReftabCalls = 0;
        unsigned UIntCalls = 0;
        unsigned FloatCalls = 0;
        unsigned Arrays = 0;
        unsigned ArrayEnds = 0;
        unsigned Headers = 0;
        unsigned Footers = 0;
        uint32_t* Address = nullptr;
        const ZEnumInfo* EnumInfo = nullptr;
    };

    void ExpectVector(const ZVector3& actual, const ZVector3& expected, float tolerance = 0.00001f)
    {
        EXPECT_NEAR(actual.x, expected.x, tolerance);
        EXPECT_NEAR(actual.y, expected.y, tolerance);
        EXPECT_NEAR(actual.z, expected.z, tolerance);
    }
    RTP::cNode* Property(unsigned index)
    {
        auto* node = ZCloth::Info.First;
        while (node && index--)
            node = node->m_Next;
        return node;
    }

    class ClothTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousGame = g_pGameData;
            PreviousRender = g_pRenderDll;
            PreviousCollision = ZCollisionBase::s_pCollisionBase;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousContactDust = ZIKLNKOBJ::ContactDepris;
            PreviousContactSound = ZLNKWHANDS::m_MaterialProperty_SoundContact;
            PreviousSoundMaterial = ZLNKWHANDS::m_MaterialProperty_SoundMaterial;
            PreviousCutSequenceEnd = ZLNKWHANDS::s_msgCutSequenceEnd;
            PreviousStaticAnimations = ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            Game = ZUniMemory::New<ClothGameData>();
            g_pGameData = Game;
            for (auto& player : Game->m_apPlayerIndex)
                player = nullptr;
            Window = ZUniMemory::New<ClothSceneRender>();
            Window->m_lInCutSequence = 0;
            SysInterface().WindowFirst = Window;
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Prim = ZUniMemory::New<ClothPrimControl>();
            Render->m_pPrimControl = Prim;
            g_pRenderDll = Render;
            Collision = ZUniMemory::New<ClothCollision>();
            ZCollisionBase::s_pCollisionBase = Collision;
            SysInterface().FrameTime = TIMETYPE(1.0f);
            SysInterface().PreFrameTime = TIMETYPE(0.9f);
            SysInterface().DeltaFrameTime = 0.02f;
            Identity.Reset();
            Cloth = Make<ClothProbe>();
            Configure(*Cloth);
        }
        void TearDown() override
        {
            while (Count)
            {
                auto* object = Objects[--Count];
                auto* base = object->BaseGeom();
                if (object->IsDerivedFrom<ZGROUP>())
                {
                    auto* group = static_cast<ZGROUP*>(object);
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
                base->m_pParent = nullptr;
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lPrim = 0;
                base->m_lControl = 0x80000000u;
                ZUniMemory::Delete(object);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Collision);
            Render->m_pPrimControl = nullptr;
            ZUniMemory::Delete(Prim);
            ZUniMemory::Delete(Render);
            SysInterface().WindowFirst = nullptr;
            ZUniMemory::Delete(Window);
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            g_pRenderDll = PreviousRender;
            ZCollisionBase::s_pCollisionBase = PreviousCollision;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousContactDust;
            ZLNKWHANDS::m_MaterialProperty_SoundContact = PreviousContactSound;
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial = PreviousSoundMaterial;
            ZLNKWHANDS::s_msgCutSequenceEnd = PreviousCutSequenceEnd;
            ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS = PreviousStaticAnimations;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
        }
        template <typename T>
        T* Make()
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            base->m_vCen.Reset();
            base->m_fRadius = 0;
            auto* object = ZUniMemory::New<T>("cloth test", base);
            Objects[Count++] = object;
            if constexpr (std::is_base_of_v<ZCloth, T>)
                object->m_pCollisionPlanes2 = nullptr;
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                object->m_pGroupFirst = object->m_pGroupLast = nullptr;
                object->m_NrAttachGeom = 0;
            }
            return object;
        }
        void Configure(ZCloth& cloth)
        {
            cloth.m_iIterations = 0;
            cloth.m_iMaxNrVisible = 2;
            cloth.m_iActorCollision = ZCloth::NONE;
            cloth.m_iUseWind = ZCloth::NO;
            cloth.m_fElasticity = 1.0f;
            cloth.m_fGravity = 0.0f;
            cloth.m_fDamping = 1.0f;
            cloth.m_lNrClothPrims = 0;
            cloth.m_lNrParticles = 2;
            cloth.m_lNrConstraints = 0;
            cloth.m_pConstraints = Constraints;
            cloth.m_pCopyList = Copy;
            cloth.m_lCopyListLen = 0;
            cloth.m_pParticles = Rest[0].Get();
            cloth.m_ppPositions = Slots;
            cloth.m_pCurClothPositionPtr = &Slots[0];
            cloth.m_pParticlesMass = Mass;
            cloth.m_pParticlesInvMass = InvMass;
            cloth.m_pPrimIndex = nullptr;
            cloth.m_lNrTriangles = 0;
            cloth.m_pTriangles = Triangles;
            cloth.m_lnrBoxes = 0;
            cloth.m_rHero = 0;
            cloth.m_pHero = nullptr;
            cloth.m_pGroupActiveTime = &GroupTime;
            cloth.m_iOrgPrim = 0;
            cloth.m_lNrCollisionPlanes = 0;
            cloth.m_lNrCollisionPlanesInAll = 0;
            cloth.m_OldPosition.Reset();
            cloth.m_fSyncTimeStep = 0;
            cloth.m_pDataBlockPtr = &State;
            Slots[0] = {Positions[0].Get(), 0, &cloth, 0.0f};
            Slots[1] = {OtherPositions[0].Get(), 0, nullptr, 0.0f};
        }
        void Draw(ZCloth* cloth = nullptr, const ZVector3& position = ZVector3(0.0f))
        {
            (cloth ? cloth : Cloth)->DrawIt(Identity, position);
        }
        void Advance()
        {
            SysInterface().PreFrameTime = SysInterface().FrameTime;
            SysInterface().FrameTime.secs += 32;
        }
        void InstallPlane(const ZVector3& position, const ZVector3& size)
        {
            auto* plane = Make<ZSTDOBJ>();
            plane->BaseGeom()->m_vPos = position;
            plane->BaseGeom()->m_vSize = size;
            REFTAB32 refs;
            refs.Add(plane->GetRef());
            Cloth->SetCollisionPlanes(refs);
            Cloth->Initialize(false);
            Cloth->m_pCurClothPositionPtr = &Slots[0];
        }

        ClothProbe* Cloth = nullptr;
        ClothGameData* Game = nullptr;
        ClothSceneRender* Window = nullptr;
        ClothPrimControl* Prim = nullptr;
        ZRenderBaseDll* Render = nullptr;
        ClothCollision* Collision = nullptr;
        ZMat3x3 Identity;
        ZVector3 Rest[2];
        ZVector3 Positions[4];
        ZVector3 OtherPositions[4];
        float Mass[2]{1, 1};
        float InvMass[2]{1, 1};
        ZCloth::ClothConstraint Constraints[1]{};
        uint16_t Copy[2]{0, 1};
        uint16_t Triangles[3]{0, 1, 1};
        ClothPositionPtr Slots[2]{};
        float GroupTime = 0;
        uint8_t State = 2;
        ZGEOM* Objects[16]{};
        unsigned Count = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        ZGameData* PreviousGame = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        ZCollisionBase* PreviousCollision = nullptr;
        ClothMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousContactDust{};
        TAudioPropertyID PreviousContactSound{};
        TAudioPropertyID PreviousSoundMaterial{};
        ZMSGID PreviousCutSequenceEnd{};
        bool PreviousStaticAnimations = false;
    };

    class ClothPerlinTest : public ClothTest
    {
    protected:
        void SetUp() override
        {
            ClothTest::SetUp();
            WindSystem = ZUniMemory::New<PerlinSystem>();
            WindSystem->SetEngineData(&EngineData());
            WindSystem->WindowFirst = Window;
            WindSystem->FrameTime = SysInterface().FrameTime;
            WindSystem->PreFrameTime = SysInterface().PreFrameTime;
            WindSystem->DeltaFrameTime = SysInterface().DeltaFrameTime;
            // ZSysInterface construction resets this renderer binding.
            g_pRenderDll = Render;
            Cloth->BaseGeom()->m_vPos = ZVector3(2500, 0, 0);
        }
        void TearDown() override
        {
            g_pSysInterface = &SysInterface();
            WindSystem->WindowFirst = nullptr;
            WindSystem->SetEngineData(nullptr);
            ZUniMemory::Delete(WindSystem);
            ClothTest::TearDown();
        }

        void RunWind(unsigned normalAxis, const ZVector3& authored,
            ZCloth::WindType mode = ZCloth::PERLIN)
        {
            Original[0] = ZVector3(0.0f);
            if (normalAxis == 0)
            {
                Original[1] = ZVector3(0, 1, 0);
                Original[2] = ZVector3(0, 0, 1);
            }
            else if (normalAxis == 1)
            {
                Original[1] = ZVector3(0, 0, 1);
                Original[2] = ZVector3(1, 0, 0);
            }
            else
            {
                Original[1] = ZVector3(1, 0, 0);
                Original[2] = ZVector3(0, 1, 0);
            }
            for (unsigned i = 0; i < 3; ++i)
                WindPositions[i] = WindPositions[i + 3] = Original[i];
            Cloth->m_lNrParticles = 3;
            Cloth->m_pParticles = Original[0].Get();
            Cloth->m_pParticlesInvMass = WindInverseMass;
            Cloth->m_iUseWind = mode;
            Cloth->m_WindSpeed = authored;
            Cloth->m_lNrTriangles = 1;
            Triangles[0] = 0;
            Triangles[1] = 1;
            Triangles[2] = 2;
            Slots[0].m_pPositions = WindPositions[0].Get();
            Slots[0].m_LastUsedTime = 0;
            Cloth->m_fSyncTimeStep = 0;
            ZVector3 origin(0.0f);
            Cloth->GetRootPoint(origin);
            Cloth->m_OldPosition = origin;
            Cloth->DrawIt(Identity, origin);
        }

        static ZVector3 ExpectedPerlinWind(const ZVector3& authored)
        {
            // At world (2500,0,0), the scaled noise coordinate is (0.25,0,0).
            // Identical unit gradients give noise = (0.25 - smoothstep(0.25)) / sqrt(3).
            const float noise = 0.09375f * (1.0f / std::sqrt(3.0f));
            const float angle = static_cast<float>(std::fabs(static_cast<double>(noise)) * 12.566371f);
            const float cosine = std::cos(angle);
            const float sine = std::sin(angle);
            return ZVector3((cosine * authored.x + sine * authored.z) * 0.25f,
                authored.y * 0.25f, (cosine * authored.z - sine * authored.x) * 0.25f);
        }

        void ExpectNormalForce(unsigned axis, const ZVector3& wind)
        {
            ZVector3 displacement(0.0f);
            displacement.Get()[axis] = -2.0f * wind.Get()[axis];
            ExpectVector(WindPositions[0], Original[0] + displacement);
            ExpectVector(WindPositions[1], Original[1]);
            ExpectVector(WindPositions[2], Original[2] + displacement);
            for (unsigned i = 0; i < 6; ++i)
            {
                EXPECT_TRUE(std::isfinite(WindPositions[i].x));
                EXPECT_TRUE(std::isfinite(WindPositions[i].y));
                EXPECT_TRUE(std::isfinite(WindPositions[i].z));
            }
        }

        PerlinSystem* WindSystem = nullptr;
        const ZVector3 Authored{4, 8, 12};
        ZVector3 Original[3];
        ZVector3 WindPositions[6];
        float WindInverseMass[3]{1, 0, 1};
    };
}

TEST(ClothMetadata, CompletePcPropertyChainAndNativeLayout)
{
    EXPECT_EQ(offsetof(ZCloth, m_iIterations), 0x14u);
    EXPECT_EQ(offsetof(ZCloth, m_pCurClothPositionPtr), 0x5Cu);
    EXPECT_EQ(offsetof(ZCloth, m_pCollisionPlanes2), 0x98u);
    EXPECT_EQ(offsetof(ZCloth, m_pDataBlockPtr), 0xACu);
    EXPECT_EQ(ZCloth::Info.Super, &ZSTDOBJ::Info);
    EXPECT_EQ(ZCloth::Info.Name, nullptr);
    const uint32_t filters[]{1, 1, 1, 1, 3, 3, 1, 3, 1, 1, 1, 2};
    auto* node = ZCloth::Info.First;
    for (unsigned i = 0; i < 12; ++i)
    {
        ASSERT_NE(node, nullptr) << i;
        EXPECT_EQ(node->m_Name, nullptr) << i;
        EXPECT_EQ(node->m_Filter, filters[i]) << i;
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
    auto* iterations = reinterpret_cast<RTP::ZDataProperty<uint32_t>*>(Property(0));
    auto* visible = reinterpret_cast<RTP::ZDataProperty<uint32_t>*>(Property(1));
    EXPECT_EQ(iterations->m_Offset, CLASS_PROPERTY(ZCloth, m_iIterations));
    EXPECT_EQ(visible->m_Offset, CLASS_PROPERTY(ZCloth, m_iMaxNrVisible));
    auto* collision = reinterpret_cast<RTP::ZEnumProperty*>(Property(2));
    auto* wind = reinterpret_cast<RTP::ZEnumProperty*>(Property(3));
    EXPECT_STREQ(collision->m_Info->m_Name, "ActorCollisionType");
    EXPECT_STREQ(wind->m_Info->m_Name, "WindType");
    EXPECT_STREQ(collision->m_Info->FindItem(0u), "NONE");
    EXPECT_STREQ(collision->m_Info->FindItem(1u), "HERO");
    EXPECT_STREQ(collision->m_Info->FindItem(2u), "ALL");
    EXPECT_STREQ(wind->m_Info->FindItem(0u), "NO");
    EXPECT_STREQ(wind->m_Info->FindItem(1u), "STATIC");
    EXPECT_STREQ(wind->m_Info->FindItem(2u), "PERLIN");
    EXPECT_STREQ(wind->m_Info->FindItem(3u), "MOVEMENTBASED");
    EXPECT_EQ(collision->m_Offset, CLASS_PROPERTY(ZCloth, m_iActorCollision));
    EXPECT_EQ(wind->m_Offset, CLASS_PROPERTY(ZCloth, m_iUseWind));
}

TEST_F(ClothTest, PackedResourceSetterRelocatesOnceAndBindsEveryArray)
{
    PackedCloth block;
    block.Slots[0].m_pPositions = nullptr;
    block.Slots[1].m_pPositions = reinterpret_cast<float*>(sizeof(ZVector3) * 4);
    Prim->Block = &block;
    auto* property = reinterpret_cast<RTP::ZVirtualProperty<uint32_t>*>(Property(10));
    ClothPropertyStream stream;
    stream.UInt = 17;
    property->m_VirtualTable->Load(property, stream, *Cloth);
    EXPECT_EQ(stream.UIntCalls, 1u);
    EXPECT_EQ(Prim->Calls, 1u);
    EXPECT_EQ(block.Data.State, 1);
    EXPECT_EQ(Cloth->m_pDataBlockPtr, &block.Data.State);
    EXPECT_EQ(Cloth->m_pGroupActiveTime, &block.Data.ActiveTime);
    EXPECT_EQ(Cloth->m_pPrimIndex, block.PrimIndices);
    EXPECT_EQ(Cloth->m_pParticles, block.Rest[0].Get());
    EXPECT_EQ(Cloth->m_pParticlesMass, block.Mass);
    EXPECT_EQ(Cloth->m_pParticlesInvMass, block.InvMass);
    EXPECT_EQ(Cloth->m_pConstraints, block.Constraints);
    EXPECT_EQ(Cloth->m_pCopyList, block.Copy);
    EXPECT_EQ(Cloth->m_pTriangles, block.Triangles);
    EXPECT_EQ(Cloth->m_ppPositions, block.Slots);
    EXPECT_EQ(block.Slots[0].m_pPositions, block.Positions[0].Get());
    EXPECT_EQ(block.Slots[1].m_pPositions, block.Positions[4].Get());
    Cloth->SetClothConstraints(stream.UInt);
    EXPECT_EQ(block.Slots[0].m_pPositions, block.Positions[0].Get());
    EXPECT_EQ(block.Slots[1].m_pPositions, block.Positions[4].Get());
    const uint32_t none = 0;
    Cloth->SetClothConstraints(none);
    EXPECT_EQ(Prim->Calls, 2u);
    EXPECT_EQ(Cloth->m_pDataBlockPtr, &block.Data.State);
}

TEST_F(ClothTest, AnchorPropertyResolvesGeomReferencesAndPreservesOrder)
{
    auto* a = Make<ClothBox>();
    auto* b = Make<ClothBox>();
    auto* property = reinterpret_cast<RTP::ZVirtualProperty<REFTAB32>*>(Property(8));
    ClothPropertyStream stream;
    stream.Refs[0] = b->GetRef();
    stream.Refs[1] = a->GetRef();
    stream.RefCount = 2;
    property->m_VirtualTable->Load(property, stream, *Cloth);
    EXPECT_EQ(stream.ReftabCalls, 1u);
    ASSERT_EQ(Cloth->m_lnrBoxes, 2u);
    EXPECT_EQ(Cloth->m_pBoxes[0], b);
    EXPECT_EQ(Cloth->m_pBoxes[1], a);
}

TEST_F(ClothTest, CollisionPlanePropertyFlattensDirectStdObjChildrenOnly)
{
    auto* group = Make<ZGROUP>();
    auto* first = Make<ZSTDOBJ>();
    auto* nested = Make<ZGROUP>();
    auto* grandchild = Make<ZSTDOBJ>();
    auto* direct = Make<ZSTDOBJ>();
    group->m_pGroupFirst = first->BaseGeom();
    group->m_pGroupLast = nested->BaseGeom();
    first->BaseGeom()->SetNext(nested->BaseGeom());
    nested->m_pGroupFirst = nested->m_pGroupLast = grandchild->BaseGeom();
    REFTAB32 refs;
    refs.Add(group->GetRef());
    refs.Add(direct->GetRef());
    Cloth->SetCollisionPlanes(refs);
    ASSERT_EQ(Cloth->m_lNrCollisionPlanes, 2u);
    EXPECT_EQ(Cloth->m_lNrCollisionPlanesInAll, 2u);
    EXPECT_EQ(Cloth->m_pCollisionPlanes[0], first->BaseGeom());
    EXPECT_EQ(Cloth->m_pCollisionPlanes[1], direct->BaseGeom());
}

TEST_F(ClothTest, SavedOldPositionCallbacksLoadAndSaveThreeFloats)
{
    auto* property = reinterpret_cast<RTP::ZDataProperty<float[3]>*>(Property(11));
    ClothPropertyStream input;
    input.Floats[0] = 7;
    input.Floats[1] = -8;
    input.Floats[2] = 9;
    property->m_VirtualTable->Load(property, input, *Cloth);
    ExpectVector(Cloth->m_OldPosition, ZVector3(7, -8, 9));
    ClothPropertyStream output(true);
    property->m_VirtualTable->Save(property, output, *Cloth);
    EXPECT_EQ(output.FloatCalls, 3u);
    EXPECT_FLOAT_EQ(output.Floats[0], 7);
    EXPECT_FLOAT_EQ(output.Floats[1], -8);
    EXPECT_FLOAT_EQ(output.Floats[2], 9);
}

TEST_F(ClothTest, DataAndEnumPropertyCallbacksUseNativeOffsets)
{
    auto* iterations = reinterpret_cast<RTP::ZDataProperty<uint32_t>*>(Property(0));
    ClothPropertyStream integers;
    integers.UInt = 7;
    iterations->m_VirtualTable->Load(iterations, integers, *Cloth);
    EXPECT_EQ(Cloth->m_iIterations, 7u);
    EXPECT_EQ(integers.Address, &Cloth->m_iIterations);
    auto* collision = reinterpret_cast<RTP::ZEnumProperty*>(Property(2));
    ClothPropertyStream enums;
    enums.UInt = ZCloth::ALL;
    collision->m_VirtualTable->Load(collision, enums, *Cloth);
    EXPECT_EQ(Cloth->m_iActorCollision, ZCloth::ALL);
    EXPECT_EQ(enums.EnumInfo, collision->m_Info);
    auto* wind = reinterpret_cast<RTP::ZDataProperty<float[3]>*>(Property(4));
    ClothPropertyStream vector;
    vector.Floats[0] = 1;
    vector.Floats[1] = 2;
    vector.Floats[2] = 3;
    wind->m_VirtualTable->Load(wind, vector, *Cloth);
    ExpectVector(Cloth->m_WindSpeed, ZVector3(1, 2, 3));
    auto* elasticity = reinterpret_cast<RTP::ZDataProperty<float>*>(Property(5));
    auto* gravity = reinterpret_cast<RTP::ZDataProperty<float>*>(Property(6));
    auto* damping = reinterpret_cast<RTP::ZDataProperty<float>*>(Property(7));
    EXPECT_EQ(elasticity->m_Offset, CLASS_PROPERTY(ZCloth, m_fElasticity));
    EXPECT_EQ(gravity->m_Offset, CLASS_PROPERTY(ZCloth, m_fGravity));
    EXPECT_EQ(damping->m_Offset, CLASS_PROPERTY(ZCloth, m_fDamping));
    auto* planes = reinterpret_cast<RTP::ZVirtualProperty<REFTAB32>*>(Property(9));
    EXPECT_EQ(planes->m_VirtualTable, &RTP::VirtualTables::Virtual_REFTAB32);
    ClothPropertyStream empty;
    planes->m_VirtualTable->Load(planes, empty, *Cloth);
    EXPECT_EQ(Cloth->m_lNrCollisionPlanes, 0u);
    EXPECT_EQ(Cloth->m_lNrCollisionPlanesInAll, 0u);
    EXPECT_EQ(Cloth->m_pCollisionPlanes, nullptr);
}

TEST_F(ClothTest, NativeLevelOnlyVirtualGettersAssertInsteadOfInventingSaveData)
{
    REFTAB32 refs;
    uint32_t prim = 0;
    EXPECT_ANY_THROW(Cloth->GetAnchorBoxes(refs));
    EXPECT_ANY_THROW(Cloth->GetCollisionPlanes(refs));
    EXPECT_ANY_THROW(Cloth->GetClothConstraints(prim));
}

TEST_F(ClothTest, InitializeResetsCurrentSlotButPreservesCopyListLength)
{
    Cloth->m_lCopyListLen = 2;
    Cloth->m_OldPosition = ZVector3(3, 4, 5);
    Cloth->m_fSyncTimeStep = 9;
    Cloth->BaseGeom()->m_lPrim = 37;
    Cloth->Initialize(false);
    EXPECT_EQ(Cloth->m_pCurClothPositionPtr, nullptr);
    EXPECT_EQ(Cloth->m_lCopyListLen, 2u);
    EXPECT_EQ(Cloth->m_iOrgPrim, 37u);
    EXPECT_FLOAT_EQ(Cloth->m_fSyncTimeStep, 0);
    ExpectVector(Cloth->m_OldPosition, ZVector3(0.0f));
    EXPECT_EQ(Cloth->m_pCollisionPlanes2, nullptr);
    EXPECT_FLOAT_EQ(Cloth->m_fElasticity, 1);
}

TEST_F(ClothTest, InitializeStateOneAnchorsJittersAndComputesMassRatio)
{
    State = 1;
    auto* box = Make<ClothBox>();
    REFTAB32 refs;
    refs.Add(box->GetRef());
    Cloth->SetAnchorBoxes(refs);
    Cloth->m_lNrConstraints = 1;
    Constraints[0].ix1 = 0;
    Constraints[0].ix2 = 1;
    Rest[0] = ZVector3(1, 2, 3);
    Rest[1] = ZVector3(4, 5, 6);
    const ZVector3 original[]{Rest[0], Rest[1]};
    Cloth->Initialize(false);
    EXPECT_EQ(State, 2);
    EXPECT_EQ(box->Tests, 2u);
    for (unsigned i = 0; i < 2; ++i)
    {
        EXPECT_FLOAT_EQ(Mass[i], 1.0e31f);
        EXPECT_FLOAT_EQ(InvMass[i], 0);
        EXPECT_NEAR((Rest[i] - original[i]).Length(), 0.1f, 0.00001f);
    }
    EXPECT_FLOAT_EQ(Constraints[0].m_fWeightedInvMassSum, 0.5f);
    const auto rest = Rest[0];
    Cloth->Initialize(false);
    ExpectVector(Rest[0], rest);
    EXPECT_EQ(box->Tests, 2u);
}

TEST_F(ClothTest, UnanchoredStateOneRemainsEligibleForReinitialization)
{
    State = 1;
    Mass[0] = Mass[1] = 999;
    InvMass[0] = InvMass[1] = 0;
    Cloth->Initialize(false);
    EXPECT_EQ(State, 1);
    EXPECT_FLOAT_EQ(Mass[0], 1);
    EXPECT_FLOAT_EQ(InvMass[1], 1);
    EXPECT_NEAR(Rest[0].Length(), 0.1f, 0.00001f);
}

TEST_F(ClothTest, InitializePropertyClampAndNullHeroFollowPcRules)
{
    const float values[]{-1, 0, 0.25f, 1, 2, std::numeric_limits<float>::quiet_NaN()};
    const float clamped[]{0, 0, 0.25f, 1, 1, 0};
    for (unsigned i = 0; i < 6; ++i)
    {
        Cloth->m_fElasticity = values[i];
        Cloth->m_fDamping = values[i];
        Cloth->Initialize(true);
        EXPECT_FLOAT_EQ(Cloth->m_fElasticity, 1.0f - clamped[i]);
        EXPECT_FLOAT_EQ(Cloth->m_fDamping, clamped[i]);
        EXPECT_EQ(Cloth->m_rHero, 0u);
    }
}

TEST_F(ClothTest, InitializeResolvesHeroParentAndClassInitUsesRealInitializer)
{
    auto* parent = Make<ZGROUP>();
    auto* player = Make<ClothPlayer>();
    player->BaseGeom()->m_pParent = parent->BaseGeom();
    Game->m_apPlayerIndex[0] = player;
    Cloth->m_fElasticity = 0.75f;
    Cloth->ClassInit();
    EXPECT_EQ(Cloth->m_rHero, player->GetRef());
    EXPECT_EQ(Cloth->m_pHero, parent);
    EXPECT_FLOAT_EQ(Cloth->m_fElasticity, 0.25f);
}

TEST_F(ClothTest, EmptyAndNonpositiveDeltaFramesDoNotTouchSimulation)
{
    Cloth->m_lNrParticles = 0;
    Draw();
    EXPECT_EQ(Cloth->Tensions, 0u);
    EXPECT_FLOAT_EQ(Cloth->m_fSyncTimeStep, 0);
    Cloth->m_lNrParticles = 2;
    for (float delta : {0.0f, -1.0f})
    {
        SysInterface().DeltaFrameTime = delta;
        Draw();
        EXPECT_FLOAT_EQ(Cloth->m_fSyncTimeStep, 0);
    }
}

TEST_F(ClothTest, FixedStepAccumulationSameFrameGuardAndNativeCatchupCap)
{
    Cloth->m_iIterations = 1;
    SysInterface().DeltaFrameTime = 0.01f;
    Draw();
    EXPECT_EQ(Cloth->Tensions, 0u);
    Draw();
    EXPECT_EQ(Cloth->Tensions, 1u);
    const auto accumulator = Cloth->m_fSyncTimeStep;
    Draw();
    EXPECT_EQ(Cloth->Tensions, 1u);
    EXPECT_FLOAT_EQ(Cloth->m_fSyncTimeStep, accumulator);
    Advance();
    SysInterface().DeltaFrameTime = 1.0f;
    Draw();
    // Float32 subtraction rounds the fourth remainder back to exactly 0.02f.
    // The native 0x3DCCCCCC cap therefore permits five steps, plus the earlier step.
    EXPECT_EQ(Cloth->Tensions, 6u);
    EXPECT_FLOAT_EQ(Cloth->m_fSyncTimeStep, 0.0f);
}

TEST_F(ClothTest, VerletIntegrationPreservesFixedParticlesAndPreviousPositions)
{
    Cloth->m_fDamping = 0.25f;
    Cloth->m_fGravity = 10;
    Positions[0] = ZVector3(1, 2, 3);
    Positions[2] = ZVector3(0, 0, 0);
    Positions[1] = ZVector3(10, 20, 30);
    Positions[3] = ZVector3(9, 19, 29);
    InvMass[1] = 0;
    Draw();
    ExpectVector(Positions[0], ZVector3(1.75f, 3.496f, 5.25f));
    ExpectVector(Positions[2], ZVector3(1, 2, 3));
    ExpectVector(Positions[1], ZVector3(10, 20, 30));
    ExpectVector(Positions[3], ZVector3(9, 19, 29));
}

TEST_F(ClothTest, CutsceneHeroStatusUsesAncestorLocalVectorInsteadOfDrawMatrix)
{
    auto* player = Make<ClothPlayer>();
    player->m_CurrentStatus = 0x40000u;
    Cloth->m_rHero = player->GetRef();
    Window->m_lInCutSequence = 1;
    Cloth->m_fGravity = 10;
    Identity = ZMat3x3(0, 0, 1, 0, -1, 0, -1, 0, 0);
    Draw();
    EXPECT_NEAR(Positions[0].y, -0.004f, 0.000001f);
    Advance();
    player->m_CurrentStatus = 0;
    Draw();
    EXPECT_NEAR(Positions[0].y, 0, 0.000001f);
}

TEST_F(ClothTest, NegativeZeroInverseMassUsesNativeBitGateInActiveIntegration)
{
    InvMass[0] = -0.0f;
    Positions[0] = ZVector3(1, 0, 0);
    Cloth->m_fDamping = 0;
    Draw();
    ExpectVector(Positions[0], ZVector3(2, 0, 0));
}

TEST_F(ClothTest, ConstraintSolverUsesCachedRatioAndCallsTensionSlot)
{
    Cloth->m_iIterations = 1;
    Cloth->m_lNrConstraints = 1;
    Constraints[0] = {0, 1, 0.5f, 4, 8};
    Positions[0] = Positions[2] = ZVector3(0, 0, 0);
    Positions[1] = Positions[3] = ZVector3(4, 0, 0);
    Draw();
    ExpectVector(Positions[0], ZVector3(1.2f, 0, 0));
    ExpectVector(Positions[1], ZVector3(2.8f, 0, 0));
    EXPECT_EQ(Cloth->Tensions, 1u);
    EXPECT_EQ(Cloth->LastPositions, Positions[0].Get());
}

TEST_F(ClothTest, FixedParticlesRestoreAfterTensionsAndCopyListRunsLast)
{
    Cloth->m_iIterations = 1;
    Cloth->m_lCopyListLen = 2;
    InvMass[0] = 0;
    Rest[0] = ZVector3(8, 9, 10);
    Draw();
    ExpectVector(Positions[0], Rest[0]);
    ExpectVector(Positions[1], Rest[0]);
}

TEST_F(ClothTest, MovementCompensationCapsAtFifteenAndZeroCenterSentinel)
{
    Draw(nullptr, ZVector3(10, 0, 0));
    ExpectVector(Positions[0], ZVector3(0.0f));
    Advance();
    Draw(nullptr, ZVector3(25, 0, 0));
    ExpectVector(Positions[0], ZVector3(-1, 0, 0));
    Advance();
    Draw(nullptr, ZVector3(75, 0, 0));
    ExpectVector(Positions[0], ZVector3(-2, 0, 0));
}

TEST_F(ClothTest, TeleportResetsBothPositionHalvesExceptTieInstances)
{
    Positions[0] = Positions[2] = ZVector3(99, 0, 0);
    Rest[0] = ZVector3(3, 4, 5);
    Cloth->m_OldPosition = ZVector3(1, 0, 0);
    Draw(nullptr, ZVector3(200, 0, 0));
    ExpectVector(Positions[0], Rest[0]);
    ExpectVector(Positions[2], Rest[0]);
    auto* tie = Make<Hitman::ZTie>();
    Configure(*tie);
    tie->m_OldPosition = ZVector3(1, 0, 0);
    Positions[0] = Positions[2] = ZVector3(99, 0, 0);
    Slots[0].m_LastUsedTime = 0;
    Draw(tie, ZVector3(200, 0, 0));
    ExpectVector(Positions[0], ZVector3(99, 0, 0));
    ExpectVector(Positions[2], ZVector3(99, 0, 0));
}

TEST_F(ClothTest, AcquiringPositionSlotRunsTwentyWarmupStepsBeforeActiveStep)
{
    Cloth->m_iIterations = 1;
    Cloth->m_pCurClothPositionPtr = nullptr;
    Slots[0].m_pOwner = nullptr;
    Rest[0] = ZVector3(3, 4, 5);
    Draw();
    EXPECT_EQ(Cloth->m_pCurClothPositionPtr, &Slots[0]);
    EXPECT_EQ(Slots[0].m_pOwner, Cloth);
    EXPECT_FLOAT_EQ(Slots[0].m_LastUsedTime, 1);
    EXPECT_EQ(Cloth->Tensions, 21u);
    ExpectVector(Positions[0], Rest[0]);
    ExpectVector(Positions[2], Rest[0]);
}

TEST_F(ClothTest, LeaseReclamationUsesStrictPreviousFrameComparison)
{
    auto* old = Make<ClothProbe>();
    old->m_pCurClothPositionPtr = &Slots[0];
    auto* current = Make<ClothProbe>();
    current->m_pCurClothPositionPtr = &Slots[1];
    Slots[0].m_pOwner = old;
    Slots[0].m_LastUsedTime = 0.5f;
    Slots[1].m_pOwner = current;
    Slots[1].m_LastUsedTime = static_cast<float>(SysInterface().PreFrameTime);
    Cloth->m_pCurClothPositionPtr = nullptr;
    Draw();
    EXPECT_EQ(old->m_pCurClothPositionPtr, nullptr);
    EXPECT_EQ(current->m_pCurClothPositionPtr, &Slots[1]);
    EXPECT_EQ(Cloth->m_pCurClothPositionPtr, &Slots[0]);
    EXPECT_FLOAT_EQ(GroupTime, 1);
}

TEST_F(ClothTest, FullPositionPoolReturnsAfterConsumingOneFixedStep)
{
    Cloth->m_pCurClothPositionPtr = nullptr;
    Slots[0].m_pOwner = Cloth;
    Slots[1].m_pOwner = Cloth;
    Slots[0].m_LastUsedTime = Slots[1].m_LastUsedTime = 1;
    GroupTime = 1;
    Draw();
    EXPECT_EQ(Cloth->m_pCurClothPositionPtr, nullptr);
    EXPECT_FLOAT_EQ(Cloth->m_fSyncTimeStep, 0);
    EXPECT_EQ(Cloth->Tensions, 0u);
}

TEST_F(ClothTest, CollisionPlanesProjectCurrentAndDampPreviousPosition)
{
    InstallPlane(ZVector3(0.0f), ZVector3(10, 0, 10));
    Positions[0] = Positions[2] = ZVector3(0, -5, 0);
    Positions[1] = Positions[3] = ZVector3(20, -5, 0);
    Draw();
    ExpectVector(Positions[0], ZVector3(0.0f));
    ExpectVector(Positions[2], ZVector3(0, -2.5f, 0));
    ExpectVector(Positions[1], ZVector3(20, -5, 0));
}

TEST_F(ClothTest, PlaneSelectionRetainsNativeMinusFiveHundredBitThreshold)
{
    InstallPlane(ZVector3(0.0f), ZVector3(10, 0, 10));
    Positions[0] = Positions[2] = ZVector3(0, -600, 0);
    Draw();
    ExpectVector(Positions[0], ZVector3(0, -600, 0));
}

TEST_F(ClothTest, HeroCapsuleCollisionIncludesFixedParticles)
{
    auto* hero = Make<ZGROUP>();
    Cloth->m_pHero = hero;
    Cloth->m_iActorCollision = ZCloth::HERO;
    Positions[0] = Positions[2] = ZVector3(5, 100, 0);
    InvMass[0] = 0;
    Draw();
    ExpectVector(Positions[0], ZVector3(30, 100, 0));
}

TEST_F(ClothTest, CapsuleCenterUsesCenteredRandomUnitDirectionFallback)
{
    auto* hero = Make<ZGROUP>();
    Cloth->m_pHero = hero;
    Cloth->m_iActorCollision = ZCloth::HERO;
    Positions[0] = Positions[2] = ZVector3(0, 100, 0);
    InvMass[0] = 0;
    Draw();
    EXPECT_NEAR((Positions[0] - ZVector3(0, 100, 0)).Length(), 30.0f, 0.0001f);
}

TEST_F(ClothTest, AllActorCollisionUsesFourEntryDynamicBoxQuery)
{
    auto* actor = Make<ZSTDOBJ>();
    Collision->Actor = actor->BaseGeom();
    Cloth->m_iActorCollision = ZCloth::ALL;
    Cloth->BaseGeom()->m_fRadius = 25;
    Positions[0] = Positions[2] = ZVector3(5, 100, 0);
    Draw();
    EXPECT_EQ(Collision->Calls, 1u);
    ExpectVector(Collision->Size, ZVector3(25));
    ExpectVector(Positions[0], ZVector3(30, 100, 0));
}

TEST_F(ClothTest, MovementBasedWindUsesCompensatedMovementAndNotInertialTranslation)
{
    Cloth->m_iUseWind = ZCloth::MOVEMENTBASED;
    Cloth->m_OldPosition = ZVector3(10, 0, 0);
    Draw(nullptr, ZVector3(25, 0, 0));
    ExpectVector(Cloth->m_WindSpeed, ZVector3(0.125f, 0, 0));
    ExpectVector(Positions[0], ZVector3(0.0f));
}

TEST_F(ClothPerlinTest, AuthoredInputRotatesAtNonzeroNoiseQuarterScalesAndKeepsAuthoredY)
{
    const auto expected = ExpectedPerlinWind(Authored);
    ASSERT_GT(std::fabs(expected.x - Authored.x * 0.25f), 0.1f);
    ASSERT_GT(std::fabs(expected.z - Authored.z * 0.25f), 0.1f);
    EXPECT_FLOAT_EQ(expected.y, Authored.y * 0.25f);
    for (unsigned axis = 0; axis < 3; ++axis)
    {
        SCOPED_TRACE(axis);
        RunWind(axis, Authored);
        ExpectNormalForce(axis, expected);
        ExpectVector(Cloth->m_WindSpeed, Authored);
    }
    EXPECT_EQ(WindSystem->SignedRandomCalls, 0u);
}

TEST_F(ClothPerlinTest, ZeroAuthoredWindStaysZeroAndFiniteAtNonzeroNoise)
{
    const ZVector3 zero(0.0f);
    for (unsigned axis = 0; axis < 3; ++axis)
    {
        RunWind(axis, zero);
        ExpectNormalForce(axis, zero);
        ExpectVector(Cloth->m_WindSpeed, zero);
    }
}

TEST_F(ClothPerlinTest, RepeatedIdenticalDrawStatesProduceIdenticalFiniteParticles)
{
    RunWind(2, Authored);
    ZVector3 first[6];
    for (unsigned i = 0; i < 6; ++i)
        first[i] = WindPositions[i];
    const unsigned calls = WindSystem->RandomCalls;
    for (unsigned repeat = 0; repeat < 5; ++repeat)
    {
        RunWind(2, Authored);
        ExpectNormalForce(2, ExpectedPerlinWind(Authored));
        for (unsigned i = 0; i < 6; ++i)
        {
            EXPECT_FLOAT_EQ(WindPositions[i].x, first[i].x);
            EXPECT_FLOAT_EQ(WindPositions[i].y, first[i].y);
            EXPECT_FLOAT_EQ(WindPositions[i].z, first[i].z);
        }
    }
    EXPECT_EQ(WindSystem->RandomCalls, calls);
}

TEST_F(ClothPerlinTest, WindUsesAncestorLocalVectorWithoutRootRotationOrTranslation)
{
    auto* parent = Make<ZGROUP>();
    parent->BaseGeom()->m_vPos = ZVector3(2500, 0, 0);
    parent->BaseGeom()->m_mMat = ZMat3x3(0, 0, -1, 0, 1, 0, -1, 0, 0);
    Cloth->BaseGeom()->m_pParent = parent->BaseGeom();
    Cloth->BaseGeom()->m_vPos.Reset();
    Cloth->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, -1, 0, 0, 0, 1, 0);
    const auto worldWind = ExpectedPerlinWind(Authored);
    const ZVector3 localWind(worldWind.y, -worldWind.x, worldWind.z);
    for (unsigned axis = 0; axis < 3; ++axis)
    {
        RunWind(axis, Authored);
        ExpectNormalForce(axis, localWind);
    }
}

TEST_F(ClothPerlinTest, PerlinOnlySamplesLazyGradientsAndDoesNotUseModeAttenuation)
{
    const unsigned before = WindSystem->RandomCalls;
    RunWind(0, Authored);
    const unsigned afterInitialization = WindSystem->RandomCalls;
    EXPECT_TRUE(afterInitialization - before == 0u || afterInitialization - before == 256u * 3u);
    for (unsigned axis = 0; axis < 3; ++axis)
    {
        RunWind(axis, Authored);
        ExpectNormalForce(axis, ExpectedPerlinWind(Authored));
    }
    EXPECT_EQ(WindSystem->RandomCalls, afterInitialization);
    EXPECT_EQ(WindSystem->SignedRandomCalls, 0u);
    RunWind(2, Authored, ZCloth::STATIC);
    EXPECT_EQ(WindSystem->RandomCalls, afterInitialization + 1u);
    RunWind(2, Authored, ZCloth::MOVEMENTBASED);
    EXPECT_EQ(WindSystem->RandomCalls, afterInitialization + 2u);
}

TEST_F(ClothPerlinTest, UnknownNonzeroModeUsesUnscaledAuthoredCompatibilityFallback)
{
    const unsigned before = WindSystem->RandomCalls;
    for (unsigned axis = 0; axis < 3; ++axis)
    {
        RunWind(axis, Authored, static_cast<ZCloth::WindType>(99));
        ExpectNormalForce(axis, Authored);
        ExpectVector(Cloth->m_WindSpeed, Authored);
    }
    EXPECT_EQ(WindSystem->RandomCalls, before);
    EXPECT_EQ(WindSystem->SignedRandomCalls, 0u);
}

TEST_F(ClothTest, StaticWindAppliesTriangleNormalForceOnlyToMovableVertices)
{
    Cloth->m_iUseWind = ZCloth::STATIC;
    Cloth->m_lNrTriangles = 1;
    Triangles[0] = 0;
    Triangles[1] = 1;
    Triangles[2] = 2;
    Cloth->m_lNrParticles = 3;
    ZVector3 rest[3]{ZVector3(0, 0, 0), ZVector3(1, 0, 0), ZVector3(0, 1, 0)};
    ZVector3 positions[6]{rest[0], rest[1], rest[2], rest[0], rest[1], rest[2]};
    float invMass[3]{1, 0, 1};
    Cloth->m_pParticles = rest[0].Get();
    Cloth->m_pParticlesInvMass = invMass;
    Slots[0].m_pPositions = positions[0].Get();
    Cloth->m_WindSpeed = ZVector3(0, 0, 1);
    Draw();
    EXPECT_LE(positions[0].z, 0);
    EXPECT_GE(positions[0].z, -2);
    EXPECT_FLOAT_EQ(positions[1].z, 0);
    EXPECT_FLOAT_EQ(positions[2].z, positions[0].z);
}
