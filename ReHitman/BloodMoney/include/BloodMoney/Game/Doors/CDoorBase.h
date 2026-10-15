#pragma once

#include <BloodMoney/Game/Doors/ZOpeningBase.h>

#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/ZSTL/ZRTStringObject.h>

namespace Glacier
{
    class ZItemTemplateWeapon;
    class ZProjectile;
}

namespace Hitman
{

    enum class EDoorState : int32_t { Open = 0, Closed = 1, Opening = 2, Closing = 3, CloseWait = 4, Swinging = 5 };

    // PC local type 1249; produced by CDoorBase::Command (0x5BA330).
    struct SDoorInfoRequest
    {
        EDoorState eDoorState;
        bool bLocked;
        bool bKeyHole;
        const char* szKeyName;
        Glacier::ZREF rKeyCardReader;
        Glacier::ZREF rKeyCardReader2;
        Glacier::ZVector3 vReferenceNormal;
        Glacier::ZVector3 vRootNormal;
        bool bLockPickable;
    };
    RE_VERIFY_SIZE(SDoorInfoRequest, 0x30);
    RE_VERIFY_OFFSET(SDoorInfoRequest, bLocked, 0x4);
    RE_VERIFY_OFFSET(SDoorInfoRequest, bKeyHole, 0x5);
    RE_VERIFY_OFFSET(SDoorInfoRequest, szKeyName, 0x8);
    RE_VERIFY_OFFSET(SDoorInfoRequest, rKeyCardReader, 0xC);
    RE_VERIFY_OFFSET(SDoorInfoRequest, rKeyCardReader2, 0x10);
    RE_VERIFY_OFFSET(SDoorInfoRequest, vReferenceNormal, 0x14);
    RE_VERIFY_OFFSET(SDoorInfoRequest, vRootNormal, 0x20);
    RE_VERIFY_OFFSET(SDoorInfoRequest, bLockPickable, 0x2C);
    enum class ESoundState : int32_t { Serial = 0, Parallel = 1, Open = 2, Close = 3, Default = 4 };
    enum class EOpenDirection : int32_t { Away = 0, Towards = 1, In = 2, Out = 3 };
    enum class ELockPickable : int32_t { Impossible = 0, Hard = 1, Easy = 2 };
    enum class EShotResponse : int32_t { Nothing = 0, Open = 1, Unlock = 2 };
    enum class EDoorType : int32_t { Normal = 0, MatPosAnim = 1, VertAnim = 2 };
    enum class EPenetrableBy : int32_t { Nothing = 0, All = 1, UpgradedAmmo = 2 };
    enum class EInitialDoorState : int32_t { Closed = 0, Open = 1, Locked = 2 };

    struct NearbyUser
    {
        int32_t m_lTime;
        Glacier::ZREF m_rActor;
        uint32_t m_lDirection;
        uint32_t m_bKeepDoorOpen;

        void Set(int32_t time, Glacier::ZREF actor, uint32_t direction, bool keepDoorOpen);
        void Reset();
    };
    RE_VERIFY_SIZE(NearbyUser, 0x10);

    // Shared RegisterNearbyUser/GetUserInFrontOfMe payload (PC 0x5B71E0 / 0x5B6260).
    struct SDoorUserInfo
    {
        Glacier::ZGEOM* pUser;
        Glacier::ZVector3 vPosition;
        float fDistance;
        uint32_t lDirection;
        uint32_t lKeepDoorOpen;
    };
    RE_VERIFY_SIZE(SDoorUserInfo, 0x1C);
    RE_VERIFY_OFFSET(SDoorUserInfo, lDirection, 0x14);
    RE_VERIFY_OFFSET(SDoorUserInfo, lKeepDoorOpen, 0x18);

    struct SPeekKeyHoleRequest
    {
        Glacier::ZREF rPeeker;
        Glacier::ZREF rDoor;
        Glacier::ZVector3 vCamPos;
        Glacier::ZMat3x3 mCamMat;
        bool bDeny;
    };
    RE_VERIFY_SIZE(SPeekKeyHoleRequest, 0x3C);
    RE_VERIFY_OFFSET(SPeekKeyHoleRequest, vCamPos, 0x8);
    RE_VERIFY_OFFSET(SPeekKeyHoleRequest, mCamMat, 0x14);
    RE_VERIFY_OFFSET(SPeekKeyHoleRequest, bDeny, 0x38);

    // PC 0x606B60 allocates 0x18 bytes and initializes only offsets 0, 4 and 0x14.
    struct SDoorPickLockRequest
    {
        Glacier::ZREF rPicker;
        bool bAdvance;
        uint8_t reserved[15];
        bool bUnlocked;
    };
    RE_VERIFY_SIZE(SDoorPickLockRequest, 0x18);
    RE_VERIFY_OFFSET(SDoorPickLockRequest, bUnlocked, 0x14);

    // PC projectile producer 0x540C10 and door consumer 0x5BA330.
    struct SDoorPenetrationRequest
    {
        Glacier::ZItemTemplateWeapon* pWeaponTemplate;
        Glacier::ZProjectile* pProjectile;
        bool bCanPenetrate;
        int32_t iPenetrationCount;
        Glacier::ZGEOM* pWeapon;
    };
    RE_VERIFY_SIZE(SDoorPenetrationRequest, 0x14);
    RE_VERIFY_OFFSET(SDoorPenetrationRequest, bCanPenetrate, 0x8);
    RE_VERIFY_OFFSET(SDoorPenetrationRequest, iPenetrationCount, 0xC);
    RE_VERIFY_OFFSET(SDoorPenetrationRequest, pWeapon, 0x10);

    struct SDoorBlockedRequest
    {
        int32_t iDirection;
        Glacier::ZREF rBlocker;
    };
    RE_VERIFY_SIZE(SDoorBlockedRequest, 0x8);

    class CDoorBase : public ZOpeningBase
    {
    public:
        CDoorBase();
        ~CDoorBase() override;

        void Init() override;
        void Init2() override;
        virtual void PostInit2();
        virtual void SetPercentOpen(float percentOpen);
        virtual Glacier::ZEventBase* GetBaseEvent() = 0;
        virtual void CreateAnimations(EDoorType type);

        void LoadObject(Glacier::IInputSerializerStream& stream);
        void SaveObject(Glacier::IOutputSerializerStream& stream);
        void ExpandBounds(Glacier::ZMat3x3& mat, Glacier::ZVector3& center, Glacier::ZVector3& size, Glacier::ZBaseGeom* geom);
        void End();
        int32_t Command(Glacier::ZMSGID command, Glacier::ZDATA data);

        void RegisterNearbyUser(Glacier::ZGEOM* user, int side, bool hitman);
        void UnregisterNearbyUser(Glacier::ZGEOM* user);
        void GetUserInFrontOfMe(Glacier::ZGEOM* user, SDoorUserInfo& info);
        bool HasNearbyUser() const;
        bool KeepDoorOpen() const;
        void CheckForNearbyUserTimeouts();
        void AddDoorPart(EDoorType type, uint32_t ref);
        void CalcBox(float percent, float* center, float* size);
        static Glacier::ZBaseGeom* FindColiObject(Glacier::ZBaseGeom* geom);
        static void VerifyCollision(Glacier::ZBaseGeom* geom);
        void OpenGates();
        void CloseGates();
        Glacier::ZBaseGeom* BlockingObject(int direction);
        void Open(int direction);
        void Close();
        void OnClosed();
        void OnOpened();
        void OpenSound();
        void CloseSound();
        void StopSound(uint32_t sound);
        Glacier::SREF PlaySound(uint32_t sound);
        void DeleteAnimations();
        void CalcSizes();
        Glacier::ZROOM* GetCurrentRoom();

        bool CanOpen(Glacier::ZGEOM* user) const;
        bool CanClose(Glacier::ZGEOM* user) const;
        bool CanUnlock(Glacier::ZGEOM* user) const;
        bool CanLockUnlock(Glacier::ZGEOM* user) const;
        bool RequestPickLock(Glacier::ZGEOM* user);
        void AddProtector(uint32_t ref);
        void RemoveProtector(uint32_t ref);
        bool IsItemInInventory(Glacier::ZGEOM* user, const char* item, bool consume) const;
        bool IsLocked() const;
        void Lock();
        void Unlock();
        const Glacier::REFTAB* GetProtectors() const;
        EDoorState GetState() const;
        float GetPercentOpen() const;
        bool RequestOpen(Glacier::ZGEOM* user);
        bool RequestClose(Glacier::ZGEOM* user);
        bool RequestUnlock(Glacier::ZGEOM* user);
        bool RequestLock(Glacier::ZGEOM* user);
        bool DoItSlow(Glacier::ZGEOM* user) const;
        void SetPause(float duration);
        void UnPause();
        void FrameUpdate();
        void GetInitialState(EInitialDoorState& state);
        void SetInitialState(const EInitialDoorState& state);
        void GetAutoClose(bool& value);
        void SetAutoClose(const bool& value);
        void GetHideAction(bool& value);
        void SetHideAction(const bool& value);
        void GetIgnoreBlockObj(bool& value);
        void SetIgnoreBlockObj(const bool& value);
        void GetSyncSound(bool& value);
        void SetSyncSound(const bool& value);
        void GetKeyHole(bool& value);
        void SetKeyHole(const bool& value);

    private:
        void ExchangeState(Glacier::ISerializerStream& stream);
        void UpdateOpenTime(Glacier::ZGEOM* user); // PC 0x5B6B70
        bool AdvancePickLock(Glacier::ZGEOM* user); // PC 0x5B6080
        void GetKeyholePosition(Glacier::ZVector3& position); // PC 0x5B5E90
        void GetPeekKeyholeRequest(SPeekKeyHoleRequest& request); // PC 0x5B6E00
        void ForceFastCloseDoor(); // PC 0x5B9CC0

    protected:
        Glacier::ZAction* m_pAction;
        float m_fPercentOpen;
        float m_fOpenTime;
        float m_fNormalOpenTime;
        float m_fSlowOpenTime;
        float m_fPickLockProgress;
        float m_fPauseEnd;
        Glacier::ZFILENAME m_szKeyCard;
        uint32_t m_iPathfinderDoorKeyMask;
        Glacier::REFTAB* m_pProtectors;
        Glacier::REFTAB m_DoorParts;
        Glacier::ZAUDIOREF m_sndOpen;
        Glacier::ZAUDIOREF m_sndOpened;
        Glacier::ZAUDIOREF m_sndClose;
        Glacier::ZAUDIOREF m_sndClosed;
        Glacier::ZAUDIOREF m_sndOpenLoop;
        Glacier::ZAUDIOREF m_sndCloseLoop;
        float m_fSoundInsulation;
        Glacier::ZREF m_rFirstSound;
        Glacier::ZREF m_rSecondSound;
        Glacier::ZREF m_rThirdSound;
        Glacier::ZREF m_rKeyCardReader;
        Glacier::ZREF m_rKeyCardReader2;
        Glacier::ZREF m_rLinkedDoor;
        Glacier::ZVector3 m_vOpenPosCen;
        Glacier::ZVector3 m_vOpenSize;
        Glacier::ZVector3 m_vOpenNegCen;
        Glacier::ZVector3 m_vStartPos;
        Glacier::ZVector4 m_qStartMat;
        uint16_t m_Flags;
        RE_ADD_PADDING(2);
        EDoorState m_eDoorState;
        ESoundState m_eSoundState;
        EOpenDirection m_eOpenDirection;
        ELockPickable m_eLockPickable;
        EShotResponse m_eShotResponse;
        EDoorType m_eDoorType;
        ESoundState m_eStartSoundState;
        ESoundState m_eStopSoundState;
        EPenetrableBy m_ePenetrableBy;
        int8_t m_lOpenedDirection;
        RE_ADD_PADDING(3);
        float m_fSwingStartTime;
        NearbyUser m_NearbyUser[3];
    };

    RE_VERIFY_SIZE(CDoorBase, 0x12C);
}
