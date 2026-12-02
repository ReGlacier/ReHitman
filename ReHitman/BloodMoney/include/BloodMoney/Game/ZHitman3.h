#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Glacier.h>
#include <Glacier/ZSTL/zstring.h>
#include <Glacier/ZSTL/ZArray.h>
#include <Glacier/Physics/SBodyGMR.h>
#include <Glacier/ZAction.h>

#include <BloodMoney/Game/LevelControls/ESecurityZone.h>
#include <BloodMoney/Game/Actions/EHM3Action.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>
#include <BloodMoney/Game/ZHM3MovementGuideList.h>
#include <BloodMoney/Game/ZHM3ClothBundle.h>
#include <BloodMoney/Game/ZHitman3AutoAim.h>

namespace Glacier { class ZPostFilterAnimEvent; }

namespace Hitman
{
    // fwds
    struct SDoorInfoRequest;
    class CInventory;
    class ZHitman3;
    class ZHM3Actor;
    struct ZHM3Damage;
    class ZHM3ItemContainer;
    class ZHM3ItemTemplateWeapon;
    class ZHM3ItemWeapon;
    class ZHM3ItemBomb;
    class ZHM3ItemAmmo;
    class ZHM3HmAs;
    class ZTie;
    struct CEaseInOut;
    struct ZTimeMultEffectControl : public Glacier::RTP::cBase
    {
        ZTimeMultEffectControl(); // PC 0x5F9850
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        STATIC_CLASS_VAR(ZTimeMultEffectControl, Glacier::RTP::ZPropertyInfo, Info);
        float m_fOriginalTimeMult;
        float m_fWantedTimeMult;
        float m_fCurrentTimeMult;
        Glacier::TIMETYPE m_ttEaseInStartTime;
        Glacier::TIMETYPE m_ttEaseInEndTime;
        Glacier::TIMETYPE m_ttEaseOutEndTime;
        bool m_bActive;
        RE_ADD_PADDING(3);

        void Activate(float fWantedTimeMult, float fEaseInSecs, float fEaseOutSecs); // PC 0x5F3330
        void Stop();
        void Update(); // PC 0x5F33C0
    };
    RE_VERIFY_SIZE(ZTimeMultEffectControl, 0x20);
    struct ZHM3Camera;
    struct ZHitman3AutoAim;
    struct ZHM3MovementGuideToMatPos;
    struct ZHM3MovementGuideList;
    struct ZHM3MovementHugWall;

    // enums
    enum eHideStuffState {
        eHideNone = 0,
        eHideFront = 1,
        eHideBehind = 2,
        eHideSide = 3,
    };

    struct SCombineItems
    {
        EHM3ItemType m_eItemType1;
        EHM3ItemType m_eItemType2;
        Glacier::ZGROUP* m_pCombineGroup;
    };
    RE_VERIFY_SIZE(SCombineItems, 0xC);

    struct SNearEnemy
    {
        ZHM3Actor* m_pActor;
        float      m_fDistance;
        float      m_fAngle;
        bool       m_bVisibleOnScreen;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(SNearEnemy, 0x10);

    struct SDualWeapons
    {
        ZHM3ItemTemplateWeapon* m_pTemplate;
        ZHM3ItemWeapon* m_pRight;
        ZHM3ItemWeapon* m_pLeft;
        int32_t m_nRightAmmo;
        int32_t m_nLeftAmmo;
    };
    RE_VERIFY_SIZE(SDualWeapons, 0x14);

    struct SRailInfo
    {
        Glacier::ZGEOM* pRailGeom;
        Glacier::ZVector3 vP1;
        Glacier::ZVector3 vP2;
        Glacier::ZVector3 vP3;
        Glacier::ZVector3 vColiPt;
    };
    RE_VERIFY_SIZE(SRailInfo, 0x34);

    // aliases
    using ZStackArrayLocalizedActionNames = Glacier::ZStackArray<61, Glacier::zstring>;

    using ZStackArrayCombineItemList = Glacier::ZStackArray<10, SCombineItems>; // 124
    RE_VERIFY_SIZE(ZStackArrayCombineItemList, 124);

    using ZStackArrayNearEnemiesList = Glacier::ZStackArrayInsert<5, SNearEnemy, float>; // 104
    RE_VERIFY_SIZE(ZStackArrayNearEnemiesList, 104);

    using ZStackArrayDualWeaponsTemplateList = Glacier::ZStackArray<10, SDualWeapons>; // 204
    RE_VERIFY_SIZE(ZStackArrayDualWeaponsTemplateList, 204);

    using ZStackArrayPlantedBombs = Glacier::ZStackArray<3, ZHM3ItemBomb*>;
    RE_VERIFY_SIZE(ZStackArrayPlantedBombs, 0x10);

	struct ZHM3Inventory
	{
	    ZHM3Inventory(); // PC 0x617DB0

	    // methods
        void InitInventory(); // PC 0x618910
        void CycleInventoryToHands(); // PC 0x618620
        // PC 0x6186E0. Resolves the HM3 item type of a geom that belongs to the HM3 item
        // family by testing it against each concrete HM3 class (templates first, then the
        // runtime items). Returns eHM3NoType for a null or unrecognised geom.
        EHM3ItemType GetItemType(Glacier::ZGEOM* pItem);
        int32_t GetWeaponAmmoCount(Glacier::ZItemWeapon* weapon); // PC 0x618130
        Glacier::ZREF IsItemInInventory(const char* itemName, bool templateName) const;
        Glacier::ZItem* GetItemInInventory(EHM3ItemType type);
        Glacier::ZItem* AddItemToInventory(Glacier::ZREF item); // PC 0x618550
        Glacier::ZItem* AddItemToInventory(const char* itemName, bool allowDuplicate);
        Glacier::ZItem* AddItemToInventory(EHM3ItemType type, bool allowDuplicate);
        ZHM3ItemTemplateWeapon* GetWeaponTemplateInWeaponsGroup(EHM3ItemType type);
        void RemoveWeaponsFromInventory(Glacier::REFTAB* keep); // PC 0x618290

        // members
		CInventory* m_pInventoryEvent;
		Glacier::REFTAB* m_pInventory;
		Glacier::ZGROUP* m_pWeaponsGroup;
	};
	RE_VERIFY_SIZE(ZHM3Inventory, 0xC);

	class ZHM3InputControl
	{
	public:
	    ZHM3InputControl(); // PC 0x617940

        void Update(); // PC 0x617CD0
        void UpdateBaseMovementsPC(); // PC 0x6179B0
        void UpdateBaseMovementsConsole(); // PC 0x617A80

	        // types
        struct MoveFlags
        {
            uint16_t m_bLeanLeft : 1;
            uint16_t m_bLeanRight : 1;
            uint16_t m_bLeanLeftShoot : 1;
            uint16_t m_bLeanRightShoot : 1;
            uint16_t m_bRunToggle : 1;
            uint16_t m_bMovementIncrease : 1;
            uint16_t m_bMovementDecrease : 1;
            uint16_t m_bCrouchSneak : 1;
            uint16_t m_bRun : 1;
        };

        struct WeaponFlags
        {
            uint8_t m_bFire : 1;
            uint8_t m_bFire2 : 1;
            uint8_t m_bReload : 1;
        };

        struct CameraFlags
        {
            uint8_t m_bToggleCamera;
            uint8_t m_bCameraZoomIn;
            uint8_t m_bCameraZoomOut;
            uint8_t m_bCameraZoom;
        };

        // vtbl
        virtual void LoadObject(Glacier::IInputSerializerStream& stream);
        virtual void SaveObject(Glacier::IOutputSerializerStream& stream);

        // members
        MoveFlags m_Movements;
        WeaponFlags m_Weapons;
        RE_ADD_PADDING(1);
        CameraFlags m_Camera;
        bool m_bDropBody;
        bool m_bCancelExit;
        bool m_bDropItem;
        bool m_bThrowItem;
        bool m_bPickupItem;
        bool m_bUseAction;
        bool m_bActive;
        RE_ADD_PADDING(1);
        float m_fCutSeqTime;
        float m_fThrowTime;
	};
	RE_VERIFY_SIZE(ZHM3InputControl, 0x1C);

    class ZHM3MovementControl;
    class ZHitman3ControlBase
    {
    public:
        explicit ZHitman3ControlBase(ZHM3MovementControl* control);

        // PC 0x795EF0: fourteen slots, Update first; no virtual destructor.
        virtual void Update() = 0;
        virtual void Activate();
        virtual void SetHitmanMovementStatus();
        virtual void SetTurn(Glacier::ZVector2& turn);
        virtual void SetTurnSpeed(float speed);
        virtual float* GetMove();
        virtual bool GetTurnHitmanFaceCameraDirection();
        virtual void GetCameraVector(Glacier::ZVector3& vector);
        virtual void CalcSetMoveSpeedFromVect(Glacier::ZMat3x3& matrix, Glacier::ZVector3& vector, Glacier::ZVector2& input);
        virtual void UpdateMovementSpeedMult();
        virtual float GetRecoilScaleX();
        virtual float GetRecoilScaleY();
        virtual void LoadObject(Glacier::IInputSerializerStream& stream);
        virtual void SaveObject(Glacier::IOutputSerializerStream& stream);
        Glacier::ZVector2 m_vMove;
        ZHM3MovementControl* m_pControl;
    };
    RE_VERIFY_SIZE(ZHitman3ControlBase, 0x10);
    RE_VERIFY_OFFSET(ZHitman3ControlBase, m_vMove, 0x4);
    RE_VERIFY_OFFSET(ZHitman3ControlBase, m_pControl, 0xC);
    class ZHitman3ControlMouseBase : public ZHitman3ControlBase
    {
    public:
        explicit ZHitman3ControlMouseBase(ZHM3MovementControl* control);
        void Update() override; // PC 0x4715C0, native no-op
        void Activate() override; // PC 0x62CA50
        void UpdateMovementSpeedMult() override; // PC 0x62D6F0
        void SetMovementSpeedPrc(float speed); // PC 0x62C2E0, nonvirtual

        int32_t m_iMovementSpeedStep; // 0x10
        float m_fWantedMovementSpeedPrc; // 0x14
    };
    RE_VERIFY_SIZE(ZHitman3ControlMouseBase, 0x18);
    RE_VERIFY_OFFSET(ZHitman3ControlMouseBase, m_iMovementSpeedStep, 0x10);
    RE_VERIFY_OFFSET(ZHitman3ControlMouseBase, m_fWantedMovementSpeedPrc, 0x14);

    // Non-polymorphic secondary base; its owner pointer is the whole subobject.
    struct ZHitman3ControlTurnCalcFacingBase
    {
        explicit ZHitman3ControlTurnCalcFacingBase(ZHM3MovementControl* control);
        void CalcFacing(Glacier::ZVector3& direction, float alignment); // PC 0x62C790
        void AdjustFacingToMovement(const Glacier::ZVector2& input, Glacier::ZVector3& direction); // PC 0x62C950
        void SetNoTurnStrafeStatus(const Glacier::ZVector3& direction); // PC 0x62D220

        ZHitman3* m_pHitman;
    };
    RE_VERIFY_SIZE(ZHitman3ControlTurnCalcFacingBase, 0x4);

    class ZHitman3ControlMouseStrafe : public ZHitman3ControlMouseBase
    {
    public:
        explicit ZHitman3ControlMouseStrafe(ZHM3MovementControl* control);
        void Update() override; // PC 0x62D830
        void SetHitmanMovementStatus() override; // PC 0x62CAA0
        void SetTurnSpeed(float speed) override; // PC 0x62CC80
        void GetCameraVector(Glacier::ZVector3& vector) override; // PC 0x62D060
        float GetRecoilScaleX() override; // PC 0x62CA80
        float GetRecoilScaleY() override; // PC 0x62CA90
        void UpdateTurn(); // PC 0x62CAB0
        void UpdateMove(); // PC 0x62CC20
    };
    RE_VERIFY_SIZE(ZHitman3ControlMouseStrafe, 0x18);

    class ZHitman3ControlMouse : public ZHitman3ControlMouseBase, public ZHitman3ControlTurnCalcFacingBase
    {
    public:
        explicit ZHitman3ControlMouse(ZHM3MovementControl* control); // PC 0x62CCF0
        void Update() override; // PC 0x62D840
        void SetHitmanMovementStatus() override; // PC 0x62D950
        void SetTurn(Glacier::ZVector2& turn) override; // PC 0x62CF60
        void UpdateTurn(); // PC 0x62CD50
        void SetStrafeMovementStatus(); // PC 0x62CE10
        void UpdateIdleFacing(); // PC 0x62CEB0

        float m_fMoveLength; // 0x1C
        float m_fMoveAngle; // 0x20
    };
    RE_VERIFY_SIZE(ZHitman3ControlMouse, 0x24);
    RE_VERIFY_OFFSET(ZHitman3ControlMouse, m_pHitman, 0x18);
    RE_VERIFY_OFFSET(ZHitman3ControlMouse, m_fMoveLength, 0x1C);
    RE_VERIFY_OFFSET(ZHitman3ControlMouse, m_fMoveAngle, 0x20);

    class ZHitman3ControlConsoleStrafe : public ZHitman3ControlBase
    {
    public:
        explicit ZHitman3ControlConsoleStrafe(ZHM3MovementControl* control);
        void Update() override; // PC 0x62E1A0, shared tail 0x62CF70
        void SetTurn(Glacier::ZVector2& turn) override; // PC 0x62D0A0
        void GetCameraVector(Glacier::ZVector3& vector) override; // PC 0x62D060
        void UpdateTurn(); // PC 0x62DAB0

        Glacier::ZVector2 m_vStickMove; // 0x10
        float m_fMoveLength; // 0x18
        float m_fMoveAngle; // 0x1C
        Glacier::ZVector2 m_vStickTurn; // 0x20
        float m_fTurnLength; // 0x28
        float m_fTurnAngle; // 0x2C
    };
    RE_VERIFY_SIZE(ZHitman3ControlConsoleStrafe, 0x30);
    RE_VERIFY_OFFSET(ZHitman3ControlConsoleStrafe, m_vStickMove, 0x10);
    RE_VERIFY_OFFSET(ZHitman3ControlConsoleStrafe, m_fMoveLength, 0x18);
    RE_VERIFY_OFFSET(ZHitman3ControlConsoleStrafe, m_fMoveAngle, 0x1C);
    RE_VERIFY_OFFSET(ZHitman3ControlConsoleStrafe, m_vStickTurn, 0x20);
    RE_VERIFY_OFFSET(ZHitman3ControlConsoleStrafe, m_fTurnLength, 0x28);
    RE_VERIFY_OFFSET(ZHitman3ControlConsoleStrafe, m_fTurnAngle, 0x2C);

    class ZHitman3ControlConsole : public ZHitman3ControlBase, public ZHitman3ControlTurnCalcFacingBase
    {
    public:
        explicit ZHitman3ControlConsole(ZHM3MovementControl* control); // PC 0x62D100
        void Update() override; // PC 0x62DBB0
        void SetHitmanMovementStatus() override; // PC 0x62E370
        void SetTurn(Glacier::ZVector2& turn) override; // PC 0x62D3E0
        void UpdateTurn(); // PC 0x62D160
        void UpdateIdleFacing(); // PC 0x62D330
        void SetStrafeMovementStatus(); // PC 0x62DCE0

        Glacier::ZVector2 m_vStickMove; // 0x14
        float m_fMoveLength; // 0x1C
        float m_fMoveAngle; // 0x20
        Glacier::TIMETYPE m_ttLastTurn; // 0x24
    };
    RE_VERIFY_SIZE(ZHitman3ControlConsole, 0x28);
    RE_VERIFY_OFFSET(ZHitman3ControlConsole, m_pHitman, 0x10);
    RE_VERIFY_OFFSET(ZHitman3ControlConsole, m_vStickMove, 0x14);
    RE_VERIFY_OFFSET(ZHitman3ControlConsole, m_fMoveLength, 0x1C);
    RE_VERIFY_OFFSET(ZHitman3ControlConsole, m_fMoveAngle, 0x20);
    RE_VERIFY_OFFSET(ZHitman3ControlConsole, m_ttLastTurn, 0x24);

    // Shared native input state, also consumed by the scope camera.
    STATIC_GLOBAL_CLASS_INSTANCE(float, g_fHitmanControlTurnX); // PC 0x9B112C
    STATIC_GLOBAL_CLASS_INSTANCE(float, g_fHitmanControlTurnY); // PC 0x9B1130
    STATIC_GLOBAL_CLASS_INSTANCE(float, g_fHitmanControlZoomTurnFactor); // PC 0x802B20
    STATIC_GLOBAL_CLASS_INSTANCE(int32_t, g_iHitmanMouseUpdateCamera); // PC 0x802B1C

	enum EMovementType : int
	{
		eMovementType_Strafe = 0,
		eMovementType_Normal = 1,
	};

	class ZHM3MovementControl
    {
    public:
        // vtbl
        virtual void LoadObject(Glacier::IInputSerializerStream& stream);
        virtual void SaveObject(Glacier::IOutputSerializerStream& stream);

        ZHM3MovementControl(); // PC 0x62DE20
        ~ZHM3MovementControl(); // PC 0x62D4F0, nonvirtual
        void CreateControls(); // PC 0x62D570
        double GetMovementSpeedPrc() const; // PC 0x62C3E0
        void Init(); // PC 0x62D540
        static bool UseGameController();
        void SetMovementControlType(EMovementType eMovementType); // PC 0x62C360

        // members
        bool m_bDisableMovement;
        RE_ADD_PADDING(3);
        Glacier::ZVector2 m_vTurn;
        Glacier::ZVector2 m_vTurnMultiplier;
        Glacier::ZVector3 m_vMoveSpeed;
        float m_fMovementSpeedPrc;
        ZHitman3ControlBase* m_pCurrentControl;
        ZHitman3ControlBase* m_pControlMouseStrafe;
        ZHitman3ControlBase* m_pControlMouse;
        ZHitman3ControlBase* m_pControlConsoleStrafe;
        ZHitman3ControlBase* m_pControlConsole;
        bool m_bStrafeModeActive;
        bool m_bNoTurnStrafeMode;
        bool m_bForceFaceCamera;
        RE_ADD_PADDING(1);
        float m_fTurnToWalkAngle;
        CEaseInOut* m_pTurnEaseInOut;
    };
    RE_VERIFY_SIZE(ZHM3MovementControl, 0x48);

    class ZHM3SegmentedLineColi
    {
    public:
        ZHM3SegmentedLineColi(); // PC 0x65AFB0
        void Update(); // PC 0x65AFE0

        Glacier::TIMETYPE m_fColiUpdateTime;
        float m_fDynamicTestDistance;
        bool m_bWorkColiStatic;
        bool m_bWorkColiDynamic;
        bool m_bAlternateDynamicStatic;
        RE_ADD_PADDING(1);
        int m_lTryingToHitCount;
        Glacier::ZVector3 m_vStart;
        Glacier::ZVector3 m_vEnd;
        float m_fColiLength;
        Glacier::ZVector3 m_vColiPos;
        Glacier::ZVector3 m_vColiNormal;
        Glacier::ZGEOM* m_pColiGeom;
        Glacier::ZGEOM* m_pWorkColiGeom;
    };
    RE_VERIFY_SIZE(ZHM3SegmentedLineColi, 0x4C);
    RE_VERIFY_OFFSET(ZHM3SegmentedLineColi, m_vStart, 0x10);
    RE_VERIFY_OFFSET(ZHM3SegmentedLineColi, m_vEnd, 0x1C);
    RE_VERIFY_OFFSET(ZHM3SegmentedLineColi, m_pColiGeom, 0x44);
    RE_VERIFY_OFFSET(ZHM3SegmentedLineColi, m_pWorkColiGeom, 0x48);

    // PC 0x9B3B54, used as the accuracy denominator by PC 0x679B20.
    extern int32_t g_iProjectilesFired;

    class ZHM3WeaponsControl
    {
    public:
        ZHM3WeaponsControl(); // PC 0x62E4C0
        ~ZHM3WeaponsControl(); // PC 0x62E5A0; deliberately nonvirtual
        void Init(); // PC 0x62E5C0
        void ControlRecoil(); // PC 0x62F720
        void AddRecoil(Glacier::ZVector2& result, const Glacier::ZVector2& scale); // PC 0x62F790
        void ControlWeaponUse(); // PC 0x630E90
        bool ControlUnarmedCombat(EHM3ItemType type); // PC 0x62EAF0
        bool ControlSpecialWeapons(ZHM3ItemWeapon* weapon, ZHM3ItemTemplateWeapon* itemTemplate); // PC 0x62F890
        void ControlWeapon(); // PC 0x6312E0
        bool CanUseWeaponMovement() const; // PC 0x62EC40
        bool CanUseWeaponStatus() const; // PC 0x62EC90
        bool CanReloadWeapon() const; // PC 0x62EF70
        bool HasClearMuzzle(); // PC 0x62ED30
        void GetAimPosition(Glacier::ZVector3& position, ZHM3ItemWeapon* weapon); // PC 0x630FE0
        void GetAutoAimPosition(Glacier::ZBaseGeom* target, Glacier::ZVector3& position); // PC 0x630870
        void AimWeapon(ZHM3ItemWeapon* weapon, Glacier::ZVector3& position); // PC 0x62F660
        void FireWeapon(ZHM3ItemWeapon* weapon); // PC 0x631120
        void HoldAim(); // PC 0x631280
        static Glacier::ZIKCALLBACK GetAimCallback();
        static void __fastcall AimReady(Glacier::ZGEOM* geom, void*);
        void ToggleScope(ZHM3ItemTemplateWeapon* itemTemplate); // PC 0x62E7A0
        void EnterScope(ZHM3ItemTemplateWeapon* itemTemplate); // PC 0x62E6E0
        void ToggleControllerScope(ZHM3ItemTemplateWeapon* itemTemplate); // PC 0x62E810
        static bool CanInfectItem(class ZHM3Item* item, EHM3ItemType type); // PC 0x62EE70
        void UpdateAimColi(); // PC 0x62F4B0
        void UpdateAimingAtTarget(); // PC 0x630800
        void GetPushCheckPoints(Glacier::ZGEOM* actor, Glacier::ZVector3& from,
            Glacier::ZVector3& to, int32_t& direction); // PC 0x62E8A0
        bool FallCheck(ZHM3Actor* actor, int32_t& direction); // PC 0x62E9C0

        // vtbl
        virtual void LoadObject(Glacier::IInputSerializerStream& stream);
        virtual void SaveObject(Glacier::IOutputSerializerStream& stream);

        // methods
        ZHitman3* Hitman() { return m_pHitman; }
        void OnWeaponFired(Glacier::ZItemWeapon* weapon); // PC 0x62E5D0
                bool IsFiringWeapon() const;
                void ResetFireWeapon();
                        int GetNumberOfAmmoClips(Glacier::ZItemWeapon* weapon);
                        void ReloadWeapon(Glacier::ZItemWeapon* weapon, bool force);
                        void UpdateWeaponBulletInfo(Glacier::ZItemWeapon* weapon);

        // types
        struct FireFlags {
            uint16_t m_bFireWeapon : 1;
            uint16_t m_bFireWeapon2 : 1;
            uint16_t m_bLastFireWeapon : 1;
            uint16_t m_bLastFireWeapon2 : 1;
            uint16_t m_bFireWeaponRelease : 1;
            uint16_t m_bFireWeapon2Release : 1;
            uint16_t m_bFireWeaponTap : 1;
            uint16_t m_bFireWeapon2Tap : 1;
            uint16_t m_bFireLock : 1;
            uint16_t m_bFireTargetCallBackWait : 1;
            uint16_t m_bReloadWeapon : 1;
            uint16_t m_bReloadCausedByEmptyWeapon : 1;
            uint16_t m_bHumanShieldAimModeActive : 1;
            uint16_t m_bEnableWeaponUse : 1;
        };

        struct DualActionFlags
        {
            unsigned char m_bDualActionEnabled : 1;
            unsigned char m_bDualActionAutoEnabled : 1;
        };

        struct WeaponInfo
        {
            Glacier::ZGEOM* m_pGround;
            Glacier::Animation::Header* m_pAnimReloadWeapon;
            Glacier::Animation::Header* m_pAnimChamberWeapon;
            Glacier::Animation::Header* m_pAnimReloadOneHand;
        };

        // PC 0x62F250; nonvirtual, shared by hand attachment and custom-weapon reload.
        void UpdateWeaponInfo(WeaponInfo* info, ZHM3ItemWeapon* weapon);
        Glacier::Animation::Header* GetCurrentReloadAnimation(); // PC 0x62ECC0

        // members
        ZHitman3* m_pHitman;
        Glacier::TIMETYPE m_ttLastAttackTime;
        Glacier::ZMSGID m_msgGetInventoryListPtr;
        FireFlags m_Flags;
        WeaponInfo m_RHandWeaponInfo;
        WeaponInfo m_LHandWeaponInfo;
        int32_t m_iNumberOfAmmoClips;
        int32_t m_iProjectilesInMagazine;
        int32_t m_iPrevProjectilesInMagazine;
        int32_t m_iNrAmmoProjectiles;
        Glacier::ZGEOM* m_pAimLastTarget;
        float m_fTargetDistance;
        ZHM3SegmentedLineColi* m_pSegAimColi;
        DualActionFlags m_DualFlags;
    };
    RE_VERIFY_SIZE(ZHM3WeaponsControl, 0x50);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_pHitman, 0x4);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_ttLastAttackTime, 0x08);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_msgGetInventoryListPtr, 0x0C);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_Flags, 0x0E);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_RHandWeaponInfo, 0x10);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_LHandWeaponInfo, 0x20);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_iNumberOfAmmoClips, 0x30);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_iProjectilesInMagazine, 0x34);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_iPrevProjectilesInMagazine, 0x38);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_iNrAmmoProjectiles, 0x3C);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_pAimLastTarget, 0x40);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_fTargetDistance, 0x44);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_pSegAimColi, 0x48);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl, m_DualFlags, 0x4C);
    RE_VERIFY_SIZE(ZHM3WeaponsControl::WeaponInfo, 0x10);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl::WeaponInfo, m_pGround, 0x00);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl::WeaponInfo, m_pAnimReloadWeapon, 0x04);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl::WeaponInfo, m_pAnimChamberWeapon, 0x08);
    RE_VERIFY_OFFSET(ZHM3WeaponsControl::WeaponInfo, m_pAnimReloadOneHand, 0x0C);

    class ZHM3ActionControl
    {
    public:
        ZHM3ActionControl(); // PC 0x617820
        void Init(); // PC 0x617650
        const char* GetCurrentActionName(); // PC 0x6171B0
        const char* GetActionName(EHM3Action action, Glacier::ZAction* actionObject); // PC 0x6167E0 (descriptive name)
        bool CheckCombineItems(Glacier::ZItem* item); // PC 0x617230
        bool HasPickupOrClothesAction(); // PC 0x616880 (descriptive name)
        void AutoPickupAmmo(Glacier::ZAction* action); // PC 0x616DD0 (descriptive name)
        bool CanLookKeyhole(Glacier::ZGEOM* geom, SDoorInfoRequest* request); // PC 0x6160B0
        EHM3Action GetCurrentActionDoorContextEnum(Glacier::ZAction* action, bool setCurrentObject); // PC 0x616B40
        EHM3Action GetActionEnumType(Glacier::EActionType type, Glacier::ZAction* action, bool setCurrentObject); // PC 0x6172F0
        void UpdateContextActions(Glacier::ZAction* action); // PC 0x616E40 (descriptive name)
        void UpdateAction(Glacier::ZAction* action); // PC 0x617770 (descriptive name)
        void Update(Glacier::ZAction* action); // PC 0x617860
        bool ActOnCurrentAction(); // PC 0x616280

        // vtbl
        virtual void LoadObject(Glacier::IInputSerializerStream& stream);
        virtual void SaveObject(Glacier::IOutputSerializerStream& stream);

        // members
        ZHitman3* m_pHitman;
        Glacier::ZREF m_rHitman;
        EHM3Action m_eCurrentAction;
        Glacier::ZGEOM* m_pCurrentActionObject;
        Glacier::ZAction* m_pCurrentZAction;
        Glacier::ZItem* m_pRightHandItem;
        Glacier::ZItem* m_pLeftHandItem;
        Glacier::ZItem* m_pCombineItem1;
        Glacier::ZItem* m_pCombineItem2;
        Glacier::ZGEOM* m_pCombineMaster;
        Glacier::ZItemContainer* m_pItemContainer;
        Glacier::ZItem* m_pPlaceRetrieveItem;
        ZStackArrayLocalizedActionNames m_LocalizedActionNames;
        Glacier::ZREF m_rNearestFrontEnemy;
        ZHM3Actor* m_pNearestFrontEnemy;
        float m_fNearestEnemyAngle;
        float m_fNearestEnemyFaceHitmanAngle;
    };
    RE_VERIFY_SIZE(ZHM3ActionControl, 0x324);
    RE_VERIFY_OFFSET(ZHM3ActionControl, m_pHitman, 0x4);
    RE_VERIFY_OFFSET(ZHM3ActionControl, m_eCurrentAction, 0xC);
    RE_VERIFY_OFFSET(ZHM3ActionControl, m_pCurrentZAction, 0x14);
    RE_VERIFY_OFFSET(ZHM3ActionControl, m_LocalizedActionNames, 0x34);
    RE_VERIFY_OFFSET(ZHM3ActionControl, m_rNearestFrontEnemy, 0x314);
    RE_VERIFY_OFFSET(ZHM3ActionControl, m_pNearestFrontEnemy, 0x318);
    RE_VERIFY_OFFSET(ZHM3ActionControl, m_fNearestEnemyFaceHitmanAngle, 0x320);

    /*
		Inheritance tree:
		ZHitman3:
			ZPlayer -> ZLNKWHANDS -> ZCTRLIKLNKOBJ -> ZIKLNKOBJ -> ZLNKOBJ -> ZSTDOBJ -> ZGEOM -> RTP::cBase -> ZSerializable -> ZSerializableBase
			ZHM3InputControl
			ZHM3MovementControl
			ZHM3WeaponsControl
			ZHM3Inventory
			ZHM3ActionControl
	*/
	class ZHitman3 : public Glacier::ZPlayer, public ZHM3InputControl, public ZHM3MovementControl, public ZHM3WeaponsControl, public ZHM3Inventory, public ZHM3ActionControl
	{
    public:
        // types
        struct Actions
        {
            bool m_bChangingClothes;
            bool m_bChangingClothesAllowed;
            bool m_bSneaking;
            bool m_bStrangulating;
            bool m_bInjecting;
            bool m_bPunching;
            bool m_bPushing;
            bool m_bClimbingHatch;
            float m_fInjectingTime;
            bool m_bLockPicking;
            char pad_0D[3];
        };
        RE_VERIFY_SIZE(Actions, 0x10);

        struct Enabled
        {
            bool m_bNightVisionEnabled;
            bool m_bBinocularsEnabled;
            bool m_bFacingEnabled;
        };
        RE_VERIFY_SIZE(Enabled, 0x3);

        struct SMovementLast
        {
            bool m_bIsInMotion;
            bool m_bIsWalking;
            bool m_bIsRunning;
            bool m_bIsCrouching;
            bool m_bIsSneaking;
            bool m_bIsCrouchSneaking;
            bool m_bIsOnLadder;
            bool m_bIsOnDrainPipe;
            bool m_bIsOnGuide;
        };
        RE_VERIFY_SIZE(SMovementLast, 0x9);

        struct SForceFlags
        {
            bool m_bForceCrouch;
            bool m_bDragPosForced;
        };
        RE_VERIFY_SIZE(SForceFlags, 0x2);

        ZHitman3(const char* name, Glacier::ZBaseGeom* baseGeom); // PC 0x603460
        void Initialize(); // PC 0x5F9CF0, nonvirtual
        void ControlBody() override; // PC slot 380, 0x5F87E0

        // PC registration 0x7457D0; identity is distinct from ZPlayer.
        DECLARE_GEOM_CLASS(ZHitman3, 0x2003E8u);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;

        // Existing PC identity slots 13..15.
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        ~ZHitman3() override;
        void ClassInit() override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        void ControlHands(); // PC 0x5EE940, nonvirtual
        int32_t GetAmmoFor(Glacier::ZItemWeapon* weapon) override; // PC 0x5FD990
        void SetAmmoFor(Glacier::ZItemWeapon* weapon, int amount) override; // PC 0x5FDAA0
        void Reload(Glacier::ZItem* item) override; // PC 0x5FBBB0
        void EnableControls() override; // PC 0x5EF680
        Glacier::ZREF AttachRHandItem(Glacier::ZREF item) override; // PC 0x6006F0
        Glacier::ZREF AttachLHandItem(Glacier::ZREF item) override; // PC 0x600760
        void CallBackAimInPosition() override; // PC 0x5F79E0
        void SetGroupPos(const float* matrix, const float* position) override; // PC 0x5F84A0
        void RemoveAimTarget(float time, Glacier::ZIKCALLBACK callback) override; // PC 0x5EEE40
                void ClassInit2() override;
                void ClassFrameUpdate() override;
                        void CreateMovements() override;
                void CreateActionDispatcher() override;
                bool RunLnkAction(Glacier::ZLnkAction* action) override;
                Glacier::ZLnkAction* CreateLnkAction(uint32_t actionId) override;
                bool ChangeMesh(Glacier::ZGROUP* clothes) override;
                bool IsInElevator() const override; // PC 0x600EF0; typed bool adapter, native ref also stored in m_rContainingElevator.
                float GetElevatorDeltaY() const override; // PC 0x5F27E0

        // Native overrides reuse existing inherited slots; no Hitman slots are appended.
        bool WantViewPrimHideUnhideRequest() const override;
        bool WantViewPrimHide(uint8_t lodControl, bool firstPersonCamera) const override;
        bool WantViewPrimHideMirrors(uint8_t lodControl) const override;
        bool Use2Skeletons() override;
        uint8_t GetLODMaskOverride() const override;
        uint8_t GetSortPriority() const override;
        void PostClassInit() override;
        int32_t ClassCommand(Glacier::ZMSGID message, void* data) override;
        void LocalStateIK() override;
        bool GetAttachedGeomMatPos(const Glacier::ZBaseGeom*, float*, float*) const override;
        void AnimEnd(Glacier::Animation::ActiveAnimation*, int) override;
        bool WantBloodOnHit() const override;
        void CalcAnimRemapNames() override;
        int32_t IKCallBackToId(Glacier::ZIKCALLBACK callback) override;
        Glacier::ZIKCALLBACK IKCallBackFromId(int) override;
        bool IsRunning() const override;
        bool IsSneaking() const override;
        void GetVisionPos(Glacier::ZVector3& position) override;
        Glacier::HANDSPICKUP ControlPickup(Glacier::ZItem* item) override;
        void ControlUseOneAlone(Glacier::ZREF reference) override;
        void ControlDrop(Glacier::ZItem* item) override;
        Glacier::Animation::Header* GetAimAnim(Glacier::Animation::Header**, uint32_t&) const override;
        int DontAnimateAttachers() override;
        void EmptyHands() override;
        Glacier::SREF PlayFootStep(Glacier::ZLNKWHANDS::EFootSide side) override;
        bool IsFirstPersonCamera() const override;
        float GetCombatStrength() override;
        void DragBody(Glacier::ZGEOM* body) override;
        bool IsWalking() override;
        bool HumanShieldLockSpineToHero() override;
        void CalcBonesFromMotion(const float*, const float*, const float*, const float*) override;
        void MovementControl(float* matrix, float* position, float* newMatrix, float* newPosition) override;
        bool IsValidEnemy(Glacier::ZGEOM* geom) override;
        Glacier::ZMovementBase* CreateMovementBaseMove() override;
        Glacier::ZMovementBase* CreateMovementGuide() override;
        void GetCameraOrientation(float*, float*) override;

        // Existing inherited PC slots 243/244 (0x791258/0x79125C).
        bool CanOperateObject(Glacier::ZAction* action, Glacier::ZMat3x3& matrix,
            Glacier::ZVector3& position, bool useValues) override;
        void OperateObject(Glacier::ZAction* action) override;

        // Nonvirtual PC GUI action entrypoints; no instance/vtable additions.
        void StartActionChangeClothesFromBundle(ZHM3ClothBundle* bundle); // 0x601AA0
        void StartActionChangeClothesFromBody(ZHM3HmAs* suit, ZHM3Actor* actor); // 0x601B30
        void StartActionBalconyJump(Glacier::ZGEOM* balcony); // 0x5F29D0
        void StartActionPoisonBottle(Glacier::ZItem* bottle, Glacier::ZGEOM* target); // PC0x6033D0
        void StartActionSedateCIAAgent(ZHM3Actor* actor, Glacier::ZItem* syringe); // PC 0x5F2B00
        void StartActionReviveCIAAgent(ZHM3Actor* actor, Glacier::ZItem* syringe); // PC 0x5F2C20
        void StartActionDropWeigth(Glacier::ZGEOM* target, Glacier::ZItem* weight); // PC 0x5F2C80
        void StartActionOpenGas(Glacier::ZMSGID message, Glacier::ZGEOM* receiver, Glacier::ZGEOM* target,
            Glacier::ZREF sound, bool activateSound); // PC 0x601E30
        void StartActionHMPhoningToDiana(Glacier::ZItem* phone); // PC 0x5F6720
        void StartActionPourFluidOnDevice(Glacier::ZItem* item, Glacier::ZGEOM* device); // PC 0x6032B0
        void StartActionKnockOnDoor(Glacier::Animation::Header* animation, Glacier::ZGEOM* door); // PC 0x5F2DC0
        uint8_t StartActionStealTape(Glacier::ZGEOM* target); // PC 0x603340; preserves native AL.
        bool StartActionPlaceItemToPos(Glacier::ZGEOM* target, Glacier::ZItem* item, bool enablePickup); // 0x6030E0

        // vtbl (valid & reconstructed)
        virtual bool GetHideInThisView() const;
        virtual void Die(bool bUnknown1, bool bUnknown2);
        virtual Glacier::Animation::ActiveAnimation* ActivateAnimSegmentWithCameraBone(Glacier::Animation::Header* pHeader, int mode, float firstFrame, float lastFrame, float speed);
        virtual void GetAnims();
        virtual void GetItemAssignedUBAnim(Glacier::ZItem* pItem, Glacier::Animation::Header** ppOutHeader, unsigned int* pOutIdx, float* pOutFloat);
        virtual void StoreUBHoldAnims();
        virtual void MapUBHoldAnimsToIdx();
        virtual void DisableControls(bool cMode);
        virtual Glacier::ZAction* GetNearestActionObject();
        virtual bool IsInCutsequence();
        virtual void DetachItemFromRightHand(Glacier::ZItem* pItem);
        virtual void DetachItemFromLeftHand(Glacier::ZItem* pItem);
        virtual void DetachItemFromHitman(Glacier::ZItem* pItem);
        virtual void AttachItemToRightHand(Glacier::ZItem* pItem);
        virtual void AttachItemToLeftHand(Glacier::ZItem* pItem);
        virtual void AttachItemToHitman(Glacier::ZItem* pItem);

        // methods
        STATIC_CLASS_VAR_ARRAY(ZHitman3, Glacier::ZAnimVariationHandle, m_HitAnimHandles, 11);
        void InitializeLevelLinking();
        void OnRoomChange(Glacier::ZROOM* room);
        void RegisterCombineItemInstance(EHM3ItemType first, EHM3ItemType second, Glacier::ZGROUP* group);
        void SendCommandToSpectators(Glacier::ZMSGID message, void* data);
        void GiveHealth(float health, bool adrenaline);
        void AbortDeathSequence();
        void UpdateDeathSequence();
        void OnProjectileHit(ZHM3Damage* damage);
        uint8_t TakeDamage(float damage, const Glacier::ZVector3* hitPosition,
            const Glacier::ZVector3* hitNormal, uint16_t bodyPart, bool bite);
        void UpdateElevatorState();
        void ControlActions();
        void UpdateNearEnemiesList();
        void UpdateAdrenaline();
        void UpdateHitmanSounds();
        void UpdateVisionRangeMultiplier();
        void UpdateObjectVisibleFlags();
        void UpdateClearance();
        void UpdatePackUnpackSuitcase();
        void UpdateHumanShield();
        void UpdateDragBody();
        void UpdateBloodTrails();
        void HandleTieState();
        void StartDragBodyBloodTrail();
        int DualWeaponsUnfillMasterUpdateAmmo(ZHM3ItemWeapon* pickup,
            ZHM3ItemWeapon* right, int& rightAmmo, ZHM3ItemWeapon* left, int& leftAmmo);
        bool DualWeaponsEquipCarryingSuitcase(ZHM3ItemWeapon* pickup, bool immediate);
        bool DualWeaponsFreeHands();
        bool DualWeaponsEquip(uint32_t reference, bool immediate, bool ignoreSuitcase);
        bool StartActionPackUnpackSuitcase(ZHM3ItemContainer* suitcase, Glacier::ZItem* item, bool pack);
        bool CanPackUnpackSuitcase(bool customSniper, bool worldAligned);
        bool DualWeaponsDropCarryingSuitcase();
        uint32_t StartActionPickupSuitcase(Glacier::ZItem* item);
        uint32_t StartActionPickupBox(Glacier::ZItem* item);
        uint32_t StartActionPutDownBox();
        uint32_t StartActionPickupBurgers(Glacier::ZItem* item);
        uint32_t StartActionPutDownBurgers(Glacier::ZGEOM* target);
        uint32_t StartActionBoxFromElevator(Glacier::ZItem* item, Glacier::ZGEOM* elevator);
        void StartActionThrowItem(Glacier::ZItem* item);
        bool DualWeaponsThrowCarryingSuitcase();
        bool CanEnterFirstPerson() const; // PC 0x5ED340
        bool IsAutoAimEnabled() const; // PC 0x5ED6E0
        void UpdateActorAimOffset(); // PC 0x5EBF80
        void StartActionMelee(EHM3ItemType type); // PC 0x5EDC10..0x5EE1D0
        void PrepareTwoHandedMelee(); // PC 0x602430
        bool CanInjectActor(ZHM3Actor* actor, ZHM3ItemWeapon* weapon); // PC 0x5ECC60
        bool CanInjectItem(class ZHM3Item* item, float& height); // PC 0x5F6C40
        void StartActionUseSpecialWeapon(ZHM3ItemWeapon* weapon, ZHM3Actor* target); // PC 0x602470
        void StartActionInjectItem(ZHM3ItemWeapon* weapon, class ZHM3Item* target, float height); // PC 0x5EE6D0
        void StartActionPlaceBomb(ZHM3ItemWeapon* weapon); // PC 0x5F3060
        bool StartActionPlaceBomb(Glacier::ZGEOM* hitmanPosition, Glacier::ZGEOM* itemPosition, Glacier::ZItem* item,
                                  Glacier::Animation::Header* animation, int callbackFrame, bool enablePickup, bool mirror); // PC 0x602330
        void StartActionActivateRemoteBomb();
        bool IsThereAnyPlantedBomb() const;
        bool IsIngameMenusAllowed(); // PC 0x5F6D90
        bool IsWeaponSelectionBlocked() const; // PC 0x5ED790
        bool IsInventoryItemUseBlocked(); // PC 0x5ECF50
        bool IsDropThrowItemAllowed(Glacier::ZItem* item) const; // PC 0x5F4E20
        void UpdateActionControl(); // PC 0x5EBF40
        void UseItem(Glacier::ZItem* item); // PC 0x5EC480
        void CancelSuitcasePackUnpack(); // PC 0x5EC070, nonvirtual
        void ClearLinkedActions(); // PC 0x5F3960 -> 0x653DB0, nonvirtual
        bool CanUseMovementGuides() const;       // PC 0x5ECE50
        bool HasBlockedMovementAction() const;  // PC 0x5ED7E0
        bool CheckActionQueueForId(uint32_t actionId) const;
        bool IsDoingItemActions() const;        // PC 0x5ED1A0
                bool IsDoingLinkActions();              // PC 0x5ED2D0
        bool IsDualWeaponInBothHands();         // PC 0x5EC670
        bool IsCarryingSuitcase(bool suitcase) const; // PC 0x5F6E40
        bool DisableDualWeaponAttachAnimation(); // PC 0x5F15F0
        bool RestoreDualWeaponAttachAnimation(); // PC 0x5F1610
        ZHM3MovementHugWall* GetMovementHugWall(); // PC 0x5F1E80
        Glacier::ZMovementBase* GetMovementOnTable(); // PC 0x5F1E90
        bool IsFiberwireTightened(); // PC 0x5ECF90

        ZHM3ItemTemplateWeapon* DualWeaponsGetMasterWeaponTemplate(ZHM3ItemTemplateWeapon* pickupTemplate);
        void DualWeaponsCreateWeapons(ZHM3ItemTemplateWeapon* weaponTemplate,
            ZHM3ItemWeapon** right, ZHM3ItemWeapon** left);
        void DualWeaponsDestroyWeapons(ZHM3ItemTemplateWeapon* weaponTemplate, bool keepRight);

        void PrepareHandsForGuideMovement(); // PC 0x602810
                void SlipLeftHandItem(bool silent);  // PC 0x5EC1E0
                void SlipRightHandItem(bool silent); // PC 0x601270
                bool DualWeaponsUnEquip(bool immediate); // PC 0x600990
                bool DualWeaponsUnEquipRight(Glacier::ZItem* weapon, bool immediate); // PC 0x5FFF20
                void DualWeaponsStoreAmmoForWeapon(ZHM3ItemTemplateWeapon* weaponTemplate, Glacier::ZItemWeapon* weapon);
                void OnReleaseItemFromHands(Glacier::ZItem* item); // PC 0x5FFBF0
                void ArmBomb(Glacier::ZItem* item); // PC 0x5FDAF0
                        void TakeDamageBase(float damage); // PC 0x5FC1A0
        uint8_t TakeDamageBaseReturnAL(float damage);
        uint8_t DieReturnAL(bool animateDeath, bool forceRagdoll);
        uint8_t ActivateDeathSequenceReturnAL();
                        bool CanPlayHitAnimation(); // PC 0x5F2A30
                        Glacier::SREF PlayHitmanSound(int definition); // PC 0x5F1EB0
                        void ActivateDeathSequence(); // PC 0x5F98D0
        void ActivateDeathSequencePostFilter(); // PC 0x5F9A20
        bool CheckDieIngameSpace() const;        // PC 0x5F3510
        void DieIngame(bool useRagdoll);        // PC 0x5F34E0
                                void SetHumanShieldTarget(ZHM3Actor* target); // PC 0x5EEE90
                                bool OnFirstPersonModeForceThirdPersonModeEnter(); // PC 0x5F1840
                                void OnFirstPersonModeForceThirdPersonModeLeave(); // PC 0x5F1880
                void ChangeIntoNewClothes(ZHM3HmAs* clothes, Glacier::ZGEOM* source, bool bloody,
                    SAccessoryGeom* accessories, int8_t count); // PC 0x5F6AA0

                // PC 0x5EC270. False for the fiber wire, binoculars, remote control and unknown items,
        // true for everything else.
        bool CanDropItem(Glacier::ZItem* pItem) const;
        bool IsDualWeapon(Glacier::ZGEOM* pItem); // PC 0x5EC4C0

        // PC 0x5ED450. Classifies the geom as a suitcase/briefcase; bSuitcase picks between the
        // "suitcase" group (result negated) and the "briefcase/flightcase" group (always true).
        bool IsItemSuitcase(Glacier::ZItem* pItem, bool bSuitcase) const;

        // PC 0x5F1810. True while the player is aiming through a scope (or in faked scope mode).
        bool IsInScopeMode() const;
        bool IsKeyholeCamera() const; // PC 0x5F17F0
        void FindBodyDisposalGeometry(); // PC 0x5F1F40 (descriptive name)

        // PC action entrypoints; factory-owned runtime actions are a separate backend scope.
        bool EmptyRHand(bool allowSwap); // 0x601320
        bool EmptyLHand(bool allowSwap, bool dropSuitcase); // 0x601480
        bool HideRHandItem(); // 0x5F4D60
        bool HideLHandItem(); // 0x5EC140
        bool IsCarryingCrate() const; // 0x5ED410
        bool CanReachPushTarget(ZHM3Actor* actor, bool collisionFallback); // 0x5F72E0
        void StartActionPushActor(ZHM3Actor* actor, bool usePushAnimation, int level, bool flag); // 0x601FF0
        void StartActionHumanShield(ZHM3Actor* actor); // 0x600590
        void StartActionHumanShieldRelease(); // 0x5EE770
        void StartActionDropDeadBody(int mode, Glacier::ZREF actor, Glacier::ZGROUP* group); // 0x601C90
        void StartActionDragBody(Glacier::ZGEOM* actor); // 0x601DE0
        void StartActionPutInSuitcase(Glacier::ZItem* item); // 0x5EE7B0
        void StartActionHideWeapon(Glacier::ZGEOM* container); // 0x5F7480
        void StartActionUseKeyCard(Glacier::ZItem* item, Glacier::ZGEOM* reader, bool valid); // PC 0x601BC0
        ESecurityZone GetCurrentZone(); // PC 0x5F29B0
        using Glacier::ZPlayer::GetCurrentUBAnim;
        void GetCurrentUBAnim(Glacier::Animation::Header** headers, uint32_t* mode, float* blend) override; // PC 0x5FC630
        bool GetUBAnimHideWeaponFromActors(Glacier::ZItem* item, Glacier::Animation::Header** headers,
            uint32_t* mode, float* blend); // PC 0x5F7570
        void StartActionPickLock(Glacier::ZGEOM* door); // 0x601F30
        void AddPickLockAction(Glacier::ZGEOM* door); // 0x5F70F0
        void StartActionUnlockDoor(Glacier::ZGEOM* door); // 0x6031F0
        void StartActionClimbHatch(Glacier::ZGEOM* hatch); // 0x602990
        void StartActionStrangleInElevator(Glacier::ZGEOM* elevator, ZHM3Actor* actor); // 0x5F2230
        void StartActionPutItemElevator(Glacier::ZGROUP* elevator); // 0x5F3000
        void StartActionUseSwitch(Glacier::ZGEOM* geom, EHM3Action action, bool flag); // 0x602B70
        void StartActionPlaceItem(Glacier::ZItemContainer* container, Glacier::ZItem* item); // 0x602C40
        void StartActionRetrieveItem(Glacier::ZItemContainer* container, Glacier::ZItem* item); // 0x602E40
        void AddPlaceAction(uint32_t id, Glacier::ZItem* item, Glacier::ZItemContainer* container); // 0x5F2830
        void AddRetrieveAction(uint32_t id, Glacier::ZItem* item, Glacier::ZItemContainer* container); // 0x5F28F0
        void StartActionKill(Glacier::ZAction* action); // 0x5ECB50
        void StartActionHideBodyOnTable(Glacier::ZAction* action); // 0x6030A0
        void StartActionUseWeaponStorage(Glacier::ZAction* action); // 0x5F2D00
        void StartActionBreakUtilityBox(Glacier::ZGEOM* geom); // 0x603170
        void StartActionPutDownSuitcase(); // 0x5F2BD0
        void PlayTransferWeaponAnim(); // PC 0x5F3270
        void CombineItems(Glacier::ZGEOM* master, Glacier::ZItem* first, Glacier::ZItem* second); // 0x5EBBF0
        void OnKeyholeEnter(Glacier::ZGEOM* door); // 0x5F0FD0
        void OnHideClosetEnter(Glacier::ZGEOM* closet); // 0x5F10E0
        void SendObjectVisibleUpdate();

        // PC GUI map hooks (nonvirtual).
        void OnMapOpened(); // 0x5F1510
        void OnMapClosed(); // 0x5F1590
        ZHM3ItemAmmo* GetInventoryAmmo(Glacier::ZItemTemplateAmmo* itemTemplate); // 0x5F7BF0
        ZHM3ItemAmmo* GetInventoryAmmoFor(ZHM3ItemWeapon* weapon); // 0x5FD8D0
        ZHM3ItemAmmo* CreateInventoryAmmoFor(Glacier::ZItemWeapon* weapon); // 0x618840
        void MergeWeaponAmmo(ZHM3ItemWeapon* source, ZHM3ItemWeapon* destination); // 0x5FFB30
        bool DualWeaponsUnEquipLeft(Glacier::ZItem* weapon, bool immediate); // 0x600090
        // PC 0x5ECFF0. bIncludeForced also accepts the forced crouch status bit.
        bool IsCrouching(bool bIncludeForced = false) const;
        // PC camera predicates used by the console/scope modes.
        bool HasWeaponInEitherHand() const;
        bool IsCameraBoomRestricted() const;
        bool HasCameraPoseOverride() const;
        Glacier::ZVector2 GetCameraTurnInput() const;
        bool KeepScopeZoomLevel() const;

        Glacier::ZREF GetDraggedActorRef() const
        {
            return Glacier::ZPlayer::m_rDragTarget;
        }

        // PC 0x6321E0.
        Glacier::ZVector3 GetMovementVector() const;
        void DeathSequenceActorHeadShot();
        static bool IsHideableWeapon(Glacier::ZItem* item);

        // PC 0x5EEC00. Swaps the current right-hand weapon for its bloody "used" version.
        void ChangeCurrentWeaponToBloody();
        void OnFirstPersonModeEnter(); // PC 0x6007E0
        void OnFirstPersonModeLeave(); // PC 0x600830
        void OnKeyholeLeave();         // PC 0x5F10B0
        void OnHideClosetLeave();      // PC 0x5F1280
        void InvalidateAttachedItems();// PC 0x5FDEA0

        // PC 0x5EC390. Registers rInspector (a seer actor ref) as inspecting the hitman's
        // current disguise in the level cloth tracker.
        bool OnStartInspection(uint32_t rInspector);

        bool StartActionUseComputer(Glacier::ZGEOM* computer, bool fullAnimation); // PC 0x601EA0
        bool StartActionPlayAnim(Glacier::Animation::Header* animation, int flags = 0); // PC 0x5EE650
        void OnActorBlowingHitmansCover(Glacier::ZREF rInspector); // PC 0x5EC430

        ZTimeMultEffectControl* m_pTimeMultEffectControl;
        ZHM3Camera* m_pCameraControl;
        ZHitman3AutoAim* m_pAutoAim;
        bool m_bAutoAimEnabled;
        char _pad1[3];
        struct ZHM3MovementGuideToMatPos* m_pMovementGuideToMatPos;
        struct ZHM3MovementGuideList* m_pMovementGuideList;
        unsigned int m_CurrentStatusExtended;
        unsigned int m_LastStatusExtended;
        unsigned int m_LastStatus;
        bool m_bFakeScopeMode;
        char _pad2[3];
        unsigned int m_rThis;
        bool bSwapBack;
        char _pad3[3];
        unsigned int m_iObjectVisibleFlags[2];
        unsigned int m_iLastObjectVisibleFlags[2];
        bool m_bIsInWater;
        char _pad4[3];
        Glacier::ZVector3 m_fPelvisUpDown;
        Glacier::Animation::Header* m_pAnimReloadShotgun1;
        Glacier::Animation::Header* m_pAnimReloadFranchi;
        Glacier::Animation::Header* m_pAnimHolsterGunSuitcase;
        Glacier::Animation::Header* m_pAnimPullItemRightSuitcase;
        Glacier::Animation::Header* m_pPullItemRight;
        Glacier::Animation::Header* m_pAnimFirstPersonAimRifle;
        Glacier::Animation::Header* m_pAnimFirstPersonAimGun;
        Glacier::Animation::Header* m_pAnimFirstPersonAim2Guns;
        Glacier::Animation::Header* m_pAnimAimAnimHumanShield;
        Glacier::Animation::Header* m_pAnimAimAnimHumanShieldRecoil;
        Glacier::Animation::Header* m_pAnimUpperBodyCutThroat;
        Glacier::Animation::Header* m_pAnimGarrot_01;
        Glacier::Animation::Header* m_pAnimGarrot_02;
        Glacier::Animation::Header* m_pAnimGarrot_03;
        Glacier::Animation::Header* m_pAnimGarrot_Costume;
        Glacier::Animation::Header* m_pAnimStrangleQuick;
        Glacier::Animation::Header* m_pAnimStrangleQuickHigh;
        Glacier::Animation::Header* m_pAnimGarrot_Chair;
        Glacier::Animation::Header* m_pAnimDieStomac;
        Glacier::Animation::Header* m_pAnimStabAxe;
        Glacier::Animation::Header* m_pAnimPunchDeep;
        Glacier::Animation::Header* m_pAnimPunchTighten;
        Glacier::Animation::Header* m_pAnimDisarm_Gun;
        Glacier::Animation::Header* m_pAnimDisarm_DualGun;
        Glacier::Animation::Header* m_pAnimDisarm_Riffle;
        Glacier::Animation::Header* m_pAnimKnifeTighten[2];
        Glacier::Animation::Header* m_pAnimKnifeHold[2];
        Glacier::Animation::Header* m_pAnimKnifeHit01[2];
        Glacier::Animation::Header* m_pAnimKnifeHit02[2];
        Glacier::Animation::Header* m_pAnimKnifeThrowTighten;
        Glacier::Animation::Header* m_pAnimKnifeMiss;
        Glacier::Animation::Header* m_pAnimKnifeKill01;
        Glacier::Animation::Header* m_pAnimKnifeKill02;
        Glacier::Animation::Header* m_pAnimKnifeKill03;
        Glacier::Animation::Header* m_pAnimKnifeKillCostume;
        Glacier::Animation::Header* m_pAnimKnifeKillSitting;
        Glacier::Animation::Header* m_pAnimHedgeCutterTighten[2];
        Glacier::Animation::Header* m_pAnimHedgeCutterHit[2];
        Glacier::Animation::Header* m_pAnimHedgeCutterHold[2];
        Glacier::Animation::Header* m_pAnimHedgeCutterMiss;
        Glacier::Animation::Header* m_pAnimHedgeCutterKill;
        Glacier::Animation::Header* m_pAnimHedgeCutterTightenBehind;
        Glacier::Animation::Header* m_pAnimPickAxeTighten[2];
        Glacier::Animation::Header* m_pAnimPickAxeHit[2];
        Glacier::Animation::Header* m_pAnimPickAxeHold[2];
        Glacier::Animation::Header* m_pAnimPickAxeKill;
        Glacier::Animation::Header* m_pAnimFireExtinguisherTighten[2];
        Glacier::Animation::Header* m_pAnimFireExtinguisherHit[2];
        Glacier::Animation::Header* m_pAnimFireExtinguisherHold[2];
        Glacier::Animation::Header* m_pAnimFireExtinguisherKill;
        Glacier::Animation::Header* m_pAnimHammerTighten[2];
        Glacier::Animation::Header* m_pAnimHammerHit[2];
        Glacier::Animation::Header* m_pAnimHammerHold[2];
        Glacier::Animation::Header* m_pAnimHammerKill;
        Glacier::Animation::Header* m_pAnimSyringeHold[2];
        Glacier::Animation::Header* m_pAnimBaseballBatTighten[2];
        Glacier::Animation::Header* m_pAnimBaseballBatHit[2];
        Glacier::Animation::Header* m_pAnimUBBaseballBatHold[2];
        Glacier::Animation::Header* m_pAnimBaseballBatKill;
        Glacier::Animation::Header* m_pAnimPitchforkTighten[2];
        Glacier::Animation::Header* m_pAnimPitchforkHit[2];
        Glacier::Animation::Header* m_pAnimPitchforkHold[2];
        Glacier::Animation::Header* m_pAnimPitchforkKill;
        Glacier::Animation::Header* m_pAnimScrewdriverTighten[2];
        Glacier::Animation::Header* m_pAnimScrewdriverTightenBehind;
        Glacier::Animation::Header* m_pAnimScrewdriverHit[2];
        Glacier::Animation::Header* m_pAnimScrewdriverHold[2];
        Glacier::Animation::Header* m_pAnimScrewdriverKill;
        Glacier::Animation::Header* m_pAnimStungunTighten[2];
        Glacier::Animation::Header* m_pAnimStungunHit[2];
        Glacier::Animation::Header* m_pAnimHoldStunGun[2];
        Glacier::Animation::Header* m_pAnimStunGunTightenBehind;
        Glacier::Animation::Header* m_pAnimStungunKill;
        Glacier::Animation::Header* m_pAnimShovelTighten[2];
        Glacier::Animation::Header* m_pAnimShovelHit[2];
        Glacier::Animation::Header* m_pAnimShovelHold[2];
        Glacier::Animation::Header* m_pAnimShovelKill;
        Glacier::Animation::Header* m_pAnimCaneSwordTighten;
        Glacier::Animation::Header* m_pAnimCaneSwordHit;
        Glacier::Animation::Header* m_pAnimCaneSwordHold;
        Glacier::Animation::Header* m_pAnimCaneSwordKill;
        Glacier::Animation::Header* m_pAnimDragBodyLeftHand;
        Glacier::Animation::Header* m_pAnimStartDragBody;
        Glacier::Animation::Header* m_pAnimPickLockStart;
        Glacier::Animation::Header* m_pAnimPickLockStartSuitcase;
        Glacier::Animation::Header* m_pAnimPickLockLoop;
        Glacier::Animation::Header* m_pAnimPickLockEnd;
        Glacier::Animation::Header* m_pAnimPickLockEndSuitcase;
        Glacier::Animation::Header* m_pAnimHMUnlockDoor;
        Glacier::Animation::Header* m_pAnimHoldSuitcase;
        Glacier::Animation::Header* m_pAnimHoldSuitcaseReload;
        Glacier::Animation::Header* m_pAnimHoldSuitcaseRun;
        Glacier::Animation::Header* m_pAnimHoldSuitcaseDrainPipe;
        Glacier::Animation::Header* m_pAnimHoldSuitcaseCrouch;
        Glacier::Animation::Header* m_pAnimHoldSuitcaseSneak;
        Glacier::Animation::Header* m_pAnimStunFront;
        Glacier::Animation::Header* m_pAnimDisarmTakeGun;
        Glacier::Animation::Header* m_pAnimDisarmTakeGunFast;
        Glacier::Animation::Header* m_pAnimChangeClothes;
        Glacier::Animation::Header* m_pAnimUpperBodyMissAxe;
        Glacier::Animation::Header* m_pAnimUpperBodyUseClub;
        Glacier::Animation::Header* m_pAnimUpperBodyHitClub;
        Glacier::Animation::Header* m_pAnimDieSequence;
        Glacier::Animation::Header* m_pAnimUpperBodyHoldGun;
        Glacier::Animation::Header* m_pAnimUpperBodyHold2Guns;
        Glacier::Animation::Header* m_pAnimUpperBodyHoldRifle;
        Glacier::Animation::Header* m_pAnimUpperBodyHoldRifleLefthand;
        Glacier::Animation::Header* m_pAnimUpperBodyHoldMP5;
        Glacier::Animation::Header* m_pAnimUpperBodyHoldSMGHorizontalHandle;
        Glacier::Animation::Header* m_pAnimUpperBodyHoldCase;
        Glacier::Animation::Header* m_pAnimUpperBodyUseGarrot;
        Glacier::Animation::Header* m_pAnimUpperBodyTightenGarrot01;
        Glacier::Animation::Header* m_pAnimUpperBodyTightenGarrotCrouch;
        Glacier::Animation::Header* m_pAnimUpperBodyMissGarrot;
        Glacier::Animation::Header* m_pAnimUpperBodyHoldFN2000;
        Glacier::Animation::Header* m_pAnim1StHoldCustomSMGNoUpgrade;
        Glacier::Animation::Header* m_pAnim1StRecoilCustomSMGNoUpgrade;
        Glacier::Animation::Header* m_pAnim1StHoldCustomAssaultUpgrade;
        Glacier::Animation::Header* m_pAnim1StRecoilCustomAssaultUpgrade;
        Glacier::Animation::Header* m_pAnimUBStrechArmWhileAiming;
        Glacier::Animation::Header* m_pAnim1StCHBSingleRecoilAuto;
        Glacier::Animation::Header* m_pAnim1StCHBDualRecoilAuto;
        Glacier::Animation::Header* m_pAnimDisposeBody1;
        Glacier::Animation::Header* m_pAnimDisposeBody2;
        Glacier::Animation::Header* m_pAnimDisposeBodyTable;
        Glacier::Animation::Header* m_pAnimHideBodyInBed;
        Glacier::Animation::Header* m_pAnimPickupDeadBody;
        Glacier::Animation::Header* m_pAnimDisposeBody;
        Glacier::Animation::Header* m_pAnimHoldGunBehind;
        Glacier::Animation::Header* m_pAnimHoldGunFront;
        Glacier::Animation::Header* m_pAnimHoldGunSide;
        Glacier::Animation::Header* m_pAnimHoldKnifeBehind;
        Glacier::Animation::Header* m_pAnimHoldKnifeFront;
        Glacier::Animation::Header* m_pAnimHoldKnifeSide;
        Glacier::Animation::Header* m_pAnimTransKnifeBehindToSide;
        Glacier::Animation::Header* m_pAnimTransKnifeFrontToSide;
        Glacier::Animation::Header* m_pAnimUpperBodyCarryBody;
        Glacier::Animation::Header* m_pAnimThrow;
        Glacier::Animation::Header* m_pAnimThrowLow;
        Glacier::Animation::Header* m_pAnimThrowTighten;
        Glacier::Animation::Header* m_pAnimThrowTightenBigRightHand;
        Glacier::Animation::Header* m_pAnimThrowSuitcaseTighten;
        Glacier::Animation::Header* m_pAnimThrowSuitcase;
        Glacier::Animation::Header* m_pAnimPush;
        Glacier::Animation::Header* m_pAnimSuitcaseRetrieve;
        Glacier::Animation::Header* m_pAnimSuitcasePack;
        Glacier::Animation::Header* m_pAnimHumanShieldGrab;
        Glacier::Animation::Header* m_pAnimHumanShieldRelease;
        Glacier::Animation::Header* m_pAnimHumanShieldLeftArmPose;
        Glacier::Animation::Header* m_pAnimPoisonActor;
        Glacier::Animation::Header* m_pAnimPoisonActorCostume;
        Glacier::Animation::Header* m_pAnimPoisonActorQuick;
        Glacier::Animation::Header* m_pAnimPoisonActorChair;
        Glacier::Animation::Header* m_pAnimPoisonActorBed;
        Glacier::Animation::Header* m_pAnimPoisonItemGround;
        Glacier::Animation::Header* m_pAnimPoisonItemTable;
        Glacier::Animation::Header* m_pAnimPoisonItem100cm;
        Glacier::Animation::Header* m_pAnimPoisonItem120cm;
        Glacier::Animation::Header* m_pAnimUseKeycard;
        Glacier::Animation::Header* m_pAnimClimbHatch;
        Glacier::Animation::Header* m_pAnimStartStrangleInElev;
        Glacier::Animation::Header* m_pAnimUseSwitch;
        Glacier::Animation::Header* m_pAnimUseFirealarm;
        Glacier::Animation::Header* m_pAnimJumpBalcony;
        Glacier::Animation::Header* m_pSedateCIAAgent;
        Glacier::Animation::Header* m_pPutDownSuitcase;
        Glacier::Animation::Header* m_pPickupSuitcaseFront;
        Glacier::Animation::Header* m_pPickupSuitcaseLeft;
        Glacier::Animation::Header* m_pPickupSuitcaseRight;
        Glacier::Animation::Header* m_pReviveCIAAgent;
        Glacier::Animation::Header* m_pDropWeigth;
        Glacier::Animation::Header* m_pBreakUtilBox;
        Glacier::Animation::Header* m_pPourFluidOnDevice;
        Glacier::Animation::Header* m_pPoisonBottle;
        Glacier::Animation::Header* m_pOpenGasAnim;
        Glacier::Animation::Header* m_pLaptopAnim;
        Glacier::Animation::Header* m_pHMPhoning;
        Glacier::Animation::Header* m_pPickUpBox;
        Glacier::Animation::Header* m_pPickUpBox75;
        Glacier::Animation::Header* m_pPutDownBox;
        Glacier::Animation::Header* m_pPickUpBurgers;
        Glacier::Animation::Header* m_pPutDownBurgers;
        Glacier::Animation::Header* m_pBoxFromElevator;
        Glacier::Animation::Header* m_pBoxToElevator;
        Glacier::Animation::Header* m_pAnimTurnRight;
        Glacier::Animation::Header* m_pAnimTurnLeft;
        Glacier::Animation::Header* m_pStandDoNothing;
        Glacier::Animation::Header* m_pTriggerBombAnim;
        Glacier::Animation::Header* m_pDualWeaponAimAnim;
        Glacier::Animation::Header* m_pDualWeaponRecoilAnim;
        Glacier::Animation::Header* m_pPackRifle;
        Glacier::Animation::Header* m_pUnPackRifle;
        Glacier::Animation::Header* m_pHoldCrate;
        Glacier::Animation::Header* m_pHoldCake;
        Glacier::Animation::Header* m_pHoldToolBox;
        Glacier::Animation::Header* m_pHoldTray;
        Glacier::Animation::Header* m_pHoldBottle;
        Glacier::Animation::Header* m_pHoldGlass;
        Glacier::Animation::Header* m_pHoldBible;
        Glacier::Animation::Header* m_pHoldMobile;
        Glacier::Animation::Header* m_pHoldBinoculars;
        Glacier::Animation::Header* m_pHoldSausage;
        Glacier::ZArray<Glacier::Animation::Header*> m_UBAnimArray;
        struct ZFootPrints* m_pFootPrints;
        struct ZBloodTrails* m_pBloodTrails;
        Glacier::ZMSGID m_msgProjectileHit;
        Glacier::ZMSGID m_msgBite;
        Glacier::ZMSGID m_msgDoorLocked;
        Glacier::ZMSGID m_msgOperateObject;
        Glacier::ZMSGID m_msgReloadWeapon;
        Glacier::ZMSGID m_msgCanOperateObject;
        Glacier::ZMSGID m_msgAction_GetActionList;
        Glacier::ZMSGID m_msgRequestKeyholePos;
        Glacier::ZMSGID m_msgPickLockReqeust;
        Glacier::ZMSGID m_msgGetCombineWithItemTemplate;
        Glacier::ZMSGID m_msgCombineItems;
        Glacier::ZMSGID m_msgRequestDeltaY;
        Glacier::ZMSGID m_msgForceDie;
        Glacier::ZMSGID m_msgActivateObject;
        Glacier::ZMSGID m_msgGrab;
        Glacier::ZMSGID m_msgRelease;
        float m_fMapClosedTime;
        Glacier::TIMETYPE m_ttDamageGraceTime;
        Glacier::TIMETYPE m_ttDeathCutsequenceTime;
        Glacier::TIMETYPE m_ttCrouchSneakStartTime;
        Glacier::TIMETYPE m_ttLastHitAnimTime;
        Glacier::TIMETYPE m_ttLastUpdateActionControl;
        float m_fTurnSpeed;
        float m_fHitpoints;
        float m_fHitpointsMax;
        float m_fAdrenalineHitpoints;
        float m_fAdrenalineTimer;
        bool m_bPostInit;
        uint8_t m_pad469[3];
        uint32_t m_iKnifeCount;
        uint32_t m_iStrangleCount;
        float m_fFallingDamageMultiplier;
        float m_fLockPickTimeMultiplier;
        int m_iHitmanHitpoints;
        bool m_bAllowHeadShotsAgainstHitman;
        uint8_t m_pad47D[3];
        struct ZHM3HmAs* m_pCurrentSuit;
        struct ZHM3HmAs* m_pHMAsHM;
        struct ZTie* m_pTie;
        SAccessoryGeom m_aAccessoryGeoms[3];
        int8_t m_iNumAccessoryGeoms;
        int8_t m_iOnFirstPersonModeForceThirdPersonModeCount;
        int8_t m_DontAnimateAttachers; // PC 0xFF6, cleared by Initialize (0x5F9CF0).
        int8_t m_pad4AB;
        ZGEOM* m_pGrab;
        Glacier::SBodyGMR m_GrabData;
        int32_t m_BoneGrabIndex;
        ZHM3Actor* m_pEscort;
        bool m_bFireTargetCallBackWait;
        bool m_bUseItemUBAnim;
        bool m_bOneHandReloading; // PC 0x102A: gates item reload bone animation/metakey setup.
        bool m_bReloadIng;
        Actions m_Actions;
        Enabled m_Enabled;
        SMovementLast m_MovementLast;
        SForceFlags m_ForceFlags;
        bool m_bLastCutsequence;
        bool m_bVisibleToCameraUpdate;
        bool m_bFirstPersonModeBones;
        bool m_bCameraToggleAllowed;
        bool m_pad502[2];
        ZHM3Actor* m_pHumanShieldTarget;
        ZHM3Actor* m_pCurrentVictim;
        ZStackArrayCombineItemList m_CombineItems;
        ZStackArrayNearEnemiesList m_NearEnemiesList;
        ZHM3ItemWeapon* m_pDualWeaponsPickupItem;
        ZStackArrayDualWeaponsTemplateList m_DualWeaponsTemplateList;
        bool m_bSuitcasePackUnpackActive;
        bool m_bSuitcasePackUnpackInitialPosReached;
        bool m_pad6C2[2];
        ZHM3ItemWeapon* m_pSuitcasePackUnpackItemSniper;
        ZHM3ItemContainer* m_pSuitcasePackUnpackItemSuitcase;
        bool m_bPackSuitcase;
        bool m_pad6CD[3];
        uint32_t m_CurrentStatusBuffer[15];
        uint32_t m_CurrentStatusExtendedBuffer[15];
        Glacier::ZGROUP* m_pSuitcaseUnpackSniper;
        Glacier::ZGROUP* m_pSuitcasePackSniper;
        Glacier::ZGROUP* m_pPackFlightCase;
        Glacier::ZGROUP* m_pUnPackFlightCase;
        Glacier::TIMETYPE m_ttStartBreathTime;
        float m_fBreathTime;
        bool m_bBreathIn;
        bool m_pad761[3];
        Glacier::ZParticleEmitter* m_pBreathEmitter;
        bool m_bIsInOutsideLocation;
        bool m_pad769[3];
        ZStackArrayPlantedBombs m_PlantedBombs;
        Glacier::ZGEOM* m_pLastPlaceBombGeom;
        Glacier::ZItem* m_pAttachedRHandItem;
        Glacier::ZROOM* m_pCurrentRoom;
        ESecurityZone m_eRoomZone;
        ESecurityZone m_eCustomZone;
        bool m_bZoneClear;
        bool m_bRequestZoneValidate;
        bool m_pad792[2];
        Glacier::ZGEOM* m_pRequiredHeadwear;
        Glacier::ZGEOM* m_pRequiredAttachedItem;
        Glacier::ZGEOM* m_pZoneControl;
        Glacier::ZROOM* m_pBackdropRoom;
        Glacier::ZGEOM* m_pChuteColiGeom;
        Glacier::ZGEOM* m_pBedGeom;
        Glacier::ZGEOM* m_pCloset;
        ZHM3Actor* m_pLastCloseCombatStunTarget;
        int* m_pLastUseAnims[2];
        bool m_bPlayedReverse;
        bool m_bAnimSoundStartet;
        bool m_pad7BE[2];
        Glacier::ZVector3 m_vLastValidPFPos;
        bool m_bIsInValidComponent;
        bool m_pad7CD[3];
        ZGEOM* m_pLastDoor;
        Glacier::ZVector3 m_ActorAimPoint;
        Glacier::ZVector3 m_ActorAimOffset;
        float m_fLightMultiplier;
        float m_fVisionRangeMultiplier;
        ZGEOM* m_pPickLockDoor;
        bool m_bBloodyDress;
        bool m_bRightDualWeaponUnequipInProgress;
        bool m_bLeftDualWeaponUnequipInProgress;
        bool m_pad7FB;
        ZGEOM* m_pHeadWear;
        ZGEOM* m_pAttachedItem;
        uint32_t m_lCurrentDefIndex;
        bool m_BloodTrailStartFlag;
        bool m_pad809[3];
        Glacier::ZVector3 m_BloodTrailStartPos;
        Glacier::TIMETYPE m_LastUpdateBloodTrails;
        float m_NextWaitTimeBloodTrails;
        int m_iNumTrailsInCurrentTrail;
        float m_fCurrentTrailSize;
        uint32_t m_rContainingElevator;
        ZHM3Actor* m_pElevatorStrangleTarget;
        bool m_bHMIsOnTopOfElevator;
        bool m_pad831[3];
        float m_fOldMovePoolWeight;
        float m_fLastEnterClosetTime;
        float m_fLastExitClosetTime;
        SRailInfo m_RailInfo;
        bool m_bMatPosForced;
        bool m_pad875[3];
        Glacier::ZVector3 m_vForcePos;
        Glacier::ZMat3x3 m_mForceMat;
        bool m_bDeathSequenceActive;
        bool m_pad8A9[3];
        Glacier::TIMETYPE m_ttDeathSequenceStartTime;
        Glacier::ZGROUP* m_pHitmanDeathSequenceIngame;
        float m_fDeathSequencePostFilterNrFrames;
        float m_fDeathSequenceTimeMultiplier;
        float m_fDeathSequenceTimeToDie;
        int32_t m_iDeathSequenceNrKills;
        float m_fDeathSequenceNrKillsAbortSequence;
        Glacier::ZPostFilterAnimEvent* m_pPostFilterAnimDeathSequence;
        bool m_bDiePostfilterEnabled;
        bool m_pad8CD[3];
        uint32_t m_AudioEffect_Dying;
        uint32_t m_AudioEffect_Sneaking;
        bool m_bControlUseOneAloneDisabled;
        bool m_bEnableControlUseOneAloneNextFrame;
        bool m_pad8DA[2];
        union
        {
            struct ZSoundObject* m_pSoundObject_Sneaking;
            Glacier::SREF m_rSneakingSound; // PC 0x5F18B0 passes this value to SRefToPtr
        };
        Glacier::ZVector3 m_vForceDragpos;
        bool m_bLandingOnLedge;
        bool m_bTighteningFiberWire;
        bool m_bMountingWallFromBelow;
        bool m_bAutoCrouchWhenTighteningFiberWire;
        float m_fLastHeadShotTime;
        eHideStuffState m_eHideState;
        eHideStuffState m_eHideAnimState;
        float fLastTransTime;

        // PC-only state cleared as eleven dwords by ZHitman3::Initialize (PC 0x5F9CF0).
        union
                {
                    uint8_t m_lostBody[44];
                    struct
                    {
                        int32_t m_lostBodyState;
                        Glacier::ZGEOM* m_lostBodyGeoms[10]; // PC RTP terminal node: ten geometry references.
                    };
                };
	};
    RE_VERIFY_SIZE(ZHitman3, 0x1478);
    RE_VERIFY_OFFSET(ZHitman3, m_pCameraControl, 0xB50);
    RE_VERIFY_OFFSET(ZHitman3, m_rNearestFrontEnemy, 0xB30);
    RE_VERIFY_OFFSET(ZHitman3, m_pNearestFrontEnemy, 0xB34);
    RE_VERIFY_OFFSET(ZHitman3, m_CurrentStatusExtended, 0xB64);
    RE_VERIFY_OFFSET(ZHitman3, m_iNumAccessoryGeoms, 0xFF4);
    RE_VERIFY_OFFSET(ZHitman3, m_iOnFirstPersonModeForceThirdPersonModeCount, 0xFF5);
    RE_VERIFY_OFFSET(ZHitman3, m_DontAnimateAttachers, 0xFF6);
    RE_VERIFY_OFFSET(ZHitman3, m_pGrab, 0xFF8);
    RE_VERIFY_OFFSET(ZHitman3, m_GrabData, 0xFFC);
    RE_VERIFY_OFFSET(ZHitman3, m_BoneGrabIndex, 0x1020);
    RE_VERIFY_OFFSET(ZHitman3, m_pEscort, 0x1024);
    RE_VERIFY_OFFSET(ZHitman3, m_bFireTargetCallBackWait, 0x1028);
    RE_VERIFY_OFFSET(ZHitman3, m_bUseItemUBAnim, 0x1029);
    RE_VERIFY_OFFSET(ZHitman3, m_bOneHandReloading, 0x102A);
    RE_VERIFY_OFFSET(ZHitman3, m_bReloadIng, 0x102B);
    RE_VERIFY_OFFSET(ZHitman3, m_Actions, 0x102C);
    RE_VERIFY_OFFSET(ZHitman3, m_bFakeScopeMode, 0xB70);
    RE_VERIFY_OFFSET(ZHitman3, m_ActorAimOffset, 0x132C);
    RE_VERIFY_OFFSET(ZHitman3, m_pHumanShieldTarget, 0x1050);
    RE_VERIFY_OFFSET(ZHitman3, m_lostBody, 0x144C);
}
