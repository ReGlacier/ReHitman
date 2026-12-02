#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/CIngameMap.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeaponCustom.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <Glacier/ZMessageResolver.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZAllocMany.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/ScriptEngine/ScriptEngine.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <cstring>
#include <Glacier/Geom/ZParticleEmitter.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>


namespace Hitman
{
    namespace
    {
        Glacier::ZMessageResolver StealTapeMessage("StealTape"); // PC 0x74A880
        static_assert(eCharacterType_Target == 3 && eCharacterType_OptionalTarget == 6);
    }

    ZHM3LevelControl::ZHM3LevelControl()
        : m_fHitmanDiedAt(0.0f)
        , m_pMusicController(ZUniMemory::New<ZMusicController>())
        , m_rHitmanChangeClothesSubscribers(2, 0)
        , m_WeaponsUsedToKill(0x80)
        , m_WeaponsFired(0x80)
        , m_iNumWeaponsUsed(0)
        , m_iNumDisguisesUsed(0)
        , m_bTapeStolen(false)
        , m_iCustomWeaponsStart(0)
        , m_HarmedCharacters(64, 0)
        , m_fTimeSinceLastOneliner(0.0f)
        , m_lObjectiveHiddenFlags(0)
        , m_lObjectiveCompletedFlags(0)
        , m_bShowNotoriety(false)
        , m_pNormalWeaponStorage(nullptr)
        , m_pSmuggleWeaponStorage(nullptr)
        // Hideout skips the base PostInit2 setup; keep its optional filter idle on reused arena memory.
        , m_pPFCollection(nullptr)
        , m_pPF(nullptr)
        , m_pPFSet(nullptr)
        , m_fPFBlend(0.0f)
        , m_PFFadeDir(0)
        , m_rBreathEmitter(0)
        , m_rWaterSplashParticleSystem(0)
    {
        for (auto& target : m_arTargets) target = 0;
        for (auto& weapon : m_arTargetsKilledWith) weapon = 0;
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelControl = this;
    }

    ZHM3LevelControl::~ZHM3LevelControl() = default;

    void ZHM3LevelControl::End()
    {
        ZUniMemory::Delete(m_pMusicController);
        m_pMusicController = nullptr;
    }

    int ZHM3LevelControl::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        ZASSERT(StealTapeMessage.m_MessageID != 0);
        if (command == StealTapeMessage.m_MessageID)
            m_stats.m_iTapeStolen = 0;
        m_pMusicController->Command(command, data);
        return 0;
    }

    void ZHM3LevelControl::MusicInit()
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        m_pMusicController->Initialize(m_Music, gameData->m_Hitman3);
        ZASSERT(m_pBaseGeom);
        m_pMusicController->m_rNotifyTarget = m_pBaseGeom->GetRef();
        for (int i = 0; i < 63; ++i)
            m_pMusicController->AddSound(m_Music, i);
        const float markers57[] = {5.9439998f, 11.981f, 23.173f, 40.355999f, 57.553001f};
        const float markers56[] = {15.525f, 19.596001f, 28.438f};
        const float markers55[] = {24.017f, 39.479f, 47.741001f, 83.731003f, 95.747002f};
        const float markers54[] = {7.244f, 23.312f, 55.912998f, 89.488998f, 135.489f, 171.084f};
        for (int i = 0; i < 5; ++i) m_pMusicController->SetMusicMarker(i, markers57[i], 57);
        for (int i = 0; i < 3; ++i) m_pMusicController->SetMusicMarker(i, markers56[i], 56);
        for (int i = 0; i < 5; ++i) m_pMusicController->SetMusicMarker(i, markers55[i], 55);
        for (int i = 0; i < 6; ++i) m_pMusicController->SetMusicMarker(i, markers54[i], 54);
        m_pMusicController->ResetActionList();
        m_pMusicController->ClearPlayList(0);
        m_pMusicController->AddToPlayList(1, 58, 0, 0.0f, 2.0f, 0.0f)->m_lFlags |= 1u;
    }

    void ZHM3LevelControl::DisguiseUsed(Glacier::ZREF ref)
    {
        auto* disguise = Glacier::ZGEOM::RefCast<ZHM3HmAs>(ref);
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (disguise == gameData->m_Hitman3->m_pHMAsHM) return;
        for (int i = 0; i < m_iNumDisguisesUsed; ++i)
        {
            auto* previous = Glacier::ZGEOM::RefCast<ZHM3HmAs>(m_pDisguisesUsed[i]);
            if (previous->m_iDisguiseGroup == disguise->m_iDisguiseGroup || previous == disguise)
                return;
        }
        if (m_iNumDisguisesUsed < 63)
            m_pDisguisesUsed[m_iNumDisguisesUsed++] = ref;
    }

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

    void ZHM3LevelControl::AddWitness(Glacier::ZREF rActor)
    {
        if (m_rtWitnesses.Exists(rActor))
            return;

        if (g_lNotifyWitnessAdded)
            static_cast<void>(Glacier::ZGEOM::RefToPtr(rActor));

        m_rtWitnesses.Add(rActor);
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

    void ZHM3LevelControl::ChangeToDeadIcon(ZHM3Actor* actor)
    {
        const auto deadIcon = actor->GetDeadIcon();
        const auto ref = actor->GetRef();
        auto* map = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_IngameMap;
        if (!map) return;
        auto* oldIcon = map->GetIcon(ref);
        if (!oldIcon) return;
        map->RemoveIcon(oldIcon);
        SIconInstance icon;
        std::memset(&icon, 0, sizeof(icon));
        icon.rGeomObj = ref;
        icon.bVisible = true;
        icon.iIconIndex = deadIcon;
        map->AddIcon(&icon, false);
    }

    void ZHM3LevelControl::CharacterHarmed(Glacier::ZREF ref)
    {
        auto* actor = Glacier::ZGEOM::RefCast<ZHM3Actor>(ref);
        if (!actor->m_Flags.m_bLastDamageWeaponOwnerIsHitman || m_HarmedCharacters.Exists(ref))
            return;
        m_HarmedCharacters.Add(ref);
        switch (actor->m_eCharacterType)
        {
        case eCharacterType_Civilian: ++m_stats.m_iCiviliansHarmed; break;
        case eCharacterType_Enemy: ++m_stats.m_iGuardsHarmed; break;
        case eCharacterType_VIP: ++m_stats.m_iVIPsHarmed; break;
        case eCharacterType_Target: case eCharacterType_OptionalTarget: ++m_stats.m_iTargetsHarmed; break;
        case eCharacterType_Policeman: ++m_stats.m_iPolicemenHarmed; break;
        default: break;
        }
    }

    void ZHM3LevelControl::CharacterKilled(Glacier::ZREF ref)
    {
        auto* actor = Glacier::ZGEOM::RefCast<ZHM3Actor>(ref);
        if (!actor->m_Flags.m_bAccidentKilled && actor->m_Flags.m_bLastDamageWeaponOwnerIsHitman)
        {
            const bool harmed = m_HarmedCharacters.Exists(ref);
            if (harmed) m_HarmedCharacters.Remove(ref);
            switch (actor->m_eCharacterType)
            {
            case eCharacterType_Civilian:
                ++m_stats.m_iCiviliansKilled;
                if (harmed) --m_stats.m_iCiviliansHarmed;
                break;
            case eCharacterType_Enemy:
                ++m_stats.m_iGuardsKilled;
                if (harmed) --m_stats.m_iGuardsHarmed;
                break;
            case eCharacterType_VIP:
                ++m_stats.m_iVIPsKilled;
                if (harmed) --m_stats.m_iVIPsHarmed;
                break;
            case eCharacterType_Target: case eCharacterType_OptionalTarget:
                ++m_stats.m_iTargetsKilled;
                if (harmed) --m_stats.m_iTargetsHarmed;
                break;
            case eCharacterType_Policeman:
                ++m_stats.m_iPolicemenKilled;
                if (harmed) --m_stats.m_iPolicemenHarmed;
                break;
            default: break;
            }
        }
        ChangeToDeadIcon(actor);
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if ((actor->m_ExtraFlags.loadSaveMask2 & 0x20000u) &&
            actor->m_eCharacterType != eCharacterType_OptionalTarget &&
            actor->m_eCharacterType != eCharacterType_Target && gameData->m_LevelControl)
            ++m_stats.m_iNonTargetsDiscovered;
        ZASSERT(m_pBaseGeom);
        const auto message = Glacier::g_pSysInterface->m_pEngineData->RegisterZMsg(
            "CharacterKilled", 0, __FILE__, __LINE__);
        m_pBaseGeom->SendCommand(m_pBaseGeom, message, &ref);
    }

    void ZHM3LevelControl::Init()
    {
        MusicInit();
        m_vN.x = 0.0f;
        m_vN.y = 1.0f;
        m_vN.z = 0.0f;
        std::memset(&m_stats, 0, sizeof(m_stats));
        m_iSyringeUsed_HeartAttack = 2;
        m_iSyringeUsed_Poison = 2;
        m_iSyringeUsed_Anastetic = 2;
    }

    void ZHM3LevelControl::CopyData(const Glacier::ZEventBase* source)
    {
        m_fHitmanDiedAt = static_cast<const ZHM3LevelControl*>(source)->m_fHitmanDiedAt;
    }

    void ZHM3LevelControl::LoadSave(Glacier::ISerializerStream& stream, bool saving)
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        gameData->m_IngameMap->LoadSaveSelfOnly(stream, saving);
        stream.ExchangeRaw(Glacier::ZToken::Void, &m_stats, sizeof(m_stats));
    }

    // These empty/default bodies are the actual shared PC implementations,
    // not substitutes for unreversed behavior. See the slot table in the dossier.
    bool ZHM3LevelControl::HitmanHideWeapon() { return true; }
    void ZHM3LevelControl::HitmanDragBody(Glacier::ZGEOM*) {}
    void ZHM3LevelControl::HitmanDropDeadBody(unsigned int, int) {}
    void ZHM3LevelControl::HitmanPickupItem(Glacier::ZItem*) {}
    void ZHM3LevelControl::HitmanDropItem(Glacier::ZItem*) {}
    void ZHM3LevelControl::HitmanUseItem(Glacier::ZItem*) {}
    void ZHM3LevelControl::HitmanThrowItem(Glacier::ZItem*) {}
    Glacier::Animation::Header* ZHM3LevelControl::HitmanGetCurrentUBAnim(unsigned int*) { return nullptr; }
    void ZHM3LevelControl::HitmanNearDeath() {}
    bool ZHM3LevelControl::OnHitmanMayAttackCloseCombat(ZHM3ItemWeapon*, ZHM3Actor*) { return true; }
    bool ZHM3LevelControl::OnHitmanMayStrangulateTarget(ZHM3Actor*) { return true; }
    bool ZHM3LevelControl::OnHitmanMayDisarmTarget(ZHM3Actor*) { return true; }
    void ZHM3LevelControl::OnHitmanTakeHumanShield(ZHM3Actor*) {}
    void ZHM3LevelControl::OnHitmanUnpackSniper() {}
    void ZHM3LevelControl::OnHitmanCloseInventory() {}
    void ZHM3LevelControl::OnDropHitmanClothBundle(ZHM3ClothBundle*) {}
    void ZHM3LevelControl::BombExploded(ZHM3ItemBomb*) {}
    void ZHM3LevelControl::OnBombPlaced(ZHM3ItemBomb*) {}
    void ZHM3LevelControl::BombAddedToHitman(Glacier::ZItem*) {}
    void ZHM3LevelControl::CalculateExtraStats() {}
    void ZHM3LevelControl::TerminateScene() {}
    bool ZHM3LevelControl::IsHitmanAllowedHere(ESecurityZone, ZHM3HmAs*, Glacier::ZGEOM*, Glacier::ZItem*, Glacier::ZItem*) { return true; }
    bool ZHM3LevelControl::IsIgnoredWeapon(Glacier::ZItemWeapon*) { return false; }
    bool ZHM3LevelControl::IsWeaponFoundAtHitman(bool& found)
    {
        found = false;
        return false;
    }
    void ZHM3LevelControl::TransferHitmanWeaponsToActor(Glacier::ZREF, bool& transferred) { transferred = false; }
    bool ZHM3LevelControl::CanHMSyringeTarget(ZHM3Actor*, ZHM3ItemWeapon*) { return true; }
    bool ZHM3LevelControl::CanHMSyringeItem(ZHM3Item*, ZHM3ItemWeapon*) { return true; }
    bool ZHM3LevelControl::CanHitmanFiberWireTarget(ZHM3Actor*) { return true; }
    bool ZHM3LevelControl::CanHMPutItemIntoElevator(Glacier::ZGEOM*) { return false; }
    void ZHM3LevelControl::OnObjectExplode(Glacier::ZGEOM*) {}
    bool ZHM3LevelControl::CanHMOperateElevatorButton(Glacier::ZAction*, bool& handled)
    {
        handled = false;
        return false;
    }
    void ZHM3LevelControl::OnActorDropItemsInHand(ZHM3Actor*) {}
    bool ZHM3LevelControl::CanHMPlaceItemToContainer(Glacier::ZItemContainer*, bool& handled)
    {
        handled = false;
        return false;
    }
    bool ZHM3LevelControl::CanHMRetrieveItemFromContainer(Glacier::ZItemContainer*, bool& handled)
    {
        handled = false;
        return false;
    }
    bool ZHM3LevelControl::PlaceItemToContainer(Glacier::ZItemContainer*, Glacier::ZItem*) { return false; }
    bool ZHM3LevelControl::RetrieveItemFromContainer(Glacier::ZItemContainer*, Glacier::ZItem*) { return false; }
    void ZHM3LevelControl::OnHitmanPlaceItemToContainer(Glacier::ZItemContainer*, Glacier::ZItem*) {}
    void ZHM3LevelControl::OnHitmanRetrieveItemFromContainer(Glacier::ZItemContainer*, Glacier::ZItem*) {}
    bool ZHM3LevelControl::CanHitmanOperateGenericAction(Glacier::ZAction*, bool& handled)
    {
        handled = false;
        return false;
    }
    void ZHM3LevelControl::OnHitmanBreakUtilBox(Glacier::ZGEOM*) {}
    void ZHM3LevelControl::OnUtilBoxRepaired(Glacier::ZGEOM*) {}
    void ZHM3LevelControl::OnPickLockOpenDoor(Glacier::ZGEOM*) {}
    void ZHM3LevelControl::OnOpenedDoorWithKeycard(Glacier::ZGEOM*) {}
    void ZHM3LevelControl::OnHitmanReloadWeapon(Glacier::ZItem*) {}
    void ZHM3LevelControl::OnHitmanPickupWeapon(Glacier::ZItem*) {}
    void ZHM3LevelControl::OnHitmanPickupItem(Glacier::ZItem*) {}
    void ZHM3LevelControl::OnHitmanDisarmNPC(ZHM3Actor*) {}
    void ZHM3LevelControl::OnHitmanPutWeaponRightHandItem(Glacier::ZItem*) {}
    void ZHM3LevelControl::OnHitmanPlacedBomb() {}
    void ZHM3LevelControl::OnHitmanUseSyringeOnItem(ZHM3Item*) {}
    void ZHM3LevelControl::OnHitmanHideInCloset(Glacier::ZGEOM*) {}

    void ZHM3LevelControl::HitmanDied()
    {
        auto* list = Glacier::ZLIST::m_TrackLinkObjectsInstance;
        if (!list || !list->m_pZList)
            return;
        Glacier::RefRun run;
        const auto* refs = list->m_pZList;
        refs->RunInitNxtRef(&run);
        for (Glacier::ZREF ref = refs->RunNxtRef(&run); run; ref = refs->RunNxtRef(&run))
        {
            if (auto* geom = Glacier::ZGEOM::RefToPtr(ref))
                Glacier::ScriptSendCommand(geom, static_cast<Glacier::ZMSGID>(0x81D), nullptr);
        }
    }

    void ZHM3LevelControl::OnHitmanChangeClothes(ZHM3HmAs* clothes, Glacier::ZGEOM*)
    {
        Glacier::RefRun run;
        m_rHitmanChangeClothesSubscribers.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_rHitmanChangeClothesSubscribers.RunNxtRef(&run);
             run; ref = m_rHitmanChangeClothesSubscribers.RunNxtRef(&run))
        {
            if (ref)
            {
                auto* receiver = Glacier::ZGEOM::RefToPtr(ref);
                Glacier::ZREF clothesRef = clothes->GetRef();
                receiver->SendCommand(static_cast<Glacier::ZMSGID>(2079), &clothesRef, nullptr);
            }
        }
    }

    void ZHM3LevelControl::SubscribeHitmanChangeClothes(Glacier::ZREF subscriber)
    {
        SubscribeHitmanChangeClothesReturnAL(subscriber);
    }

    uint8_t ZHM3LevelControl::SubscribeHitmanChangeClothesReturnAL(Glacier::ZREF subscriber)
    {
        // PC 0x6ACAF2 tests AL from Exists; both exits preserve AL through the epilogue.
        if (m_rHitmanChangeClothesSubscribers.Exists(subscriber))
            return 1;
        // REFTAB::Add (0x42E320) returns a payload pointer, NOT a success flag.
        // Preserve its low byte; a successful insertion can therefore produce zero.
        return static_cast<uint8_t>(reinterpret_cast<uintptr_t>(
            m_rHitmanChangeClothesSubscribers.Add(subscriber)));
    }

    void ZHM3LevelControl::SetTargetNum(Glacier::ZREF target, int targetNumber)
    {
        const int index = targetNumber - 1;
        ZASSERT(index >= 0);
        ZASSERT(index < 6);
        m_arTargets[index] = target;
    }

    void ZHM3LevelControl::GetShootIntoGroundData(float* p1, float* p2, float* p3, float* normal)
    {
        p1[0] = m_vP1.x; p1[1] = m_vP1.y; p1[2] = m_vP1.z;
        p2[0] = m_vP2.x; p2[1] = m_vP2.y; p2[2] = m_vP2.z;
        p3[0] = m_vP3.x; p3[1] = m_vP3.y; p3[2] = m_vP3.z;
        normal[0] = m_vN.x; normal[1] = m_vN.y; normal[2] = m_vN.z;
    }

    bool ZHM3LevelControl::HitmanWeaponStorageExists(bool normalStorage)
    {
        return normalStorage ? m_pNormalWeaponStorage != nullptr : m_pSmuggleWeaponStorage != nullptr;
    }

    bool ZHM3LevelControl::CanHitmanUseSyringe(EHM3ItemType type) const
    {
        if (Glacier::g_pSysInterface->m_pEngineData->m_bInfAmmo)
            return true;
        switch (type)
        {
        case EHM3ItemType::eHM3CC_Syringe_Anastetic_01: return m_iSyringeUsed_Anastetic > 0;
        case EHM3ItemType::eHM3CC_Syringe_HeartAttack_01: return m_iSyringeUsed_HeartAttack > 0;
        case EHM3ItemType::eHM3CC_Syringe_Poison_01: return m_iSyringeUsed_Poison > 0;
        default: return true;
        }
    }

    int ZHM3LevelControl::GetSyringeUsed(EHM3ItemType type) const
    {
        if (Glacier::g_pSysInterface->m_pEngineData->m_bInfAmmo)
            return 999;
        switch (type)
        {
        case EHM3ItemType::eHM3CC_Syringe_Anastetic_01: return m_iSyringeUsed_Anastetic;
        case EHM3ItemType::eHM3CC_Syringe_HeartAttack_01: return m_iSyringeUsed_HeartAttack;
        case EHM3ItemType::eHM3CC_Syringe_Poison_01: return m_iSyringeUsed_Poison;
        default: return 0;
        }
    }

    void ZHM3LevelControl::WeaponUsed(Glacier::ZREF weapon, Glacier::ZREF target)
    {
        for (int i = 0; i < 6; ++i)
        {
            if (m_arTargets[i] == target)
            {
                m_arTargetsKilledWith[i] = weapon;
                break;
            }
        }
        auto* geom = Glacier::ZGEOM::RefToPtr(weapon);
        if (!geom)
            return;
        auto* itemTemplate = Glacier::geom_cast<ZHM3ItemTemplateWeapon>(geom);
        if (!itemTemplate)
        {
            auto* item = Glacier::geom_cast<ZHM3ItemWeapon>(geom);
            if (!item)
                return;
            itemTemplate = ZHM3ItemTool::GetHM3ItemTemplateWeapon(item);
        }
        const int ref = static_cast<int>(itemTemplate->GetRef());
        if (auto* count = m_WeaponsUsedToKill.Get(ref))
            ++*count;
        else
            m_WeaponsUsedToKill.Put(ref, 1u);
    }

    ZHM3ItemTemplateWeapon* ZHM3LevelControl::GetMostUsedWeapon()
    {
        uint32_t cursor = 0;
        unsigned int maximum = 0;
        Glacier::ZREF ref = 0;
        while (const auto* node = m_WeaponsUsedToKill.Next(&cursor))
        {
            if (node->m_Value > maximum)
            {
                maximum = node->m_Value;
                ref = static_cast<Glacier::ZREF>(node->m_Key);
            }
        }
        auto* geom = Glacier::ZGEOM::RefToPtr(ref);
        auto* result = Glacier::geom_cast<ZHM3ItemTemplateWeapon>(geom);
        ZASSERT(!geom || result);
        return result;
    }

    int ZHM3LevelControl::GetNoisyShots()
    {
        unsigned int count = 0;
        uint32_t cursor = 0;
        while (const auto* node = m_WeaponsFired.Next(&cursor))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(node->m_Key));
            if (!geom)
                continue;
            auto* itemTemplate = Glacier::geom_cast<ZHM3ItemTemplateWeapon>(geom);
            ZASSERT(itemTemplate);
            if (itemTemplate->GetSilencerType() == ESilencerType::eNotSilent)
                count += node->m_Value;
        }
        return static_cast<int>(count);
    }

    int ZHM3LevelControl::GetWeaponKills(EHM3ItemType type)
    {
        int count = 0;
        uint32_t cursor = 0;
        while (const auto* node = m_WeaponsUsedToKill.Next(&cursor))
        {
            auto* itemTemplate = Glacier::ZGEOM::RefCast<ZHM3ItemTemplateWeapon>(static_cast<Glacier::ZREF>(node->m_Key));
            if (itemTemplate && itemTemplate->GetHM3ItemType() == type)
                count = static_cast<int>(node->m_Value);
        }
        return count;
    }

    int ZHM3LevelControl::GetCustomWeaponsInventoryCount()
    {
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        auto* inventory = gameData->m_Hitman3->m_pInventory;
        int count = 0;
        if (!inventory)
            return count;
        Glacier::RefRun run;
        inventory->RunInitNxtRef(&run);
        for (Glacier::ZREF ref = inventory->RunNxtRef(&run); run; ref = inventory->RunNxtRef(&run))
        {
            auto* item = Glacier::ZGEOM::RefCast<Glacier::ZItem>(ref);
            if (!item)
                continue;
            if (Glacier::geom_cast<ZHM3ItemWeaponCustom>(item))
                ++count;
            else if (auto* container = Glacier::geom_cast<ZHM3ItemContainer>(item))
            {
                const auto* contents = container->GetContainedItems();
                if (!contents)
                    continue;
                Glacier::RefRun contentRun;
                contents->RunInitNxtRef(&contentRun);
                for (Glacier::ZREF contentRef = contents->RunNxtRef(&contentRun);
                     contentRun; contentRef = contents->RunNxtRef(&contentRun))
                {
                    auto* containedItem = Glacier::ZGEOM::RefCast<Glacier::ZItem>(contentRef);
                    if (containedItem && Glacier::geom_cast<ZHM3ItemWeaponCustom>(containedItem))
                        ++count;
                }
            }
        }
        return count;
    }

    int ZHM3LevelControl::CalcActorCount()
    {
        auto* list = Glacier::ZLIST::m_TrackLinkObjectsInstance;
        const auto* refs = list->m_pZList;
        int count = 0;
        if (!refs)
            return count;
        Glacier::RefRun run;
        refs->RunInitNxtRef(&run);
        for (Glacier::ZREF ref = refs->RunNxtRef(&run); run; ref = refs->RunNxtRef(&run))
        {
            auto* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (geom && Glacier::geom_cast<Glacier::ZGEOM>(geom) && Glacier::geom_cast<Glacier::ZActor>(geom))
            {
                auto* actor = Glacier::geom_cast<ZHM3Actor>(geom);
                if (actor->m_eActorSpecies == EActorSpecies::eHuman)
                    ++count;
            }
        }
        return count;
    }

    bool ZHM3LevelControl::IsContainerAllowedHere(Glacier::ZREF ref)
    {
        auto* container = Glacier::ZGEOM::RefCast<ZHM3ItemContainer>(ref);
        if (!container)
            return true;
        Glacier::ZVector3 worldPosition;
        container->GetWorldPosition(worldPosition);
        Glacier::RefRun run;
        m_rtSuitcaseBoxes.RunInitNxtRef(&run);
        for (Glacier::ZREF boxRef = m_rtSuitcaseBoxes.RunNxtRef(&run);
             run; boxRef = m_rtSuitcaseBoxes.RunNxtRef(&run))
        {
            auto* box = Glacier::ZGEOM::RefCast<Glacier::ZBoxPrimitive>(boxRef);
            if (box)
            {
                Glacier::ZVector3 localPosition = worldPosition;
                box->GetLocalPoint(localPosition);
                if (box->CheckPointInside(localPosition, 0.0f))
                    return true;
            }
        }
        return false;
    }

    STATIC_CLASS_VAR_IMPL(ZHM3LevelControl, SLevelStats, m_stats, 0x009B3B38, {});
    STATIC_CLASS_VAR_IMPL(ZHM3LevelControl, int32_t, g_lNotifyWitnessAdded, 0x009B3B28, 0);
    int32_t& ZHM3LevelControl::g_iShotHitsNr = m_stats.m_iShotsHit;
    int32_t& ZHM3LevelControl::g_iHeadShotsNr = m_stats.m_iHeadShots;
    int32_t& ZHM3LevelControl::g_iCleanKillsNr = m_stats.m_iCleanKills;
    int32_t& ZHM3LevelControl::g_iCleanTargetKillsNr = m_stats.m_iCleanTargetKills;
}