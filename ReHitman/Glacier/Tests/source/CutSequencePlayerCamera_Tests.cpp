#include <BloodMoney/Game/ZCutSequencePlayer.h>
#include <Glacier/EventBase/ZCutSequenceCamera.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZFadeFullScreen.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Render/Draw/ZDrawBuffer.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/Sprite/SSpriteArray.h>
#include <Glacier/Render/Sprite/SSpriteArrayElement.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <type_traits>
#include <variant>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::ZCutSequencePlayer;
    static_assert(sizeof(ZCutSequencePlayer) == 0x74);
    static_assert(sizeof(ZCutSequenceCamera) == 0xB4);
    static_assert(sizeof(ZCutSequencePostFilterCollectionEvent) == 0xE0);
    static_assert(sizeof(ZFadeFullScreen) == 0x54);
    static_assert(std::is_base_of_v<CBaseEvent<ZLIST>, ZCutSequencePlayer>);
    static_assert(std::is_base_of_v<CBaseEvent<ZCAMERA>, ZCutSequenceCamera>);
    static_assert(std::is_same_v<decltype(&ZCutSequencePlayer::LoadSave), decltype(&ZBaseConRout::LoadSave)>);
    static_assert(std::is_same_v<decltype(&ZCutSequenceCamera::LoadSave), decltype(&ZBaseConRout::LoadSave)>);

    class ScalarStream final : public ISerializerStream
    {
    public:
        ScalarStream() : ISerializerStream(TYPE_Tags, CONTENT_LevelFile) {}
        ~ScalarStream() override
        {
            if (!m_Finished)
                End();
        }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType type) override { Headers.push_back(type); }
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t& value) override { Number(value); }
        void ExchangeData(bool& value) override { Number(value); }
        template <typename T> void Number(T& value)
        {
            if (Saving) Values.emplace_back(value);
            else value = std::get<T>(Values.at(Cursor++));
        }
        void Properties(ZSerializableBase& object, const RTP::ZPropertyInfo& info)
        {
            for (auto* node = info.First; node; node = node->m_Next)
            {
                EXPECT_EQ(node->m_Name, nullptr);
                EXPECT_EQ(node->m_Filter, 1u);
                auto* property = reinterpret_cast<RTP::cProperty*>(node);
                if (Saving) property->m_VirtualTable->Save(node, this, &object);
                else property->m_VirtualTable->Load(node, this, &object);
            }
        }
        bool Saving = true;
        size_t Cursor = 0;
        std::vector<std::variant<bool, uint32_t, int32_t>> Values;
        std::vector<EPropertyType> Headers;
    };

    struct CommandCall { ZGEOM* Target; ZREF Ref; ZMSGID Message; ZDATA Data; };
    class PlayerList final : public ZLIST
    {
    public:
        using ZLIST::ZLIST;
        void SendCommand(ZGEOM* target, ZMSGID message, ZDATA data) override
        { Calls.push_back({target, 0, message, data}); }
        void SendCommand(ZREF target, ZMSGID message, ZDATA data) override
        { Calls.push_back({nullptr, target, message, data}); }
        std::vector<CommandCall> Calls;
    };
    class RecordingCamera final : public ZCAMERA
    {
    public:
        using ZCAMERA::ZCAMERA;
        void SetMatPos(const ZMat3x3& matrix, const ZVector3& position) override
        { Matrix = matrix; Position = position; ++Transforms; }
        void SetFOV(float fov) override { Degrees = fov; }
        void SendCommand(ZGEOM* target, ZMSGID message, ZDATA data) override
        { Calls.push_back({target, 0, message, data}); }
        ZMat3x3 Matrix{};
        ZVector3 Position{};
        float Degrees = 0;
        int Transforms = 0;
        std::vector<CommandCall> Calls;
    };
    class DrawProbe final : public ZDrawBuffer
    {
    public:
        int GetSizeX() const override { return 640; }
        int GetSizeY() const override { return 480; }
        float ViewAspectXY() const override { return 4.0f / 3.0f; }
        ZRenderEntry* DrawBonesArray(uint32_t, const SBonesArray*) override { ADD_FAILURE(); return nullptr; }
        ZRenderEntry* DrawSpriteArray(uint32_t prim, const SSpriteArray* sprites, const float*, const float*,
            uint8_t priority, bool local, uint32_t mask) override
        {
            EXPECT_EQ(prim, 81u); EXPECT_EQ(priority, 11); EXPECT_TRUE(local); EXPECT_EQ(mask, 0u);
            Color = sprites->pSprites->lColor; ++Draws; return nullptr;
        }
        uint32_t Color = 0;
        int Draws = 0;
    };
    class FilterPrimProbe final : public ZPrimControlWintel
    {
    public:
        FilterPrimProbe() : ZPrimControlWintel(false) {}
        const void* GetPrimData(uint32_t prim) const override { EXPECT_EQ(prim, 99u); return Data; }
        int32_t Data[4]{3, 101, 202, 303};
    };

    class CutSequencePlayerCameraTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGeoms = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDelete = ZGeomBuffer::m_lDeleteGeomType;
            PreviousSkip = ZCutSequenceCamera::m_NoCutSeqCamera;
            PreviousName = g_pGeomName; PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 32768, 8192, 16384);
            SysInterface().m_pSoundDll = nullptr;
            SysInterface().WindowFirst = nullptr;
            ZCutSequenceCamera::m_NoCutSeqCamera = 1;
        }
        void TearDown() override
        {
            for (auto* event : Events) { event->m_pBaseGeom = nullptr; event->Delete(); }
            for (auto* geom : Geoms)
            {
                auto* base = geom->BaseGeom();
                base->SetParent(nullptr); base->SetPrev(nullptr); base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr; base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousGeoms; ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDelete;
            ZCutSequenceCamera::m_NoCutSeqCamera = PreviousSkip;
            g_pGeomName = PreviousName; g_pBaseGeom = PreviousBase;
        }
        template <typename T> T* MakeEvent(const char* name)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (event) Events.push_back(event);
            return dynamic_cast<T*>(event);
        }
        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            geom->m_eStatus = ZGEOM::STATUS_New;
            Geoms.push_back(geom); return geom;
        }
        ZMSGID Message(const char* name) { return EngineData().RegisterZMsg(name, 0, __FILE__, __LINE__); }
        void Prepare(ZCutSequenceCamera& event, RecordingCamera& camera, SCutSequenceCameraScene* scenes, uint32_t count)
        {
            event.m_pBaseGeom = &camera;
            event.m_msgActivate = Message("Activate"); event.m_msgDeactivate = Message("Deactivate");
            event.m_msgStartScene = Message("CutSequence_StartScene"); event.m_msgCutEnd = Message("CutEnd");
            event.m_Scenes = scenes; event.m_SceneCount = count;
            event.m_Fade = nullptr; event.m_NoSkip = true;
            mreset(event.m_BaseMatrix);
        }
    private:
        ZGeomBuffer* PreviousGeoms = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDelete = 0;
        int32_t PreviousSkip = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        std::vector<ZBaseConRout*> Events;
        std::vector<ZGEOM*> Geoms;
    };
}

TEST_F(CutSequencePlayerCameraTest, FactoryAliasesPreservePcSizesCasesAndAnonymousProperties)
{
    EXPECT_NE(ZGEOM::GetFactory().Find(ZFadeFullScreen::m_TypeId), nullptr);
    EXPECT_EQ(ZFadeFullScreen::Info.First, nullptr);
    EXPECT_EQ(ZFadeFullScreen::Info.Super, &ZSTDOBJ::Info);
    EXPECT_EQ(ZFadeFullScreen::Info.Name, nullptr);
    struct Registration { const char* Short; const char* Full; uint32_t Size; uint32_t Cases; };
    const Registration registrations[]{
        {"CutSequencePlayer", "ZLIST_CutSequencePlayer", 0x74, 0x30},
        {"CutSequenceCamera", "ZCAMERA_CutSequenceCamera", 0xB4, 0x30},
        {"CutSequencePostFilterCollection", "ZCAMERA_CutSequencePostFilterCollection", 0xE0, 0}};
    for (const auto& entry : registrations)
    {
        auto* shortEvent = MakeEvent<ZBaseConRout>(entry.Short);
        auto* fullEvent = MakeEvent<ZBaseConRout>(entry.Full);
        ASSERT_NE(shortEvent, nullptr); ASSERT_NE(fullEvent, nullptr);
        ZBaseConRout* aliases[]{shortEvent, fullEvent};
        for (auto* event : aliases)
        {
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_EQ(info->Size(), entry.Size);
            EXPECT_EQ(info->RoutCases(), entry.Cases);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_STREQ(info->RoutName(), entry.Short);
            EXPECT_EQ(event->m_lRoutCases, entry.Cases);
            EXPECT_EQ(event->GetProperties().Name, nullptr);
            EXPECT_EQ(event->GetProperties().Super, &ZEventBase::Info);
            EXPECT_STREQ(event->EventName(), entry.Short);
        }
    }
}

TEST_F(CutSequencePlayerCameraTest, PlayerPropertiesRoundTripBoolThenUnsignedSound)
{
    auto* player = MakeEvent<ZCutSequencePlayer>("CutSequencePlayer"); ASSERT_NE(player, nullptr);
    player->field_6D = true; player->m_sound = 0xF1234567u;
    ScalarStream stream; stream.Properties(*player, player->GetProperties());
    ASSERT_EQ(stream.Headers.size(), 2u);
    EXPECT_EQ(stream.Headers[0], ISerializerStream::PT_Bool);
    EXPECT_EQ(stream.Headers[1], ISerializerStream::PT_UInt32);
    player->field_6D = false; player->m_sound = 0;
    stream.Saving = false; stream.Properties(*player, player->GetProperties());
    EXPECT_TRUE(player->field_6D); EXPECT_EQ(player->m_sound, 0xF1234567u);
}

TEST_F(CutSequencePlayerCameraTest, CameraAndFilterAnonymousPropertiesRoundTrip)
{
    auto* camera = MakeEvent<ZCutSequenceCamera>("CutSequenceCamera"); ASSERT_NE(camera, nullptr);
    auto* filter = MakeEvent<ZCutSequencePostFilterCollectionEvent>("CutSequencePostFilterCollection");
    ASSERT_NE(filter, nullptr);
    camera->m_NoSkip = true; filter->m_PrimIndex = -19;
    ScalarStream stream; stream.Properties(*camera, camera->GetProperties()); stream.Properties(*filter, filter->GetProperties());
    ASSERT_EQ(stream.Headers.size(), 2u);
    EXPECT_EQ(stream.Headers[0], ISerializerStream::PT_Bool); EXPECT_EQ(stream.Headers[1], ISerializerStream::PT_Int32);
    camera->m_NoSkip = false; filter->m_PrimIndex = 0;
    stream.Saving = false; stream.Properties(*camera, camera->GetProperties()); stream.Properties(*filter, filter->GetProperties());
    EXPECT_TRUE(camera->m_NoSkip); EXPECT_EQ(filter->m_PrimIndex, -19);
}

TEST_F(CutSequencePlayerCameraTest, PlayerReadyHandshakeAndAutoStartDispatchOrderedSceneCameraPair)
{
    auto* list = MakeGeom<PlayerList>("player");
    auto* scene = MakeGeom<ZLIST>("scene"); auto* camera = MakeGeom<RecordingCamera>("camera");
    list->m_pZList = ZUniMemory::New<REFTAB>(4, 0);
    list->m_pZList->Add(scene->GetRef()); list->m_pZList->Add(camera->GetRef());
    auto* player = MakeEvent<ZCutSequencePlayer>("CutSequencePlayer"); ASSERT_NE(player, nullptr);
    player->m_pBaseGeom = list; player->Init(); player->m_sound = 0; player->field_6D = true;
    ZREF readyTarget = 567;
    EXPECT_EQ(player->Command(player->m_MSG_ReplyWhenReady, &readyTarget), 0);
    EXPECT_EQ(readyTarget, 0u); EXPECT_EQ(player->m_isWaitingForReady, 567u);
    player->FrameUpdate();
    ASSERT_EQ(list->Calls.size(), 3u);
    EXPECT_EQ(list->Calls[0].Ref, 567u); EXPECT_EQ(list->Calls[0].Message, Message("Ready"));
    EXPECT_EQ(list->Calls[1].Target, scene); EXPECT_EQ(list->Calls[1].Message, Message("CutSequence_Start"));
    EXPECT_EQ(list->Calls[2].Target, camera); EXPECT_EQ(list->Calls[2].Message, Message("CutSequence_StartScene"));
    EXPECT_EQ(list->Calls[1].Data, list); EXPECT_EQ(list->Calls[2].Data, list);
    EXPECT_EQ(player->field_5C, 2); EXPECT_TRUE(player->m_isPlaying); EXPECT_FALSE(player->field_6D);
    EXPECT_EQ(player->m_isWaitingForReady, 0u);
    player->FrameUpdate(); EXPECT_EQ(list->Calls.size(), 3u);
}

TEST_F(CutSequencePlayerCameraTest, FilterPostLoadAppendsSignedCountAndIndexedLookup)
{
    auto* filter = MakeEvent<ZCutSequencePostFilterCollectionEvent>("CutSequencePostFilterCollection");
    ASSERT_NE(filter, nullptr);
    ZRenderBaseDll renderer;
    FilterPrimProbe prim;
    auto* previous = g_pRenderDll; g_pRenderDll = &renderer; renderer.m_pPrimControl = &prim;
    ScalarStream stream; filter->m_PrimIndex = 99;
    EXPECT_TRUE(filter->PostLoad(stream)); EXPECT_TRUE(filter->PostLoad(stream));
    EXPECT_EQ(filter->m_PostfilterIndices.Count(), 6);
    EXPECT_EQ(filter->GetPostfilterIndex(0), 101u); EXPECT_EQ(filter->GetPostfilterIndex(4), 202u);
    EXPECT_EQ(filter->GetPostfilterIndex(6), 0u);
    prim.Data[0] = -1; EXPECT_TRUE(filter->PostLoad(stream)); EXPECT_EQ(filter->m_PostfilterIndices.Count(), 6);
    renderer.m_pPrimControl = nullptr; g_pRenderDll = previous;
}

TEST_F(CutSequencePlayerCameraTest, CameraStartInterpolationCompletionAndStopPreservePcState)
{
    auto* camera = MakeGeom<RecordingCamera>("camera"); auto* caller = MakeGeom<ZLIST>("caller");
    auto* event = MakeEvent<ZCutSequenceCamera>("CutSequenceCamera"); ASSERT_NE(event, nullptr);
    SCutSequenceCameraKey keys[2]{};
    mreset(keys[0].m_Matrix); mreset(keys[1].m_Matrix);
    keys[1].m_Frame = 100; keys[1].m_Position = ZVector3(10, 20, 30);
    keys[0].m_FOV = 0.5f; keys[1].m_FOV = 1.5f;
    SCutSequenceCameraScene scene{}; scene.m_KeyCount = 2; scene.m_Keys = keys;
    scene.m_Near = 0.1f; scene.m_Far = 900.0f; scene.m_BackColor = 0x123456;
    scene.m_FogEnabled = true; scene.m_DisableGates = true;
    Prepare(*event, *camera, &scene, 1);
    SysInterface().FrameTime.secs = 0;
    event->Command(event->m_msgStartScene, caller);
    EXPECT_TRUE(event->m_Playing); EXPECT_EQ(event->m_Caller, caller);
    EXPECT_EQ(event->m_KeyIndex, 0u); EXPECT_EQ(event->m_NextKeyIndex, 1u);
    EXPECT_EQ(camera->BackCol, 0x123456u); EXPECT_FLOAT_EQ(camera->Near, 0.1f);
    EXPECT_EQ(camera->CameraCon & 0x80000, 0); EXPECT_NE(camera->CameraCon & 0x10000, 0);
    SysInterface().FrameTime.secs = 1024;
    event->FrameUpdate();
    EXPECT_FLOAT_EQ(camera->Position.x, 2.5f); EXPECT_FLOAT_EQ(camera->Position.y, 5.0f);
    EXPECT_FLOAT_EQ(camera->Position.z, 7.5f); EXPECT_NEAR(camera->Degrees, 0.75f * 57.29578f, 0.0001f);
    SysInterface().FrameTime.secs = 4096; event->FrameUpdate();
    ASSERT_EQ(camera->Calls.size(), 1u);
    EXPECT_EQ(camera->Calls[0].Target, camera); EXPECT_EQ(camera->Calls[0].Message, event->m_msgDeactivate);
    event->Command(event->m_msgDeactivate, nullptr);
    EXPECT_FALSE(event->m_Playing); ASSERT_EQ(camera->Calls.size(), 2u);
    EXPECT_EQ(camera->Calls[1].Target, caller); EXPECT_EQ(camera->Calls[1].Message, event->m_msgCutEnd);
}

TEST_F(CutSequencePlayerCameraTest, CameraWithoutCutsChunkDisablesFrameUpdates)
{
    auto* camera = MakeGeom<RecordingCamera>("camera without CUTS");
    auto* event = MakeEvent<ZCutSequenceCamera>("CutSequenceCamera"); ASSERT_NE(event, nullptr);
    event->m_pBaseGeom = camera;
    event->Init();
    EXPECT_EQ(event->m_SceneCount, 0u); EXPECT_FALSE(event->m_Playing);
    EXPECT_EQ(event->m_msgStartScene, Message("CutSequence_StartScene"));
    EXPECT_EQ(event->m_msgCutEnd, Message("CutEnd"));
    event->FrameUpdate(); EXPECT_EQ(camera->Transforms, 0);
}

TEST_F(CutSequencePlayerCameraTest, CameraCatchesUpAcrossSceneBoundaryAndRestartsFade)
{
    auto* camera = MakeGeom<RecordingCamera>("camera");
    auto* fade = MakeGeom<ZFadeFullScreen>("fade");
    auto* event = MakeEvent<ZCutSequenceCamera>("CutSequenceCamera"); ASSERT_NE(event, nullptr);
    SCutSequenceCameraKey first[2]{}, second[2]{};
    for (int i = 0; i < 2; ++i) { mreset(first[i].m_Matrix); mreset(second[i].m_Matrix); }
    first[1].m_Frame = 50; second[0].m_Frame = 50; second[1].m_Frame = 100;
    second[1].m_Position = ZVector3(20, 0, 0);
    SCutSequenceCameraScene scenes[2]{};
    scenes[0].m_KeyCount = scenes[1].m_KeyCount = 2;
    scenes[0].m_Keys = first; scenes[1].m_Keys = second;
    scenes[1].m_BackColor = 0x654321; scenes[1].m_FadeIn = 7;
    Prepare(*event, *camera, scenes, 2);
    SysInterface().FrameTime.secs = 0;
    event->Command(event->m_msgActivate, nullptr);
    event->m_Fade = fade;
    SysInterface().FrameTime.secs = 3072;
    event->FrameUpdate();
    EXPECT_EQ(event->m_SceneIndex, 1u); EXPECT_EQ(event->m_KeyIndex, 0u); EXPECT_EQ(event->m_NextKeyIndex, 1u);
    EXPECT_FLOAT_EQ(camera->Position.x, 10.0f); EXPECT_EQ(camera->BackCol, 0x654321u);
    EXPECT_FLOAT_EQ(fade->m_StartFrame, 75.0f); EXPECT_EQ(fade->m_Scene.m_FadeIn, 7u);
    EXPECT_EQ(fade->m_Scene.m_Keys, second);
    event->Command(event->m_msgDeactivate, nullptr);
    EXPECT_FALSE(event->m_Playing); EXPECT_EQ(fade->m_Scene.m_KeyCount, 0u);
}

TEST(CutSequenceCameraMatrix, EndpointsAndOpposedUpVectorFallbackMatchPc)
{
    ZMat3x3 from, to, result;
    mreset(from); mreset(to); to.data[3] = 0; to.data[4] = -1; to.data[5] = 0;
    ZCutSequenceCamera::InterpolateMatrix(result, from, to, 0);
    for (int i = 0; i < 9; ++i) EXPECT_FLOAT_EQ(result.data[i], from.data[i]);
    ZCutSequenceCamera::InterpolateMatrix(result, from, to, 1);
    for (int i = 0; i < 9; ++i) EXPECT_FLOAT_EQ(result.data[i], to.data[i]);
    ZCutSequenceCamera::InterpolateMatrix(result, from, to, 0.5f);
    for (int i = 0; i < 9; ++i) EXPECT_FLOAT_EQ(result.data[i], from.data[i]);
}

TEST_F(CutSequencePlayerCameraTest, FadeUsesPcAlphaEndpointsAndStopsAfterDuration)
{
    auto* fade = MakeGeom<ZFadeFullScreen>("fade");
    SSpriteArrayElement sprite{}; SSpriteArray sprites{}; sprites.pSprites = &sprite;
    uint32_t primitive = 81;
    fade->m_Prims = &primitive; fade->m_Sprites = &sprites; fade->m_Sprite = &sprite;
    fade->m_StartFrame = 0; fade->m_Scene = {};
    fade->m_Scene.m_KeyCount = 100; fade->m_Scene.m_FadeIn = 50; fade->m_Scene.m_FadeOut = 50;
    fade->m_Scene.m_FadeInColor = 0xABCDEF; fade->m_Scene.m_FadeOutColor = 0x123456;
    DrawProbe draw;
    SysInterface().FrameTime.secs = 0; EXPECT_FALSE(fade->DrawBufferViewUpdate(&draw, nullptr));
    EXPECT_EQ(draw.Color, 0xFFABCDEFu);
    SysInterface().FrameTime.secs = 1024; fade->DrawBufferViewUpdate(&draw, nullptr);
    EXPECT_EQ(draw.Color, 0x7FABCDEFu);
    SysInterface().FrameTime.secs = 3072; fade->DrawBufferViewUpdate(&draw, nullptr);
    EXPECT_EQ(draw.Color, 0x80123456u);
    SysInterface().FrameTime.secs = 4096; fade->DrawBufferViewUpdate(&draw, nullptr);
    EXPECT_EQ(draw.Color, 0x00123456u);
    SysInterface().FrameTime.secs = 5120; fade->DrawBufferViewUpdate(&draw, nullptr);
    EXPECT_EQ(draw.Draws, 4); EXPECT_EQ(fade->m_Scene.m_KeyCount, 0u);
}
