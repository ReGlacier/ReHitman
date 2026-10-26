#include <BloodMoney/Game/Physics/CRigidBody.h>
#include <Tests/EngineFixture.h>

#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Audio/ZSoundObjectControllers.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/ZUniMemory.h>

#include <cstddef>
#include <cstdint>

#ifdef PlaySound
#undef PlaySound
#endif

namespace
{
    using namespace Glacier;
    using namespace Glacier::BS_Runtime;

    // Real BS_Runtime wire data: counts precede inline elements, references are
    // stream-relative, and ZStream points directly at the material payload.
    struct FootstepMaterialStream
    {
        SRoot Root {};
        BS_Runtime::ZArray<SMaterialDef> Materials {2};
        SMaterialDef MaterialDefinitions[2] {};
        BS_Runtime::ZArray<SPropertyDef> Properties {18};
        SPropertyDef PropertyDefinitions[18] {};
        BS_Runtime::ZArray<SEnumDef> Enums {0};
        ZStringDB Strings {};
        uint32_t StringOffsets[6] {};
        char UnusedName[7] = "Unused";
        char DustName[12] = "ContactDust";
        char ContactName[13] = "ContactSound";
        char SoundMaterialName[14] = "SoundMaterial";
        char GroundName[7] = "Ground";
        char OtherName[6] = "Other";
        int32_t MaterialData[2][113] {};

        FootstepMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = Offset(&Materials);
            Root.m_PropertyDefinition.Offset = Offset(&Properties);
            Root.m_EnumDefinition.Offset = Offset(&Enums);
            Root.m_StringDB.Offset = Offset(&Strings);
            Root.m_MaterialData.Offset = Offset(MaterialData);
            Root.m_MaterialSize = sizeof(MaterialData[0]);
            Strings.StringTable.m_Size = 6;
            const char* names[6] = {
                UnusedName, DustName, ContactName, SoundMaterialName, GroundName, OtherName
            };
            for (uint32_t i = 0; i < 6; ++i)
                StringOffsets[i] = Offset(names[i]);
            for (uint32_t i = 0; i < 2; ++i)
            {
                MaterialDefinitions[i].m_Name.ID = 4 + i;
                MaterialDefinitions[i].m_ID = 1 + i;
            }
            for (auto& property : PropertyDefinitions)
            {
                property.m_Name.ID = 0;
                property.m_Type = PT_Int;
                property.m_Offset = 0;
                property.m_EnumIndex = -1;
            }
            PropertyDefinitions[0].m_Name.ID = 1;
            PropertyDefinitions[0].m_Type = PT_ResID_Scene;
            PropertyDefinitions[1].m_Name.ID = 2;
            PropertyDefinitions[1].m_Type = PT_ResID_Audio;
            PropertyDefinitions[1].m_Offset = 4;
            // Match the live landing failure: property 17, type 5, offset 448,
            // enum index -1. There is deliberately no enum/map table to consult.
            PropertyDefinitions[17].m_Name.ID = 3;
            PropertyDefinitions[17].m_Type = PT_ResID_Audio;
            PropertyDefinitions[17].m_Offset = 448;
            MaterialData[0][112] = 301;
            MaterialData[1][112] = 709;
        }

        uint32_t Offset(const void* value) const
        {
            return static_cast<uint32_t>(static_cast<const uint8_t*>(value)
                - reinterpret_cast<const uint8_t*>(this));
        }
    };


    // Only observe the audio mapping boundary; material access is not mocked.
    class FootstepSound final : public ZDllSound
    {
    public:
        bool InstallSynthesizer() override
        {
            ADD_FAILURE() << "Footstep material tests must not initialize audio";
            return false;
        }
        void AddSourceCommand(ZSoundObject*, SStartSoundBase*) override { ADD_FAILURE(); }
        void AddListenerCommands() override { ADD_FAILURE(); }
        void FreeSynth() override {}
        bool SynthModuleReady() override { return false; }

        uint32_t GetMapping(uint32_t first, uint32_t second) override
        {
            ++MappingCalls;
            MappingMaterial = first;
            SoundMaterial = second;
            return MappingResult; // Footsteps default to the native no-mapping return.
        }

        ZREF AddSound3d(ZGEOM* owner, int soundIndex, float* direction, float* position) override
        {
            ++Sound3dCalls;
            SoundOwner = owner;
            SoundIndex = soundIndex;
            SoundPosition = ZVector3(position);
            for (uint32_t i = 0; i < 9; ++i)
                SoundDirection[i] = direction[i];
            return 0; // Observe submission without allocating voices or touching hardware.
        }

        bool AddEvent(ZGROUP* group, float* position, int eventIndex,
            uint32_t arg0, uint32_t arg1, uint32_t arg2) override
        {
            ++EventCalls;
            EventGroup = group;
            EventPosition = ZVector3(position);
            EventIndex = eventIndex;
            EventSoundIndex = arg0;
            EventArgument = arg1;
            EventExtraArgument = arg2;
            return true;
        }

        void DeleteSnd(ZREF reference) override
        {
            ++ReleaseCalls;
            LastReleasedRef = reference;
            CleanupCountAtRelease = CleanupCount;
            ZDllSound::DeleteSnd(reference);
        }

        int CleanupCount = 0;
        int CleanupCountAtRelease = -1;
        int ReleaseCalls = 0;
        ZREF LastReleasedRef = 0;
        uint32_t MappingCalls = 0;
        uint32_t MappingMaterial = 0;
        uint32_t SoundMaterial = 0xFFFFFFFFu;
        uint32_t MappingResult = 0;
        uint32_t Sound3dCalls = 0;
        ZGEOM* SoundOwner = nullptr;
        int SoundIndex = -1;
        ZVector3 SoundPosition {0.0f};
        float SoundDirection[9] {};
        uint32_t EventCalls = 0;
        ZGROUP* EventGroup = nullptr;
        ZVector3 EventPosition {0.0f};
        int EventIndex = -1;
        uint32_t EventSoundIndex = 0;
        uint32_t EventArgument = 0;
        uint32_t EventExtraArgument = 0;
    };

    class PoolReleaseUpdater final : public SoundObject::ZUpdater
    {
    public:
        explicit PoolReleaseUpdater(int* cleanupCount) : CleanupCount(cleanupCount) {}
        ~PoolReleaseUpdater() override { ++*CleanupCount; }

    private:
        int* CleanupCount;
    };

    // Supply a pose without requiring scene skeleton data. PlayFootStep itself
    // remains the real ZLNKWHANDS implementation, including its property lookup.
    class FootstepHands final : public ZLNKWHANDS
    {
    public:
        FootstepHands(const char* name, ZBaseGeom* base) : ZLNKWHANDS(name, base)
        {
            CreateActionDispatcher();
        }

        int32_t RToeBoneIndex() const override { return 16; }

        bool GetIKBoneMatPos(int, ZMat3x3& matrix, ZVector3& position) const override
        {
            ++PoseCalls;
            mreset(matrix.data);
            position = ZVector3(0.0f);
            return true;
        }

        mutable uint32_t PoseCalls = 0;
    };

    class FootstepMaterialTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            // STLport's offsetof is not constexpr; still verify the wire layout
            // before any test lets BS_Runtime traverse these inline arrays.
            ASSERT_EQ(offsetof(FootstepMaterialStream, MaterialDefinitions),
                offsetof(FootstepMaterialStream, Materials) + sizeof(int32_t));
            ASSERT_EQ(offsetof(FootstepMaterialStream, PropertyDefinitions),
                offsetof(FootstepMaterialStream, Properties) + sizeof(int32_t));
            ASSERT_EQ(offsetof(FootstepMaterialStream, StringOffsets),
                offsetof(FootstepMaterialStream, Strings) + sizeof(int32_t));
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousMaterials = ZMaterialDescriptionDB::m_Instance;
            PreviousDust = ZIKLNKOBJ::ContactDepris;
            PreviousContactSound = ZLNKWHANDS::m_MaterialProperty_SoundContact;
            PreviousSoundMaterial = ZLNKWHANDS::m_MaterialProperty_SoundMaterial;
            PreviousCutSequenceEnd = ZLNKWHANDS::s_msgCutSequenceEnd;
            PreviousStaticAnims = ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            Database.Init(reinterpret_cast<uint8_t*>(&Stream));
            ZMaterialDescriptionDB::m_Instance = &Database;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 32768, 1024, 8192);
            Base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            Hands = ZUniMemory::New<FootstepHands>("footstep-material-regression", Base);
            Hands->m_SoundMappingMaterial = 0x1234u;
            Hands->m_bFootStepSoundsEnabled = true;
            Hands->m_bFootStepEventsEnabled = true;
            Sound = ZUniMemory::New<FootstepSound>();
            PreviousSoundDll = SysInterface().m_pSoundDll;
            SysInterface().m_pSoundDll = Sound;
            ASSERT_EQ(ZLNKWHANDS::m_MaterialProperty_SoundMaterial.m_Value, 17);
        }

        void TearDown() override
        {
            SysInterface().m_pSoundDll = PreviousSoundDll;
            ZUniMemory::Delete(Sound);
            if (Hands)
            {
                Base->m_pParent = nullptr;
                Base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Hands);
                Base->m_pExtraGeom = nullptr;
                Base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousDust;
            ZLNKWHANDS::m_MaterialProperty_SoundContact = PreviousContactSound;
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial = PreviousSoundMaterial;
            ZLNKWHANDS::s_msgCutSequenceEnd = PreviousCutSequenceEnd;
            ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS = PreviousStaticAnims;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        void ExpectFootstepMapping(int material, uint32_t expectedSoundMaterial)
        {
            Hands->m_ContactMaterialDescID = TMaterialDescID{material};
            SREF sound = 0;
            ASSERT_NO_THROW(sound = Hands->PlayFootStep(ZLNKWHANDS::eRIGHT));
            EXPECT_EQ(sound, 0u);
            EXPECT_EQ(Hands->PoseCalls, 1u);
            ASSERT_EQ(Sound->MappingCalls, 1u);
            EXPECT_EQ(Sound->MappingMaterial, 0x1234u);
            EXPECT_EQ(Sound->SoundMaterial, expectedSoundMaterial);
        }

        template <typename Release>
        void ExpectInteriorSoundRelease(Release release)
        {
            if (!Sound->m_ObjectManager.m_pObjects)
                Sound->m_ObjectManager.Initialize();
            auto* pool = Sound->m_ObjectManager.m_pObjects;
            auto* neighbour = Sound->AllocateObject();
            auto* object = Sound->AllocateObject();
            ASSERT_NE(neighbour, nullptr);
            ASSERT_NE(object, nullptr);
            ASSERT_NE(object, pool);
            const ZREF neighbourRef = neighbour->m_lKey;
            const ZREF reference = object->m_lKey;
            auto* controllers = object->m_pControllers;
            auto* owner = ZUniMemory::New<SoundObject::ZControllerOwner>();
            owner->m_pPackedAudioObject = nullptr;
            owner->m_Controllers.push_back(ZUniMemory::New<PoolReleaseUpdater>(&Sound->CleanupCount));
            controllers->m_Controllers.push_back(owner);
            object->m_HookStorage.Push(static_cast<IFunctor*>(ZUniMemory::Allocate(32)));
            object->m_lSoundFlags |= 0x800u;
            const int cleanupBefore = Sound->CleanupCount;
            const int releasesBefore = Sound->ReleaseCalls;

            release(reference);

            EXPECT_EQ(Sound->CleanupCount, cleanupBefore + 1);
            EXPECT_EQ(Sound->CleanupCountAtRelease, cleanupBefore + 1);
            EXPECT_EQ(Sound->ReleaseCalls, releasesBefore + 1);
            EXPECT_EQ(Sound->LastReleasedRef, reference);
            EXPECT_EQ(Sound->SRefToPtr(reference), nullptr);
            EXPECT_EQ(Sound->SRefToPtr(neighbourRef), neighbour);
            EXPECT_EQ(Sound->m_ObjectManager.GetNumAllocated(), 1);
            EXPECT_EQ(Sound->m_ObjectManager.m_pObjects, pool);
            EXPECT_TRUE(controllers->m_Controllers.empty());
            EXPECT_TRUE(controllers->m_RemoveThese.empty());

            auto* reused = Sound->AllocateObject();
            ASSERT_EQ(reused, object);
            EXPECT_NE(reused->m_lKey, reference);
            EXPECT_EQ(reused->m_pControllers, controllers);
            EXPECT_EQ(reused->m_HookStorage.Count(), 0u);
            ZSoundObject::DestroyAndRelease(reused);
            ZSoundObject::DestroyAndRelease(neighbour);
            EXPECT_EQ(Sound->m_ObjectManager.GetNumAllocated(), 0);
        }

        FootstepMaterialStream Stream;
        ZMaterialDescriptionDB Database;
        FootstepHands* Hands = nullptr;
        ZBaseGeom* Base = nullptr;
        FootstepSound* Sound = nullptr;
        ZDllBase* PreviousSoundDll = nullptr;
        ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousDust {};
        TAudioPropertyID PreviousContactSound {};
        TAudioPropertyID PreviousSoundMaterial {};
        ZMSGID PreviousCutSequenceEnd {};
        bool PreviousStaticAnims = false;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };

    // Run the native event method and ZGROUP::AddSound3d with concrete geometry.
    // The audio observer above is the only substituted boundary; no voices exist.
    class RigidBodySoundMaterialTest : public FootstepMaterialTest
    {
    protected:
        void SetUp() override
        {
            PreviousRigidSoundMaterial = Hitman::CRigidBody::m_MaterialProperty_SoundMaterial;
            FootstepMaterialTest::SetUp();
            ASSERT_FALSE(HasFatalFailure());
            Room = MakeGeom<ZROOM>("rigid-sound-room");
            Owner = MakeGeom<ZSTDOBJ>("rigid-sound-owner");
            Hit = MakeGeom<ZSTDOBJ>("rigid-sound-hit");
            Owner->BaseGeom()->m_pParent = Room->BaseGeom();
            Hit->BaseGeom()->m_pParent = Room->BaseGeom();
            Owner->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
            ASSERT_EQ(Hit->BaseGeom()->GetOwnerRoom(), Room);
            ASSERT_EQ(Room->BaseGeom()->GetOwnerRoom(), Room);
            Body = ZUniMemory::New<Hitman::CRigidBody>();
            Body->InitBaseConRout(&Hitman::CRigidBody::CRigidBody_Producer.m_Data);
            // Bind only the PlaySound owner; do not run physics Init/Setup or attach an event.
            Body->m_pBaseGeom = Owner;
            Body->m_pHitAnything = Hit->BaseGeom();
            Body->m_iColiMaterialDescId = 1;
            Body->m_rMaterial = 0x1234u;
            Body->m_iImpactNum = 3;
            Body->m_Status = 0x10;
            // PlaySound compares raw fixed-point ticks, not TIMETYPE constructor seconds.
            Body->m_fLastHitTime.secs = 1000;
            SysInterface().FrameTime.secs = 1154;
            Sound->MappingResult = 0x5678u;
            ASSERT_EQ(Hitman::CRigidBody::m_MaterialProperty_SoundMaterial.m_Value, 17);
            ASSERT_EQ(Stream.PropertyDefinitions[17].m_Type, PT_ResID_Audio);
            ASSERT_EQ(Stream.PropertyDefinitions[17].m_EnumIndex, -1);
            ASSERT_EQ(Database.m_EnumDefinition->GetSize(), 0u);
        }

        void TearDown() override
        {
            if (Body)
            {
                Body->m_pBaseGeom = nullptr; // It was never attached to the owner's event list.
                ZUniMemory::Delete(Body);
            }
            for (uint32_t i = 0; i < GeomCount; ++i)
                Geoms[i]->BaseGeom()->m_pParent = nullptr;
            while (GeomCount)
            {
                auto* geom = Geoms[--GeomCount];
                auto* base = geom->BaseGeom();
                base->m_lControl = 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            Hitman::CRigidBody::m_MaterialProperty_SoundMaterial = PreviousRigidSoundMaterial;
            FootstepMaterialTest::TearDown();
        }

        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(0.0f);
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms[GeomCount++] = geom;
            return geom;
        }

        void ExpectMappedImpact(uint32_t material, uint32_t expectedSoundMaterial)
        {
            Body->m_iColiMaterialDescId = material;
            ASSERT_NO_THROW(Body->PlaySound());
            ASSERT_EQ(Sound->MappingCalls, 1u);
            EXPECT_EQ(Sound->MappingMaterial, 0x1234u);
            EXPECT_EQ(Sound->SoundMaterial, expectedSoundMaterial);
            ASSERT_EQ(Sound->Sound3dCalls, 1u);
            EXPECT_EQ(Sound->SoundOwner, Room);
            EXPECT_EQ(Sound->SoundIndex, 0x5678);
            EXPECT_FLOAT_EQ(Sound->SoundPosition.x, 10.0f);
            EXPECT_FLOAT_EQ(Sound->SoundPosition.y, 20.0f);
            EXPECT_FLOAT_EQ(Sound->SoundPosition.z, 30.0f);
            // PC mreset stores logical X/Y/Z rows in reverse order.
            const float expectedDirection[9] = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f};
            for (uint32_t i = 0; i < 9; ++i)
                EXPECT_FLOAT_EQ(Sound->SoundDirection[i], expectedDirection[i]);
            EXPECT_EQ(Body->m_iImpactNum, 2);
            EXPECT_EQ(Body->m_fLastHitTime.secs, 1154);
            ASSERT_EQ(Sound->EventCalls, 1u);
            EXPECT_EQ(Sound->EventGroup, Room);
            EXPECT_EQ(Sound->EventIndex, 0x11);
            EXPECT_EQ(Sound->EventSoundIndex, 0x5678u);
            EXPECT_EQ(Sound->EventArgument, Owner->GetRef());
            EXPECT_EQ(Sound->EventExtraArgument, 0u);
            EXPECT_FLOAT_EQ(Sound->EventPosition.x, 10.0f);
            EXPECT_FLOAT_EQ(Sound->EventPosition.y, 20.0f);
            EXPECT_FLOAT_EQ(Sound->EventPosition.z, 30.0f);
        }

        Hitman::CRigidBody* Body = nullptr;
        ZROOM* Room = nullptr;
        ZSTDOBJ* Owner = nullptr;
        ZSTDOBJ* Hit = nullptr;
        ZGEOM* Geoms[3] {};
        uint32_t GeomCount = 0;
        TAudioPropertyID PreviousRigidSoundMaterial {};
    };

    TEST_F(RigidBodySoundMaterialTest, PlaySoundReadsScalarSoundMaterialAndSubmitsMappedSoundAndEvent)
    {
        ExpectMappedImpact(1, 301u);
    }

    TEST_F(RigidBodySoundMaterialTest, PlaySoundReadsScalarFromSelectedMaterialRow)
    {
        ExpectMappedImpact(2, 709u);
    }

    TEST_F(RigidBodySoundMaterialTest, PlaySoundClampsZeroCollisionMaterialToFirstScalarRow)
    {
        ExpectMappedImpact(0, 301u);
        EXPECT_EQ(Body->m_iColiMaterialDescId, 0u); // Fallback is local to the lookup.
    }

    TEST_F(RigidBodySoundMaterialTest, PlaySoundThrottleRequiresMoreThan153TicksAndRefreshesLastHit)
    {
        SysInterface().FrameTime.secs = 1153;
        ASSERT_NO_THROW(Body->PlaySound());
        EXPECT_EQ(Sound->MappingCalls, 0u);
        EXPECT_EQ(Sound->Sound3dCalls, 0u);
        EXPECT_EQ(Sound->EventCalls, 0u);
        EXPECT_EQ(Body->m_iImpactNum, 3);
        EXPECT_EQ(Body->m_fLastHitTime.secs, 1153);

        SysInterface().FrameTime.secs = 1306; // Still exactly 153 after the throttled call.
        ASSERT_NO_THROW(Body->PlaySound());
        EXPECT_EQ(Sound->MappingCalls, 0u);
        EXPECT_EQ(Sound->Sound3dCalls, 0u);
        EXPECT_EQ(Sound->EventCalls, 0u);
        EXPECT_EQ(Body->m_iImpactNum, 3);
        EXPECT_EQ(Body->m_fLastHitTime.secs, 1306);

        SysInterface().FrameTime.secs = 1460;
        ASSERT_NO_THROW(Body->PlaySound());
        EXPECT_EQ(Sound->MappingCalls, 1u);
        EXPECT_EQ(Sound->SoundMaterial, 301u);
        EXPECT_EQ(Sound->Sound3dCalls, 1u);
        EXPECT_EQ(Sound->EventCalls, 1u);
        EXPECT_EQ(Body->m_iImpactNum, 2);
        EXPECT_EQ(Body->m_fLastHitTime.secs, 1460);
    }

    TEST_F(RigidBodySoundMaterialTest, PlaySoundWithoutSoundDllOrHitDoesNotConsumeImpactOrRefreshTime)
    {
        SysInterface().m_pSoundDll = nullptr;
        EXPECT_NO_THROW(Body->PlaySound());
        SysInterface().m_pSoundDll = Sound;
        EXPECT_EQ(Body->m_iImpactNum, 3);
        EXPECT_EQ(Body->m_fLastHitTime.secs, 1000);
        Body->m_pHitAnything = nullptr;
        EXPECT_NO_THROW(Body->PlaySound());
        EXPECT_EQ(Body->m_iImpactNum, 3);
        EXPECT_EQ(Body->m_fLastHitTime.secs, 1000);
        EXPECT_EQ(Sound->MappingCalls, 0u);
        EXPECT_EQ(Sound->Sound3dCalls, 0u);
        EXPECT_EQ(Sound->EventCalls, 0u);
    }

    TEST_F(RigidBodySoundMaterialTest, PlaySoundWithoutImpactOnlyRefreshesTime)
    {
        Body->m_iImpactNum = 0;
        ASSERT_NO_THROW(Body->PlaySound());
        EXPECT_EQ(Sound->MappingCalls, 0u);
        EXPECT_EQ(Sound->Sound3dCalls, 0u);
        EXPECT_EQ(Sound->EventCalls, 0u);
        EXPECT_EQ(Body->m_iImpactNum, 0);
        EXPECT_EQ(Body->m_fLastHitTime.secs, 1154);
    }

    TEST_F(RigidBodySoundMaterialTest, PlaySoundUnmappedImpactStillEmitsSoundEventAndConsumesImpact)
    {
        Sound->MappingResult = 0;
        ASSERT_NO_THROW(Body->PlaySound());
        EXPECT_EQ(Sound->MappingCalls, 1u);
        EXPECT_EQ(Sound->SoundMaterial, 301u);
        EXPECT_EQ(Sound->Sound3dCalls, 0u);
        ASSERT_EQ(Sound->EventCalls, 1u);
        EXPECT_EQ(Sound->EventIndex, 0x11);
        EXPECT_EQ(Sound->EventSoundIndex, 0u);
        EXPECT_EQ(Sound->EventArgument, Owner->GetRef());
        EXPECT_EQ(Body->m_iImpactNum, 2);
        EXPECT_EQ(Body->m_fLastHitTime.secs, 1154);
    }

    TEST_F(RigidBodySoundMaterialTest, PlaySoundMappingGuardsPreserveSoundEventWithoutResourceLookup)
    {
        for (int guard = 0; guard < 3; ++guard)
        {
            SCOPED_TRACE(guard);
            Body->m_rMaterial = guard == 0 ? 0u : 0x1234u;
            Hitman::CRigidBody::m_MaterialProperty_SoundMaterial = TAudioPropertyID{
                guard == 0 ? 17 : (guard == 1 ? 0 : -1)};
            Body->m_iImpactNum = 3;
            Body->m_fLastHitTime.secs = 1000;
            ASSERT_NO_THROW(Body->PlaySound());
            EXPECT_EQ(Sound->MappingCalls, 0u);
            EXPECT_EQ(Sound->Sound3dCalls, 0u);
            EXPECT_EQ(Sound->EventCalls, static_cast<uint32_t>(guard + 1));
            EXPECT_EQ(Sound->EventIndex, 0x11);
            EXPECT_EQ(Sound->EventSoundIndex, 0u);
            EXPECT_EQ(Body->m_iImpactNum, 2);
            EXPECT_EQ(Body->m_fLastHitTime.secs, 1154);
        }
    }

    TEST_F(RigidBodySoundMaterialTest, PlaySoundEventGatesDoNotSuppressMappedSound)
    {
        for (int gate = 0; gate < 4; ++gate)
        {
            SCOPED_TRACE(gate);
            Body->m_Status = gate == 0 ? 0 : 0x10;
            Body->m_iImpactNum = gate == 1 ? 2 : 3;
            Body->m_bDoNotAddSoundEvent = gate == 2;
            Room->m_lRoomControl = gate == 3 ? 8u : 0u;
            Body->m_fLastHitTime.secs = 1000;
            ASSERT_NO_THROW(Body->PlaySound());
            EXPECT_EQ(Sound->MappingCalls, static_cast<uint32_t>(gate + 1));
            EXPECT_EQ(Sound->Sound3dCalls, static_cast<uint32_t>(gate + 1));
            EXPECT_EQ(Sound->SoundIndex, 0x5678);
            EXPECT_EQ(Sound->EventCalls, 0u);
            EXPECT_EQ(Body->m_iImpactNum, gate == 1 ? 1 : 2);
            EXPECT_EQ(Body->m_fLastHitTime.secs, 1154);
        }
    }

    // Only the collision result is synthetic: ShootIntoGround, contact updates,
    // scene-property access and resource-reference resolution are production code.
    class ActorGroundCollision final : public ZCollisionWintel
    {
    public:
        ActorGroundCollision() : ZCollisionWintel(false) {}
        using ZCollisionWintel::CalcLineColi;

        bool CalcLineColi(SExtendedImpactInfo* impact, eGlobalTreeType type,
            const float* start, const float* direction, bool bothSides, uint32_t mask,
            bool checkStatic, bool checkDynamic) override
        {
            ++Calls;
            EXPECT_EQ(type, GT_StdObjs);
            EXPECT_FLOAT_EQ(start[1], 120.0f);
            EXPECT_FLOAT_EQ(direction[1], -250.0f);
            EXPECT_TRUE(bothSides);
            EXPECT_EQ(mask, 32u);
            EXPECT_TRUE(checkStatic);
            EXPECT_TRUE(checkDynamic);
            *impact = SExtendedImpactInfo{};
            impact->pBaseGeom = Ground;
            impact->m_iColiMaterialDescId = Material;
            impact->vPosition = ZVector3(10.0f, 7.0f, 30.0f);
            impact->vP1 = ZVector3(0.0f, 0.0f, 0.0f);
            impact->vP2 = ZVector3(1.0f, 0.0f, 0.0f);
            impact->vP3 = ZVector3(0.0f, 0.0f, 1.0f);
            return true;
        }

        ZBaseGeom* Ground = nullptr;
        uint32_t Material = 1;
        uint32_t Calls = 0;
    };

    class ActorGroundMaterialTest : public FootstepMaterialTest
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousCollision = ZCollisionBase::s_pCollisionBase;
            g_pGameData = nullptr;
            FootstepMaterialTest::SetUp();
            ASSERT_FALSE(HasFatalFailure());
            Parent = MakeGeom<ZGROUP>("actor-ground-parent");
            Parent->BaseGeom()->m_lControl |= 0x40000u; // ZCDYNAMIC
            Ground = MakeGeom<ZSTDOBJ>("actor-ground-surface");
            Ground->BaseGeom()->m_pParent = Parent->BaseGeom();
            Dust[0] = MakeGeom<ZSTDOBJ>("actor-ground-dust-1");
            Dust[1] = MakeGeom<ZSTDOBJ>("actor-ground-dust-2");
            Stream.MaterialData[0][0] = Dust[0]->GetRef();
            Stream.MaterialData[1][0] = Dust[1]->GetRef();
            Actor = MakeGeom<ZActor>("actor-ground-regression");
            Actor->BaseGeom()->m_pParent = Parent->BaseGeom();
            Actor->m_bCutSequence = false;
            Actor->m_bShootIntoGround = true;
            Actor->m_bShootIntoDynamic = true;
            Actor->m_ContactMaterialDescID = TMaterialDescID{2};
            Actor->m_pFootDustTemplate = Dust[1];
            Collision = ZUniMemory::New<ActorGroundCollision>();
            Collision->Ground = Ground->BaseGeom();
            ZCollisionBase::s_pCollisionBase = Collision;
            ASSERT_EQ(ZIKLNKOBJ::ContactDepris.m_Value, 0);
            ASSERT_EQ(Database.m_EnumDefinition->GetSize(), 0u);
            ASSERT_EQ(Stream.PropertyDefinitions[0].m_EnumIndex, -1);
        }

        void TearDown() override
        {
            if (Actor)
            {
                ZUniMemory::Delete(Actor->m_pkBoid);
                Actor->m_pkBoid = nullptr;
            }
            for (uint32_t i = 0; i < GeomCount; ++i)
                Geoms[i]->BaseGeom()->m_pParent = nullptr;
            while (GeomCount)
            {
                auto* geom = Geoms[--GeomCount];
                auto* base = geom->BaseGeom();
                base->m_lControl = 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Collision);
            ZCollisionBase::s_pCollisionBase = PreviousCollision;
            g_pGameData = PreviousGame;
            FootstepMaterialTest::TearDown();
        }

        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms[GeomCount++] = geom;
            return geom;
        }

        void Shoot(bool pickup = true)
        {
            float position[3] = {10.0f, 20.0f, 30.0f};
            const auto callsBefore = Collision->Calls;
            ASSERT_NO_THROW(Actor->ShootIntoGround(position, true, pickup));
            EXPECT_EQ(Collision->Calls, callsBefore + 1);
            EXPECT_FLOAT_EQ(position[1], 7.0f);
            EXPECT_FALSE(Actor->m_bShootIntoGroundFailed);
            EXPECT_EQ(Actor->GetContactGeom(), Ground->GetRef());
            EXPECT_FLOAT_EQ(Actor->m_LastShootIntoGroundHeight, 7.0f);
        }

        ZActor* Actor = nullptr;
        ZGROUP* Parent = nullptr;
        ZGEOM* Ground = nullptr;
        ZGEOM* Dust[2] {};
        ZGEOM* Geoms[5] {};
        uint32_t GeomCount = 0;
        ActorGroundCollision* Collision = nullptr;
        ZCollisionBase* PreviousCollision = nullptr;
        ZGameData* PreviousGame = nullptr;
    };

    TEST_F(ActorGroundMaterialTest, DynamicPickupReadsScalarContactDustForSelectedMaterial)
    {
        for (uint32_t material = 1; material <= 2; ++material)
        {
            SCOPED_TRACE(material);
            Collision->Material = material;
            Shoot();
            EXPECT_EQ(Actor->m_ContactMaterialDescID.m_Value, static_cast<int>(material));
            EXPECT_EQ(Actor->m_pFootDustTemplate, Dust[material - 1]);
        }
    }

    TEST_F(ActorGroundMaterialTest, DynamicPickupClampsZeroHitMaterialToFirstScalarDust)
    {
        Collision->Material = 0;
        Shoot();
        EXPECT_EQ(Actor->m_ContactMaterialDescID.m_Value, 1);
        EXPECT_EQ(Actor->m_pFootDustTemplate, Dust[0]);
    }

    TEST_F(ActorGroundMaterialTest, DynamicPickupAcceptsNullScalarDustResource)
    {
        Stream.MaterialData[0][0] = 0;
        Shoot();
        EXPECT_EQ(Actor->m_ContactMaterialDescID.m_Value, 1);
        EXPECT_EQ(Actor->m_pFootDustTemplate, nullptr);
    }

    TEST_F(ActorGroundMaterialTest, StaticParentPickupDoesNotRefreshContactMaterialOrDust)
    {
        Parent->BaseGeom()->m_lControl &= ~0x40000u;
        Shoot();
        EXPECT_EQ(Actor->m_ContactMaterialDescID.m_Value, 2);
        EXPECT_EQ(Actor->m_pFootDustTemplate, Dust[1]);
    }

    TEST_F(ActorGroundMaterialTest, DynamicParentWithoutPickupDoesNotRefreshContactMaterialOrDust)
    {
        Shoot(false);
        EXPECT_EQ(Actor->m_ContactMaterialDescID.m_Value, 2);
        EXPECT_EQ(Actor->m_pFootDustTemplate, Dust[1]);
    }

    TEST_F(FootstepMaterialTest, PlayFootStepReadsScalarSoundMaterialWithoutEnumMap)
    {
        ExpectFootstepMapping(1, 301u);
    }

    TEST_F(FootstepMaterialTest, PlayFootStepReadsScalarFromSelectedMaterialRow)
    {
        ExpectFootstepMapping(2, 709u);
    }

    TEST_F(FootstepMaterialTest, StopAnimSoundReturnsInteriorPoolSlotAfterCleanup)
    {
        for (int slot = 0; slot < 2; ++slot)
        {
            for (int force = 0; force < 2; ++force)
            {
                SCOPED_TRACE(slot);
                SCOPED_TRACE(force);
                ExpectInteriorSoundRelease([&](ZREF reference)
                {
                    Hands->m_AnimSound[slot].m_rAnimationSound = reference;
                    Hands->m_AnimSound[slot].m_lSequenceID = 17;
                    if (!force)
                    {
                        EXPECT_FALSE(Hands->StopAnimSound(slot != 0, 18, false));
                        EXPECT_NE(Sound->SRefToPtr(reference), nullptr);
                        EXPECT_EQ(Hands->m_AnimSound[slot].m_rAnimationSound, reference);
                    }
                    EXPECT_FALSE(Hands->StopAnimSound(slot != 0, force ? 18 : 17, force != 0));
                    EXPECT_EQ(Hands->m_AnimSound[slot].m_rAnimationSound, 0u);
                    EXPECT_EQ(Hands->m_AnimSound[slot].m_lSequenceID, 0);
                    EXPECT_FALSE(Hands->StopAnimSound(slot != 0, 0, false));
                });
            }
        }
    }

    TEST_F(FootstepMaterialTest, StopAllAnimSoundsReturnsInteriorPoolSlotAfterCleanup)
    {
        for (int slot = 0; slot < 2; ++slot)
        {
            SCOPED_TRACE(slot);
            ExpectInteriorSoundRelease([&](ZREF reference)
            {
                Hands->m_AnimSound[slot].m_rAnimationSound = reference;
                Hands->m_AnimSound[slot].m_lSequenceID = 17;
                Hands->StopAllAnimSounds();
                for (const auto& sound : Hands->m_AnimSound)
                {
                    EXPECT_EQ(sound.m_rAnimationSound, 0u);
                    EXPECT_EQ(sound.m_lSequenceID, 0);
                }
                Hands->StopAllAnimSounds();
            });
        }
    }

    TEST_F(FootstepMaterialTest, StopSpeechReturnsInteriorPoolSlotAfterCleanup)
    {
        for (int deleteChains = 0; deleteChains < 2; ++deleteChains)
        {
            SCOPED_TRACE(deleteChains);
            ExpectInteriorSoundRelease([&](ZREF reference)
            {
                Hands->m_rSpeechSound = reference;
                Hands->StopSpeech(deleteChains != 0);
                EXPECT_EQ(Hands->m_rSpeechSound, 0u);
                Hands->StopSpeech(deleteChains != 0);
            });
        }
    }

    TEST_F(FootstepMaterialTest, ReplacingSpeechReturnsInteriorPoolSlotAfterCleanup)
    {
        ExpectInteriorSoundRelease([&](ZREF reference)
        {
            Hands->m_rSpeechSound = reference;
            EXPECT_EQ(Hands->PlaySpeechResource(0, 0), 0u);
            EXPECT_EQ(Hands->m_rSpeechSound, 0u);
            EXPECT_EQ(Hands->PlaySpeechResource(0, 0), 0u);
        });
    }

    TEST_F(FootstepMaterialTest, SpeechTextReleaseReturnsInteriorPoolSlotAfterCleanup)
    {
        ExpectInteriorSoundRelease([&](ZREF reference)
        {
            ZTextBlockSpeech text;
            text.m_iSoundRef = reference;
            ASSERT_EQ(text.m_pWinGroupText, nullptr);
            text.ReleaseResources(nullptr);
            // PC retains m_iSoundRef; its stale lookup must not destroy the slot twice.
            EXPECT_EQ(text.m_iSoundRef, reference);
            text.ReleaseResources(nullptr);
        });
    }

    TEST_F(FootstepMaterialTest, ZeroContactMaterialPassesZeroToMappingWithoutDatabaseLookup)
    {
        // A zero contact must bypass the database entirely, as in PC 0x51F824.
        Database.m_MaterialData = nullptr;
        ExpectFootstepMapping(0, 0u);
    }
}
