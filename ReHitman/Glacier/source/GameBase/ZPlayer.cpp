#include <Glacier/GameBase/ZPlayer.h>

#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/Boid/ZBoidSystem.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/GameBase/Movement/ZMovementAnimation.h>
#include <Glacier/GameBase/Movement/ZMovementBaseMove.h>
#include <Glacier/GameBase/Movement/ZMovementGuide.h>
#include <Glacier/GameBase/Movement/ZMovementStand.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Physics/ZCollisionBox.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>

#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/ZUniMemory.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Glacier
{
    namespace
    {
        constexpr float kPlayerStrideLength = 200.0f; // PC 0x7FCD08
        constexpr float kPlayerPelvisBob = 0.003f; // PC 0x7FCD0C

        void Identity(ZMat3x3& m)
        {
            std::memset(m.data, 0, sizeof(m.data));
            m.data[0] = 1.0f;
            m.data[4] = 1.0f;
            m.data[8] = 1.0f;
        }

        void CopyMat(float* pDst, const float* pSrc)
        {
            std::memcpy(pDst, pSrc, sizeof(float) * 9);
        }

        void CopyVec(float* pDst, const float* pSrc)
        {
            std::memcpy(pDst, pSrc, sizeof(float) * 3);
        }

        float Length3(const float* pVector)
        {
            return std::sqrt(pVector[0] * pVector[0] + pVector[1] * pVector[1] + pVector[2] * pVector[2]);
        }

        void InterpolateMatrix(ZMat3x3& result, const ZMat3x3& from, const ZMat3x3& to, float t)
        {
            if (t <= 0.00012207031f) { result = from; return; }
            if (t >= 0.99987793f) { result = to; return; }
            ZVector3 x(
                from.data[0] + (to.data[0] - from.data[0]) * t,
                from.data[1] + (to.data[1] - from.data[1]) * t,
                from.data[2] + (to.data[2] - from.data[2]) * t);
            ZVector3 y(
                from.data[3] + (to.data[3] - from.data[3]) * t,
                from.data[4] + (to.data[4] - from.data[4]) * t,
                from.data[5] + (to.data[5] - from.data[5]) * t);
            const float xLength = x.Length();
            const float yLength = y.Length();
            if (xLength < 0.00012207031f || yLength < 0.00012207031f)
            {
                result = from;
                return;
            }
            x = x * (1.0f / xLength);
            y = y * (1.0f / yLength);
            ZVector3 z;
            vcross(z.Get(), y.Get(), x.Get());
            const float zLength = z.Length();
            if (zLength < 0.00012207031f)
            {
                result = from;
                return;
            }
            z = z * (1.0f / zLength);
            vcross(y.Get(), x.Get(), z.Get());
            CopyVec(&result.data[0], x.Get());
            CopyVec(&result.data[3], y.Get());
            CopyVec(&result.data[6], z.Get());
        }

        bool MovementWantsControl(ZMovementBase* pMovement, const float* pMat, const float* pPos, const float* pSpeed)
        {
            using Function = bool(__thiscall*)(ZMovementBase*, const float*, const float*, const float*);
            return reinterpret_cast<Function>((*reinterpret_cast<void***>(pMovement))[15])(pMovement, pMat, pPos, pSpeed);
        }

        bool MovementTerminatesControl(ZMovementBase* pMovement, bool bAbort)
        {
            using Function = bool(__thiscall*)(ZMovementBase*, bool);
            return reinterpret_cast<Function>((*reinterpret_cast<void***>(pMovement))[14])(pMovement, bAbort);
        }

        bool MovementDisablesUpperBody(ZMovementBase* pMovement)
        {
            using Function = bool(__thiscall*)(ZMovementBase*);
            return reinterpret_cast<Function>((*reinterpret_cast<void***>(pMovement))[23])(pMovement);
        }

        template <typename T>
        T* PropertyOffset(uint32_t offset)
        {
            return reinterpret_cast<T*>(offset);
        }

#define PLAYER_PROPERTY(Type, Name, Next, Filter, Table, Offset) \
        static RTP::ZDataProperty<Type> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &RTP::VirtualTables::Table, \
            .m_Offset = PropertyOffset<Type>(Offset)}
    }

    namespace cProperties
    {
        // PC 0x809C84..0x80998C. Offsets use the original RTP convention:
        // owner-field offset minus the ZSerializable subobject's four bytes.
        PLAYER_PROPERTY(bool, Property_760, nullptr, 2, Data_bool, 0x760);
        PLAYER_PROPERTY(float, Property_74C, Property_760, 2, Data_float, 0x74C);
        PLAYER_PROPERTY(int32_t, Property_748, Property_74C, 2, Data_int, 0x748);
        PLAYER_PROPERTY(int32_t, Property_744, Property_748, 2, Data_int, 0x744);
        PLAYER_PROPERTY(bool, Property_743, Property_744, 2, Data_bool, 0x743);
        PLAYER_PROPERTY(bool, Property_742, Property_743, 2, Data_bool, 0x742);
        PLAYER_PROPERTY(bool, Property_741, Property_742, 2, Data_bool, 0x741);
        PLAYER_PROPERTY(bool, Property_740, Property_741, 2, Data_bool, 0x740);
        PLAYER_PROPERTY(float[3], Property_734, Property_740, 2, Data_float_3, 0x734);
        PLAYER_PROPERTY(float[9], Property_710, Property_734, 2, Data_float_9, 0x710);
        PLAYER_PROPERTY(ZGEOMREF, Property_70C, Property_710, 2, Data_ZGEOMREF, 0x70C);
        PLAYER_PROPERTY(bool, Property_708, Property_70C, 2, Data_bool, 0x708);
        PLAYER_PROPERTY(float[3], Property_6FC, Property_708, 2, Data_float_3, 0x6FC);
        PLAYER_PROPERTY(float, Property_6F8, Property_6FC, 2, Data_float, 0x6F8);
        PLAYER_PROPERTY(bool, Property_6F4, Property_6F8, 2, Data_bool, 0x6F4);
        PLAYER_PROPERTY(float[3], Property_6E8, Property_6F4, 2, Data_float_3, 0x6E8);
        PLAYER_PROPERTY(float[3], Property_6DC, Property_6E8, 2, Data_float_3, 0x6DC);
        PLAYER_PROPERTY(float[9], Property_6B8, Property_6DC, 2, Data_float_9, 0x6B8);
        PLAYER_PROPERTY(float[3], Property_6AC, Property_6B8, 2, Data_float_3, 0x6AC);
        PLAYER_PROPERTY(float[9], Property_688, Property_6AC, 2, Data_float_9, 0x688);
        PLAYER_PROPERTY(float[3], Property_67C, Property_688, 2, Data_float_3, 0x67C);
        PLAYER_PROPERTY(float[9], Property_658, Property_67C, 2, Data_float_9, 0x658);
        PLAYER_PROPERTY(uint32_t, Property_654, Property_658, 2, Data_uint, 0x654);
        PLAYER_PROPERTY(float, Property_5AC, Property_654, 2, Data_float, 0x5AC);
        PLAYER_PROPERTY(float, Property_5A8, Property_5AC, 2, Data_float, 0x5A8);
        PLAYER_PROPERTY(float, Property_5A4, Property_5A8, 2, Data_float, 0x5A4);
        PLAYER_PROPERTY(bool, Property_5A0, Property_5A4, 2, Data_bool, 0x5A0);
        PLAYER_PROPERTY(int32_t, Property_59C, Property_5A0, 2, Data_int, 0x59C);
        PLAYER_PROPERTY(float, Property_598, Property_59C, 2, Data_float, 0x598);
        PLAYER_PROPERTY(float, Property_594, Property_598, 2, Data_float, 0x594);
        PLAYER_PROPERTY(float[3], Property_588, Property_594, 2, Data_float_3, 0x588);
        PLAYER_PROPERTY(float[3], Property_57C, Property_588, 2, Data_float_3, 0x57C);
        PLAYER_PROPERTY(float[3], Property_570, Property_57C, 2, Data_float_3, 0x570);
        PLAYER_PROPERTY(bool, Property_56C, Property_570, 2, Data_bool, 0x56C);
        PLAYER_PROPERTY(float, Property_568, Property_56C, 2, Data_float, 0x568);
        PLAYER_PROPERTY(int32_t, Property_404, Property_568, 3, Data_int, 0x404);
        PLAYER_PROPERTY(int32_t, Property_3D4, Property_404, 2, Data_int, 0x3D4);
        PLAYER_PROPERTY(ZGEOMREF, Property_3D0, Property_3D4, 2, Data_ZGEOMREF, 0x3D0);
        PLAYER_PROPERTY(bool, Property_3CC, Property_3D0, 2, Data_bool, 0x3CC);
    }

#undef PLAYER_PROPERTY

    DECLARE_GEOM_CLASS_PURE_IMPL(
        ZPlayer,
        ZLNKWHANDS,
        0x0099C9B0,
        "ZPlayer",
        0x007703A4,
        &cProperties::Property_3CC.m_Node,
        0x00809DA0,
        0x0099C954,
        0x0099C958
    );

    ZPlayer::ZPlayer(const char* psName, ZBaseGeom* pBaseGeom)
        : ZLNKWHANDS(psName, pBaseGeom)
        , m_Entity()
    {
        Initialize(psName, pBaseGeom);
    }

    ZPlayer::~ZPlayer()
    {
        for (uint32_t i = 0; i < 32; ++i)
        {
            if (!m_Movements[i])
                continue;
            switch (m_Movements[i]->m_lType)
            {
            case 1: ZUniMemory::Delete(static_cast<ZMovementAnimation*>(m_Movements[i])); break;
            case 2: ZUniMemory::Delete(static_cast<ZMovementStand*>(m_Movements[i])); break;
            case 3: ZUniMemory::Delete(static_cast<ZMovementBaseMove*>(m_Movements[i])); break;
            case 5: ZUniMemory::Delete(static_cast<ZMovementGuide*>(m_Movements[i])); break;
            default: ZUniMemory::Delete(m_Movements[i]); break;
            }
            m_Movements[i] = nullptr;
        }
        ZUniMemory::Delete(m_pkBoid);
        m_pkBoid = nullptr;
        if (g_pEngineData && g_pEngineData->m_pEntityTracker)
            g_pEngineData->m_pEntityTracker->Remove(m_Entity);
    }

    void ZPlayer::Initialize(const char*, ZBaseGeom*)
    {
        m_mRealPos.Reset();
        m_bRealPosSet = false;
        m_UseCamFacing = false;
        m_fCamHorizontalDelta = 0.0f;
        m_fCamVerticalDelta = 0.0f;
        m_fSpeed = 0.0f;
        m_iPlayerNum = 0;
        m_vGravity = ZVector3(0.0f, -3.0f, 0.0f);
        m_lHighestMovementType = 0;
        m_pActiveMovement = nullptr;
        m_pMovements = &m_Movements;
        std::memset(m_Movements, 0, sizeof(m_Movements));
        m_bGroundContact = false;
        m_lPushPopStateLockCount = 0;
        m_lControlsLockCount = 0;
        m_lCollisionLockCount = 0;
        m_bControlsEnabled = true;
        m_bCollisionEnabled = true;
        m_bDisplayCollisionsBounds = false;
        m_bT1Disabled = false;
        m_pRemLastAnim = nullptr;
        m_fRemLastAnimStartTime = 0.0f;
        m_vCenterSpeed.Reset();
        m_CurrentStatus = 0x100;
        Identity(m_mPrevContact);
        m_vPrevContact.Reset();
        m_vCenterSize = ZVector3(35.0f, 100.0f, 35.0f);
        m_rRemContactGeom = 0;
        Identity(m_mRemPush);
        m_vRemPush.Reset();
        m_fCenterHeight = 100.0f;
        m_bReady = false;
        m_rDragTarget = 0;
        m_pkBoid = nullptr;
        m_fBreathe_Interval = 0.0f;
        m_fBreathe_Intensity = 0.0f;
        m_fBreathe_WantedIntensity = 0.0f;
        m_bBreathe_Inhale = false;
        m_fPelvisBobPhase = 0.0f;
        m_fPelvisBobAmplitude = 0.0f;
        m_fStrideLength = 0.0f;
        m_fPelvisBob = 0.0f;
        m_bPushBox = false;
        m_fLastUpdateTime = 0.0f;
        m_fLastAnimPrc = 0.0f;
        m_iDisplayParentBox = 0;
        m_bControlGotDisabled = false;
        m_msgDragDeadBody = g_pEngineData->RegisterZMsg("DragdeadBody", 0, __FILE__, __LINE__);
        m_msgDestroyDrag = g_pEngineData->RegisterZMsg("MSG_DESTROYDRAG", 0, __FILE__, __LINE__);
        m_msgEnableControls = g_pEngineData->RegisterZMsg("msg_EnableControls", 0, __FILE__, __LINE__);
        m_msgDisableControls = g_pEngineData->RegisterZMsg("msg_DisableControls", 0, __FILE__, __LINE__);
        m_msgMoveModify = g_pEngineData->RegisterZMsg("MSG_MOVEMODIFY", 0, __FILE__, __LINE__);
        DragBody(nullptr);
    }

    void ZPlayer::PreLoad(ISerializerStream& stream)
    {
        if (!stream.IsSaving())
        {
            SetController(CONTROLLER_HUMAN);
            CreateMovements();
        }
    }

    bool ZPlayer::PostLoad(ISerializerStream& stream)
    {
        ZLNKOBJ::PostLoad(stream);
        if (g_pGameData)
            g_pGameData->SetPlayer(this, m_iPlayerNum);
        if (m_baseGeom)
        {
            m_baseGeom->SetControl(0, true);
            if (ZGROUP* pParent = m_baseGeom->ParentGroup())
                pParent->BaseGeom()->SetControl(0, true);
        }
        m_pRemLastAnim = nullptr;
        bool result = true;
        for (uint32_t i = 0; i < m_lHighestMovementType; ++i)
            if (m_Movements[i])
                result = m_Movements[i]->PostLoad(stream) && result;
        return result;
    }

    bool ZPlayer::PostProcess(uint32_t filter, uint32_t pass)
    {
        for (uint32_t i = 0; i < m_lHighestMovementType; ++i)
            if (m_Movements[i])
                m_Movements[i]->PostProcess(filter, pass);
        return true;
    }

    void ZPlayer::LoadSave(ISerializerStream& stream, bool bSaving)
    {
        ZLNKWHANDS::LoadSave(stream, bSaving);
        for (uint32_t i = 0; i < m_lHighestMovementType; ++i)
            if (m_Movements[i])
                m_Movements[i]->LoadSave(stream, bSaving);
    }

    void ZPlayer::LoadObject(IInputSerializerStream& stream)
    {
        if (stream.m_Content == ISerializerStream::CONTENT_SavedGame)
        {
            int32_t activeMovementType = 0;
            static_cast<ISerializerStream&>(stream).Exchange("ActiveMovementType", activeMovementType);
            for (uint32_t i = 0; i < m_lHighestMovementType; ++i)
                if (m_Movements[i])
                    m_Movements[i]->LoadObject(stream);
            SetActiveMovement(static_cast<uint32_t>(activeMovementType));
        }
        ZGEOM::LoadObject(stream);
    }

    void ZPlayer::SaveObject(IOutputSerializerStream& stream)
    {
        if (stream.m_Content == ISerializerStream::CONTENT_SavedGame)
        {
            int32_t activeMovementType = GetActiveMovementType();
            static_cast<ISerializerStream&>(stream).Exchange("ActiveMovementType", activeMovementType);
            for (uint32_t i = 0; i < m_lHighestMovementType; ++i)
                if (m_Movements[i])
                    m_Movements[i]->SaveObject(stream);
        }
        ZGEOM::SaveObject(stream);
    }

    const RTP::ZPropertyInfo& ZPlayer::GetProperties() const { return Info; }
    uint32_t ZPlayer::GetObjectId() const { return m_Id; }
    void ZPlayer::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = m_Mask; }
    ZGEOMCLASSINFO* ZPlayer::GetOldClassInfo() const { return m_OldClassInfo; }

    void ZPlayer::ClassInit()
    {
        ZLNKWHANDS::ClassInit();
        if (m_pBoneModify)
            m_pBoneModify->m_bIsPlayer = true;
        EnableClassCall(16);

        ZMat3x3 mat;
        ZVector3 pos;
        GetRootTM(mat, pos);
        m_bReady = true;
        m_Entity.m_Data = this;
        if (g_pEngineData->m_pEntityTracker)
            g_pEngineData->m_pEntityTracker->AddHero(&m_Entity, pos);
        MoveToMatPos(mat.data, pos.Get());
        UpdateAllDisplay();

        ZGEOM* pReceiverGeom = g_pEngineData->m_pRoot->FindGeom("ActionReceiverList", nullptr);
        ZLIST* pReceiverList = pReceiverGeom && pReceiverGeom->IsDerivedFrom<ZLIST>()
            ? static_cast<ZLIST*>(pReceiverGeom)
            : static_cast<ZLIST*>(g_pEngineData->m_pRoot->CreateGeom("ActionReceiverList", ZLIST::m_Id, true));
        if (pReceiverList)
            pReceiverList->AddGeom(this);

        m_pkBoid = ZUniMemory::New<ZHumanBoid>(1000, g_pEngineData->m_pPathfinder4Data, &m_Entity, this);
        m_pkBoid->m_eState = eHero;
        m_pkBoid->TeleportPosition(pos);
        ZVector3 rotation;
        m_pkBoid->SetTarget(pos, rotation, 0.0f, true);
        if (g_pGameData && g_pGameData->m_pkBoidSystem)
            g_pGameData->m_pkBoidSystem->AddBoid(m_pkBoid);
        m_pkBoid->m_eState = eInActive;
        m_pkBoid->m_Mask = 5;
        m_Entity.m_pBoid = m_pkBoid;

        m_mRealPos.Reset();
        m_bRealPosSet = false;
        m_fBreathe_Interval = 0.0f;
        m_bBreathe_Inhale = true;
        m_fBreathe_Intensity = 0.2f;
        m_fBreathe_WantedIntensity = 0.2f;
    }

    void ZPlayer::ClassInit2()
    {
        ZLNKWHANDS::ClassInit2();
        for (uint32_t i = 1; i <= m_lHighestMovementType; ++i)
            if (m_Movements[i])
                m_Movements[i]->ClassInit2();
    }

    void ZPlayer::ClassFrameUpdate()
    {
        if (m_pkBoid)
            m_pkBoid->m_eState = eHero;
        if (m_bT1Disabled)
        {
            ZIKLNKOBJ::ClassFrameUpdate();
            return;
        }
        if (!m_bReady)
            return;
        ZGROUP* pParentGroup = m_baseGeom ? m_baseGeom->ParentGroup() : nullptr;
        if (pParentGroup && (pParentGroup->BaseGeom()->m_lControl & 0x800u) != 0)
            return;

        ControlBody();
        UpdateAnimationsAndGroundLink(-1.0f);

        ZMat3x3 oldMat;
        ZVector3 oldPos;
        GetCenterMatPos(oldMat.data, oldPos.Get());
        if (!m_bCutSequence && m_bRealPosSet && m_pkBoid && m_pkBoid->m_Weight != 0.0f)
        {
            const float dx = oldPos.x - m_mRealPos.x;
            const float dz = oldPos.z - m_mRealPos.z;
            if (dx * dx + dz * dz < 10000.0f)
            {
                oldPos.x = m_mRealPos.x;
                oldPos.z = m_mRealPos.z;
            }
        }

        ZMat3x3 newMat;
        ZVector3 newPos;
        MovementControl(oldMat.data, oldPos.Get(), newMat.data, newPos.Get());
        CalcBonesFromMotion(oldMat.data, oldPos.Get(), newMat.data, newPos.Get());
        if (m_bControlGotDisabled)
        {
            newMat = oldMat;
            newPos = oldPos;
        }

        if (m_pkBoid)
        {
            ZVector3 boidPos = newPos;
            boidPos.y -= GetCenterHeight();
            const float dt = g_pSysInterface->DeltaFrameTime;
            if (dt != 0.0f)
            {
                m_pkBoid->SetSpeed((boidPos - m_pkBoid->m_kPosition).Length() / dt);
                m_pkBoid->m_kPosition = boidPos;
                m_pkBoid->m_Tracker = boidPos;
            }
        }
        m_mRealPos = newPos;
        m_bRealPosSet = true;
        if (m_pkBoid && m_pkBoid->m_Weight != 0.0f)
        {
            newPos.x += m_pkBoid->m_Displacement.x;
            newPos.z += m_pkBoid->m_Displacement.y;
        }

        const float dt = g_pSysInterface->DeltaFrameTime;
        if (dt > 0.0f)
        {
            const float dx = oldPos.x - newPos.x;
            const float dz = oldPos.z - newPos.z;
            const float speed = std::min(std::sqrt(dx * dx + dz * dz) / dt, 600.0f);
            m_fPelvisBob = kPlayerPelvisBob;
            m_fStrideLength = kPlayerStrideLength;
            if (m_fPelvisBob > 0.0f && m_fStrideLength > 0.0f)
            {
                m_fPelvisBobAmplitude = speed * (m_fPelvisBob * 0.1f) + m_fPelvisBobAmplitude * 0.9f;
                m_fPelvisBobPhase += (6.2831855f / (m_fPelvisBob * m_fStrideLength)) * dt * m_fPelvisBobAmplitude;
            }
            else
            {
                m_fPelvisBobAmplitude *= 0.9f;
            }
            ZASSERT(!(m_fPelvisBobAmplitude < 0.0f || m_fPelvisBobAmplitude >= 10.0f));
        }

        // PC 0x528FA0 rebuilds the horizontal basis with createmat. The opposite
        // cross-product sign mirrors the entire character, reversing triangle winding.
        ZVector3 forward(newMat.data[0], 0.0f, newMat.data[2]);
        vnorm(forward);
        createmat(newMat.data, forward.Get(), nullptr);
        SetGroupPos(newMat.data, newPos.Get());
        UpdateBreathing();
    }

    int32_t ZPlayer::ClassCommand(ZMSGID msg, void* pData)
    {
        if (!m_bReady)
            return ZLNKWHANDS::ClassCommand(msg, pData);

        const bool itemMessage = m_msgDropItem == msg || m_msgUseItem == msg
            || m_msgPickupItem == msg || m_msgReloadWeapon == msg;
        if (itemMessage)
            DragBody(nullptr);
        else if (msg == m_msgDragDeadBody)
            DragBody(ZGEOM::RefToPtr(static_cast<ZREF>(reinterpret_cast<uintptr_t>(pData))));
        else if (msg == m_msgDestroyDrag)
        {
            ZGEOM* pDragged = ZGEOM::RefToPtr(m_rDragTarget);
            DragBody(nullptr);
            if (pDragged)
                if (ZGROUP* pParent = pDragged->BaseGeom()->ParentGroup())
                    pParent->Delete();
        }
        else if (msg == m_msgEnableControls)
            EnableControls();
        else if (msg == m_msgDisableControls)
            DisableControls();
        else if (msg == m_msgMoveModify && pData && !IsDead())
        {
            ZMoveNotify* pNotify = static_cast<ZMoveNotify*>(pData);
            ZMat3x3 centerMat;
            ZVector3 centerPos;
            ZVector3 centerSize;
            GetCenterSphere(centerMat.data, centerPos.Get(), centerSize.Get());
            // PC 0x529AD0 tests the payload weight at +0x08; m_t at +0x78 is only
            // the destination for the accepted torso fraction.
            if (pNotify->m_fWeight <= 1.0f)
            {
                pNotify->m_t = CheckMoveObjectTorso(
                    pNotify->m_p1, pNotify->m_m1, pNotify->m_pBaseGeom ? pNotify->m_pBaseGeom->GetGeom() : nullptr,
                    pNotify->m_m0, pNotify->m_p0, pNotify->m_m1, pNotify->m_p1,
                    centerMat, centerPos);
                pNotify->m_bDeny = true;
                return 1;
            }

            ZGEOM* pNotifyGeom = pNotify->m_pBaseGeom ? pNotify->m_pBaseGeom->GetGeom() : nullptr;
            if (pNotifyGeom && GetContactGeom() == pNotifyGeom->GetRef())
                return 0;

            char collisionMemory[0x10000];
            ZCollisionBox* pBox = ZCollisionBase::s_pCollisionBase->LockCollisionBox(collisionMemory, sizeof(collisionMemory));
            PositionCollisionBox(pBox, nullptr, pNotify->m_p1, nullptr, nullptr);
            pBox->SetPushBox(pNotify->m_m1.data, pNotify->m_p1.Get(), pNotify->m_vSize.Get());
            const bool collides = pBox->CheckBoxCollision(pNotify->m_m1.data, pNotify->m_p1.Get(), pNotify->m_vSize.Get());
            if (collides)
            {
                ZVector3 displacement = pNotify->m_p1 - pNotify->m_p0;
                if (m_bCollisionEnabled && displacement.Length() * displacement.Length() > 0.00012207031f)
                {
                    ZVector3 local = displacement;
                    vmtmul(local.Get(), pNotify->m_m0.data);
                    int axis = std::fabs(local.x) < std::fabs(local.y) ? 1 : 0;
                    if (std::fabs(local.Get()[axis]) >= std::fabs(local.z))
                        axis = 2;
                    ZVector3 size = pNotify->m_vSize;
                    ZVector3 offset;
                    offset.Get()[axis] = local.Get()[axis] <= 0.0f ? -size.Get()[axis] : size.Get()[axis];
                    size.Get()[axis] = 20.0f;
                    vmmul(offset.Get(), pNotify->m_m0.data);
                    ZVector3 retryPos = pNotify->m_p0 + offset;
                    pBox->SetPushBox(pNotify->m_m0.data, retryPos.Get(), size.Get());
                    if (!pBox->CheckBoxCollision(pNotify->m_m0.data, retryPos.Get(), size.Get()))
                        OnMoveNotifyLargeObj(pNotify);
                }

                if ((pBox->m_vBoxPosition - pNotify->m_p1).Length() > 50.0f)
                {
                    SetContactGeom(pNotify->m_pBaseGeom && pNotify->m_pBaseGeom->GetGeom()
                        ? pNotify->m_pBaseGeom->GetGeom()->GetRef() : 0);
                    ZCollisionBase::s_pCollisionBase->UnlockCollisionBox(pBox);
                    return 0;
                }

                m_mPushBoxMatrixFrom = pNotify->m_m0;
                m_vPushBoxPositionFrom = pNotify->m_p0;
                m_mPushBoxMatrixTo = pNotify->m_m1;
                m_vPushBoxPositionTo = pNotify->m_p1;
                m_vPushBoxSize = pNotify->m_vSize;
                m_bPushBox = true;
            }
            ZCollisionBase::s_pCollisionBase->UnlockCollisionBox(pBox);
        }
        return ZLNKWHANDS::ClassCommand(msg, pData);
    }

    void ZPlayer::Invisible()
    {
        if (m_lPushPopStateLockCount++ != 0)
            return;
        DisableCollision();
        GetCenterMatPos(m_mRemPush.data, m_vRemPush.Get());
        m_rRemContactGeom = GetContactGeom();
        if (ZGEOM* pGeom = ZGEOM::RefToPtr(m_rRemContactGeom))
            pGeom->GetLocalMatPos(m_mRemPush, m_vRemPush);
        else
            m_rRemContactGeom = 0;
        ZIKLNKOBJ::Invisible();
        DisableControls();
    }

    void ZPlayer::PushState()
    {
        if (m_lPushPopStateLockCount <= 0 || --m_lPushPopStateLockCount != 0)
            return;
        ZIKLNKOBJ::PushState();
        EnableCollision();
        EnableControls();
        if (ZGEOM* pGeom = ZGEOM::RefToPtr(m_rRemContactGeom))
            pGeom->GetRootMatPos(m_mRemPush, m_vRemPush);
        MoveCenterToMatPos(m_mRemPush.data, m_vRemPush.Get());
    }

    void ZPlayer::CopyData(const ZGEOM* pSource)
    {
        ZLNKOBJ::CopyData(pSource);
        const ZPlayer* pPlayer = static_cast<const ZPlayer*>(pSource);
        m_iPlayerNum = pPlayer->m_iPlayerNum;
        if (m_baseGeom)
            m_baseGeom->SetControl(0, true);
        if (m_baseGeom)
            if (ZGROUP* pParent = m_baseGeom->ParentGroup())
                pParent->BaseGeom()->SetControl(0, true);
    }

    void ZPlayer::MoveToMatPos(const float* pMat, const float* pPos)
    {
        ZVector3 center(pPos);
        center.y += m_fCenterHeight;
        MoveCenterToMatPos(pMat, center.Get());
    }

    void ZPlayer::AnimEnd(Animation::ActiveAnimation* pAnim, int lControl)
    {
        ZIKLNKOBJ::AnimEnd(pAnim, lControl);
        if (pAnim && (static_cast<uint32_t>(pAnim->mode) & 0x08000000u) && m_pActiveMovement)
            m_pActiveMovement->AnimEnd(pAnim);
    }

    void ZPlayer::CalcAnimRemapNames()
    {
        ZLNKWHANDS::CalcAnimRemapNames();
        for (uint32_t i = m_lHighestMovementType; i > 0; --i)
            if (m_Movements[i])
                m_Movements[i]->GetAnims();
    }

    void ZPlayer::DisableControls()
    {
        if (m_lControlsLockCount == 0)
        {
            int32_t cuiRef = 0;
            g_pEngineData->GetSceneCom()->GetVal("CUI", &cuiRef);
            if (cuiRef)
                SendCommand(static_cast<ZREF>(cuiRef),
                    g_pEngineData->RegisterZMsg("MSG_CUILOCK", 0, __FILE__, __LINE__), nullptr);
        }
        ++m_lControlsLockCount;
        m_bControlsEnabled = false;
        m_CurrentStatus |= 0x200;
    }

    void ZPlayer::EnableControls()
    {
        if (m_lControlsLockCount <= 0)
            return;
        if (--m_lControlsLockCount != 0)
            return;
        m_bControlsEnabled = true;
        m_CurrentStatus &= ~0x200u;
        int32_t cuiRef = 0;
        g_pEngineData->GetSceneCom()->GetVal("CUI", &cuiRef);
        if (cuiRef)
            SendCommand(static_cast<ZREF>(cuiRef),
                g_pEngineData->RegisterZMsg("MSG_CUIUNLOCK", 0, __FILE__, __LINE__), nullptr);
    }

    void ZPlayer::GetRootCenter(ZMat3x3& mMat, ZVector3& vPos) const
    {
        const_cast<ZPlayer*>(this)->GetCenterMatPos(mMat.data, vPos.Get());
    }

    void ZPlayer::SetContactGeom(ZREF ref)
    {
        if (ZGEOM* pGeom = ZGEOM::RefToPtr(ref))
        {
            if (ZBaseGeom* pParent = pGeom->BaseGeom()->GetDynamicParent())
                if (ZGEOM* pParentGeom = pParent->GetGeom())
                    pParentGeom->GetRootTM(m_mPrevContact, m_vPrevContact);
        }
        ZCTRLIKLNKOBJ::SetContactGeom(ref);
    }

    bool ZPlayer::IsRunning() const { return (m_CurrentStatus & 2) != 0; }
    bool ZPlayer::IsSneaking() const { return (m_CurrentStatus & 0x400) != 0; }
    bool ZPlayer::IsDead() const { return (m_CurrentStatus & 0x00040000u) != 0; }

    void ZPlayer::SetDialog(bool bEnable)
    {
        if (!bEnable && GetDialog())
            StopAllAnims(false);
        ZLNKWHANDS::SetDialog(bEnable);
    }

    void ZPlayer::ForceLHandItem(ZItem* pItem, bool bBruteForce)
    {
        const ITEMHANDS current = GetLHandItemType();
        if (bBruteForce || current == IH_NONE)
        {
            AttachLHandItem(pItem ? pItem->GetRef() : 0);
            if (pItem)
                pItem->DisableParentBoundAdjust();
            return;
        }
        AddAction(current == IH_ONEHANDED ? 5 : 9, 0);
    }

    void ZPlayer::ForceRHandItem(ZItem* pItem, bool bBruteForce)
    {
        const ITEMHANDS current = GetRHandItemType();
        if (bBruteForce || current == IH_NONE)
        {
            AttachRHandItem(pItem ? pItem->GetRef() : 0);
            if (pItem)
                pItem->DisableParentBoundAdjust();
            return;
        }
        AddAction(current == IH_ONEHANDED ? 6 : 10, 0);
    }

    void ZPlayer::DisplayCollisionsBounds(bool bDisplay) { m_bDisplayCollisionsBounds = bDisplay; }
    void ZPlayer::DisableCollision() { ++m_lCollisionLockCount; m_bCollisionEnabled = false; }
    void ZPlayer::EnableCollision() { if (m_lCollisionLockCount > 0 && --m_lCollisionLockCount == 0) m_bCollisionEnabled = true; }
    void ZPlayer::DisableT1() { m_bT1Disabled = true; }
    void ZPlayer::EnableT1() { m_bT1Disabled = false; }

    void ZPlayer::DragBody(ZGEOM* pBody)
    {
        if ((m_CurrentStatus & 0x800) != 0)
        {
            m_CurrentStatus &= ~0x800u;
            if (ZGEOM* pOldBody = ZGEOM::RefToPtr(m_rDragTarget))
                pOldBody->SendCommand(g_pEngineData->RegisterZMsg("MSG_DRAGEND", 0, __FILE__, __LINE__), nullptr, this);
            m_rDragTarget = 0;
            if (pBody)
                DragBody(pBody);
            return;
        }

        m_rDragTarget = 0;
        if (!pBody || !pBody->IsDerivedFrom<ZActor>())
            return;
        RemoveCurrentLnkAction();
        m_CurrentStatus |= 0x800;
        pBody->SendCommand(g_pEngineData->RegisterZMsg("MSG_DRAGSTART", 0, __FILE__, __LINE__), reinterpret_cast<void*>(GetRef()), this);
        m_rDragTarget = pBody->GetRef();
    }

    void ZPlayer::GetCenterMatPos(float* pMat, float* pPos)
    {
        ZMat3x3 mat;
        ZVector3 pos;
        GetRootTM(mat, pos);
        pos.x += mat.data[3] * m_fCenterHeight;
        pos.y += mat.data[4] * m_fCenterHeight;
        pos.z += mat.data[5] * m_fCenterHeight;
        CopyMat(pMat, mat.data);
        CopyVec(pPos, pos.Get());
    }

    void ZPlayer::GetCenterSphere(float* pMat, float* pPos, float* pSize)
    {
        GetCenterMatPos(pMat, pPos);
        CopyVec(pSize, m_vCenterSize.Get());
    }

    bool ZPlayer::GetGroundContact() { return m_bGroundContact; }
    void ZPlayer::SetGroundContact(bool bGroundContact) { m_bGroundContact = bGroundContact; }
    ZGEOM* ZPlayer::GetSuit() { return nullptr; }

    void ZPlayer::MoveCenterToMatPos(const float* pMat, const float* pPos)
    {
        ZMat3x3 mat;
        ZVector3 pos(pPos);
        CopyMat(mat.data, pMat);
        if (!m_bCutSequence)
        {
            char collisionMemory[0x10000];
            ZCollisionBox* pBox = ZCollisionBase::s_pCollisionBase->LockCollisionBox(collisionMemory, sizeof(collisionMemory));
            ZMovementBase* pMovement = GetMovement(static_cast<ZHM3MOVEMENTS>(2));
            if (pMovement)
            {
                pMovement->m_pCollisionData = pBox;
                ZVector3 boxFrom = pos;
                ZVector3 boxTo = pos;
                boxFrom.y -= 10.0f;
                boxTo.y += 50.0f;
                PositionCollisionBox(pBox, nullptr, boxFrom, &boxTo, nullptr);
                pBox->GetStrips(32);
                SetContactGeom(0);
                ZMat3x3 newMat = mat;
                ZVector3 newPos = pos;
                ZVector3 speed;
                if (pMovement->CheckMovingSphereCollision(
                    &m_SphereImpact, mat.data, pos.Get(), newMat.data, newPos.Get(), speed.Get()))
                {
                    mat = newMat;
                    pos = newPos;
                    SetGroundContact(true);
                }
                else
                {
                    SetGroundContact(false);
                }
                pMovement->m_pCollisionData = nullptr;
            }
            m_vCenterSpeed.Reset();
            ZCollisionBase::s_pCollisionBase->UnlockCollisionBox(pBox);
        }
        CalcBonesFromMotion(mat.data, pos.Get(), mat.data, pos.Get());
        SetGroupPos(mat.data, pos.Get());
        UpdateTargets();
    }

    float ZPlayer::GetCenterHeight() { return m_fCenterHeight; }
    float* ZPlayer::CenterSpeed() { return m_vCenterSpeed.Get(); }
    bool ZPlayer::GodMode() { return g_iPlayerGodMode != 0; }
    void ZPlayer::SetGodMode(bool bGodMode) { g_iPlayerGodMode = bGodMode ? 1 : 0; }

    void ZPlayer::Die(const ZVector3&, const ZVector3&, float)
    {
        RemoveCurrentLnkAction();
        if (m_pActiveMovement)
            m_pActiveMovement->TerminateControl(true);
    }

    void ZPlayer::SetMoveSpeeds(const float* pSpeed) { CopyVec(m_vCenterSpeed.Get(), pSpeed); }
    void ZPlayer::GetMoveSpeeds(float* pSpeed) { CopyVec(pSpeed, m_vCenterSpeed.Get()); }
    float ZPlayer::GetActualSpeed() { return m_fSpeed; }
    bool ZPlayer::ControlsEnabled() { return m_bControlsEnabled; }
    int ZPlayer::GetStatus() { return static_cast<int>(m_CurrentStatus); }
    bool ZPlayer::IsWalking() { return (m_CurrentStatus & 1) != 0; }
    int ZPlayer::GetActiveMovementType() { return m_pActiveMovement ? static_cast<int>(m_pActiveMovement->m_lType) : 0; }
    ZMovementBase* ZPlayer::GetActiveMovement() { return m_pActiveMovement; }
    void ZPlayer::SetMovementStatePointer(ZMovementBase** ppMovements) { m_pMovements = reinterpret_cast<ZMovementBase* (*)[32]>(ppMovements); }
    void ZPlayer::SetActiveMovement(uint32_t lType) { m_pActiveMovement = GetMovement(static_cast<ZHM3MOVEMENTS>(lType)); }

    const char* ZPlayer::GetAnimNameFromCollision(ZIKLNKOBJ::SIKBoneCollision* pCollision, bool, int)
    {
        switch (pCollision->cBodyPart)
        {
        case 0: case 4: case 5: return pCollision->bFront ? "HitShoulderLeftFront" : "HitShoulderLeftBack";
        case 1: case 2: case 3: return pCollision->bFront ? "HitTorsoFront" : "HitTorsoBack";
        case 6: return "HitLegLeftFront";
        case 7: case 8: return pCollision->bFront ? "HitShoulderRightFront" : "HitShoulderRightBack";
        case 9: return "HitLegRightFront";
        default: return nullptr;
        }
    }

    void ZPlayer::ReloadRHandItem(ZItem*) { DragBody(nullptr); }
    void ZPlayer::ReloadLHandItem(ZItem*) { DragBody(nullptr); }
    float ZPlayer::GetLastAnimPrc() { return m_fLastAnimPrc; }

    bool ZPlayer::GetActiveAnimMovement(float* pMat, float* pPos)
    {
        if (!GroundAnimated())
            return false;
        CopyMat(pMat, m_Ground._Mat.data);
        CopyVec(pPos, m_Ground._Pos.Get());
        return true;
    }

    void ZPlayer::SetLastAnimPrc(float fPrc) { m_fLastAnimPrc = fPrc; }

    void ZPlayer::CallBackAimInPosition()
    {
        SetRHandItemState(ITEMSTATE::IS_ACTIVATE);
        ZItem* pRight = GetRHandItem();
        ZItem* pLeft = GetLHandItem();
        if (pRight && pLeft)
        {
            ZItemTemplate* pRightTemplate = pRight->GetItemTemplate();
            ZItemTemplate* pLeftTemplate = pLeft->GetItemTemplate();
            if (pRightTemplate && pLeftTemplate
                && pRightTemplate->GetItemHands() <= IH_ONEHANDED
                && pLeftTemplate->GetItemHands() <= IH_ONEHANDED)
                SetLHandItemState(ITEMSTATE::IS_ACTIVATE);
        }
        int32_t osdRef = 0;
        g_pEngineData->GetSceneCom()->GetVal("rOSD", &osdRef);
        if (osdRef)
            SendCommand(static_cast<ZREF>(osdRef),
                g_pEngineData->RegisterZMsg("MSG_UPDATEITEMINFO", 0, __FILE__, __LINE__), nullptr);
    }

    bool ZPlayer::HumanShieldLockSpineToHero() { return false; }
    void ZPlayer::UpdateBreathing() {}

    void ZPlayer::SetGroupPos(const float* pMat, const float* pPos)
    {
        ZVector3 centerPos(pPos);
        if (g_pEngineData->m_pEntityTracker)
            g_pEngineData->m_pEntityTracker->Move(m_Entity, centerPos);
        ZVector3 rootPos = centerPos;
        rootPos.x -= pMat[3] * m_fCenterHeight;
        rootPos.y -= pMat[4] * m_fCenterHeight;
        rootPos.z -= pMat[5] * m_fCenterHeight;
        if (ZGROUP* pParent = m_baseGeom ? m_baseGeom->ParentGroup() : nullptr)
            pParent->SetRootTM(*reinterpret_cast<const ZMat3x3*>(pMat), rootPos);
    }

    void ZPlayer::UpdateAllDisplay() {}

    void ZPlayer::SetActiveUpperBody(float fFrame)
    {
        if ((m_CurrentStatus & 3) == 0)
            fFrame = 0.0f;
        Animation::Header* headers[2] = {nullptr, nullptr};
        uint32_t mode = 0;
        float blend = 0.0f;
        GetCurrentUBAnim(headers, &mode, &blend);
        if (headers[0])
            SetBoneFrameBlend(headers[0], fFrame, headers[0]->m_BlendFrames * 0.04f, false, mode);
        if (headers[1])
            SetBoneFrameBlend(headers[1], 0.0f, 0.0f, false, mode);
    }

    void ZPlayer::GetCurrentUBAnim(Animation::Header** ppHeaders, uint32_t* pMode, float* pBlend)
    {
        (void)pBlend;
        ppHeaders[0] = GetCurrentUBAnim(pMode);
        ppHeaders[1] = nullptr;
    }

    Animation::Header* ZPlayer::GetCurrentUBAnim(uint32_t*)
    {
        return nullptr;
    }

    void ZPlayer::CalcBonesFromMotion(const float* pMat, const float* pPos, const float* pNewMat, const float* pNewPos)
    {
        if (!m_pActiveMovement)
        {
            UpdateTargets();
            return;
        }
        if (!GetGroundAnimation() || (GetBoneControl(0) & 0x20) != 0)
        {
            Animation::Header* pHeader = nullptr;
            int mode = 0;
            const float frame = m_pActiveMovement->GetActiveAnim(
                &pHeader, pMat, pPos, pNewMat, pNewPos, mode);
            if (frame < m_fLastAnimPrc && pHeader)
                SetBoneFrameBlend(pHeader, 0.0f, 0.0f, false,
                    (~(static_cast<uint32_t>(pHeader->m_Mask) >> 3)) & 1u);
            m_fLastAnimPrc = frame;

            if (!pHeader)
                pHeader = m_pRemLastAnim;
            if (pHeader && !IsDead())
            {
                if (pHeader != m_pRemLastAnim)
                    m_fRemLastAnimStartTime = m_pRemLastAnim
                        ? static_cast<float>(g_pSysInterface->FrameTime) : -1000.0f;
                m_pRemLastAnim = pHeader;
                SetBoneFrameBlend(pHeader, frame, m_pActiveMovement->BlendInSpeed(pHeader), false,
                    static_cast<uint32_t>(mode));
                if (!MovementDisablesUpperBody(m_pActiveMovement))
                    SetActiveUpperBody(frame);
            }
        }
        // PC 0x52846C calls slot 225 (+0x384), not UpdateTargets.
        UpdateCurrentLnkAction();
    }

    void ZPlayer::GetSpeedModifier(float* pModifier)
    {
        pModifier[0] = 1.0f;
        pModifier[1] = 1.0f;
        pModifier[2] = 1.0f;
    }

    void ZPlayer::OnCollision(const float*, const float*, ZMoveNotify*) {}
    bool ZPlayer::IsCollisionEnabled() { return m_bCollisionEnabled; }
    void ZPlayer::OnMoveNotifyLargeObj(ZMoveNotify*) {}

    void ZPlayer::MovementControl(float* pMat, float* pPos, float* pNewMat, float* pNewPos)
    {
        ZMovementBase* pMovement = m_pActiveMovement;
        if (!GetGroundAnimation() || (GetBoneControl(0) & 0x20) != 0)
        {
            for (uint32_t type = m_lHighestMovementType; type > 0; --type)
            {
                ZMovementBase* pCandidate = (*m_pMovements)[type];
                if (!pCandidate || !MovementWantsControl(pCandidate, pMat, pPos, m_vCenterSpeed.Get()))
                    continue;
                if (pCandidate != pMovement && pMovement && MovementTerminatesControl(pMovement, false))
                {
                    pMovement->RemoveControl();
                    SetActiveMovement(type);
                    pMovement = m_pActiveMovement;
                    pMovement->GotControl();
                }
                break;
            }
        }
        else
        {
            pMovement = GetMovement(static_cast<ZHM3MOVEMENTS>(1));
        }

        if (!pMovement)
        {
            CopyMat(pNewMat, pMat);
            CopyVec(pNewPos, pPos);
            return;
        }

        char collisionMemory[65600];
        ZCollisionBox* pBox = ZCollisionBase::s_pCollisionBase->LockCollisionBox(
            collisionMemory, sizeof(collisionMemory));
        pMovement->m_pCollisionData = pBox;

        ZMat3x3 currentMat;
        ZVector3 currentPos(pPos);
        CopyMat(currentMat.data, pMat);
        ZGEOM* pContactGeom = ZGEOM::RefToPtr(GetContactGeom());
        if (pContactGeom)
        {
            if (ZBaseGeom* pDynamicParent = pContactGeom->BaseGeom()->GetDynamicParent())
            {
                ZMat3x3 parentMat;
                ZVector3 parentPos;
                pDynamicParent->GetRootTM(parentMat, parentPos);
                currentPos -= m_vPrevContact;
                vmtmul(currentPos.Get(), m_mPrevContact.data);
                ZMat3x3 localMat;
                mmtmul(localMat, currentMat, m_mPrevContact);
                vmmul(currentPos.Get(), parentMat.data);
                currentPos += parentPos;
                mmmul(currentMat.data, localMat.data, parentMat.data);
            }
        }

        const float totalTime = g_pSysInterface->DeltaFrameTime;
        const float frameStep = g_pSysInterface->DeltaFrameTime;
        float elapsed = 0.0f;
        ZVector3 speed = m_vCenterSpeed;
        while (elapsed < totalTime || (totalTime == 0.0f && elapsed == 0.0f))
        {
            const float step = totalTime > 0.0f ? std::min(totalTime - elapsed, frameStep) : 0.0f;
            elapsed += step;
            PositionCollisionBox(pBox, nullptr, currentPos, nullptr, nullptr);
            if (m_bPushBox)
            {
                const float t = totalTime > 0.0f ? elapsed / totalTime : 1.0f;
                ZMat3x3 pushMat;
                ZVector3 pushPos = m_vPushBoxPositionFrom
                    + (m_vPushBoxPositionTo - m_vPushBoxPositionFrom) * t;
                InterpolateMatrix(pushMat, m_mPushBoxMatrixFrom, m_mPushBoxMatrixTo, t);
                pBox->SetPushBox(pushMat.data, pushPos.Get(), m_vPushBoxSize.Get());
            }
            if (m_bCollisionEnabled)
                pBox->GetStrips(32);
            pBox->OverrideFrameTime(g_pSysInterface->FrameTime, step);
            pMovement->m_fFrameTime = totalTime;
            pMovement->m_fDeltaFrameTime = step;
            pMovement->Move(currentMat.data, currentPos.Get(), pNewMat, pNewPos, speed.Get());
            CopyMat(currentMat.data, pNewMat);
            currentPos = ZVector3(pNewPos);
            if (totalTime == 0.0f)
                break;
        }

        m_vCenterSpeed = speed;
        CopyMat(pNewMat, currentMat.data);
        CopyVec(pNewPos, currentPos.Get());
        if (totalTime > 0.0f)
        {
            const float delta[3] = {pNewPos[0] - pPos[0], pNewPos[1] - pPos[1], pNewPos[2] - pPos[2]};
            m_fSpeed = Length3(delta) / totalTime;
        }

        ZBaseGeom* pLastContact = pContactGeom ? pContactGeom->BaseGeom() : nullptr;
        if (ZBaseGeom* pContact = pBox->GetDynamicContactGeom(&m_SphereImpact, pLastContact))
        {
            ZBaseGeom* pDynamicParent = pContact->GetDynamicParent();
            if (!pDynamicParent || pDynamicParent == (pLastContact ? pLastContact->GetDynamicParent() : nullptr)
                || !pDynamicParent->GetGeom() || !pDynamicParent->GetGeom()->IsDerivedFrom<ZSTDOBJ>())
                SetContactGeom(pContact->GetGeom() ? pContact->GetGeom()->GetRef() : 0);
        }

        m_CurrentStatus &= 0x8FFFFFFFu;
        if (pContactGeom && (pContactGeom->BaseGeom()->m_lControl & 0x100u) != 0)
        {
            m_CurrentStatus |= 0x40000000u;
            const float tolerance = totalTime * 10.0f;
            if (pPos[1] + tolerance < pNewPos[1])
                m_CurrentStatus |= 0x10000000u;
            if (pNewPos[1] + tolerance < pPos[1])
                m_CurrentStatus |= 0x20000000u;
        }

        pMovement->m_pCollisionData = nullptr;
        ZCollisionBase::s_pCollisionBase->UnlockCollisionBox(pBox);
        pMovement->FrameUpdate();
    }

    uint32_t ZPlayer::GetNearestEnemy(const float* pCenter, const float* pSize)
    {
        ZMat3x3 queryMat;
        ZVector3 queryPos;
        GetRootCenter(queryMat, queryPos);
        ZVector3 queryCenter;
        vmmul(queryCenter.Get(), pCenter, queryMat.data);
        queryCenter += queryPos;

        ZBaseGeom* groups[ZCollisionBase::MAX_GEOMS_NR];
        const uint32_t groupCount = ZCollisionBase::s_pCollisionBase->GetGeomsInBox(
            groups, groups + ZCollisionBase::MAX_GEOMS_NR, GT_Groups,
            queryMat.data, queryCenter.Get(), pSize, 2, false, true, true);

        uint32_t nearestRef = 0;
        float nearestDistance = 9.9999997e37f;
        for (uint32_t groupIndex = 0; groupIndex < groupCount; ++groupIndex)
        {
            ZGEOM* pGroupGeom = groups[groupIndex] ? groups[groupIndex]->GetGeom() : nullptr;
            if (!pGroupGeom || !pGroupGeom->IsDerivedFrom<ZGROUP>())
                continue;
            for (ZBaseGeom* pChild = static_cast<ZGROUP*>(pGroupGeom)->m_pGroupFirst;
                pChild; pChild = pChild->Next())
            {
                ZGEOM* pGeom = pChild->GetGeom();
                const char* pName = pChild->Name();
                if (!pGeom || (pName && std::strcmp(pName, "ground") == 0)
                    || !pGeom->IsDerivedFrom<ZActor>())
                    continue;
                ZActor* pActor = static_cast<ZActor*>(pGeom);
                if (pActor->GetActorState() == ZActor::ACTORSTATE_DEAD || !IsValidEnemy(pActor))
                    continue;

                ZVector3 actorPos;
                pActor->GetCen(actorPos);
                actorPos.y += 25.0f;
                pActor->GetRootPoint(actorPos);
                ZVector3 local = actorPos - queryCenter;
                vmtmul(local.Get(), queryMat.data);
                if (std::fabs(local.x) > pSize[0] || std::fabs(local.y) > pSize[1]
                    || std::fabs(local.z) > pSize[2])
                    continue;

                ZMat3x3 boneMat;
                ZVector3 playerEye;
                ZVector3 actorEye;
                GetBoneMatPos(&boneMat, &playerEye, 7);
                GetRootPoint(playerEye);
                pActor->GetBoneMatPos(&boneMat, &actorEye, 7);
                pActor->GetRootPoint(actorEye);
                playerEye.y += 20.0f;
                actorEye.y += 20.0f;
                COLI line;
                line.lp = playerEye;
                line.ln = actorEye - playerEye;
                line.m_bBothSides = true;
                if (g_pEngineData->m_pRoot->ChkLineColi(
                    &line, GT_StdObjs, 34, -1, true, false))
                    continue;

                const float distance = (actorPos - queryCenter).Length();
                if (distance < nearestDistance)
                {
                    nearestDistance = distance;
                    nearestRef = pActor->GetRef();
                }
            }
        }
        return nearestRef;
    }

    bool ZPlayer::IsValidEnemy(ZGEOM*) { return true; }

    void ZPlayer::RegisterMovement(ZMovementBase* pMovement)
    {
        if (!pMovement || pMovement->m_lType >= 32)
            return;
        m_Movements[pMovement->m_lType] = pMovement;
        if (m_lHighestMovementType < pMovement->m_lType)
            m_lHighestMovementType = pMovement->m_lType;
    }

    void ZPlayer::CreateMovements()
    {
        for (uint32_t i = 0; i < 32; ++i)
        {
            if (!m_Movements[i])
                continue;
            switch (m_Movements[i]->m_lType)
            {
            case 1: ZUniMemory::Delete(static_cast<ZMovementAnimation*>(m_Movements[i])); break;
            case 2: ZUniMemory::Delete(static_cast<ZMovementStand*>(m_Movements[i])); break;
            case 3: ZUniMemory::Delete(static_cast<ZMovementBaseMove*>(m_Movements[i])); break;
            case 5: ZUniMemory::Delete(static_cast<ZMovementGuide*>(m_Movements[i])); break;
            default: ZUniMemory::Delete(m_Movements[i]); break;
            }
        }
        std::memset(m_Movements, 0, sizeof(m_Movements));
        m_lHighestMovementType = 0;
        RegisterMovement(CreateMovementAnimation());
        RegisterMovement(CreateMovementBaseMove());
        RegisterMovement(CreateMovementStand());
        RegisterMovement(CreateMovementGuide());
        SetActiveMovement(2);
    }

    ZMovementBase* ZPlayer::CreateMovementBaseMove() { return ZUniMemory::New<ZMovementBaseMove>(this, 3); }
    ZMovementBase* ZPlayer::CreateMovementStand() { return ZUniMemory::New<ZMovementStand>(this, 2); }
    ZMovementBase* ZPlayer::CreateMovementGuide() { return ZUniMemory::New<ZMovementGuide>(this, 5); }
    ZMovementBase* ZPlayer::CreateMovementAnimation() { return ZUniMemory::New<ZMovementAnimation>(this, 1); }
    ZMovementBase* ZPlayer::GetMovement(ZHM3MOVEMENTS eType) { return (*m_pMovements)[static_cast<uint32_t>(eType)]; }
    void ZPlayer::GetCameraOrientation(float*, float*) {}
    ZCAMERA* ZPlayer::GetCamera()
    {
        if (!g_pSysInterface || !g_pSysInterface->WindowFirst)
            return nullptr;
        return reinterpret_cast<ZCAMERA*>(ZGEOM::RefToPtr(g_pSysInterface->WindowFirst->GetCamera(0)));
    }

    void ZPlayer::PositionCollisionBox(ZCollisionBox* pBox, ZBaseGeom* pBaseGeom,
        const ZVector3& vFrom, const ZVector3* pTo, const ZVector3* pOffset) const
    {
        ZVector3 center = pTo ? (vFrom + *pTo) * 0.5f : vFrom;
        ZVector3 size = pTo ? (*pTo - vFrom) * 0.5f : ZVector3();
        size.x = std::fabs(size.x);
        size.y = std::fabs(size.y);
        size.z = std::fabs(size.z);
        size += pOffset ? *pOffset : m_vCenterSize;
        size.x += 25.0f;
        size.y += 50.0f;
        size.z += 25.0f;
        if (m_bPushBox)
        {
            size.x += 50.0f;
            size.z += 50.0f;
        }
        ZMat3x3 mat;
        Identity(mat);
        if (pBaseGeom)
        {
            ZVector3 rootPos;
            pBaseGeom->GetRootTM(mat, rootPos);
            ZVector3 transformedSize(
                std::fabs(mat.data[0]) * size.x + std::fabs(mat.data[1]) * size.y + std::fabs(mat.data[2]) * size.z,
                std::fabs(mat.data[3]) * size.x + std::fabs(mat.data[4]) * size.y + std::fabs(mat.data[5]) * size.z,
                std::fabs(mat.data[6]) * size.x + std::fabs(mat.data[7]) * size.y + std::fabs(mat.data[8]) * size.z);
            size = transformedSize;
        }
        pBox->SetBox(mat.data, center.Get(), size.Get());
    }

    float ZPlayer::CheckMoveObjectTorso(ZVector3& vResultPos, ZMat3x3& mResult,
        ZGEOM* pGeom, const ZMat3x3& mFrom, const ZVector3& vFrom,
        const ZMat3x3& mTo, const ZVector3& vTo,
        const ZMat3x3& mGeom, const ZVector3& vGeomPos)
    {
        float minDot = 1.0f;
        for (int row = 0; row < 3; ++row)
        {
            const float dot = mFrom.data[row * 3] * mTo.data[row * 3]
                + mFrom.data[row * 3 + 1] * mTo.data[row * 3 + 1]
                + mFrom.data[row * 3 + 2] * mTo.data[row * 3 + 2];
            minDot = std::min(minDot, dot);
        }
        const float angular = 1.0f - (minDot + 1.0f) * 0.5f;
        const float angularStep = angular != 0.0f
            ? (1.0f - (std::cos(0.01745329238474369f) + 1.0f) * 0.5f) / angular : 1.0f;
        const float distance = (vTo - vFrom).Length();
        const float linearStep = distance != 0.0f ? 0.5f / distance : 1.0f;
        const float step = std::max(0.0001f, std::min(0.5f, std::min(linearStep, angularStep)));

        vResultPos = vFrom;
        mResult = mFrom;
        if (!pGeom || pGeom->IsDerivedFrom<ZGROUP>() || !pGeom->IsDerivedFrom<ZSTDOBJ>())
            return 0.0f;

        ZMat3x3 torsoMat = mGeom;
        ZVector3 torsoPos = vGeomPos;
        pGeom->BaseGeom()->GetLocalMatPos(torsoMat, torsoPos);
        float accepted = 0.0f;
        float increment = 1.0f;
        while (increment > step && accepted != 1.0f)
        {
            const float probe = std::min(1.0f, accepted + increment);
            ZMat3x3 candidateMat;
            InterpolateMatrix(candidateMat, mFrom, mTo, probe);
            ZVector3 candidatePos = vFrom + (vTo - vFrom) * probe;
            ZVector3 spherePos = torsoPos - candidatePos;
            vmtmul(spherePos.Get(), candidateMat.data);
            ZMat3x3 sphereMat;
            mmtmul(sphereMat, torsoMat, candidateMat);
            const bool collision = ZCollisionBase::s_pCollisionBase->CheckSphereCollision(
                pGeom->BaseGeom()->m_lPrim, 32, spherePos.Get(), sphereMat.data, m_vCenterSize.Get());
            if (!collision)
            {
                accepted = probe;
                vResultPos = candidatePos;
                mResult = candidateMat;
            }
            increment *= 0.5f;
        }
        return accepted;
    }

    void ZPlayer::SetMovePoolWeight(float fWeight)
    {
        if (m_pkBoid)
            m_pkBoid->m_Weight = fWeight;
    }

    float ZPlayer::GetMovePoolWeight() const
    {
        return m_pkBoid ? m_pkBoid->m_Weight : 0.0f;
    }
}
