#include <BloodMoney/Game/ZClothTracker.h>

#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3ActorProperties.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/ZREF.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ScriptEngine/ScriptEngine.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    RE_VERIFY_OFFSET(ZHitman3, m_pCurrentSuit, 0xFD0);
    RE_VERIFY_OFFSET(ZHM3Actor, m_pSuspectedSuit, 0x944);
    RE_VERIFY_OFFSET(ZHM3Actor, m_Flags, 0xA3C);
    RE_VERIFY_OFFSET(SLevelStats, m_lCoverBlown, 0xDC);
    STATIC_CLASS_VAR_IMPL(ZClothTracker, uint32_t, s_debugInspectors, 0x009AE420, 0xFFFFFFFFu);
    namespace
    {
        // PC 0x009B1368/0x009B136C hold the ZHM3ActorProperties type id/mask pair used by
        // ZClothTracker::AddInspector to validate the seer's actor properties. The shipped
        // PC image carries 0xFFFFFFFF for both (the class is RTTI-only and never gets a
        // registered type id), so the validation clears the pointer in practice.
        constexpr uint32_t kActorPropertiesId = 0xFFFFFFFFu;
        constexpr uint32_t kActorPropertiesMask = 0xFFFFFFFFu;

        // PC 0x63FCE0. True when rHitmanAs is already listed in the properties' known
        // hitman-as table.
        bool IsKnownHitman(const ZHM3ActorProperties* pProps, Glacier::ZREF rHitmanAs)
        {
            Glacier::REFTAB* pTab = pProps->m_prtKnownHitmanAses;
            if (pTab == nullptr)
                return false;
            for (uint32_t i = 0; i < pTab->Count(); ++i)
            {
                if (pTab->GetRefNr(i) == rHitmanAs)
                    return true;
            }
            return false;
        }
    }

    namespace ClothTrackerProperties
    {
        static Glacier::RTP::ZDataProperty<int> CurrentCloth{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZClothTracker, m_iCurrInspectCloth)};
        static Glacier::RTP::ZDataProperty<float> Speed{
            .m_Node = {.m_Next = CurrentCloth, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZClothTracker, m_fDiffSpeedMult)};
        static Glacier::RTP::ZDataProperty<float> InspectTime{
            .m_Node = {.m_Next = Speed, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZClothTracker, m_fInspectTime)};
    }

    // PC 0x5BE500. ZArray's default block exponent is the PC value 5.
    ZClothTracker::ZClothTracker() : m_fInspectTime(0.0f) {}

    const Glacier::RTP::ZPropertyInfo& ZClothTracker::GetProperties() const { return Info; }

    // PC 0x5BD5A0; the three destination offsets are 0x6C, 0x70 and 0x74.
    void ZClothTracker::Init2()
    {
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const auto& settings = game->m_pDifficultySettings->aSettings[game->GetDifficulty()];
        m_fDiffSpeedMult = settings.fseethroughdisguisespeed;
        m_fDiffForgetMult = settings.fforgetdisguisespeed;
        m_fDiffSeeThroughDisguiseDistance = settings.fseethroughdisguisedistance;
        CalculateNotorietyModifiers();
    }

    // PC 0x5BD190. Values above 100 deliberately retain the default multipliers.
    void ZClothTracker::CalculateNotorietyModifiers()
    {
        const auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const auto& profile = game->m_LevelLinking.m_sProfile;
        m_iNotoriety = static_cast<int>(profile.m_aDifficulties[profile.m_iDifficulty].m_iNotoriety);
        m_fNotorietySpeedMult = 1.0f;
        m_fNotorietyDistMult = 1.0f;
        const auto notoriety = static_cast<uint32_t>(m_iNotoriety);
        if (notoriety < 30) return;
        if (notoriety < 40) { m_fNotorietySpeedMult = 1.1f; return; }
        if (notoriety < 50) { m_fNotorietySpeedMult = 1.15f; return; }
        if (notoriety < 60) { m_fNotorietySpeedMult = 1.2f; return; }
        if (notoriety < 70) { m_fNotorietySpeedMult = 1.2f; m_fNotorietyDistMult = 1.1f; return; }
        if (notoriety < 80) { m_fNotorietySpeedMult = 1.25f; m_fNotorietyDistMult = 1.2f; return; }
        if (notoriety < 90) { m_fNotorietySpeedMult = 1.25f; m_fNotorietyDistMult = 1.3f; return; }
        if (notoriety <= 100) { m_fNotorietySpeedMult = 1.4f; m_fNotorietyDistMult = 1.5f; }
    }

    // PC 0x5BD270.
    uint32_t ZClothTracker::GetClothInfoIndex(Glacier::ZREF rHitmanAs)
    {
        const uint32_t count = m_Clothes.Count();
        if (count == 0)
            return static_cast<uint32_t>(-1);
        for (uint32_t i = 0; i < count; ++i)
        {
            if (m_Clothes[i].rHitmanAs == rHitmanAs)
                return i;
        }
        return static_cast<uint32_t>(-1);
    }

    // PC 0x5BD2D0.
    int ZClothTracker::GetInspectorIndex(Glacier::ZREF rHitmanAs, uint32_t rInspector)
    {
        const uint32_t clothIdx = GetClothInfoIndex(rHitmanAs);
        const uint32_t count = m_Inspectors.Count();
        if (count == 0)
            return -1;
        for (uint32_t i = 0; i < count; ++i)
        {
            const SInspector& inspector = m_Inspectors[i];
            if (inspector.rSeerActor == rInspector && inspector.iClothIdx == clothIdx)
                return static_cast<int>(i);
        }
        return -1;
    }

    // PC 0x5BD6C0.
    bool ZClothTracker::AddInspector(uint32_t rSeerActor, Glacier::ZREF rHitmanAs)
    {
        ZHM3Actor* pSeer = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(rSeerActor));
        if (pSeer == nullptr)
            return false;
        ZASSERT((ZHM3Actor::m_Mask & pSeer->GetObjectId()) == ZHM3Actor::m_Id);

        uint32_t clothIdx = GetClothInfoIndex(rHitmanAs);
        if (clothIdx == static_cast<uint32_t>(-1))
        {
            AddClothInfo(rHitmanAs);
            clothIdx = m_Clothes.Count() - 1;
        }

        ZHM3ActorProperties* pProps = static_cast<ZHM3ActorProperties*>(
            Glacier::ZGEOM::RefToPtr(pSeer->GetActorProperties()));
        if (pProps != nullptr && (kActorPropertiesMask & pProps->GetObjectId()) != kActorPropertiesId)
            pProps = nullptr;

        SInspector inspector{};
        inspector.rSeerActor = rSeerActor;
        inspector.fQuality = m_Clothes[clothIdx].bDisguiseBlown ? 0.5f : 1.0f;
        inspector.rt_pActorProperty = pProps;
        inspector.iClothIdx = static_cast<int8_t>(clothIdx);
        inspector.bInvestigating = true;
        inspector.bKnownCloth = pProps != nullptr ? IsKnownHitman(pProps, rHitmanAs) : false;
        inspector.bNotorietyBlowCover = false;
        m_Inspectors.Add(inspector);
        return true;
    }

    // PC 0x5BD600.
    void ZClothTracker::AddClothInfo(Glacier::ZREF rHitmanAs)
    {
        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const auto dressQuality = pGameData->m_Hitman3->m_pCurrentSuit->m_eDressQuality;
        float fQuality;
        switch (dressQuality)
        {
        case 0:
            fQuality = 0.7f;
            break;
        case 1:
            fQuality = 0.3f;
            break;
        case 2:
            fQuality = 0.1f;
            break;
        case 3:
            fQuality = 0.0f;
            break;
        case 4:
            fQuality = 0.5f;
            break;
        default:
            break;
        }

        SClothInfo info{};
        info.rHitmanAs = rHitmanAs;
        info.fDisguiseQuality = fQuality;
        info.bDisguiseBlown = false;
        m_Clothes.Add(info);
    }

    // PC 0x5C91C0 is shared code which copies only the first pointer-sized word.
    // Copying arrays or scalar data here would not match the original vptr-only operation.
    void ZClothTracker::CopyData(const Glacier::ZEventBase* source)
    {
        std::memcpy(static_cast<void*>(this), static_cast<const void*>(source), sizeof(void*));
    }

    // PC 0x5BD8A0. Script calls can mutate the arrays, so entries are re-fetched by index.
    void ZClothTracker::FrameUpdate()
    {
        if (s_debugInspectors && m_iCurrInspectCloth != -1)
            for (uint32_t i = 0; i < m_Inspectors.Count(); ++i)
                if (m_Inspectors[i].iClothIdx == m_iCurrInspectCloth)
                    Glacier::ZGEOM::RefToPtr(m_Inspectors[i].rSeerActor)->BaseGeom()->ParentGroup();

        const double inspectTime = static_cast<double>(m_fInspectTime) - Glacier::g_pSysInterface->DeltaFrameTime;
        m_fInspectTime = static_cast<float>(inspectTime);
        if (inspectTime > 0.0) return;
        m_fInspectTime = 0.1f;
        const float timeScale = static_cast<float>(Glacier::g_pSysInterface->DeltaFrameTime * 10.0);
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* hitman = game->m_Hitman3;
        Glacier::ZVector3 hitmanPosition;
        hitman->GetRootPoint(hitmanPosition);

        const auto sendPerception = [game](Glacier::ZGEOM* actor, int event, int state, int extra)
        {
            auto* player = game->m_Hitman3;
            Glacier::ZVector3 position, actorPosition;
            player->GetWorldPosition(position);
            actor->GetWorldPosition(actorPosition);
            SClothPerception packet{
                event, Glacier::vdist(position, actorPosition), position,
                game->m_rPlayer, state, player->m_pCurrentSuit->GetRef(),
                static_cast<float>(static_cast<double>(Glacier::g_pSysInterface->FrameTime.secs) * 0.0009765625), extra};
            Glacier::ScriptSendCommand(actor, 0x91F, &packet);
        };

        uint32_t index = 0;
        while (index < m_Inspectors.Count())
        {
            auto* actor = static_cast<ZHM3Actor*>(Glacier::ZGEOM::RefToPtr(m_Inspectors[index].rSeerActor));
            if (actor && actor->IsDead())
            {
                m_Inspectors.RemoveByIdx(index);
                continue;
            }
            const uint32_t clothIndex = static_cast<uint32_t>(m_Inspectors[index].iClothIdx);
            const float maxQuality = m_Clothes[clothIndex].bDisguiseBlown ? 0.5f : 1.0f;
            const float baseRate = static_cast<float>(m_fNotorietySpeedMult * static_cast<double>(0.02f));
            if (m_Inspectors[index].bInvestigating)
            {
                auto* properties = m_Inspectors[index].rt_pActorProperty;
                float rate;
                if (properties && m_Inspectors[index].bKnownCloth)
                    rate = baseRate * properties->m_fRecognizeSpeedKnown;
                else
                {
                    float quality = m_Clothes[clothIndex].fDisguiseQuality;
                    if (hitman->m_pCurrentSuit->m_eDressQuality == eQualityHitman &&
                        hitman->GetCurrentZone() == eZone1 && !m_Inspectors[index].bNotorietyBlowCover)
                        quality = 0.0f;
                    rate = quality * baseRate;
                }
                if (m_Inspectors[index].bNotorietyBlowCover) rate = 50.0f;
                Glacier::ZVector3 actorPosition;
                actor->GetRootPoint(actorPosition);
                const float distance = Glacier::vdist(hitmanPosition, actorPosition);
                if (properties)
                {
                    // PC 0x63FD40 stores the scaled distance before its second comparison.
                    const double scaled = distance * static_cast<double>(0.0099999998f);
                    const float scaledDistance = static_cast<float>(scaled);
                    double distanceRate = 1.0;
                    if (!(scaled < properties->m_fInspectionDistMin))
                        distanceRate = scaledDistance > properties->m_fInspectionDistMax
                            ? 0.0
                            : 1.0 - (static_cast<double>(scaledDistance) - properties->m_fInspectionDistMin) /
                                (static_cast<double>(properties->m_fInspectionDistMax) - properties->m_fInspectionDistMin);
                    rate = static_cast<float>(distanceRate * rate);
                }
                else
                {
                    const double distanceMultiplier = static_cast<double>(m_fNotorietyDistMult) * m_fDiffSeeThroughDisguiseDistance;
                    const float nearDistance = static_cast<float>(100.0 * distanceMultiplier);
                    float farDistance = static_cast<float>(distanceMultiplier * 500.0);
                    if (actor->m_pSuspectedSuit == hitman->m_pCurrentSuit || m_Inspectors[index].fQuality < 0.000099999997f)
                    {
                        farDistance = 2000.0f;
                        rate = actor->m_Flags.m_bIsSearching ? 0.4f : 0.2f;
                    }
                    if (distance > nearDistance)
                        rate = distance <= farDistance
                            ? static_cast<float>((1.0 - (static_cast<double>(distance) - nearDistance) /
                                (static_cast<double>(farDistance) - nearDistance)) * rate)
                            : 0.0f;
                }
                if (hitman->GetCurrentZone() == eZoneMegaForbidden) rate = 100.0f;
                const bool wasSuspicious = m_Inspectors[index].fQuality < 0.5f;
                const bool wasRecognized = m_Inspectors[index].fQuality <= 0.0f;
                m_Inspectors[index].fQuality = static_cast<float>(m_Inspectors[index].fQuality -
                    static_cast<double>(rate) * m_fDiffSpeedMult * timeScale);
                double display = 100.0 - static_cast<double>(m_Inspectors[index].fQuality) * 100.0;
                if (display > static_cast<double>(0.1f) && display < 30.0) display = 30.0;
                if (display > game->m_OSD->m_fTargetDisguise) game->m_OSD->m_fTargetDisguise = static_cast<float>(display);
                float suspicion = static_cast<float>(100.0 - static_cast<double>(m_Inspectors[index].fQuality) * 100.0);
                if (suspicion > 100.0f) suspicion = 100.0f;
                if (suspicion > game->m_OSD->m_fTargetTension) game->m_OSD->m_fTargetTension = suspicion;
                if (!wasSuspicious && m_Inspectors[index].fQuality < 0.5f)
                    sendPerception(Glacier::ZGEOM::RefToPtr(m_Inspectors[index].rSeerActor), 2, 2, 25);
                if (!wasRecognized && m_Inspectors[index].fQuality <= 0.0f)
                {
                    const auto recognizedCloth = static_cast<uint32_t>(m_Inspectors[index].iClothIdx);
                    const bool alreadyBlown = m_Clothes[recognizedCloth].bDisguiseBlown;
                    m_Clothes[recognizedCloth].bDisguiseBlown = true;
                    bool notified = false;
                    for (uint32_t other = 0; other < m_Inspectors.Count(); ++other)
                    {
                        if (m_Inspectors[other].iClothIdx != m_Inspectors[index].iClothIdx || !m_Inspectors[other].bInvestigating)
                            continue;
                        m_Inspectors[other].fQuality = 0.0f;
                        sendPerception(Glacier::ZGEOM::RefToPtr(m_Inspectors[other].rSeerActor), 5, 4,
                            m_Inspectors[index].bNotorietyBlowCover ? 20 : 0);
                        notified = true;
                    }
                    if (notified && !alreadyBlown)
                    {
                        if (game->m_Hitman3->m_pCurrentSuit->m_eDressQuality != eQualityHitman)
                            ++ZHM3LevelControl::m_stats.m_lCoverBlown;
                        game->m_LevelControl->AddWitness(m_Inspectors[index].rSeerActor);
                    }
                }
                if (m_Inspectors[index].fQuality < 0.0f) m_Inspectors[index].fQuality = 0.0f;
                ++index;
            }
            else
            {
                const auto* properties = m_Inspectors[index].rt_pActorProperty;
                const double forgetTime = properties ? static_cast<double>(properties->m_iForgetTime) :
                    static_cast<double>(m_fDiffForgetMult) * 25.0;
                const float forgetRate = static_cast<float>(0.1f / forgetTime);
                m_Inspectors[index].fQuality = static_cast<float>(static_cast<double>(forgetRate) *
                    m_fDiffForgetMult * timeScale + m_Inspectors[index].fQuality);
                if (!(m_Inspectors[index].fQuality >= maxQuality)) ++index;
                else
                {
                    m_Inspectors[index].fQuality = maxQuality;
                    m_Inspectors.RemoveByIdx(index);
                }
            }
        }
    }

    DEFINE_ROUT_CLASS_NAMED(ZClothTracker, ZGEOM, ClothTracker, 48, 0,
        0x0080F540, ClothTrackerProperties::InspectTime, Glacier::ZEventBase, nullptr);
}
