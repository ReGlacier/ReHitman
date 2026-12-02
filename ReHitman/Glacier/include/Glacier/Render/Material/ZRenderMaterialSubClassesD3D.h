#pragma once

#include <Glacier/Render/Material/ZRenderMaterialSubClassD3D.h>
#include <Glacier/Render/Prim/ZPrimAccessOldMeshD3D.h>
#include <Glacier/Render/Prim/ZPrimAccessStandardMeshD3D.h>
#include <Glacier/Render/Prim/ZPrimAccessStandardWeightedMeshD3D.h>
#include <Glacier/Render/Object/ZRenderObjectOldMeshD3D.h>
#include <Glacier/Render/Object/ZRenderObjectOldMeshRigidD3D.h>
#include <Glacier/Render/Object/ZRenderObjectOldMeshWeightedD3D.h>
#include <Glacier/Render/Object/ZRenderObjectStandardMeshD3D.h>
#include <Glacier/Render/Object/ZRenderObjectStandardMeshRigidD3D.h>
#include <Glacier/Render/Object/ZRenderObjectStandardMeshWeightedD3D.h>
#include <Glacier/Render/Object/ZRenderObjectSpritesArrayD3D.h>
#include <Glacier/Render/Object/ZRenderObjectSpritesArraySnowD3D.h>
#include <Glacier/Render/Object/ZRenderObjectSpritesArrayRainD3D.h>
#include <Glacier/Render/Object/ZRenderObjectStaticShadowMeshD3D.h>
#include <Glacier/Render/Object/ZRenderObjectScatterD3D.h>
#include <Glacier/Render/Object/ZRenderObjectWaterPatchD3D.h>
#include <Glacier/Render/Object/ZRenderObjectFurD3D.h>

namespace Glacier
{
    // The concrete material sub-class families. On PC each family member is the
    // shared ZRenderMaterialSubClassD3D storage with a family vtable stamped on
    // top (PC Fur creator 0x49F5E0: base Ctor + vftable swap), and implements
    // CreateRenderObject by constructing the matching ZRenderObject*D3D.

#define GLACIER_MATERIAL_SUB_CLASS_CREATOR(ObjectClass)                                              \
    ZRenderObject* CreateRenderObject(const ZPrimHandle& hPrim, ZRenderMaterialInstance* pMaterial)  \
        override                                                                                     \
    {                                                                                                \
        return ZUniMemory::New<ObjectClass>(hPrim, pMaterial);                                       \
    }

    // ------------------------------------------------------------------ Old

    class ZRenderMaterialSubClassOldMeshD3D : public ZRenderMaterialSubClassD3D
    {
    public:
        using ZRenderMaterialSubClassD3D::ZRenderMaterialSubClassD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectOldMeshD3D)

        // PC 0x498140, vtable slot 11.
        ZPrimAccess* CreatePrimAccess(const ZPrimHandle& hPrim) override
        {
            return ZUniMemory::New<ZPrimAccessOldMeshD3D>(hPrim);
        }
    };

    class ZRenderMaterialSubClassOldMeshRigidD3D : public ZRenderMaterialSubClassOldMeshD3D
    {
    public:
        using ZRenderMaterialSubClassOldMeshD3D::ZRenderMaterialSubClassOldMeshD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectOldMeshRigidD3D)

        // PC 0x498320, vtable slot 11.
        ZPrimAccess* CreatePrimAccess(const ZPrimHandle& hPrim) override
        {
            return ZUniMemory::New<ZPrimAccessOldMeshD3D>(hPrim);
        }
    };

    class ZRenderMaterialSubClassOldMeshWeightedD3D : public ZRenderMaterialSubClassOldMeshD3D
    {
    public:
        ZRenderMaterialSubClassOldMeshWeightedD3D(const char* pszName, ZRenderMaterialClass* pMaterialClass,
            uint16_t lObjectType, uint16_t lObjectSubType, uint32_t lMaterialFlags);
        ~ZRenderMaterialSubClassOldMeshWeightedD3D() override;
        uint32_t Begin(uint32_t lLayerIndex, const ZRenderContext* pCtx) override;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectOldMeshWeightedD3D)

        // PC 0x764C68 retains the null factory, not OldMesh's vertex format.
        ZPrimAccess* CreatePrimAccess(const ZPrimHandle& hPrim) override
        {
            return ZRenderMaterialSubClass::CreatePrimAccess(hPrim);
        }

        IDirect3DVertexDeclaration9* m_pVertexDeclaration;
    };
    RE_VERIFY_OFFSET(ZRenderMaterialSubClassOldMeshWeightedD3D, m_pVertexDeclaration, 0xE4);
    RE_VERIFY_SIZE(ZRenderMaterialSubClassOldMeshWeightedD3D, 0xE8);

    // -------------------------------------------------------------- Sprites

    class ZRenderMaterialSubClassSpritesArrayD3D : public ZRenderMaterialSubClassD3D
    {
    public:
        ZRenderMaterialSubClassSpritesArrayD3D(const char* pszName, ZRenderMaterialClass* pMaterialClass,
            uint16_t lObjectType, uint16_t lObjectSubType, uint32_t lMaterialFlags);
        ~ZRenderMaterialSubClassSpritesArrayD3D() override;
        uint32_t Begin(uint32_t lLayerIndex, const ZRenderContext* pCtx) override;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectSpritesArrayD3D)

        IDirect3DVertexDeclaration9* m_pVertexDeclaration;
    };
    RE_VERIFY_OFFSET(ZRenderMaterialSubClassSpritesArrayD3D, m_pVertexDeclaration, 0xE4);
    RE_VERIFY_SIZE(ZRenderMaterialSubClassSpritesArrayD3D, 0xE8);

    class ZRenderMaterialSubClassSpritesArraySnowD3D : public ZRenderMaterialSubClassSpritesArrayD3D
    {
    public:
        using ZRenderMaterialSubClassSpritesArrayD3D::ZRenderMaterialSubClassSpritesArrayD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectSpritesArraySnowD3D)
    };

    class ZRenderMaterialSubClassSpritesArrayRainD3D : public ZRenderMaterialSubClassSpritesArrayD3D
    {
    public:
        using ZRenderMaterialSubClassSpritesArrayD3D::ZRenderMaterialSubClassSpritesArrayD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectSpritesArrayRainD3D)
    };

    // ------------------------------------------------------------- Standard

    class ZRenderMaterialSubClassStandardMeshD3D : public ZRenderMaterialSubClassD3D
    {
    public:
        ZRenderMaterialSubClassStandardMeshD3D(const char* pszName, ZRenderMaterialClass* pMaterialClass,
            uint16_t lObjectType, uint16_t lObjectSubType, uint32_t lMaterialFlags);
        uint32_t Begin(uint32_t lLayerIndex, const ZRenderContext* pCtx) override;
        void End() override;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectStandardMeshD3D)

        // PC 0x49C910, vtable slot 11.
        ZPrimAccess* CreatePrimAccess(const ZPrimHandle& hPrim) override
        {
            return ZUniMemory::New<ZPrimAccessStandardMeshD3D>(hPrim.m_lHandleValue);
        }

        bool m_bVertexDeclarationSet;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_OFFSET(ZRenderMaterialSubClassStandardMeshD3D, m_bVertexDeclarationSet, 0xE4);
    RE_VERIFY_SIZE(ZRenderMaterialSubClassStandardMeshD3D, 0xE8);

    class ZRenderMaterialSubClassStandardMeshRigidD3D : public ZRenderMaterialSubClassD3D
    {
    public:
        using ZRenderMaterialSubClassD3D::ZRenderMaterialSubClassD3D;

        uint32_t Begin(uint32_t lLayerIndex, const ZRenderContext* pCtx) override;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectStandardMeshRigidD3D)

        // PC 0x49CAC0, vtable slot 11.
        ZPrimAccess* CreatePrimAccess(const ZPrimHandle& hPrim) override
        {
            return ZUniMemory::New<ZPrimAccessStandardMeshD3D>(hPrim.m_lHandleValue);
        }
    };
    RE_VERIFY_SIZE(ZRenderMaterialSubClassStandardMeshRigidD3D, 0xE4);

    class ZRenderMaterialSubClassStandardMeshWeightedD3D : public ZRenderMaterialSubClassD3D
    {
    public:
        using ZRenderMaterialSubClassD3D::ZRenderMaterialSubClassD3D;

        uint32_t Begin(uint32_t lLayerIndex, const ZRenderContext* pCtx) override;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectStandardMeshWeightedD3D)

        // PC 0x49CC60, vtable slot 11.
        ZPrimAccess* CreatePrimAccess(const ZPrimHandle& hPrim) override
        {
            return ZUniMemory::New<ZPrimAccessStandardWeightedMeshD3D>(hPrim.m_lHandleValue);
        }
    };
    RE_VERIFY_SIZE(ZRenderMaterialSubClassStandardMeshWeightedD3D, 0xE4);

    // ---------------------------------------------- StaticShadow / Scatter

    class ZRenderMaterialSubClassStaticShadowMeshD3D : public ZRenderMaterialSubClassD3D
    {
    public:
        using ZRenderMaterialSubClassD3D::ZRenderMaterialSubClassD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectStaticShadowMeshD3D)
    };

    class ZRenderMaterialSubClassScatterD3D : public ZRenderMaterialSubClassD3D
    {
    public:
        using ZRenderMaterialSubClassD3D::ZRenderMaterialSubClassD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectScatterD3D)
    };

    // ---------------------------------------------------------- WaterPatch

    class ZRenderMaterialSubClassWaterPatchD3D : public ZRenderMaterialSubClassD3D
    {
    public:
        using ZRenderMaterialSubClassD3D::ZRenderMaterialSubClassD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectWaterPatchD3D)
    };

    // ------------------------------------------------------------------ Fur

    class ZRenderMaterialSubClassFurD3D : public ZRenderMaterialSubClassD3D
    {
    public:
        using ZRenderMaterialSubClassD3D::ZRenderMaterialSubClassD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectFurD3D)
    };

#undef GLACIER_MATERIAL_SUB_CLASS_CREATOR
}
