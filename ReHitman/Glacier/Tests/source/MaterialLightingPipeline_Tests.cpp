#include <Tests/EngineFixture.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Entry/ZRenderEntry.h>
#include <Glacier/Render/Material/ZRenderMaterialInstance.h>
#include <Glacier/Render/Material/ZRenderMaterialBufferD3D.h>
#include <Glacier/Render/Material/ZRenderMaterialClassesD3D.h>
#include <Glacier/Render/SRMaterialProperties.h>
#include <Glacier/Render/Object/ZRenderObject.h>
#include <Glacier/Render/Object/ZRenderObjectInstance.h>
#include <Glacier/Render/Material/ZRenderBinderContextD3DFX.h>
#include <Glacier/Render/Prim/SPrimLightOmni.h>
#include <Glacier/Render/Prim/SPrimLightSpot.h>
#include <Glacier/Render/ZDirect3DDevice.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZRenderContext.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <stdexcept>

namespace
{
    using namespace Glacier;

    // Observe only the upload boundary; Execute and its light-type dispatch remain real.
    class LightingBinderProbe final : public ZRenderBinderContextD3DFX
    {
    public:
        explicit LightingBinderProbe(uint32_t type)
            : ZRenderBinderContextD3DFX("lighting pipeline test", type, nullptr, nullptr) {}

        void SetFloatArray(const float* values, uint32_t count) override
        {
            ++FloatUploads;
            Count = count;
            ASSERT_LE(count, 16u);
            std::memcpy(Values, values, count * sizeof(float));
        }
        void SetTexture(IDirect3DBaseTexture9* texture) override
        {
            ++TextureUploads;
            Texture = texture;
        }

        float Values[16]{};
        uint32_t Count = 0;
        uint32_t FloatUploads = 0;
        uint32_t TextureUploads = 0;
        IDirect3DBaseTexture9* Texture = nullptr;
    };

    // Render globals are independent rebuilt storage, not mapped PC addresses.
    // Save arrays as well as descriptors so a lifecycle test cannot release another test's objects.
    template <typename T>
    class ScopedRenderGlobal
    {
    public:
        explicit ScopedRenderGlobal(T& target) : Target(target), Previous(target) { Target = T{}; }
        ~ScopedRenderGlobal() { Target = Previous; }
        ScopedRenderGlobal(const ScopedRenderGlobal&) = delete;
        ScopedRenderGlobal& operator=(const ScopedRenderGlobal&) = delete;

    private:
        T& Target;
        T Previous;
    };

    template <typename T, size_t N>
    class ScopedRenderGlobal<T[N]>
    {
    public:
        explicit ScopedRenderGlobal(T (&target)[N]) : Target(target)
        {
            for (size_t i = 0; i < N; ++i)
            {
                Previous[i] = Target[i];
                Target[i] = T{};
            }
        }
        ~ScopedRenderGlobal()
        {
            for (size_t i = 0; i < N; ++i)
                Target[i] = Previous[i];
        }
        ScopedRenderGlobal(const ScopedRenderGlobal&) = delete;
        ScopedRenderGlobal& operator=(const ScopedRenderGlobal&) = delete;

    private:
        T (&Target)[N];
        T Previous[N];
    };

    using MaterialClassFactoryTest = Tests::EngineFixture;

    class MaterialLightingPipelineTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousShared = ZSharedResourcesD3D::g_pInstance;
            EngineFixture::SetUp();
            Shared = ZUniMemory::New<ZSharedResourcesD3D>();
            Shared->m_lShaderQuality = ZSharedResourcesD3D::SHADERQUALITY_HIGH;
            Shared->m_iShaderResolution = 64;
            Shared->m_bBlurDropShadow = false;
            ZSharedResourcesD3D::g_pInstance = Shared;
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Shared);
            ZSharedResourcesD3D::g_pInstance = PreviousShared;
            EngineFixture::TearDown();
        }

        ZSharedResourcesD3D* Shared = nullptr;
        ZSharedResourcesD3D* PreviousShared = nullptr;
    };

    struct NullReferenceDevice
    {
        ~NullReferenceDevice()
        {
            if (Device) Device->Release();
            if (D3D) D3D->Release();
            if (Window) DestroyWindow(Window);
        }

        HRESULT Create()
        {
            Window = CreateWindowExA(0, "STATIC", "Material lighting test", WS_OVERLAPPED,
                0, 0, 32, 32, nullptr, nullptr, GetModuleHandleA(nullptr), nullptr);
            if (!Window) return E_FAIL;
            D3D = Direct3DCreate9(D3D_SDK_VERSION);
            if (!D3D) return E_FAIL;
            D3DPRESENT_PARAMETERS parameters{};
            parameters.Windowed = TRUE;
            parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
            parameters.hDeviceWindow = Window;
            parameters.BackBufferWidth = 32;
            parameters.BackBufferHeight = 32;
            parameters.BackBufferFormat = D3DFMT_UNKNOWN;
            return D3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_NULLREF, Window,
                D3DCREATE_SOFTWARE_VERTEXPROCESSING, &parameters, &Device);
        }

        HWND Window = nullptr;
        IDirect3D9* D3D = nullptr;
        IDirect3DDevice9* Device = nullptr;
    };

    struct SharedAllocationScope
    {
        explicit SharedAllocationScope(ZSharedResourcesD3D* shared) : Shared(shared) {}
        ~SharedAllocationScope() { Shared->Free(); }
        ZSharedResourcesD3D* Shared;
    };

    class ProjectionEntry final : public ZRenderEntry
    {
    public:
        ProjectionEntry()
        {
            m_lEntryListsMask = 0;
            m_lNumRenderEntryInstances = 0;
            m_pRenderEntryInstances = nullptr;
            m_unk14 = 0;
        }
        RENDERENTRY_BASETYPE GetType() const override { return RT_GEOM; }
    };

    class ProjectionMaterial final : public ZRenderMaterialInstance
    {
    public:
        ProjectionMaterial() : ZRenderMaterialInstance("projection test", nullptr, nullptr, 0) {}
        void Begin(ZRenderContext*) override {}
        void Draw(ZRenderObjectInstance**, uint32_t, ZRenderContext*) override {}
        void End() override {}
        ZRenderObject* CreateRenderObject(const ZPrimHandle&) override { return nullptr; }
        void FreeRenderObject(ZRenderObject*) override {}
    };

    class ProjectionObject final : public ZRenderObject
    {
    public:
        explicit ProjectionObject(ZRenderMaterialInstance* material) : ZRenderObject(ZPrimHandle{0}, material) {}
        ZRenderObjectInstance* CreateInstance(ZBaseGeom*) override { return nullptr; }
    };

    class ProjectionInstance final : public ZRenderObjectInstance
    {
    public:
        explicit ProjectionInstance(ZRenderObject* object) : ZRenderObjectInstance(object, nullptr) {}
        void Draw(ZRenderContext*) override {}
    };

    struct ProjectionInputs
    {
        ProjectionInputs() : Object(&Material), Instance(&Object)
        {
            Entry.m_unk14 = 4;
            Instance.m_pRenderEntry = &Entry;
            Context.m_pRenderObjectInstance = &Instance;
            // PC's logical rotation uses reversed rows: local vector = (-world.z, world.y, world.x).
            for (float& component : Context.m_ObjectToWorldMatrix.m0.data)
                component = 0;
            Context.m_ObjectToWorldMatrix.m0.data[0] = 1;
            Context.m_ObjectToWorldMatrix.m0.data[4] = 1;
            Context.m_ObjectToWorldMatrix.m0.data[8] = -1;
            Context.m_ObjectToWorldMatrix.p0 = ZVector3(10, 20, 30);
            const uint32_t colors[] = {0x17204080u, 0x8A1060E0u, 0x00C08020u, 0xFF4080C0u};
            const float weights[] = {-0.5f, 0.0f, 0.375f, 1.5f};
            for (uint32_t i = 0; i < 4; ++i)
            {
                Entry.m_lAttachedRenderState[i] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&Records[i]));
                Entry.m_lAttachedRenderStateSource[i] = weights[i];
                Records[i].color = colors[i];
                Records[i].lightPosition = ZVector3(100.0f + i, 200.0f + 2 * i, 300.0f + 3 * i);
                for (uint32_t j = 0; j < 16; ++j)
                    Records[i].matrix.data[j] = static_cast<float>(100 * i + j) + 0.25f;
            }
        }

        ProjectionEntry Entry;
        ProjectionMaterial Material;
        ProjectionObject Object;
        ProjectionInstance Instance;
        ZRenderEntry::STextureProjection Records[4]{};
        ZRenderContext Context{};
    };

    // Only the device/texture-container boundaries are replaced, never projection selection.
    class ProjectionSamplerProbe final : public ZDirect3DDevice
    {
    public:
        ProjectionSamplerProbe() : ZDirect3DDevice(nullptr) {}
        HRESULT STDMETHODCALLTYPE SetSamplerState(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value) noexcept override
        {
            EXPECT_LT(Calls, 2u);
            if (Calls < 2)
            {
                Samplers[Calls] = sampler;
                Types[Calls] = type;
                Values[Calls] = value;
            }
            ++Calls;
            return S_OK;
        }
        uint32_t Calls = 0;
        DWORD Samplers[2]{};
        D3DSAMPLERSTATETYPE Types[2]{};
        DWORD Values[2]{};
    };

    class ProjectionTextureProbe final : public DLLTEXCON
    {
    public:
        ZTextureD3D* GetTexture(uint32_t id, uint32_t frame) override
        {
            ++Calls;
            Id = id;
            Frame = frame;
            return &Texture;
        }
        uint32_t Calls = 0;
        uint32_t Id = 0;
        uint32_t Frame = 0;
        ZTextureD3D Texture;
    };

    struct RetainedTexture
    {
        ~RetainedTexture() { if (Texture) Texture->Release(); }
        void Retain(IDirect3DBaseTexture9* texture)
        {
            Texture = texture;
            Texture->AddRef();
        }
        IDirect3DBaseTexture9* Texture = nullptr;
    };
}

TEST_F(MaterialClassFactoryTest, WaterSurfaceProducerCreatesWaterPatchMaterial)
{
    // PC 0x73B200 registers 0x7F7F3C: WaterSurface -> 0x4A24C0 -> 0x4A2400.
    auto& factory = ZRenderMaterialClassD3D::GetFactory();
    ASSERT_NE(factory.Find("WaterSurface"), nullptr);
    EXPECT_EQ(factory.Find("WaterPatchMaterial"), nullptr);

    auto* materialClass = factory.Create("WaterSurface");
    ASSERT_NE(materialClass, nullptr);
    EXPECT_NE(dynamic_cast<ZRenderMaterialClassWaterPatchD3D*>(materialClass), nullptr);
    EXPECT_STREQ(materialClass->m_pszName, "WaterPatchMaterial");
    EXPECT_STREQ(materialClass->m_pszType, "WaterPatchMaterial");
    EXPECT_EQ(materialClass->m_lNumSubClassTemplates, 0u);
    ZUniMemory::Delete(materialClass);
}

TEST_F(MaterialClassFactoryTest, MatWaterSurfaceKeyIsIndependentOfNameAndInternalType)
{
    using Property = ZRPropertyReader::SProperty;
    using PropertyType = ZRPropertyReader::PROPERTY_TYPE;
    struct MaterialClassData
    {
        Property Root;
        Property Children[2];
        Property SubClassChildren[3];
        char FactoryKey[sizeof("WaterSurface")];
        char DisplayName[sizeof("M00 water class")];
        char SubClassName[sizeof("water mesh")];
        char ObjectType[sizeof("Mesh")];
        char ObjectSubType[sizeof("Standard")];
    };
    MaterialClassData data{
        {'ROOT', offsetof(MaterialClassData, Children), 2u, PropertyType::PT_LIST},
        {
            {'NAME', offsetof(MaterialClassData, DisplayName), sizeof("M00 water class"), PropertyType::PT_CHAR},
            {'SUBC', offsetof(MaterialClassData, SubClassChildren), 3u, PropertyType::PT_LIST}
        },
        {
            {'NAME', offsetof(MaterialClassData, SubClassName), sizeof("water mesh"), PropertyType::PT_CHAR},
            {'OTYP', offsetof(MaterialClassData, ObjectType), sizeof("Mesh"), PropertyType::PT_CHAR},
            {'STYP', offsetof(MaterialClassData, ObjectSubType), sizeof("Standard"), PropertyType::PT_CHAR}
        },
        "WaterSurface", "M00 water class", "water mesh", "Mesh", "Standard"
    };
    SRMaterialProperties properties{};
    properties.lMaterialClassType = offsetof(MaterialClassData, FactoryKey);
    properties.lNameOffset = offsetof(MaterialClassData, Root);

    ScopedRenderGlobal materialBufferGlobal(ZRenderMaterialBuffer::g_pMaterialBufferInstance);
    ZRenderMaterialBufferD3D buffer;
    buffer.InstallBuffer(&data, sizeof(data), sizeof(data));
    // Check the real registration before entering the production assertion on a missing producer.
    ASSERT_NE(ZRenderMaterialClassD3D::GetFactory().Find(data.FactoryKey), nullptr);
    auto* materialClass = static_cast<ZRenderMaterialClassD3D*>(
        buffer.CreateMaterialClass(properties.lMaterialClassType, &properties));
    ASSERT_NE(materialClass, nullptr);
    EXPECT_NE(dynamic_cast<ZRenderMaterialClassWaterPatchD3D*>(materialClass), nullptr);
    EXPECT_EQ(materialClass->m_pszName, data.DisplayName);
    EXPECT_STREQ(materialClass->m_pszType, "WaterPatchMaterial");
    EXPECT_EQ(materialClass->m_lNumSubClassTemplates, 1u);
    const auto& subClassTemplate = materialClass->m_SubClassTemplates[0];
    EXPECT_EQ(subClassTemplate.m_lObjectType, 8u);
    EXPECT_EQ(subClassTemplate.m_lObjectSubType, 0u);
    EXPECT_EQ(subClassTemplate.m_lNumBinderValidators, 0u);
    EXPECT_EQ(subClassTemplate.m_Properties.m_pBuffer, &buffer);
    EXPECT_EQ(subClassTemplate.m_Properties.m_pProperty, &data.Children[1]);
    ZUniMemory::Delete(materialClass);
}

TEST_F(MaterialLightingPipelineTest, RadialAttributesUsePcSquaredDistanceCoefficients)
{
    // PC 0x490CB0 called at 0x4923D0. Cached software inverse must not affect GPU coefficients.
    for (uint8_t type : {0, 1, 2})
    {
        for (float nearRange : {0.0f, 3.0f, 6.0f})
        {
            SCOPED_TRACE(static_cast<unsigned>(type));
            SCOPED_TRACE(nearRange);
            SPrimLightOmni light{};
            light.lLightType = type;
            light.fNearRange = nearRange;
            light.fFarRange = 10.0f;
            light.fInverseFarMinusNear = 123.0f;
            light.fMultiplier = 2.75f;
            ZRenderContext context{};
            context.m_pCurrentLight = &light;
            LightingBinderProbe binder(20);
            binder.Execute(&context);
            ASSERT_EQ(binder.FloatUploads, 1u);
            ASSERT_EQ(binder.Count, 4u);
            const double inverse = 1.0 / (100.0 - nearRange * nearRange);
            EXPECT_FLOAT_EQ(binder.Values[0], static_cast<float>(1.0 + nearRange * nearRange * inverse));
            EXPECT_FLOAT_EQ(binder.Values[1], static_cast<float>(std::sqrt(inverse)));
            EXPECT_FLOAT_EQ(binder.Values[2], 2.75f);
            EXPECT_FLOAT_EQ(binder.Values[3], 0.1f);
            // At the authored near/far bounds, the squared-distance falloff is 1/0.
            EXPECT_NEAR(binder.Values[0] - nearRange * nearRange * binder.Values[1] * binder.Values[1], 1.0f, 0.000001f);
            EXPECT_NEAR(binder.Values[0] - 100.0f * binder.Values[1] * binder.Values[1], 0.0f, 0.000001f);
        }
    }
}

TEST_F(MaterialLightingPipelineTest, DirectionalAttributesKeepPcConstants)
{
    for (uint8_t type : {3, 4})
    {
        SPrimLight light{};
        light.lLightType = type;
        light.fMultiplier = 0.625f;
        ZRenderContext context{};
        context.m_pCurrentLight = &light;
        LightingBinderProbe binder(20);
        binder.Execute(&context);
        ASSERT_EQ(binder.Count, 4u);
        EXPECT_FLOAT_EQ(binder.Values[0], 1.0f);
        EXPECT_FLOAT_EQ(binder.Values[1], 0.0f);
        EXPECT_FLOAT_EQ(binder.Values[2], 0.625f);
        EXPECT_FLOAT_EQ(binder.Values[3], 0.000016666667f);
    }
}

TEST_F(MaterialLightingPipelineTest, WhiteAttenuationUsesUserDataNotDimensions)
{
    ScopedRenderGlobal white(g_texWhite);
    int textureIdentity = 0;
    auto* expected = reinterpret_cast<IDirect3DBaseTexture9*>(&textureIdentity);
    g_texWhite.m_usSize[0] = 1;
    g_texWhite.m_usSize[1] = 1;
    g_texWhite.m_pUserData = expected;
    for (uint8_t type : {1, 3, 4})
    {
        SPrimLight light{};
        light.lLightType = type;
        ZRenderContext context{};
        context.m_pCurrentLight = &light;
        LightingBinderProbe binder(40);
        binder.Execute(&context);
        ASSERT_EQ(binder.TextureUploads, 1u);
        EXPECT_EQ(binder.Texture, expected);
    }
}

TEST_F(MaterialLightingPipelineTest, SpotAttenuationStillReadsFirstWordSlots)
{
    ScopedRenderGlobal roundMaps(g_pSpotAttenuationMap);
    ScopedRenderGlobal squareMaps(g_pSpotAttenuationMap2);
    int textureIdentities[4]{};
    for (uint8_t type : {0, 2})
    {
        for (uint32_t index : {0u, 1u})
        {
            auto& slot = type == 0 ? g_pSpotAttenuationMap[index] : g_pSpotAttenuationMap2[index];
            auto* expected = reinterpret_cast<IDirect3DBaseTexture9*>(&textureIdentities[(type == 0 ? 0 : 2) + index]);
            static_assert(sizeof(void*) == sizeof(slot.m_usSize));
            std::memcpy(slot.m_usSize, &expected, sizeof(slot.m_usSize));
            slot.m_pUserData = nullptr; // Deliberately different from the owning first-word slot.
            SPrimLightSpot light{};
            light.lLightType = type;
            light.fFallOff = 1.0f;
            light.fHotSpot = index == 0 ? 0.25f : 0.75f;
            ZRenderContext context{};
            context.m_pCurrentLight = &light;
            LightingBinderProbe binder(40);
            binder.Execute(&context);
            ASSERT_EQ(binder.TextureUploads, 1u);
            EXPECT_EQ(binder.Texture, expected);
        }
    }
}

TEST_F(MaterialLightingPipelineTest, ProjectionUniformsUseSelectedEntryRecordWithoutRenderStats)
{
    ProjectionInputs input;
    ASSERT_EQ(input.Context.m_pRenderStats, nullptr);
    for (uint32_t index = 0; index < 4; ++index)
    {
        SCOPED_TRACE(index);
        input.Context.m_lTextureProjectionIndex = index;
        EXPECT_EQ(input.Entry.GetTextureProjection(index), &input.Records[index]);
        EXPECT_FLOAT_EQ(input.Entry.GetTextureProjectionWeight(index), input.Entry.m_lAttachedRenderStateSource[index]);

        LightingBinderProbe matrix(64);
        matrix.Execute(&input.Context);
        ASSERT_EQ(matrix.FloatUploads, 1u);
        ASSERT_EQ(matrix.Count, 16u);
        for (uint32_t j = 0; j < 16; ++j)
            EXPECT_FLOAT_EQ(matrix.Values[j], static_cast<float>(100 * index + j) + 0.25f) << j;

        LightingBinderProbe color(65);
        color.Execute(&input.Context);
        ASSERT_EQ(color.FloatUploads, 1u);
        ASSERT_EQ(color.Count, 4u);
        const float weight = input.Entry.m_lAttachedRenderStateSource[index];
        const uint32_t packed = input.Records[index].color;
        for (uint32_t channel = 0; channel < 3; ++channel)
        {
            const uint32_t byte = (packed >> (16 - 8 * channel)) & 0xFFu;
            const double expected = static_cast<double>(byte) / 255.0 * weight + 1.0 - weight;
            EXPECT_NEAR(color.Values[channel], expected, 0.000001) << channel;
        }
        EXPECT_FLOAT_EQ(color.Values[3], 1.0f); // Packed alpha is not the output W; weight is not clamped.

        LightingBinderProbe position(66);
        position.Execute(&input.Context);
        ASSERT_EQ(position.FloatUploads, 1u);
        ASSERT_EQ(position.Count, 4u);
        EXPECT_FLOAT_EQ(position.Values[0], -(270.0f + 3 * index));
        EXPECT_FLOAT_EQ(position.Values[1], 180.0f + 2 * index);
        EXPECT_FLOAT_EQ(position.Values[2], 90.0f + index);
        EXPECT_FLOAT_EQ(position.Values[3], 1.0f);
    }
}

TEST_F(MaterialLightingPipelineTest, ProjectionTextureUsesSelectedLow16IdAndIndependentWrapBits)
{
    ProjectionInputs input;
    ScopedRenderGlobal deviceGlobal(g_pd3dDevice);
    ScopedRenderGlobal dllGlobal(g_pRenderDll);
    ProjectionSamplerProbe device;
    ProjectionTextureProbe textures;
    ZRenderBaseDll dll;
    dll.m_pTexCon = &textures;
    g_pd3dDevice = &device;
    g_pRenderDll = &dll;
    const uint32_t ids[] = {0u, 65535u, 123u, 456u};
    int textureIdentities[4]{};
    for (uint32_t index = 0; index < 4; ++index)
    {
        SCOPED_TRACE(index);
        input.Context.m_lTextureProjectionIndex = index;
        // Bit 31 is U-wrap, bit 30 is V-wrap. Bit 29/other metadata must not affect either.
        input.Records[index].texture = ids[index] | 0x20010000u
            | ((index & 1u) ? 0x80000000u : 0u) | ((index & 2u) ? 0x40000000u : 0u);
        auto* expected = reinterpret_cast<IDirect3DBaseTexture9*>(&textureIdentities[index]);
        textures.Texture.m_pUserData = expected;
        device.Calls = 0;
        textures.Calls = 0;
        LightingBinderProbe texture(67);
        texture.Execute(&input.Context);
        ASSERT_EQ(textures.Calls, 1u);
        EXPECT_EQ(textures.Id, ids[index]);
        EXPECT_EQ(textures.Frame, 0u);
        ASSERT_EQ(device.Calls, 2u);
        EXPECT_EQ(device.Samplers[0], 0u);
        EXPECT_EQ(device.Samplers[1], 0u);
        EXPECT_EQ(device.Types[0], D3DSAMP_ADDRESSU);
        EXPECT_EQ(device.Types[1], D3DSAMP_ADDRESSV);
        EXPECT_EQ(device.Values[0], (index & 1u) ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
        EXPECT_EQ(device.Values[1], (index & 2u) ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
        ASSERT_EQ(texture.TextureUploads, 1u);
        EXPECT_EQ(texture.Texture, expected);
    }
    // The DLL did not allocate this stack-owned boundary probe.
    dll.m_pTexCon = nullptr;
}

TEST_F(MaterialLightingPipelineTest, ProjectionMissingEntryLeavesUploadsUntouched)
{
    ProjectionInputs input;
    input.Instance.m_pRenderEntry = nullptr;
    input.Context.m_lTextureProjectionIndex = 0xFFFFFFFFu; // Must not reach getters when the entry is absent.
    ScopedRenderGlobal deviceGlobal(g_pd3dDevice);
    ScopedRenderGlobal dllGlobal(g_pRenderDll);
    for (uint32_t type : {64u, 65u, 66u, 67u})
    {
        LightingBinderProbe binder(type);
        EXPECT_NO_THROW(binder.Execute(&input.Context));
        EXPECT_EQ(binder.FloatUploads, 0u);
        EXPECT_EQ(binder.TextureUploads, 0u);
    }
}

TEST_F(MaterialLightingPipelineTest, ProjectionMissingInstanceIsInvalidNotAnEmptyProjection)
{
    // PC dereferences the instance before testing its entry. Assert the precondition,
    // rather than inventing a successful no-upload fallback for a missing instance.
    ZRenderContext context{};
    for (uint32_t type : {64u, 65u, 66u, 67u})
    {
        LightingBinderProbe binder(type);
        EXPECT_THROW(binder.Execute(&context), std::runtime_error);
        EXPECT_EQ(binder.FloatUploads, 0u);
        EXPECT_EQ(binder.TextureUploads, 0u);
    }
}

TEST_F(MaterialLightingPipelineTest, ProjectionGettersAndExecutePreservePcCountAndIndexAssertions)
{
    ProjectionInputs input;
    for (uint32_t count : {0u, 4u, 5u})
    {
        input.Entry.m_unk14 = count;
        input.Context.m_lTextureProjectionIndex = count == 5 ? 0u : count;
        EXPECT_THROW(input.Entry.GetTextureProjection(input.Context.m_lTextureProjectionIndex), std::runtime_error);
        EXPECT_THROW(input.Entry.GetTextureProjectionWeight(input.Context.m_lTextureProjectionIndex), std::runtime_error);
        for (uint32_t type : {64u, 65u, 66u, 67u})
        {
            LightingBinderProbe binder(type);
            EXPECT_THROW(binder.Execute(&input.Context), std::runtime_error);
            EXPECT_EQ(binder.FloatUploads, 0u);
            EXPECT_EQ(binder.TextureUploads, 0u);
        }
    }
}

TEST_F(MaterialLightingPipelineTest, ProceduralAliasesFollowAllocateFreeAndReallocateWithoutExtraOwnership)
{
    // A separate native NULLREF device, never the game process or a live renderer.
    NullReferenceDevice native;
    const HRESULT created = native.Create();
    if (FAILED(created))
        GTEST_SKIP() << "D3D9 NULLREF unavailable: " << static_cast<unsigned long>(created);

    ScopedRenderGlobal deviceGlobal(g_pd3dDevice);
    ScopedRenderGlobal dllGlobal(g_pRenderDll);
    ScopedRenderGlobal postFilter(g_pPostFilter);
    ScopedRenderGlobal svbLock(ZSharedResourcesD3D::g_bSVBLockAcquired);
    ScopedRenderGlobal overrideSli(g_lOverrideSLI);
    ScopedRenderGlobal white(g_texWhite);
    ScopedRenderGlobal mouse(g_texMouse16x16);
    ScopedRenderGlobal font(g_texFont8x13);
    ScopedRenderGlobal clip(g_texShadowClip1x2);
    ScopedRenderGlobal cubeOwner(g_pNormalizedCubeMap);
    ScopedRenderGlobal anisotropicOwner(g_pAnisotropicMap);
    ScopedRenderGlobal specularOwner(g_pSpecularMap);
    ScopedRenderGlobal scatterOwner(g_pScatterMap);
    ScopedRenderGlobal phaseOwner(g_pghPhaseMap);
    ScopedRenderGlobal refractionOwner(g_pRefractionMap);
    ScopedRenderGlobal cubeAlias(g_texShadowMapDepth);
    ScopedRenderGlobal scatterAlias(g_texNormalizer);
    ScopedRenderGlobal phaseAlias(g_texShadowCubeMapColor);
    ScopedRenderGlobal refractionAlias(g_texRefractionMap);
    ScopedRenderGlobal spotMaps(g_pSpotAttenuationMap);
    ScopedRenderGlobal spotMaps2(g_pSpotAttenuationMap2);
    ScopedRenderGlobal shadowMaps(g_texShadowMapColor);
    ScopedRenderGlobal depth(g_pShadowMapDepthBuffers);
    ScopedRenderGlobal quad1(g_pVBPDT1);
    ScopedRenderGlobal quad2(g_pVBPDT2);
    ScopedRenderGlobal quad3(g_pVBPDT3);
    ScopedRenderGlobal quad4(g_pVBPDT4);
    ZDirect3DDevice device(native.Device);
    ZRenderBaseDll dll;
    g_pd3dDevice = &device;
    g_pRenderDll = &dll; // No container assets; exercise the procedural map allocation itself.
    SysInterface().m_lShadowDetail = 0;
    SharedAllocationScope allocation(Shared);

    ZTextureD3D* aliases[] = {&g_texShadowMapDepth, &g_texNormalizer, &g_texShadowCubeMapColor, &g_texRefractionMap};
    for (uint32_t cycle = 0; cycle < 2; ++cycle)
    {
        SCOPED_TRACE(cycle);
        Shared->Allocate();
        ASSERT_TRUE(Shared->m_bAllocated);
        IDirect3DBaseTexture9* owners[] = {g_pNormalizedCubeMap, g_pScatterMap, g_pghPhaseMap, g_pRefractionMap};
        RetainedTexture retained[4];
        for (uint32_t i = 0; i < 4; ++i)
        {
            ASSERT_NE(owners[i], nullptr);
            EXPECT_EQ(aliases[i]->m_pUserData, owners[i]);
            for (uint32_t j = 0; j < i; ++j)
                EXPECT_NE(owners[i], owners[j]);
            retained[i].Retain(owners[i]);
        }
        // The allocated guard must not replace or republish different owners.
        Shared->Allocate();
        for (uint32_t i = 0; i < 4; ++i)
            EXPECT_EQ(aliases[i]->m_pUserData, owners[i]);

        Shared->Free();
        Shared->Free();
        EXPECT_FALSE(Shared->m_bAllocated);
        EXPECT_EQ(g_pNormalizedCubeMap, nullptr);
        EXPECT_EQ(g_pScatterMap, nullptr);
        EXPECT_EQ(g_pghPhaseMap, nullptr);
        EXPECT_EQ(g_pRefractionMap, nullptr);
        for (uint32_t i = 0; i < 4; ++i)
        {
            EXPECT_EQ(aliases[i]->m_pUserData, nullptr);
            // Only this retained test reference remains: aliases never AddRef or Release.
            EXPECT_EQ(retained[i].Texture->AddRef(), 2u);
            EXPECT_EQ(retained[i].Texture->Release(), 1u);
        }
    }
}
