#include <Tests/EngineFixture.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Entry/ZRenderEntry.h>
#include <Glacier/Render/Material/ZRenderMaterialInstance.h>
#include <Glacier/Render/Material/ZRenderMaterialBufferD3D.h>
#include <Glacier/Render/Material/ZRenderMaterialClassesD3D.h>
#include <Glacier/Render/SRMaterialProperties.h>
#include <Glacier/Render/Object/ZRenderObject.h>
#include <Glacier/Render/Object/ZRenderObjectInstance.h>
#include <Glacier/Render/Object/ZRenderObjectWaterPatchD3D.h>
#include <Glacier/Render/Object/ZRenderObjectInstanceWaterPatchD3D.h>
#include <Glacier/Render/Light/SUpdateLightData.h>
#include <Glacier/Render/Light/ZRenderSoftwareLight.h>
#include <Glacier/Render/Material/ZRenderBinderContextD3DFX.h>
#include <Glacier/Render/Prim/SPrimLightOmni.h>
#include <Glacier/Render/Prim/SPrimLightSpot.h>
#include <Glacier/Render/Prim/SPrimObjectWaterPatch.h>
#include <Glacier/Render/ZDirect3DDevice.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZRenderContext.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>
#include <Glacier/Render/ZWaterManager.h>
#include <Glacier/Render/ZRD3DStaticVB.h>
#include <Glacier/Render/ZRD3DStaticIB.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <stdexcept>

namespace Glacier::WaterPatchRenderTestAccess
{
    void FillGeometry(float* destination, const void* source, const SWaterPatchInst& patch, const ZMatrix& objectToWorld);
}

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

namespace
{
    struct WaterPatchVertexSnapshot
    {
        float Pos[3];
        uint32_t Col;
        float Tex[2];
        float Tan[3];
        float Bin[3];
    };
    static_assert(sizeof(WaterPatchVertexSnapshot) == 0x30);
    static_assert(offsetof(WaterPatchVertexSnapshot, Col) == 0x0C);
    static_assert(offsetof(WaterPatchVertexSnapshot, Tex) == 0x10);
    static_assert(offsetof(WaterPatchVertexSnapshot, Tan) == 0x18);
    static_assert(offsetof(WaterPatchVertexSnapshot, Bin) == 0x24);

    template <typename T>
    void StoreWaterPatchField(SPrimObjectWaterPatch& prim, size_t offset, T value)
    {
        std::memcpy(reinterpret_cast<uint8_t*>(&prim) + offset, &value, sizeof(value));
    }

    float WaterPatchFloatFromBits(uint32_t bits)
    {
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    struct WaterPatchManagerScope
    {
        WaterPatchManagerScope() : Previous(g_pWaterManager) { g_pWaterManager = &Manager; }
        ~WaterPatchManagerScope()
        {
            g_pWaterManager = Previous;
            ZUniMemory::Free(Manager.m_pPatches);
            ZUniMemory::Free(Manager.m_pPatchLinearMem);
        }
        ZWaterManager Manager;
        ZWaterManager* Previous;
    };

    struct WaterPatchIndexScope
    {
        ~WaterPatchIndexScope() { Container.Release(); }
        ZRIndexContainer Container;
    };

    // Only these four fresh Shared fields are borrowed; no full renderer allocation is needed.
    struct WaterPatchBufferScope
    {
        WaterPatchBufferScope(ZSharedResourcesD3D* shared, ZDirect3DDevice* device,
            uint32_t vertexBytes, uint32_t indexCount)
            : Shared(shared), Vertices(vertexBytes), Indices(indexCount)
        {
            Vertices.m_Allocator.Reset(0x100, 0x100 + vertexBytes);
            Indices.m_Allocator.Reset(0x40, 0x40 + indexCount);
            Shared->m_pVertexAllocator = &Vertices;
            Shared->m_pIndexAllocator = &Indices;
            Shared->m_pSVB = ZUniMemory::New<ZRD3DStaticVB>(device,
                0x100 + vertexBytes + 16, 0, D3DPOOL_SYSTEMMEM);
            Shared->m_pSIB = ZUniMemory::New<ZRD3DStaticIB>(device,
                (0x40 + indexCount) * sizeof(uint16_t) + 16, 0, D3DPOOL_SYSTEMMEM);
        }
        ~WaterPatchBufferScope()
        {
            ZUniMemory::Delete(Shared->m_pSVB);
            ZUniMemory::Delete(Shared->m_pSIB);
            Shared->m_pSVB = nullptr;
            Shared->m_pSIB = nullptr;
            Shared->m_pVertexAllocator = nullptr;
            Shared->m_pIndexAllocator = nullptr;
        }
        ZSharedResourcesD3D* Shared;
        ZRX86AllocIf Vertices;
        ZRX86AllocIf Indices;
    };

    void ExpectWaterPatchGrid(ZSharedResourcesD3D* shared, SPrimObjectWaterPatch& prim,
        int xSegments, int zSegments, float xSize, float zSize, const ZVector3& origin,
        float uOffset, float vOffset, float uScale, float vScale)
    {
        // PC 0x4A16F0 reads these raw UV offsets. The local type's named tail disagrees;
        // do not make this regression depend on that unresolved type-database layout.
        StoreWaterPatchField(prim, 0x9C, uOffset);
        StoreWaterPatchField(prim, 0xA0, vOffset);
        StoreWaterPatchField(prim, 0xA4, uScale);
        StoreWaterPatchField(prim, 0xA8, vScale);

        NullReferenceDevice native;
        const HRESULT created = native.Create();
        if (FAILED(created))
            GTEST_SKIP() << "D3D9 NULLREF unavailable: " << static_cast<unsigned long>(created);
        ScopedRenderGlobal deviceGlobal(g_pd3dDevice);
        ScopedRenderGlobal primGlobal(g_apPrimHandleToPointerTable[0]);
        ZDirect3DDevice device(native.Device);
        g_pd3dDevice = &device;
        g_apPrimHandleToPointerTable[0] = &prim;

        const uint32_t vertexCount = (xSegments + 1) * (zSegments + 1);
        const uint32_t indexCount = xSegments * zSegments * 6;
        const uint32_t vertexBytes = vertexCount * sizeof(WaterPatchVertexSnapshot);
        WaterPatchBufferScope buffers(shared, &device, vertexBytes, indexCount);
        auto* vertexData = static_cast<uint8_t*>(shared->m_pSVB->LockedData());
        auto* indexData = static_cast<uint8_t*>(shared->m_pSIB->LockedData());
        ASSERT_NE(vertexData, nullptr);
        ASSERT_NE(indexData, nullptr);
        std::memset(vertexData, 0xCD, shared->m_pSVB->m_lLength);
        std::memset(indexData, 0xCD, shared->m_pSIB->m_lLength);
        ProjectionMaterial material;
        {
            ZRenderObjectWaterPatchD3D object(ZPrimHandle{0}, &material);
            ASSERT_NE(object.m_pSourceVertices, nullptr);

            ASSERT_EQ(object.m_VertexContainer.m_lNumVertices, vertexCount);
            EXPECT_EQ(object.m_VertexContainer.m_lVertexSize, 48u);
            EXPECT_EQ(object.m_VertexContainer.m_lVertexOffset, 0x100u);
            ASSERT_EQ(object.m_IndexContainer.m_lTotalIndexCount, indexCount);
            ASSERT_EQ(object.m_IndexContainer.m_lSubRangeCount, 1u);
            ASSERT_EQ(object.m_IndexContainer.m_pSubRanges, &object.m_IndexContainer.m_InlineSubRange);
            EXPECT_EQ(object.m_IndexContainer.m_pSubRanges[0].m_lIndexCount, indexCount);
            EXPECT_EQ(object.m_IndexContainer.m_pSubRanges[0].m_lIndexOffset, 0x40u);
            EXPECT_EQ(buffers.Vertices.m_Allocator.GetFreeTotal(), 0);
            EXPECT_EQ(buffers.Indices.m_Allocator.GetFreeTotal(), 0);

            const auto* source = reinterpret_cast<const uint8_t*>(object.m_pSourceVertices);
            EXPECT_NE(source, vertexData + 0x100);
            EXPECT_EQ(std::memcmp(vertexData + 0x100, source, vertexBytes), 0);
            const float xStep = xSize / xSegments;
            const float zStep = zSize / zSegments;
            const float uStep = uScale / xSegments;
            const float vStep = vScale / zSegments;
            float expectedZ = origin.z;
            float expectedV = vOffset;
            for (int z = 0; z <= zSegments; ++z)
            {
                float expectedX = origin.x;
                float expectedU = uOffset;
                for (int x = 0; x <= xSegments; ++x)
                {
                    SCOPED_TRACE(::testing::Message() << "vertex x=" << x << " z=" << z);
                    WaterPatchVertexSnapshot vertex;
                    std::memcpy(&vertex, source + (z * (xSegments + 1) + x) * sizeof(vertex), sizeof(vertex));
                    EXPECT_FLOAT_EQ(vertex.Pos[0], expectedX);
                    EXPECT_FLOAT_EQ(vertex.Pos[1], origin.y);
                    EXPECT_FLOAT_EQ(vertex.Pos[2], expectedZ);
                    EXPECT_EQ(vertex.Col, 0xFFFFFFFFu);
                    EXPECT_FLOAT_EQ(vertex.Tex[0], expectedU);
                    EXPECT_FLOAT_EQ(vertex.Tex[1], expectedV);
                    EXPECT_FLOAT_EQ(vertex.Tan[0], 1.0f);
                    EXPECT_FLOAT_EQ(vertex.Tan[1], 0.0f);
                    EXPECT_FLOAT_EQ(vertex.Tan[2], 0.0f);
                    EXPECT_FLOAT_EQ(vertex.Bin[0], 0.0f);
                    EXPECT_FLOAT_EQ(vertex.Bin[1], 0.0f);
                    EXPECT_FLOAT_EQ(vertex.Bin[2], 1.0f);
                    expectedX += xStep;
                    expectedU += uStep;
                }
                expectedZ += zStep;
                expectedV += vStep;
            }
            const auto* indices = reinterpret_cast<const uint16_t*>(indexData) + 0x40;
            uint32_t cursor = 0;
            for (int z = 0; z < zSegments; ++z)
            {
                for (int x = 0; x < xSegments; ++x)
                {
                    SCOPED_TRACE(::testing::Message() << "cell x=" << x << " z=" << z);
                    const uint16_t a = static_cast<uint16_t>(z * (xSegments + 1) + x);
                    const uint16_t b = a + 1;
                    const uint16_t c = a + xSegments + 1;
                    const uint16_t d = c + 1;
                    for (uint16_t expected : {a, b, c, c, b, d})
                        EXPECT_EQ(indices[cursor++], expected);
                }
            }
            EXPECT_EQ(cursor, indexCount);
            for (uint32_t i = 0; i < 0x100; ++i)
                EXPECT_EQ(vertexData[i], 0xCD);
            for (uint32_t i = 0; i < 0x40 * sizeof(uint16_t); ++i)
                EXPECT_EQ(indexData[i], 0xCD);
            for (uint32_t i = 0; i < 16; ++i)
            {
                EXPECT_EQ(vertexData[0x100 + vertexBytes + i], 0xCD);
                EXPECT_EQ(indexData[(0x40 + indexCount) * sizeof(uint16_t) + i], 0xCD);
            }
        }
        EXPECT_EQ(buffers.Vertices.m_Allocator.GetFreeTotal(), static_cast<int>(vertexBytes));
        EXPECT_EQ(buffers.Indices.m_Allocator.GetFreeTotal(), static_cast<int>(indexCount));
    }
}

namespace
{
    void ExpectWaterPatchLighting(ZSharedResourcesD3D* shared, bool highQuality)
    {
        NullReferenceDevice native;
        const HRESULT created = native.Create();
        if (FAILED(created))
            GTEST_SKIP() << "D3D9 NULLREF unavailable: " << static_cast<unsigned long>(created);
        ScopedRenderGlobal deviceGlobal(g_pd3dDevice);
        ScopedRenderGlobal primGlobal(g_apPrimHandleToPointerTable[0]);
        ScopedRenderGlobal scratch(ZRenderSoftwareLight::m_SSEArrays);
        ZDirect3DDevice device(native.Device);
        g_pd3dDevice = &device;
        SPrimObjectWaterPatch prim {};
        prim.m_iXSegs = 6;
        prim.m_iZSegs = 4;
        prim.m_fXSize = 12;
        prim.m_fZSize = 8;
        // Even an authored unlit primitive is forced through software lighting.
        prim.lDrawMode = 0x2000u;
        g_apPrimHandleToPointerTable[0] = &prim;
        constexpr uint32_t count = 35;
        const uint32_t colorStride = highQuality ? 12u : 4u;
        WaterPatchBufferScope buffers(shared, &device, count * (48u + colorStride), 6 * 4 * 6);
        auto* memory = static_cast<uint8_t*>(shared->m_pSVB->LockedData());
        ASSERT_NE(memory, nullptr);
        std::memset(memory, 0xCD, shared->m_pSVB->m_lLength);
        ProjectionMaterial material;
        ZRenderObjectWaterPatchD3D object(ZPrimHandle{0}, &material);
        auto* source = static_cast<WaterPatchVertexSnapshot*>(object.m_pSourceVertices);
        for (uint32_t i = 0; i < count; ++i)
            source[i].Col = (uint32_t(100 + i) << 24) | (uint32_t(120 + i) << 16)
                | (uint32_t(80 + i) << 8) | uint32_t(40 + i);
        WaterPatchManagerScope waterManager;
        ZRenderObjectInstanceWaterPatchD3D instance(&object, nullptr, highQuality);
        EXPECT_EQ(waterManager.Manager.m_iNumPatches, 1);
        ASSERT_NE(instance.m_pWaterPatch, nullptr);
        EXPECT_EQ(instance.m_pWaterPatch->pKey, &instance);
        ASSERT_EQ(instance.m_VertexContainer.m_lNumVertices, count);
        EXPECT_EQ(instance.m_VertexContainer.m_lVertexSize, colorStride);
        SUpdateLightData light {};
        light.lType = 3;
        light.lLightControl = 4; // Ambient-only HQ path, no direction contribution.
        for (int lane = 0; lane < 4; ++lane)
        {
            light.SSE.cRed1[lane] = 0.4f;
            light.SSE.cGreen1[lane] = 0.6f;
            light.SSE.cBlue1[lane] = 0.8f;
        }
        instance.UpdateLight(&light, 1);
        const auto* colors = reinterpret_cast<const uint32_t*>(memory + instance.m_VertexContainer.m_lVertexOffset);
        const auto expectChannel = [](uint32_t color, int shift, double expected)
        {
            EXPECT_NEAR((color >> shift) & 0xFFu, expected, 1.0);
        };
        for (uint32_t i = 0; i < count; ++i)
        {
            SCOPED_TRACE(i);
            const uint32_t diffuse = colors[i * (highQuality ? 3 : 1)];
            expectChannel(diffuse, 24, (100 + i) * 0.5);
            const uint32_t litColor = highQuality ? colors[3 * i + 2] : diffuse;
            expectChannel(litColor, 16, (120 + i) * 0.5 * 0.4);
            expectChannel(litColor, 8, (80 + i) * 0.5 * 0.6);
            expectChannel(litColor, 0, (40 + i) * 0.5 * 0.8);
            if (highQuality)
            {
                EXPECT_EQ(diffuse & 0xFFFFFFu, 0u);
                EXPECT_EQ(colors[3 * i + 1], 0x007F7F7Fu);
                expectChannel(litColor, 24, (100 + i) * 0.5);
            }
        }
        instance.UpdateLight(nullptr, 0);
        for (uint32_t i = 0; i < count; ++i)
        {
            EXPECT_EQ(colors[i * (highQuality ? 3 : 1)] & 0xFFFFFFu, 0u);
            if (highQuality)
                EXPECT_EQ(colors[3 * i + 2] & 0xFFFFFFu, 0u);
        }
        const uint32_t end = instance.m_VertexContainer.m_lVertexOffset + count * colorStride;
        for (uint32_t i = 0; i < 16; ++i)
            EXPECT_EQ(memory[end + i], 0xCD);
    }
}

TEST_F(MaterialLightingPipelineTest, WaterPatchSoftwareLightUsesAuthoredColorAcross32VertexChunks)
{
    ExpectWaterPatchLighting(Shared, false);
}

TEST_F(MaterialLightingPipelineTest, WaterPatchHQLightAllocatesAndWritesDiffuseDirectionAmbient)
{
    ExpectWaterPatchLighting(Shared, true);
}

TEST_F(MaterialLightingPipelineTest, WaterPatchGeometryWithoutRipplesWritesFlatNormalAndZeroHeightOnly)
{
    SWaterPatchInst patch {};
    patch.iXsegs = 2;
    patch.iZsegs = 1;
    patch.fSegSizeX = 2;
    patch.fSegSizeZ = 3;
    patch.fYPos = 100;
    patch.pSineWaves[0].fAmplitude = 1000; // Not consumed by PC 0x4A1DA0.
    WaterPatchVertexSnapshot source[6] {};
    for (auto& vertex : source)
    {
        vertex.Pos[1] = 37;
        vertex.Col = 0x12345678u;
        vertex.Tex[0] = 0.25f;
    }
    WaterPatchVertexSnapshot before[6];
    std::memcpy(before, source, sizeof(source));
    ZMatrix transform;
    transform.m0.Reset();
    transform.p0 = ZVector3(100, 20, 200);
    float output[6 * 4 + 4];
    for (float& value : output)
        value = -999.0f;
    WaterPatchRenderTestAccess::FillGeometry(output, source, patch, transform);
    for (int i = 0; i < 6; ++i)
    {
        EXPECT_FLOAT_EQ(output[4 * i], 0);
        EXPECT_FLOAT_EQ(output[4 * i + 1], 1);
        EXPECT_FLOAT_EQ(output[4 * i + 2], 0);
        EXPECT_FLOAT_EQ(output[4 * i + 3], 0);
    }
    EXPECT_EQ(std::memcmp(source, before, sizeof(source)), 0);
    for (int i = 24; i < 28; ++i)
        EXPECT_FLOAT_EQ(output[i], -999);
}

TEST_F(MaterialLightingPipelineTest, WaterPatchGeometryUsesWorldRippleFrequencyPhaseAndPCDerivative)
{
    SWaterPatchInst patch {};
    patch.iXsegs = 2;
    patch.iZsegs = 1;
    patch.fSegSizeX = 2;
    patch.fSegSizeZ = 3;
    patch.fXPos = 100;
    patch.fZPos = 200;
    SWaterRippleInst ripple {};
    ripple.fXCenter = 101;
    ripple.fZCenter = 201;
    ripple.fRadius = 2.5f;
    ripple.fOneOverRadius = 1.0f / ripple.fRadius;
    ripple.fAmplitude = 2;
    ripple.fFrequency = 0.7f;
    ripple.fPhase = 0.4f;
    ripple.fWaveLength = 100; // PC consumes the already-computed frequency.
    patch.iRipples = 1;
    patch.ripples[0] = &ripple;
    WaterPatchVertexSnapshot source[6] {};
    for (int z = 0; z < 2; ++z)
        for (int x = 0; x < 3; ++x)
        {
            source[z * 3 + x].Pos[0] = 2.0f * x;
            source[z * 3 + x].Pos[1] = 37;
            source[z * 3 + x].Pos[2] = 3.0f * z;
        }
    ZMatrix transform;
    transform.m0.Reset();
    transform.p0 = ZVector3(100, 20, 200);
    float output[24] {};
    WaterPatchRenderTestAccess::FillGeometry(output, source, patch, transform);
    for (int z = 0; z < 2; ++z)
        for (int x = 0; x < 3; ++x)
        {
            SCOPED_TRACE(::testing::Message() << x << "," << z);
            const int i = z * 3 + x;
            const double dx = 2 * x - 1;
            const double dz = 3 * z - 1;
            const double distance = std::sqrt(dx * dx + dz * dz);
            const bool inside = distance < 2.5;
            const double amplitude = (1.0 - distance * ripple.fOneOverRadius) * 2.0;
            const double phase = distance * ripple.fFrequency + ripple.fPhase;
            const double slope = amplitude * ripple.fFrequency * std::cos(phase);
            EXPECT_NEAR(output[4 * i], inside ? dx / distance * slope : 0.0, 0.00001);
            EXPECT_FLOAT_EQ(output[4 * i + 1], 1);
            EXPECT_NEAR(output[4 * i + 2], inside ? dz / distance * slope : 0.0, 0.00001);
            EXPECT_NEAR(output[4 * i + 3], inside ? amplitude * std::sin(phase) : 0.0, 0.00001);
            EXPECT_FLOAT_EQ(source[i].Pos[1], 37);
        }
}

TEST_F(MaterialLightingPipelineTest, WaterPatchObjectPrefixMatchesM00RawOffsets)
{
    EXPECT_EQ(sizeof(SPrimObject), 0x28u);
    EXPECT_EQ(offsetof(SPrimObjectWaterPatch, m_iXSegs), 0x28u);
    EXPECT_EQ(offsetof(SPrimObjectWaterPatch, m_iZSegs), 0x2Cu);
    EXPECT_EQ(offsetof(SPrimObjectWaterPatch, m_fXSize), 0x30u);
    EXPECT_EQ(offsetof(SPrimObjectWaterPatch, m_fZSize), 0x34u);
    EXPECT_EQ(offsetof(SPrimObjectWaterPatch, m_vPos), 0x38u);
    EXPECT_EQ(offsetof(ZRenderObjectWaterPatchD3D, m_pSourceVertices), 0x10u);
}

TEST_F(MaterialLightingPipelineTest, WaterPatchM00RawRecordBuilds64RetainedVerticesAnd294Indices)
{
    SPrimObjectWaterPatch prim{};
    StoreWaterPatchField(prim, 0x28, int32_t{7});
    StoreWaterPatchField(prim, 0x2C, int32_t{7});
    StoreWaterPatchField(prim, 0x30, 15000.0f);
    StoreWaterPatchField(prim, 0x34, 15000.0f);
    StoreWaterPatchField(prim, 0x38, uint32_t{0xC5BF95C4});
    StoreWaterPatchField(prim, 0x3C, uint32_t{0});
    StoreWaterPatchField(prim, 0x40, uint32_t{0xC4264BF0});
    const ZVector3 origin(WaterPatchFloatFromBits(0xC5BF95C4), 0.0f,
        WaterPatchFloatFromBits(0xC4264BF0));
    ExpectWaterPatchGrid(Shared, prim, 7, 7, 15000.0f, 15000.0f, origin,
        0.0f, 0.0f, 1.0f, 1.0f);
}

TEST_F(MaterialLightingPipelineTest, WaterPatchAsymmetricGridPreservesOriginUVColorAndTriangleWinding)
{
    SPrimObjectWaterPatch prim{};
    StoreWaterPatchField(prim, 0x28, int32_t{3});
    StoreWaterPatchField(prim, 0x2C, int32_t{2});
    StoreWaterPatchField(prim, 0x30, 10.0f);
    StoreWaterPatchField(prim, 0x34, 13.0f);
    StoreWaterPatchField(prim, 0x38, -12.25f);
    StoreWaterPatchField(prim, 0x3C, 8.5f);
    StoreWaterPatchField(prim, 0x40, -31.0f);
    ExpectWaterPatchGrid(Shared, prim, 3, 2, 10.0f, 13.0f, ZVector3(-12.25f, 8.5f, -31.0f),
        1.25f, -2.5f, 3.5f, -7.0f);
}

TEST_F(MaterialLightingPipelineTest, WaterPatchGridDoesNotTruncateIndexCountTo16Bits)
{
    // 12513 vertices still fit 16-bit indices; their 73728 index entries do not.
    SPrimObjectWaterPatch prim{};
    StoreWaterPatchField(prim, 0x28, int32_t{128});
    StoreWaterPatchField(prim, 0x2C, int32_t{96});
    StoreWaterPatchField(prim, 0x30, 256.0f);
    StoreWaterPatchField(prim, 0x34, 384.0f);
    ExpectWaterPatchGrid(Shared, prim, 128, 96, 256.0f, 384.0f, ZVector3(0, 0, 0),
        0.5f, -0.25f, 4.0f, 3.0f);
}

TEST_F(MaterialLightingPipelineTest, WaterPatchCountOnlyIndexCreateKeeps32BitCountAndReleasesAllocation)
{
    constexpr uint32_t count = 0x10003;
    ZRX86AllocIf allocator(count);
    allocator.m_Allocator.Reset(0x100, 0x100 + count);
    {
        WaterPatchIndexScope indices;
        indices.Container.Create(count, &allocator, 0x42u);
        ASSERT_EQ(indices.Container.m_pSubRanges, &indices.Container.m_InlineSubRange);
        EXPECT_EQ(indices.Container.m_lSubRangeCount, 1u);
        EXPECT_EQ(indices.Container.m_lTotalIndexCount, count);
        EXPECT_EQ(indices.Container.m_lFlags, 0x42u);
        EXPECT_EQ(indices.Container.m_pAllocator, &allocator);
        EXPECT_EQ(indices.Container.m_InlineSubRange.m_lIndexCount, count);
        EXPECT_EQ(indices.Container.m_InlineSubRange.m_lIndexOffset, 0x100u);
        EXPECT_EQ(allocator.m_Allocator.GetFreeTotal(), 0);
    }
    EXPECT_EQ(allocator.m_Allocator.GetFreeTotal(), static_cast<int>(count));
}

TEST_F(MaterialLightingPipelineTest, WaterPatchCountOnlyIndexCreateExhaustionLeavesAllocatorUnchanged)
{
    ZRX86AllocIf allocator(8);
    allocator.m_Allocator.Reset(0x100, 0x108);
    WaterPatchIndexScope indices;
    indices.Container.Create(uint32_t{9}, &allocator, 0x21u);
    EXPECT_EQ(indices.Container.m_pSubRanges, nullptr);
    EXPECT_EQ(indices.Container.m_lSubRangeCount, 1u);
    EXPECT_EQ(indices.Container.m_lTotalIndexCount, 9u);
    EXPECT_EQ(indices.Container.m_lFlags, 0x21u);
    EXPECT_EQ(indices.Container.m_pAllocator, &allocator);
    EXPECT_EQ(indices.Container.m_InlineSubRange.m_lIndexOffset, 0u);
    indices.Container.Release();
    EXPECT_EQ(allocator.m_Allocator.GetFreeTotal(), 8);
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
