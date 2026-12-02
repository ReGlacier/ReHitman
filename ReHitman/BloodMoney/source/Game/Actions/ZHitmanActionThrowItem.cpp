#include <BloodMoney/Game/Actions/ZHitmanActionThrowItem.h>

#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraConsole.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZKnifeThrower.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZTreeGroup.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Items/ZItemWatch.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/SRigidBodyVelocity.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        int32_t FrameTicks(float seconds) { return static_cast<int32_t>(seconds * 1024.0f); }
        float SecondsNow() { return static_cast<float>(Glacier::g_pSysInterface->FrameTime.secs * 0.0009765625); }
        void Negate(Glacier::ZVector3& vector) { Glacier::vscalar(vector, -1.0f); }
        Glacier::ZVector3 CameraDirection(ZHitman3& hitman)
        {
            auto* cameraGeom = hitman.m_pCameraControl->GetGeom();
            ZASSERT(cameraGeom);
            Glacier::ZVector3 direction(0.0f, 0.0f, 1.0f);
            cameraGeom->GetRootVect(direction);
            return direction;
        }
    }

    // PC 0x606690, native factory allocation 0x74, one appended virtual slot.
    ZHitmanActionThrowItem::ZHitmanActionThrowItem(ZHitman3* hitman)
        : ZHitmanAction(ActionId), m_pThrowHitman(hitman), m_pThrow(nullptr),
          m_pThrowLow(nullptr), m_pTighten(nullptr), m_bLeft(false), m_bEarlyTestDone(false)
    {
    }
    const char* ZHitmanActionThrowItem::Name() const { return "ZHitmanActionThrowItem"; }

    // PC 0x60E990.
    bool ZHitmanActionThrowItem::Execute()
    {
        ZASSERT(m_pThrow);
        m_fStartTime = m_fLastTime = m_fReleaseTime = SecondsNow();
        m_bReleased = m_bThrown = m_bSlipped = false;
        m_nFrames = static_cast<uint32_t>(m_pTighten->m_Frames - 1);
        m_fProgress = 0.0f;
        m_pItem = m_bLeft ? m_pThrowHitman->GetLHandItem() : m_pThrowHitman->GetRHandItem();
        ZASSERT(m_pItem && m_pItem->IsDerivedFrom<Glacier::ZItem>());
        m_pThrowHitman->OnFirstPersonModeForceThirdPersonModeEnter();
        auto* console = m_pThrowHitman->m_pCameraControl->m_pCameraConsole;
        ZASSERT(static_cast<uint32_t>(console->m_nFocalStackCount + 1) <= 5);
        console->m_afFocalLenStack[console->m_nFocalStackCount++] = 150.0f; // PC 0x5DEE40
        ZASSERT(console->m_nFocalStackCount <= 5);
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->SetCrosshair(2, 0xFFFFFFu);
        Glacier::mreset(m_mHand);
        return true;
    }

    // PC 0x60EA70. Progress and per-frame force occupy distinct native stack locals.
    bool ZHitmanActionThrowItem::Update()
    {
        const int32_t now = Glacier::g_pSysInterface->FrameTime.secs;
        const int32_t start = FrameTicks(m_fStartTime);
        if (now < start)
            return true;
        if (!m_bReleased && ((m_pThrowHitman->m_bUseAction && m_pThrowHitman->m_bDropItem) || now == start))
        {
            if (m_pThrowHitman->IsInventoryItemUseBlocked())
                return false;
            const double charge = (now - start) * 0.0009765625
                / (static_cast<double>(m_nFrames) * Glacier::Animation::Header::TIME_SCALE);
            m_fProgress = static_cast<float>(charge);
            if (charge > 1.0)
                m_fProgress = 0.99987793f;
            m_fCharge = m_fProgress;
            m_pThrowHitman->SetBoneFrameBlend(m_pTighten, m_fProgress, 0.0f, false, 0);
            return true;
        }
        if (!m_bReleased)
        {
            m_fProgress = 0.0f;
            m_bReleased = true;
            m_fReleaseTime = SecondsNow();
            const auto direction = CameraDirection(*m_pThrowHitman);
            m_pAnimation = m_pThrowLow && direction.y < -0.2f ? m_pThrowLow : m_pThrow;
            if (m_bLeft)
            {
                ZASSERT(!m_pThrowHitman->GetRHandItem());
                m_pThrowHitman->AttachLHandItem(0);
                m_pThrowHitman->ForceRHandItem(m_pItem, true);
            }
            int32_t index = 0;
            ZASSERT(m_pHitman);
            const int32_t first = Glacier::Animation::instance->GetFrameFromMetaValue(m_pAnimation->m_MetaDataOffset, 1, nullptr);
            ZASSERT(m_pHitman);
            int32_t releaseStart = Glacier::Animation::instance->GetFrameFromMetaValue(m_pAnimation->m_MetaDataOffset, 5, &index) - first;
            ZASSERT(m_pHitman);
            int32_t releaseEnd = Glacier::Animation::instance->GetFrameFromMetaValue(m_pAnimation->m_MetaDataOffset, 5, &index) - first;
            if (releaseEnd < 0)
            {
                releaseEnd = releaseStart;
                releaseStart = releaseStart > 3 ? releaseStart - 3 : 0;
            }
            m_nFrames = static_cast<uint32_t>(m_pAnimation->m_Frames - 1);
            m_fReleaseEnd = static_cast<float>(releaseEnd) / m_nFrames;
            m_fReleaseStart = static_cast<float>(releaseStart) / m_nFrames;
            m_pThrowHitman->StartAnimSound(m_pAnimation->m_SoundIndex, !(m_pAnimation->m_Mask & 8), nullptr, 0.0f, false, 0);
            if (m_pThrowHitman->IsInElevator() && CheckElevatorCollision())
            {
                m_pThrowHitman->SlipRightHandItem(false);
                m_bSlipped = true;
            }
        }
        const float progress = static_cast<float>((now - FrameTicks(m_fReleaseTime)) * 0.0009765625
            / (static_cast<double>(m_nFrames) * Glacier::Animation::Header::TIME_SCALE));
        const float perFrame = Glacier::g_pSysInterface->DeltaFrameTime * 30.0f + 0.125f;
        const bool large = static_cast<int>(m_pItem->GetItemTemplate()->GetItemSize()) == 1;
        const float force = (large ? 4.5f : 6.5f) * m_fCharge * perFrame;
        if (progress >= m_fReleaseStart && !m_bEarlyTestDone && !m_bSlipped)
        {
            m_bEarlyTestDone = true;
            if (CheckEarlyThrowCollision())
                Throw(force);
        }
        if (progress >= m_fReleaseEnd && !m_bThrown && !m_bSlipped)
            Throw(force);
        m_pThrowHitman->SetBoneFrameBlend(m_pAnimation, progress < 1.0f ? progress : 1.0f, 0.0f, false, 0);
        m_pThrowHitman->GetIKBoneMat(m_pThrowHitman->RHandBoneIndex(), m_mHand);
        return progress <= 1.0f;
    }

    // PC 0x6066E0 / camera stack pop 0x5DEE50.
    void ZHitmanActionThrowItem::Terminate()
    {
        auto* console = m_pThrowHitman->m_pCameraControl->m_pCameraConsole;
        ZASSERT(console->m_nFocalStackCount > 0 && console->m_nFocalStackCount <= 5);
        --console->m_nFocalStackCount;
        m_pThrowHitman->OnFirstPersonModeForceThirdPersonModeLeave();
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_OSD->SetCrosshair(0, 0xFFFFFFu);
    }

    // PC 0x606720.
    bool ZHitmanActionThrowItem::CheckEarlyThrowCollision()
    {
        Glacier::ZMat3x3 root;
        Glacier::mreset(root);
        m_pThrowHitman->BaseGeom()->GetRootMat(root);
        Glacier::COLI collision;
        Glacier::ZMat3x3 hand;
        m_pThrowHitman->GetBoneMatPos(&hand, &collision.lp, 31);
        m_pThrowHitman->GetRootMatPos(hand, collision.lp);
        collision.ln = root.XAxis();
        Glacier::ZVector3 offset = collision.ln;
        Glacier::vscalar(offset, -10.0f);
        collision.lp = collision.lp + offset;
        Glacier::vsetlen(collision.ln, -100.0f);
        return Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
            &collision, Glacier::GT_StdObjs, 32, -1, true, true);
    }

    // PC 0x6067F0: three horizontal probes, at the native low/middle/high heights.
    bool ZHitmanActionThrowItem::CheckElevatorCollision()
    {
        float height = 50.0f;
        if (m_bLeft || static_cast<int>(m_pItem->GetItemTemplate()->GetItemSize()) == 1)
            height = 20.0f;
        Glacier::COLI collision;
        for (int probe = 0; probe < 3; ++probe)
        {
            Glacier::ZVector3 from(-37.0f, height, 0.0f), to(-37.0f, height, -60.0f);
            m_pThrowHitman->GetRootPoint(from);
            m_pThrowHitman->GetRootPoint(to);
            collision.lp = from;
            collision.ln = to - from;
            if (probe)
                collision.t = 1.0f;
            if (Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                &collision, Glacier::GT_StdObjs, 32, -1, true, true))
                return true;
            height += 50.0f;
        }
        return false;
    }

    // PC 0x60EE60. KnifeThrower and rigid-body message paths are both native.
    void ZHitmanActionThrowItem::Throw(float force)
    {
        m_bThrown = true;
        Glacier::ZMat3x3 hand;
        Glacier::ZVector3 handPosition;
        m_pThrowHitman->GetIKBoneMatPos(m_pThrowHitman->RHandBoneIndex(), hand, handPosition);
        m_pThrowHitman->GetRootMatPos(hand, handPosition);
        auto velocity = CameraDirection(*m_pThrowHitman);
        if (static_cast<int>(m_pItem->GetItemTemplate()->GetItemSize()) == 1 && velocity.y > -0.5f)
        {
            velocity.y += 0.5f;
            if (velocity.y >= 0.89999998f)
                velocity.y = 0.89999998f;
            Glacier::vnorm(velocity);
        }
        Glacier::vsetlen(velocity, force * 10.0f);
        if (!m_pItem)
            return;
        m_pThrowHitman->OnReleaseItemFromHands(m_pItem);
        m_pThrowHitman->AttachRHandItem(0);
        m_pItem->SetItemOwner(0, m_pThrowHitman->GetOwner(false), true, true);
        m_pItem->SetState(Glacier::eIS_NORMAL, nullptr);
        m_pItem->SetWorldPosition(handPosition);
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game->m_OSD)
        {
            ZASSERT(m_pItem->IsDerivedFrom<Glacier::ZItem>());
            game->m_OSD->ActionDropItem(m_pItem);
        }
        bool knife = false;
        bool special = false;
        if (m_pItem->IsDerivedFrom<Glacier::ZItemWeapon>())
        {
            const bool knifeType = static_cast<Glacier::ZItemTemplateWeapon*>(m_pItem->GetItemTemplate())->GetWeaponType() == 8;
            const auto type = ZHM3ItemTool::GetHM3Type(m_pItem);
            special = static_cast<int>(type) == 201 || static_cast<int>(type) == 316;
            knife = knifeType || special;
        }
        if (knife)
        {
            auto* thrower = static_cast<ZKnifeThrower*>(m_pItem->AddEvent("ZGEOM_KnifeThrower"));
            if (thrower)
            {
                auto* canonical = game->m_Hitman3;
                const auto aim = canonical->m_pSegAimColi->m_vColiPos;
                Glacier::ZVector3 vision;
                canonical->GetVisionPos(vision);
                const auto difference = aim - vision;
                Glacier::ZVector3 target = aim;
                if (Glacier::vdot(difference, difference) > 490000.0f)
                {
                    Glacier::ZMat3x3 unused;
                    Glacier::mreset(unused);
                    Glacier::ZVector3 zero(0.0f);
                    canonical->GetRootMatPos(unused, zero);
                    target = Glacier::ZVector3(0.0f);
                    m_pItem->GetRootPoint(target);
                    Glacier::vsetlen(velocity, 700.0f);
                    target = target + velocity;
                }
                thrower->InitializeThrow(target);
                thrower->m_rOwner = canonical->GetRef();
                if (special)
                {
                    Glacier::ZMat3x3 matrix;
                    Glacier::ZVector3 position;
                    m_pItem->GetRootTM(matrix, position);
                    const auto y = matrix.YAxis();
                    matrix.YAxis() = matrix.ZAxis();
                    matrix.ZAxis() = y;
                    Negate(matrix.YAxis());
                    m_pItem->SetRootTM(matrix, position);
                    thrower->m_iSpinAxisOffset = 3;
                }
            }
        }
        else if (auto* rigid = static_cast<Glacier::ZEventBase*>(m_pItem->AddEvent("ZGEOM_QRigidBody")))
        {
            const auto message = [](const char* name)
            { return Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(name, 0, __FILE__, __LINE__); };
            rigid->Call(32, nullptr, message("Activate"));
            m_pThrowHitman->BaseGeom()->GetRootMat(m_mHand);
            Glacier::SRigidBodyVelocity motion;
            motion.m_mOldMat = m_mHand;
            motion.m_mMat = hand;
            motion.m_vOldPos = Glacier::ZVector3(0.0f);
            motion.m_vPos = velocity;
            rigid->Call(32, &motion, message("SetVelocity"));
            uint32_t material = m_pItem->GetItemTemplate()->GetMaterial();
            rigid->Call(32, &material, message("SetMaterial"));
            bool sendImpact = m_pItem->GetItemTemplate()->m_bSendImpactEvent;
            if (!sendImpact)
                rigid->Call(32, &sendImpact, message("SendImpactEvent"));
        }
        if (game->m_LevelControl)
            game->m_LevelControl->HitmanThrowItem(m_pItem);
        if (auto* watch = static_cast<Glacier::ZItemWatch*>(m_pItem->FindEvent("ItemWatch")))
            watch->OnPutdown();
        game->m_OSD->SetCrosshair(0, 0xFFFFFFu);
    }
}
