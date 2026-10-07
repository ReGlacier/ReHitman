 #pragma once

#include <Glacier/Render/Material/ZRenderMaterialClassD3D.h>

namespace Glacier
{
    // The concrete material classes registered by name into
    // ZRenderMaterialClassD3D::GetFactory() (PC creators 0x499440 "Old",
    // 0x49B820 "Sprites", 0x49ED80 "Standard", 0x49FDB0 "Fur", 0x4A0440
    // "StaticShadow", 0x4A1220 "ScatterMaterial", 0x4A2400 "WaterPatchMaterial";
    // creation semantics per XBOX_KL1 ZRenderMaterialClass*D3D PDB symbols).
    //
    // On PC every creator builds the base ZRenderMaterialClassD3D storage
    // (0x2C18; Standard/Fur add a 0x18 tail) and stamps the class vtable, so
    // these subclasses carry no extra data except the Standard/Fur tail.

    class ZRenderMaterialClassOldD3D : public ZRenderMaterialClassD3D
    {
    public:
        ZRenderMaterialClassOldD3D();

        // PC 0x499440 via KL1 ZRenderMaterialClassOldD3D: PTMESH only; sub-types
        // 0/1 -> OldMesh, 2 -> OldMeshRigid, 3 -> OldMeshWeighted.
        ZRenderMaterialSubClass* CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags) override;
    };

    class ZRenderMaterialClassSpritesD3D : public ZRenderMaterialClassD3D
    {
    public:
        ZRenderMaterialClassSpritesD3D();

        // KL1 ZRenderMaterialClassSpritesD3D: PTSPRITES asserted; sub-types
        // 1/5/6/7 -> SpritesArray, 3 -> SpritesArraySnow, 4 -> SpritesArrayRain.
        ZRenderMaterialSubClass* CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags) override;
    };

    class ZRenderMaterialClassStandardD3D : public ZRenderMaterialClassD3D
    {
    public:
        ZRenderMaterialClassStandardD3D();

        // KL1 ZRenderMaterialClassStandardXenon: PTMESH; sub-types 0/1 ->
        // StandardMesh, 2 -> StandardMeshRigid, 3 -> StandardMeshWeighted.
        ZRenderMaterialSubClass* CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags) override;

        // members (PC tail: 0x2C18..0x2C30)
        bool m_bHighQualityShaders{false};
        void* m_pVertexDeclarations[5]{}; // IDirect3DVertexDeclaration9*
    };

    class ZRenderMaterialClassFurD3D : public ZRenderMaterialClassD3D
    {
    public:
        ZRenderMaterialClassFurD3D();

        // PC 0x49F5E0: PTMESH with sub-type 3 (Weighted) only.
        ZRenderMaterialSubClass* CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags) override;

        // members (PC tail: 0x2C18..0x2C30)
        bool m_bHighQualityShaders{false};
        void* m_pVertexDeclarations[5]{}; // IDirect3DVertexDeclaration9*
    };

    class ZRenderMaterialClassStaticShadowD3D : public ZRenderMaterialClassD3D
    {
    public:
        ZRenderMaterialClassStaticShadowD3D();

        // KL1 ZRenderMaterialClassStaticShadowXenon: PTMESH, sub-type 0 only.
        ZRenderMaterialSubClass* CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags) override;
    };

    class ZRenderMaterialClassScatterD3D : public ZRenderMaterialClassD3D
    {
    public:
        ZRenderMaterialClassScatterD3D();

        // KL1 ZRenderMaterialClassScatterD3D: PTMESH, sub-type 0 only.
        ZRenderMaterialSubClass* CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags) override;
    };

    class ZRenderMaterialClassWaterPatchD3D : public ZRenderMaterialClassD3D
    {
    public:
        ZRenderMaterialClassWaterPatchD3D();

        // KL1 ZRenderMaterialClassWaterPatchXenon: PTMESH, sub-type 0 only.
        ZRenderMaterialSubClass* CreateMaterialSubClass(const char* pszSubClassName, uint32_t lObjectType, uint32_t lObjectSubType, uint32_t lMaterialFlags) override;
    };
}
