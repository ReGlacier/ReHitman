#include <Glacier/Render/Entry/ZRenderEntryBonesRigid.h>
#include <Glacier/Render/Prim/SPrimObject.h>
#include <Glacier/Render/Prim/SPrimObjectRigid.h>
#include <Glacier/Render/Object/ZRenderObjectInstance.h>
#include <Glacier/Render/Object/ZRenderObject.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Render/ZRenderContext.h>
#include <Glacier/ZUniMemory.h>

namespace Glacier
{
    namespace
    {
        uint32_t ReadHiddenBoneIndices(const ZBaseGeom* pBaseGeom)
        {
            if (!pBaseGeom)
                return 0;

            auto* pGeom = pBaseGeom->GetGeom();
            if (!pGeom || !pGeom->Is<ZLNKOBJ>())
                return 0;

            const auto* pBoneModifier = static_cast<const ZLNKOBJ*>(pGeom)->GetBoneModifier();
            return pBoneModifier ? pBoneModifier->m_lHiddenBoneIds : 0;
        }
    }

    ZRenderEntryBonesRigid::ZRenderEntryBonesRigid(const ZRenderEntryGeomCreateInfo& sInfo)
        : ZRenderEntryBones(sInfo)
        , m_lHiddenBoneIndices(ReadHiddenBoneIndices(m_pBaseGeom))
    {
    }

    ZRenderEntryBonesRigid::~ZRenderEntryBonesRigid() = default;

    void __thiscall ZRenderEntryBonesRigid::Update()
    {
        if (!m_lLODLevelsWanted)
            return;

        ZRenderEntryGeom::Update();
        m_lHiddenBoneIndices = ReadHiddenBoneIndices(m_pBaseGeom);
    }

    void ZRenderEntryBonesRigid::SetRenderContext(ZRenderContext* pContext, const ZRenderObjectInstance* pObjInstance) const
    {
        ZASSERT(pContext != nullptr);
        ZASSERT(pObjInstance != nullptr);
        if (!pContext || !pObjInstance || !pObjInstance->m_pRenderObject || !m_pBoneData)
            return;

        const auto* pPrimObject = pObjInstance->m_pRenderObject->m_hPrim.Get<SPrimObject>();
        if (!pPrimObject)
            return;

        const auto* pRigidObject = static_cast<const SPrimObjectRigid*>(pPrimObject);
        const uint32_t lTransformIndex = pRigidObject->lBoneIndex;
        const auto* pTransform = reinterpret_cast<const float*>(
            m_pBoneData + 48u * (lTransformIndex + 3u));

        ZMat3x3 mBone;
        // PC 0x4785A0: packed X/Y/Z rows map to Glacier's Z/Y/X storage.
        mBone.data[6] = pTransform[0];
        mBone.data[7] = pTransform[1];
        mBone.data[8] = pTransform[2];
        mBone.data[3] = pTransform[4];
        mBone.data[4] = pTransform[5];
        mBone.data[5] = pTransform[6];
        mBone.data[0] = pTransform[8];
        mBone.data[1] = pTransform[9];
        mBone.data[2] = pTransform[10];

        ZMat3x3 mRotation;
        tmat(mRotation.Get(), mBone.Get());
        ZMatrix result;
        mmmul(result.m0.Get(), mRotation.Get(), m_ObjectToWorldMatrix.m0.Get());

        ZVector3 position{
            pTransform[3], pTransform[7], pTransform[11] };
        vmmul(position, m_ObjectToWorldMatrix.m0);
        position += m_ObjectToWorldMatrix.p0;
        result.p0 = position;

        pContext->m_ObjectToWorldMatrix = result;
        pContext->m_pDeformBones = nullptr;
        pContext->m_pBonesLight = m_pLightData
            ? m_pLightData
            : reinterpret_cast<const float*>(m_pBoneData + 32);

        const float fFade = (m_lFade == 0xFF ? 2.0f : static_cast<float>(m_lFade) * 0.0039370079f)
            * 0.85000002f + 0.15000001f;
        pContext->m_fObjectFade = fFade > 1.0f ? 1.0f : fFade;
    }

    uint32_t ZRenderEntryBonesRigid::GetHiddenBoneIndices() const
    {
        return m_lHiddenBoneIndices;
    }

    uint32_t ZRenderEntryBonesRigid::GetBoneIndexMask(const SPrimObject* pPrimObject)
    {
        if (!pPrimObject)
            return 0u;

        const auto* pRigidObject = static_cast<const SPrimObjectRigid*>(pPrimObject);
        return 1u << pRigidObject->lBoneIndex;
    }

    ZRenderEntryBonesRigid* ZRenderEntryBonesRigid::Create(const ZRenderEntryGeomCreateInfo& sInfo)
    {
        return ZUniMemory::New<ZRenderEntryBonesRigid>(sInfo);
    }
}
