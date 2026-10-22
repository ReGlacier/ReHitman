#include <Tests/EngineFixture.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZLIGHT.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Render/Draw/ZRenderDrawD3D.h>
#include <Glacier/Render/Entry/ZRenderEntryCameraD3D.h>
#include <Glacier/Render/Entry/ZRenderEntryLightD3D.h>
#include <Glacier/Render/Entry/ZRenderEntryLists.h>
#include <Glacier/Render/Entry/SRenderEntryInstance.h>
#include <Glacier/Render/Entry/SRenderEntryNotifyInfo.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Material/ZRenderMaterialInstance.h>
#include <Glacier/Render/Object/ZRenderObject.h>
#include <Glacier/Render/Object/ZRenderObjectInstance.h>
#include <Glacier/Render/Prim/ELightType.h>
#include <Glacier/Render/Prim/SPrimLightSpotSquare.h>
#include <Glacier/Render/View/ZRenderView.h>
#include <Glacier/Render/ZRenderWintelD3D.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>
#include <Glacier/Render/ZViewSpace.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

namespace
{
    using namespace Glacier;

    struct SetupPacket
    {
        uint32_t Shadow;
        const SPrimLight* Light;
        ZVector3 Direction;
        ZVector3 Range;
        ZMatrix WorldToLight;
        ZMat4x4 Projection;
    };
    static_assert(sizeof(SetupPacket) == 0x90);

    class PreviewLightRender final : public ZRenderWintelD3D
    {
    public:
        PreviewLightRender() : ZRenderWintelD3D(0, nullptr) {}
        float PixelAspectXY() override { return 1.0f; }
    };

    class PreviewLightEntry final : public ZRenderEntryLightD3D
    {
    public:
        PreviewLightEntry() : ZRenderEntryLightD3D({nullptr, nullptr, 0}) {}
        const ZPrimHandle& GetPrimLight() const override { ++Queries; return ResolvedPrim; }
        ZPrimHandle ResolvedPrim{};
        mutable int Queries = 0;
    };

    class PreviewLightMaterial final : public ZRenderMaterialInstance
    {
    public:
        PreviewLightMaterial() : ZRenderMaterialInstance("light entry test", nullptr, nullptr, 0) {}
        void Begin(ZRenderContext*) override {}
        void Draw(ZRenderObjectInstance**, uint32_t, ZRenderContext*) override {}
        void End() override {}
        ZRenderObject* CreateRenderObject(const ZPrimHandle&) override { return nullptr; }
        void FreeRenderObject(ZRenderObject*) override {}
    };
    class PreviewLightObject final : public ZRenderObject
    {
    public:
        explicit PreviewLightObject(ZRenderMaterialInstance* material) : ZRenderObject(ZPrimHandle{0}, material) {}
        ZRenderObjectInstance* CreateInstance(ZBaseGeom*) override { return nullptr; }
    };
    class PreviewLightInstance final : public ZRenderObjectInstance
    {
    public:
        explicit PreviewLightInstance(ZRenderObject* object) : ZRenderObjectInstance(object, nullptr) {}
        void Draw(ZRenderContext*) override {}
    };

    class PreviewReceiverEntry final : public ZRenderEntryGeom
    {
    public:
        PreviewReceiverEntry() : ZRenderEntryGeom({nullptr, nullptr, 0}) {}
        void CalcLODMask(SRenderEntryNotifyInfo* info) override
        {
            info->lLODMask = 1;
            LastLodScale = info->fLODScale;
        }
        void Notify(const SRenderEntryNotifyInfo*) override { m_lLODLevelsWanted = 1; ++Notifications; }
        // Observe the actual collection calls, not just the following two draw commands.
        void GetAttachedBaseGeoms(ZStackArray<1024, ZAttachedBaseGeom>*) override
        {
            ++Collections;
            InnerRoomAtCollection = Space->m_vPositionInnerRoom;
        }
        ZViewSpace* Space = nullptr;
        int Collections = 0;
        int Notifications = 0;
        float LastLodScale = 0;
        ZVector3 InnerRoomAtCollection{};
    };

    class InventoryPreviewLightEntryTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousShared = ZSharedResourcesD3D::g_pInstance;
            PreviousDevice = g_pd3dDevice;
            PreviousPrim = g_apPrimHandleToPointerTable[PrimId];
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            g_pd3dDevice = nullptr;
            ZSharedResourcesD3D::g_pInstance = nullptr;
            Render = ZUniMemory::New<PreviewLightRender>();
            SysInterface().WindowFirst = Render;
            Render->SetSize(800, 600);
            Draw = ZSharedResourcesD3D::g_pInstance->m_pRenderDrawShared;
            ZSharedResourcesD3D::g_pInstance->m_lShaderQuality = 2;
            SysInterface().m_lShadowDetail = 0;
            View = ZUniMemory::New<ZRenderView>(Render, Draw, 0u, 666u);
            Space = ZUniMemory::New<ZViewSpace>();
            Room = MakeGeom<ZROOM>("light test room");
            Camera = MakeGeom<ZCAMERA>("light test camera");
            LightGeom = MakeGeom<ZLIGHT>("light test light");
            Receiver = MakeGeom<ZSTDOBJ>("light test receiver");
            ASSERT_NE(Room, nullptr);
            ASSERT_NE(Camera, nullptr);
            ASSERT_NE(LightGeom, nullptr);
            ASSERT_NE(Receiver, nullptr);
            Room->m_pEnvironment = nullptr;
            Space->m_bExitsEnabled = false;
            Space->m_pTopNode = Room;
            Space->m_vPosition = ZVector3(10, 20, 30);
            Space->m_vPositionInnerRoom = ZVector3(40, 50, 60);
            for (uint32_t i = 0; i < 12; ++i)
            {
                const float plane[4] = {0, 0, 1, 100};
                Space->SetClipPlane(i, plane);
                Space->SetClipPlaneEnabled(i, true);
            }
            Camera->CameraCon = 0;
            Camera->FOV = 1.5707964f;
            Camera->FOVFirstPerson = Camera->FOV;
            Camera->Pers = 0.5f;
            Camera->Near = 5;
            Camera->Far = 1000;
            Camera->m_viewport = ZVector4(0, 0, 1, 1);
            Camera->m_fViewAspect = 1;
            Camera->SetCam6ClipPlanes(Camera->FOV, Camera->Near, Camera->Far, 800, 600, 1.0f);
            CameraEntry = ZUniMemory::New<ZRenderEntryCameraD3D>(
                ZRenderEntryGeomCreateInfo{nullptr, Camera->BaseGeom(), 0});
            mreset(CameraEntry->m_ObjectToWorldMatrix.m0);
            CameraEntry->m_ObjectToWorldMatrix.p0 = ZVector3(0, 0, 0);
            CameraEntry->m_fLODScale = 0.375f;
            CameraEntry->m_matProjection._11 = 123.0f;
            Light = ZUniMemory::New<PreviewLightEntry>();
            Light->m_hPrimLight = ZPrimHandle{0};
            Light->m_pBaseGeom = LightGeom->BaseGeom();
            mreset(Light->m_ObjectToWorldMatrix.m0);
            Light->m_ObjectToWorldMatrix.p0 = ZVector3(0, 0, 100);
            Primitive.lType = 12;
            Primitive.lLightType = LTENVIRONMENT;
            Primitive.lLightControl = 2;
            Primitive.fFallOff = std::numeric_limits<float>::quiet_NaN();
            Primitive.fAspect = std::numeric_limits<float>::quiet_NaN();
            g_apPrimHandleToPointerTable[PrimId] = &Primitive;
            Light->ResolvedPrim = ZPrimHandle{PrimId};
            // The real collector/lookup remains in use; only asset LOD and GPU objects are probes.
            RoomEntry = ZUniMemory::New<ZRenderEntryGeom>(ZRenderEntryGeomCreateInfo{nullptr, nullptr, 0});
            RoomEntry->m_pBaseGeom = Room->BaseGeom();
            Room->BaseGeom()->m_lDrawId = 1;
            Draw->m_apRenderEntryLookup[1] = RoomEntry;
            ReceiverEntry = ZUniMemory::New<PreviewReceiverEntry>();
            ReceiverEntry->m_pBaseGeom = Receiver->BaseGeom();
            ReceiverEntry->Space = Space;
            ReceiverEntry->m_lControl |= ZRenderEntry::RE_HASBONES;
            ReceiverEntry->m_lGeomListsControl = 1u << ZRenderEntryLists::LT_DRAWUPDATE;
            Receiver->BaseGeom()->m_lDrawId = 2;
            Draw->m_apRenderEntryLookup[2] = ReceiverEntry;
            Material = ZUniMemory::New<PreviewLightMaterial>();
            Object = ZUniMemory::New<PreviewLightObject>(Material);
            for (int i = 0; i < 2; ++i)
            {
                Objects[i] = ZUniMemory::New<PreviewLightInstance>(Object);
                Instances[i].pRenderObjectInstance = Objects[i];
                Instances[i].lBoneIndexMask = 1;
                Instances[i].lLODMask = 1;
                Instances[i].lSortValue = (1u << 2) | (1u << 5);
                Instances[i].lDrawDestination = i == 0 ? 1 : 4;
                ReceiverEntry->m_RenderEntryInstanceTable[i] = &Instances[i];
            }
            ReceiverEntry->m_pRenderEntryInstances = ReceiverEntry->m_RenderEntryInstanceTable;
            ReceiverEntry->m_lNumRenderEntryInstances = 2;
            ResetCommands();
        }

        void TearDown() override
        {
            if (Space) Space->m_RoomGeomVolumes.Reset();
            if (ReceiverEntry) ReceiverEntry->m_lNumRenderEntryInstances = 0;
            if (Room) Room->BaseGeom()->m_lDrawId = 0;
            if (Receiver) Receiver->BaseGeom()->m_lDrawId = 0;
            if (Draw)
            {
                Draw->m_apRenderEntryLookup[1] = nullptr;
                Draw->m_apRenderEntryLookup[2] = nullptr;
            }
            ZUniMemory::Delete(ReceiverEntry);
            ZUniMemory::Delete(RoomEntry);
            ZUniMemory::Delete(Light);
            ZUniMemory::Delete(CameraEntry);
            for (auto* instance : Objects) ZUniMemory::Delete(instance);
            ZUniMemory::Delete(Object);
            ZUniMemory::Delete(Material);
            while (NumGeoms)
            {
                auto* geom = Geoms[--NumGeoms];
                geom->BaseGeom()->m_pParent = nullptr;
                if (geom->IsDerivedFrom<ZGROUP>())
                {
                    auto* group = static_cast<ZGROUP*>(geom);
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
                geom->Delete();
            }
            ZUniMemory::Delete(Space);
            ZUniMemory::Delete(View);
            ZUniMemory::Delete(Render);
            ZUniMemory::Delete(ZSharedResourcesD3D::g_pInstance);
            ZSharedResourcesD3D::g_pInstance = PreviousShared;
            g_apPrimHandleToPointerTable[PrimId] = PreviousPrim;
            EngineFixture::TearDown();
            g_pd3dDevice = PreviousDevice;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = EngineData().m_pGeomBuffer->AllocGeom(name, T::m_TypeId, nullptr);
            if (!base) return nullptr;
            auto* geom = static_cast<T*>(base->GetGeom());
            mreset(base->m_mMat);
            base->m_vPos = ZVector3(0, 0, 0);
            Geoms[NumGeoms++] = geom;
            return geom;
        }
        void AddReceiver()
        {
            Receiver->BaseGeom()->m_pParent = Room->BaseGeom();
            Receiver->BaseGeom()->SetPrev(nullptr);
            Receiver->BaseGeom()->SetNext(nullptr);
            Room->m_pGroupFirst = Room->m_pGroupLast = Receiver->BaseGeom();
            Room->m_NrAttachGeom = 1;
        }
        void ResetCommands()
        {
            Commands = {};
            Commands.m_Buffer = reinterpret_cast<char*>(CommandStorage);
            Commands.m_pCurrent = Commands.m_Buffer;
            Commands.m_pBufferEnd = Commands.m_Buffer + sizeof(CommandStorage);
        }
        void Emit()
        {
            ZRenderEntryLists lists;
            Light->GetVisible(&Commands, CameraEntry, Space, View, &lists);
            ListedReceivers = lists.GetList(ZRenderEntryLists::LT_DRAWUPDATE)->Count();
        }
        std::vector<const ZCmdList::ZCmd*> Packets() const
        {
            std::vector<const ZCmdList::ZCmd*> result;
            for (auto* packet = reinterpret_cast<const ZCmdList::ZCmd*>(Commands.m_Buffer);
                reinterpret_cast<const char*>(packet) < Commands.m_pCurrent; packet = packet->Next())
                result.push_back(packet);
            return result;
        }
        const ZCmdList::ZCmd* Packet(ZCmdList::CMD type) const
        {
            for (const auto* packet : Packets()) if (packet->m_lType == type) return packet;
            return nullptr;
        }
        template <typename T> const T& Payload(const ZCmdList::ZCmd* packet) const
        {
            return *reinterpret_cast<const T*>(packet + 1);
        }
        void UseLocalLight(ELightType type)
        {
            Primitive.lLightType = type;
            Primitive.fNearRange = 19;
            Primitive.fFarRange = 200;
            Primitive.fFallOff = 0.5f;
            Primitive.fAspect = 4;
        }

        static constexpr uint32_t PrimId = 40000;
        static_assert(PrimId < sizeof(PrimHandleToPointerTable_t) / sizeof(void*));
        SPrimLightSpotSquare Primitive{};
        ZCmdList Commands{};
        alignas(16) unsigned char CommandStorage[32768]{};
        PreviewLightRender* Render = nullptr;
        ZRenderDrawD3D* Draw = nullptr;
        ZRenderView* View = nullptr;
        ZViewSpace* Space = nullptr;
        ZROOM* Room = nullptr;
        ZCAMERA* Camera = nullptr;
        ZLIGHT* LightGeom = nullptr;
        ZSTDOBJ* Receiver = nullptr;
        ZRenderEntryCameraD3D* CameraEntry = nullptr;
        PreviewLightEntry* Light = nullptr;
        ZRenderEntryGeom* RoomEntry = nullptr;
        PreviewReceiverEntry* ReceiverEntry = nullptr;
        PreviewLightMaterial* Material = nullptr;
        PreviewLightObject* Object = nullptr;
        PreviewLightInstance* Objects[2]{};
        SRenderEntryInstance Instances[2]{};
        uint32_t ListedReceivers = 0;
        ZGEOM* Geoms[8]{};
        uint32_t NumGeoms = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZSharedResourcesD3D* PreviousShared = nullptr;
        ZDirect3DDevice* PreviousDevice = nullptr;
        void* PreviousPrim = nullptr;
    };
}

TEST_F(InventoryPreviewLightEntryTest, PtLightUsesControlAndVirtualPrimitiveResolver)
{
    EXPECT_EQ(Primitive.lType, 12);
    EXPECT_EQ(Light->m_hPrimLight.m_lHandleValue, 0u);
    Emit();
    const auto packets = Packets();
    ASSERT_EQ(packets.size(), 6u);
    const ZCmdList::CMD types[] = {ZCmdList::CMD_SCISSOR_SETUP, ZCmdList::CMD_LIGHT_SETUP,
        ZCmdList::CMD_LIGHT_CAST_SHADOWS, ZCmdList::CMD_OBJECT_DRAW,
        ZCmdList::CMD_SHADOW_RECEIVERS_START, ZCmdList::CMD_SCISSOR_SETUP};
    for (size_t i = 0; i < packets.size(); ++i) EXPECT_EQ(packets[i]->m_lType, types[i]);
    EXPECT_GE(Light->Queries, 2);
    EXPECT_EQ(packets[1]->m_lNrObjects, 36u);
    EXPECT_EQ(packets[2]->m_lNrObjects, 29u);
    EXPECT_EQ(packets[0]->m_lNrObjects, 5u);
    EXPECT_EQ(Payload<SetupPacket>(packets[1]).Light, &Primitive);
}

TEST_F(InventoryPreviewLightEntryTest, AdmissionRejectsForbidQualityControlAndMissingPrimitive)
{
    {
        ZRenderEntryLists lists;
        Light->GetVisible(&Commands, RoomEntry, Space, View, &lists);
        EXPECT_EQ(Commands.m_lNrCmds, 0u);
    }
    CameraEntry->m_lDrawConForbid = 2;
    Emit();
    EXPECT_EQ(Commands.m_lNrCmds, 0u);
    CameraEntry->m_lDrawConForbid = 0;
    ZSharedResourcesD3D::g_pInstance->m_lShaderQuality = 1;
    Emit();
    EXPECT_EQ(Commands.m_lNrCmds, 0u);
    ZSharedResourcesD3D::g_pInstance->m_lShaderQuality = 2;
    Primitive.lLightControl = 0;
    Emit();
    EXPECT_EQ(Commands.m_lNrCmds, 0u);
    Primitive.lLightControl = 2;
    g_apPrimHandleToPointerTable[PrimId] = nullptr;
    Emit();
    EXPECT_EQ(Commands.m_lNrCmds, 0u);
}

TEST_F(InventoryPreviewLightEntryTest, EnvironmentNeverReadsSpotTailAndDisablesScissor)
{
    Emit();
    const auto* packet = Packet(ZCmdList::CMD_LIGHT_SETUP);
    ASSERT_NE(packet, nullptr);
    const auto& setup = Payload<SetupPacket>(packet);
    EXPECT_FLOAT_EQ(setup.Range.x, 5);
    EXPECT_FLOAT_EQ(setup.Range.y, 100000);
    EXPECT_FLOAT_EQ(setup.Range.z, 0);
    EXPECT_FLOAT_EQ(setup.Direction.z, 1);
    EXPECT_NEAR(setup.Projection.data[0], 1, 0.00001f);
    for (float value : setup.Projection.data) EXPECT_TRUE(std::isfinite(value));
    const auto* scissor = Packet(ZCmdList::CMD_SCISSOR_SETUP);
    const auto* words = reinterpret_cast<const uint32_t*>(scissor + 1);
    for (int i = 0; i < 5; ++i) EXPECT_EQ(words[i], 0u);
}

TEST_F(InventoryPreviewLightEntryTest, DirectionalTransformPreservesRotationAndUsesCameraRelativeOrigin)
{
    Primitive.lLightType = LTDIRECTIONAL;
    CameraEntry->m_ObjectToWorldMatrix.p0 = ZVector3(7, 11, 13);
    mrotaxis(Light->m_ObjectToWorldMatrix.m0, 35, 0, 1, 0);
    const ZMatrix original = Light->m_ObjectToWorldMatrix;
    Emit();
    ASSERT_NE(Packet(ZCmdList::CMD_LIGHT_SETUP), nullptr);
    EXPECT_EQ(std::memcmp(&original, &Light->m_ObjectToWorldMatrix, sizeof(original)), 0);
    const auto& setup = Payload<SetupPacket>(Packet(ZCmdList::CMD_LIGHT_SETUP));
    const ZVector3 direction = original.m0.ZAxis();
    EXPECT_FLOAT_EQ(setup.Direction.x, direction.x);
    EXPECT_FLOAT_EQ(setup.Direction.z, direction.z);
    ZVector3 origin;
    vaddscalar(origin.Get(), CameraEntry->m_ObjectToWorldMatrix.p0.Get(), direction.Get(), -50000);
    vmtmul(origin.Get(), original.m0.Get());
    EXPECT_NEAR(setup.WorldToLight.p0.x, -origin.x, 0.01f);
    EXPECT_NEAR(setup.WorldToLight.p0.y, -origin.y, 0.01f);
    EXPECT_NEAR(setup.WorldToLight.p0.z, -origin.z, 0.01f);
}

TEST_F(InventoryPreviewLightEntryTest, ShadowDetailRequiresLightCastFlag)
{
    SysInterface().m_lShadowDetail = 2;
    LightGeom->BaseGeom()->m_lControl &= ~0x10000u;
    Emit();
    ASSERT_NE(Packet(ZCmdList::CMD_LIGHT_SETUP), nullptr);
    EXPECT_EQ(Payload<SetupPacket>(Packet(ZCmdList::CMD_LIGHT_SETUP)).Shadow, 0u);
    EXPECT_EQ(Packet(ZCmdList::CMD_DROP_SHADOW_SETUP), nullptr);
    EXPECT_EQ(Packet(ZCmdList::CMD_SHADOW_CASTERS_START_2), nullptr);
}

TEST_F(InventoryPreviewLightEntryTest, ShadowAndReceiverCollectionsUseCallerListsAndDifferentTransparency)
{
    AddReceiver();
    SysInterface().m_lShadowDetail = 2;
    LightGeom->BaseGeom()->m_lControl |= 0x10000u;
    Emit();
    EXPECT_EQ(ReceiverEntry->Collections, 2);
    EXPECT_EQ(ListedReceivers, 1u);
    EXPECT_FLOAT_EQ(ReceiverEntry->LastLodScale, CameraEntry->m_fLODScale);
    EXPECT_FLOAT_EQ(ReceiverEntry->InnerRoomAtCollection.x, 10);
    EXPECT_FLOAT_EQ(ReceiverEntry->InnerRoomAtCollection.y, 20);
    EXPECT_FLOAT_EQ(ReceiverEntry->InnerRoomAtCollection.z, 30);
    const auto packets = Packets();
    ASSERT_EQ(packets.size(), 9u);
    EXPECT_EQ(packets[3]->m_lType, ZCmdList::CMD_DROP_SHADOW_SETUP);
    EXPECT_EQ(packets[3]->m_pRenderView, nullptr);
    EXPECT_EQ(packets[3]->m_lNrObjects, 2u);
    EXPECT_EQ(Payload<const SPrimLight*>(packets[3]), &Primitive);
    EXPECT_EQ(reinterpret_cast<const uint32_t*>(packets[3] + 1)[1], 0u);
    EXPECT_EQ(packets[4]->m_lLayer, 2u);
    ASSERT_EQ(packets[4]->m_lNrObjects, 1u);
    EXPECT_EQ(Payload<ZRenderObjectInstance*>(packets[4]), Objects[0]);
    EXPECT_EQ(packets[5]->m_lType, ZCmdList::CMD_SHADOW_CASTERS_START_2);
    EXPECT_EQ(packets[6]->m_lLayer, 5u);
    EXPECT_EQ(packets[6]->m_lNrObjects, 2u);
    const auto& setup = Payload<SetupPacket>(packets[1]);
    EXPECT_EQ(setup.Shadow, 1u);
    EXPECT_EQ(std::memcmp(&setup.WorldToLight, packets[2] + 1, sizeof(ZMatrix)), 0);
    EXPECT_EQ(std::memcmp(&setup.Projection,
        reinterpret_cast<const char*>(packets[2] + 1) + sizeof(ZMatrix), sizeof(ZMat4x4)), 0);
}

TEST_F(InventoryPreviewLightEntryTest, NoShadowUsesOneReceiverCollectionAndResetsOnlyPositions)
{
    AddReceiver();
    Emit();
    EXPECT_EQ(ReceiverEntry->Collections, 1);
    EXPECT_EQ(ListedReceivers, 1u);
    EXPECT_FLOAT_EQ(Space->m_vPosition.x, 10);
    EXPECT_FLOAT_EQ(Space->m_vPositionInnerRoom.x, 40);
    for (bool enabled : Space->m_bClipPlanesEnabled) EXPECT_FALSE(enabled);
    const auto packets = Packets();
    ASSERT_FALSE(packets.empty());
    const auto* words = reinterpret_cast<const uint32_t*>(packets.back() + 1);
    for (int i = 0; i < 5; ++i) EXPECT_EQ(words[i], 0u);
}

TEST_F(InventoryPreviewLightEntryTest, ShadowExitRetainsPcSelectiveCameraMask)
{
    SysInterface().m_lShadowDetail = 1;
    LightGeom->BaseGeom()->m_lControl |= 0x10000u;
    for (uint32_t i = 0; i < 6; ++i)
    {
        const float plane[4] = {0, 0, 1, i == 0 ? 0.0f : -2.0f};
        Space->SetClipPlane(i, plane);
    }
    Emit();
    EXPECT_FALSE(Space->m_bClipPlanesEnabled[0]);
    for (int i = 1; i < 6; ++i) EXPECT_TRUE(Space->m_bClipPlanesEnabled[i]);
    for (int i = 6; i < 12; ++i) EXPECT_FALSE(Space->m_bClipPlanesEnabled[i]);
}

TEST_F(InventoryPreviewLightEntryTest, OmniBehindCameraRejectsBeforeChangingViewSpace)
{
    UseLocalLight(LTOMNI);
    Light->m_ObjectToWorldMatrix.p0 = ZVector3(0, 0, -201);
    Emit();
    EXPECT_EQ(Commands.m_lNrCmds, 0u);
    EXPECT_FLOAT_EQ(Space->m_vPosition.x, 10);
    EXPECT_FLOAT_EQ(Space->m_vPositionInnerRoom.x, 40);
    for (bool enabled : Space->m_bClipPlanesEnabled) EXPECT_TRUE(enabled);
}

TEST_F(InventoryPreviewLightEntryTest, OmniScissorUsesSphereTangentsViewportOriginAndRenderHeight)
{
    UseLocalLight(LTOMNI);
    Primitive.fFarRange = 10;
    View->m_lViewPort[0] = 100;
    View->m_lViewPort[1] = 50;
    View->m_lViewPort[2] = 700;
    View->m_lViewPort[3] = 350;
    Emit();
    const auto* packet = Packet(ZCmdList::CMD_SCISSOR_SETUP);
    ASSERT_NE(packet, nullptr);
    const auto* bounds = reinterpret_cast<const float*>(packet + 1);
    const float tangent = 10.0f / std::sqrt(100.0f * 100.0f - 10.0f * 10.0f);
    EXPECT_NEAR(bounds[0], 400 - 300 * tangent, 0.001f);
    EXPECT_NEAR(bounds[1], 400 + 300 * tangent, 0.001f);
    EXPECT_NEAR(bounds[2], 400 + 300 * tangent, 0.001f);
    EXPECT_NEAR(bounds[3], 400 - 300 * tangent, 0.001f);
    EXPECT_EQ(reinterpret_cast<const uint32_t*>(packet + 1)[4], 1u);
}

TEST_F(InventoryPreviewLightEntryTest, SpotProjectionUsesNearFiveAndIgnoresInventedCameraPlaneRejection)
{
    UseLocalLight(LTSPOT);
    const float rejectEverything[4] = {0, 0, 1, -10000};
    Space->SetClipPlane(0, rejectEverything);
    Emit();
    const auto* packet = Packet(ZCmdList::CMD_LIGHT_SETUP);
    ASSERT_NE(packet, nullptr);
    const auto& setup = Payload<SetupPacket>(packet);
    EXPECT_NEAR(setup.Projection.data[0], 1.0f / std::tan(0.5f), 0.00001f);
    EXPECT_NEAR(setup.Projection.data[10], 200.0f / 195.0f, 0.00001f);
    EXPECT_NEAR(setup.Projection.data[14], -1000.0f / 195.0f, 0.00001f);
    EXPECT_FLOAT_EQ(setup.Range.x, 5);
    EXPECT_FLOAT_EQ(setup.Range.y, 200);
    for (bool enabled : Space->m_bClipPlanesEnabled) EXPECT_FALSE(enabled);
}

TEST_F(InventoryPreviewLightEntryTest, CameraInsideSpotVolumeDisablesScissor)
{
    UseLocalLight(LTSPOT);
    Light->m_ObjectToWorldMatrix.p0 = ZVector3(0, 0, -20);
    Emit();
    const auto* packet = Packet(ZCmdList::CMD_SCISSOR_SETUP);
    ASSERT_NE(packet, nullptr);
    const auto* words = reinterpret_cast<const uint32_t*>(packet + 1);
    for (int i = 0; i < 5; ++i) EXPECT_EQ(words[i], 0u);
}

TEST_F(InventoryPreviewLightEntryTest, OmniInstallsSixOutwardBoxPlanesInPcAxisOrder)
{
    UseLocalLight(LTOMNI);
    Emit();
    ASSERT_NE(Packet(ZCmdList::CMD_LIGHT_SETUP), nullptr);
    const float expected[6][4] = {
        {1, 0, 0, -200}, {0, 1, 0, -200}, {0, 0, 1, -300},
        {-1, 0, 0, -200}, {0, -1, 0, -200}, {0, 0, -1, -100}};
    for (int i = 0; i < 6; ++i)
        for (int j = 0; j < 4; ++j)
            EXPECT_FLOAT_EQ(Space->m_ClipPlanes[(i + 6) * 4 + j], expected[i][j]);
}

TEST_F(InventoryPreviewLightEntryTest, SquareSpotUsesAspectSpecificProjectionAndFivePyramidPlanes)
{
    UseLocalLight(LTSPOTSQUARE);
    Emit();
    const auto* packet = Packet(ZCmdList::CMD_LIGHT_SETUP);
    ASSERT_NE(packet, nullptr);
    const auto& setup = Payload<SetupPacket>(packet);
    EXPECT_NEAR(setup.Projection.data[0], 1.0f / (2.0f * std::tan(0.5f)), 0.00001f);
    EXPECT_NEAR(setup.Projection.data[5], 2.0f / std::tan(0.5f), 0.00001f);
    const float* left = &Space->m_ClipPlanes[6 * 4];
    const float* top = &Space->m_ClipPlanes[7 * 4];
    EXPECT_NEAR(std::fabs(left[2] / left[0]), 2.0f * std::tan(0.5f), 0.00001f);
    EXPECT_NEAR(std::fabs(top[2] / top[1]), 0.5f * std::tan(0.5f), 0.00001f);
    EXPECT_FLOAT_EQ(Space->m_ClipPlanes[10 * 4 + 2], 1);
    EXPECT_FLOAT_EQ(Space->m_ClipPlanes[10 * 4 + 3], -300);
    for (int i = 6; i < 11; ++i)
    {
        const float* plane = &Space->m_ClipPlanes[i * 4];
        EXPECT_NEAR(std::sqrt(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]), 1, 0.00001f);
        EXPECT_TRUE(std::isfinite(plane[3]));
    }
}
