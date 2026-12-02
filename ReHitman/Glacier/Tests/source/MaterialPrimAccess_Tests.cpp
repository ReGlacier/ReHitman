#include <Tests/EngineFixture.h>

#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Render/Decal/ZDecalMarkController.h>
#include <Glacier/Render/Prim/SPrimObjectHeader.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Material/ZRenderMaterialBuffer.h>
#include <Glacier/Render/Material/ZRenderMaterialInstance.h>
#include <Glacier/Render/Material/ZRenderMaterialSubClassesD3D.h>
#include <Glacier/Render/Prim/EPrimType.h>
#include <Glacier/Render/Prim/ZPrimAccessOldMeshD3D.h>
#include <Glacier/Render/Prim/ZPrimAccessStandardMeshD3D.h>
#include <Glacier/Render/Prim/ZPrimAccessStandardWeightedMeshD3D.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZUniMemory.h>

#include <cstddef>
#include <cmath>
#include <type_traits>

namespace
{
    using namespace Glacier;

    // Its constructor requires a D3D device. Still guard against accidentally
    // inheriting OldMesh's non-null factory without constructing a GPU resource.
    static_assert(std::is_same_v<
        decltype(&ZRenderMaterialSubClassOldMeshWeightedD3D::CreatePrimAccess),
        ZPrimAccess* (ZRenderMaterialSubClassOldMeshWeightedD3D::*)(const ZPrimHandle&)>);

    class ScopedPrimAccess
    {
    public:
        explicit ScopedPrimAccess(ZPrimAccess* access) : Access(access) {}
        ~ScopedPrimAccess()
        {
            if (Access) Access->Destroy();
        }

        ScopedPrimAccess(const ScopedPrimAccess&) = delete;
        ScopedPrimAccess& operator=(const ScopedPrimAccess&) = delete;

        ZPrimAccess* Access;
    };

    class CollisionMaterialInstance final : public ZRenderMaterialInstance
    {
    public:
        explicit CollisionMaterialInstance(ZRenderMaterialSubClass* material)
            : ZRenderMaterialInstance("collision test", material, nullptr, 37u)
        {
        }

        void Begin(ZRenderContext*) override {}
        void Draw(ZRenderObjectInstance**, uint32_t, ZRenderContext*) override {}
        void End() override {}
        ZRenderObject* CreateRenderObject(const ZPrimHandle&) override { return nullptr; }
        void FreeRenderObject(ZRenderObject*) override {}
    };

    class CollisionMaterialBuffer final : public ZRenderMaterialBuffer
    {
    public:
        ZRenderMaterialInstance* GetMaterialInstance(uint32_t id) override
        {
            ++Lookups;
            LastMaterialId = id;
            return Material && id == Material->m_lMaterialId ? Material : nullptr;
        }

        uint32_t CreateMaterialInstanceSprite(uint32_t, uint32_t, uint32_t) override { return 0; }
        uint32_t GetTextureFromMaterial(uint32_t, const char*) override { return 0; }
        uint32_t GetAllTexturesFromMaterial(uint32_t, uint32_t*, uint32_t) override { return 0; }
        uint32_t GetTextureAnimData(uint32_t) override { return 0; }

        ZRenderMaterialInstance* Material = nullptr;
        uint32_t Lookups = 0;
        uint32_t LastMaterialId = 0;
    };

    template <typename TMaterial, typename TAccess, typename TVertex, uint16_t SubType>
    struct MaterialFamily
    {
        using Material = TMaterial;
        using Access = TAccess;
        using Vertex = TVertex;
        static constexpr uint16_t ObjectSubType = SubType;
    };

    using MaterialFamilies = testing::Types<
        MaterialFamily<ZRenderMaterialSubClassOldMeshD3D,
            ZPrimAccessOldMeshD3D, SVertexWintel, 1>,
        MaterialFamily<ZRenderMaterialSubClassOldMeshRigidD3D,
            ZPrimAccessOldMeshD3D, SVertexWintel, 2>,
        MaterialFamily<ZRenderMaterialSubClassStandardMeshD3D,
            ZPrimAccessStandardMeshD3D, SVertexWintelDP3, 1>,
        MaterialFamily<ZRenderMaterialSubClassStandardMeshRigidD3D,
            ZPrimAccessStandardMeshD3D, SVertexWintelDP3, 2>,
        MaterialFamily<ZRenderMaterialSubClassStandardMeshWeightedD3D,
            ZPrimAccessStandardWeightedMeshD3D, SVertexW4WintelDP3, 3>>;

    template <typename TFamily>
    class MaterialPrimAccessTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousMaterialBuffer = ZRenderMaterialBuffer::g_pMaterialBufferInstance;
            PreviousRender = g_pRenderDll;
            PreviousGeomBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousGeomName = g_pGeomName;
            PreviousBaseGeom = g_pBaseGeom;
            for (uint32_t i = 0; i < 10; ++i)
                PreviousHandles[i] = g_apPrimHandleToPointerTable[i + 1];

            Tests::EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            Material = ZUniMemory::New<typename TFamily::Material>(
                "collision test", nullptr, static_cast<uint16_t>(EPrimType::PTMESH),
                TFamily::ObjectSubType, 0u);
            Instance = ZUniMemory::New<CollisionMaterialInstance>(Material);
            Buffer = ZUniMemory::New<CollisionMaterialBuffer>();
            Buffer->Material = Instance;
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Render->m_pPrimControl = ZUniMemory::New<ZPrimControlWintel>(false);
            g_pRenderDll = Render;

            Mesh.lType = EPrimType::PTMESH;
            Mesh.lSubType = static_cast<uint8_t>(TFamily::ObjectSubType);
            Mesh.lMaterialId = Instance->m_lMaterialId;
            Mesh.lColiBits = 0x20u;
            Mesh.lSubMeshTable = 2;
            SubMesh.lNumVertices = 6;
            SubMesh.lVertices = 4;
            SubMesh.lNumIndices = 8;
            SubMesh.lIndices = 5;
            // First triangle is outside the query; the second is near its center.
            Vertices[0].p = ZVector3(100.0f, 100.0f, 100.0f);
            Vertices[1].p = ZVector3(101.0f, 100.0f, 100.0f);
            Vertices[2].p = ZVector3(100.0f, 101.0f, 100.0f);
            Vertices[3].p = ZVector3(11.0f, 21.0f, 31.0f);
            Vertices[4].p = ZVector3(12.0f, 21.0f, 31.0f);
            Vertices[5].p = ZVector3(11.0f, 23.0f, 31.0f);
            g_apPrimHandleToPointerTable[1] = &Mesh;
            g_apPrimHandleToPointerTable[2] = SubMeshTable;
            g_apPrimHandleToPointerTable[3] = &SubMesh;
            g_apPrimHandleToPointerTable[4] = Vertices;
            g_apPrimHandleToPointerTable[5] = Indices;
            // GetPrimData checks for an installed buffer, but resolves through
            // the handle table. The DLL must not own this fixture's mesh memory.
            Render->m_pPrimBuffer = reinterpret_cast<char*>(&Mesh);
        }

        void TearDown() override
        {
            if (Receiver)
            {
                Receiver->~ZBaseGeom();
                Receiver = nullptr;
            }
            if (Render) Render->m_pPrimBuffer = nullptr;
            ZUniMemory::Delete(Render);
            ZUniMemory::Delete(Buffer);
            ZUniMemory::Delete(Instance);
            ZUniMemory::Delete(Material);
            g_pRenderDll = PreviousRender;
            ZRenderMaterialBuffer::g_pMaterialBufferInstance = PreviousMaterialBuffer;
            for (uint32_t i = 0; i < 10; ++i)
                g_apPrimHandleToPointerTable[i + 1] = PreviousHandles[i];
            Tests::EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousGeomBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousGeomName;
            g_pBaseGeom = PreviousBaseGeom;
        }

        void PrepareDecalReceiver(SPrimObjectHeader& header, uint32_t* objects)
        {
            header.lType = EPrimType::PTOBJECTHEADER;
            header.lNumObjects = 1;
            header.lObjectTable = 7;
            g_apPrimHandleToPointerTable[6] = &header;
            g_apPrimHandleToPointerTable[7] = objects;
            Mesh.lSubType = SPrimObject::SUBTYPE_STANDARD;
            Mesh.lColiBits = 6;
            // A decal template is independent of the receiver's filtered child list.
            TemplateMesh = Mesh;
            TemplateHeader.lType = EPrimType::PTOBJECTHEADER;
            TemplateHeader.lNumObjects = 1;
            TemplateHeader.lObjectTable = 9;
            g_apPrimHandleToPointerTable[8] = &TemplateHeader;
            g_apPrimHandleToPointerTable[9] = TemplateObjects;
            g_apPrimHandleToPointerTable[10] = &TemplateMesh;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 32768, 4096, 8192);
            Receiver = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            Receiver->m_lPrim = 6;
            // Only the second triangle intersects a radius-two mark at the origin.
            Vertices[3].p = ZVector3(-0.5f, -0.5f, 0.0f);
            Vertices[4].p = ZVector3(0.5f, -0.5f, 0.0f);
            Vertices[5].p = ZVector3(-0.5f, 0.5f, 0.0f);
        }

        void ExpectInitialAccess(ZPrimAccess* access, const ZPrimHandle& handle)
        {
            ASSERT_NE(access, nullptr);
            auto* concrete = dynamic_cast<typename TFamily::Access*>(access);
            ASSERT_NE(concrete, nullptr);
            EXPECT_EQ(access->m_hPrim.m_lHandleValue, handle.m_lHandleValue);
            EXPECT_EQ(access->m_lStatusFlags, 0u);
            EXPECT_EQ(concrete->m_pAllocatedVertices, nullptr);
            EXPECT_EQ(concrete->m_pAllocatedIndices, nullptr);
        }

        struct StripOutput
        {
            ZRawStrip Raw {};
            ZVector3 Vertices[6] {};
            uint32_t Canary = 0x12345678u;
        };
        static_assert(offsetof(StripOutput, Vertices) == sizeof(ZRawStrip));


        ZRenderMaterialSubClass* Material = nullptr;
        CollisionMaterialInstance* Instance = nullptr;
        CollisionMaterialBuffer* Buffer = nullptr;
        ZRenderBaseDll* Render = nullptr;
        ZBaseGeom* Receiver = nullptr;
        SPrimObjectHeader TemplateHeader {};
        SPrimMeshWeighted TemplateMesh {};
        uint32_t TemplateObjects[1] { 10 };
        SPrimMeshWeighted Mesh {};
        SPrimSubMesh SubMesh {};
        uint32_t SubMeshTable[1] { 3 };
        typename TFamily::Vertex Vertices[6] {};
        // One triangle-list strip, six indices, then the two triangles.
        uint16_t Indices[8] { 1, 6, 0, 1, 2, 3, 4, 5 };
        const ZPrimHandle Handle { 1u };
        const float Matrix[9] { 0, 0, 1, 0, 1, 0, -1, 0, 0 };
        const float Center[3] { 10, 20, 30 };
        const float Size[3] { 5, 5, 5 };

    private:
        ZRenderMaterialBuffer* PreviousMaterialBuffer = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        void* PreviousHandles[10] {};
        ZGeomBuffer* PreviousGeomBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousGeomName = nullptr;
        ZBaseGeom* PreviousBaseGeom = nullptr;
    };

    TYPED_TEST_SUITE(MaterialPrimAccessTest, MaterialFamilies);

    TYPED_TEST(MaterialPrimAccessTest, VirtualFactoryCreatesExpectedAccessAndPreservesHandleBits)
    {
        // The opaque pointer-tagged value must be copied, not dereferenced or masked.
        const ZPrimHandle handles[] { this->Handle, ZPrimHandle { 0x81234567u } };
        for (const auto& handle : handles)
        {
            ScopedPrimAccess access(this->Material->CreatePrimAccess(handle));
            ASSERT_NE(access.Access, nullptr);
            ASSERT_NO_FATAL_FAILURE(this->ExpectInitialAccess(access.Access, handle));
        }
        EXPECT_EQ(this->Buffer->Lookups, 0u);
    }

    TYPED_TEST(MaterialPrimAccessTest, CreateUsesPrimitiveMaterialAndReturnsIndependentOwnedAccesses)
    {
        ScopedPrimAccess first(ZPrimAccess::Create(this->Handle));
        ScopedPrimAccess second(ZPrimAccess::Create(this->Handle));
        ASSERT_NE(first.Access, nullptr);
        ASSERT_NE(second.Access, nullptr);
        EXPECT_NE(first.Access, second.Access);
        ASSERT_NO_FATAL_FAILURE(this->ExpectInitialAccess(first.Access, this->Handle));
        ASSERT_NO_FATAL_FAILURE(this->ExpectInitialAccess(second.Access, this->Handle));
        EXPECT_EQ(this->Buffer->Lookups, 2u);
        EXPECT_EQ(this->Buffer->LastMaterialId, this->Mesh.lMaterialId);
        first.Access->Lock(ZPrimAccess::LF_READONLY);
        EXPECT_EQ(first.Access->m_lStatusFlags, static_cast<uint32_t>(ZPrimAccess::SF_LOCKED));
        EXPECT_EQ(second.Access->m_lStatusFlags, 0u);
        first.Access->Unlock();
        EXPECT_EQ(first.Access->m_lStatusFlags, 0u);
        // Both scope owners dispatch Destroy through ZPrimAccess, not a concrete delete.
    }

    TYPED_TEST(MaterialPrimAccessTest, CreateReturnsNullWhenPrimitiveMaterialIsMissing)
    {
        this->Buffer->Material = nullptr;
        ScopedPrimAccess access(ZPrimAccess::Create(this->Handle));
        EXPECT_EQ(access.Access, nullptr);
        EXPECT_EQ(this->Buffer->Lookups, 1u);
        EXPECT_EQ(this->Buffer->LastMaterialId, this->Mesh.lMaterialId);
    }

    TYPED_TEST(MaterialPrimAccessTest, DecalCreatesEditableMeshFromObjectHeaderChild)
    {
        SPrimObjectHeader header {};
        uint32_t objects[] { 1 };
        this->PrepareDecalReceiver(header, objects);
        const float position[3] {};
        const float direction[3] { 0, 0, 1 };
        const float textureSize[4] {};
        ZDecalMarkController controller;
        ScopedPrimAccess result(controller.CreateDecal(this->Receiver, 8, position, direction,
            2.0f, 0.0f, textureSize));
        ASSERT_NE(result.Access, nullptr);
        auto* mesh = dynamic_cast<ZPrimAccessMesh*>(result.Access);
        ASSERT_NE(mesh, nullptr);
        EXPECT_TRUE(mesh->IsEditable());
        EXPECT_EQ(mesh->GetNumTriangles(), 1u);
        EXPECT_EQ(mesh->GetNumVertices(), 3u);
        mesh->Lock(ZPrimAccess::LF_READONLY);
        float positions[9] {};
        mesh->GetPositions(0, 3, positions);
        for (uint32_t vertex = 0; vertex < 3; ++vertex)
        {
            EXPECT_FLOAT_EQ(positions[3 * vertex], this->Vertices[vertex + 3].p.x);
            EXPECT_FLOAT_EQ(positions[3 * vertex + 1], this->Vertices[vertex + 3].p.y);
            EXPECT_FLOAT_EQ(positions[3 * vertex + 2], 0.0f);
        }
        mesh->Unlock();
        EXPECT_EQ(this->Mesh.lProperties & SPrimObject::PROPERTY_ISEDITABLE, 0u);
        EXPECT_EQ(this->Receiver->m_lPrim, 6u);
        EXPECT_EQ(this->TemplateHeader.lNumObjects, 1u);
        EXPECT_EQ(this->TemplateObjects[0], 10u);
        EXPECT_EQ(this->TemplateMesh.lProperties & SPrimObject::PROPERTY_ISEDITABLE, 0u);
    }

    TYPED_TEST(MaterialPrimAccessTest, DecalUVUsesPCSquareOrientationAndAllFourTextureExtras)
    {
        SPrimObjectHeader header {};
        uint32_t objects[] { 1 };
        this->PrepareDecalReceiver(header, objects);
        const float position[3] {};
        const float direction[3] { 0, 0, 1 };
        const float textureSize[4] { 0.25f, 0.5f, 0.75f, 1.0f };
        // PC 0x431970 transforms the reference up as a direction, not a point.
        this->Receiver->m_vPos = ZVector3(1.0f, 0.0f, 0.0f);
        ZDecalMarkController controller;
        ScopedPrimAccess result(controller.CreateDecal(this->Receiver, 8, position, direction,
            2.0f, 0.0f, textureSize));
        ASSERT_NE(result.Access, nullptr);
        auto* mesh = dynamic_cast<ZPrimAccessMesh*>(result.Access);
        ASSERT_NE(mesh, nullptr);
        ASSERT_EQ(mesh->GetNumVertices(), 3u);
        mesh->Lock(ZPrimAccess::LF_READONLY);
        float uv[6] {};
        float normals[9] {};
        uint32_t colors[3] {};
        mesh->GetTexCoords(0, 3, uv);
        mesh->GetNormals(0, 3, normals);
        mesh->GetColors(0, 3, colors);
        mesh->Unlock();
        // PC quad corners map to (1+e1,-e0), (1+e1,1+e2),
        // (-e3,1+e2), (-e3,-e0), not independently scaled local X/Y.
        const float expected[6] { 0.5625f, 1.0f, -0.0625f, 1.0f, 0.5625f, 0.5f };
        for (uint32_t i = 0; i < 6; ++i)
            EXPECT_NEAR(uv[i], expected[i], 0.00001f);
        for (uint32_t vertex = 0; vertex < 3; ++vertex)
        {
            EXPECT_EQ(colors[vertex], 0xFFFFFFFFu);
            EXPECT_NEAR(normals[3 * vertex], 0.0f, 0.01f);
            EXPECT_NEAR(normals[3 * vertex + 1], 0.0f, 0.01f);
            EXPECT_NEAR(normals[3 * vertex + 2], -1.0f, 0.01f);
        }
    }

    TYPED_TEST(MaterialPrimAccessTest, DecalUVRotatesInTheReceiverPlane)
    {
        SPrimObjectHeader header {};
        uint32_t objects[] { 1 };
        this->PrepareDecalReceiver(header, objects);
        const float position[3] {};
        const float direction[3] { 0, 0, 1 };
        const float textureSize[4] {};
        ZDecalMarkController controller;
        ScopedPrimAccess result(controller.CreateDecal(this->Receiver, 8, position, direction,
            2.0f, 90.0f, textureSize));
        ASSERT_NE(result.Access, nullptr);
        auto* mesh = dynamic_cast<ZPrimAccessMesh*>(result.Access);
        ASSERT_NE(mesh, nullptr);
        ASSERT_EQ(mesh->GetNumVertices(), 3u);
        mesh->Lock(ZPrimAccess::LF_READONLY);
        float uv[6] {};
        mesh->GetTexCoords(0, 3, uv);
        mesh->Unlock();
        const float expected[6] { 0.375f, 0.625f, 0.375f, 0.375f, 0.625f, 0.625f };
        for (uint32_t i = 0; i < 6; ++i)
            EXPECT_NEAR(uv[i], expected[i], 0.00001f);
    }

    TYPED_TEST(MaterialPrimAccessTest, DecalProjectsObliqueImpactOntoSlopedTriangleBeforeMappingUV)
    {
        SPrimObjectHeader header {};
        uint32_t objects[] { 1 };
        this->PrepareDecalReceiver(header, objects);
        this->Vertices[3].p.z = -0.5f;
        this->Vertices[4].p.z = 0.5f;
        this->Vertices[5].p.z = -0.5f;
        const float position[3] { 0, 0, 0.1f };
        const float direction[3] { 0, 0.6f, 0.8f };
        const float textureSize[4] {};
        ZDecalMarkController controller;
        ScopedPrimAccess result(controller.CreateDecal(this->Receiver, 8, position, direction,
            2.0f, 0.0f, textureSize));
        ASSERT_NE(result.Access, nullptr);
        auto* mesh = dynamic_cast<ZPrimAccessMesh*>(result.Access);
        ASSERT_NE(mesh, nullptr);
        ASSERT_EQ(mesh->GetNumVertices(), 3u);
        mesh->Lock(ZPrimAccess::LF_READONLY);
        float positions[9] {};
        float uv[6] {};
        float normals[9] {};
        mesh->GetPositions(0, 3, positions);
        mesh->GetTexCoords(0, 3, uv);
        mesh->GetNormals(0, 3, normals);
        mesh->Unlock();
        // z=x intersects (0,0,0.1)+t*(0,0.6,0.8) at (0,-0.075,0).
        // Native tangents after the +90-degree rotation are -Y and (X+Z)/sqrt(2).
        const float expectedUV[6] { 0.676776695f, 0.60625f,
            0.323223305f, 0.60625f, 0.676776695f, 0.35625f };
        for (uint32_t i = 0; i < 6; ++i)
            EXPECT_NEAR(uv[i], expectedUV[i], 0.00001f);
        for (uint32_t vertex = 0; vertex < 3; ++vertex)
        {
            for (uint32_t axis = 0; axis < 3; ++axis)
                EXPECT_FLOAT_EQ(positions[3 * vertex + axis], this->Vertices[vertex + 3].p[axis]);
            EXPECT_NEAR(normals[3 * vertex], 0.70710678f, 0.01f);
            EXPECT_NEAR(normals[3 * vertex + 1], 0.0f, 0.01f);
            EXPECT_NEAR(normals[3 * vertex + 2], -0.70710678f, 0.01f);
        }
    }

    TYPED_TEST(MaterialPrimAccessTest, DecalClipsToFaceAlignedSquareNotImpactDirectionBox)
    {
        SPrimObjectHeader header {};
        uint32_t objects[] { 1 };
        this->PrepareDecalReceiver(header, objects);
        this->Vertices[3].p = ZVector3(-4.0f, -4.0f, -4.0f);
        this->Vertices[4].p = ZVector3(4.0f, -4.0f, 4.0f);
        this->Vertices[5].p = ZVector3(-4.0f, 4.0f, -4.0f);
        const float position[3] {};
        const float direction[3] { 0, 0.6f, 0.8f };
        const float textureSize[4] {};
        ZDecalMarkController controller;
        ScopedPrimAccess result(controller.CreateDecal(this->Receiver, 8, position, direction,
            2.0f, 0.0f, textureSize));
        ASSERT_NE(result.Access, nullptr);
        auto* mesh = dynamic_cast<ZPrimAccessMesh*>(result.Access);
        ASSERT_NE(mesh, nullptr);
        ASSERT_EQ(mesh->GetNumTriangles(), 2u);
        const uint32_t count = mesh->GetNumVertices();
        ASSERT_LE(count, 96u);
        float positions[96 * 3] {};
        float uv[96 * 2] {};
        uint16_t indices[6] {};
        mesh->Lock(ZPrimAccess::LF_READONLY);
        mesh->GetPositions(0, count, positions);
        mesh->GetTexCoords(0, count, uv);
        mesh->GetTriangles(0, 2, indices);
        mesh->Unlock();
        for (uint32_t vertex = 0; vertex < count; ++vertex)
        {
            const float x = positions[3 * vertex];
            const float y = positions[3 * vertex + 1];
            EXPECT_NEAR(positions[3 * vertex + 2], x, 0.00001f);
            EXPECT_LE(std::fabs(x * 1.41421356f), 2.00001f);
            EXPECT_LE(std::fabs(y), 2.00001f);
            EXPECT_NEAR(uv[2 * vertex], 0.5f - x * 0.353553391f, 0.00001f);
            EXPECT_NEAR(uv[2 * vertex + 1], 0.5f - y * 0.25f, 0.00001f);
        }
        float area = 0.0f;
        for (uint32_t triangle = 0; triangle < 2; ++triangle)
        {
            for (uint32_t corner = 0; corner < 3; ++corner)
                ASSERT_LT(indices[3 * triangle + corner], count);
            const ZVector3 a(positions + 3 * indices[3 * triangle]);
            const ZVector3 b(positions + 3 * indices[3 * triangle + 1]);
            const ZVector3 c(positions + 3 * indices[3 * triangle + 2]);
            const ZVector3 ab = b - a;
            const ZVector3 ac = c - a;
            ZVector3 cross;
            vcross(cross.Get(), ab.Get(), ac.Get());
            area += std::sqrt(vdot(cross.Get(), cross.Get())) * 0.5f;
            // Native (c-a) cross (b-a) normal is (+X-Z)/sqrt(2).
            EXPECT_LT(cross.x, 0.0f);
            EXPECT_GT(cross.z, 0.0f);
        }
        // A line through the center bisects the native 4-by-4 square on z=x.
        EXPECT_NEAR(area, 8.0f, 0.0001f);
    }

    TYPED_TEST(MaterialPrimAccessTest, DecalModifyReplacesEveryPackedColorAcrossAllLinkedMeshes)
    {
        ScopedPrimAccess source(ZPrimAccess::Create(this->Handle));
        auto* sourceMesh = dynamic_cast<ZPrimAccessMesh*>(source.Access);
        ASSERT_NE(sourceMesh, nullptr);
        ScopedPrimAccess first(sourceMesh->CreateEditable(1, 3));
        ScopedPrimAccess second(sourceMesh->CreateEditable(3, 9));
        auto* firstMesh = dynamic_cast<ZPrimAccessMesh*>(first.Access);
        auto* secondMesh = dynamic_cast<ZPrimAccessMesh*>(second.Access);
        ASSERT_NE(firstMesh, nullptr);
        ASSERT_NE(secondMesh, nullptr);
        ZDecalMarkController::ZLink links[2] {};
        links[0].m_pPrimAccessMesh = firstMesh;
        links[0].m_pNext = &links[1];
        links[1].m_pPrimAccessMesh = secondMesh;
        ZDecalMarkController::ZDecalMark mark {};
        mark.m_pLinks = links;
        ZDecalMarkController controller;
        const float opacities[] { 1.0f, 0.5f, 0.25f, 0.0f, -1.0f };
        const uint32_t expected[] { 0x00FFFFFFu, 0x7FFFFFFFu, 0xBFFFFFFFu,
            0xFFFFFFFFu, 0xFFFFFFFFu };
        for (uint32_t sample = 0; sample < 5; ++sample)
        {
            SCOPED_TRACE(sample);
            for (auto& link : links)
            {
                uint32_t initial[9];
                for (uint32_t vertex = 0; vertex < 9; ++vertex)
                    initial[vertex] = 0x12345678u + vertex;
                link.m_pPrimAccessMesh->Lock(ZPrimAccess::LF_WRITEONLY);
                link.m_pPrimAccessMesh->SetColors(0, link.m_pPrimAccessMesh->GetNumVertices(), initial);
                link.m_pPrimAccessMesh->Unlock();
            }
            controller.Modify(&mark, opacities[sample]);
            for (auto& link : links)
            {
                uint32_t colors[9] {};
                link.m_pPrimAccessMesh->Lock(ZPrimAccess::LF_READONLY);
                const uint32_t count = link.m_pPrimAccessMesh->GetNumVertices();
                link.m_pPrimAccessMesh->GetColors(0, count, colors);
                link.m_pPrimAccessMesh->Unlock();
                for (uint32_t vertex = 0; vertex < count; ++vertex)
                    EXPECT_EQ(colors[vertex], expected[sample]);
                EXPECT_EQ(link.m_pPrimAccessMesh->m_lStatusFlags & ZPrimAccess::SF_LOCKED, 0u);
            }
        }
    }

    TYPED_TEST(MaterialPrimAccessTest, DecalSkipsNativeFilteredChildrenBeforeMaterialLookup)
    {
        SPrimObjectHeader header {};
        uint32_t objects[] { 1 };
        this->PrepareDecalReceiver(header, objects);
        const float position[3] {};
        const float direction[3] { 0, 0, 1 };
        const float textureSize[4] {};
        ZDecalMarkController controller;
        for (uint32_t filter = 0; filter < 5; ++filter)
        {
            SCOPED_TRACE(filter);
            this->Mesh.lType = filter == 0 ? EPrimType::PTSPRITES : EPrimType::PTMESH;
            this->Mesh.lDrawMode = filter == 1 ? 0x800000u : 0u;
            this->Mesh.lColiBits = filter == 2 ? 0x20u : 6u;
            this->Mesh.lSubType = filter == 3 ? SPrimObject::SUBTYPE_TWEENED : SPrimObject::SUBTYPE_STANDARD;
            this->Mesh.lProperties = filter == 4 ? SPrimObject::PROPERTY_ISEDITABLE : 0;
            ScopedPrimAccess result(controller.CreateDecal(this->Receiver, 8, position, direction,
                2.0f, 0.0f, textureSize));
            EXPECT_EQ(result.Access, nullptr);
            EXPECT_EQ(this->Buffer->Lookups, 0u);
        }
    }

    TYPED_TEST(MaterialPrimAccessTest, DecalContinuesAfterFilteredChildAndHonorsTwoSidedHeader)
    {
        SPrimObjectHeader header {};
        uint32_t objects[] { 0, 1 };
        this->PrepareDecalReceiver(header, objects);
        SPrimObject skipped {};
        skipped.lType = EPrimType::PTSPRITES;
        objects[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&skipped)) | 0x80000000u;
        header.lNumObjects = 2;
        const float position[3] {};
        const float direction[3] { 0, 0, -1 };
        const float textureSize[4] {};
        ZDecalMarkController controller;
        ScopedPrimAccess culled(controller.CreateDecal(this->Receiver, 8, position, direction,
            2.0f, 0.0f, textureSize));
        EXPECT_EQ(culled.Access, nullptr);
        header.lPropertyFlags = SPrimObjectHeader::IS_TWOSIDED;
        ScopedPrimAccess visible(controller.CreateDecal(this->Receiver, 8, position, direction,
            2.0f, 0.0f, textureSize));
        ASSERT_NE(visible.Access, nullptr);
        auto* mesh = dynamic_cast<ZPrimAccessMesh*>(visible.Access);
        ASSERT_NE(mesh, nullptr);
        EXPECT_EQ(mesh->GetNumTriangles(), 1u);
    }

    TYPED_TEST(MaterialPrimAccessTest, CachedMeshLineComputesClosestImpactFromRealTriangles)
    {
        // Both packed triangles cover the ray; triangle one is closer, despite being visited last.
        for (uint32_t i = 0; i < 3; ++i)
            this->Vertices[i].p = this->Vertices[i + 3].p + ZVector3(0.0f, 0.0f, 2.0f);
        const float start[3] { 11.25f, 21.25f, 29.0f };
        const float direction[3] { 0, 0, 6 };
        ZCollisionWintel collision(false);
        for (uint32_t entry = 0; entry < 2; ++entry)
        {
            SCOPED_TRACE(entry);
            STempStripsUniqueId id {};
            id.___u0.__s0.lIdHi = 1;
            id.___u0.__s0.lIdLo = entry;
            SExtendedImpactInfo impact;
            ASSERT_TRUE(collision.CalcLineCollision(&impact, &id, start, direction, false, 0x20u));
            EXPECT_FLOAT_EQ(impact.fPercent, 1.0f / 3.0f);
            EXPECT_FLOAT_EQ(impact.vPosition.x, start[0]);
            EXPECT_FLOAT_EQ(impact.vPosition.y, start[1]);
            EXPECT_FLOAT_EQ(impact.vPosition.z, 31.0f);
            for (uint32_t axis = 0; axis < 3; ++axis)
            {
                EXPECT_FLOAT_EQ(impact.vP1[axis], this->Vertices[3].p[axis]);
                EXPECT_FLOAT_EQ(impact.vP2[axis], this->Vertices[4].p[axis]);
                EXPECT_FLOAT_EQ(impact.vP3[axis], this->Vertices[5].p[axis]);
            }
            EXPECT_EQ(impact.lTriangleNr, static_cast<int>(1 - entry));
            EXPECT_EQ(impact.m_HitCache.___u0.__s0.lIdLo, ((1 - entry) << 16) | 3u);
            EXPECT_EQ(impact.m_HitCache.___u0.__s0.lIdHi, 1u);
        }
    }

    TYPED_TEST(MaterialPrimAccessTest, CachedMeshLineRejectsMaskNonImprovementAndOutsideSegment)
    {
        STempStripsUniqueId id {};
        id.___u0.__s0.lIdHi = 1;
        id.___u0.__s0.lIdLo = 1;
        const float start[3] { 11.25f, 21.25f, 29.0f };
        const float direction[3] { 0, 0, 4 };
        ZCollisionWintel collision(false);
        SExtendedImpactInfo impact;
        EXPECT_FALSE(collision.CalcLineCollision(&impact, &id, start, direction, true, 0x40u));
        EXPECT_EQ(this->Buffer->Lookups, 0u);
        impact.fPercent = 0.5f;
        impact.vPosition = ZVector3(7.0f, 8.0f, 9.0f);
        impact.m_HitCache.___u0.lId = 123;
        EXPECT_FALSE(collision.CalcLineCollision(&impact, &id, start, direction, true, 0x20u));
        EXPECT_FLOAT_EQ(impact.fPercent, 0.5f);
        EXPECT_FLOAT_EQ(impact.vPosition.x, 7.0f);
        EXPECT_EQ(impact.m_HitCache.___u0.lId, 123u);
        const float outsideDirections[][3] { { 0, 0, 1 }, { 0, 0, -4 } };
        for (const auto& outside : outsideDirections)
        {
            impact.fPercent = 1.0f;
            EXPECT_FALSE(collision.CalcLineCollision(&impact, &id, start, outside, true, 0x20u));
            EXPECT_FLOAT_EQ(impact.fPercent, 1.0f);
            EXPECT_EQ(impact.m_HitCache.___u0.lId, 123u);
        }
    }

    class PackedTriangleLineTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousRender = g_pRenderDll;
            PreviousHandle = g_apPrimHandleToPointerTable[1];
            Tests::EngineFixture::SetUp();
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Render->m_pPrimControl = ZUniMemory::New<ZPrimControlWintel>(false);
            g_pRenderDll = Render;
        }

        void TearDown() override
        {
            Render->m_pPrimBuffer = nullptr;
            ZUniMemory::Delete(Render);
            g_pRenderDll = PreviousRender;
            g_apPrimHandleToPointerTable[1] = PreviousHandle;
            Tests::EngineFixture::TearDown();
        }

        struct PackedStrip
        {
            SPrimStripsWintel Header {};
            float Vertices[6][9] {};
            uint16_t Indices[10] { 2, 4, 0, 1, 2, 3, 3, 3, 4, 5 };
        };

        void PreparePackedStrip(PackedStrip& packed)
        {
            packed.Header.lType = EPrimType::PTSTRIP;
            packed.Header.lColiBits = 0x20u;
            const auto* base = reinterpret_cast<const char*>(&packed);
            packed.Header.lVertices = static_cast<uint32_t>(reinterpret_cast<const char*>(packed.Vertices) - base);
            packed.Header.lIndices = static_cast<uint32_t>(reinterpret_cast<const char*>(packed.Indices) - base);
            const float positions[6][3] { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 },
                { 1, 1, 0 }, { 2, 1, 0 }, { 1, 2, 0 } };
            for (uint32_t i = 0; i < 6; ++i)
                for (uint32_t axis = 0; axis < 3; ++axis)
                    packed.Vertices[i][axis] = positions[i][axis];
            Render->m_pPrimBuffer = reinterpret_cast<char*>(&packed);
            g_apPrimHandleToPointerTable[1] = &packed.Header;
        }

        ZRenderBaseDll* Render = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        void* PreviousHandle = nullptr;
    };

    TEST_F(PackedTriangleLineTest, StripIdsAdvanceForEveryPackedVertex)
    {
        PackedStrip packed;
        PreparePackedStrip(packed);
        ZCollisionWintel collision(false);
        auto* strips = collision.GetStripsFromPrim(1);
        ASSERT_NE(strips, nullptr);
        EXPECT_EQ(strips->lNrEntries, 7u);
        EXPECT_EQ(strips->lNrStrips, 2u);
        const uint32_t entries[] { 2, 3, 4, 5, 7, 8, 9 };
        for (uint32_t i = 0; i < 7; ++i)
        {
            SCOPED_TRACE(i);
            const uint32_t vertex = i < 4 ? i : i - 4;
            EXPECT_EQ(strips->pUniqueId[i].___u0.__s0.lIdLo, (entries[i] << 16) | (vertex << 31));
            EXPECT_EQ(strips->pUniqueId[i].___u0.__s0.lIdHi, 1u);
        }
        STempStripsUniqueId id;
        collision.CreateSubStripId(&id, &strips->pUniqueId[1], 3);
        SExtendedImpactInfo impact;
        const float start[3] { 0.75f, 0.75f, -1 };
        const float direction[3] { 0, 0, 2 };
        EXPECT_TRUE(collision.CalcLineCollision(&impact, &id, start, direction, false, 0x20u));
        EXPECT_FLOAT_EQ(impact.fPercent, 0.5f);
        EXPECT_EQ(impact.lTriangleNr, 3);
        EXPECT_FLOAT_EQ(impact.vP2.x, 1.0f);
        EXPECT_FLOAT_EQ(impact.vP2.y, 1.0f);
        EXPECT_FLOAT_EQ(impact.vP3.x, 0.0f);
        EXPECT_FLOAT_EQ(impact.vP3.y, 1.0f);
        ZUniMemory::Free(strips->pVertices);
        ZUniMemory::Free(strips->pLengths);
        ZUniMemory::Free(strips->pUniqueId);
        ZUniMemory::Delete(strips);
    }

    TEST_F(PackedTriangleLineTest, CachedStripUsesExplicitWindingNotPackedIndexParity)
    {
        PackedStrip packed;
        PreparePackedStrip(packed);
        STempStripsUniqueId id {};
        id.___u0.__s0.lIdHi = 1;
        id.___u0.__s0.lIdLo = (7u << 16) | 3u;
        const float start[3] { 1.25f, 1.25f, -1 };
        const float direction[3] { 0, 0, 2 };
        ZCollisionWintel collision(false);
        SExtendedImpactInfo impact;
        ASSERT_TRUE(collision.CalcLineCollision(&impact, &id, start, direction, false, 0x20u));
        EXPECT_FLOAT_EQ(impact.fPercent, 0.5f);
        EXPECT_FLOAT_EQ(impact.vPosition.z, 0.0f);
        EXPECT_EQ(impact.lTriangleNr, 7);
        EXPECT_EQ(impact.m_HitCache.___u0.__s0.lIdLo, (7u << 16) | 3u);
        EXPECT_EQ(impact.m_HitCache.___u0.__s0.lIdHi, 1u);
        EXPECT_TRUE(collision.CheckLineCollision(&id, start, direction, false, 0x20u));
        EXPECT_FALSE(collision.CheckLineCollision(&id, start, direction, false, 0x40u));
        impact.fPercent = 0.5f;
        EXPECT_FALSE(collision.CalcLineCollision(&impact, &id, start, direction, false, 0x20u));
        id.___u0.__s0.lIdLo |= 0x80000000u;
        impact.fPercent = 1.0f;
        EXPECT_FALSE(collision.CalcLineCollision(&impact, &id, start, direction, false, 0x20u));
        EXPECT_TRUE(collision.CalcLineCollision(&impact, &id, start, direction, true, 0x20u));
    }

    TEST_F(PackedTriangleLineTest, PrimitiveStripImpactResetsTriangleNumberAndClearsWholeCache)
    {
        PackedStrip packed;
        PreparePackedStrip(packed);
        const float start[3] { 1.25f, 1.25f, -1 };
        const float direction[3] { 0, 0, 2 };
        ZCollisionWintel collision(false);
        SExtendedImpactInfo impact;
        impact.m_HitCache.___u0.lId = 0x123456789ABCDEF0ull;
        ASSERT_TRUE(collision.CalcLineCollision(&impact, 1u, start, direction, false, 0x20u));
        EXPECT_FLOAT_EQ(impact.fPercent, 0.5f);
        EXPECT_FLOAT_EQ(impact.vPosition.z, 0.0f);
        EXPECT_EQ(impact.lTriangleNr, 0);
        EXPECT_EQ(impact.m_HitCache.___u0.lId, 0u);
    }

    TEST_F(PackedTriangleLineTest, StripLineHonorsPcEdgeMarginAndSegmentBounds)
    {
        PackedStrip packed;
        PreparePackedStrip(packed);
        STempStripsUniqueId id {};
        id.___u0.__s0.lIdHi = 1;
        id.___u0.__s0.lIdLo = (2u << 16) | 3u;
        const float direction[3] { 0, 0, 2 };
        ZCollisionWintel collision(false);
        const float starts[][3] { { -0.00005f, 0.25f, -1 }, { -0.0002f, 0.25f, -1 },
            { 0.25f, 0.25f, -3 }, { 0.25f, 0.25f, 1 } };
        for (uint32_t i = 0; i < 4; ++i)
        {
            SCOPED_TRACE(i);
            SExtendedImpactInfo impact;
            EXPECT_EQ(collision.CalcLineCollision(&impact, &id, starts[i], direction, true, 0x20u), i == 0);
            // PC CheckLineCollision is an infinite-line test; only Calc clips the segment.
            EXPECT_EQ(collision.CheckLineCollision(&id, starts[i], direction, true, 0x20u), i != 1);
        }
        id.___u0.__s0.lIdLo = (2u << 16) | 2u;
        SExtendedImpactInfo impact;
        EXPECT_FALSE(collision.CalcLineCollision(&impact, &id, starts[0], direction, true, 0x20u));
        EXPECT_FALSE(collision.CheckLineCollision(&id, starts[0], direction, true, 0x20u));
    }

    TYPED_TEST(MaterialPrimAccessTest, CollisionMaskRejectsMeshBeforeMaterialLookup)
    {
        typename TestFixture::StripOutput output;
        output.Raw.m_lLength = 0x1234u;
        STempStripsUniqueId id {};
        id.___u0.__s0.lIdHi = this->Handle.m_lHandleValue;
        ZCollisionWintel collision(false);
        EXPECT_EQ(collision.GetStripVerticesFromId(&output.Raw, &id, 0x40u,
            this->Matrix, this->Center, this->Size), reinterpret_cast<char*>(&output.Raw));
        EXPECT_EQ(this->Buffer->Lookups, 0u);
        EXPECT_EQ(output.Raw.m_lLength, 0x1234u);
        EXPECT_EQ(output.Canary, 0x12345678u);
    }

    TYPED_TEST(MaterialPrimAccessTest, CollisionExtractsAndTransformsTriangleWithCorrectBufferEnd)
    {
        // Fail normally on the regression instead of reaching ZASSERT(access).
        {
            ScopedPrimAccess probe(ZPrimAccess::Create(this->Handle));
            ASSERT_NE(probe.Access, nullptr);
            ASSERT_NO_FATAL_FAILURE(this->ExpectInitialAccess(probe.Access, this->Handle));
        }
        ZCollisionWintel collision(false);
        for (uint32_t entry = 0; entry < 2; ++entry)
        {
            SCOPED_TRACE(entry);
            typename TestFixture::StripOutput output;
            output.Vertices[3] = ZVector3(123.0f, 456.0f, 789.0f);
            STempStripsUniqueId id {};
            id.___u0.__s0.lIdHi = this->Handle.m_lHandleValue;
            id.___u0.__s0.lIdLo = entry;
            const uint32_t lookups = this->Buffer->Lookups;
            char* end = collision.GetStripVerticesFromId(&output.Raw, &id, 0x20u,
                this->Matrix, this->Center, this->Size);
            EXPECT_EQ(this->Buffer->Lookups, lookups + 1);
            EXPECT_EQ(this->Buffer->LastMaterialId, this->Mesh.lMaterialId);
            EXPECT_EQ(output.Raw.m_lLength, 0x80000001u);
            EXPECT_EQ(output.Raw.m_HitCache.___u0.lId, id.___u0.lId);
            EXPECT_EQ(end, reinterpret_cast<char*>(&output.Raw + 1) + 3 * sizeof(ZVector3));
            const float expected[3][3] { { -1, 1, 1 }, { -2, 1, 1 }, { -1, 3, 1 } };
            for (uint32_t vertex = 0; vertex < 3; ++vertex)
                for (uint32_t axis = 0; axis < 3; ++axis)
                    EXPECT_FLOAT_EQ(output.Vertices[vertex][axis], expected[vertex][axis]);
            EXPECT_FLOAT_EQ(output.Vertices[3].x, 123.0f);
            EXPECT_FLOAT_EQ(output.Vertices[3].y, 456.0f);
            EXPECT_FLOAT_EQ(output.Vertices[3].z, 789.0f);
            EXPECT_EQ(output.Canary, 0x12345678u);
        }
    }
}
