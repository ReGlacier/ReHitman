#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <Glacier/ZSTL/ZStackArray.h>
#include <Glacier/IK/SRagdollCollisionInfo.h>
#include <cstdint>


namespace Glacier
{
    // fwds
    class ZIKLNKOBJ;
    class ZRender;
    class ZLNKOBJ;
    class ZDynamicsExtend;
    class CRagdoll2;
    class ZBoneQuat;
    struct ZBone;

    class ZBoneModifyBase
    {
    public:
        // constants
        static constexpr int MAXNRBONESPERPRIM = 0x100;

        // types
        struct ZAttachGeom
        {
            ZREF m_rBaseGeom;
            uint32_t m_lBoneId;
            ZMat3x3 m_mOffset;
            ZVector3 m_vOffset;
        };

        // methods
        ~ZBoneModifyBase();
        ZBoneModifyBase(uint32_t lNrBones);
        bool IsRagdollActive() const;
        bool IsRagdollMoving() const;
        uint8_t DecalLookup() const;
        bool HideBone(ZBaseGeom* pBaseGeom, uint8_t lBoneIndex, bool bHide);
        const ZBone* GetBones(const ZLNKOBJ* pLnkObj) const;
        void GetBonesCenSize(float* pCen, float* pSize, const ZLNKOBJ* pLnkObj) const;
        void GetIKBone(const ZBone* pBones, const float* pConvBones, uint32_t lBoneIndex, ZMat3x3& mMat, ZVector3& vPos) const;
        void GetBoneMatPos(ZMat3x3& mMat, ZVector3& vPos, uint32_t lBoneIdx, const ZLNKOBJ* pLnkObj, ZBone* pBone = nullptr) const;
        bool GetIKBoneMatPos(ZMat3x3& mMat, ZVector3& vPos, uint8_t lIndex, const ZLNKOBJ* pLnkObj, ZBone* pBone) const;
        bool AttachBaseGeomToBone(const ZBaseGeom* pBaseGeom, uint32_t lBoneId, const float* pMat, const float* pPos);
        void DetachBaseGeomFromBone(const ZBaseGeom* pBaseGeom, uint32_t lBoneId);
        uint32_t GetAttachedBaseGeomBoneId(const ZBaseGeom* pBaseGeom) const;
        uint32_t GetAttachedBaseGeoms(ZBaseGeom** pBaseGeoms, const ZLNKOBJ* pLnkObj);
        uint32_t GetAttachedBaseGeomsNoGroupTraverse(ZBaseGeom** pBaseGeoms, const ZLNKOBJ* pLnkObj);
        bool GetParticlePos(ZVector3& vPos, int lParticle) const;
        bool GetParticleVel(ZVector3& vVel, int lParticle) const;
        bool FixParticle(int lParticle, const ZVector3& vPos);
        void UnfixParticle(int lParticle);
        bool FindAttachedGeomMatPos(ZMat3x3& mMat, ZVector3& vPos, const ZBaseGeom* pBaseGeom, const ZLNKOBJ* pLnkObj) const;
        bool CalcShadowProjectPlane(const ZLNKOBJ* pLnkObj, float* vTans, const float* mObjectToLight, const float* pObjectToLight) const;
        void PrimChanged(uint32_t lPrim);
        void ForceRagdollDeactivation(ZLNKOBJ* pLnkObj);
        bool Update(ZLNKOBJ* pLnkObj, ZMat3x3& mMat, ZVector3& vPos);
        const SRagdollCollisionInfo* GetCollisionInfo() const;
        void UpdateGlobalIK(ZBone* pBones, uint32_t lPrim, ZLNKOBJ* pLnkObj);
        void UpdateConstraintBones(ZBone* pBones, uint32_t lPrim, ZLNKOBJ* pLnkObj);
        void UpdateConnectedPhysics(const ZBone* pBones);
        bool DoAnimations() const;
        void LoadSave(ISerializerStream& stream, bool bSaving);
        bool InitRagdoll(ZLNKOBJ* pLnkObj);
        bool ActivateRagdoll(ZLNKOBJ* pLnkObj, bool bActive, bool bEnableTimeout, bool bUseDamping);
        bool CheckPointInside(const ZVector3& vPoint, const ZVector3& vBone, const SBoneDefinition *pBoneDefinition) const;
        static void UpdateFirstPersonBones(ZRender* pRender, bool bEnable);
        static void AnimDone(); // PC 0x46F080, prepares the freshly animated player skeleton

        // members
        bool m_bIsPlayer;
        RE_ADD_PADDING(3);
        uint32_t m_lHiddenBoneIds;
        TIMETYPE m_fLastUpdateTime;
        uint32_t m_lLastUpdateFrameCount;
        uint16_t m_lNumActiveBones;
        uint8_t m_lDecalLookup;
        bool m_bPassive;
        ZStackArray<12, ZBoneModifyBase::ZAttachGeom> m_AttachedGeoms;
        float m_fHeadTimePrc;
        ZVector3 m_vHeadTarget;
        ZVector3 m_vRemHeadDirection;
        float m_fAimTimePrc;
        float m_fAimBlendSpeed;
        ZVector3 m_vAimTarget;
        float m_fVisibleDistanceFromCamera;
        ZVector3 m_vSize;
        ZVector3 m_vCenter;
        float m_fGlobalScale;
        CRagdoll2* m_pRagdoll;
        ZDynamicsExtend* m_pDynamicsExt;
        uint16_t m_wBody;
        ZStackArray<4, uint32_t> m_ConnectedPhysics;
    };
    RE_VERIFY_SIZE(ZBoneModifyBase, 0x328); // Verified PC alloc at ZRenderBaseDll::CreateBoneModifier
    RE_VERIFY_OFFSET(ZBoneModifyBase, m_lDecalLookup, 0x12);
    RE_VERIFY_OFFSET(ZBoneModifyBase, m_pRagdoll, 0x308); // Verified ZBoneModifyBase::IsRagdollMoving

    STATIC_GLOBAL_CLASS_INSTANCE(int32_t, lDecalLookup);

    using ZBoneModifyBase_CB = void(*)(void*, uint32_t, void*);
    using ZBoneModifyBase_GCB = void(*)(ZBone*, uint32_t, ZLNKOBJ*);
    using ZBoneModifyBase_LCB = void(*)(ZBoneQuat*, uint32_t, ZLNKOBJ*);
}
