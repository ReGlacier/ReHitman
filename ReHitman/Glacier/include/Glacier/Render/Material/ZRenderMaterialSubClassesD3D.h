#pragma once

#include <Glacier/Render/Material/ZRenderMaterialSubClassD3D.h>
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
    };

    class ZRenderMaterialSubClassOldMeshRigidD3D : public ZRenderMaterialSubClassOldMeshD3D
    {
    public:
        using ZRenderMaterialSubClassOldMeshD3D::ZRenderMaterialSubClassOldMeshD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectOldMeshRigidD3D)
    };

    class ZRenderMaterialSubClassOldMeshWeightedD3D : public ZRenderMaterialSubClassOldMeshD3D
    {
    public:
        using ZRenderMaterialSubClassOldMeshD3D::ZRenderMaterialSubClassOldMeshD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectOldMeshWeightedD3D)
    };

    // -------------------------------------------------------------- Sprites

    class ZRenderMaterialSubClassSpritesArrayD3D : public ZRenderMaterialSubClassD3D
    {
    public:
        using ZRenderMaterialSubClassD3D::ZRenderMaterialSubClassD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectSpritesArrayD3D)
    };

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
        using ZRenderMaterialSubClassD3D::ZRenderMaterialSubClassD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectStandardMeshD3D)
    };

    class ZRenderMaterialSubClassStandardMeshRigidD3D : public ZRenderMaterialSubClassStandardMeshD3D
    {
    public:
        using ZRenderMaterialSubClassStandardMeshD3D::ZRenderMaterialSubClassStandardMeshD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectStandardMeshRigidD3D)
    };

    class ZRenderMaterialSubClassStandardMeshWeightedD3D : public ZRenderMaterialSubClassStandardMeshD3D
    {
    public:
        using ZRenderMaterialSubClassStandardMeshD3D::ZRenderMaterialSubClassStandardMeshD3D;

        GLACIER_MATERIAL_SUB_CLASS_CREATOR(ZRenderObjectStandardMeshWeightedD3D)
    };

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
