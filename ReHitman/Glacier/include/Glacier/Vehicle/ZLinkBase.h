#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Vehicle/PPart.h>


namespace Glacier
{
    class ZLinkBase : public ZLNKOBJ, public PPart
    {
    public:
        bool AttachGeomToBone(ZGEOM* geom, uint32_t boneNr, const ZMat3x3& matrix, const ZVector3& position);
        bool AttachGeomToBone(ZGEOM* geom, uint32_t boneNr);
        void DetachGeomFromBone(ZGEOM* geom, uint32_t boneNr);

        // vtbl (new methods)
        virtual void InitBoneIndexes();
        virtual void OnCameraLeave();
        virtual void OnDamage();
        virtual void LocalBoneUpdate();
        virtual void GlobalBoneUpdate();
    };
    RE_VERIFY_SIZE(ZLinkBase, 0x110); // Verified
    RE_VERIFY_OFFSET(ZLinkBase, BoneDefs, 0x100);
}