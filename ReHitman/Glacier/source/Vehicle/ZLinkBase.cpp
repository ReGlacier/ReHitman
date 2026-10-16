#include <Glacier/Vehicle/ZLinkBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZTreeGroup.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>

namespace Glacier
{
    // PC 0x5007E0.
    bool ZLinkBase::AttachGeomToBone(ZGEOM* geom, uint32_t boneNr,
        const ZMat3x3& matrix, const ZVector3& position)
    {
        geom->SetAttachedTo(this);
        auto* baseGeom = geom->BaseGeom();
        if (geom->IsDerivedFrom<ZLNKOBJ>())
            baseGeom = baseGeom->ParentGroup()->BaseGeom();

        const auto boneId = BoneDefs.m_pDataStart[static_cast<uint16_t>(boneNr)].Id;
        baseGeom->MakeDynamic(false);
        BaseGeom()->ParentGroup()->AttachGeom(baseGeom, true);
        baseGeom->SetOwnerDraw(true);
        return AttachBaseGeomToBone(baseGeom, boneId, matrix, position);
    }

    // PC 0x500880.
    bool ZLinkBase::AttachGeomToBone(ZGEOM* geom, uint32_t boneNr)
    {
        ZMat3x3 matrix;
        matrix.Reset();
        ZVector3 position;
        return AttachGeomToBone(geom, boneNr, matrix, position);
    }

    // PC 0x5008D0.
    void ZLinkBase::DetachGeomFromBone(ZGEOM* geom, uint32_t boneNr)
    {
        geom->SetAttachedTo(nullptr);
        auto* baseGeom = geom->BaseGeom();
        if (geom->IsDerivedFrom<ZLNKOBJ>())
            baseGeom = baseGeom->ParentGroup()->BaseGeom();

        const auto boneId = BoneDefs.m_pDataStart[static_cast<uint16_t>(boneNr)].Id;
        BaseGeom()->ParentGroup()->DetachGeom(baseGeom, false);
        GetDynamicTreeGroup()->AttachGeom(baseGeom, true);
        baseGeom->MakeDynamic(true);
        baseGeom->SetAutoRoomAssign(true);
        baseGeom->SetOwnerDraw(false);
        DetachBaseGeomFromBone(baseGeom, boneId);
    }
}
