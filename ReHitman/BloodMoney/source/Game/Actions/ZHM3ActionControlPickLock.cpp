#include <BloodMoney/Game/Actions/ZHM3ActionControlRuntimeActions.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3MovementStates.h>
#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <BloodMoney/Game/Items/ZHM3ItemBomb.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItemWatch.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        Glacier::ZMSGID Message(const char* name)
        { return Glacier::g_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__); }
        // PC 0x5FB720, reached when reattaching the temporarily detached suitcase/crate.
        void NotifyRestoredItem(ZHitman3& hitman, Glacier::ZItem* item)
        {
            if (item)
            {
                if (item->IsDerivedFrom<ZHM3ItemWeapon>())
                {
                    if (static_cast<ZHM3ItemWeapon*>(item)->GetHM3ItemType() == EHM3ItemType::eHM3RemoteBomb)
                    {
                        auto* bomb = static_cast<ZHM3ItemBomb*>(item);
                        for (uint32_t i = 0; i < hitman.m_PlantedBombs.Count(); ++i)
                            if (*hitman.m_PlantedBombs.Get(i) == bomb) { hitman.m_PlantedBombs.Remove(i); break; }
                        if (bomb->m_pPlaceBombActionGeom)
                        { bomb->m_pPlaceBombActionGeom->SendCommand(Message("ShowPlaceBombAction"), nullptr, nullptr);
                          bomb->m_pPlaceBombActionGeom = nullptr; }
                        bomb->SendCommand(Message("RemoveTriggerLine"), nullptr, nullptr);
                    }
                }
                else if (hitman.IsItemSuitcase(item, false)) hitman.SendObjectVisibleUpdate();
            }
            auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
            if (game->m_LevelControl) game->m_LevelControl->OnHitmanPickupItem(item);
            if (auto* watch = static_cast<Glacier::ZItemWatch*>(item->FindEvent("ItemWatch"))) watch->OnPickup();
            hitman.m_bRequestZoneValidate = true;
        }
        void StartSound(ZHitman3& hitman, Glacier::Animation::Header* animation)
        { hitman.StartAnimSound(animation->m_SoundIndex, !(animation->m_Mask & 8), nullptr, 0.0f, false, 0); }
    }
    // PC 0x606A50, vtable 0x79183C.
    ZHitmanActionPickLock::ZHitmanActionPickLock(ZHitman3* hitman)
        : ZHitmanAction(0x10000005u), m_pActionHitman(hitman), m_pRestoreItem(nullptr), m_StartTime{}
    { m_msgPickRequest = Message("MSG_PICKLOCKREQUEST"); m_msgDoorInfo = Message("RequestDoorInfo"); }
    const char* ZHitmanActionPickLock::Name() const { return "ZHitmanActionPickLock"; }
    bool ZHitmanActionPickLock::AdvanceLock()
    {
        SDoorPickLockRequest request;
        request.rPicker = m_pActionHitman->GetRef(); request.bAdvance = true; request.bUnlocked = false;
        m_pActionHitman->SendCommand(m_pDoor, m_msgPickRequest, &request); return request.bUnlocked;
    }
    // PC 0x606BA0; raw instructions disambiguate the reused stack vectors.
    void ZHitmanActionPickLock::CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position)
    {
        Glacier::ZMat3x3 doorMatrix; Glacier::ZVector3 doorPosition, center, size;
        m_pDoor->GetRootTM(doorMatrix, doorPosition); m_pDoor->GetCen(center); m_pDoor->GetSize(size);
        const bool thinZ = size.z < size.x;
        Glacier::ZVector3 keyhole;
        m_pActionHitman->SendCommand(m_pDoor, m_pActionHitman->m_msgRequestKeyholePos, &keyhole);
        if (m_pDoor->FindEvent("SingleDoor"))
        {
            auto point = keyhole; m_pDoor->GetRootPoint(point);
            Glacier::ZVector3 origin{}, hitman{}; m_pDoor->GetRootPoint(origin); m_pActionHitman->GetRootPoint(hitman);
            auto toOrigin = origin - hitman; auto toPoint = point - hitman;
            toOrigin.y = 0.0f; toPoint.y = 0.0f; Glacier::vnorm(toOrigin); Glacier::vnorm(toPoint);
            Glacier::ZVector3 cross; Glacier::vcross(cross, toOrigin, toPoint);
            if (cross.y < 0.0f)
            {
                if (std::fabs(keyhole.x) > std::fabs(keyhole.z)) keyhole.x += keyhole.x < 0.0f ? 5.0f : -5.0f;
                else keyhole.z += keyhole.z < 0.0f ? 5.0f : -5.0f;
            }
        }
        Glacier::ZVector3 hitman{}; m_pActionHitman->GetRootPoint(hitman);
        auto offset = hitman; m_pDoor->GetLocalPoint(offset);
        if (thinZ) offset.x = 0.0f; else offset.z = 0.0f;
        offset.y = 0.0f; Glacier::vsetlen(offset, 76.0f); m_pDoor->GetRootVect(offset);
        m_pDoor->GetRootPoint(keyhole);
        Glacier::COLI collision; collision.lp = keyhole + offset;
        collision.ln = Glacier::ZVector3(0.0f, -250.0f, 0.0f); collision.m_bBothSides = false;
        if (Glacier::g_pEngineData->m_pRoot->ChkLineColi(&collision, Glacier::GT_StdObjs, 32, -1, true, false)) position = collision.cp;
        else position = size + collision.lp; // PC reads the original GetSize stack vector on this branch.
        keyhole.y = 0.0f; Glacier::createmat(matrix, keyhole, nullptr);
    }
    bool ZHitmanActionPickLock::Execute()
    {
        Glacier::ZMat3x3 matrix; Glacier::ZVector3 position; CalculateDestination(matrix, position);
        m_pActionHitman->m_Actions.m_bLockPicking = true;
        m_pStart = m_pActionHitman->IsCarryingSuitcase(false) || m_pActionHitman->IsCarryingCrate()
            ? m_pActionHitman->m_pAnimPickLockStartSuitcase : m_pActionHitman->m_pAnimPickLockStart;
        m_pActionHitman->m_pMovementGuideToMatPos->GuideToMatPos(matrix, position, m_pStart, 0.0f);
        m_pActionHitman->m_pMovementGuideToMatPos->m_bUseSphereColi = true;
        m_nState = 0; m_pActionHitman->OnFirstPersonModeForceThirdPersonModeEnter(); m_bPositionReached = false;
        return true;
    }
    bool ZHitmanActionPickLock::Update()
    {
        SDoorInfoRequest info;
        m_pActionHitman->SendCommand(m_pDoor, m_msgDoorInfo, &info);
        if (info.eDoorState != EDoorState::Closed)
        {
            m_pActionHitman->m_Actions.m_bLockPicking = false;
            if (m_nState != 2)
            { m_pCurrent = m_pEnd; m_nState = 2; m_StartTime = Glacier::g_pSysInterface->FrameTime;
              StartSound(*m_pActionHitman, m_pCurrent); return true; }
        }
        auto* guide = m_pActionHitman->m_pMovementGuideToMatPos;
        if (guide->m_bPosReached && !m_bPositionReached)
        { guide->m_bPosReached = false; m_bPositionReached = true; }
        if (m_nState == 0)
        {
            if (!m_bPositionReached) return true;
            m_nState = 1; m_pCurrent = m_pLoop; m_StartTime = Glacier::g_pSysInterface->FrameTime;
            m_pActionHitman->SendCommand(m_pDoor, Message("MSG_PICKLOCKSTART"), nullptr); StartSound(*m_pActionHitman, m_pCurrent);
            if (m_pActionHitman->IsCarryingSuitcase(false) || m_pActionHitman->IsCarryingCrate())
            { m_pRestoreItem = m_pActionHitman->GetLHandItem(); m_pActionHitman->DetachItemFromLeftHand(m_pRestoreItem); }
        }
        const double elapsed = static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs - m_StartTime.secs) * 0.0009765625;
        float phase = static_cast<float>(elapsed / (static_cast<double>(static_cast<uint32_t>(m_pCurrent->m_Frames - 1)) * 0.039999999));
        if (m_pCurrent == m_pEnd)
        {
            if (m_pRestoreItem && phase >= 0.5f)
            { m_pActionHitman->AttachItemToLeftHand(m_pRestoreItem); NotifyRestoredItem(*m_pActionHitman, m_pRestoreItem); m_pRestoreItem = nullptr; }
            if (phase >= 1.0f) return false;
        }
        else if (static_cast<int>(static_cast<uint64_t>(elapsed)) % 2)
        {
            const bool unlocked = AdvanceLock();
            if (unlocked || phase >= 1.0f)
            {
                phase = 0.0f; m_StartTime = Glacier::g_pSysInterface->FrameTime;
                if (unlocked)
                {
                    m_pCurrent = m_pEnd; m_nState = 2; m_StartTime = Glacier::g_pSysInterface->FrameTime;
                    StartSound(*m_pActionHitman, m_pCurrent);
                    if (auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl) level->OnPickLockOpenDoor(m_pDoor);
                }
                else StartSound(*m_pActionHitman, m_pCurrent);
            }
        }
        if (m_pActionHitman->m_CurrentStatus & 0x1E07Fu)
        {
            m_pActionHitman->SendCommand(m_pDoor, Message("MSG_PICKLOCKPROGESSRESET"), nullptr);
            m_pActionHitman->StopAnimSound(!(m_pCurrent->m_Mask & 8), 0, false); return false;
        }
        m_pActionHitman->SetBoneFrameBlend(m_pCurrent, phase, 0.0f, false, 0); return true;
    }
    void ZHitmanActionPickLock::Terminate()
    {
        if (m_pRestoreItem)
        { m_pActionHitman->AttachItemToLeftHand(m_pRestoreItem); NotifyRestoredItem(*m_pActionHitman, m_pRestoreItem); }
        // PC 0x5ED990.
        if (m_pActionHitman->GetLHandWeapon() && m_pActionHitman->bSwapBack)
        { ZASSERT(m_pActionHitman->m_pActionDispatcher); if (!m_pActionHitman->CheckActionQueueForId(11)) m_pActionHitman->AddAction(11, 0); }
        m_pActionHitman->bSwapBack = false; m_pActionHitman->m_pPickLockDoor = nullptr;
        m_pActionHitman->m_Actions.m_bLockPicking = false;
        m_pActionHitman->OnFirstPersonModeForceThirdPersonModeLeave();
    }
}
