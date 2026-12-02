#include <BloodMoney/Game/OnLevel/ZInterestPoint.h>
#include <BloodMoney/Game/ZClothTracker.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniAssert.h>
#include <cstring>

namespace Hitman
{
    namespace
    {
        uint32_t s_nextFrameOffset = 0; // PC 0x9AF1B8, incremented by Init, not per scene.
        Glacier::ZMessageResolver ActivateMessage("Activate"); // PC 0x743F90
        Glacier::ZMessageResolver DeactivateMessage("DeactivateInterestPoint"); // PC 0x743F70
    }

    // PC factory 0x5C95F0 also constructs the embedded PF4 location.
    ZInterestPoint::ZInterestPoint() : m_fRadius(0.0f), m_fProbability(0.0f) {}
    ZInterestPoint::~ZInterestPoint() = default;

    // PC 0x5C91C0 is shared with ZSecurityZone: only the primary vptr is copied.
    void ZInterestPoint::CopyData(const Glacier::ZEventBase* source)
    {
        std::memcpy(static_cast<void*>(this), static_cast<const void*>(source), sizeof(void*));
    }

    // PC 0x5C9690, reached through the Init thunk at 0x5C9710.
    void ZInterestPoint::Init()
    {
        ZASSERT(m_pBaseGeom);
        m_bOwnerIsActor = m_pBaseGeom->IsDerivedFrom<Glacier::ZActor>();
        ZASSERT(m_pBaseGeom);
        if (m_pBaseGeom->IsDerivedFrom<Glacier::ZGEOM>())
        {
            ZASSERT(m_pBaseGeom);
            m_rSource = m_pBaseGeom->GetRef();
        }
        else
        {
            m_rSource = 0;
        }
        UpdateLocation();
        m_lFrameOffset = s_nextFrameOffset++;
    }

    // PC 0x5C9220: actor owners reuse their PF location, without refreshing
    // m_vPosition. Static owners update the cached world position and map it.
    void ZInterestPoint::UpdateLocation()
    {
        ZASSERT(Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data);
        ZASSERT(m_pBaseGeom);
        if (m_bOwnerIsActor)
        {
            m_Location = static_cast<Glacier::ZActor*>(m_pBaseGeom)->m_Entity.m_Location;
        }
        else
        {
            m_pBaseGeom->GetWorldPosition(m_vPosition);
            Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data->MapLocation(m_vPosition, m_Location);
        }
    }

    // PC 0x5C95A0: these commands change activation state, not scheduling flags.
    int ZInterestPoint::Command(Glacier::ZMSGID command, Glacier::ZDATA)
    {
        if (ActivateMessage == command)
            m_eActivationState = eStartActivated::True;
        else if (DeactivateMessage == command)
            m_eActivationState = eStartActivated::False;
        return 0;
    }

    // PC 0x5C92A0.
    void ZInterestPoint::FrameUpdate()
    {
        if (static_cast<int>(m_eActivationState) == 0)
            return;

        if ((m_lFrameOffset + Glacier::g_pSysInterface->m_lFrameCount) % m_lUpdateInterval == 0)
        {
            ZASSERT(m_pBaseGeom);
            Glacier::ZVector3 position;
            m_pBaseGeom->GetWorldPosition(position);
            if (Glacier::vdist(position, m_vPosition) > 30.0f)
                UpdateLocation();
        }
        // Native probability sampling happens even on frames without a query.
        if (m_fProbability < 1.0f
            && Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) > m_fProbability)
        {
            return;
        }
        if ((m_lFrameOffset + Glacier::g_pSysInterface->m_lFrameCount) % m_lUpdateInterval != 0)
            return;

        auto* tracker = Glacier::g_pSysInterface->m_pEngineData->m_pEntityTracker;
        const int actorType = tracker->m_ActorTypeId;
        Glacier::PF4::ZInterface::ZResult results[16];
        const auto count = static_cast<uint32_t>(
            tracker->GetClosest(m_Location, results, 16, m_fRadius, actorType));
        for (uint32_t i = 0; i < count; ++i)
        {
            auto* node = results[i].pNode;
            if (node->m_Type != actorType || !(results[i].fDistance < m_fRadius))
                continue;

            const auto position = m_vPosition;
            const auto interest = static_cast<uint32_t>(m_eInterestType);
            if (interest > 3)
                continue;
            auto* actor = node->GetOwner<ZHM3Actor>();
            const int need = static_cast<int>(interest) + 1;
            if (actor->GetNeedValue(need) > 90.0f)
            {
                // PC helper 0x5C9150 builds the same synchronous ten-dword
                // perception packet already used by cloth/frisk events.
                const int event = interest == 3 ? 39 : 40 + static_cast<int>(interest);
                SClothPerception perception{
                    event, results[i].fDistance, position, m_rSource,
                    static_cast<int>(m_eInterestLevel), 0,
                    static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs) / 1024.0), 0};
                actor->SendCommand(0x91F, &perception, nullptr);
                actor->SetNeedValue(need, 0.0f);
            }
        }
    }
}
