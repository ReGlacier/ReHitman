#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM00.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver ActivateMessage("Activate"); // PC 0x74AA80

        // PC 0x6B3650, with the byte counter wrapping exactly as in the caller.
        int BurnBone(uint8_t index)
        {
            switch (index)
            {
            case 0: return 14;
            case 1: return 19;
            case 2: return 24;
            case 3: return 10;
            case 4: return 9;
            case 5: return 2;
            case 6: return 17;
            case 7: return 22;
            case 8: return 3;
            default: return 7;
            }
        }

        // Shared PC helper 0x6BE450 (IDA labels it as an M05 member). The actual
        // arguments are source REF, emitter REF and bone number; no M05 layout.
        void SetEmitterPosDir(Glacier::ZREF sourceRef, Glacier::ZREF emitterRef, int bone)
        {
            if (!sourceRef || !emitterRef)
                return;
            auto* source = Glacier::ZGEOM::RefToPtr(sourceRef);
            auto* emitter = Glacier::ZGEOM::RefToPtr(emitterRef);
            if (!source || !emitter)
                return;
            Glacier::ZMat3x3 matrix;
            Glacier::mreset(matrix.Get());
            Glacier::ZVector3 position;
            position.Reset();
            static_cast<Glacier::ZLNKOBJ*>(source)->GetBoneMatPos(&matrix, &position, bone);
            Glacier::ZVector3 offset;
            offset.Reset();
            if (bone == 7)
            {
                offset.x = 13.0f;
                offset.z = 1.0f;
            }
            Glacier::vmmul(offset.Get(), offset.Get(), matrix.Get());
            Glacier::vadd(position.Get(), position.Get(), offset.Get());
            source->GetRootMatPos(matrix, position);
            Glacier::ZMat3x3 rotation;
            Glacier::mrotaxis(rotation.Get(), 90.0f, matrix.data[3], matrix.data[4], matrix.data[5]);
            matrix *= rotation;
            // The PC resets the rotated matrix before SetRootTM; retain that
            // otherwise surprising identity orientation rather than "fixing" it.
            Glacier::mreset(matrix.Get());
            emitter->SetRootTM(matrix, position);
        }
    }

    void ZHM3LevelControlM00::UpdateFirstFrameTutorials()
    {
        // VERIFIED WITH PC AT 0x6B5F50
        if (_p->m_tBriefingFirstTime.secs)
        {
            _p->m_tBriefingFirstTime.secs = 0;
            ShowTutorialSplash("01_Control", true, false, 6);
            ShowTutorialSplash("61_Splash_07", true, false, 4);
            ShowTutorialSplash("60_Splash_06", true, false, 5);
            ShowTutorialSplash("59_Splash_05", true, false, 1);
            ShowTutorialSplash("58_Splash_04", true, false, 2);
            ShowTutorialSplash("57_Splash_03", true, false, 3);
            ShowTutorialSplash("56_Splash_02", true, false, 0);
            ShowTutorialSplash("55_Splash_01", true, false, 6);
        }
    }

    void ZHM3LevelControlM00::UpdateHiddenTesters()
    {
        // VERIFIED WITH PC AT 0x6B6010
        if (_p->m_iTestersHidden != 100 && _p->m_iTestersHidden >= 2)
        {
            _p->m_iTestersHidden = 100;
            const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
                "StartWalking", 0, __FILE__, __LINE__);
            m_pBaseGeom->SendCommand(m_rChemist, message, nullptr);
            ShowTutorialHint("17_HideInCloset", true);
            ShowTutorialHint("H59_HideInCloset", false);
            ShowTutorialHint("17_HideInCloset", true);
        }
    }

    // PC 0x6B3500: the item root transform follows its current owner.
    void ZHM3LevelControlM00::UpdateGasolineEmitter()
    {
        if (m_pGasolineCan && m_pGasolineEmitter && m_bMoveGasolineEmitter && m_pGasolineCan->GetItemOwner())
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            m_pGasolineCan->GetMainItemRootTM(matrix.Get(), position.Get());
            Glacier::vaddscalar(position.Get(), position.Get(), matrix.Get(), -27.0f);
            Glacier::vaddscalar(position.Get(), position.Get(), matrix.Get() + 3, 43.0f);
            Glacier::ZMat3x3 rotation;
            Glacier::mrotaxis(rotation.Get(), 90.0f, matrix.data[6], matrix.data[7], matrix.data[8]);
            matrix *= rotation;
            m_pGasolineEmitter->SetRootTM(matrix, position);
        }
    }

    // PC 0x6B3AF0.
    void ZHM3LevelControlM00::UpdateBurning()
    {
        if (!m_rLawyer)
            return;
        auto* lawyer = Glacier::ZGEOM::RefToPtr(m_rLawyer);
        if (!lawyer)
            return;
        uint8_t index = 0;
        if (m_bBurnLawyer)
        {
            Glacier::RefRun run;
            m_lBurn.RunInitNxtRef(&run);
            auto ref = m_lBurn.RunNxtRef(&run);
            while (run)
            {
                if (ref)
                {
                    SetEmitterPosDir(m_rLawyer, ref, BurnBone(index));
                    ++index;
                }
                ref = m_lBurn.RunNxtRef(&run);
            }
        }
        const float now = static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs) * (1.0 / 1024.0));
        if (m_bBurnLawyer && static_cast<double>(now) > m_fTimeEmitBurnLawyer)
        {
            if (static_cast<double>(now) < m_fTimeBurnLawyer)
            {
                Glacier::RefRun run;
                m_lBurnFireEmitters.RunInitNxtRef(&run);
                auto ref = m_lBurnFireEmitters.RunNxtRef(&run);
                while (run)
                {
                    if (ref)
                    {
                        ZASSERT(m_pBaseGeom);
                        ZASSERT(ActivateMessage.m_MessageID);
                        m_pBaseGeom->SendCommand(ref, static_cast<Glacier::ZMSGID>(ActivateMessage), nullptr);
                    }
                    ref = m_lBurnFireEmitters.RunNxtRef(&run);
                }
            }
            if (static_cast<double>(now) < m_fTimeSmokeLawyer)
            {
                Glacier::RefRun run;
                m_lBurnSmokeEmitters.RunInitNxtRef(&run);
                auto ref = m_lBurnSmokeEmitters.RunNxtRef(&run);
                while (run)
                {
                    if (ref)
                    {
                        ZASSERT(m_pBaseGeom);
                        ZASSERT(ActivateMessage.m_MessageID);
                        m_pBaseGeom->SendCommand(ref, static_cast<Glacier::ZMSGID>(ActivateMessage), nullptr);
                    }
                    ref = m_lBurnSmokeEmitters.RunNxtRef(&run);
                }
                if (static_cast<ZHM3Actor*>(lawyer)->IsDead())
                    m_fNewEmitTime += 0.05f;
            }
            m_fTimeEmitBurnLawyer = now + m_fNewEmitTime;
        }
    }

    // PC 0x6B61C0, including helper order and the old counter value == 2 test.
    void ZHM3LevelControlM00::FrameUpdate()
    {
        ZHM3LevelControl::FrameUpdate();
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game->m_bForceBriefingM00)
        {
            game->m_bForceBriefingM00 = false;
            game->m_OSD->ForceBriefing();
            game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        }
        if (m_bWaitForForcedBriefingClose && !(game->m_Gui->m_MenuOpenFlags & 0x20u))
        {
            m_bWaitForForcedBriefingClose = false;
            ShowTutorialHint("H01_GetToPier", false);
        }
        UpdateFirstFrameTutorials();
        UpdateHiddenTesters();
        UpdateGasolineEmitter();
        const int frame = _p->m_bFirstFrame++;
        if (frame == 2)
        {
            auto* lawyer = Glacier::ZGEOM::RefToPtr(m_rLawyer);
            auto* elephant = Glacier::ZGEOM::RefToPtr(m_rElephant);
            if (lawyer && elephant)
            {
                ZASSERT(lawyer->IsDerivedFrom<ZHM3Actor>());
                ZASSERT(elephant->IsDerivedFrom<Glacier::ZLNKOBJ>());
                if (static_cast<ZHM3Actor*>(lawyer)->IsAwake())
                {
                    Glacier::ZAnimVariationHandle handle;
                    static_cast<Glacier::ZLNKOBJ*>(lawyer)->GetAnimVariationHandle(handle, "/_Special/UB_Rocking");
                    auto* animation = static_cast<Glacier::ZLNKOBJ*>(lawyer)->GetAnimHeaderFromVariation(handle, 0, 0.0f);
                    static_cast<Glacier::ZLNKOBJ*>(lawyer)->PlayAnimSegment(animation, 4, 0.0f, -1.0f, 1.0f);
                }
                Glacier::ZAnimVariationHandle handle;
                static_cast<Glacier::ZLNKOBJ*>(elephant)->GetAnimVariationHandle(handle, "/Movement/Elephant_Rock");
                auto* animation = static_cast<Glacier::ZLNKOBJ*>(elephant)->GetAnimHeaderFromVariation(handle, 0, 0.0f);
                static_cast<Glacier::ZLNKOBJ*>(elephant)->PlayAnimSegment(animation, 4, 0.0f, -1.0f, 1.0f);
            }
        }
        UpdateBurning();
        if (m_bSwingKingDead && !m_bExitBoxShown)
        {
            m_bExitBoxShown = true;
            Glacier::ZGEOM::RefToPtr(m_rActionEscape)->SendCommand(2127, nullptr, nullptr);
        }
    }
}
