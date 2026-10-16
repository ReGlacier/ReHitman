#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/ZSTL/ZHash.h>

#include <BloodMoney/Game/Items/EHM3ItemType.h>
#include <BloodMoney/Game/LevelControls/ESecurityZone.h>

namespace Glacier
{
    class ZPostFilterCollectionEvent;
    class ZPostFilterEvent;
    class ZPostFilterSetEvent;
    struct SExtendedImpactInfo;
}

namespace Hitman
{
    class ZHM3Actor;
    class ZHM3HmAs;
    class ZHM3Item;
    class ZHM3ItemBomb;
    class ZHM3ItemWeapon;
    class ZHM3ClothBundle;
    class ZHM3ItemTemplateWeapon;
    struct SLevelStats;

    class ZMusicController;

    class ZHitmanWeaponStorage;
    using ZPostFilterCollectionEvent = Glacier::ZPostFilterCollectionEvent;
    using ZPostFilterEvent = Glacier::ZPostFilterEvent;
    using ZPostFilterSetEvent = Glacier::ZPostFilterSetEvent;


    class ZHM3LevelControl : public Glacier::CBaseEvent<Glacier::ZBoxPrimitive>
    {
    public:
        // static
        // PC constructs this base through derived controllers; no standalone producer.
        DECLARE_ROUT_CLASS(ZHM3LevelControl);
        STATIC_CLASS_VAR(ZHM3LevelControl, SLevelStats, m_stats);
        STATIC_CLASS_VAR(ZHM3LevelControl, int32_t, g_lNotifyWitnessAdded);
        static int32_t& g_iShotHitsNr;
        static int32_t& g_iHeadShotsNr;
        static int32_t& g_iCleanKillsNr;
        static int32_t& g_iCleanTargetKillsNr;

        ZHM3LevelControl();
        ~ZHM3LevelControl() override;

        // Inherited PC slots (no new entries).
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void PostInit2() override;
        void End() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        void CopyData(const Glacier::ZEventBase* source) override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;

        // Own PC slots [36, 101), in their original order.
        virtual void MusicInit();
        virtual void CharacterKilled(Glacier::ZREF actorRef);
        virtual void CharacterHarmed(Glacier::ZREF actorRef);
        virtual bool HitmanHideWeapon();
        virtual void HitmanDragBody(Glacier::ZGEOM *);
        virtual void HitmanDropDeadBody(unsigned int,int);
        virtual void HitmanPickupItem(Glacier::ZItem *);
        virtual void HitmanDropItem(Glacier::ZItem *);
        virtual void HitmanUseItem(Glacier::ZItem *);
        virtual void HitmanThrowItem(Glacier::ZItem *);
        virtual Glacier::Animation::Header* HitmanGetCurrentUBAnim(unsigned int *);
        virtual void HitmanDied();
        virtual void HitmanNearDeath();
        virtual bool OnHitmanMayAttackCloseCombat(ZHM3ItemWeapon *,ZHM3Actor *);
        virtual bool OnHitmanMayStrangulateTarget(ZHM3Actor *);
        virtual bool OnHitmanMayDisarmTarget(ZHM3Actor *);
        virtual void OnHitmanTakeHumanShield(ZHM3Actor *);
        virtual void OnHitmanUnpackSniper();
        virtual void OnHitmanCloseInventory();
        virtual void OnHitmanChangeClothes(ZHM3HmAs *, Glacier::ZGEOM *);
        virtual void OnDropHitmanClothBundle(ZHM3ClothBundle *);
        virtual void BombExploded(ZHM3ItemBomb *);
        virtual void OnBombPlaced(ZHM3ItemBomb *);
        virtual void BombAddedToHitman(Glacier::ZItem *);
        virtual void MissionFailed(char const* messageDialog);
        virtual void CalculateExtraStats();
        virtual void MissionCompleted();
        virtual void MissionCompleted2();
        virtual void TerminateScene();
        virtual void CompleteObjective(int, bool);
        virtual void UnCompleteObjective(int);
        virtual void HideObjective(int);
        virtual void UnHideObjective(int);
        virtual bool IsHitmanAllowedHere(ESecurityZone,ZHM3HmAs *, Glacier::ZGEOM *, Glacier::ZItem *, Glacier::ZItem *);
        virtual bool IsIgnoredWeapon(Glacier::ZItemWeapon *);
        virtual bool IsWeaponFoundAtHitman(bool &);
        virtual void TransferHitmanWeaponsToActor(Glacier::ZREF itemRef, bool&);
        virtual bool CanHMSyringeTarget(ZHM3Actor *, ZHM3ItemWeapon *);
        virtual bool CanHMSyringeItem(ZHM3Item *,ZHM3ItemWeapon *);
        virtual bool CanHitmanFiberWireTarget(ZHM3Actor *);
        virtual bool CanHMPutItemIntoElevator(Glacier::ZGEOM *);
        virtual void OnObjectExplode(Glacier::ZGEOM *);
        virtual bool CanHMOperateElevatorButton(Glacier::ZAction *,bool &);
        virtual void OnActorDropItemsInHand(ZHM3Actor *);
        virtual void DisguiseUsed(Glacier::ZREF);
        virtual bool CanHMPlaceItemToContainer(Glacier::ZItemContainer *,bool &);
        virtual bool CanHMRetrieveItemFromContainer(Glacier::ZItemContainer *,bool &);
        virtual bool PlaceItemToContainer(Glacier::ZItemContainer *,Glacier::ZItem *);
        virtual bool RetrieveItemFromContainer(Glacier::ZItemContainer *, Glacier::ZItem *);
        virtual void OnHitmanPlaceItemToContainer(Glacier::ZItemContainer *,Glacier::ZItem *);
        virtual void OnHitmanRetrieveItemFromContainer(Glacier::ZItemContainer *,Glacier::ZItem *);
        virtual bool CanHitmanOperateGenericAction(Glacier::ZAction *,bool &);
        virtual void OnHitmanBreakUtilBox(Glacier::ZGEOM *);
        virtual void OnUtilBoxRepaired(Glacier::ZGEOM *);
        virtual void OnPickLockOpenDoor(Glacier::ZGEOM *);
        virtual void OnOpenedDoorWithKeycard(Glacier::ZGEOM *);
        virtual void OnHitmanReloadWeapon(Glacier::ZItem *);
        virtual void OnHitmanPickupWeapon(Glacier::ZItem *);
        virtual void OnHitmanPickupItem(Glacier::ZItem *);
        virtual void OnHitmanDisarmNPC(ZHM3Actor *);
        virtual void OnHitmanPutWeaponRightHandItem(Glacier::ZItem *);
        virtual void OnHitmanPlacedBomb();
        virtual void OnHitmanUseSyringeOnItem(ZHM3Item *);
        virtual void OnHitmanUseSyringe(EHM3ItemType);
        virtual void OnHitmanHideInCloset(Glacier::ZGEOM *);

        Glacier::ZParticleEmitter* AllocBreathEmitter(Glacier::ZGROUP* pDestination);
        void AddWitness(Glacier::ZREF rActor);
        void IncCleanKills(Glacier::ZREF rActor);
        Glacier::ZREF GetWaterSplashParticlesystem() const;
        void SubscribeHitmanChangeClothes(Glacier::ZREF subscriber);
        uint8_t SubscribeHitmanChangeClothesReturnAL(Glacier::ZREF subscriber);
        void SetTargetNum(Glacier::ZREF target, int targetNumber);
        void GetShootIntoGroundData(float* p1, float* p2, float* p3, float* normal);
        bool HitmanWeaponStorageExists(bool normalStorage);
        bool CanHitmanUseSyringe(EHM3ItemType type) const;
        int GetSyringeUsed(EHM3ItemType type) const;
        void WeaponUsed(Glacier::ZREF weapon, Glacier::ZREF target);
        void ChangeToDeadIcon(ZHM3Actor* actor);
        ZHM3ItemTemplateWeapon* GetMostUsedWeapon();
        int GetNoisyShots();
        int GetWeaponKills(EHM3ItemType type);
        int GetCustomWeaponsInventoryCount();
        int CalcActorCount();
        void EmptyHMInventory();
        void TestCloth();
        bool IsContainerAllowedHere(Glacier::ZREF container);
        void InitializeInventoryPostFilter();
        void UpdateInventoryPostFilter();
        bool ObjectiveExists(int objective, bool includeHidden);
        bool IsObjectiveCompleted(int objective);
        void ChangeObjectiveText(int objective, const char* text);
        void ClearChangedObjectiveText(int objective);
        void ChangeObjectivePath(int objective, const char* path);
        void ClearChangedObjectivePath(int objective);
        bool IsHitmanAllowed();
        int StartEventMusic(int music);
        void AudioAddPauseObject(Glacier::ZREF object);
        void SetShootIntoGroundData(Glacier::SExtendedImpactInfo* impact);
        void SetHitmanWeaponStorage(ZHitmanWeaponStorage* storage);
        void AddWeaponToHitmanWeaponStorage(ZHM3ItemWeapon* weapon, bool normalStorage);
        void IncBodiesFound(ZHM3Actor* actor);
        void IncAccidentKills(ZHM3Actor* actor, bool force = false);
        void IncShotCount(ZHM3ItemWeapon* weapon);

        /**
         *  In-game level controls size stats
         *
         *  Hideout     - 0x618
         *  M00         - 0x6B8
         *  M01         - 0x5EC
         *  M02         - 0x664
         *  M03         - 0x6E0
         *  M04         - 0x77C
         *  M05         - 0x734
         *  M06         - 0x88C
         *  M07         - 0x5E0 (Original size is here), M07 - cropped mission from game
         *  M08         - 0x664
         *  M09         - 0x65C
         *  M10         - 0x604
         *  M11         - 0x6C0
         *  M12         - 0x62C
         *  M13         - 0x668
         *
         *  PC constructor 0x6AEDF0 initializes the final references at
         *  +0x5D0/+0x5D4; derived PC factories begin their data at +0x5D8.
         */
        float m_fHitmanDiedAt; //+0x30
        ZMusicController* m_pMusicController;
        Glacier::ZSDOwner m_Music;
        int m_iMusicDefinition;
        Glacier::REFTAB m_rHitmanChangeClothesSubscribers;
        Glacier::ZIntHash m_WeaponsUsedToKill;
        Glacier::ZIntHash m_WeaponsFired;
        int m_iNumWeaponsUsed;
        Glacier::ZREF m_pDisguisesUsed[64];
        int m_iNumDisguisesUsed;
        bool m_bTapeStolen;
        RE_ADD_PADDING(3);
        int m_iCustomWeaponsStart;
        int m_iActorCount;
        Glacier::ZREF m_arTargets[6];
        Glacier::ZREF m_arTargetsKilledWith[6];
        Glacier::REFTAB m_HarmedCharacters;
        Glacier::REFTAB32 m_rtAudioPauseObjects;
        Glacier::TIMETYPE m_fTimeSinceLastOneliner;
        int m_lObjectiveHiddenFlags;
        int m_lObjectiveCompletedFlags;
        bool m_bShowNotoriety;
        RE_ADD_PADDING(3);
        ZHitmanWeaponStorage* m_pNormalWeaponStorage;
        ZHitmanWeaponStorage* m_pSmuggleWeaponStorage;
        Glacier::ZVector3 m_vP1;
        Glacier::ZVector3 m_vP2;
        Glacier::ZVector3 m_vP3;
        Glacier::ZVector3 m_vN;
        int m_iSyringeUsed_HeartAttack;
        int m_iSyringeUsed_Poison;
        int m_iSyringeUsed_Anastetic;
        ZPostFilterCollectionEvent* m_pPFCollection;
        ZPostFilterEvent* m_pPF;
        ZPostFilterSetEvent* m_pPFSet;
        float m_fPFBlend;
        int m_PFFadeDir;
        Glacier::REFTAB32 m_BeginningItems;
        Glacier::REFTAB32 m_rtClothlist;
        Glacier::REFTAB32 m_rtWitnesses;
        Glacier::ZREF m_rSecurityDevice;
        Glacier::REFTAB32 m_rtSuitcaseBoxes;
        Glacier::ZREF m_rBreathEmitter;
        Glacier::ZREF m_rWaterSplashParticleSystem;
    };
    RE_VERIFY_SIZE(ZHM3LevelControl, 0x5D8); // Verified
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_fHitmanDiedAt, 0x30);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_pMusicController, 0x34);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_Music, 0x38);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_iMusicDefinition, 0x48);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_rHitmanChangeClothesSubscribers, 0x4C);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_WeaponsUsedToKill, 0x68);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_WeaponsFired, 0x88);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_iNumWeaponsUsed, 0xA8);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_pDisguisesUsed, 0xAC);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_iNumDisguisesUsed, 0x1AC);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_bTapeStolen, 0x1B0);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_iCustomWeaponsStart, 0x1B4);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_iActorCount, 0x1B8);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_arTargets, 0x1BC);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_arTargetsKilledWith, 0x1D4);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_HarmedCharacters, 0x1EC);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_rtAudioPauseObjects, 0x208);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_fTimeSinceLastOneliner, 0x2B4);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_lObjectiveHiddenFlags, 0x2B8);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_lObjectiveCompletedFlags, 0x2BC);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_bShowNotoriety, 0x2C0);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_pNormalWeaponStorage, 0x2C4);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_pSmuggleWeaponStorage, 0x2C8);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_vP1, 0x2CC);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_vP2, 0x2D8);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_vP3, 0x2E4);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_vN, 0x2F0);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_iSyringeUsed_HeartAttack, 0x2FC);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_iSyringeUsed_Poison, 0x300);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_iSyringeUsed_Anastetic, 0x304);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_pPFCollection, 0x308);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_pPF, 0x30C);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_pPFSet, 0x310);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_fPFBlend, 0x314);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_PFFadeDir, 0x318);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_BeginningItems, 0x31C);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_rtClothlist, 0x3C8);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_rtWitnesses, 0x474);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_rSecurityDevice, 0x520);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_rtSuitcaseBoxes, 0x524);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_rBreathEmitter, 0x5D0);
    RE_VERIFY_OFFSET(ZHM3LevelControl, m_rWaterSplashParticleSystem, 0x5D4);
}
