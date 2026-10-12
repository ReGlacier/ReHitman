#include <BloodMoney/Game/Actions/ZHM3ActorActionPushed.h>
#include <BloodMoney/Game/Actions/ZHM3ActorAttackWithStunGun.h>
#include <BloodMoney/Game/Actions/ZHM3ActorBite.h>
#include <BloodMoney/Game/Actions/ZHM3ActorMoveChair.h>
#include <BloodMoney/Game/Actions/ZHM3ActorPunch.h>
#include <BloodMoney/Game/Actions/ZHM3ActorRepairUtilBox.h>
#include <BloodMoney/Game/Actions/ZHM3ActorStrangleInElevator.h>
#include <BloodMoney/Game/Actions/ZHM3WardenRemovesCIAAgent.h>

#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Damage.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM04.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <Glacier/PF4/ZDynamicObstacle.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZParticleEmitter.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Physics/ZCollisionBox.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/ScriptEngine/ScriptEngine.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniAssert.h>

#include <cstring>

// PC method map: ctor / Execute / CallBack / Update / Terminate / Name / SupportsLoadSave / LoadSave.
// Punch        (vtbl 0x7972FC): 63FF80,63FEF0 / 641830 / 6418C0 / inherited / inherited / 63FF30 / 63FF40 / 643D80; BiteAttack 63FFA0.
// Pushed       (vtbl 0x797374): 6400D0 / 6433F0 / 6403C0 / 643740 / 6401F0 / 6401A0 / 6401B0 / 643E90.
// Elevator     (vtbl 0x797460): 6408A0 / 6438B0 / 642040 / 643A70 / 640990 / 640940 / 640950 / 6442B0.
// Bite         (vtbl 0x7974B8): 640E20,640D40 / 6426B0 / 640F10 / inherited / inherited / 640DD0 / 640DE0 / 644640; attack 640E90.
// Warden       (vtbl 0x797504): 640FE0 / 642710 / 642A40 / 642D80 / 641140 / 641070 / 641080 / 644790.
// Repair       (vtbl 0x797644): 642E70 / 642F10 / 643100 / 643B70 / 643140 / 642EC0 / 642ED0 / 644B00.
// MoveChair    (vtbl 0x79755C): 641600 / 6431E0 / 641680 / 6416B0 / inherited / 641630 / 641640 / 644DF0.
// StunGun      (vtbl 0x7975AC): 641700 / 643290 / 6432F0 / inherited / 641780 / 641730 / 641740 / 644F40; BiteAttack 6417B0.
namespace Hitman
{
    namespace
    {
        constexpr uint32_t ACTION_PUNCH = 0x20000009;
        constexpr uint32_t ACTION_PUSHED = 0x2000000A;
        constexpr uint32_t ACTION_ELEVATOR = 0x2000000C;
        constexpr uint32_t ACTION_BITE = 0x2000000D;
        constexpr uint32_t ACTION_REMOVE_CIA = 0x2000000E;
        constexpr uint32_t ACTION_REPAIR_BOX = 0x2000000F;
        constexpr uint32_t ACTION_MOVE_CHAIR = 0x20000010;
        constexpr uint32_t ACTION_STUN_GUN = 0x20000011;

        bool MatchesAction(const Glacier::ZLnkAction& action, uint32_t id, const char* name)
        {
            return action.GetActionId() == id && std::strcmp(action.Name(), name) == 0;
        }

        Glacier::Animation::ActiveAnimation* PlayActionAnimation(
            ZHM3Actor* actor, Glacier::Animation::Header* animation, int control, float endFrame)
        {
            return actor->ActivateAnimSegment(animation, control, 0.0f, endFrame, 1.0f);
        }

        // PC 0x58C0B0 registers CALL_ALWAYS; 0x58BFF0 callers use CALL_ONCE.
        void AddActionCallback(Glacier::ZLNKWHANDS*, Glacier::Animation::ActiveAnimation* animation,
            float frame, bool always = true)
        {
            const auto callback = static_cast<Glacier::Animation::ActiveAnimation::CallBack_t>(
                &Glacier::ZIKLNKOBJ::CallBackLnkActionBone);
            animation->AddCallBack(frame, callback, 0,
                always ? Glacier::Animation::ActiveAnimation::CALL_ALWAYS : Glacier::Animation::ActiveAnimation::CALL_ONCE, 0);
        }

        int SendBiteAttack(Glacier::ZLNKWHANDS* actor, Glacier::ZGEOM* target, int value, float damage = 5.0f)
        {
            // PC 0x5BB050 constructs the 0x90-byte damage packet, not a bare COLI.
            ZHM3Damage hit{};
            hit.HitInfo.pColi = &hit.m_Coli;
            hit.m_Coli.m_bBothSides = false;
            hit.m_eDamageType = CLOSECOMBAT;
            hit.m_fBaseDamage = damage;
            hit.m_BodyPart = static_cast<uint32_t>(value);
            const Glacier::ZMSGID message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                "BiteAttack", 0, __FILE__, __LINE__);
            actor->SendCommand(target, message, &hit);
            return 0;
        }

        template <typename THit>
        void DispatchBoxHits(Glacier::ZLNKWHANDS* actor, const Glacier::ZMat3x3& matrix,
            const Glacier::ZVector3& position, const Glacier::ZVector3& size, THit hit)
        {
            Glacier::ZBaseGeom* baseGeoms[4]{};
            const uint32_t count = Glacier::ZCollisionBase::s_pCollisionBase->GetGeomsInBox(
                baseGeoms, baseGeoms + 4, Glacier::GT_StdObjs, matrix.data, position.Get(), size.Get(),
                2, false, true, true);
            Glacier::ZGEOM* targets[4];
            uint32_t targetCount = 0;
            for (uint32_t i = 0; i < count; ++i)
            {
                auto* geom = baseGeoms[i]->GetGeom();
                if (geom->IsDerivedFrom<Glacier::ZLNKWHANDS>())
                    targets[targetCount++] = geom;
            }
            for (uint32_t i = 0; i < targetCount; ++i)
            {
                auto* geom = targets[i];
                if (geom == actor)
                    continue;
                const uint32_t collision = static_cast<Glacier::ZLNKOBJ*>(geom)->CheckBoxCollision(
                    matrix.data, position.Get(), size.Get());
                if (collision != 0)
                    hit(geom, static_cast<int>(collision));
            }
        }

        void ExchangeGeom(Glacier::ISerializerStream& stream, const char* name, Glacier::ZGEOM*& value)
        {
            stream.Exchange(name, value);
        }

        template <typename T>
        void ExchangeGeom(Glacier::ISerializerStream& stream, const char* name, T*& value)
        {
            Glacier::ZGEOM* geom = value;
            stream.Exchange(name, geom);
            ZASSERT(geom == nullptr || geom->IsDerivedFrom<T>());
            value = static_cast<T*>(geom);
        }

        // PC 0x521910 serializes a slot in Model::m_ActiveAnims, not sequenceId.
        void ExchangeActiveAnimation(Glacier::ISerializerStream& stream, Glacier::ZLNKOBJ* actor,
            Glacier::Animation::ActiveAnimation*& animation)
        {
            auto* animations = actor->Model()->m_ActiveAnims;
            int32_t index = static_cast<int32_t>((reinterpret_cast<intptr_t>(animation) -
                reinterpret_cast<intptr_t>(animations)) / static_cast<intptr_t>(sizeof(*animations)));
            stream.Exchange("activeAnimIndex", index);
            animation = reinterpret_cast<Glacier::Animation::ActiveAnimation*>(
                reinterpret_cast<intptr_t>(animations) + index * static_cast<intptr_t>(sizeof(*animations)));
        }

        // PC 0x640020: material-mapped contact sound for every successful punch hit.
        void PlayPunchSound(ZHM3Actor* actor)
        {
            auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
            auto* sound = Glacier::g_pSysInterface->GetSoundDll();
            if (!sound || !actor || !hitman)
                return;
            const int actorSound = actor->m_MaterialDef.GetSoundFromEnumIndex(9);
            const int hitmanSound = hitman->m_MaterialDef.GetSoundFromEnumIndex(13);
            const int mapped = static_cast<int>(sound->GetMapping(hitmanSound, actorSound));
            if (mapped)
            {
                Glacier::ZVector3 position;
                hitman->BaseGeom()->ParentGroup()->AddSound3d(
                    hitman->BaseGeom()->m_mMat.data, position.Get(), mapped, 2, actor->GetRef(), 0);
            }
        }

        // PC cstrcmp (0x438F70) is a case-insensitive substring search.
        bool ContainsName(const char* name, const char* part)
        {
            const size_t length = std::strlen(part);
            for (; *name; ++name)
                if (_strnicmp(name, part, length) == 0)
                    return true;
            return false;
        }

        void SetUtilBoxSwitches(ZHM3ActorRepairUtilBox& action)
        {
            const char* on = action.m_bAntennaBox ? "Antenna_ON" : "Power_ON";
            const char* off = action.m_bAntennaBox ? "Antenna_OFF" : "Power_OFF";
            for (auto* child = static_cast<Glacier::ZGROUP*>(action.m_pUtilBoxLid)->FirstChild(); child; child = child->Next())
            {
                auto* geom = child->GetGeom();
                if (ContainsName(geom->Name(), on))
                    geom->MakeActive();
                if (ContainsName(geom->Name(), off))
                    geom->MakeInactive();
            }
        }

        bool CheckPushedBodyCollision(ZHM3ActorActionPushed& action)
        {
            // PC 0x641F40 / 0x640730 / 0x6406C0.
            auto* actor = action.m_pActor;
            const int firstBone = actor->GetBoneNrFromId(2);
            const int secondBone = actor->GetBoneNrFromId(7);
            Glacier::ZMat3x3 boneMatrix;
            Glacier::ZVector3 firstPosition, secondPosition, firstSize, secondSize;
            actor->GetBoneMatPos(&boneMatrix, &firstPosition, firstBone);
            actor->GetRootMatPos(boneMatrix, firstPosition);
            actor->GetBoneSize(firstBone, &firstSize);
            actor->GetBoneCenter(secondBone, &secondPosition);
            actor->GetRootPoint(secondPosition);
            actor->GetBoneSize(secondBone, &secondSize);
            Glacier::ZVector3 half = (secondPosition - firstPosition) * 0.5f;
            Glacier::ZMat3x3 matrix;
            Glacier::createmat(matrix, half, boneMatrix.data);
            Glacier::ZVector3 size(
                std::max(15.0f, std::max(firstSize.x, secondSize.x)),
                std::max(15.0f, std::max(firstSize.y, secondSize.y)),
                half.Length() + 20.0f);
            if (actor->IsOnStairs())
                size.z += 20.0f;
            Glacier::ZVector3 position = half + firstPosition;
            auto* collision = Glacier::ZCollisionBase::s_pCollisionBase;
            auto* box = collision->LockCollisionBox(reinterpret_cast<char*>(action.m_aColiData), sizeof(action.m_aColiData));
            box->SetBox(action.m_mColiBoxMat.data, action.m_vColiBoxPos.Get(), action.m_vColiBoxSize.Get());
            box->m_lNrStrips = action.m_iColiBoxStripCount;
            const bool result = box->CheckBoxCollision(matrix.data, position.Get(), size.Get());
            collision->UnlockCollisionBox(box);
            return result;
        }

        void SetUtilBoxLid(ZHM3ActorRepairUtilBox& action, float time)
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            action.m_RunMatPosAnim.Run(Glacier::TIMETYPE(time), matrix.data, position.Get(), -1.0f);
            action.m_pUtilBoxLid->SetMatPos(matrix, position);
            action.m_bLidOpen = false;
        }
    }

    ZHM3ActorPunch::ZHM3ActorPunch(ZHM3Actor* pActor)
        : Glacier::ZLnkAction(ACTION_PUNCH)
        , m_pActor(pActor)
    {
    }

    ZHM3ActorPunch::ZHM3ActorPunch(ZHM3Actor* pActor, bool bIsRight,
        Glacier::Animation::Header* pAnimPunch, int32_t iCallBackFrame)
        : Glacier::ZLnkAction(ACTION_PUNCH)
        , m_pAnimPunch(pAnimPunch)
        , m_pActor(pActor)
        , m_bIsRight(bIsRight)
        , m_iCallBackFrame(iCallBackFrame)
    {
        ZASSERT(m_pAnimPunch != nullptr);
    }

    bool ZHM3ActorPunch::Execute()
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (hitman && hitman->IsInElevator())
            return false;
        const int control = m_bIsRight ? 0x8001 : 1;
        const float endFrame = static_cast<float>(m_pAnimPunch->m_Frames - 1);
        Glacier::Animation::ActiveAnimation* active = PlayActionAnimation(m_pActor, m_pAnimPunch, control, endFrame);
        if (!active)
            return false;
        AddActionCallback(m_pActor, active, static_cast<float>(m_iCallBackFrame));
        return true;
    }

    bool ZHM3ActorPunch::CallBack()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        const int bone = m_bIsRight ? m_pActor->RHandBoneIndex() : m_pActor->LHandBoneIndex();
        m_pActor->GetBoneMatPos(&matrix, &position, bone);
        m_pActor->GetRootMatPos(matrix, position);
        DispatchBoxHits(m_pActor, matrix, position, Glacier::ZVector3{10.0f, 10.0f, 10.0f},
            [this](Glacier::ZGEOM* target, int collision)
            {
                PlayPunchSound(m_pActor);
                BiteAttack(target, collision);
            });
        return false;
    }

    const char* ZHM3ActorPunch::Name() const { return "ZHM3ActorPunch"; }
    bool ZHM3ActorPunch::SupportsLoadSave() { return MatchesAction(*this, ACTION_PUNCH, "ZHM3ActorPunch"); }
    int ZHM3ActorPunch::BiteAttack(Glacier::ZGEOM* pTarget, int value) { return SendBiteAttack(m_pActor, pTarget, value); }

    void ZHM3ActorPunch::LoadSave(Glacier::ISerializerStream& stream, bool bSaving)
    {
        Glacier::ZLnkAction::LoadSave(stream, bSaving);
        ExchangeGeom(stream, "pActor", m_pActor);
        stream.Exchange("m_pAnimPunch", m_pAnimPunch);
        stream.Exchange("m_bIsRight", m_bIsRight);
        stream.Exchange("m_iCallBackFrame", m_iCallBackFrame);
    }

    ZHM3ActorActionPushed::ZHM3ActorActionPushed(ZHM3Actor* pActor, Glacier::Animation::Header* pAnimPushed)
        : Glacier::ZLnkAction(ACTION_PUSHED)
        , m_pAnimPushed(pAnimPushed)
        , m_bSpecialAnim(false)
        , m_bUseMirroredAnim(false)
        , m_bPushedFromHSMode(false)
        , m_pActor(pActor)
        , m_pActiveAnim(nullptr)
        , m_iNrOfFrames(0)
        , m_bUnconsciousOnExit(false)
        , m_AnimId(0)
        , m_iPushDirection(2)
        , m_fAssailantAngle(0.0f)
        , m_bFallFar(false)
        , m_bHitRail(false)
        , m_bStopCheckingForCollision(false)
        , m_pPushOverRailAnim(nullptr)
        , m_mPushOverRailMat()
        , m_vPushOverRailPos()
        , m_mColiBoxMat()
        , m_vColiBoxPos()
        , m_vColiBoxSize()
        , m_iColiBoxStripCount(0)
    {
        ZASSERT(m_pActor != nullptr);
        m_mPushOverRailMat.Reset();
        m_mColiBoxMat.Reset();
    }

    bool ZHM3ActorActionPushed::Execute()
    {
        if (!m_pAnimPushed)
            return true;
        m_iNrOfFrames = m_pAnimPushed->m_Frames - 1;
        const int control = m_bUseMirroredAnim ? 0x8001 : 1;
        m_pActiveAnim = PlayActionAnimation(m_pActor, m_pAnimPushed, control, static_cast<float>(m_iNrOfFrames));
        if (!m_pActiveAnim)
            return false;
        m_AnimId = static_cast<uint32_t>(m_pActiveAnim->sequenceId);
        AddActionCallback(m_pActor, m_pActiveAnim, static_cast<float>(m_iNrOfFrames));
        return true;
    }

    bool ZHM3ActorActionPushed::CallBack()
    {
        if ((m_bSpecialAnim || (m_iPushDirection == 3 && !m_bFallFar)) && !m_bStopCheckingForCollision)
        {
            m_bStopCheckingForCollision = true;
            return true;
        }
        if (!m_bFallFar)
            return false;
        return m_bHitRail;
    }

    bool ZHM3ActorActionPushed::Update()
    {
        if (!m_pActor->IsAnimationRunning(m_AnimId))
            return false;
        if (m_bStopCheckingForCollision)
        {
            if (!m_bSpecialAnim)
                return true;
            m_bUnconsciousOnExit = true;
            m_iPushDirection = 3;
            return false;
        }
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pActor->GetActorRootTM(matrix.data, position.Get());
        if (!m_bFallFar)
        {
            const float oldHeight = position.y;
            m_pActor->SetShootIntoGround(true);
            m_pActor->ShootIntoGround(position.Get(), true, true);
            if (position.y - oldHeight < 30.0f)
                m_pActor->SetActorRootTM(matrix.data, position.Get());
        }
        m_bUnconsciousOnExit = CheckPushedBodyCollision(*this);
        if (m_bHitRail && (m_bUnconsciousOnExit ||
            Glacier::vdist(position.Get(), m_vPushOverRailPos.Get()) < 30.0f))
        {
            m_bStopCheckingForCollision = true;
            const int control = m_bUseMirroredAnim ? 0x8001 : 1;
            m_pActiveAnim = PlayActionAnimation(m_pActor, m_pPushOverRailAnim, control,
                static_cast<float>(m_pPushOverRailAnim->m_Frames - 1));
            m_pActor->SetActiveAnimDestination(m_mPushOverRailMat.data, m_vPushOverRailPos.Get(), 8.0f);
            if (m_pActiveAnim)
            {
                m_AnimId = m_pActiveAnim->sequenceId;
                m_bUnconsciousOnExit = false;
            }
            return true;
        }
        return !m_bUnconsciousOnExit;
    }

    void ZHM3ActorActionPushed::Terminate()
    {
        // PC 0x6401F0: obstruction can either knock the actor out or pacify/reposition him.
        if ((m_bUnconsciousOnExit && m_iPushDirection == 3) || m_bSpecialAnim)
        {
            const float frame = m_pActiveAnim ? m_pActiveAnim->frame : 0.0f;
            m_pActor->StopAllAnims(false);
            if (m_bSpecialAnim || frame > 11.0f || m_pActor->GetHitpoints() < 5.0f || m_pActor->IsInElevator())
            {
                m_pActor->m_vLastHitPos.Reset();
                m_pActor->m_vLastHitDir.Reset();
                m_pActor->m_fLastHitForce = 0.0f;
                m_pActor->SendCommand(static_cast<Glacier::ZMSGID>(2349), nullptr, nullptr);
            }
            else
            {
                Glacier::ZMat3x3 matrix;
                Glacier::ZVector3 position;
                m_pActor->GetRootTM(matrix, position);
                const auto& oldPosition = m_pActor->m_Entity.GetPosition();
                if (Glacier::vdist(position.Get(), oldPosition.Get()) <= 0.0f)
                    Glacier::vaddscalar(position.Get(), position.Get(), matrix.data, 20.0f);
                else
                    position = oldPosition;
                m_pActor->MoveToMatPos(matrix.data, position.Get());
                m_pActor->TakeDamage(4.0f);
                const char* animation = "/CloseCombat/Pacify_Ambient_01";
                m_pActor->SendCommand(static_cast<Glacier::ZMSGID>(2351), &animation, nullptr);
            }
        }
        else if (m_bFallFar)
            m_pActor->ActivateRagdollNextFrame();
        else
        {
            m_pActor->StopAllAnims(false);
            m_pActor->SendCommand(static_cast<Glacier::ZMSGID>(2374), nullptr, nullptr);
        }
    }

    const char* ZHM3ActorActionPushed::Name() const { return "ZHM3ActorActionPushed"; }
    bool ZHM3ActorActionPushed::SupportsLoadSave() { return MatchesAction(*this, ACTION_PUSHED, "ZHM3ActorActionPushed"); }

    void ZHM3ActorActionPushed::LoadSave(Glacier::ISerializerStream& stream, bool bSaving)
    {
        Glacier::ZLnkAction::LoadSave(stream, bSaving);
        ExchangeGeom(stream, "pActor", m_pActor);
        ExchangeActiveAnimation(stream, m_pActor, m_pActiveAnim);
        stream.Exchange("dir", m_iPushDirection);
        stream.Exchange("m_pAnimPushed", m_pAnimPushed);
        stream.Exchange("m_bSpecialAnim", m_bSpecialAnim);
        stream.Exchange("m_bUseMirroredAnim", m_bUseMirroredAnim);
        stream.Exchange("m_bPushedFromHSMode", m_bPushedFromHSMode);
        stream.Exchange("m_iNrOfFrames", m_iNrOfFrames);
        stream.Exchange("m_bUnconsciousOnExit", m_bUnconsciousOnExit);
        stream.Exchange("m_AnimId", m_AnimId);
        stream.Exchange("m_fAssailantAngle", m_fAssailantAngle);
        stream.Exchange("m_bFallFar", m_bFallFar);
        stream.Exchange("m_bHitRail", m_bHitRail);
        stream.Exchange("m_bStopCheckingForCollision", m_bStopCheckingForCollision);
        stream.Exchange("m_pPushOverRailAnim", m_pPushOverRailAnim);
        stream.ExchangeArray("m_mPushOverRailMat", m_mPushOverRailMat.data, 9);
        stream.ExchangeArray("m_vPushOverRailPos", &m_vPushOverRailPos.x, 3);
        stream.ExchangeArray("m_mColiBoxMat", m_mColiBoxMat.data, 9);
        stream.ExchangeArray("m_vColiBoxPos", &m_vColiBoxPos.x, 3);
        stream.ExchangeArray("m_vColiBoxSize", &m_vColiBoxSize.x, 3);
        stream.Exchange("m_iColiBoxStripCount", m_iColiBoxStripCount);
        stream.ExchangeRaw("m_aColiData", m_aColiData, sizeof(m_aColiData));
    }

    ZHM3ActorStrangleInElevator::ZHM3ActorStrangleInElevator(ZHM3Actor* pActor)
        : Glacier::ZLnkAction(ACTION_ELEVATOR)
        , m_pActor(pActor)
        , m_pHeadAnim(nullptr)
        , m_pFeetAnim(nullptr)
        , m_nCounter(0)
        , m_fTimer(-1.0f)
        , m_vFrom()
        , m_vTo()
        , m_vLHItemPos()
        , m_vRHItemPos()
        , m_mLHItemMat()
        , m_mRHItemMat()
        , m_pLHItem(nullptr)
        , m_pRHItem(nullptr)
        , m_pGroup(nullptr)
        , m_bItemsDropped(false)
        , m_pHatch(nullptr)
    {
        m_mLHItemMat.Reset();
        m_mRHItemMat.Reset();
    }

    bool ZHM3ActorStrangleInElevator::Execute()
    {
        ZASSERT(m_pActor != nullptr);
        m_pHeadAnim = m_pActor->GetAnimHeaderFromHandleName("/Die/Garotte_01");
        m_pFeetAnim = m_pActor->GetAnimHeaderFromHandleName("/Die/Die_Elevator");
        ZASSERT(m_pHeadAnim != nullptr);
        ZASSERT(m_pFeetAnim != nullptr);
        m_pActor->SetMovePoolWeigh(0.0f);
        Glacier::Animation::ActiveAnimation* active = PlayActionAnimation(
            m_pActor, m_pHeadAnim, 1, static_cast<float>(m_pHeadAnim->m_Frames - 1));
        if (!active)
            return false;
        AddActionCallback(m_pActor, active, static_cast<float>(m_pHeadAnim->m_Frames - 1));
        return true;
    }

    bool ZHM3ActorStrangleInElevator::CallBack()
    {
        if (m_nCounter == 0)
        {
            Glacier::Animation::ActiveAnimation* active = PlayActionAnimation(
                m_pActor, m_pFeetAnim, 1, static_cast<float>(m_pFeetAnim->m_Frames - 1));
            AddActionCallback(m_pActor, active, static_cast<float>(m_pFeetAnim->m_Frames - 1));
        }
        else if (m_nCounter == 1)
        {
            m_pActor->SetActorState(Glacier::ZActor::ACTORSTATE_DEAD);
        }
        ++m_nCounter;
        return true;
    }

    bool ZHM3ActorStrangleInElevator::Update()
    {
        if (m_nCounter < 2)
            return true;
        if (m_fTimer == -1.0f)
        {
            m_fTimer = 0.0f;
            return true;
        }
        m_fTimer += Glacier::g_pSysInterface->DeltaFrameTime;
        if (m_fTimer > 0.5f)
            m_bItemsDropped = true;
        return m_fTimer <= 2.0f;
    }

    void ZHM3ActorStrangleInElevator::Terminate()
    {
        m_pActor->SendCommand(static_cast<Glacier::ZMSGID>(2337), nullptr, nullptr);
    }

    const char* ZHM3ActorStrangleInElevator::Name() const { return "ZHM3ActorStrangleInElevator"; }
    bool ZHM3ActorStrangleInElevator::SupportsLoadSave() { return MatchesAction(*this, ACTION_ELEVATOR, "ZHM3ActorStrangleInElevator"); }

    void ZHM3ActorStrangleInElevator::LoadSave(Glacier::ISerializerStream& stream, bool bSaving)
    {
        Glacier::ZLnkAction::LoadSave(stream, bSaving);
        ExchangeGeom(stream, "pActor", m_pActor);
        ExchangeGeom(stream, "pItem", m_pLHItem);
        ExchangeGeom(stream, "pItem", m_pRHItem);
        ExchangeGeom(stream, "pGroup", m_pGroup);
        stream.Exchange("m_pHeadAnim", m_pHeadAnim);
        stream.Exchange("m_pFeetAnim", m_pFeetAnim);
        stream.Exchange("m_nCounter", m_nCounter);
        stream.Exchange("m_fTimer", m_fTimer);
        stream.ExchangeArray("m_vFrom", &m_vFrom.x, 3);
        stream.ExchangeArray("m_vTo", &m_vTo.x, 3);
        stream.ExchangeArray("m_vLHItemPos", &m_vLHItemPos.x, 3);
        stream.ExchangeArray("m_vRHItemPos", &m_vRHItemPos.x, 3);
        stream.ExchangeArray("m_mLHItemMat", m_mLHItemMat.data, 9);
        stream.ExchangeArray("m_mRHItemMat", m_mRHItemMat.data, 9);
        stream.Exchange("m_bItemsDropped", m_bItemsDropped);
        ExchangeGeom(stream, "m_pHatch", m_pHatch);
    }

    ZHM3ActorBite::ZHM3ActorBite(ZHM3Actor* pActor)
        : Glacier::ZLnkAction(ACTION_BITE), m_pActor(pActor), m_pAnimBite(nullptr), m_fDamage(0.0f),
          m_fCallbackFrame(0.0f), m_vPos(), m_mMat()
    {
        m_mMat.Reset();
    }

    ZHM3ActorBite::ZHM3ActorBite(ZHM3Actor* pActor, Glacier::Animation::Header* pAnimBite,
        float fDamage, float fCallbackFrame, const Glacier::ZVector3& vPos, const Glacier::ZMat3x3& mMat)
        : Glacier::ZLnkAction(ACTION_BITE), m_pActor(pActor), m_pAnimBite(pAnimBite), m_fDamage(fDamage),
          m_fCallbackFrame(fCallbackFrame), m_vPos(vPos), m_mMat(mMat)
    {
        ZASSERT(m_pAnimBite != nullptr);
    }

    bool ZHM3ActorBite::Execute()
    {
        Glacier::Animation::ActiveAnimation* active = m_pActor->ActivateAnimSegment(
            m_pAnimBite, 1, 0.0f, static_cast<float>(m_pAnimBite->m_Frames - 1), 1.0f);
        AddActionCallback(m_pActor, active, m_fCallbackFrame);
        m_pActor->SetActiveAnimDestination(m_mMat.data, &m_vPos.x, m_fCallbackFrame);
        return true;
    }

    bool ZHM3ActorBite::CallBack()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pActor->GetBoneMatPos(&matrix, &position, m_pActor->HeadBoneIndex());
        position.x -= 15.0f;
        m_pActor->GetRootMatPos(matrix, position);
        DispatchBoxHits(m_pActor, matrix, position, Glacier::ZVector3{40.0f, 10.0f, 10.0f},
            [this](Glacier::ZGEOM* target, int collision)
            {
                SendBiteAttack(m_pActor, target, collision, m_fDamage);
            });
        return false;
    }
    const char* ZHM3ActorBite::Name() const { return "ZHM3ActorBite"; }
    bool ZHM3ActorBite::SupportsLoadSave() { return MatchesAction(*this, ACTION_BITE, "ZHM3ActorBite"); }
    void ZHM3ActorBite::LoadSave(Glacier::ISerializerStream& stream, bool bSaving)
    {
        Glacier::ZLnkAction::LoadSave(stream, bSaving);
        ExchangeGeom(stream, "pActor", m_pActor);
        stream.Exchange("m_pAnimBite", m_pAnimBite);
        stream.Exchange("m_fDamage", m_fDamage);
        stream.Exchange("m_fCallbackFrame", m_fCallbackFrame);
        stream.ExchangeArray("m_vPos", &m_vPos.x, 3);
        stream.ExchangeArray("m_mMat", m_mMat.data, 9);
    }

    ZHM3WardenRemovesCIAAgent::ZHM3WardenRemovesCIAAgent(ZHM3Actor* pCIAActor)
        : Glacier::ZLnkAction(ACTION_REMOVE_CIA), m_pWarden(nullptr), m_pCIAActor(pCIAActor), m_pBed(nullptr),
          m_pCellDoor(nullptr), m_pElevatorDoor(nullptr), m_pEvCamPos1(nullptr), m_pEvCamPos2(nullptr),
          m_nEvCamId(0), m_pBedObstacle(nullptr), m_pRemoveAgent1(nullptr), m_pRemoveAgent2(nullptr), m_pCIAAnim1(nullptr),
          m_pCIAAnim2(nullptr), m_vPosWarden1(), m_vPosWarden2(), m_vPosCIA1(), m_vPosCIA2(), m_nCounter(0)
    {
        ZASSERT(static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetCurrentLevelNum() == 3);
        ZASSERT(m_pCIAActor != nullptr);
    }

    bool ZHM3WardenRemovesCIAAgent::Execute()
    {
        ZASSERT(m_pWarden != nullptr);
        m_pWarden->SetMovePoolWeigh(0.0f);
        m_pCIAActor->SetMovePoolWeigh(0.0f);
        PlayActionAnimation(m_pWarden, m_pRemoveAgent1, 3, 110.0f);
        Glacier::Animation::ActiveAnimation* active = PlayActionAnimation(m_pCIAActor, m_pCIAAnim1, 3, 110.0f);
        AddActionCallback(m_pCIAActor, active, 110.0f);
        ++m_nCounter;
        if (m_pElevatorDoor)
        {
            m_pElevatorDoor->MakeDynamic(true);
            m_pElevatorDoor->SetAutoRoomAssign(true);
        }
        return true;
    }

    bool ZHM3WardenRemovesCIAAgent::CallBack()
    {
        switch (m_nCounter)
        {
        case 1:
        {
            auto* active = PlayActionAnimation(m_pCIAActor, m_pCIAAnim2, 1, 199.0f);
            AddActionCallback(m_pCIAActor, active, 12.0f);
            AddActionCallback(m_pCIAActor, active, 72.0f);
            AddActionCallback(m_pCIAActor, active, 199.0f);
            ++m_nCounter;
            return true;
        }
        case 2:
            ++m_nCounter;
            return true;
        case 3:
            PlayActionAnimation(m_pWarden, m_pRemoveAgent2, 3, 127.0f);
            ++m_nCounter;
            return true;
        case 4:
            return false;
        default:
            return true;
        }
    }

    bool ZHM3WardenRemovesCIAAgent::Update()
    {
        // PC 0x642D80 moves the bed with CIA bone 1, not the elevator door.
        Glacier::ZMat3x3 boneMatrix;
        Glacier::ZVector3 position;
        m_pCIAActor->GetBoneMatPos(&boneMatrix, &position, 1);
        m_pCIAActor->GetRootMatPos(boneMatrix, position);
        Glacier::ZMat3x3 matrix;
        matrix.SetRow(0, Glacier::ZVector3(boneMatrix.data));
        matrix.SetRow(1, Glacier::ZVector3(0.0f, 1.0f, 0.0f));
        Glacier::vcross(matrix.data + 6, matrix.data + 3, matrix.data);
        const Glacier::ZVector3 rotation(0.0f, 1.8325958f, 0.0f);
        Glacier::vrot(matrix.data + 6, rotation.Get());
        Glacier::vrot(matrix.data + 3, rotation.Get());
        Glacier::vrot(matrix.data, rotation.Get());
        position.y = -500.0f;
        m_pBed->SetRootTM(matrix, position);

        // PC 0x641160: resolve the mission's bed obstacle lazily after load.
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (!m_pBedObstacle)
        {
            ZASSERT(game->m_LevelLinking.GetCurrentLevelNum() == 3);
            m_pBedObstacle = static_cast<ZHM3LevelControlM04*>(game->m_LevelControl)->m_pObstacle;
            ZASSERT(m_pBedObstacle != nullptr);
        }
        if (m_pBedObstacle)
        {
            m_pBed->GetRootTM(matrix, position);
            m_pBedObstacle->m_Dir.x = matrix.data[0];
            m_pBedObstacle->m_Dir.y = matrix.data[2];
            Glacier::g_pSysInterface->m_pEngineData->m_pPathfinder4Data->AddObstacle(m_pBedObstacle, position);
        }
        return true;
    }

    void ZHM3WardenRemovesCIAAgent::Terminate()
    {
        if (m_nEvCamId != -1)
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pEventCamera->PopEventById(m_nEvCamId);
    }

    const char* ZHM3WardenRemovesCIAAgent::Name() const { return "ZHM3WardenRemovesCIAAgent"; }
    bool ZHM3WardenRemovesCIAAgent::SupportsLoadSave() { return MatchesAction(*this, ACTION_REMOVE_CIA, "ZHM3WardenRemovesCIAAgent"); }
    void ZHM3WardenRemovesCIAAgent::LoadSave(Glacier::ISerializerStream& stream, bool bSaving)
    {
        Glacier::ZLnkAction::LoadSave(stream, bSaving);
        ExchangeGeom(stream, "pActor", m_pWarden);
        ExchangeGeom(stream, "pActor", m_pCIAActor);
        ZASSERT(static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.GetCurrentLevelNum() == 3);
        m_pBedObstacle = nullptr;
        ExchangeGeom(stream, "m_pBed", m_pBed);
        ExchangeGeom(stream, "m_pCellDoor", m_pCellDoor);
        ExchangeGeom(stream, "m_pElevatorDoor", m_pElevatorDoor);
        ExchangeGeom(stream, "m_pEvCamPos1", m_pEvCamPos1);
        ExchangeGeom(stream, "m_pEvCamPos2", m_pEvCamPos2);
        stream.Exchange("m_nEvCamId", m_nEvCamId);
        stream.Exchange("m_pRemoveAgent1", m_pRemoveAgent1);
        stream.Exchange("m_pRemoveAgent2", m_pRemoveAgent2);
        stream.Exchange("m_pCIAAnim1", m_pCIAAnim1);
        stream.Exchange("m_pCIAAnim2", m_pCIAAnim2);
        stream.ExchangeArray("m_vPosWarden1", &m_vPosWarden1.x, 3);
        stream.ExchangeArray("m_vPosWarden2", &m_vPosWarden2.x, 3);
        stream.ExchangeArray("m_vPosCIA1", &m_vPosCIA1.x, 3);
        stream.ExchangeArray("m_vPosCIA2", &m_vPosCIA2.x, 3);
        stream.Exchange("m_nCounter", m_nCounter);
    }

    ZHM3ActorRepairUtilBox::ZHM3ActorRepairUtilBox(ZHM3Actor* pActor)
        : Glacier::ZLnkAction(ACTION_REPAIR_BOX), m_pActor(pActor),
          m_RunMatPosAnim(), m_pUtilBoxLid(nullptr), m_bAntennaBox(false), m_nCounter(0),
          m_fAnimTime(0.0f), m_fOpenLidTime(1.52f), m_fCloseLidTime(1.28f), m_bLidOpen(false),
          m_bEffectShot(false), m_AnimId(0)
    {
        ZASSERT(m_pActor != nullptr);
    }

    bool ZHM3ActorRepairUtilBox::Execute()
    {
        // PC 0x642F10, with lid tests from 0x641420 and destination from 0x641220.
        for (auto* child = static_cast<Glacier::ZGROUP*>(m_pUtilBox)->FirstChild(); child; child = child->Next())
        {
            if (child->GetGeom()->FindEvent("MatPosAnim"))
            {
                m_pUtilBoxLid = child->GetGeom();
                break;
            }
        }
        ZASSERT(m_pUtilBoxLid != nullptr);
        for (auto* child = static_cast<Glacier::ZGROUP*>(m_pUtilBoxLid)->FirstChild(); child; child = child->Next())
        {
            auto* geom = child->GetGeom();
            if ((ContainsName(geom->Name(), "Power") || ContainsName(geom->Name(), "Antenna")) &&
                !child->IsHidden() && ContainsName(geom->Name(), "Antenna"))
                m_bAntennaBox = true;
        }
        auto* chunk = m_pUtilBoxLid->GetChunkData(1262836051);
        ZASSERT(chunk != nullptr);
        m_RunMatPosAnim.Create(chunk, Glacier::TIMETYPE(0), false, 25.0f);

        Glacier::ZMat3x3 lidMatrix, closedMatrix, openMatrix;
        Glacier::ZVector3 lidPosition, closedPosition, openPosition;
        m_pUtilBoxLid->GetMatPos(lidMatrix, lidPosition);
        m_RunMatPosAnim.Run(Glacier::TIMETYPE(m_fCloseLidTime), closedMatrix.data, closedPosition.Get(), -1.0f);
        m_RunMatPosAnim.Run(Glacier::TIMETYPE(m_fOpenLidTime), openMatrix.data, openPosition.Get(), -1.0f);
        Glacier::ZVector3 lidDirection(lidMatrix.data + 6);
        Glacier::ZVector3 closedDirection(closedMatrix.data + 6);
        Glacier::ZVector3 openDirection(openMatrix.data + 6);
        Glacier::vnorm(lidDirection);
        Glacier::vnorm(closedDirection);
        Glacier::vnorm(openDirection);
        m_bLidOpen = Glacier::vdot(openDirection.Get(), lidDirection.Get()) >=
            Glacier::vdot(closedDirection.Get(), lidDirection.Get());

        Glacier::ZVector3 actorPosition;
        m_pActor->GetRootPoint(actorPosition);
        Glacier::ZVector3 center;
        m_pUtilBox->GetCen(center);
        m_pUtilBox->GetRootPoint(center);
        Glacier::ZVector3 destination(0.0f, 0.0f, m_bLidOpen ? -87.0f : -77.0f);
        m_pUtilBox->GetRootPoint(destination);
        Glacier::ZVector3 direction;
        Glacier::vsub(direction, center, destination);
        direction.y = 0.0f;
        Glacier::vnorm(direction);
        Glacier::vneg(direction);
        Glacier::ZMat3x3 matrix;
        matrix.SetRow(0, direction);
        matrix.SetRow(1, Glacier::ZVector3(0.0f, 1.0f, 0.0f));
        Glacier::vcross(matrix.data + 6, matrix.data + 3, matrix.data);
        destination.y = actorPosition.y;
        if (m_bLidOpen)
        {
            const Glacier::ZVector3 rotation(0.0f, -0.52359879f, 0.0f);
            Glacier::vrot(matrix.data + 6, rotation.Get());
            Glacier::vrot(matrix.data + 3, rotation.Get());
            Glacier::vrot(matrix.data, rotation.Get());
            m_pActiveAnim = m_pActor->ActivateAnimSegment(m_pAnim, 1, 27.0f, 226.0f, 1.0f);
            m_pActor->SetActiveAnimDestination(matrix.data, destination.Get(), 32.0f);
            ++m_nCounter;
        }
        else
        {
            m_pActiveAnim = m_pActor->ActivateAnim(m_pAnim, 1);
            AddActionCallback(m_pActor, m_pActiveAnim, 13.0f, false);
            m_pActor->SetActiveAnimDestination(matrix.data, destination.Get(), 5.0f);
        }
        if (!m_pActiveAnim)
            return false;
        m_AnimId = m_pActiveAnim->sequenceId;
        AddActionCallback(m_pActor, m_pActiveAnim, 190.0f, false);
        AddActionCallback(m_pActor, m_pActiveAnim, 226.0f, false);
        return true;
    }

    bool ZHM3ActorRepairUtilBox::CallBack()
    {
        if (m_nCounter == 0)
        {
            m_fAnimTime = m_fCloseLidTime;
            m_nCounter = 1;
            return true;
        }
        if (m_nCounter == 1)
        {
            SetUtilBoxSwitches(*this);
            ++m_nCounter;
            m_fAnimTime = m_fOpenLidTime;
            return true;
        }
        return false;
    }

    bool ZHM3ActorRepairUtilBox::Update()
    {
        // PC 0x643B70 does nothing once this animation is no longer running.
        if (!m_pActor->IsAnimationRunning(static_cast<int>(m_AnimId)))
            return true;
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        if (m_nCounter == 1 && m_fAnimTime != 0.0f)
        {
            m_bLidOpen = true;
            m_RunMatPosAnim.Run(Glacier::TIMETYPE(m_fAnimTime), matrix.data, position.Get(), -1.0f);
            m_pUtilBoxLid->SetMatPos(matrix, position);
            m_fAnimTime += Glacier::g_pSysInterface->DeltaFrameTime;
            if (m_fAnimTime >= m_fOpenLidTime)
            {
                m_fAnimTime = 0.0f;
                m_pActor->SendCommand(static_cast<Glacier::ZMSGID>(2157), nullptr, nullptr);
            }
        }
        if (m_nCounter == 2 && m_fAnimTime != 0.0f)
        {
            m_bLidOpen = false;
            m_RunMatPosAnim.Run(Glacier::TIMETYPE(m_fAnimTime), matrix.data, position.Get(), -1.0f);
            m_pUtilBoxLid->SetMatPos(matrix, position);
            m_fAnimTime -= Glacier::g_pSysInterface->DeltaFrameTime;
            if (m_fAnimTime <= m_fCloseLidTime)
                m_fAnimTime = 0.0f;
        }
        if (m_pActiveAnim && m_pActiveAnim->frame > 120.0f && !m_bEffectShot)
        {
            m_bEffectShot = true;
            for (auto* child = static_cast<Glacier::ZGROUP*>(m_pUtilBox)->FirstChild(); child; child = child->Next())
            {
                auto* geom = child->GetGeom();
                if (geom->IsDerivedFrom<Glacier::ZParticleEmitter>() || geom->FindEvent("ParamAnim"))
                {
                    const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                        "Activate", 0, __FILE__, __LINE__);
                    geom->SendCommand(message, nullptr, nullptr);
                }
            }
        }
        return true;
    }

    void ZHM3ActorRepairUtilBox::Terminate()
    {
        if (m_nCounter == 1)
            SetUtilBoxLid(*this, m_fOpenLidTime);
        else if (m_nCounter >= 2)
        {
            SetUtilBoxLid(*this, m_fCloseLidTime);
            const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                "ActionShow", 0, __FILE__, __LINE__);
            m_pUtilBox->SendCommand(message, nullptr, nullptr);
            Glacier::ZREF box = m_pUtilBox->GetRef();
            m_pActor->SendCommand(static_cast<Glacier::ZMSGID>(2156), &box, nullptr);
            static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl->OnUtilBoxRepaired(m_pUtilBox);
        }
    }

    const char* ZHM3ActorRepairUtilBox::Name() const { return "ZHM3ActorRepairUtilBox"; }
    bool ZHM3ActorRepairUtilBox::SupportsLoadSave() { return MatchesAction(*this, ACTION_REPAIR_BOX, "ZHM3ActorRepairUtilBox"); }
    void ZHM3ActorRepairUtilBox::LoadSave(Glacier::ISerializerStream& stream, bool bSaving)
    {
        Glacier::ZLnkAction::LoadSave(stream, bSaving);
        ExchangeGeom(stream, "pActor", m_pActor);
        ExchangeActiveAnimation(stream, m_pActor, m_pActiveAnim);
        ExchangeGeom(stream, "m_pUtilBoxLid", m_pUtilBoxLid);
        ZASSERT(m_pUtilBoxLid != nullptr);
        if (bSaving)
            m_RunMatPosAnim.SaveObject(static_cast<Glacier::IOutputSerializerStream&>(stream));
        else
        {
            auto* chunk = m_pUtilBoxLid->GetChunkData(1262836051);
            ZASSERT(chunk != nullptr);
            m_RunMatPosAnim.Create(chunk, Glacier::TIMETYPE(0), false, 25.0f);
            m_RunMatPosAnim.LoadObject(static_cast<Glacier::IInputSerializerStream&>(stream));
        }
        stream.Exchange("m_pAnim", m_pAnim);
        ExchangeGeom(stream, "m_pUtilBox", m_pUtilBox);
        stream.Exchange("m_bAntennaBox", m_bAntennaBox);
        stream.Exchange("m_nCounter", m_nCounter);
        stream.Exchange("m_fAnimTime", m_fAnimTime);
        stream.Exchange("m_fOpenLidTime", m_fOpenLidTime);
        stream.Exchange("m_fCloseLidTime", m_fCloseLidTime);
        stream.Exchange("m_bLidOpen", m_bLidOpen);
        stream.Exchange("m_bEffectShot", m_bEffectShot);
        stream.Exchange("m_AnimId", m_AnimId);
    }

    ZHM3ActorMoveChair::ZHM3ActorMoveChair(ZHM3Actor* pActor)
        : Glacier::ZLnkAction(ACTION_MOVE_CHAIR), m_pActor(pActor), m_pAnim(nullptr), m_pChair(nullptr),
          m_bReset(false), m_vChairResetPos(), m_vPosOffset()
    {
    }

    bool ZHM3ActorMoveChair::Execute()
    {
        ZASSERT(m_pAnim != nullptr);
        ZASSERT(m_pChair != nullptr);
        Glacier::ZVector3 actorPos;
        Glacier::ZVector3 chairPos;
        m_pActor->GetRootPoint(actorPos);
        m_pChair->GetRootPoint(chairPos);
        Glacier::vsub(m_vPosOffset, chairPos, actorPos);
        Glacier::Animation::ActiveAnimation* active = m_pActor->ActivateAnim(m_pAnim, 1);
        AddActionCallback(m_pActor, active, static_cast<float>(m_pAnim->m_Frames - 1));
        return true;
    }

    bool ZHM3ActorMoveChair::CallBack()
    {
        if (m_bReset)
            m_pChair->SetPos(m_vChairResetPos);
        Glacier::ScriptSendCommand(m_pActor, static_cast<Glacier::ZMSGID>(2132), nullptr);
        return false;
    }

    bool ZHM3ActorMoveChair::Update()
    {
        Glacier::ZVector3 position;
        m_pActor->GetRootPoint(position);
        position += m_vPosOffset;
        m_pChair->SetPos(position);
        return true;
    }

    const char* ZHM3ActorMoveChair::Name() const { return "ZHM3ActorMoveChair"; }
    bool ZHM3ActorMoveChair::SupportsLoadSave() { return MatchesAction(*this, ACTION_MOVE_CHAIR, "ZHM3ActorMoveChair"); }
    void ZHM3ActorMoveChair::LoadSave(Glacier::ISerializerStream& stream, bool bSaving)
    {
        Glacier::ZLnkAction::LoadSave(stream, bSaving);
        ExchangeGeom(stream, "pGeom", m_pActor);
        ZASSERT(m_pActor != nullptr);
        stream.Exchange("m_pAnim", m_pAnim);
        ExchangeGeom(stream, "m_pChair", m_pChair);
        stream.Exchange("m_bReset", m_bReset);
        stream.ExchangeArray("m_vChairResetPos", &m_vChairResetPos.x, 3);
        stream.ExchangeArray("m_vPosOffset", &m_vPosOffset.x, 3);
    }

    ZHM3ActorAttackWithStunGun::ZHM3ActorAttackWithStunGun(ZHM3Actor* pActor)
        : Glacier::ZLnkAction(ACTION_STUN_GUN), m_pAnim(nullptr), m_pActor(pActor), m_bHitHitman(false)
    {
        ZASSERT(m_pActor != nullptr);
    }

    bool ZHM3ActorAttackWithStunGun::Execute()
    {
        auto* hitman = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Hitman3;
        if (hitman && hitman->IsInElevator())
            return false;
        if (!m_pActor)
            return false;
        ZASSERT(m_pAnim != nullptr);
        Glacier::Animation::ActiveAnimation* active = m_pActor->ActivateAnim(m_pAnim, 1);
        if (!active)
            return false;
        AddActionCallback(m_pActor, active, 14.0f);
        return true;
    }

    bool ZHM3ActorAttackWithStunGun::CallBack()
    {
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pActor->GetBoneMatPos(&matrix, &position, m_pActor->RHandBoneIndex());
        m_pActor->GetRootMatPos(matrix, position);
        DispatchBoxHits(m_pActor, matrix, position, Glacier::ZVector3{10.0f, 10.0f, 10.0f},
            [this](Glacier::ZGEOM* target, int collision)
            {
                if (target->IsDerivedFrom<ZHitman3>())
                    m_bHitHitman = true;
                BiteAttack(target, collision);
            });
        return false;
    }

    void ZHM3ActorAttackWithStunGun::Terminate()
    {
        bool hitHitman = m_bHitHitman;
        m_pActor->SendCommand(static_cast<Glacier::ZMSGID>(2174), &hitHitman, nullptr);
    }

    const char* ZHM3ActorAttackWithStunGun::Name() const { return "ZHM3ActorAttackWithStunGun"; }
    bool ZHM3ActorAttackWithStunGun::SupportsLoadSave() { return MatchesAction(*this, ACTION_STUN_GUN, "ZHM3ActorAttackWithStunGun"); }
    int ZHM3ActorAttackWithStunGun::BiteAttack(Glacier::ZGEOM* pTarget, int value) { return SendBiteAttack(m_pActor, pTarget, value); }
    void ZHM3ActorAttackWithStunGun::LoadSave(Glacier::ISerializerStream& stream, bool bSaving)
    {
        Glacier::ZLnkAction::LoadSave(stream, bSaving);
        ExchangeGeom(stream, "pActor", m_pActor);
        stream.Exchange("m_pAnim", m_pAnim);
        stream.Exchange("m_bHitHitman", m_bHitHitman);
    }
}
