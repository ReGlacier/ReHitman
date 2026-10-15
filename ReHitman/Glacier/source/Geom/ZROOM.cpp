#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIGHT.h>
#include <Glacier/Geom/ZENVIRONMENT.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/ZUniAssert.h>


namespace Glacier
{
    ZROOM::ZROOM(const char* psName, ZBaseGeom* pBaseGeom)
        : ZTreeGroup(psName, pBaseGeom)
        , m_LightSwitches(2, 1)
        , m_FurnitureList(1, 0)
        , m_StaticShadowSampleData()
        , m_lCacheIndex(-1)
        , m_lSoundGraphId(-1)
        , m_pRoomCache(nullptr)
        , m_bIsOnDrawStack(false)
        , m_pTempRoom(nullptr)
        , m_pExits(nullptr)
        , m_lNrExits(0)
        , m_dwRoomRef(0)
        , m_pDynamicGeoms(nullptr)
        , m_lRoomControl(0)
        , m_pEnvironment(nullptr)
        , m_lRoomOccl(0)
        , m_lStaticGeomsCustomDrawList(0)
        , m_lStaticGeomsPrimDrawList(0)
        , m_lDynamicGeomsDrawList(0)
        , m_lFogColor(0)
        , m_eLocationState(ELocation::eUNDEFINED)
        , m_pActorsAwareOfBrokenLight(nullptr)
        , m_lMusicId(0)
        , m_iLastVisibleFrameCount(0)
        , m_iLightState(1)
        , m_eNoiseLevel(ENoiseLevel::eNormal)
    {
        m_lGroupCon &= ~0xFCFFFFFFu;
        m_rAttachedDrawBaseGeoms[0] = 0;
        m_rAttachedDrawBaseGeoms[1] = 0;
    }

    // PC 0x004F81A0. Resolves packed 1-based geometry references stored in the room's
    // exits and neighbor-room table into runtime ZROOM*/ZREF values via pRemapTable.
    void ZROOM::RemapRefs(uint32_t* pRemapTable, uint32_t lCount)
    {
        // Exits: each exit's m_pNeighbor holds a packed 1-based geom number before remap.
        if (m_lNrExits)
        {
            if ((m_pExits->m_lControl & 4) == 0)
            {
                m_pExits->m_lControl |= 4; // mark this room's exits as remapped

                for (uint32_t i = 0; i < m_lNrExits; ++i)
                {
                    ZExit& rExit = m_pExits[i];
                    if (rExit.m_lControl & 2)
                    {
                        ZROOM* pNeighbor = rExit.m_pNeighbor;
                        ZASSERT(pNeighbor);
                        const uint32_t lIndex = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pNeighbor)) - 1;
                        ZASSERT(lIndex < lCount);
                        ZROOM* pRemapped = reinterpret_cast<ZROOM*>(ZGEOM::RefToPtr(pRemapTable[lIndex]));
                        if (pRemapped)
                        {
                            ZASSERT((pRemapped->GetObjectId() & ZROOM::m_Mask) == ZROOM::m_Id);
                            ZASSERT((rExit.m_lControl & 2) != 0);
                            ZASSERT(pRemapped != this);
                        }
                        rExit.m_pNeighbor = pRemapped;
                    }
                    else
                    {
                        ZASSERT(rExit.m_pNeighbor == nullptr);
                    }
                }
            }
        }

        // Neighbor rooms: packed neighbor refs + geoms-in-exit lists.
        if (m_lNrNeighborRooms)
        {
            ZEngineDataBase* pEngineData = g_pSysInterface->m_pEngineData;
            const uintptr_t lFirstGeoms = reinterpret_cast<uintptr_t>(m_pNeighborRooms[0].m_pGeomsInExit);
            const uintptr_t lStaticStart = reinterpret_cast<uintptr_t>(pEngineData->m_pStaticBuffer);

            // Remap only when the packed geoms-in-exit value is not already a pointer into the static buffer.
            if (!pEngineData->m_pStaticBuffer
                || lFirstGeoms < lStaticStart
                || lFirstGeoms >= lStaticStart + static_cast<uintptr_t>(pEngineData->m_lStaticBufferLength))
            {
                for (uint32_t i = 0; i < m_lNrNeighborRooms; ++i)
                {
                    ZNeighborRoom& rNbr = m_pNeighborRooms[i];
                    ZASSERT(rNbr.m_pNeighbor != nullptr);
                    const uint32_t lNbr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(rNbr.m_pNeighbor)) - 1;
                    ZASSERT(lNbr < lCount);
                    ZGEOM* pNbrGeom = ZGEOM::RefToPtr(pRemapTable[lNbr]);

                    const uint32_t lGeomsOffset = reinterpret_cast<uint32_t>(rNbr.m_pGeomsInExit);
                    const uint32_t lNrGeoms = rNbr.m_lNrGeomsInExit;
                    rNbr.m_pNeighbor = reinterpret_cast<ZROOM*>(pNbrGeom);
                    uint32_t* pGeoms = reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(m_pNeighborRooms) + lGeomsOffset);
                    rNbr.m_pGeomsInExit = pGeoms;

                    for (uint32_t j = 0; j < lNrGeoms; ++j)
                    {
                        const uint32_t lRef = pGeoms[j];
                        ZASSERT(lRef != 0);
                        const uint32_t lIndex = lRef - 1;
                        ZASSERT(lIndex < lCount);
                        ZGEOM* pGeom = ZGEOM::RefToPtr(pRemapTable[lIndex]);
                        pGeoms[j] = pGeom ? pGeom->GetRef() : 0;
                    }
                }
            }
        }

        if (!m_lNrNeighborRooms)
            m_pNeighborRooms = nullptr;
        if (!m_lNrExits)
            m_pExits = nullptr;
    }

    ZROOM::~ZROOM()
    {
        // PC repeats the child cleanup in each group destructor level.
        while (m_pGroupFirst)
        {
            m_pGroupFirst->~ZBaseGeom();
        }

        FreeGeomsLists();
        if (m_pActorsAwareOfBrokenLight)
        {
            ZUniMemory::Delete(m_pActorsAwareOfBrokenLight);
            m_pActorsAwareOfBrokenLight = nullptr;
        }
    }

    bool ZROOM::PostLoad(ISerializerStream& stream)
    {
        m_lGroupCon &= ~0xFCFFFFFFu;

        return true;
    }

    void ZROOM::LoadSave(ISerializerStream& stream, bool bSaving)
    {
        ZGROUP::LoadSave(stream, bSaving);

        stream.Exchange("rAttached1", m_rAttachedDrawBaseGeoms[0]);
        stream.Exchange("rAttached2", m_rAttachedDrawBaseGeoms[1]);

        for (int i = 0; i < m_lNrExits; ++i)
        {
            stream.Exchange("ExitControl", m_pExits[i].m_lControl);
        }
    }

    const RTP::ZPropertyInfo& ZROOM::GetProperties() const
    {
        return ZROOM::Info;
    }

    uint32_t ZROOM::GetObjectId() const
    {
        return ZROOM::m_Id;
    }

    void ZROOM::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = ZROOM::m_Id;
        mask = ZROOM::m_Mask;
    }

    ZGEOMCLASSINFO* ZROOM::GetOldClassInfo() const
    {
        return ZROOM::m_OldClassInfo;
    }

    void ZROOM::ClassInit()
    {
        if (m_eLocationState != ELocation::eUNDEFINED)
            return;

        if (auto* pParentGroup = BaseGeom()->ParentGroup())
        {
            const char* pszParentName = pParentGroup->Name();
            if (striwcmp(pszParentName, "*inside*"))
            {
                if (!striwcmp(pszParentName, "*outside*"))
                {
                    m_eLocationState = ELocation::eOUTSIDE;
                }
            }
            else
            {
                m_eLocationState = ELocation::eINSIDE;
            }
        }
    }

    void ZROOM::PostClassInit2()
    {
        if (ZSoundDllBase* pSoundDll = g_pSysInterface->GetSoundDll(); pSoundDll && m_dwRoomRef)
        {
            m_lAudioFilter = static_cast<int32_t>(reinterpret_cast<uintptr_t>(
                pSoundDll->GetPackedObject(m_dwRoomRef)));
        }
    }

    void ZROOM::SetFogColor(uint32_t lColor)
    {
        uint32_t lCameraBackgroundColor = 0;
        g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("CameraBackgroundColor", reinterpret_cast<int*>(&lCameraBackgroundColor));

        m_lFogColor = (lCameraBackgroundColor & 0xFF00FF00)
            | ((lCameraBackgroundColor & 0xFF) << 16)
            | ((lCameraBackgroundColor >> 16) & 0xFF);
    }

    void ZROOM::AddActorAwareOfBrokenLight(ZREF rActor)
    {
        ZASSERT(m_iLightState == 2);
        if (!m_pActorsAwareOfBrokenLight)
            m_pActorsAwareOfBrokenLight = REFTAB::MakeReftab(1, 0);

        ZASSERT(m_pActorsAwareOfBrokenLight);
        m_pActorsAwareOfBrokenLight->Add(rActor);
    }

    bool ZROOM::IsActorAwareOfBrokenLight(ZREF rActor) const
    {
        return m_pActorsAwareOfBrokenLight && m_pActorsAwareOfBrokenLight->Exists(rActor);
    }

    void ZROOM::CopyData(const ZGEOM* Source)
    {
        if (const auto* pSource = geom_cast<ZROOM>(Source))
        {
            m_dwRoomRef = pSource->m_dwRoomRef;
            m_lSoundGraphId = pSource->m_lSoundGraphId;
            // DronCode: Next weird code; in PC there are unconditional assertion
            //           I skipped it due in PS2 it says ZASSERT(INEDITOR)
            //           Also, Mini Ninjas does not contains any assertions here
            m_lNrExits = pSource->m_lNrExits;
            m_pExits = pSource->m_pExits;
        }

        ZTreeGroup::CopyData(Source);
    }

    void ZROOM::SetStaticContainer(const bool& static_container)
    {
        MakeStaticContainer(static_container);
    }

    ZROOM* ZROOM::CalcBestRoom(ZREF rOldRoom, const ZMat3x3& mMat, const ZVector3& vPos, const ZVector3& s0)
    {
        ZERROR("ERROR: ZROOM::CalcBestRoom is not supported anymore!");
        return nullptr;
    }

    bool ZROOM::AddDynamicGeomToRoom(ZBaseGeom* pBaseGeom)
    {
        if (!m_pDynamicGeoms)
        {
            auto* p = reinterpret_cast<ZPoolAllocRefTab*>(ZROOM::s_DynamicGeomsAllocator.Alloc(sizeof(ZPoolAllocRefTab)));
            if (p)
            {
                new (p) ZPoolAllocRefTab(&ZROOM::s_DynamicGeomsAllocator);
            }
            else
            {
                ZASSERT(p);
            }

            m_pDynamicGeoms = p;
        }

        // Weird code, I know
        if (!m_pDynamicGeoms->Exists(reinterpret_cast<uint32_t>(pBaseGeom)))
        {
            m_pDynamicGeoms->Add(reinterpret_cast<uint32_t>(pBaseGeom));
        }

        return true;
    }

    void ZROOM::RemoveDynamicGeomFromRoom(ZBaseGeom* pBaseGeom)
    {
        const auto lBaseGeom = reinterpret_cast<uint32_t>(pBaseGeom); // I don't know why IOI didn't use ZREF here, it's weird shitcode

        if (m_pDynamicGeoms && m_pDynamicGeoms->Exists(lBaseGeom))
        {
            m_pDynamicGeoms->Remove(lBaseGeom);
            ZASSERT(!m_pDynamicGeoms->Exists(lBaseGeom));
        }
    }

    void ZROOM::SetRoomControl(uint32_t lAdd, uint32_t lRemove)
    {
        m_lRoomControl = lAdd | (m_lRoomControl & ~lRemove);
    }

    uint32_t ZROOM::RoomControl() const
    {
        return m_lRoomControl;
    }

    ZBaseGeom** ZROOM::GetDynamicLightsInRoom(ZBaseGeom** pDrawGeomsList, ZBaseGeom** pDrawGeomsListEnd)
    {
        if (!m_pDynamicGeoms)
        {
            return pDrawGeomsList;
        }

        for (auto* pBaseGeom : m_pDynamicGeoms->As<ZBaseGeom*>())
        {
            if (pDrawGeomsList >= pDrawGeomsListEnd)
            {
                return pDrawGeomsList;
            }

            if (pBaseGeom->IsDerivedFrom<ZLIGHT>())
            {
                *pDrawGeomsList++ = pBaseGeom;
            }
            else if (pBaseGeom->IsDerivedFrom<ZGROUP>())
            {
                auto* pGroupGeom = static_cast<ZGROUP*>(pBaseGeom->GetGeom());
                if ((pGroupGeom->GroupControl() & ZGROUP::ZGRPCF_GROUP_CONTAINS_LIGHT) != 0)
                {
                    for (ZBaseGeom* pCur = pGroupGeom->BaseGeom(); pCur; pGroupGeom->RecurGetNext(&pCur))
                    {
                        if (pCur->IsDerivedFrom<ZLIGHT>() && pDrawGeomsList < pDrawGeomsListEnd)
                        {
                            *pDrawGeomsList++ = pCur;
                        }
                    }
                }
            }
        }

        return pDrawGeomsList;
    }

    ZBaseGeom** ZROOM::GetDynamicDrawGeomsLists(ZBaseGeom** pDrawGeomsList, ZBaseGeom** pDrawGeomsListEnd) const
    {
        SGeomPairRecursion sRecur {};
        sRecur.InitPair(m_lDynamicGeomsDrawList);

        while (sRecur.DpInsertList && sRecur.m_cCur != sRecur.m_cCurEnd)
        {
            auto* pPayload = reinterpret_cast<uintptr_t*>(
                reinterpret_cast<char*>(sRecur.DpInsertList) + sizeof(SBaseGeomListHeader));

            const auto pFirstGeom = reinterpret_cast<ZBaseGeom*>(pPayload[sRecur.m_cCur] & ~uintptr_t(7));
            const auto pLastGeom = reinterpret_cast<ZBaseGeom*>(pPayload[sRecur.m_cCur + 1] & ~uintptr_t(7));
            sRecur.m_cCur += 2;

            for (ZBaseGeom* pGeom = pFirstGeom; pGeom <= pLastGeom; pGeom = reinterpret_cast<ZBaseGeom*>(reinterpret_cast<char*>(pGeom) + sizeof(ZBaseGeom)))
            {
                if (pDrawGeomsList >= pDrawGeomsListEnd)
                {
                    return pDrawGeomsList;
                }

                if ((pGeom->m_lControl & 0x10000000) == 0)
                {
                    *pDrawGeomsList++ = pGeom;
                }
            }

            sRecur.NextPair();
        }

        return pDrawGeomsList;
    }

    ZBaseGeom** ZROOM::GetStaticPrimDrawGeomsListsRecur(ZBaseGeom** pDrawGeomsList, ZBaseGeom** pDrawGeomsListEnd)
    {
        SGeomPairRecursion sRecur {};
        sRecur.InitPair(m_lStaticGeomsPrimDrawList);

        while (sRecur.DpInsertList && sRecur.m_cCur != sRecur.m_cCurEnd)
        {
            auto* pPayload = reinterpret_cast<uintptr_t*>(
                reinterpret_cast<char*>(sRecur.DpInsertList) + sizeof(SBaseGeomListHeader));

            const auto pFirstGeom = reinterpret_cast<ZBaseGeom*>(pPayload[sRecur.m_cCur] & ~uintptr_t(7));
            const auto pLastGeom = reinterpret_cast<ZBaseGeom*>(pPayload[sRecur.m_cCur + 1] & ~uintptr_t(7));
            sRecur.m_cCur += 2;

            if (pDrawGeomsList >= pDrawGeomsListEnd)
            {
                break;
            }

            *pDrawGeomsList++ = pFirstGeom;
            *pDrawGeomsList++ = pLastGeom;

            sRecur.NextPair();
        }

        return pDrawGeomsList;
    }

    ZBaseGeom** ZROOM::GetStaticCustomDrawGeomsListsRecur(ZBaseGeom** pDrawGeomsList, ZBaseGeom** pDrawGeomsListEnd)
    {
        SGeomPairRecursion sRecur {};
        sRecur.InitPair(m_lStaticGeomsCustomDrawList);

        while (sRecur.DpInsertList && sRecur.m_cCur != sRecur.m_cCurEnd)
        {
            auto* pPayload = reinterpret_cast<uintptr_t*>(
                reinterpret_cast<char*>(sRecur.DpInsertList) + sizeof(SBaseGeomListHeader));

            const auto pFirstGeom = reinterpret_cast<ZBaseGeom*>(pPayload[sRecur.m_cCur] & ~uintptr_t(7));
            const auto pLastGeom = reinterpret_cast<ZBaseGeom*>(pPayload[sRecur.m_cCur + 1] & ~uintptr_t(7));
            sRecur.m_cCur += 2;

            if (pDrawGeomsList >= pDrawGeomsListEnd)
            {
                break;
            }

            *pDrawGeomsList++ = pFirstGeom;
            *pDrawGeomsList++ = pLastGeom;

            sRecur.NextPair();
        }

        return pDrawGeomsList;
    }

    ZBaseGeom** ZROOM::GetStaticLightsRecur(ZBaseGeom** pDrawGeomsList, ZBaseGeom** pDrawGeomsListEnd)
    {
        for (auto* pBaseGeom = m_pGroupFirst; ForGroupsCheck(pBaseGeom); pBaseGeom = pBaseGeom->Next())
        {
            if (!pBaseGeom->IsDerivedFrom<ZROOM>())
            {
                auto* pGroup = reinterpret_cast<ZGROUP*>(pBaseGeom->GetGeom());
                pDrawGeomsList = pGroup->GetStaticLights(pDrawGeomsList, pDrawGeomsListEnd);
            }
        }

        return ZGROUP::GetStaticLights(pDrawGeomsList, pDrawGeomsListEnd);
    }

    bool ZROOM::NotInRoomTree() const
    {
        return (RoomControl() & ZROOM_NOT_IN_TREE) != 0;
    }

    void ZROOM::FreeGeomsLists()
    {
        FreeDynamicGeomList();
        REFTAB32 aCollected;

        {
            SGeomPairRecursion sRecur {};
            sRecur.InitPair(m_lStaticGeomsPrimDrawList);

            while (sRecur.DpInsertList && sRecur.m_cCur != sRecur.m_cCurEnd)
            {
                auto* pPayload = reinterpret_cast<uintptr_t*>(
                    reinterpret_cast<char*>(sRecur.DpInsertList) + sizeof(SBaseGeomListHeader));
                const uintptr_t lFirstGeom = pPayload[sRecur.m_cCur] & ~uintptr_t(7);
                const uintptr_t lLastGeom = pPayload[sRecur.m_cCur + 1] & ~uintptr_t(7);
                sRecur.m_cCur += 2;

                for (uintptr_t lGeom = lFirstGeom; lGeom <= lLastGeom; lGeom += sizeof(ZBaseGeom))
                    aCollected.Add(static_cast<uint32_t>(lGeom));

                sRecur.NextPair();
            }
        }

        {
            SGeomPairRecursion sRecur {};
            sRecur.InitPair(m_lStaticGeomsCustomDrawList);

            while (sRecur.DpInsertList && sRecur.m_cCur != sRecur.m_cCurEnd)
            {
                auto* pPayload = reinterpret_cast<uintptr_t*>(
                    reinterpret_cast<char*>(sRecur.DpInsertList) + sizeof(SBaseGeomListHeader));
                const uintptr_t lFirstGeom = pPayload[sRecur.m_cCur] & ~uintptr_t(7);
                const uintptr_t lLastGeom = pPayload[sRecur.m_cCur + 1] & ~uintptr_t(7);
                sRecur.m_cCur += 2;

                for (uintptr_t lGeom = lFirstGeom; lGeom <= lLastGeom; lGeom += sizeof(ZBaseGeom))
                    aCollected.Add(static_cast<uint32_t>(lGeom));

                sRecur.NextPair();
            }
        }

        {
            SGeomPairRecursion sRecur {};
            sRecur.InitPair(m_lDynamicGeomsDrawList);

            while (sRecur.DpInsertList && sRecur.m_cCur != sRecur.m_cCurEnd)
            {
                auto* pPayload = reinterpret_cast<uintptr_t*>(
                    reinterpret_cast<char*>(sRecur.DpInsertList) + sizeof(SBaseGeomListHeader));
                const uintptr_t lFirstGeom = pPayload[sRecur.m_cCur] & ~uintptr_t(7);
                const uintptr_t lLastGeom = pPayload[sRecur.m_cCur + 1] & ~uintptr_t(7);
                sRecur.m_cCur += 2;

                for (uintptr_t lGeom = lFirstGeom; lGeom <= lLastGeom; lGeom += sizeof(ZBaseGeom))
                    aCollected.Add(static_cast<uint32_t>(lGeom));

                sRecur.NextPair();
            }
        }

        for (auto* pBaseGeom : aCollected.As<ZBaseGeom*>())
            pBaseGeom->DetachFromRoomsDrawLists(this);
    }

    void ZROOM::FreeDynamicGeomList()
    {
        if (m_pDynamicGeoms)
        {
            while (m_pDynamicGeoms->Count())
            {
                RefRun run;
                m_pDynamicGeoms->RunInitNxtRef(&run);
                auto* pBaseGeom = reinterpret_cast<ZBaseGeom*>(m_pDynamicGeoms->RunNxtRef(&run));
                if (run)
                {
                    RemoveDynamicGeomFromRoom(pBaseGeom);
                    pBaseGeom->RemoveFromRoomList(this);
                }
            }

            ZROOM::s_DynamicGeomsAllocator.Free(m_pDynamicGeoms);
            m_pDynamicGeoms = nullptr;
        }
    }

    void ZROOM::SetAttachedRoom(ZBaseGeom* pRoom)
    {
        if (!m_rAttachedDrawBaseGeoms[0])
        {
            m_rAttachedDrawBaseGeoms[0] = ZGeomBuffer::Instance().GeomPtrToRef(pRoom);
        }
        else if (!m_rAttachedDrawBaseGeoms[1])
        {
            m_rAttachedDrawBaseGeoms[1] = ZGeomBuffer::Instance().GeomPtrToRef(pRoom);
        }
        else
        {
            ZGEOM::RefToPtr(m_rAttachedDrawBaseGeoms[0]);
            ZGEOM::RefToPtr(m_rAttachedDrawBaseGeoms[1]);
        }
    }

    void ZROOM::CalcBoundFromExit(const ZROOM::ZExit* pExit, ZMat3x3& mMat, ZVector3& vPos, ZVector3& vSize)
    {
        ZVector3 vEdge1 = pExit->p2 - pExit->p1;
        ZVector3 vEdge2 = pExit->p3 - pExit->p1;

        ZVector3 vNormal;
        vcross(vNormal.Get(), vEdge1.Get(), vEdge2.Get());
        vnorm(vNormal.Get());

        createmat(mMat.data, vNormal.Get(), nullptr);

        ZVector3 vMin { 0.0f, 0.0f, 0.0f };
        ZVector3 vMax { 0.0f, 0.0f, 0.0f };

        for (const ZVector3* pPoint = &pExit->p2; pPoint <= &pExit->p4; ++pPoint)
        {
            ZVector3 vPoint = *pPoint - pExit->p1;
            vmtmul(vPoint.Get(), mMat.data);

            vmin(vMin.Get(), vPoint.Get());
            vmax(vMax.Get(), vPoint.Get());
        }

        vPos = (vMax + vMin) * 0.5f;
        vSize = vMax - vPos;

        vmmul(vPos.Get(), mMat.data);
        vPos += pExit->p1;
    }

    void ZROOM::GetNotInRoomTree(bool& bNotInRoomTree)
    {
        bNotInRoomTree = (RoomControl() & ZROOM_NOT_IN_TREE) != 0;
    }

    void ZROOM::SetNotInRoomTree(const bool& bNotInRoomTree)
    {
        SetRoomControl(bNotInRoomTree ? ZROOM_NOT_IN_TREE : 0, bNotInRoomTree ? 0 : ZROOM_NOT_IN_TREE);
    }

    void ZROOM::GetDisableAudioEvents(bool& bDisableAudioEvents)
    {
        bDisableAudioEvents = (RoomControl() & 8) != 0;
    }

    void ZROOM::SetDisableAudioEvents(const bool& bDisableAudioEvents)
    {
        SetRoomControl(bDisableAudioEvents ? 8 : 0, bDisableAudioEvents ? 0 : 8);
    }

    void ZROOM::GetExitsOffset(int32_t& lOffset)
    {
        ZASSERT(false);
        lOffset = 0;
    }

    void ZROOM::SetExitsOffset(const int32_t& lOffset)
    {
        m_pExits = reinterpret_cast<ZExit*>(g_pSysInterface->m_pEngineData->GetStaticBuffer() + lOffset);
    }

    void ZROOM::GetNeighborsOffset(int32_t& lOffset)
    {
        ZASSERT(false);
        lOffset = 0;
    }

    void ZROOM::SetNeighborsOffset(const int32_t& lOffset)
    {
        m_pNeighborRooms = reinterpret_cast<ZNeighborRoom*>(g_pSysInterface->m_pEngineData->GetStaticBuffer() + lOffset);
    }

    void ZROOM::GetEnvironment(ZGEOMREF& rEnvironment)
    {
        ZASSERT(false);
        rEnvironment.m_Value = 0;
    }

    void ZROOM::SetEnvironment(const ZGEOMREF& rEnvironment)
    {
        if (!rEnvironment.m_Value)
        {
            m_pEnvironment = nullptr;
            return;
        }

        auto* pEnvironment = ZGEOM::RefToPtr(rEnvironment.GetRef());
        ZASSERT(pEnvironment && (pEnvironment->GetObjectId() & ZENVIRONMENT::m_Mask) == ZENVIRONMENT::m_Id);
        m_pEnvironment = pEnvironment->BaseGeom();
    }

    uint32_t ZROOM::GetExitsIndicesInsideBox(uint16_t* pExitIndices, uint32_t maxCount, const ZMat3x3& mMat, const ZVector3& vPos, const ZVector3& vSize)
    {
        if (!m_lNrExits)
            return 0u;

        ZMat3x3 mRoot;
        ZVector3 vRoot;

        GetRootTM(mRoot, vRoot);

        uint32_t lResult = 0u;
        for (uint32_t lExitIdx = 0; lExitIdx < m_lNrExits; ++lExitIdx)
        {
            ZMat3x3 mExitMat;
            ZVector3 vExitPos;
            ZVector3 vExitSize;

            CalcBoundFromExit(&m_pExits[lExitIdx], mExitMat, vExitPos, vExitSize);

            vmmul(vExitPos.Get(), mRoot.data);
            vadd(vExitPos.Get(), vRoot.Get());

            if (rectBoxColi(mMat, vPos, vSize, mExitMat, vExitPos, vExitSize))
            {
                pExitIndices[lResult] = static_cast<uint16_t>(lExitIdx);
                ++lResult;
                if (lResult == maxCount)
                {
                    break;
                }
            }
        }

        return lResult;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        static ZEnumEntry NoiseLevelEntries[] = {
            {nullptr, ZROOM::eSuperQuiet, "eSuperQuiet"},
            {&NoiseLevelEntries[0], ZROOM::eQuiet, "eQuiet"},
            {&NoiseLevelEntries[1], ZROOM::eNormal, "eNormal"},
            {&NoiseLevelEntries[2], ZROOM::eNoisy, "eNoisy"},
            {&NoiseLevelEntries[3], ZROOM::eVeryNoisy, "eVeryNoisy"},
            {&NoiseLevelEntries[4], ZROOM::eNoEvents, "eNoEvents"}
        };
        static ZEnumInfo NoiseLevelInfo { &NoiseLevelEntries[5], "ENoiseLevel", sizeof(ZROOM::ENoiseLevel) };

        static ZEnumEntry LocationEntries[] = {
            {nullptr, ZROOM::eUNDEFINED, "eUNDEFINED"},
            {&LocationEntries[0], ZROOM::eOUTSIDE, "eOUTSIDE"},
            {&LocationEntries[1], ZROOM::eINSIDE, "eINSIDE"},
            {&LocationEntries[2], ZROOM::eBOTH, "eBOTH"}
        };
        static ZEnumInfo LocationInfo { &LocationEntries[3], "ELocation", sizeof(ZROOM::ELocation) };

        static RTP::ZDataProperty<float[3]> Wind {
            .m_Node = { .m_Next = nullptr, .m_Name = "m_vWind", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZROOM, m_vWind))
        };

        static RTP::ZVirtualProperty<ZGEOMREF> EnvironmentLight {
            .m_Node = { .m_Next = Wind, .m_Name = "EnvironmentLight", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &ZROOM::GetEnvironment,
            .m_Set = &ZROOM::SetEnvironment
        };

        static RTP::ZVirtualProperty<int> NeighborsOffset {
            .m_Node = { .m_Next = EnvironmentLight, .m_Name = "NeighborsOffset", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Virtual_int,
            .m_Get = &ZROOM::GetNeighborsOffset,
            .m_Set = &ZROOM::SetNeighborsOffset
        };

        static RTP::ZVirtualProperty<int> ExitOffsets {
            .m_Node = { .m_Next = NeighborsOffset, .m_Name = "ExitOffsets", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Virtual_int,
            .m_Get = &ZROOM::GetExitsOffset,
            .m_Set = &ZROOM::SetExitsOffset
        };

        static RTP::ZVirtualProperty<bool> DisableAudioEvents {
            .m_Node = { .m_Next = ExitOffsets, .m_Name = "DisableAudiEvt", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZROOM::GetDisableAudioEvents,
            .m_Set = &ZROOM::SetDisableAudioEvents
        };

        static RTP::ZVirtualProperty<bool> NotInRoomData {
            .m_Node = { .m_Next = DisableAudioEvents, .m_Name = "NotInRoomData", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Virtual_bool,
            .m_Get = &ZROOM::GetNotInRoomTree,
            .m_Set = &ZROOM::SetNotInRoomTree
        };

        static RTP::ZDataProperty<ZRawData> StaticShadowSampleData {
            .m_Node = { .m_Next = NotInRoomData, .m_Name = "m_StaticShadowSampleData", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Data_ZRawData,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_StaticShadowSampleData)
        };

        static RTP::ZEnumProperty LocationState {
            .m_Node = { .m_Next = StaticShadowSampleData, .m_Name = "m_eLocationState", .m_Filter = 3 },
            .m_VirtualTable = &RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_eLocationState),
            .m_Info = &LocationInfo
        };

        static RTP::ZEnumProperty NoiseLevel {
            .m_Node = { .m_Next = LocationState, .m_Name = "m_eNoiseLevel", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_eNoiseLevel),
            .m_Info = &NoiseLevelInfo
        };

        static RTP::ZDataProperty<uint32_t> MusicId {
            .m_Node = { .m_Next = NoiseLevel, .m_Name = "m_lMusicId", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_lMusicId)
        };

        static RTP::ZDataProperty<uint32_t> RoomControlProperty {
            .m_Node = { .m_Next = MusicId, .m_Name = "m_lRoomControl", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_lRoomControl)
        };

        static RTP::ZDataProperty<REFTAB*> ActorsAwareOfBrokenLight {
            .m_Node = { .m_Next = RoomControlProperty, .m_Name = "m_pActorsAwareOfBrokenLight", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB_ptr,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_pActorsAwareOfBrokenLight)
        };

        static RTP::ZDataProperty<REFTAB> FurnitureList {
            .m_Node = { .m_Next = ActorsAwareOfBrokenLight, .m_Name = "m_FurnitureList", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_FurnitureList)
        };

        static RTP::ZDataProperty<REFTAB> LightSwitches {
            .m_Node = { .m_Next = FurnitureList, .m_Name = "m_LightSwitches", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_LightSwitches)
        };

        static RTP::ZDataProperty<uint32_t> LightState {
            .m_Node = { .m_Next = LightSwitches, .m_Name = "m_iLightState", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_iLightState)
        };

        static RTP::ZDataProperty<uint32_t> LastVisibleFrameCount {
            .m_Node = { .m_Next = LightState, .m_Name = "m_iLastVisibleFrameCount", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_iLastVisibleFrameCount)
        };

        static RTP::ZDataProperty<ZAUDIOREF> RoomRef {
            .m_Node = { .m_Next = LastVisibleFrameCount, .m_Name = "m_dwRoomRef", .m_Filter = 3 },
            .m_VirtualTable = &RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_dwRoomRef)
        };

        static RTP::ZDataProperty<int> SoundGraphId {
            .m_Node = { .m_Next = RoomRef, .m_Name = "m_lSoundGraphId", .m_Filter = 2 },
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_lSoundGraphId)
        };

        static RTP::ZDataProperty<uint8_t> NeighborRoomCount {
            .m_Node = { .m_Next = SoundGraphId, .m_Name = "m_lNrNeighborRooms", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Data_uchar,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_lNrNeighborRooms)
        };

        static RTP::ZDataProperty<uint32_t> ExitCount {
            .m_Node = { .m_Next = NeighborRoomCount, .m_Name = "m_lNrExits", .m_Filter = 1 },
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZROOM, m_lNrExits)
        };
    }

    DECLARE_GEOM_CLASS_IMPL(
        ZROOM,      // ClassName
        ZTreeGroup, // BaseClass
        0x0097B548, // OldClassInfoAddr
        "ZROOM", // FactoryName
        0x0076E998, // FactoryNameAddr
        cProperties::ExitCount, // FirstProperty PC node 0x0080E33C
        0x0080E35C, // PropertiesAddr
        0x0097B4D4, // IdAddr
        0x0097B4D8  // MaskAddr
    );
#   pragma endregion

    uint8_t ZROOM::s_DynamicGeomsBuffer[32768] { 0 }; // PC 0x009734C8
    ZPoolAllocator ZROOM::s_DynamicGeomsAllocator { (char*)&ZROOM::s_DynamicGeomsBuffer[0], 32768, "ZROOM::s_DynamicGeomsAllocator", false }; // PC 0x0097B4E4
}
