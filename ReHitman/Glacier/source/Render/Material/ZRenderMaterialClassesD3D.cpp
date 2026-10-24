#include <Glacier/Render/Material/ZRenderMaterialClassesD3D.h>
#include <Glacier/Render/Material/ZRenderMaterialSubClassesD3D.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/ZDirect3DDevice.h>
#include <Glacier/Render/ZRD3DStaticIB.h>
#include <Glacier/Render/ZSharedResourcesD3D.h>


namespace Glacier
{
    namespace
    {
        const D3DVERTEXELEMENT9 s_aOldMeshWeightedDecl[] =
        {
            { 0, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, 12, D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0 },
            { 0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0 },
            { 0, 28, D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
            { 0, 40, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            { 0, 44, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            D3DDECL_END()
        };

        const D3DVERTEXELEMENT9 s_aSpritesArrayDecl[] =
        {
            { 0, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            { 0, 16, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            D3DDECL_END()
        };

        const D3DVERTEXELEMENT9 s_aStandardMeshDecl[] =
        {
            { 0, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
            { 0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 1 },
            { 0, 20, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            { 0, 28, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0 },
            { 0, 32, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0 },
            { 0, 36, D3DDECLTYPE_SHORT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1 },
            { 1, 0,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            D3DDECL_END()
        };

        const D3DVERTEXELEMENT9 s_aStandardMeshRigidDecl[] =
        {
            { 0, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
            { 0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 1 },
            { 0, 20, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            { 0, 28, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0 },
            { 0, 32, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0 },
            { 0, 36, D3DDECLTYPE_SHORT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1 },
            { 0, 40, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            D3DDECL_END()
        };

        const D3DVERTEXELEMENT9 s_aStandardMeshWeightedDecl[] =
        {
            { 0, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
            { 0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            { 0, 20, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            { 0, 28, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0 },
            { 0, 32, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0 },
            { 0, 36, D3DDECLTYPE_SHORT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1 },
            D3DDECL_END()
        };

        const D3DVERTEXELEMENT9 s_aStandardMeshTweenedDecl[] =
        {
            { 0, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
            { 0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 1 },
            { 0, 20, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            { 0, 28, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0 },
            { 0, 32, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0 },
            { 1, 0,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            { 2, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 1 },
            { 2, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 1 },
            { 2, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 3 },
            { 2, 28, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 1 },
            { 2, 32, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 1 },
            { 3, 0,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 2 },
            D3DDECL_END()
        };

        const D3DVERTEXELEMENT9 s_aStandardMeshWeightedExtraDecl[] =
        {
            { 0, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, 12, D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDWEIGHT, 0 },
            { 0, 24, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BLENDINDICES, 0 },
            { 0, 28, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
            { 0, 32, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            { 0, 36, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            { 0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0 },
            { 0, 48, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0 },
            D3DDECL_END()
        };

        // PC 0x765368: source color is COLOR3; the lighting stream supplies COLOR0..2.
        const D3DVERTEXELEMENT9 s_aStandardMeshHQDecl[] =
        {
            { 0, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
            { 0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 3 },
            { 0, 20, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            { 0, 28, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0 },
            { 0, 32, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0 },
            { 0, 36, D3DDECLTYPE_SHORT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1 },
            { 1, 0,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            { 1, 4,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 1 },
            { 1, 8,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 2 },
            D3DDECL_END()
        };

        // PC 0x7652C8: interleaved counterpart of the same HQ lighting format.
        const D3DVERTEXELEMENT9 s_aStandardMeshInterleavedHQDecl[] =
        {
            { 0, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
            { 0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 3 },
            { 0, 20, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            { 0, 28, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0 },
            { 0, 32, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0 },
            { 0, 36, D3DDECLTYPE_SHORT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 1 },
            { 0, 40, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            { 0, 44, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 1 },
            { 0, 48, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 2 },
            D3DDECL_END()
        };

        // PC 0x7651F8: current/next geometry and lighting streams for tweened meshes.
        const D3DVERTEXELEMENT9 s_aStandardMeshTweenedHQDecl[] =
        {
            { 0, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0 },
            { 0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 0 },
            { 0, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 3 },
            { 0, 20, D3DDECLTYPE_FLOAT2,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TEXCOORD, 0 },
            { 0, 28, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 0 },
            { 0, 32, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 0 },
            { 1, 0,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0 },
            { 1, 4,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 1 },
            { 1, 8,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 2 },
            { 2, 0,  D3DDECLTYPE_FLOAT3,   D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 1 },
            { 2, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_NORMAL, 1 },
            { 2, 16, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 7 },
            { 2, 28, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_TANGENT, 1 },
            { 2, 32, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_BINORMAL, 1 },
            { 3, 0,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 4 },
            { 3, 4,  D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 5 },
            D3DDECL_END()
        };

        // Each family member is the shared ZRenderMaterialSubClassD3D storage
        // with the family vtable (PC creators stamp the base Ctor and swap the
        // vftable, e.g. Fur 0x49F5E0).
        template <typename T>
        T* CreateFamilySubClass(const char* pszSubClassName, ZRenderMaterialClassD3D* pMaterialClass, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags)
        {
            return ZUniMemory::New<T>(
                pszSubClassName,
                pMaterialClass,
                static_cast<uint16_t>(lObjectType),
                static_cast<uint16_t>(lObjectSubType),
                lMaterialFlags);
        }
    }

    // ------------------------------------------------------------------ Old

    ZRenderMaterialClassOldD3D::ZRenderMaterialClassOldD3D()
    {
        m_pszName = "Old";
        m_pszType = "Old";
    }

    ZRenderMaterialSubClass* ZRenderMaterialClassOldD3D::CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags)
    {
        if (lObjectType != 8u) // PTMESH
        {
            return nullptr;
        }

        switch (lObjectSubType)
        {
        case 0u:
        case 1u: // OldMesh
            return CreateFamilySubClass<ZRenderMaterialSubClassOldMeshD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        case 2u: // OldMeshRigid
            return CreateFamilySubClass<ZRenderMaterialSubClassOldMeshRigidD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        case 3u: // OldMeshWeighted
            return CreateFamilySubClass<ZRenderMaterialSubClassOldMeshWeightedD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        default:
            return nullptr;
        }
    }

    ZRenderMaterialSubClassOldMeshWeightedD3D::ZRenderMaterialSubClassOldMeshWeightedD3D(
        const char* pszName, ZRenderMaterialClass* pMaterialClass,
        uint16_t lObjectType, uint16_t lObjectSubType, uint32_t lMaterialFlags)
        : ZRenderMaterialSubClassOldMeshD3D(pszName, pMaterialClass, lObjectType, lObjectSubType, lMaterialFlags)
    {
        g_pd3dDevice->CreateVertexDeclaration(s_aOldMeshWeightedDecl, &m_pVertexDeclaration);
    }

    ZRenderMaterialSubClassOldMeshWeightedD3D::~ZRenderMaterialSubClassOldMeshWeightedD3D()
    {
        m_pVertexDeclaration->Release();
    }

    uint32_t ZRenderMaterialSubClassOldMeshWeightedD3D::Begin(uint32_t lLayerIndex, const ZRenderContext* pCtx)
    {
        const uint32_t lPasses = ZRenderMaterialSubClassD3D::Begin(lLayerIndex, pCtx);
        if (lPasses)
        {
            g_pd3dDevice->SetIndices(ZSharedResourcesD3D::g_pInstance->m_pSIB->Interface());
            g_pd3dDevice->SetVertexDeclaration(m_pVertexDeclaration);
        }
        return lPasses;
    }

    // -------------------------------------------------------------- Sprites

    ZRenderMaterialClassSpritesD3D::ZRenderMaterialClassSpritesD3D()
    {
        m_pszName = "Sprites";
        m_pszType = "Sprites";
    }

    ZRenderMaterialSubClass* ZRenderMaterialClassSpritesD3D::CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags)
    {
        ZASSERT(lObjectType == 2u); // PTSPRITES

        switch (lObjectSubType)
        {
        case 1u: // Array
        case 5u: // ArrayUV
        case 6u: // ArrayRaw
        case 7u: // ArrayParticle
            return CreateFamilySubClass<ZRenderMaterialSubClassSpritesArrayD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        case 3u: // ArrayBox (PC: SpritesArraySnow)
            return CreateFamilySubClass<ZRenderMaterialSubClassSpritesArraySnowD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        case 4u: // ArrayBoxScale (PC: SpritesArrayRain)
            return CreateFamilySubClass<ZRenderMaterialSubClassSpritesArrayRainD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        default:
            return nullptr;
        }
    }

    ZRenderMaterialSubClassSpritesArrayD3D::ZRenderMaterialSubClassSpritesArrayD3D(
        const char* pszName, ZRenderMaterialClass* pMaterialClass,
        uint16_t lObjectType, uint16_t lObjectSubType, uint32_t lMaterialFlags)
        : ZRenderMaterialSubClassD3D(pszName, pMaterialClass, lObjectType, lObjectSubType, lMaterialFlags)
        , m_pVertexDeclaration(nullptr)
    {
        g_pd3dDevice->CreateVertexDeclaration(s_aSpritesArrayDecl, &m_pVertexDeclaration);
    }

    ZRenderMaterialSubClassSpritesArrayD3D::~ZRenderMaterialSubClassSpritesArrayD3D()
    {
        if (m_pVertexDeclaration)
        {
            m_pVertexDeclaration->Release();
            m_pVertexDeclaration = nullptr;
        }
    }

    uint32_t ZRenderMaterialSubClassSpritesArrayD3D::Begin(uint32_t lLayerIndex, const ZRenderContext* pCtx)
    {
        const uint32_t lPasses = ZRenderMaterialSubClassD3D::Begin(lLayerIndex, pCtx);
        if (lPasses)
            g_pd3dDevice->SetVertexDeclaration(m_pVertexDeclaration);
        return lPasses;
    }

    // ------------------------------------------------------------- Standard

    ZRenderMaterialClassStandardD3D::ZRenderMaterialClassStandardD3D()
    {
        m_pszName = "Standard";
        m_pszType = "Standard";

        m_bHighQualityShaders = ZSharedResourcesD3D::g_pInstance->m_lShaderQuality >= ZSharedResourcesD3D::SHADERQUALITY_HIGH;
        g_pd3dDevice->CreateVertexDeclaration(m_bHighQualityShaders ? s_aStandardMeshHQDecl : s_aStandardMeshDecl,
            reinterpret_cast<IDirect3DVertexDeclaration9**>(&m_pVertexDeclarations[0]));
        g_pd3dDevice->CreateVertexDeclaration(m_bHighQualityShaders ? s_aStandardMeshInterleavedHQDecl : s_aStandardMeshRigidDecl,
            reinterpret_cast<IDirect3DVertexDeclaration9**>(&m_pVertexDeclarations[1]));
        g_pd3dDevice->CreateVertexDeclaration(m_bHighQualityShaders ? s_aStandardMeshTweenedHQDecl : s_aStandardMeshTweenedDecl,
            reinterpret_cast<IDirect3DVertexDeclaration9**>(&m_pVertexDeclarations[2]));
        g_pd3dDevice->CreateVertexDeclaration(s_aStandardMeshWeightedDecl,
            reinterpret_cast<IDirect3DVertexDeclaration9**>(&m_pVertexDeclarations[3]));
        g_pd3dDevice->CreateVertexDeclaration(s_aStandardMeshWeightedExtraDecl,
            reinterpret_cast<IDirect3DVertexDeclaration9**>(&m_pVertexDeclarations[4]));
    }

    ZRenderMaterialSubClass* ZRenderMaterialClassStandardD3D::CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags)
    {
        if (lObjectType != 8u) // PTMESH
        {
            return nullptr;
        }

        switch (lObjectSubType)
        {
        case 0u:
        case 1u: // StandardMesh
            return CreateFamilySubClass<ZRenderMaterialSubClassStandardMeshD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        case 2u: // StandardMeshRigid
            return CreateFamilySubClass<ZRenderMaterialSubClassStandardMeshRigidD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        case 3u: // StandardMeshWeighted
            return CreateFamilySubClass<ZRenderMaterialSubClassStandardMeshWeightedD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        default:
            return nullptr;
        }
    }

    ZRenderMaterialSubClassStandardMeshD3D::ZRenderMaterialSubClassStandardMeshD3D(
        const char* pszName, ZRenderMaterialClass* pMaterialClass,
        uint16_t lObjectType, uint16_t lObjectSubType, uint32_t lMaterialFlags)
        : ZRenderMaterialSubClassD3D(pszName, pMaterialClass, lObjectType, lObjectSubType, lMaterialFlags)
        , m_bVertexDeclarationSet(false)
    {
    }

    uint32_t ZRenderMaterialSubClassStandardMeshD3D::Begin(uint32_t lLayerIndex, const ZRenderContext* pCtx)
    {
        const uint32_t lPasses = ZRenderMaterialSubClassD3D::Begin(lLayerIndex, pCtx);
        if (lPasses && !m_bVertexDeclarationSet)
        {
            auto* pMaterialClass = static_cast<ZRenderMaterialClassStandardD3D*>(m_pMaterialClass);
            IDirect3DVertexDeclaration9* pVertexDeclaration = nullptr;
            switch (m_lObjectSubType)
            {
            case 0u:
            case 2u:
                pVertexDeclaration = static_cast<IDirect3DVertexDeclaration9*>(
                    pMaterialClass->m_pVertexDeclarations[0]);
                break;
            case 1u:
                pVertexDeclaration = static_cast<IDirect3DVertexDeclaration9*>(
                    pMaterialClass->m_pVertexDeclarations[2]);
                break;
            default:
                ZASSERT(false);
                break;
            }

            g_pd3dDevice->SetIndices(ZSharedResourcesD3D::g_pInstance->m_pSIB->Interface());
            g_pd3dDevice->SetVertexDeclaration(pVertexDeclaration);
            m_bVertexDeclarationSet = true;
        }
        return lPasses;
    }

    void ZRenderMaterialSubClassStandardMeshD3D::End()
    {
        ZRenderMaterialSubClass::End();
        m_bVertexDeclarationSet = false;
    }

    uint32_t ZRenderMaterialSubClassStandardMeshRigidD3D::Begin(uint32_t lLayerIndex, const ZRenderContext* pCtx)
    {
        const uint32_t lPasses = ZRenderMaterialSubClassD3D::Begin(lLayerIndex, pCtx);
        if (lPasses)
        {
            auto* pMaterialClass = static_cast<ZRenderMaterialClassStandardD3D*>(m_pMaterialClass);
            g_pd3dDevice->SetIndices(ZSharedResourcesD3D::g_pInstance->m_pSIB->Interface());
            g_pd3dDevice->SetVertexDeclaration(
                static_cast<IDirect3DVertexDeclaration9*>(pMaterialClass->m_pVertexDeclarations[3]));
        }
        return lPasses;
    }

    uint32_t ZRenderMaterialSubClassStandardMeshWeightedD3D::Begin(uint32_t lLayerIndex, const ZRenderContext* pCtx)
    {
        const uint32_t lPasses = ZRenderMaterialSubClassD3D::Begin(lLayerIndex, pCtx);
        if (lPasses)
        {
            auto* pMaterialClass = static_cast<ZRenderMaterialClassStandardD3D*>(m_pMaterialClass);
            g_pd3dDevice->SetIndices(ZSharedResourcesD3D::g_pInstance->m_pSIB->Interface());
            g_pd3dDevice->SetVertexDeclaration(
                static_cast<IDirect3DVertexDeclaration9*>(pMaterialClass->m_pVertexDeclarations[4]));
        }
        return lPasses;
    }

    // ------------------------------------------------------------------ Fur

    ZRenderMaterialClassFurD3D::ZRenderMaterialClassFurD3D()
    {
        m_pszName = "Fur";
        m_pszType = "Fur";

        // TODO: Finish me after the D3DVERTEXELEMENT9 tables (PC .rdata
        // 0x7656C8/0x765680, 0x765628/0x7655E0, 0x765558/0x7654E8, 0x7654A8,
        // 0x765460) are reversed — PC 0x49FC90, same shader-quality split as
        // Standard.
    }

    ZRenderMaterialSubClass* ZRenderMaterialClassFurD3D::CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags)
    {
        if (lObjectType == 8u && lObjectSubType == 3u) // PTMESH, Weighted
        {
            return CreateFamilySubClass<ZRenderMaterialSubClassFurD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        }

        return nullptr;
    }

    // --------------------------------------------------------- StaticShadow

    ZRenderMaterialClassStaticShadowD3D::ZRenderMaterialClassStaticShadowD3D()
    {
        m_pszName = "StaticShadow";
        m_pszType = "StaticShadow";
    }

    ZRenderMaterialSubClass* ZRenderMaterialClassStaticShadowD3D::CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags)
    {
        if (lObjectType == 8u && lObjectSubType == 0u) // PTMESH
        {
            return CreateFamilySubClass<ZRenderMaterialSubClassStaticShadowMeshD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        }

        return nullptr;
    }

    // -------------------------------------------------------------- Scatter

    ZRenderMaterialClassScatterD3D::ZRenderMaterialClassScatterD3D()
    {
        m_pszName = "ScatterMaterial";
        m_pszType = "ScatterMaterial";
    }

    ZRenderMaterialSubClass* ZRenderMaterialClassScatterD3D::CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags)
    {
        if (lObjectType == 8u && lObjectSubType == 0u) // PTMESH
        {
            return CreateFamilySubClass<ZRenderMaterialSubClassScatterD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        }

        return nullptr;
    }

    // ----------------------------------------------------------- WaterPatch

    ZRenderMaterialClassWaterPatchD3D::ZRenderMaterialClassWaterPatchD3D()
    {
        m_pszName = "WaterPatchMaterial";
        m_pszType = "WaterPatchMaterial";
    }

    ZRenderMaterialSubClass* ZRenderMaterialClassWaterPatchD3D::CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags)
    {
        if (lObjectType == 8u && lObjectSubType == 0u) // PTMESH
        {
            return CreateFamilySubClass<ZRenderMaterialSubClassWaterPatchD3D>(pszSubClassName, this, lObjectType, lObjectSubType, lMaterialFlags);
        }

        return nullptr;
    }

    // ------------------------------------------------------------ Producers

    namespace
    {
        // File-scope producers with dynamic initializers, exactly like the
        // PC/KL1 binaries (`dynamic initializer for 'ZRenderMaterialClass*
        // Producer'`): each registers itself into the class factory at startup.
        ZFactoryProducer<ZRenderMaterialClassD3D, ZRenderMaterialClassOldD3D> s_OldProducer("Old", {});
        ZFactoryProducer<ZRenderMaterialClassD3D, ZRenderMaterialClassSpritesD3D> s_SpritesProducer("Sprites", {});
        ZFactoryProducer<ZRenderMaterialClassD3D, ZRenderMaterialClassStandardD3D> s_StandardProducer("Standard", {});
        ZFactoryProducer<ZRenderMaterialClassD3D, ZRenderMaterialClassFurD3D> s_FurProducer("Fur", {});
        ZFactoryProducer<ZRenderMaterialClassD3D, ZRenderMaterialClassStaticShadowD3D> s_StaticShadowProducer("StaticShadow", {});
        ZFactoryProducer<ZRenderMaterialClassD3D, ZRenderMaterialClassScatterD3D> s_ScatterProducer("ScatterMaterial", {});
        // PC producer 0x7F7F3C uses WaterSurface; the created class' internal type is WaterPatchMaterial.
        ZFactoryProducer<ZRenderMaterialClassD3D, ZRenderMaterialClassWaterPatchD3D> s_WaterPatchProducer("WaterSurface", {});
    }
}
