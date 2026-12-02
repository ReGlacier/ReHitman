#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Render/Material/ZRenderMaterialInstance.h>
#include <Glacier/Render/Material/ZRenderMaterialBuffer.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Prim/SPrimObjectHeader.h>
#include <Glacier/Render/Prim/SPrimObject.h>
#include <Glacier/Render/Prim/SPrimHeader.h>
#include <Glacier/Render/Prim/SPrimStrips.h>
#include <Glacier/Render/Prim/SPrimMesh.h>
#include <Glacier/Render/Prim/EPrimType.h>
#include <Glacier/Render/SRMaterialProperties.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZBackdrop.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/ZSTL/CQuadtree.h>
#include <Glacier/ZSTL/ZOctree.h>
#include <Glacier/ZSTL/CHUNK.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Physics/ZCommonAlgorithms.h>
#include <Glacier/Physics/STreeGetDynamic.h>
#include <cmath>
#include <cstring>


namespace Glacier
{
    // Declared in ZCollisionBase.h; the object is plain data and callers (e.g.
    // ZCollisionWintel::GetStripsFromPrim) fully zero it after allocation.
    STempStrips::STempStrips()
    {
        std::memset(this, 0, sizeof(*this));
    }

    namespace  // Tree traversal callbacks
    {
        struct SOctreeObjectData
        {
            uint32_t unk0;
            ZMat3x3 transform;
            ZVector3 unkVec3F;
            ZVector3 unkVec34;
            ZVector3 position;
            uint32_t roomREF;
            uint32_t objectREF;
        };
        RE_VERIFY_OFFSET(SOctreeObjectData, roomREF, 0x4C);

        ZOctree* GetOctreePtr(uint32_t lColiId)
        {
            if ((lColiId & 1) != 0)
            {
                return reinterpret_cast<ZOctree*>(&g_pEngineData->m_pPackedTreeData[lColiId & 0xFFFFFFFE]);
            }

            return reinterpret_cast<ZOctree*>(lColiId);
        }

        bool CalcRoomLineCallBack(uint32_t lID, SOctreeChk* pDat)
        {
            auto* pData = reinterpret_cast<SRoomLineChk*>(pDat);
            const auto* pObject = reinterpret_cast<const SOctreeObjectData*>(pData->m_pRoomTreePtr + lID);
            auto* pBaseGeom = ZGeomBuffer::Instance().GeomRefToBasePtr(pObject->roomREF);

            ZASSERT(pBaseGeom);
            ZASSERT(pBaseGeom->IsDerivedFrom<ZROOM>());

            if ((pBaseGeom->GetColiBits() & 0xC00) != 0)
            {
                return false;
            }

            auto* pRoom = geom_cast<ZROOM>(pBaseGeom->GetGeom());
            ZASSERT(pRoom);

            if ((pRoom->RoomControl() & 1) != 0)
            {
                return false;
            }

            pData->m_bWorkRoomsWrapAround = pData->m_lCurWorkRoom == SRoomLineChk::MAX_WORK_ROOM_NR ? 1 : pData->m_bWorkRoomsWrapAround;
            pData->m_lCurWorkRoom = pData->m_lCurWorkRoom & (SRoomLineChk::MAX_WORK_ROOM_NR - 1);

            if (pData->m_bWorkRoomsWrapAround)
            {
                pData->m_pWorkRoomList[pData->m_lCurWorkRoom]->SetRoomControl(0, 1u);
            }

            pData->m_pWorkRoomList[pData->m_lCurWorkRoom++] = pRoom;
            pRoom->SetRoomControl(1u, 0u);

            auto* pGlobalTreePtr = pRoom->GetGlobalTreePtr(pData->eGTT);
            if (!pGlobalTreePtr)
            {
                return false;
            }

            ZVector3 vPoint = pData->vStart;
            ZVector3 vVect = pData->vVect;
            pBaseGeom->GetLocalPointVect(vPoint, vVect);

            vVect += vPoint; // v3add(&vVect, &vPoint)

            if (!pGlobalTreePtr->CheckLinesegment(pData->pGeomLineChk, vPoint, vVect))
            {
                return false;
            }

            pData->fResT = pData->pGeomLineChk->fResT;
            return true;
        }

        bool CalcGeomLineCallBack(uint32_t lID, SOctreeChk* pDat)
        {
            auto* pData = reinterpret_cast<SGeomLineChk*>(pDat);
            auto* pBaseGeom = ZGeomBuffer::Instance().GeomRefToBasePtr(lID);
            if (!pBaseGeom || (pBaseGeom->GetColiBits() & 0xC00) != 0 || (pBaseGeom->GetColiBits() & pData->GeomConMask) == 0 || !pBaseGeom->Prim())
            {
                return false;
            }

            const SPrimHeader* pGeomHdr = ZPrimControlBase::GetPrimitive<const SPrimHeader>(pBaseGeom->Prim());
            ZASSERT(pGeomHdr);

            ZOctree* pOctree = nullptr;

            if (pGeomHdr->lType == EPrimType::PTSTRIP || pGeomHdr->lType == EPrimType::PTDOT3STRIP)
            {
                pOctree = GetOctreePtr(reinterpret_cast<const SPrimStrips*>(pGeomHdr)->lColiId);
            }
            else if (pGeomHdr->lType == EPrimType::PTOBJECTHEADER)
            {
                pOctree = GetOctreePtr(reinterpret_cast<const SPrimObjectHeader*>(pGeomHdr)->lColiId);
            }

            if (pOctree)
            {
                ZVector3 vPoint = pData->vStart;
                ZVector3 vVect = pData->vVect;
                pBaseGeom->GetLocalPointVect(vPoint, vVect);
                vcpy(pData->pStripLineChk->vStart, vPoint);
                vcpy(pData->pStripLineChk->vVect, vVect);

                vVect += vPoint; // vadd(&vVect, &vPoint)

                if (pOctree->CheckLinesegment(pData->pStripLineChk, vPoint, vVect))
                {
                    pData->pStripLineChk->pImpact->pBaseGeom = pBaseGeom;
                    pData->fResT = pData->pStripLineChk->fResT;

                    return true;
                }

            }

            return false;
        }

        bool CalcStripLineCallBack(uint32_t lID, SOctreeChk* pDat)
        {
            auto* pData = reinterpret_cast<SStripLineChk*>(pDat);
            const STempStripsUniqueId* pStripInfo = reinterpret_cast<const STempStripsUniqueId*>(&pData->pUniqueSubStripInfo[lID]);

             if (!ZCollisionBase::GetCollisionInterface()->CalcLineCollision(
                pData->pImpact, pStripInfo,
                pData->vStart,
                pData->vVect,
                pData->bBothSides,
                pData->ColiMask))
            {
                return false;
            }

            pData->fResT = pData->pImpact->fPercent;
            return true;
        }

        bool CallBackStripInsideBox(uint32_t lID, SOctreeChk* pDat)
        {
            auto* pData = reinterpret_cast<SStripInsideBoxCubeChk*>(pDat);
            const STempStripsUniqueId* pStripInfo = reinterpret_cast<const STempStripsUniqueId*>(&pData->pUniqueSubStripInfo[lID]);
            ZRawStrip* pMemBuffer = reinterpret_cast<ZRawStrip*>(pData->pMemBuffer);

            if ((pData->pMemBufferEnd - pData->pMemBuffer) < 0x498) // What is 0x498???
            {
                return 0;
            }

            pMemBuffer->m_pBaseGeom = pData->pBaseGeom;

            char* pStripVerticesMemBuffer = pData->pCollisionBase->GetStripVerticesFromId(
                pMemBuffer,
                pStripInfo,
                pData->lColiMask,
                pData->mBaseGeomToBox,
                pData->vBaseGeomToBox,
                pData->vBoxDimensions);

            ZASSERT(pStripVerticesMemBuffer < pData->pMemBufferEnd);
            if (pStripVerticesMemBuffer == pData->pMemBuffer)
            {
                return false;
            }

            pData->pMemBuffer = pStripVerticesMemBuffer;
            ++pData->lNrStrips;

            return true;
        }

        bool TreeGetRightTypeCallBack(uint32_t lID, SOctreeChk* pDat)
        {
            STreeGetRightType* pData = reinterpret_cast<STreeGetRightType*>(pDat);
            auto* pGeomBase = ZGeomBuffer::Instance().GeomRefToBasePtr(lID);
            if (!pGeomBase)
            {
                return false;
            }

            if ((pGeomBase->Control() & pData->lGeomConMask) == 0 || (pGeomBase->Control() & 0xC00) != 0)
            {
                return false;
            }

            ZASSERT(&pData->pGeomList[pData->lNrGeomsInList] < pData->pGeomListEnd);

            auto** ppGeom = &pData->pGeomList[pData->lNrGeomsInList];
            if (ppGeom < pData->pGeomListEnd)
            {
                *ppGeom = pGeomBase;
                ++pData->lNrGeomsInList;
            }

            return true;
        }

        bool TreeGetDynamicCallBackRecur(STreeGetDynamic* pData, ZBaseGeom* pGeom)
        {
            // VERIFIED WITH PC AT 0x4BD660
            const auto control = pGeom->Control();
            if ((control & pData->lGeomConMask) == 0 || (control & 0xC00u) != 0)
                return false;

            bool added = false;
            if (pGeom->GetBoundTreeType() == pData->eGTT)
            {
                auto** output = pData->pGeomList + pData->lNrGeomsInList;
                if (output < pData->pGeomListEnd)
                {
                    *output = pGeom;
                    ++pData->lNrGeomsInList;
                    added = true;
                }
            }

            if (pGeom->IsDerivedFrom<ZGROUP>())
            {
                auto* group = static_cast<ZGROUP*>(pGeom->GetGeom());
                for (auto* child = group->FirstChild(); child; child = child->Next())
                    added = TreeGetDynamicCallBackRecur(pData, child) || added;
            }
            return added;
        }

        bool TreeGetDynamicCallBack(uint32_t lID, SOctreeChk* pDat)
        {
            // VERIFIED WITH PC AT 0x4BD700
            auto* pData = reinterpret_cast<STreeGetDynamic*>(pDat);
            auto* pGeom = ZGeomBuffer::Instance().GeomRefToBasePtr(lID);
            if (!pGeom || (pGeom->Control() & ZCTEMPDRAW) != 0)
                return false;

            if (pData->pRoom)
            {
                ZASSERT((pGeom->Control() & ZCDYNAMIC) != 0);
                ZASSERT((pGeom->Control() & ZCHASDYNAMICPARENT) == 0);
                auto* pRooms = pGeom->GetRoomListPtr();
                if (!pRooms || !pRooms->Exists(pData->pRoom))
                    return false;
            }

            if (pData->lNrMarkedGeoms < STreeGetDynamic::MAX_MARKED_GEOMS_NR)
            {
                pGeom->SetControl(ZCTEMPDRAW, 0);
                pData->pMarkedGeoms[pData->lNrMarkedGeoms++] = pGeom;
            }
            return TreeGetDynamicCallBackRecur(pData, pGeom);
        }

        struct SInnerRooms : SRecurseInfoCompiled
        {
            char* pRoomTreePtr;
            ZROOM** pRoomList;
            ZROOM** pRoomListEnd;
            uint32_t lNrRooms;
            ZMat3x3 mat;
            ZVector3 cen;
            ZVector3 localSize;
            ZVector3 globalSize;
        };

        bool InnerRoomFuncBox(uint32_t lID, SOctreeChk* pDat)
        {
            auto* pData = reinterpret_cast<SInnerRooms*>(pDat);
            auto* pObject = reinterpret_cast<SOctreeObjectData*>(pData->pRoomTreePtr + lID);
            auto* pRoomBase = ZGeomBuffer::Instance().GeomRefToBasePtr(pObject->roomREF);
            if (!pRoomBase || !pRoomBase->IsDerivedFrom<ZROOM>())
                return false;

            auto* pRoom = geom_cast<ZROOM>(pRoomBase->GetGeom());
            if ((pRoom->RoomControl() & 1) != 0)
                return false;

            ZVector3 vDelta;
            vsub(vDelta, pData->cen, pObject->unkVec3F);
            if (!pObject->unk0)
                vmtmul(vDelta, pObject->transform.data);
            if (std::fabs(vDelta.x) > pObject->position.x ||
                std::fabs(vDelta.y) > pObject->position.y ||
                std::fabs(vDelta.z) > pObject->position.z)
                return false;

            if (pObject->objectREF)
            {
                auto* pGeom = ZGeomBuffer::Instance().GeomRefToBasePtr(pObject->objectREF);
                if (pGeom)
                {
                    ZVector3 vPoint;
                    vsub(vPoint, pData->cen, pObject->unkVec34);
                    vmtmul(vPoint, pObject->transform.data);
                    if (!ZPrimControlBase::Instance()->CheckPointInsidePrim(pGeom->Prim(), vPoint, 0))
                        return false;
                }
            }

            if (pData->lNrRooms >= static_cast<uint32_t>(pData->pRoomListEnd - pData->pRoomList))
                return false;
            pRoom->SetRoomControl(1u, 0u);
            pData->pRoomList[pData->lNrRooms++] = pRoom;
            return true;
        }

        bool InnerRoomFuncPoint(uint32_t lID, SOctreeChk* pDat)
        {
            auto* pData = reinterpret_cast<SInnerRooms*>(pDat);
            auto* pObject = reinterpret_cast<SOctreeObjectData*>(pData->pRoomTreePtr + lID);
            auto* pRoomBase = ZGeomBuffer::Instance().GeomRefToBasePtr(pObject->roomREF);
            if (!pRoomBase || !pRoomBase->IsDerivedFrom<ZROOM>())
                return false;

            auto* pRoom = geom_cast<ZROOM>(pRoomBase->GetGeom());
            if ((pRoom->RoomControl() & 1) != 0)
                return false;

            if (pObject->unk0)
            {
                ZVector3 vDelta;
                ZVector3 vExtent;
                vsub(vDelta, pData->cen, pObject->unkVec3F);
                vadd(vExtent, pData->globalSize, pObject->position);
                if (std::fabs(vDelta.x) > vExtent.x ||
                    std::fabs(vDelta.y) > vExtent.y ||
                    std::fabs(vDelta.z) > vExtent.z)
                {
                    return false;
                }
            }
            else if (!rectBoxColi(pData->mat, pData->cen, pData->localSize,
                                  pObject->transform, pObject->unkVec3F, pObject->position))
            {
                return false;
            }

            if (pObject->objectREF)
            {
                if (auto* pGeom = ZGeomBuffer::Instance().GeomRefToBasePtr(pObject->objectREF))
                {
                    ZVector3 vLocalPos;
                    ZMat3x3 mLocalMat;
                    vsub(vLocalPos, pData->cen, pObject->unkVec34);
                    vmtmul(vLocalPos, pObject->transform);
                    mmtmul(mLocalMat, pData->mat, pObject->transform);
                    if (!ZPrimControlBase::Instance()->CheckBoxInsidePrim(
                            pGeom->Prim(), mLocalMat.data, vLocalPos.Get(), pData->localSize.Get()))
                    {
                        return false;
                    }
                }
            }

            if (pData->lNrRooms >= static_cast<uint32_t>(pData->pRoomListEnd - pData->pRoomList))
                return false;

            pRoom->SetRoomControl(1u, 0u);
            pData->pRoomList[pData->lNrRooms++] = pRoom;
            return true;
        }
    }

    STreeGetRightType::STreeGetRightType()
        : SRecurseInfoCompiled()
    {
        lGeomConMask = 0;
        lNrGeomsInList = 0;
        pChkFunc = TreeGetRightTypeCallBack;
    }

    namespace
    {
        /**
         * Serialized in-place layout consumed by ZCollisionBase::LoadInternColiTree().
         * The buffer is cast to this struct; the tree object is placement-constructed
         * over its serialized bytes (its vftable pointer reuses the first 4 bytes
         * right after the block-offset field).
         *
         *   +0x00  int32                  offset to the next serialized block
         *   +0x04  ZOctreeCompiled        in-place constructed tree object (0x18 bytes)
         *   +0x1C  uint32                 padding/alignment gap
         *   +0x20  SBinaryOctreeHeader    serialized tree data (m_pxTree target)
         */
        struct SInternColiTree
        {
            int32_t m_lNextBlockOffset;
            ZOctreeCompiled m_Octree;
            uint32_t m_dwPadding;

            void* GetTreeData() { return reinterpret_cast<char*>(this) + sizeof(SInternColiTree); }
        };
        RE_VERIFY_OFFSET(SInternColiTree, m_Octree, 0x4);
        RE_VERIFY_SIZE(SInternColiTree, 0x20);
    }

    ZCollisionBase::ZCollisionBase(bool bPackEnabled)
        : m_CollisionBox()
    {
        m_pCollisionPackBase = nullptr;
        m_pBuildOctreeList = nullptr;
        m_lUniqueSubStripInfoCount = 0;
        m_pUniqueSubStripInfo = nullptr;
        m_bUniqueInfoLoaded = 0;
        m_pRoomColiTree = nullptr;
        m_pRoomInsideTree = nullptr;
    }

    ZCollisionBase::~ZCollisionBase() = default;

    ZCollisionPackBase* ZCollisionBase::GetCollisionPack()
    {
        return m_pCollisionPackBase;
    }

    void ZCollisionBase::InstallCollisionBuffer(char* pData, int lDataSize)
    {
        if (lDataSize != -1)
        {
            m_pRoomColiTree = ZUniMemory::New<ZOctreeCompiled>();
            m_pRoomColiTree->Init(pData);
        }
    }

    void ZCollisionBase::InstallInsideBuffer(char* pData, int lDataSize)
    {
        if (lDataSize != -1)
        {
            m_pRoomInsideTree = ZUniMemory::New<ZOctreeCompiled>();
            m_pRoomInsideTree->Init(pData);
        }
    }

    void ZCollisionBase::FreeSceneMemory()
    {
        if (m_pRoomColiTree)
        {
            ZUniMemory::Delete(m_pRoomColiTree);
            m_pRoomColiTree = nullptr;
        }

        if (m_pRoomInsideTree)
        {
            ZUniMemory::Delete(m_pRoomInsideTree);
            m_pRoomInsideTree = nullptr;
        }
    }

    uint32_t ZCollisionBase::GetRoomsLst(ZROOM** pRoomList, ZROOM** pRoomListEnd, ZOctreeCompiled* pRoomTree, const float* Mat1, const float* Cen1, const float* Size1)
    {
        ZASSERT(pRoomTree);
        ZASSERT(pRoomList < pRoomListEnd);
        SInnerRooms info {};
        info.pChkFunc = InnerRoomFuncPoint;
        info.pRoomTreePtr = static_cast<char*>(pRoomTree->GetTreeDataPtr());
        info.pRoomList = pRoomList;
        info.pRoomListEnd = pRoomListEnd;
        info.mat = ZMat3x3 { Mat1 };
        info.cen = ZVector3 { Cen1 };
        info.localSize = ZVector3 { Size1 };
        info.globalSize = info.localSize;
        TransformBox(info.mat, info.globalSize);
        pRoomTree->CheckCube(&info, info.cen - info.globalSize, info.cen + info.globalSize);
        for (uint32_t i = 0; i < info.lNrRooms; ++i)
            pRoomList[i]->SetRoomControl(0, 1u);
        return info.lNrRooms;
    }

    uint32_t ZCollisionBase::GetRoomsLst(ZROOM** pRoomList, ZROOM** pRoomListEnd, ZOctreeCompiled* pRoomTree, const float* vPos)
    {
        ZASSERT(pRoomTree);
        ZASSERT(pRoomList < pRoomListEnd);
        SInnerRooms info {};
        info.pChkFunc = InnerRoomFuncBox;
        info.pRoomTreePtr = static_cast<char*>(pRoomTree->GetTreeDataPtr());
        info.pRoomList = pRoomList;
        info.pRoomListEnd = pRoomListEnd;
        info.cen = ZVector3(vPos);
        pRoomTree->GetEverything(&info);
        for (uint32_t i = 0; i < info.lNrRooms; ++i)
            pRoomList[i]->SetRoomControl(0, 1u);
        return info.lNrRooms;
    }

    uint32_t ZCollisionBase::GetInsideRoomsLst(ZROOM** pRoomList, ZROOM** pRoomListEnd, const float* Mat1, const float* Cen1, const float* Size1)
    {
        ZASSERT(m_pRoomInsideTree);
        ZASSERT(pRoomList < pRoomListEnd);
        return GetRoomsLst(pRoomList, pRoomListEnd, m_pRoomInsideTree, Mat1, Cen1, Size1);
    }

    uint32_t ZCollisionBase::GetColiRoomsLst(ZROOM** pRoomList, ZROOM** pRoomListEnd, const float* Mat1, const float* Cen1, const float* Size1)
    {
        ZASSERT(m_pRoomColiTree);
        ZASSERT(pRoomList < pRoomListEnd);
        return GetRoomsLst(pRoomList, pRoomListEnd, m_pRoomColiTree, Mat1, Cen1, Size1);
    }

    uint32_t ZCollisionBase::GetInnerRoomsLst(ZROOM** pRoomList, ZROOM** pRoomListEnd, const float* Mat1, const float* Cen1, const float* Size1, bool bIncludeBackdrop)
    {
        if (!m_pRoomInsideTree)
            return 0;
        ZASSERT(pRoomList < pRoomListEnd);
        uint32_t count = GetRoomsLst(pRoomList, pRoomListEnd, m_pRoomInsideTree, Cen1);
        if (!count)
            count = GetRoomsLst(pRoomList, pRoomListEnd, m_pRoomInsideTree, Mat1, Cen1, Size1);
        uint32_t result = 0;
        for (uint32_t i = 0; i < count; ++i)
        {
            if (pRoomList[i] && (bIncludeBackdrop || !pRoomList[i]->IsDerivedFrom<ZBackdrop>()))
                pRoomList[result++] = pRoomList[i];
        }
        return result;
    }

    bool ZCollisionBase::CalcLineColi(SExtendedImpactInfo* pImpact, ZROOM* pRoom, eGlobalTreeType eGTT, const float* vPos, float* const vVect, bool bBothSides, uint32_t GeomConMask)
    {
        auto* pOctree = pRoom->GetGlobalTreePtr(eGTT);
        if (!pOctree)
        {
            return false;
        }

        SStripLineChk sStripLineCheck {};
        SGeomLineChk sGeomLineCheck {};

        sStripLineCheck.pUniqueSubStripInfo = reinterpret_cast<char*>(m_pUniqueSubStripInfo);
        sStripLineCheck.bBothSides = bBothSides;
        sStripLineCheck.ColiMask = GeomConMask;
        sStripLineCheck.pChkFunc = CalcStripLineCallBack;
        sStripLineCheck.pImpact = pImpact;

        sGeomLineCheck.vStart = vPos;
        sGeomLineCheck.vVect = vVect;
        sGeomLineCheck.pStripLineChk = &sStripLineCheck;
        sGeomLineCheck.GeomConMask = GeomConMask;
        sGeomLineCheck.pChkFunc = CalcGeomLineCallBack;

        ZVector3 vB { 0.f };
        ZVector3 vA { vPos };
        vmmul(vB, vA, vVect);

        if (pOctree->CheckLinesegment(&sGeomLineCheck, vA, vB))
        {
            pImpact->pBaseGeom->GetRootPoint(pImpact->vPosition);
            pImpact->m_iColiMaterialDescId = FindMaterialDescriptor(pImpact->m_HitCache.___u0.__s0.lIdHi);
            return true;
        }

        return false;
    }

    bool ZCollisionBase::CalcLineColi(SExtendedImpactInfo* pImpact, eGlobalTreeType eGTT, const float* vPos, const float* vVect, bool bBothSides, uint32_t GeomConMask, bool bCheckStatic, bool bCheckDynamic)
    {
        return CalcLineColi_(pImpact, eGTT, vPos, vVect, bBothSides, GeomConMask, bCheckStatic, bCheckDynamic);
    }

    bool ZCollisionBase::CheckLineColi(SExtendedImpactInfo* pImpact, eGlobalTreeType eGTT, const float* vPos, const float* vVect, bool bBothSides, uint32_t GeomConMask, bool bCheckStatic, bool bCheckDynamic)
    {
        return CalcLineColi(pImpact, eGTT, vPos, vVect, bBothSides, GeomConMask, bCheckStatic, bCheckDynamic);
    }

    uint32_t ZCollisionBase::GetGeomsInBox(ZBaseGeom** pGeomList, ZBaseGeom** pGeomListEnd, eGlobalTreeType eGTT, const float* mMat, const float* vCen, const float* vSize, int GeomConMask, bool bCheckStatic, bool bCheckDynamic, bool bExact)
    {
        static constexpr uint32_t MAX_ROOMS_NR = 256u;
        uint32_t lCount = 0;

        if (bCheckStatic)
        {
            ZROOM* aRooms[MAX_ROOMS_NR] { nullptr };

            const uint32_t lRooms = GetRoomsLst(aRooms, &aRooms[256], m_pRoomColiTree, mMat, vCen, vSize);
            const uint32_t lRoomsCount = std::min(MAX_ROOMS_NR, lRooms);
            for (uint32_t i = 0; i < lRoomsCount; ++i)
            {
                ZVector3 vCenter { vCen };
                ZMat3x3 mMatrix { mMat };
                ZROOM* pCurrentRoom = aRooms[i];

                pCurrentRoom->GetLocalMatPos(mMatrix, vCenter);
                lCount += pCurrentRoom->GetStaticGeomsInBound(&pGeomList[lCount], pGeomListEnd, eGTT, mMatrix, vCenter, vSize, GeomConMask, bExact);
            }
        }

        if (bCheckDynamic)
        {
            lCount += GetDynamicGeomsInBox(&pGeomList[lCount], pGeomListEnd, eGTT, mMat, vCen, vSize, GeomConMask, bExact);
        }

        return lCount;
    }

    uint32_t ZCollisionBase::GetGeomsInBoxLocal(ZBaseGeom** pGeomList, ZBaseGeom** pGeomListEnd, ZTreeGroup* pTreeGroup, eGlobalTreeType eGTT, const float* mMat, const float* vCen, const float* vSize, int GeomConMask, bool bCheckStatic, bool bCheckDynamic, bool bExact)
    {
        uint32_t lCount = 0u;

        if (bCheckStatic)
        {
            lCount = pTreeGroup->GetStaticGeomsInBound(pGeomList, pGeomListEnd, eGTT, mMat, vCen, vSize, GeomConMask, bExact);
        }

        if (bCheckDynamic)
        {
            ZVector3 vCenter { vCen };
            ZMat3x3 mMatrix { mMat };
            pTreeGroup->GetRootMatPos(mMatrix, vCenter);

            lCount += GetDynamicGeomsInBox(&pGeomList[lCount], pGeomListEnd, eGTT, mMatrix, vCenter, vSize, GeomConMask, bExact);
        }

        return lCount;
    }

    void ZCollisionBase::SaveUniqueSubStripInfo(CHUNK* pChunk)
    {
        pChunk->AddData(m_pUniqueSubStripInfo, 8 * m_lUniqueSubStripInfoCount);
    }

    void ZCollisionBase::LoadUniqueSubStripInfo(SUniqueSubStripInfo* pData, uint32_t lSize)
    {
        m_lUniqueSubStripInfoCount = lSize >> 3;
        ZASSERT(m_lUniqueSubStripInfoCount <= UNIQUESUBSTRIPINFOCOUNT);

        m_pUniqueSubStripInfo = pData;
        m_bUniqueInfoLoaded = true;
    }

    bool ZCollisionBase::IsCollisionBoxLocked() const
    {
        return m_CollisionBox.IsLocked();
    }

    ZCollisionBox* ZCollisionBase::LockCollisionBox(char* pMemBuffer, uint32_t lMemBufferSize)
    {
        ZASSERT(!m_CollisionBox.IsLocked());

        m_CollisionBox.Lock();
        m_CollisionBox.SetMemBuffer(pMemBuffer, lMemBufferSize);
        m_CollisionBox.m_lNrStrips = 0;

        return &m_CollisionBox;
    }
    void ZCollisionBase::UnlockCollisionBox(ZCollisionBox* pCollisionBox)
    {
        ZASSERT(m_CollisionBox.IsLocked());

        m_CollisionBox.Unlock();
        ZASSERT(pCollisionBox == &m_CollisionBox);
    }

    char* ZCollisionBase::LoadInternColiTree(char* pOctreeBuffer)
    {
        auto* pTree = reinterpret_cast<SInternColiTree*>(pOctreeBuffer);

        znew_placement<ZOctreeCompiled>(&pTree->m_Octree);

        pTree->m_Octree.Init(pTree->GetTreeData());

        ZASSERT(pTree->m_Octree.GetScale() > 0.0f);

        return pOctreeBuffer + pTree->m_lNextBlockOffset;
    }

    bool ZCollisionBase::CalcColiLort(SExtendedImpactInfo* Impact, ZBaseGeom* pDynBaseGeom, eGlobalTreeType eGTT, const float* vLineStart, const float* vLineDirection, uint32_t GeomConMask, bool bBothSides)
    {
        ZVector3 localPoint { vLineStart };
        ZVector3 localVect { vLineDirection };
        pDynBaseGeom->GetLocalPointVect(localPoint, localVect);
        ZVector3 relativePoint;
        vsub(relativePoint, localPoint, pDynBaseGeom->Cen());
        float fPercent = 0.0f;
        const float* size = pDynBaseGeom->Size();
        if (!ZCommonAlgorithms::LineVS_AABB(-size[0], -size[1], -size[2], size[0], size[1], size[2],
            relativePoint.x, relativePoint.y, relativePoint.z, localVect.x, localVect.y, localVect.z, &fPercent) ||
            fPercent >= Impact->fPercent)
            return false;
        if (pDynBaseGeom->IsDerivedFrom<ZGROUP>())
        {
            bool hit = false;
            auto* group = geom_cast<ZGROUP>(pDynBaseGeom->GetGeom());
            for (auto* child = group->FirstChild(); child; child = child->Next())
            {
                const uint32_t control = child->Control();
                if ((control & 0xC00u) == 0 && (control & 0xFFu) != 0)
                    hit = CalcColiLort(Impact, child, eGTT, vLineStart, vLineDirection, GeomConMask, bBothSides) || hit;
            }
            return hit;
        }
        if ((pDynBaseGeom->Control() & GeomConMask) == 0 || pDynBaseGeom->GetBoundTreeType() != eGTT)
            return false;
        Impact->m_HitCache.___u0.__s0.lIdLo = 0;
        if (pDynBaseGeom->IsDerivedFrom<ZLNKOBJ>())
        {
            auto* pLnkObj = geom_cast<ZLNKOBJ>(pDynBaseGeom->GetGeom());
            const uint32_t boneId = pLnkObj->CheckLineCollision(&Impact->fPercent, localPoint, localVect);
            if (!boneId)
                return false;

            Impact->m_BoneId = boneId;
            Impact->vPosition = localPoint + localVect * Impact->fPercent;
            Impact->m_HitCache.___u0.__s0.lIdHi = pDynBaseGeom->Prim();
            Impact->pBaseGeom = pDynBaseGeom;
            return true;
        }
        if (!CalcLineCollision(Impact, pDynBaseGeom, localPoint, localVect, bBothSides, GeomConMask))
            return false;
        Impact->pBaseGeom = pDynBaseGeom;
        return true;
    }

    bool ZCollisionBase::CalcDynamicLineCollision(SExtendedImpactInfo* Impact, const ZTreeGroup* pTreeGroup, eGlobalTreeType eGTT, const float* vP, const float* vD, bool bBothSides, int GeomConMask)
    {
        ZASSERT(pTreeGroup->IsDynamicContainer());

        if (!pTreeGroup->Active())
        {
            return false;
        }

        auto* pQuadtree = pTreeGroup->GetDynamicTreePtr();
        if (!pQuadtree)
        {
            return false;
        }

        STreeGetRightType sGetRT {};

        sGetRT.lGeomConMask = GeomConMask;
        sGetRT.pGeomList = m_GeomList;
        sGetRT.pGeomListEnd = &m_GeomList[MAX_GEOMS_NR];

        ZVector3 vA {};
        vadd(vA, vP, vD);

        pQuadtree->CheckLinesegment(&sGetRT, vP, vA);
        bool bResult = false;
        if (sGetRT.lNrGeomsInList)
        {
            bool bFoundAtLeastOne = false;

            for (int i = 0; i < sGetRT.lNrGeomsInList; ++i)
            {
                bFoundAtLeastOne = CalcColiLort(Impact, m_GeomList[i], eGTT, vP, vD, GeomConMask, bBothSides) || bFoundAtLeastOne;
                bResult = bFoundAtLeastOne;
            }

            if (bFoundAtLeastOne && Impact->m_BoneId)
            {
                const ZBaseGeom* pBaseGeom = Impact->pBaseGeom;
                const ZGEOM* pGeom = pBaseGeom->GetGeom();

                if (pBaseGeom->IsDerivedFrom<ZLNKOBJ>())
                {
                    const ZLNKOBJ* pLnkObj = geom_cast<ZLNKOBJ>(pGeom);

                    if (auto* pBoneModify = pLnkObj->GetBoneModifier())
                    {
                        ZMat3x3 mBone;
                        ZVector3 vBone;

                        pBoneModify->GetBoneMatPos(mBone, vBone, Impact->m_BoneId, pLnkObj);

                        vsub(vBone, Impact->vPosition);

                        createmat(mBone.data, vBone, nullptr);

                        Impact->vP1 = Impact->vPosition;
                        vadd(Impact->vP2, Impact->vPosition, &mBone.data[6]);
                        vadd(Impact->vP3, Impact->vPosition, &mBone.data[6]);
                        vadd(Impact->vP3, &mBone.data[3]);
                    }
                    else
                    {
                        Impact->vP1 = {};
                        Impact->vP2 = { 1.f, 0.f, 0.f };
                        Impact->vP3 = { 1.f, 1.f, 0.f };
                    }
                }
            }
        }

        return bResult;
    }

    bool ZCollisionBase::CalcLineCollision(SExtendedImpactInfo* pImpact, ZBaseGeom* pBaseGeom, float* vLineStart, float* vLineDirection, bool bTwoSided, uint32_t lColiMask)
    {
        if (!pBaseGeom || !pBaseGeom->Prim())
            return false;
        const auto* hdr = ZPrimControlBase::GetPrimitive<const SPrimHeader>(pBaseGeom->Prim());
        if (!hdr)
            return false;
        ZOctree* octree = nullptr;
        if (hdr->lType == EPrimType::PTSTRIP || hdr->lType == EPrimType::PTDOT3STRIP)
            octree = GetOctreePtr(reinterpret_cast<const SPrimStrips*>(hdr)->lColiId);
        else if (hdr->lType == EPrimType::PTOBJECTHEADER)
            octree = GetOctreePtr(reinterpret_cast<const SPrimObjectHeader*>(hdr)->lColiId);
        if (!octree)
            return false;
        SStripLineChk info {};
        info.fResT = pImpact->fPercent;
        info.pImpact = pImpact;
        info.pUniqueSubStripInfo = reinterpret_cast<char*>(m_pUniqueSubStripInfo);
        vcpy(info.vStart, vLineStart);
        vcpy(info.vVect, vLineDirection);
        info.bBothSides = bTwoSided;
        info.ColiMask = lColiMask;
        info.pChkFunc = CalcStripLineCallBack;
        ZVector3 end = ZVector3(info.vStart) + ZVector3(info.vVect);
        if (!octree->CheckLinesegment(&info, info.vStart, end))
            return false;
        pImpact->pBaseGeom = pBaseGeom;
        return true;
    }

    uint32_t ZCollisionBase::FindMaterialDescriptor(uint32_t lPrim)
    {
        if (!lPrim)
        {
            return 1;
        }

        const SPrimHeader* pPrimHdr = ZPrimControlBase::GetPrimitive<const SPrimHeader>(lPrim);
        if (pPrimHdr->lType == EPrimType::PTMESH)
        {
            const SPrimMesh* pMesh = reinterpret_cast<const SPrimMesh*>(pPrimHdr);
            return ZRenderMaterialBuffer::g_pMaterialBufferInstance->GetMaterialInstance(pMesh->lMaterialId)->m_pMaterialProperties->lMaterialDescriptor;
        }

        if (pPrimHdr->lType == EPrimType::PTOBJECTHEADER)
        {
            const SPrimObjectHeader* pObjectHdr = reinterpret_cast<const SPrimObjectHeader*>(pPrimHdr);
            const uint32_t* pObjectTable = ZPrimControlBase::GetPrimitive<const uint32_t>(pObjectHdr->lObjectTable);
            const SPrimObject* pFoundObject = nullptr;

            for (int i = 0; i < pObjectHdr->lNumObjects; ++i)
            {
                const SPrimObject* pObject = ZPrimControlBase::GetPrimitive<const SPrimObject>(pObjectTable[i]);
                if (pObject->lType == EPrimType::PTMESH)
                {
                    pFoundObject = pObject;
                    break;
                }
            }

            if (!pFoundObject)
            {
                return 1;
            }

            return ZRenderMaterialBuffer::g_pMaterialBufferInstance->GetMaterialInstance(pFoundObject->lMaterialId)->m_pMaterialProperties->lMaterialDescriptor;
        }

        return 1;
    }

    uint32_t ZCollisionBase::GetDynamicGeomsInBox(ZBaseGeom** pGeomList, ZBaseGeom** pGeomListEnd, eGlobalTreeType eGTT, const float* mMat, const float* vCen, const float* vSize, uint32_t lGeomConMask, bool bExact)
    {
        auto* pRoot = g_pEngineData->m_pRoot;
        ZASSERT(pRoot->IsDynamicContainer());
        auto* pTree = pRoot->GetDynamicTreePtr();
        if (!pTree)
            return 0;

        STreeGetDynamic info {};
        info.pChkFunc = TreeGetDynamicCallBack;
        info.pGeomList = pGeomList;
        info.pGeomListEnd = pGeomListEnd;
        info.lGeomConMask = lGeomConMask;
        info.eGTT = eGTT;
        ZVector3 size { vSize };
        TransformBox(mMat, size);
        ZVector3 center { vCen };
        pTree->CheckCube(&info, center - size, center + size);
        info.ClearMarks();

        if (bExact)
        {
            uint32_t count = info.lNrGeomsInList;
            ZVector3 localCenter { vCen };
            ZMat3x3 localMatrix { mMat };
            for (uint32_t i = 0; i < count; ++i)
            {
                ZVector3 geomCenter;
                ZMat3x3 geomMatrix;
                pGeomList[i]->GetCen(geomCenter);
                mreset(geomMatrix);
                pGeomList[i]->GetRootMatPos(geomMatrix, geomCenter);
                if (!rectBoxColi(localMatrix, localCenter, vSize, geomMatrix, geomCenter, pGeomList[i]->Size()))
                    pGeomList[i--] = pGeomList[--count];
            }
            return count;
        }
        return info.lNrGeomsInList;
    }

    uint32_t ZCollisionBase::GetDynamicGeomsInBoxInRooms(ZBaseGeom** pGeomList, ZBaseGeom** pGeomListEnd, eGlobalTreeType eGTT, ZROOM** pRoomList, uint32_t lNrRooms, const float* mMat, const float* vCen, const float* vSize, uint32_t lGeomConMask, bool bExact)
    {
        auto* pRoot = g_pEngineData->m_pRoot;
        ZASSERT(pRoot->IsDynamicContainer());
        if (!pRoot->GetDynamicTreePtr() || !lNrRooms)
            return 0;

        STreeGetDynamic info {};
        info.pChkFunc = TreeGetDynamicCallBack;
        info.pGeomList = pGeomList;
        info.pGeomListEnd = pGeomListEnd;
        info.lGeomConMask = lGeomConMask;
        info.eGTT = eGTT;
        ZVector3 size { vSize };
        TransformBox(mMat, size);
        ZVector3 center { vCen };
        for (uint32_t i = 0; i < lNrRooms; ++i)
        {
            info.pRoom = pRoomList[i];
            pRoot->GetDynamicTreePtr()->CheckCube(&info, center - size, center + size);
        }
        info.ClearMarks();
        if (!bExact)
            return info.lNrGeomsInList;

        uint32_t count = info.lNrGeomsInList;
        ZMat3x3 localMatrix { mMat };
        for (uint32_t i = 0; i < count; ++i)
        {
            ZVector3 geomCenter;
            ZMat3x3 geomMatrix;
            pGeomList[i]->GetCen(geomCenter);
            mreset(geomMatrix);
            pGeomList[i]->GetRootMatPos(geomMatrix, geomCenter);
            if (!rectBoxColi(localMatrix, vCen, vSize, geomMatrix, geomCenter, pGeomList[i]->Size()))
                pGeomList[i--] = pGeomList[--count];
        }
        return count;
    }

    bool ZCollisionBase::GetStripsInsideBox(uint32_t* pNrStrips, char* pMemBuffer, uint32_t lMemBufferSize, const float* mBoxMatrix, const float* vBoxPosition, const float* vBoxDimensions, uint32_t lColiMask, bool bCheckStatic, bool bCheckDynamic, bool bIgnoreActors, eGlobalTreeType eGTT)
    {
        ZBaseGeom* geoms[MAX_GEOMS_NR] {};
        const uint32_t count = GetGeomsInBox(geoms, &geoms[MAX_GEOMS_NR], eGTT, mBoxMatrix, vBoxPosition,
            vBoxDimensions, lColiMask, bCheckStatic, bCheckDynamic, true);
        SStripInsideBoxCubeChk info {};
        info.pChkFunc = CallBackStripInsideBox;
        info.pUniqueSubStripInfo = reinterpret_cast<char*>(m_pUniqueSubStripInfo);
        info.pMemBuffer = pMemBuffer;
        info.pMemBufferEnd = pMemBuffer + lMemBufferSize;
        info.lColiMask = lColiMask;
        info.pCollisionBase = this;
        for (uint32_t i = 0; i < count; ++i)
        {
            info.pBaseGeom = geoms[i];
            const auto* hdr = ZPrimControlBase::GetPrimitive<const SPrimHeader>(geoms[i]->Prim());
            if (!hdr)
                continue;
            uint32_t id = 0;
            if (hdr->lType == EPrimType::PTSTRIP || hdr->lType == EPrimType::PTDOT3STRIP)
                id = reinterpret_cast<const SPrimStrips*>(hdr)->lColiId;
            else if (hdr->lType == EPrimType::PTOBJECTHEADER)
                id = reinterpret_cast<const SPrimObjectHeader*>(hdr)->lColiId;
            auto* tree = GetOctreePtr(id);
            if (!tree)
                continue;
            ZVector3 localPos { vBoxPosition };
            ZMat3x3 localMat { mBoxMatrix };
            geoms[i]->GetLocalMatPos(localMat, localPos);
            mcpy(info.mBaseGeomToBox, localMat.data);
            vcpy(info.vBaseGeomToBox, localPos);
            vcpy(info.vBoxDimensions, vBoxDimensions);
            ZVector3 localSize { vBoxDimensions };
            TransformBox(localMat, localSize);
            tree->CheckCube(&info, localPos - localSize, localPos + localSize);
        }
        *pNrStrips = info.lNrStrips;
        return info.pMemBufferEnd - info.pMemBuffer >= 0x498;
    }

    bool ZCollisionBase::CalcLineColi_(SExtendedImpactInfo *pImpact, eGlobalTreeType eGTT, const float* vPos, const float* vVect, bool bBothSides, uint32_t GeomConMask, bool bCheckStatic, bool bCheckDynamic)
    {
        pImpact->m_HitCache.___u0.lId = 0;
        bool bResult = false;
        if (bCheckStatic)
        {
            ZASSERT(m_pRoomColiTree);

            SRoomLineChk roomInfo {};
            SGeomLineChk geomInfo {};
            roomInfo.fResT = pImpact->fPercent;
            geomInfo.fResT = pImpact->fPercent;
            roomInfo.pChkFunc = CalcRoomLineCallBack;
            roomInfo.vStart = vPos;
            roomInfo.vVect = vVect;
            roomInfo.eGTT = eGTT;
            roomInfo.pGeomLineChk = &geomInfo;
            roomInfo.m_pRoomTreePtr = static_cast<char*>(m_pRoomColiTree->GetTreeDataPtr());
            geomInfo.pChkFunc = CalcGeomLineCallBack;
            geomInfo.GeomConMask = GeomConMask;
            geomInfo.vStart = vPos;
            geomInfo.vVect = vVect;
            geomInfo.pStripLineChk = nullptr;
            SStripLineChk stripInfo {};
            stripInfo.fResT = pImpact->fPercent;
            stripInfo.pChkFunc = CalcStripLineCallBack;
            stripInfo.pImpact = pImpact;
            stripInfo.pUniqueSubStripInfo = reinterpret_cast<char*>(m_pUniqueSubStripInfo);
            vcpy(stripInfo.vStart, vPos);
            vcpy(stripInfo.vVect, vVect);
            stripInfo.bBothSides = bBothSides;
            stripInfo.ColiMask = GeomConMask;
            geomInfo.pStripLineChk = &stripInfo;
            ZVector3 end = ZVector3(vPos) + ZVector3(vVect);
            bResult = m_pRoomColiTree->CheckLinesegment(&roomInfo, ZVector3(vPos), end);
            const uint32_t roomCount = roomInfo.m_bWorkRoomsWrapAround
                ? SRoomLineChk::MAX_WORK_ROOM_NR : roomInfo.m_lCurWorkRoom;
            for (uint32_t i = 0; i < roomCount; ++i)
                roomInfo.m_pWorkRoomList[i]->SetRoomControl(0, 1u);
        }

        if (bCheckDynamic && g_pEngineData->m_pRoot->IsDynamicContainer())
            bResult = CalcDynamicLineCollision(pImpact, g_pEngineData->m_pRoot, eGTT, vPos, vVect, bBothSides, GeomConMask) || bResult;
        if (!bResult)
            return false;
        pImpact->pBaseGeom->GetRootPoint(pImpact->vPosition);
        pImpact->m_iColiMaterialDescId = FindMaterialDescriptor(pImpact->m_HitCache.___u0.__s0.lIdHi);
        return true;
    }

    ZCollisionBase* ZCollisionBase::GetCollisionInterface()
    {
        return ZCollisionBase::s_pCollisionBase;
    }

    STATIC_CLASS_VAR_IMPL(ZCollisionBase, ZCollisionBase*, s_pCollisionBase, 0x0090DE98, nullptr);
}
