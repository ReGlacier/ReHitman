#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/System/ZSysInterface.h>
#include <BloodMoney/Engine/ZHM3CameraPositional.h>
#include <BloodMoney/Game/Actions/ZHitmanAction.h>
#include <BloodMoney/Game/UI/ZWeaponDisplay.h>
#include <BloodMoney/Game/ZHM3MovementFall.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/IK/ZLnkActionQueue.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZInterface.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/CRagdoll2.h>
#include <Glacier/Physics/Fysix/ConstrainedParticleSystem.h>
#include <Glacier/Physics/ZRagdollContainer.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/PostFilter/ZPostFilter.h>
#include <Glacier/Render/View/ZRenderViewBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZSTL/LINKREFTAB.h>
#include <Glacier/ZUniAssert.h>
#include <bit>

#ifdef PlaySound
#undef PlaySound
#endif

namespace Glacier
{
    // PC 0x570DA0; ZIKLNKOBJ::HitRagdoll (0x50C200) forwards here.
    void CRagdoll2::Hit(const float* position, const float* direction, float force)
    {
        ZVector3 impulse(direction);
        impulse.y += vlen(ZVector3(direction)) * 0.30000001f;
        const float forceMultiplier = g_pRenderDll->GetRagdollContainer()->GetForceMultValue();
        m_pParticles->BlowDirBomb(ZVector3(position), forceMultiplier * force, impulse);
        if (g_pRenderDll->GetRagdollContainer()->GetNailGunValue() >= 0.1f)
        {
            ZVector3 nailDirection(direction);
            vnorm(nailDirection);
            nailDirection.y += 0.40000001f;
            COLI collision;
            m_pParticles->GetParticlePos(0, collision.lp);
            collision.ln = nailDirection * 4000.0f;
            collision.m_bBothSides = false;
            if (g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                &collision, GT_StdObjs, 32, 0x200000, true, false))
                FixParticle(10, collision.cp - nailDirection * 20.0f);
        }
    }
}

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_pAnimDieSequence, 0xDB4);
    RE_VERIFY_OFFSET(ZHitman3, m_pHitmanDeathSequenceIngame, 0x13FC);
    RE_VERIFY_OFFSET(ZHM3MovementFall, m_bLanding, 0x4E6);

    namespace
    {
        Glacier::Action::ZHandle endDeathSequence("EndDeathSequence"); // PC 0x7458A0

        // PC 0x653DB0: drop the current action, then delete unexecuted queue entries.
        void ClearDeathActions(Glacier::ZLnkActionQueue* dispatcher)
        {
            if (dispatcher->m_pCurrentAction) dispatcher->DropAction();
            if (auto* queue = dispatcher->m_pActionQueue)
            {
                Glacier::RefRun run;
                queue->RunInitNxtRef(&run);
                while (auto* entry = queue->RunNxtRefPtr(&run))
                {
                    auto* action = reinterpret_cast<Glacier::ZLnkAction*>(*entry);
                    if (action)
                    {
                        queue->RunDelRef(&run);
                        ZUniMemory::Delete(action);
                    }
                }
            }
        }

        // PC 0x60D3E0 / vtable 0x7932CC. Kept local to the damage dependency slice.
        class ZHitmanActionDieIngame : public ZHitmanAction
        {
        public:
            explicit ZHitmanActionDieIngame(ZHitman3* actor)
                : ZHitmanAction(0x1000003Eu), m_pActor(actor),
                  m_pAnim(actor->m_pAnimDieSequence), m_iCount(0)
            {
                ZASSERT(m_pActor);
                ZASSERT(m_pAnim);
            }

            // PC 0x614290.
            bool Execute() override
            {
                ZASSERT(m_pActor->IsDerivedFrom<ZHitman3>());
                m_pCutsequence = static_cast<ZHitman3*>(m_pActor)->m_pHitmanDeathSequenceIngame;
                ZASSERT(m_pCutsequence && m_pCutsequence->IsDerivedFrom<Glacier::ZGROUP>());
                m_pCamera01 = m_pCutsequence->FindGeom("Camera01_Box", nullptr);
                m_pCamera02 = m_pCutsequence->FindGeom("Camera02_Box", nullptr);
                m_pCameraFocus01 = m_pCutsequence->FindGeom("CameraTarget01_Box", nullptr);
                m_pCameraFocus02 = m_pCutsequence->FindGeom("CameraTarget02_Box", nullptr);
                PlaceCutsequence();
                m_pActor->SetCutSequence(true);
                auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
                if (game->m_OSD)
                {
                    game->m_OSD->m_pWeaponDisplay->ClearWeapon(); // PC 0x660EB0
                    game->m_OSD->SetCrosshairVisible(false);     // PC 0x6609C0
                }
                m_fStartTime = 0.0f;
                if (m_bUseRagdoll)
                {
                    m_pDeathBoneAnim = m_pActor->ActivateAnimSegment(m_pAnim, 1, 0.0f, 35.0f,
                        35.0f / static_cast<float>(m_pAnim->m_Frames - 1));
                    m_fLastFrame = 35.0f;
                }
                else
                {
                    m_pDeathBoneAnim = m_pActor->ActivateAnim(m_pAnim, 1);
                    auto* camera = m_pHitman->m_pCameraControl;
                    camera->m_pCameraPositional->m_pGeom = m_pCamera01;
                    camera->PushCameraMode(eCameraMode_Positional); // PC 0x5E0F50
                    camera->m_pCameraPositional->m_pLookAtGeom = m_pCameraFocus01; // PC 0x5DEEC0
                    auto* engine = Glacier::g_pSysInterface->m_pEngineData;
                    m_pCamera01->SendCommand(engine->RegisterZMsg("Activate", 0, __FILE__, __LINE__), nullptr, nullptr);
                    m_pCameraFocus01->SendCommand(engine->RegisterZMsg("Activate", 0, __FILE__, __LINE__), nullptr, nullptr);
                    m_pCamera02->SendCommand(engine->RegisterZMsg("Activate", 0, __FILE__, __LINE__), nullptr, nullptr);
                    m_pCameraFocus02->SendCommand(engine->RegisterZMsg("Activate", 0, __FILE__, __LINE__), nullptr, nullptr);
                    m_fLastFrame = static_cast<float>(m_pAnim->m_Frames - 1);
                    m_fStartTime = static_cast<float>(Glacier::g_pSysInterface->FrameTime);
                }
                return true;
            }

            // PC 0x60D430.
            void Terminate() override
            {
                m_pActor->SetCutSequence(false);
                if (m_bUseRagdoll) m_pActor->ActivateRagdoll(true, true, false);
                static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl->MissionFailed(
                    "AllLevels/Interface/MissionFailed/HitmanDied");
                Glacier::g_pSysInterface->Set_TimeMultiplier(1.0f);
            }

            // PC 0x60D490: the second camera switches after 80 truncated 25-fps ticks.
            bool Update() override
            {
                const float frame = m_pDeathBoneAnim->frame;
                auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
                if (endDeathSequence.Digital())
                    game->m_LevelControl->MissionFailed("AllLevels/Interface/MissionFailed/HitmanDied");
                const int elapsed = Glacier::g_pSysInterface->FrameTime.secs
                    - static_cast<int64_t>(static_cast<double>(m_fStartTime) * 1024.0);
                const int frameTicks = static_cast<int>((static_cast<int64_t>(elapsed) * 25600) >> 10) >> 10;
                if (!m_iCount && frameTicks > 80)
                {
                    auto* positional = m_pHitman->m_pCameraControl->m_pCameraPositional;
                    positional->m_pGeom = m_pCamera02; // PC 0x5DEED0
                    positional->m_pLookAtGeom = m_pCameraFocus02;
                    ++m_iCount;
                    return true;
                }
                if (frame < m_fLastFrame) return true;
                if (m_pCutsequence) m_pCutsequence->MakeInactive();
                return false;
            }

            // PC 0x60D570.
            void PlaceCutsequence()
            {
                if (m_pCutsequence)
                {
                    m_pCutsequence->MakeActive();
                    auto* hero = m_pCutsequence->FindGeom("Pos_Hero", nullptr);
                    Glacier::ZMat3x3 heroMatrix, actorMatrix;
                    Glacier::ZVector3 heroPosition{}, actorPosition;
                    Glacier::mreset(heroMatrix);
                    hero->GetMatPos(heroMatrix, heroPosition);
                    m_pHitman->GetRootTM(actorMatrix, actorPosition);
                    Glacier::ZMat3x3 matrix;
                    Glacier::mmtmul(matrix, actorMatrix, heroMatrix);
                    Glacier::vmmul(heroPosition, matrix);
                    const auto position = actorPosition - heroPosition;
                    m_pCutsequence->SetRootTM(matrix, position);
                }
            }

            Glacier::ZLNKWHANDS* m_pActor;
            Glacier::Animation::Header* m_pAnim;
            Glacier::ZGROUP* m_pCutsequence;
            Glacier::ZGEOM* m_pCamera01;
            Glacier::ZGEOM* m_pCamera02;
            Glacier::ZGEOM* m_pCameraFocus01;
            Glacier::ZGEOM* m_pCameraFocus02;
            Glacier::Animation::ActiveAnimation* m_pDeathBoneAnim;
            uint32_t m_iHitmanColiBits;
            bool m_bUseRagdoll;
            float m_fLastFrame;
            int32_t m_iCount;
            float m_fStartTime;
        };
        RE_VERIFY_SIZE(ZHitmanActionDieIngame, 0x44);
        RE_VERIFY_OFFSET(ZHitmanActionDieIngame, m_pActor, 0x10);
        RE_VERIFY_OFFSET(ZHitmanActionDieIngame, m_pDeathBoneAnim, 0x2C);
        RE_VERIFY_OFFSET(ZHitmanActionDieIngame, m_bUseRagdoll, 0x34);
        RE_VERIFY_OFFSET(ZHitmanActionDieIngame, m_fStartTime, 0x40);
    }

    bool ZHM3WeaponsControl::IsFiringWeapon() const
    { return m_pHitman->GetRHandWeapon() && m_Flags.m_bFireWeapon; }
    void ZHM3WeaponsControl::ResetFireWeapon()
    {
        auto* right = m_pHitman->GetRHandWeapon();
        auto* left = m_pHitman->GetLHandWeapon();
        if (right && right->GetState() == Glacier::IS_ACTIVATE) right->SetState(Glacier::eIS_NORMAL, nullptr);
        if (left && left->GetState() == Glacier::IS_ACTIVATE) left->SetState(Glacier::eIS_NORMAL, nullptr);
        // PC 0x62E650 preserves bits 1,3,5,7 and the entire high byte.
        m_Flags.m_bFireWeapon = false;
        m_Flags.m_bLastFireWeapon = false;
        m_Flags.m_bFireWeaponRelease = true;
        m_Flags.m_bFireWeaponTap = false;
    }

    void ZHitman3::ActivateDeathSequencePostFilter()
    {
        // PC 0x5F9A20.
        if (m_bDiePostfilterEnabled) return;
        auto* view = static_cast<Glacier::ZRenderViewBase*>(Glacier::IDraw::Instance()->FindView(0));
        if (view)
        {
            ZASSERT(view->m_Cameras.Count() != 0);
            if (auto* camera = view->m_Cameras.m_Array[0])
            {
                if (auto* filter = view->FindPostFilterForCamera(camera->BaseGeom()))
                {
                    filter->m_bFirstPersonOnlyInBuffer1 = true;
                    Glacier::IDraw::Instance()->RemoveBaseGeom(BaseGeom(), false);
                }
            }
        }
        if (m_pPostFilterAnimDeathSequence)
        {
            const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                "HitmanAboutToDie", 0, __FILE__, __LINE__);
            m_pPostFilterAnimDeathSequence->Command(message, nullptr);
        }
        m_bDiePostfilterEnabled = true;
    }

    bool ZHitman3::CheckDieIngameSpace() const
    {
        // PC 0x5F3510: five downward probes, two diagonals and ground-height tolerance.
        Glacier::ZVector3 root{};
        GetRootPoint(root);
        Glacier::ZVector3 points[] = {
            {60.0f, 50.0f, 0.0f}, {30.0f, 50.0f, -140.0f},
            {-30.0f, 50.0f, -140.0f}, {-60.0f, 50.0f, 0.0f}, {0.0f, 50.0f, -70.0f}};
        for (auto& point : points) GetRootPoint(point);
        float heights[5];
        for (int i = 0; i < 5; ++i)
        {
            Glacier::COLI collision;
            collision.lp = points[i];
            collision.ln = {0.0f, -75.0f, 0.0f};
            if (!Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                &collision, Glacier::GT_StdObjs, 32, 0x200002, true, true)) return false;
            heights[i] = collision.cp.y;
        }
        for (int i = 0; i < 2; ++i)
        {
            Glacier::COLI collision;
            collision.lp = points[i];
            collision.ln = points[i + 2] - points[i];
            if (Glacier::g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(
                &collision, Glacier::GT_StdObjs, 32, 0x200002, true, true)) return false;
        }
        for (float height : heights)
            if (std::fabs(root.y - height) > 10.0f) return false;
        return true;
    }

    void ZHitman3::DieIngame(bool useRagdoll)
    {
        // PC 0x5F34E0 and the 0x1000003E factory arm at 0x5F4F30.
        auto* action = ZUniMemory::New<ZHitmanActionDieIngame>(this);
        action->m_bUseRagdoll = useRagdoll;
        RunLnkAction(action);
    }

    void ZHitman3::Die(bool animateDeath, bool forceRagdoll)
    {
        DieReturnAL(animateDeath, forceRagdoll);
    }

    uint8_t ZHitman3::DieReturnAL(bool animateDeath, bool forceRagdoll)
    {
        // PC 0x5FD4B0 (1055 bytes); the pre-GodMode side effects are unconditional.
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_pEventCamera->HideEventCamera();
        StopAllAnims(false);
        if (GodMode()) return 0; // PC 0x5FD8C6: XOR AL,AL.
        if (auto* target = m_pHumanShieldTarget)
        {
            Glacier::ZVector3 position{};
            GetRootPoint(position);
            // PC movement slot 14 is TerminateControl, not Hex-Rays' guessed AnimEnd.
            GetMovement(Glacier::HM3MC_HUMANSHIELD)->TerminateControl(false);
            target->OnPushed(position.Get(), true, true);
        }
        Glacier::g_pSysInterface->Set_TimeMultiplier(m_fDeathSequenceTimeMultiplier);
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game->m_Gui->m_MenuOpenFlags & 8u)
        {
            // PC ZOSD::ShowMap(false), 0x660D30, reaches only PopWindow.
            int windowsRef = 0;
            Glacier::g_pSysInterface->m_pEngineData->GetSceneCom()->GetVal("rWindows", &windowsRef);
            static_cast<Glacier::ZWINDOWS*>(Glacier::ZGEOM::RefToPtr(windowsRef))->PopWindow();
        }
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui->Disable(false);
        StopSpeech(false);
        PlayHitmanSound(1);
        Glacier::SysInput::instance->m_bAllowRumble = false;
        m_CurrentStatus |= 0x40000u;
        if (m_pCameraControl->m_eActiveMode != eCameraMode_1stPerson
            && m_pCameraControl->m_eActiveMode != eCameraMode_Console)
            m_pCameraControl->PopCameraMode(eCameraMode_None);
        if (m_pCameraControl->m_eActiveMode == eCameraMode_1stPerson)
            m_pCameraControl->SetCameraMode(eCameraMode_Console);
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        int menuRef = 0;
        engine->GetSceneCom()->GetVal("rINGAMEMENU", &menuRef);
        SendCommand(static_cast<Glacier::ZREF>(menuRef),
            engine->RegisterZMsg("MSG_ENABLECONTINUE", 0, __FILE__, __LINE__), nullptr);
        if (animateDeath)
        {
            StopAllAnims(false);
            const bool fakeScopeMode = m_bFakeScopeMode;
            if (m_pActionDispatcher)
                ClearDeathActions(static_cast<Glacier::ZLnkActionQueue*>(m_pActionDispatcher));
            if (fakeScopeMode && !m_bFakeScopeMode)
                m_pCameraControl->SetCameraMode(eCameraMode_Console);
            ActivateDeathSequencePostFilter();
            bool landing = true;
            if (m_CurrentStatusExtended & 0x400u)
                landing = static_cast<ZHM3MovementFall*>(GetMovement(Glacier::HM3MC_FALL))->m_bLanding;
            if (forceRagdoll || GetActiveMovementType() == 17 || GetActiveMovementType() == 18
                || GetActiveMovementType() == 10 || GetActiveMovementType() == 11 || !landing)
            {
                ActivateRagdoll(true, false, false);
                if (m_CurrentStatusExtended & 0x400u)
                {
                    const float force = static_cast<ZHM3MovementFall*>(
                        GetMovement(Glacier::HM3MC_FALL))->m_bLanding ? 2.0f : 5.0f;
                    Glacier::ZMat3x3 matrix;
                    Glacier::ZVector3 position;
                    GetBoneMatPos(&matrix, &position, 2);
                    GetRootPoint(position);
                    const Glacier::ZVector3 direction{0.0f, -1.0f, 0.0f};
                    // PC 0x50C200: only the ragdoll pointer is nullable, not the modifier.
                    if (auto* ragdoll = GetBoneModifier()->m_pRagdoll)
                        ragdoll->Hit(position.Get(), direction.Get(), force);
                }
                if (m_pPostFilterAnimDeathSequence)
                    m_pPostFilterAnimDeathSequence->SetFramesPerSecond(
                        m_pPostFilterAnimDeathSequence->GetFramesPerSecond() * 2.0f);
                if (auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl)
                    level->m_fHitmanDiedAt = static_cast<float>(Glacier::g_pSysInterface->FrameTime);
            }
            else
                DieIngame(!CheckDieIngameSpace());
        }
        DisableControls(false);
        auto* tracked = Glacier::g_pSysInterface->m_pEngineData->m_pRoot->FindGeom("TrackLinkObjects", nullptr);
        if (tracked)
            tracked->SendCommandRecursive(Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                "HITMAN_DEAD", 0, __FILE__, __LINE__), nullptr, nullptr);
        if (auto* right = GetRHandItem()) right->SetState(Glacier::eIS_NORMAL, nullptr);
        if (auto* left = GetLHandItem())
        {
            SlipLHandItem();
            LetItemFall(left);
        }
        if (auto* right = GetRHandItem())
        {
            SlipRHandItem();
            LetItemFall(right);
        }
        if (auto* level = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl)
            level->HitmanDied();
        return 1; // PC 0x5FD8BD: MOV AL,1, after every death side effect.
    }

    bool ZHitman3::CanPlayHitAnimation()
    {
        const uint32_t action = CurrentLnkActionId();
        if (!action)
        {
            switch (GetActiveMovement()->m_lType)
            {
            case 10: case 12: case 13: case 14: case 15: case 17: case 18: return false;
            default: return true;
            }
        }
        switch (action)
        {
        case 0x10000014: case 0x10000009: case 0x1000001B:
        case 0x10000022: case 0x1000001A: case 0x10000044: return false;
        case 0x10000005: RemoveCurrentLnkAction(); return true;
        default: return true;
        }
    }

    Glacier::SREF ZHitman3::PlayHitmanSound(int definition)
    {
        if (m_rSpeechSound && Glacier::g_pEngineData->SRefToPtr(m_rSpeechSound)) return 0;
        m_lCurrentDefIndex = definition;
        const Glacier::SREF ref = PlaySpeech(definition, 0, true);
        if (auto* sound = Glacier::g_pEngineData->SRefToPtr(ref))
        {
            // PC 0x4C51E0 is range scaling, not a volume/priority setter.
            if (sound->m_iVolume)
            {
                sound->m_fMinDist = 100.0f;
                sound->m_fMaxDist = static_cast<float>(sound->m_iVolume) * 100.0f * 5.1200657f;
            }
            else
            {
                sound->m_fMinDist = 1.0f;
                sound->m_fMaxDist = 2.0f;
            }
            sound->m_iVolume = 30;
        }
        return ref;
    }

    void ZHitman3::TakeDamageBase(float damage)
    {
        TakeDamageBaseReturnAL(damage);
    }

    uint8_t ZHitman3::TakeDamageBaseReturnAL(float damage)
    {
        // Preserve AL at each native exit, not a made-up "damage succeeded" result.
        if (m_bDeathSequenceActive)
            return 1; // 0x5FC1A3 MOV AL,[deathActive]; JNE straight to the epilogue.
        if (!GodMode()) m_fHitpoints -= damage;
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const int level = game->m_LevelLinking.GetCurrentLevelNum();
        if (!level && m_fHitpoints < 2.0f) game->m_LevelControl->HitmanNearDeath();
        if (game->m_OSD) game->m_OSD->SetHitpoints(static_cast<int>(m_fHitpoints / m_fHitpointsMax * 100.0f));
        if (m_fHitpoints < 0.0f && game->m_OSD) game->m_OSD->SetHitpoints(0);
        // FNSTSW/TEST AH,0x41/JP also takes the live branch for unordered (NaN).
        if (m_bDeathSequenceActive || !(m_fHitpoints <= 0.0f))
        {
            const auto sound = PlayHitmanSound(0);
            if (!m_HitAnimHandle.IsValid())
                return static_cast<uint8_t>(sound); // 0x5FC2DC: JL; no subsequent EAX write.
            const int32_t elapsed = static_cast<int32_t>(
                static_cast<uint32_t>(Glacier::g_pSysInterface->FrameTime.secs) -
                static_cast<uint32_t>(m_ttLastHitAnimTime.secs));
            if (elapsed <= 512)
            {
                // 0x5FC2F0 LEA EAX,[ESI+0xF98]; 0x5FC2FE JLE to epilogue.
                return static_cast<uint8_t>(reinterpret_cast<uintptr_t>(&m_ttLastHitAnimTime));
            }
            m_ttLastHitAnimTime = Glacier::g_pSysInterface->FrameTime;
            auto* animation = GetAnimHeaderFromVariation(m_HitAnimHandle,
                static_cast<uint8_t>(m_iAnimVariationFlags),
                Glacier::g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__));
            if (!animation)
                return 0; // EAX from GetAnimHeaderFromVariation is null.
            if (!CanPlayHitAnimation())
                return 0; // AL from CanPlayHitAnimation is zero.
            return static_cast<uint8_t>(reinterpret_cast<uintptr_t>(ActivateAnim(animation, 1)));
        }
        if (m_CurrentStatusExtended & 0x40000u)
            m_pCameraControl->PopCameraMode(eCameraMode_HideCloset);
        if (level && (m_CurrentStatusExtended & 0x400u))
            return DieReturnAL(true, false);
        return ActivateDeathSequenceReturnAL();
    }

    void ZHitman3::ActivateDeathSequence()
    {
        ActivateDeathSequenceReturnAL();
    }

    uint8_t ZHitman3::ActivateDeathSequenceReturnAL()
    {
        // PC 0x5F98D0.
        if (CurrentLnkActionId() == 0x10000039u) StopAllAnims(false);
        if (m_iDeathSequenceNrKills > 0)
        {
            auto result = DieReturnAL(true, false);
            if (m_pPostFilterAnimDeathSequence)
            {
                m_pPostFilterAnimDeathSequence->Seek(0.0f);
                result = 0; // PC 0x5385F0 returns the seek time converted to ticks.
            }
            if (m_pPostFilterAnimDeathSequence)
            {
                const float fps = m_pPostFilterAnimDeathSequence->GetFramesPerSecond() * 1.5f;
                m_pPostFilterAnimDeathSequence->SetFramesPerSecond(fps);
                // PC 0x536200: MOV EAX,[ESP+4]; store the same float bits; RET 4.
                result = static_cast<uint8_t>(std::bit_cast<uint32_t>(fps));
            }
            return result;
        }
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        game->m_pEventCamera->HideEventCamera();
        m_fHitpoints = 0.0f;
        m_bDeathSequenceActive = true;
        m_ttDeathSequenceStartTime = Glacier::g_pSysInterface->FrameTime;
        if (game->m_OSD) game->m_OSD->SetHitpoints(0);
        game->m_Gui->Disable(false);
        if (auto* right = GetRHandWeapon()) right->SetUseBulletsFromMagazine(false);
        if (auto* left = GetLHandWeapon()) left->SetUseBulletsFromMagazine(false);
        Glacier::g_pSysInterface->Set_TimeMultiplier(m_fDeathSequenceTimeMultiplier);
        Glacier::g_pSysInterface->Lock_TimeMultiplier();
        auto* sound = game->GetAudioEffectsInterface().PlaySound(1);
        auto* soundDll = Glacier::g_pSysInterface->GetSoundDll();
        m_AudioEffect_Dying = soundDll ? soundDll->SPtrToRef(sound) : 0;
        return static_cast<uint8_t>(m_AudioEffect_Dying); // PC stores final EAX before RET.
    }
}
