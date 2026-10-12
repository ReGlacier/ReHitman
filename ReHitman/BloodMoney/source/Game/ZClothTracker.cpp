#include <BloodMoney/Game/ZClothTracker.h>

#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3ActorProperties.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/ZREF.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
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
        inspector.iClothIdx = static_cast<uint8_t>(clothIdx);
        inspector.bInvestigating = true;
        inspector.bKnownCloth = pProps != nullptr ? IsKnownHitman(pProps, rHitmanAs) : false;
        inspector.bNotorietyBlowCover = false;
        m_Inspectors.Add(inspector);
        return true;
    }

    // PC 0x5BD600.
    void ZClothTracker::AddClothInfo(Glacier::ZREF rHitmanAs)
    {
        // The initial disguise quality depends on the current difficulty level; the
        // binary reaches it through the pointer at ZHitman3+0xFD0.
        auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const int difficulty = pGameData != nullptr ? static_cast<int>(pGameData->GetDifficulty()) : 0;
        float fQuality;
        switch (difficulty)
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
            fQuality = 1.0f;
            break;
        default:
            ZASSERT(false);
            fQuality = 0.0f;
            break;
        }

        SClothInfo info{};
        info.rHitmanAs = rHitmanAs;
        info.fDisguiseQuality = fQuality;
        info.bDisguiseBlown = false;
        m_Clothes.Add(info);
    }
}
