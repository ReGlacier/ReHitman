#include <Glacier/GameBase/ZFightController.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ScriptEngine/ScriptMessages.h>
#include <Glacier/ScriptEngine/ScriptEngine.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/GameBase/ZActorCommunication.h>
#include <Glacier/System/ZSysInterface.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/ZClothTracker.h>
#include <BloodMoney/Game/UI/ZOSD.h>


namespace Glacier
{
    RE_VERIFY_OFFSET(Hitman::ZOSD, m_bDisguiseTensionCapped, 0x160);
    RE_VERIFY_OFFSET(Hitman::ZHitman3, m_pCurrentSuit, 0xFD0);

    ZFightController::sAttacker::sAttacker() = default;

    void ZFightController::sAttacker::LoadSave(ISerializerStream& stream)
    {
        auto statusval = static_cast<char>(status);
        auto styleval = static_cast<char>(style);

        stream.Exchange("rActor", rActor);
        // PC exchanges only the low byte; the remaining storage is unchanged.
        stream.Exchange("iChannel", reinterpret_cast<char&>(iChannel));
        stream.Exchange("status", statusval);
        stream.Exchange("style", styleval);
        stream.Exchange("rTarget", rTarget);
        stream.Exchange("rTargetDress", rTargetDress);

        status = static_cast<eStatus>(statusval);
        style = static_cast<eAttackStyle>(styleval);
    }

    ZFightController::ZFightController()
        : CBaseEvent<ZBoxPrimitive>()
        , m_PosManager()
    {
        pRadio = nullptr;
        m_fNextDisguiseTensionUpdateTime = 0.0f;
        iNrOfEngagedActors = 0;
        m_fLastRequestAssistanceTime = 0.0f;
    }

    ZFightController::~ZFightController() = default;

    void ZFightController::PostSave(ISerializerStream& stream)
    {
        if (!stream.TestStreamFilter(1u << ISerializerStream::CONTENT_SavedGame))
            return;

        auto currentAttackStyle = static_cast<char>(m_eCurrentAttackStyle);
        stream.Exchange("m_eCurrentAttackStyle", currentAttackStyle);
        for (int i = 0; i < iNrOfEngagedActors; ++i)
            aAttackers[i].LoadSave(stream);
    }

    bool ZFightController::PostLoad(ISerializerStream& stream)
    {
        bool bRes = ZEventBase::PostLoad(stream);

        if (!stream.TestStreamFilter(1u << ISerializerStream::CONTENT_SavedGame))
            return bRes;

        char iCurrentAttackStyle = 0;
        stream.Exchange("m_eCurrentAttackStyle", iCurrentAttackStyle);
        m_eCurrentAttackStyle = static_cast<eAttackStyle>(iCurrentAttackStyle);

        if (iNrOfEngagedActors <= 0)
            return bRes;

        for (int i = 0; i < iNrOfEngagedActors; ++i)
        {
            aAttackers[i].LoadSave(stream);
        }

        return bRes;
    }

    const RTP::ZPropertyInfo& ZFightController::GetProperties() const
    {
        return ZFightController::Info;
    }

    void ZFightController::Init()
    {
        static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_rFightController = m_Ref;
    }

    void ZFightController::Init2()
    {
        auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
        pRadio = static_cast<ZActorCommunication*>(ZEventBase::RefToPtr(game->m_rActorCommunication));
    }

    void ZFightController::TimeUpdate()
    {
        if (iNrOfEngagedActors)
        {
            BalanceCombatStrength(aAttackers[0].rActor,
                reinterpret_cast<const int8_t&>(aAttackers[0].iChannel), aAttackers[0].rTarget);

            const int32_t nextUpdateTicks = static_cast<int32_t>(
                static_cast<int64_t>(static_cast<double>(m_fNextDisguiseTensionUpdateTime) * 1024.0));
            const int32_t now = g_pSysInterface->FrameTime.secs;
            if (now > nextUpdateTicks)
            {
                const int32_t futureTicks = static_cast<int32_t>(static_cast<uint32_t>(now) + 2048u);
                m_fNextDisguiseTensionUpdateTime = static_cast<float>(
                    static_cast<double>(futureTicks) * (1.0 / 1024.0));

                auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
                auto* hitman = game->m_Hitman3;
                const ZREF suit = hitman->m_pCurrentSuit->GetRef();
                const int count = GetCountOfAttackers(hitman->GetRef(), suit);
                game->m_OSD->m_bDisguiseTensionCapped = count == 0;
            }
        }
        else
        {
            m_eCurrentAttackStyle = eAttackStyle_AGGRESIVE;
            DeactivateTimeUpdate();
            auto* game = static_cast<Hitman::ZHM3GameData*>(g_pGameData);
            game->m_OSD->m_bDisguiseTensionCapped = false;
        }
    }

    void ZFightController::RequestNewPosition(ZREF rActor)
    {
        for (int i = 0; i < iNrOfEngagedActors; ++i)
        {
            if (aAttackers[i].rActor != rActor)
                continue;

            const ZREF target = aAttackers[i].rTarget;
            m_PosManager.Reset();
            m_PosManager.SetTarget(ZGEOM::RefToPtr(target));
            for (int j = 0; j < iNrOfEngagedActors; ++j)
            {
                const auto& attacker = aAttackers[j];
                if (attacker.rTarget == target)
                    ++m_PosManager.m_aSlices[m_PosManager.AddAttacker(ZGEOM::RefToPtr(attacker.rActor))];
            }
            ZVector3 position;
            if (m_PosManager.GetBetterAttackPos(rActor, position))
                ScriptSendCommand(ZGEOM::RefToPtr(rActor), MSG_FightController_RequestNewPosition, &position);
            return;
        }
    }

    bool ZFightController::IsActorInList(ZGEOM* pActor) const
    {
        // TODO: Finish me
        return false;
    }

    int32_t ZFightController::AddActor(ZREF rActor, int8_t channel, eStatus status, ZREF rTarget)
    {
        for (int i = 0; i < iNrOfEngagedActors; ++i)
        {
            if (aAttackers[i].rActor == rActor)
            {
                aAttackers[i].status = status;
                return i;
            }
        }

        auto& attacker = aAttackers[iNrOfEngagedActors];
        attacker.rActor = rActor;
        reinterpret_cast<uint8_t&>(attacker.iChannel) = static_cast<uint8_t>(channel);
        attacker.status = status;
        attacker.rTarget = rTarget;
        attacker.style = eAttackStyle_NORMAL;
        if (!iNrOfEngagedActors)
            ActivateTimeUpdate(0.0f);

        return iNrOfEngagedActors++;
    }

    void ZFightController::AttackingTarget(int channel, ZREF rActor, ZREF rTarget)
    {
        AttackingTargetNativeResult(rActor, channel, rTarget);
    }

    eAttackStyle ZFightController::AttackingTargetNativeResult(ZREF rActor, int channel, ZREF rTarget)
    {
        // PC 0x655E5C: MOV EAX,3; 0x655EEE: MOV EAX,2.
        if (iNrOfEngagedActors == MAX_MEMBERS_NR)
            return eAttackStyle_AGGRESIVE;
        auto* target = ZGEOM::RefToPtr(rTarget);
        if (!geom_cast<ZLNKWHANDS>(target))
            return eAttackStyle_NORMAL;
        ZASSERT(target && target->IsDerivedFrom<ZLNKWHANDS>());
        const int index = AddActor(rActor, static_cast<int8_t>(channel), ENGAGED, rTarget);
        auto* suit = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_Hitman3->m_pCurrentSuit;
        aAttackers[index].rTargetDress = suit ? suit->GetRef() : 0;
        const auto style = BalanceCombatStrength(rActor, channel, rTarget);
        aAttackers[index].style = style;
        return style;
    }

    void ZFightController::HuntingTarget(ZREF rActor, int channel, ZREF rTarget)
    {
        if (iNrOfEngagedActors == MAX_MEMBERS_NR)
            return;

        auto* pTarget = ZGEOM::RefToPtr(rTarget);
        if (pTarget && (pTarget->GetObjectId() & ZLNKWHANDS::m_Mask) == ZLNKWHANDS::m_Id)
            AddActor(rActor, static_cast<int8_t>(channel), HUNTING, rTarget);
    }

    void ZFightController::Standby(ZREF rActor, int channel, ZREF rTarget)
    {
        if (iNrOfEngagedActors == MAX_MEMBERS_NR)
            return;

        auto* pTarget = ZGEOM::RefToPtr(rTarget);
        if (pTarget && (pTarget->GetObjectId() & ZLNKWHANDS::m_Mask) == ZLNKWHANDS::m_Id)
            AddActor(rActor, static_cast<int8_t>(channel), STANDBY, rTarget);
    }

    void ZFightController::RemoveActor(ZREF rActor)
    {
        SignOffNativeResult(rActor);
    }

    int ZFightController::SignOffNativeResult(ZREF rActor)
    {
        // PC 0x655770 tail-jumps to 0x655650; no call in RemoveActor clobbers EAX.
        if (iNrOfEngagedActors <= 0)
            return 0;
        int index = 0;
        while (aAttackers[index].rActor != rActor)
        {
            if (++index >= iNrOfEngagedActors)
                return index;
        }
        int result = index;
        if (index != iNrOfEngagedActors - 1)
        {
            const auto& last = aAttackers[iNrOfEngagedActors - 1];
            auto& destination = aAttackers[index];
            destination.rActor = last.rActor;
            reinterpret_cast<uint8_t&>(destination.iChannel) = reinterpret_cast<const uint8_t&>(last.iChannel);
            destination.status = last.status;
            // 0x655691/0x65569E leave this + 24*index in EAX. This is the
            // native integer result, not pointer arithmetic used to access fields.
            result = static_cast<int32_t>(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(this)) +
                static_cast<uint32_t>(index) * sizeof(sAttacker));
        }
        --iNrOfEngagedActors;
        return result;
    }

    void ZFightController::SignOff(ZREF rActor)
    {
        RemoveActor(rActor);
    }

    void ZFightController::UpdateTargetInfo(ZREF rActor, ZREF rNewTarget, ZREF rNewTargetDress)
    {
        UpdateTargetInfoNativeResult(rActor, rNewTarget, rNewTargetDress);
    }

    int ZFightController::UpdateTargetInfoNativeResult(ZREF rActor, ZREF rNewTarget, ZREF rNewTargetDress)
    {
        if (iNrOfEngagedActors <= 0)
            return 0;
        int index = 0;
        while (aAttackers[index].rActor != rActor)
        {
            if (++index >= iNrOfEngagedActors)
                return index;
        }
        aAttackers[index].rTarget = rNewTarget;
        aAttackers[index].rTargetDress = rNewTargetDress;
        // PC 0x65575A: LEA EAX,[EAX+EAX*2], followed only by a store and epilogue.
        return index * 3;
    }

    ZREF ZFightController::QueryTarget(ZREF rActor, int channel)
    {
        if (iNrOfEngagedActors <= 0)
            return 0;

        for (int i = 0; i < iNrOfEngagedActors; ++i)
        {
            if (aAttackers[i].rActor == rActor && (reinterpret_cast<const int8_t&>(aAttackers[i].iChannel) == channel || channel == -999))
            {
                return aAttackers[i].rTarget;
            }
        }

        return 0;
    }

    bool ZFightController::QueryShouldAttack(ZREF, ZREF rTarget)
    {
        auto* pTarget = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rTarget));
        ZASSERT(pTarget && (pTarget->GetObjectId() & ZLNKWHANDS::m_Mask) == ZLNKWHANDS::m_Id);

        float fTargetStrength = pTarget->GetCombatStrength();
        if (fTargetStrength == 0.0f || fTargetStrength < 5.0f)
            fTargetStrength = 5.0f;

        return GetTotalStrength(rTarget) / fTargetStrength < 5.0f;
    }

    void ZFightController::RequestCoverFire(ZREF rActor, ZREF rTarget)
    {
        auto* pTarget = ZGEOM::RefToPtr(rTarget);
        if (!pTarget || (pTarget->GetObjectId() & ZLNKWHANDS::m_Mask) != ZLNKWHANDS::m_Id)
            return;

        for (int i = 0; i < iNrOfEngagedActors; ++i)
        {
            if (aAttackers[i].rActor != rActor && aAttackers[i].status == ENGAGED && aAttackers[i].rTarget == rTarget)
            {
                auto* pAttacker = ZGEOM::RefToPtr(aAttackers[i].rActor);
                ZASSERT(pAttacker && (pAttacker->GetObjectId() & ZLNKWHANDS::m_Mask) == ZLNKWHANDS::m_Id);
                ZREF aRefs[2] = {rActor, rTarget};
                ScriptSendCommand(pAttacker, MSG_FightController_RequestCoverFire, aRefs);
            }
        }
    }

    float ZFightController::GetTotalStrength(ZREF rTarget)
    {
        float fResult = 0.0f;

        for (int i = 0; i < iNrOfEngagedActors; ++i)
        {
            if (aAttackers[i].rTarget == rTarget && static_cast<uint32_t>(aAttackers[i].status) <= HUNTING)
            {
                auto* pAttacker = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(aAttackers[i].rActor));
                ZASSERT(pAttacker && (pAttacker->GetObjectId() & ZLNKWHANDS::m_Mask) == ZLNKWHANDS::m_Id);

                fResult += pAttacker->GetCombatStrength();
            }
        }

        return fResult;
    }

    void ZFightController::NotifyAttackersBackupRequested()
    {
        if (iNrOfEngagedActors <= 0)
            return;

        for (int i = 0; i < iNrOfEngagedActors; ++i)
        {
            if (aAttackers[i].status != eStatus::ENGAGED)
            {
                continue;
            }

            auto* pActor = ref_cast<ZLNKWHANDS>(aAttackers[i].rActor);
            ZASSERT(pActor);

            ScriptSendCommand(pActor, MSG_FightController_BackupRequested, nullptr);
        }
    }

    int ZFightController::GetCountOfAttackers(ZREF rTarget, ZREF rTargetDress)
    {
        int iFound = 0;

        for (int i = 0; i < iNrOfEngagedActors; ++i)
        {
            iFound += static_cast<int>(aAttackers[i].rTarget == rTarget && aAttackers[i].rTargetDress == rTargetDress);
        }

        return iFound;
    }

    // PC 0x655950: only ENGAGED actors, unlike GetTotalStrength which includes HUNTING.
    float ZFightController::GetAttackerStrength(ZREF rTarget)
    {
        float strength = 0.0f;
        for (int index = 0; index < iNrOfEngagedActors; ++index)
        {
            const auto& attacker = aAttackers[index];
            if (attacker.status == ENGAGED && attacker.rTarget == rTarget)
            {
                auto* actor = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(attacker.rActor));
                ZASSERT(actor && actor->IsDerivedFrom<ZLNKWHANDS>());
                strength += actor->GetCombatStrength();
            }
        }
        return strength;
    }

    // PC 0x6559E0.
    void ZFightController::UpdateAttackStyle(eAttackStyle style, ZREF rTarget)
    {
        for (int index = 0; index < iNrOfEngagedActors; ++index)
        {
            auto& attacker = aAttackers[index];
            if (attacker.style != style && attacker.rTarget == rTarget && attacker.status == ENGAGED)
            {
                attacker.style = style;
                auto* actor = ZGEOM::RefToPtr(attacker.rActor);
                ZASSERT(actor && actor->IsDerivedFrom<ZLNKWHANDS>());
                auto argument = style;
                ScriptSendCommand(actor, static_cast<ZMSGID>(0x94E), &argument);
            }
        }
    }

    // PC 0x655AF0: the 0x28-byte perception packet also occurs in ZClothTracker.
    void ZFightController::RequestAssistance(ZREF rActor, ZREF rTarget, int channel, float force)
    {
        auto* actor = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rActor));
        auto* target = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rTarget));
        ZASSERT(actor && actor->IsDerivedFrom<ZLNKWHANDS>());
        ZASSERT(target && target->IsDerivedFrom<ZLNKWHANDS>());
        Hitman::SClothPerception perception;
        perception.iEvent = 17;
        perception.fDistance = target->GetDistanceToObject(actor);
        target->GetWorldPosition(perception.vPosition);
        perception.rPlayer = rTarget;
        perception.iState = 4;
        auto* hitman = geom_cast<Hitman::ZHitman3>(target);
        auto* suit = hitman ? hitman->m_pCurrentSuit : nullptr;
        perception.rSuit = suit ? suit->GetRef() : 0;
        perception.fTime = static_cast<float>(g_pSysInterface->FrameTime.secs * (1.0 / 1024.0));
        perception.iExtra = 0;
        const float requestedForce = force;
        for (int index = 0; index < iNrOfEngagedActors; ++index)
        {
            auto& attacker = aAttackers[index];
            if (attacker.status == STANDBY)
            {
                auto* standby = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(attacker.rActor));
                ZASSERT(standby && standby->IsDerivedFrom<ZLNKWHANDS>());
                force -= standby->GetCombatStrength();
                attacker.status = HUNTING;
                if (auto* receiver = ZGEOM::RefToPtr(attacker.rActor))
                    receiver->SendCommand(static_cast<ZMSGID>(0x91F), &perception, nullptr);
                if (force < 0.0f)
                    break;
            }
        }
        if (force > 0.0f)
            force -= pRadio->SendRadioMessageToNeededForce(rActor, channel, force,
                static_cast<ZMSGID>(0x91F), &perception);
        if (force < requestedForce)
            NotifyAttackersBackupRequested();
    }

    // PC 0x655CD0; the successful AttackingTarget exit preserves this result in EAX.
    eAttackStyle ZFightController::BalanceCombatStrength(ZREF rActor, int channel, ZREF rTarget)
    {
        auto* target = static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(rTarget));
        if (!geom_cast<ZLNKWHANDS>(target))
            return eAttackStyle_NORMAL;
        float targetStrength = target->GetCombatStrength();
        const float attackerStrength = GetAttackerStrength(rTarget);
        if (targetStrength == 0.0f)
            targetStrength = 1.0f;
        // PC retains the reciprocal for the first product, but spills a float
        // copy used after GetTotalStrength. Rounding it early changes style ties.
        const double reciprocal = 1.0 / static_cast<double>(targetStrength);
        const float storedReciprocal = static_cast<float>(reciprocal);
        const float attackerRatio = static_cast<float>(reciprocal * attackerStrength);
        const float totalStrength = GetTotalStrength(rTarget);
        const float totalRatio = static_cast<float>(static_cast<double>(storedReciprocal) * totalStrength);
        // PC 0x655CD0 rejects negative values, not unordered comparisons.
                ZASSERT(!(targetStrength < 0.0f || attackerStrength < 0.0f || totalStrength < 0.0f));
        const int32_t previousTicks = static_cast<int32_t>(
            static_cast<int64_t>(static_cast<double>(m_fLastRequestAssistanceTime) * 1024.0));
        const int32_t elapsed = static_cast<int32_t>(static_cast<uint32_t>(g_pSysInterface->FrameTime.secs) -
            static_cast<uint32_t>(previousTicks));
        if (totalRatio < 5.0f && elapsed > 5120)
        {
            m_fLastRequestAssistanceTime = static_cast<float>(g_pSysInterface->FrameTime.secs * (1.0 / 1024.0));
            RequestAssistance(rActor, rTarget, channel,
                static_cast<float>(static_cast<double>(targetStrength) * 5.0 - totalStrength));
        }
        // PC 0x6556D0: all exits explicitly assign EAX; unordered comparisons select RETREAT.
        const auto style = attackerRatio > 14.0f || attackerRatio >= 1.0f ? eAttackStyle_NORMAL :
            attackerRatio > 0.5f ? eAttackStyle_DEFENSIVE : eAttackStyle_RETREAT;
        if (style != m_eCurrentAttackStyle)
        {
            m_eCurrentAttackStyle = style;
            UpdateAttackStyle(style, rTarget);
        }
        return style;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        using RadioProperty = RTP::ZDataProperty<ZActorCommunication*>;

        static ZActorCommunication*& RadioStorage(RadioProperty* property, ZSerializableBase& object)
        {
            return *reinterpret_cast<ZActorCommunication**>(reinterpret_cast<uint8_t*>(&object)
                + reinterpret_cast<uintptr_t>(property->m_Offset));
        }

        static void LoadRadio(RadioProperty* property, ISerializerStream& stream, ZSerializableBase& object)
        {
            ZREF ref = 0;
            if (stream.TestStreamFilter(1u << ISerializerStream::CONTENT_SavedGame))
                stream.Exchange(property->m_Node.m_Name, ref);
            else
            {
                // Native 0x6A25E0 passes the exchanged string pointer's bits to the
                // event resolver. This branch is not selected by the filter-2 node.
                const char* name = nullptr;
                stream.Exchange(property->m_Node.m_Name, name);
                ref = static_cast<ZREF>(reinterpret_cast<uintptr_t>(name));
            }
            RadioStorage(property, object) = static_cast<ZActorCommunication*>(ZEventBase::RefToPtr(ref));
        }

        static void SaveRadio(RadioProperty* property, ISerializerStream& stream, ZSerializableBase& object)
        {
            // PC 0x6A3760 exchanges the stored pointer word directly, without GetRef.
            uint32_t value = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(RadioStorage(property, object)));
            stream.Exchange(property->m_Node.m_Name, value);
        }

        static RTP::tVirtualTable<RadioProperty> RadioTable{LoadRadio, SaveRadio};

        static RTP::ZDataProperty<float> LastRequestAssistanceTime{
            .m_Node = {nullptr, nullptr, 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZFightController, m_fLastRequestAssistanceTime)};

        static RTP::ZDataProperty<int32_t> EngagedActorCount{
            .m_Node = {LastRequestAssistanceTime, nullptr, 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZFightController, iNrOfEngagedActors)};

        static RadioProperty Radio{
            .m_Node = {EngagedActorCount, nullptr, 2},
            .m_VirtualTable = &RadioTable,
            .m_Offset = CLASS_PROPERTY(ZFightController, pRadio)};

        static RTP::ZDataProperty<float> NextDisguiseTensionUpdateTime{
            .m_Node = {Radio, nullptr, 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZFightController, m_fNextDisguiseTensionUpdateTime)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZFightController, ZBoxPrimitive, FightController, 8, 0,
        0x00814A50, cProperties::NextDisguiseTensionUpdateTime, ZEventBase, nullptr);
    #   pragma endregion
}
