#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM09.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Physics/Fysix/ZWaterBox.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Hitman
{
    void ZHM3LevelControlM09::PollWaterBox()
    {
        // PC 0x6C35D0: select only the first actor found, then notify all alligators.
        const double now = static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625;
        if (!(now >= m_fWaterBoxSendTime)) return;
        const auto waterReference = m_rWaterBox;
        m_fWaterBoxSendTime = static_cast<float>(now + 5.0);
        auto* box = static_cast<Glacier::ZWaterBox*>(Glacier::ZGEOM::RefToPtr(waterReference));
        if (!box) return;
        const auto& occupants = box->Geoms();
        Glacier::RefRun occupantsRun;
        occupants.RunInitNxtRef(&occupantsRun);
        for (auto reference = occupants.RunNxtRef(&occupantsRun); occupantsRun;
             reference = occupants.RunNxtRef(&occupantsRun))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(reference);
            if (!geom || (geom->GetObjectId() & ZHM3Actor::m_Mask) != ZHM3Actor::m_Id) continue;
            Glacier::RefRun alligatorsRun;
            m_rtAlligators.RunInitNxtRef(&alligatorsRun);
            for (auto alligator = m_rtAlligators.RunNxtRef(&alligatorsRun); alligatorsRun;
                 alligator = m_rtAlligators.RunNxtRef(&alligatorsRun))
            {
                if (auto* target = Glacier::ZGEOM::RefToPtr(alligator))
                {
                    auto occupant = reference;
                    target->SendCommand(2064, &occupant, nullptr);
                }
            }
            return;
        }
    }

    void ZHM3LevelControlM09::FrameUpdate()
    {
        // PC 0x6C3700.
        ZHM3LevelControl::FrameUpdate();
        PollWaterBox();
        if (!m_bBoatArriveDone && Glacier::g_pSysInterface->FrameTime.secs > 3072)
        {
            m_bBoatArriveDone = true;
            Glacier::ZVector3 position{7000.0f, 0.0f, -6000.0f};
            ZASSERT(m_pBaseGeom);
            auto* owner = m_pBaseGeom;
            ZASSERT(owner);
            const auto sound = owner->m_baseGeom->ParentGroup()->AddSound3d(
                reinterpret_cast<float*>(owner->m_baseGeom), position, m_rSoundBoatArrive, 0, 0, 0);
            if (auto* object = Glacier::g_pSysInterface->m_pEngineData->SRefToPtr(sound))
                object->m_lSoundFlags = (object->m_lSoundFlags & ~0x24u) | 0x20u;
        }
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* hitman = game->m_Hitman3;
        if (!m_bCanHitmanDance || (hitman->m_CurrentStatus & 0x1E07Fu) != 0
            || hitman->CurrentLnkActionId() != 0 || game->m_fTension > 50.0f)
        {
            const bool dancing = m_bDancing;
            m_fDanceWaitTimer = 0.0f;
            if (dancing)
            {
                m_bDancing = false;
                hitman->StopAllAnims(true);
                ZASSERT(m_rDancePartner);
                Glacier::ZGEOM::RefToPtr(m_rDancePartner)->SendCommand(2285, nullptr, nullptr);
            }
        }
        else if (m_bCanHitmanDance && !m_bDancing)
        {
            if (m_fDanceWaitTimer >= 60.0f)
            {
                if (m_fDanceWaitTimer != 999.0f)
                {
                    m_fDanceWaitTimer = 999.0f;
                    float nearestDistance = 999.0f;
                    Glacier::RefRun run;
                    m_rtFemaleDancers.RunInitNxtRef(&run);
                    for (auto reference = m_rtFemaleDancers.RunNxtRef(&run); run;
                         reference = m_rtFemaleDancers.RunNxtRef(&run))
                    {
                        Glacier::ZVector3 hitmanPosition{}, dancerPosition{};
                        hitman->GetRootPoint(hitmanPosition);
                        Glacier::ZGEOM::RefToPtr(reference)->GetRootPoint(dancerPosition);
                        hitmanPosition -= dancerPosition;
                        const double distance = std::sqrt(static_cast<double>(hitmanPosition.x) * hitmanPosition.x
                            + static_cast<double>(hitmanPosition.y) * hitmanPosition.y
                            + static_cast<double>(hitmanPosition.z) * hitmanPosition.z);
                        if (distance < nearestDistance)
                        {
                            nearestDistance = static_cast<float>(distance);
                            m_rDancePartner = reference;
                        }
                    }
                    ZASSERT(m_rDancePartner);
                    Glacier::ZGEOM::RefToPtr(m_rDancePartner)->SendCommand(2283, nullptr, nullptr);
                }
            }
            else m_fDanceWaitTimer = Glacier::g_pSysInterface->DeltaFrameTime + m_fDanceWaitTimer;
        }
    }
}
