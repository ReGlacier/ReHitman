#include <BloodMoney/Game/ZWheelChairLock.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

#include <cmath>

namespace Hitman
{
    namespace
    {
        // PC 0x4280A0 keeps the length/reciprocal in x87 precision until the float stores.
        void NormalizeWheelAxis(float* axis)
        {
            if (axis[0] == 0.0f && axis[1] == 0.0f && axis[2] == 0.0f)
                return;
            const double length = std::sqrt(static_cast<double>(axis[0]) * axis[0] +
                static_cast<double>(axis[1]) * axis[1] + static_cast<double>(axis[2]) * axis[2]);
            const double inverseLength = 1.0 / length;
            axis[0] = static_cast<float>(axis[0] * inverseLength);
            axis[1] = static_cast<float>(axis[1] * inverseLength);
            axis[2] = static_cast<float>(inverseLength * axis[2]);
        }
    }
    // PC producer 0x5D6D90 initializes only the reference, not the cached pointer/bone id.
    ZWheelChairLock::ZWheelChairLock() : m_rActor(0)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZWheelChairLock::GetProperties() const
    {
        return Info;
    }

    // PC 0x5D6B50.
    void ZWheelChairLock::Init()
    {
        m_pActor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_rActor.GetRef()));
        m_iBoneId = static_cast<uint16_t>(Glacier::g_pSysInterface->m_pEngineData->m_AnimationManager->m_BoneNames.GetId(
            "rocking", 1023));
        m_pActor->m_Flags.m_bRelayShootIntoGroundCB = true;
    }

    // PC 0x5D6BA0 does not forward any command to the base.
    int ZWheelChairLock::Command(Glacier::ZMSGID command, Glacier::ZDATA)
    {
        if (command == kDeactivateFrameUpdate)
            DeactivateFrameUpdate();
        return 0;
    }

    // PC 0x5D6BD0 preserves the parent position and projects its forward axis onto the ground plane.
    void ZWheelChairLock::SetWheelChairOrientation()
    {
        Glacier::ZVector3 point, direction, hit, normal;
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl->GetShootIntoGroundData(
            point.Get(), direction.Get(), hit.Get(), normal.Get());
        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        m_pActor->BaseGeom()->ParentGroup()->GetRootTM(matrix, position);
        Glacier::vcpy(&matrix.data[3], normal.Get());
        Glacier::vcross(&matrix.data[6], &matrix.data[3], matrix.data);
        Glacier::vcross(matrix.data, &matrix.data[6], &matrix.data[3]);
        NormalizeWheelAxis(&matrix.data[6]);
        NormalizeWheelAxis(matrix.data);
        m_pActor->BaseGeom()->ParentGroup()->SetRootTM(matrix, position);
    }

    // PC 0x5D6C90; the host geometry is the actor locked to the target's rocking bone.
    void ZWheelChairLock::FrameUpdate()
    {
        auto* model = m_pActor->m_Model;
        if (!model || !model->m_BoneIdToIndexLookup)
            return;
        if (m_pActor->GetActorState() == Glacier::ZActor::ACTORSTATE_AWAKE)
            SetWheelChairOrientation();

        const auto boneIndex = model->m_BoneIdToIndexLookup[m_iBoneId];
        const auto& bone = m_pActor->m_pBoneModify->GetBones(m_pActor)[boneIndex];
        auto matrix = bone._Mat;
        auto position = bone._Pos;
        m_pActor->GetRootMatPos(matrix, position);
        auto* host = static_cast<Glacier::ZActor*>(m_pBaseGeom);
        host->SetActorRootTM(matrix.Get(), position.Get());
        host->m_pkBoid->m_Tracker = position;

        // throw away any actor when we're on stairs
        if (m_pActor->IsOnStairs())
            m_pActor->OnPushed(position.Get(), true, false);
    }

    namespace WheelChairLockProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Actor{
            {nullptr, nullptr, 1}, &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            CLASS_PROPERTY(ZWheelChairLock, m_rActor)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZWheelChairLock, ZGEOM, WheelChairLock, 48, 0,
        0x80F3BC, WheelChairLockProperties::Actor, Glacier::ZEventBase, nullptr);
}
