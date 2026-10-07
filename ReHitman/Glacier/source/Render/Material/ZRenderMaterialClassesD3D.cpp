#include <Glacier/Render/Material/ZRenderMaterialClassesD3D.h>
#include <Glacier/Render/Material/ZRenderMaterialSubClassesD3D.h>


namespace Glacier
{
    namespace
    {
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

    // ------------------------------------------------------------- Standard

    ZRenderMaterialClassStandardD3D::ZRenderMaterialClassStandardD3D()
    {
        m_pszName = "Standard";
        m_pszType = "Standard";

        // TODO: Finish me after the D3DVERTEXELEMENT9 tables (PC .rdata
        // 0x765368/0x765320, 0x7652C8/0x765280, 0x7651F8/0x765188, 0x765148,
        // 0x765100) are reversed and ZDirect3DDevice::CreateVertexDeclaration
        // is implemented — PC 0x49EC40 fills the five declarations from them
        // depending on ZSharedResourcesD3D::g_pInstance->m_lShaderQuality >= 2.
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
        ZFactoryProducer<ZRenderMaterialClassD3D, ZRenderMaterialClassWaterPatchD3D> s_WaterPatchProducer("WaterPatchMaterial", {});
    }
}
