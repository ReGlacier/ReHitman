#include <Tests/EngineFixture.h>

#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/ZSTL/STLport.h>

#include <cstddef>

namespace
{
    using namespace Glacier;

    template <typename T>
    class SavedValue
    {
    public:
        explicit SavedValue(T& value) : Value(value), Previous(value) {}
        ~SavedValue() { Value = Previous; }
    private:
        T& Value;
        T Previous;
    };

    struct EmptyMaterialStream
    {
        BS_Runtime::SRoot Root {};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials {};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties {};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums {};
        BS_Runtime::ZStringDB Strings {};
        BS_Runtime::ZStream Data {};

        EmptyMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterialStream, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterialStream, Properties);
            Root.m_EnumDefinition.Offset = offsetof(EmptyMaterialStream, Enums);
            Root.m_StringDB.Offset = offsetof(EmptyMaterialStream, Strings);
            Root.m_MaterialData.Offset = offsetof(EmptyMaterialStream, Data);
        }
    };

    class MoveNotifyPlayer final : public ZPlayer
    {
    public:
        using ZPlayer::ZPlayer;
        void ControlBody() override { ADD_FAILURE(); }
    };

    class PlayerMoveNotifyTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().DeltaFrameTime = 1.0f / 60.0f;
            SysInterface().m_fFramesPerSecond = 60.0f;
            SysInterface().FrameTime = TIMETYPE(0);
            SysInterface().m_pSoundDll = nullptr;
            SysInterface().WindowFirst = nullptr;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 8192, 16384);
            Base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            Player = ZUniMemory::New<MoveNotifyPlayer>("move notify player", Base);
            Player->ZIKLNKOBJ::CreateActionDispatcher();
            ZMessageResolver::ResolveAll();
            Player->m_eStatus = ZGEOM::STATUS_New;
            Player->m_bReady = true;
            // The contact-geom early-out keeps the weight>1 path away from the
            // collision solver while still exercising the real ClassCommand.
            Player->m_rContactGeom = Player->GetRef();
        }

        void TearDown() override
        {
            Base->SetParent(nullptr);
            Base->SetPrev(nullptr);
            Base->SetNext(nullptr);
            Base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(Player);
            Base->m_pExtraGeom = nullptr;
            Base->~ZBaseGeom();
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
        }

        static void InitNotify(ZMoveNotify& notify)
        {
            mreset(notify.m_m0);
            mreset(notify.m_m1);
            notify.m_p0 = ZVector3(0.0f);
            notify.m_p1 = ZVector3(0.0f);
            notify.m_vSize = ZVector3(0.0f);
        }

        ZBaseGeom* Base = nullptr;
        MoveNotifyPlayer* Player = nullptr;

    private:
        SavedValue<ZGeomBuffer*> SavedGeoms {ZGeomBuffer::m_Instance};
        SavedValue<ZEventBuffer*> SavedEvents {ZEventBuffer::m_Instance};
        SavedValue<ZGeomEventListBuffers*> SavedLists {ZGeomEventList::m_pGeomEventListBuffers};
        SavedValue<uint32_t> SavedDeleteType {ZGeomBuffer::m_lDeleteGeomType};
        SavedValue<const char*> SavedName {g_pGeomName};
        SavedValue<ZBaseGeom*> SavedBase {g_pBaseGeom};
        SavedValue<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials {BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        SavedValue<TScenePropertyID> SavedDust {ZIKLNKOBJ::ContactDepris};
        SavedValue<TAudioPropertyID> SavedContactSound {ZLNKWHANDS::m_MaterialProperty_SoundContact};
        SavedValue<TAudioPropertyID> SavedSoundMaterial {ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        SavedValue<ZMSGID> SavedCutEnd {ZLNKWHANDS::s_msgCutSequenceEnd};
        SavedValue<bool> SavedStaticAnims {ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        SavedValue<int32_t> SavedMovementSound {ZMovementBase::m_lContactSoundProperty};
        EmptyMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<SavedResolver> Resolvers;
    };
}

// PC 0x529AD0 compares payload+0x08 (m_fWeight), not payload+0x78 (m_t). A high
// m_t must not suppress the torso path when the weight is at or below one.
TEST_F(PlayerMoveNotifyTest, WeightAtOrBelowOneTakesTorsoPathRegardlessOfT)
{
    ZMoveNotify notify;
    InitNotify(notify);
    notify.m_pBaseGeom = nullptr;
    notify.m_fWeight = 0.5f;
    notify.m_t = 100.0f;

    EXPECT_EQ(Player->ClassCommand(Player->m_msgMoveModify, &notify), 1);
    EXPECT_TRUE(notify.m_bDeny);
    EXPECT_FLOAT_EQ(notify.m_t, 0.0f);
}

// A low m_t must not force the torso path when the weight is above one.
TEST_F(PlayerMoveNotifyTest, WeightAboveOneSkipsTorsoPathRegardlessOfT)
{
    ZMoveNotify notify;
    InitNotify(notify);
    notify.m_pBaseGeom = Base;
    notify.m_fWeight = 100.0f;
    notify.m_t = 0.5f;

    EXPECT_EQ(Player->ClassCommand(Player->m_msgMoveModify, &notify), 0);
    EXPECT_FALSE(notify.m_bDeny);
    EXPECT_FLOAT_EQ(notify.m_t, 0.5f);
}

TEST_F(PlayerMoveNotifyTest, WeightBoundaryIsInclusive)
{
    ZMoveNotify notify;
    InitNotify(notify);
    notify.m_pBaseGeom = nullptr;
    notify.m_fWeight = 1.0f;
    notify.m_t = 2.0f;

    EXPECT_EQ(Player->ClassCommand(Player->m_msgMoveModify, &notify), 1);
    EXPECT_TRUE(notify.m_bDeny);
    EXPECT_FLOAT_EQ(notify.m_t, 0.0f);
}

TEST_F(PlayerMoveNotifyTest, WeightJustAboveBoundarySkipsTorsoPath)
{
    ZMoveNotify notify;
    InitNotify(notify);
    notify.m_pBaseGeom = Base;
    notify.m_fWeight = 1.0000001f;
    notify.m_t = 0.0f;

    EXPECT_EQ(Player->ClassCommand(Player->m_msgMoveModify, &notify), 0);
    EXPECT_FALSE(notify.m_bDeny);
    EXPECT_FLOAT_EQ(notify.m_t, 0.0f);
}
