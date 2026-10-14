#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <BloodMoney/Game/ZHitmanWeaponStorage.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <Glacier/Items/ZItemTemplateAmmo.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        ZHM3GameData& GameData() { return *static_cast<ZHM3GameData*>(Glacier::g_pGameData); }
    }
    void ZHM3LevelControl::TestCloth()
    {
        auto* hitman = GameData().m_Hitman3;
        int visited = 0;
        Glacier::RefRun run;
        m_rtClothlist.RunInitNxtRef(&run);
        for (auto ref = m_rtClothlist.RunNxtRef(&run); run; ref = m_rtClothlist.RunNxtRef(&run))
        {
            if (ref == hitman->m_pCurrentSuit->GetRef())
                ++visited;
            else if (visited)
            {
                auto* suit = static_cast<ZHM3HmAs*>(Glacier::ZGEOM::RefToPtr(ref));
                hitman->ChangeIntoNewClothes(suit, nullptr, false, nullptr, 0);
                ++visited;
                break;
            }
        }
        if (visited != 2 && m_rtClothlist.Count())
        {
            auto* suit = static_cast<ZHM3HmAs*>(Glacier::ZGEOM::RefToPtr(m_rtClothlist.GetRefNr(0)));
            hitman->ChangeIntoNewClothes(suit, nullptr, false, nullptr, 0);
        }
    }

    bool ZHM3LevelControl::ObjectiveExists(int objective, bool includeHidden)
    {
        return GameData().m_BriefingControl.ObjectiveExists(objective, includeHidden);
    }
    bool ZHM3LevelControl::IsObjectiveCompleted(int objective)
    {
        return GameData().m_BriefingControl.IsObjectiveCompleted(objective);
    }
    void ZHM3LevelControl::ChangeObjectiveText(int objective, const char* text)
    {
        GameData().m_BriefingControl.ChangeObjectiveText(objective, text);
    }
    void ZHM3LevelControl::ClearChangedObjectiveText(int objective)
    {
        GameData().m_BriefingControl.ClearChangedObjectiveText(objective);
    }
    void ZHM3LevelControl::ChangeObjectivePath(int objective, const char* path)
    {
        GameData().m_BriefingControl.ChangeObjectivePath(objective, path);
    }
    void ZHM3LevelControl::ClearChangedObjectivePath(int objective)
    {
        GameData().m_BriefingControl.ClearChangedObjectivePath(objective);
    }
    bool ZHM3LevelControl::IsHitmanAllowed()
    {
        auto* hitman = GameData().m_Hitman3;
        if (!hitman) return true;
        auto* right = hitman->GetRHandItem();
        auto* left = hitman->GetLHandItem();
        auto zone = hitman->m_eCustomZone;
        if (zone == eZoneUNDEFINED) zone = hitman->m_eRoomZone;
        if (zone == eZoneUNDEFINED) zone = eZone1;
        return IsHitmanAllowedHere(zone, hitman->m_pCurrentSuit, hitman->m_pHeadWear, right, left);
    }
    int ZHM3LevelControl::StartEventMusic(int music)
    {
        auto* entry = m_pMusicController->EventMusic(music, 0);
        if (music == 19 || music == 21) entry->m_lFlags |= 0x210u;
        return static_cast<int>(m_pMusicController->m_rMusic);
    }
    void ZHM3LevelControl::AudioAddPauseObject(Glacier::ZREF object)
    {
        m_rtAudioPauseObjects.Add(object);
    }
    void ZHM3LevelControl::SetShootIntoGroundData(Glacier::SExtendedImpactInfo* impact)
    {
        impact->pBaseGeom->GetRootPoint(impact->vP1);
        impact->pBaseGeom->GetRootPoint(impact->vP2);
        impact->pBaseGeom->GetRootPoint(impact->vP3);
        const auto edge1 = impact->vP3 - impact->vP1;
        const auto edge0 = impact->vP2 - impact->vP1;
        Glacier::vcross(m_vN, edge1, edge0);
        Glacier::vnorm(m_vN);
        m_vP1 = impact->vP1;
        m_vP2 = impact->vP2;
        m_vP3 = impact->vP3;
    }
    void ZHM3LevelControl::SetHitmanWeaponStorage(ZHitmanWeaponStorage* storage)
    {
        if (storage->m_eType != ZHitmanWeaponStorage::NORMAL) m_pSmuggleWeaponStorage = storage;
        else m_pNormalWeaponStorage = storage;
    }
    void ZHM3LevelControl::AddWeaponToHitmanWeaponStorage(ZHM3ItemWeapon* weapon, bool normalStorage)
    {
        (normalStorage ? m_pNormalWeaponStorage : m_pSmuggleWeaponStorage)->PlaceWeaponInStorage(weapon);
    }
    void ZHM3LevelControl::IncBodiesFound(ZHM3Actor* actor)
    {
        if (!actor || actor->m_Flags.m_bAccidentKilled) return;
        if (actor->m_eCharacterType == eCharacterType_Target || actor->m_eCharacterType == eCharacterType_OptionalTarget) ++m_stats.m_lTargetBodiesFound;
        else ++m_stats.m_lBodiesFound;
    }
    void ZHM3LevelControl::IncAccidentKills(ZHM3Actor* actor, bool force)
    {
        if (actor && !actor->m_Flags.m_bAccidentKilled && (force || !actor->m_pLastDamageFromWeapon))
        {
            ++m_stats.m_iAccidentKills;
            actor->m_Flags.m_bAccidentKilled = true;
        }
    }
    void ZHM3LevelControl::IncShotCount(ZHM3ItemWeapon* weapon)
    {
        auto* itemTemplate = Glacier::geom_cast<ZHM3ItemTemplateWeapon>(weapon->GetItemTemplate());
        ZASSERT(itemTemplate);
        const int key = static_cast<int>(itemTemplate->GetRef());
        if (auto* count = m_WeaponsFired.Get(key)) ++*count;
        else m_WeaponsFired.Put(key, 1u, true);
        m_stats.m_lShotsFired += itemTemplate->GetAmmoTemplate(0)->GetProjectilesPerShot();
    }
}
