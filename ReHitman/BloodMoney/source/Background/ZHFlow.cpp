#include <BloodMoney/Background/ZHFlow.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Animation/ZBone.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Physics/ZCommonAlgorithms.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>
#include <cstdio>

namespace Hitman
{
    namespace
    {
        // PC 0x5AF980 writes the transform, posed bone matrices and light-map entry.
        struct SFlowVisibleInstance
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            const float* bones;
            const void* lightMapEntry;
        };
        RE_VERIFY_SIZE(SFlowVisibleInstance, 0x38);
        RE_VERIFY_OFFSET(SFlowVisibleInstance, bones, 0x30);

        // PC 0x5AD670: convert a renderer 3x4 skin matrix and original global bone.
        void FlowBoneTransform(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position,
            const float* posed, const Glacier::ZBone* original, uint32_t bone)
        {
            using namespace Glacier;
            const float* source = posed + bone * 12;
            vcpy(matrix.XAxis(), source);
            vcpy(matrix.YAxis(), source + 4);
            vcpy(matrix.ZAxis(), source + 8);
            position = ZVector3(source[3], source[7], source[11]);
            ZVector3 offset;
            vmtmul(offset, original[bone]._Pos, matrix.data);
            ZMat3x3 relative;
            mmtmul(relative, matrix, original[bone]._Mat);
            tmat(matrix, relative);
            vadd(position, offset);
        }

        // PC 0x5AC260: number of crossed integer cells on the dominant map axis.
        int FlowLineStep(Glacier::ZVector3& step, const Glacier::ZVector3& start,
            const Glacier::ZVector3& end)
        {
            const float dx = end.x - start.x;
            const float dy = end.y - start.y;
            if (std::fabs(dy) >= std::fabs(dx))
            {
                const int count = static_cast<int>(end.y) - static_cast<int>(start.y);
                const int length = count < 0 ? -count : count;
                step.y = count < 0 ? -1.0f : 1.0f;
                step.x = length ? static_cast<float>(dx / static_cast<double>(length)) : dx;
                return length;
            }
            const int count = static_cast<int>(end.x) - static_cast<int>(start.x);
            const int length = count < 0 ? -count : count;
            step.x = count < 0 ? -1.0f : 1.0f;
            step.y = length ? static_cast<float>(dy / static_cast<double>(length)) : dy;
            return length;
        }
    }

    // PC 0x5AE270: trace each posed bone's local bounding box, excluding root bone 0.
    float ZHFlow::IntersectInstance(const Glacier::ZVector3& start, const Glacier::ZVector3& end,
        const ZFlowInstance* instance, const float* boneMatrices) const
    {
        using namespace Glacier;
        const uint32_t type = instance->m_iGeomType & 0xF;
        ZASSERT(type < m_iNumberOfGeomTypes);
        const auto* geom = m_pGeomTypes[type];
        const auto* definitions = geom->GetBoneDefinitions();
        ZVector3 direction;
        vsub(direction, end, start);
        auto* primitives = ZPrimControlBase::Instance();
        const auto* original = reinterpret_cast<const ZBone*>(primitives->GetGlobalPrimBones(geom->Prim()));
        const uint32_t count = primitives->GetNrBones(geom->Prim());
        float nearest = 1.0f;
        for (uint32_t bone = 1; bone != count; ++bone)
        {
            ZMat3x3 matrix;
            ZVector3 position;
            FlowBoneTransform(matrix, position, boneMatrices, original, bone);
            ZVector3 center;
            vmmul(center, definitions[bone].Center, matrix.data);
            vadd(center, position);
            ZVector3 localStart;
            vsub(localStart, start, center);
            vmtmul(localStart, localStart, matrix.data);
            ZVector3 localDirection;
            vmtmul(localDirection, direction, matrix.data);
            const auto& size = definitions[bone].Size;
            float fraction;
            if (ZCommonAlgorithms::LineVS_AABB(-size.x, -size.y, -size.z,
                    size.x, size.y, size.z, localStart.x, localStart.y, localStart.z,
                    localDirection.x, localDirection.y, localDirection.z, &fraction)
                && fraction < nearest)
                nearest = fraction;
        }
        return nearest;
    }

    // PC 0x5AE420: traversal order is significant; returns the first instance hit,
    // not a global nearest-instance search, and excludes map heights 0 and 200.
    ZHFlow::ZFlowInstance* ZHFlow::FindLineCollision(float& fraction,
        const Glacier::ZVector3& start, const Glacier::ZVector3& end) const
    {
        using namespace Glacier;
        ZVector3 mapStart, mapEnd, step;
        RootToMap(mapStart, start, m_pFlowData->m_iSizeX, m_pFlowData->m_iSizeY);
        RootToMap(mapEnd, end, m_pFlowData->m_iSizeX, m_pFlowData->m_iSizeY);
        const int count = FlowLineStep(step, mapStart, mapEnd);
        if (!count)
            return nullptr;
        ZVector3 point = mapStart;
        step.z = static_cast<float>((static_cast<double>(mapEnd.z) - mapStart.z) / count);
        for (int i = 0; i != count; ++i)
        {
            // PC 0x5AE4D1..0x5AE4F5 also rejects unordered (NaN) heights.
            if (point.z > 0.0f && point.z < 200.0f)
            {
                const int cellX = static_cast<int>(point.x);
                const int cellY = static_cast<int>(point.y);
                for (int neighbor = 0; neighbor != 3; ++neighbor)
                {
                    int x = cellX, y = cellY;
                    if (std::fabs(step.y) <= std::fabs(step.x))
                        y += neighbor - 1;
                    else
                        x += neighbor - 1;
                    if (x < 0 || x >= m_pFlowData->m_iSizeX || y < 0 || y >= m_pFlowData->m_iSizeY)
                        continue;
                    const int16_t link = m_pLookupMap[x + y * m_pFlowData->m_iSizeX];
                    if (!link)
                        continue;
                    auto* instance = &m_pInstances[(link - 1) / 9];
                    for (; instance; instance = instance->m_pNext)
                    {
                        if (static_cast<State>(instance->m_iState) == State::Dead)
                            continue;
                        SFlowVisibleInstance visible;
                        visible.bones = nullptr;
                        m_pStates[instance->m_iState]->VisibleUpdate(this, instance, &visible);
                        ZVector3 localStart, localEnd;
                        vsub(localStart, start, visible.position);
                        vsub(localEnd, end, visible.position);
                        vmtmul(localStart, localStart, visible.matrix.data);
                        vmtmul(localEnd, localEnd, visible.matrix.data);
                        if (visible.bones)
                        {
                            const float hit = IntersectInstance(localStart, localEnd, instance, visible.bones);
                            if (hit < fraction)
                            {
                                fraction = hit;
                                return instance;
                            }
                        }
                    }
                }
            }
            vadd(point, step);
        }
        return nullptr;
    }

    // PC 0x5B1D00: query-only overload; the inherited two-argument overload kills.
    bool ZHFlow::ChkLineColi(Glacier::COLI* collision)
    {
        using namespace Glacier;
        ZVector3 end;
        vadd(end, collision->lp, collision->ln);
        float fraction = 1.0f;
        const auto* instance = FindLineCollision(fraction, collision->lp, end);
        if (!instance)
            return false;
        collision->m_BoneId = 2;
        for (int axis = 0; axis != 3; ++axis)
            collision->cp.Get()[axis] = static_cast<float>((static_cast<double>(end.Get()[axis])
                - collision->lp.Get()[axis]) * fraction + collision->lp.Get()[axis]);
        collision->t = fraction;
        collision->vP1 = ZVector3(0.0f);
        collision->vP2 = ZVector3(1.0f, 0.0f, 0.0f);
        collision->vP3 = ZVector3(0.0f, 1.0f, 0.0f);
        const uint32_t type = instance->m_iGeomType & 0xF;
        ZASSERT(type < m_iNumberOfGeomTypes);
        const auto* geom = m_pGeomTypes[type];
        collision->m_iColiMaterialDescId = ZCollisionBase::s_pCollisionBase->FindMaterialDescriptor(geom->Prim());
        collision->ColiRef = geom->GetRef();
        return true;
    }

    // PC 0x5B1C00. The visibility argument is unused in PC.
    bool ZHFlow::ChkLineColi(Glacier::COLI* collision, bool)
    {
        using namespace Glacier;
        ZVector3 end;
        vadd(end, collision->lp, collision->ln);
        float fraction = 1.0f;
        auto* instance = FindLineCollision(fraction, collision->lp, end);
        if (!instance)
            return false;
        collision->m_BoneId = 2;
        for (int axis = 0; axis != 3; ++axis)
            collision->cp.Get()[axis] = static_cast<float>((static_cast<double>(end.Get()[axis])
                - collision->lp.Get()[axis]) * fraction + collision->lp.Get()[axis]);
        collision->t = fraction;
        collision->vP1 = ZVector3(0.0f);
        collision->vP2 = ZVector3(1.0f, 0.0f, 0.0f);
        collision->vP3 = ZVector3(0.0f, 1.0f, 0.0f);
        const uint32_t type = instance->m_iGeomType & 0xF;
        ZASSERT(type < m_iNumberOfGeomTypes);
        const auto* geom = m_pGeomTypes[type];
        collision->m_iColiMaterialDescId = ZCollisionBase::s_pCollisionBase->FindMaterialDescriptor(geom->Prim());
        collision->ColiRef = geom->GetRef();
        ChangeState(instance, State::Dead);
        return true;
    }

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
        // PC 0x4290C0 stores only the final dot products, not float partial sums.
        Glacier::vmtmul(result, result, m_mMapTransform.data);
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
