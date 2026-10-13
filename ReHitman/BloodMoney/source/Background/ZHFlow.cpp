#include <BloodMoney/Background/ZHFlow.h>
#include <Glacier/System/ZSysInterface.h>

#include <cmath>
#include <cstdio>

namespace Hitman
{
    // PC 0x7113D0: the base state permits departure; the dead state overrides it.
    bool ZHFlow::ZStateBase::AcceptStateLeave(ZFlowInstance*, State) const
    {
        return true;
    }

    // PC 0x5ACB70, also identified by PS2 ZStateBase::StateEnter (0x49A094).
    void ZHFlow::ZStateBase::StateEnter(const ZHFlow*, ZFlowInstance* pInstance)
    {
        pInstance->m_iScheduleInterval = static_cast<uint8_t>(Glacier::g_pSysInterface->FRand(
            const_cast<char*>(__FILE__), __LINE__) * 4.0 + 1.0);
    }

    // PC 0x6F7540 is the actual empty base-state leave callback.
    void ZHFlow::ZStateBase::StateLeave(const ZHFlow*, ZFlowInstance*)
    {
    }

    // PC 0x5ACA80. The PC body reads the resource dimensions directly.
    void ZHFlow::RootToMap(Glacier::ZVector3& result, const float* pRootPosition,
        int32_t, int32_t) const
    {
        const float inverseX = static_cast<float>(1.0 / (m_fMapScaleX * 100.0));
        const float inverseY = static_cast<float>(1.0 / (m_fMapScaleY * 100.0));
        result = Glacier::ZVector3(pRootPosition) - m_vMapOrigin;
        Glacier::TransformLocalVector(result, m_mMapTransform);
        result.x = static_cast<float>((static_cast<double>(inverseX) * result.x + 0.5) * m_pFlowData->m_iSizeX);
        result.y = static_cast<float>((static_cast<double>(inverseY) * result.y + 0.5) * m_pFlowData->m_iSizeY);
    }

    // PC 0x5ABF40. UpdateLookupMap (0x5ABD90) stores one-based four-byte-unit
    // offsets for 36-byte records: record i is encoded as 9*i + 1.
    uint32_t ZHFlow::GetInstancesFromMap(const ZFlowInstance** pInstances, uint32_t capacity,
        const Glacier::ZVector3& position, int32_t range, const ZFlowInstance* pExclude)
    {
        uint32_t count = 0;
        if (range <= 0)
            return count;

        for (int32_t offsetX = 1 - range; offsetX < range; ++offsetX)
        {
            for (int32_t offsetY = 1 - range; offsetY < range; ++offsetY)
            {
                const int32_t x = static_cast<int32_t>(static_cast<double>(position.x) + offsetX);
                const int32_t y = static_cast<int32_t>(static_cast<double>(position.y) + offsetY);
                if (x < 0 || x >= m_pFlowData->m_iSizeX || y < 0 || y >= m_pFlowData->m_iSizeY)
                    continue;

                const int16_t link = m_pLookupMap[x + y * m_pFlowData->m_iSizeX];
                if (link == 0)
                    continue;

                const ZFlowInstance* pInstance = &m_pInstances[(link - 1) / 9];
                while (pInstance != nullptr)
                {
                    if (pInstance != pExclude &&
                        std::fabs(static_cast<double>(pInstance->m_vMapPosition.z) - position.z) < 100.0)
                    {
                        pInstances[count++] = pInstance;
                        if (count == capacity)
                            return count;
                    }
                    pInstance = pInstance->m_pNext;
                }
            }
        }
        return count;
    }

    // PC 0x5AE6B0, inlined by ExplodeBomb and AddPanicSource.
    void ZHFlow::ChangeState(ZFlowInstance* pInstance, State state) const
    {
        const auto oldState = static_cast<State>(pInstance->m_iState);
        if (oldState == state)
            return;

        if (oldState != State::None)
        {
            if (!m_pStates[pInstance->m_iState]->AcceptStateLeave(pInstance, state))
                return;
            m_pStates[pInstance->m_iState]->StateLeave(this, pInstance);
        }
        pInstance->m_iState = static_cast<uint8_t>(state);
        m_pStates[pInstance->m_iState]->StateEnter(this, pInstance);
    }

    // PC 0x5B1AE0, vtable 0x787BE4 slot 123. PC adds panic even when no
    // instances were collected; PS2 0x48D3FC does not contain that final call.
    void ZHFlow::ExplodeBomb(const float* pRootPosition, float range)
    {
        const double mapRange = 1.0 / (m_fMapScaleX * 100.0) * m_pFlowData->m_iSizeX * range;
        const float queryRange = static_cast<float>(mapRange);
        printf("Explode %f\n", mapRange);

        Glacier::ZVector3 position;
        RootToMap(position, pRootPosition, m_pFlowData->m_iSizeX, m_pFlowData->m_iSizeY);
        position.z = 0.0f;
        const ZFlowInstance* instances[64];
        const uint32_t count = GetInstancesFromMap(instances, 64, position, static_cast<int32_t>(queryRange), nullptr);
        for (uint32_t i = 0; i < count; ++i)
        {
            auto* pInstance = const_cast<ZFlowInstance*>(instances[i]);
            if (static_cast<State>(pInstance->m_iState) != State::Dead)
                ChangeState(pInstance, State::Dead);
        }
        AddPanicSource(pRootPosition, 1000.0f);
    }

    // PC 0x5B19F0, slot 124. Dead/already-panicking instances are unchanged.
    void ZHFlow::AddPanicSource(const float* pRootPosition, float range)
    {
        const float mapRange = static_cast<float>(1.0 / (m_fMapScaleX * 100.0) * m_pFlowData->m_iSizeX * range);
        Glacier::ZVector3 position;
        RootToMap(position, pRootPosition, m_pFlowData->m_iSizeX, m_pFlowData->m_iSizeY);
        position.z = 0.0f;
        const ZFlowInstance* instances[64];
        const uint32_t count = GetInstancesFromMap(instances, 64, position, static_cast<int32_t>(mapRange), nullptr);
        for (uint32_t i = 0; i < count; ++i)
        {
            auto* pInstance = const_cast<ZFlowInstance*>(instances[i]);
            const auto state = static_cast<State>(pInstance->m_iState);
            if (state != State::Dead && state != State::Panic)
                ChangeState(pInstance, State::Panic);
        }
    }
}
