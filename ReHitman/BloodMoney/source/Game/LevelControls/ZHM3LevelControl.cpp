#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZAllocMany.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZParticleEmitter.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>


namespace Hitman
{
    Glacier::ZParticleEmitter* ZHM3LevelControl::AllocBreathEmitter(Glacier::ZGROUP* pDestination)
    {
        ZASSERT(m_rBreathEmitter != 0);
        auto* pAllocator = Glacier::ZGEOM::RefCast<Glacier::ZAllocMany>(m_rBreathEmitter);
        ZASSERT(pAllocator);
        if (!pAllocator || pAllocator->m_iNumFree == 0)
            return nullptr;

        Glacier::ZGEOM* pDuplicate = pAllocator->Duplicate(pDestination, "blabla", false);
        auto* pGroup = Glacier::geom_cast<Glacier::ZGROUP>(pDuplicate);
        ZASSERT(pGroup);
        if (!pGroup)
            return nullptr;

        for (Glacier::ZBaseGeom* pChild = pGroup->FirstChild(); pChild; pChild = pChild->Next())
        {
            if (auto* pEmitter = Glacier::geom_cast<Glacier::ZParticleEmitter>(pChild->GetGeom()))
                return pEmitter;
        }

        ZASSERT(false);
        return nullptr;
    }

    bool ZHM3LevelControl::AddWitness(Glacier::ZREF rActor)
    {
        if (m_rtWitnesses.Exists(rActor))
            return true;

        if (g_lNotifyWitnessAdded)
            static_cast<void>(Glacier::ZGEOM::RefToPtr(rActor));

        m_rtWitnesses.Add(rActor);
        return false;
    }

    void ZHM3LevelControl::IncCleanKills(Glacier::ZREF rActor)
    {
        bool bTarget = false;
        for (Glacier::ZREF rTarget : m_arTargets)
        {
            if (rTarget == rActor)
            {
                bTarget = true;
                break;
            }
        }

        if (bTarget)
            ++g_iCleanTargetKillsNr;
        else
            ++g_iCleanKillsNr;
    }

    Glacier::ZREF ZHM3LevelControl::GetWaterSplashParticlesystem() const
    {
        return m_rWaterSplashParticleSystem;
    }

    STATIC_CLASS_VAR_IMPL(ZHM3LevelControl, int32_t, g_lNotifyWitnessAdded, 0x009B3B28, 0);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControl, int32_t, g_iShotHitsNr, 0x009B3B58, 0);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControl, int32_t, g_iHeadShotsNr, 0x009B3B60, 0);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControl, int32_t, g_iCleanKillsNr, 0x009B3B64, 0);
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControl, int32_t, g_iCleanTargetKillsNr, 0x009B3B68, 0);
}