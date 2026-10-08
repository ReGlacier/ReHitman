#pragma once

#include <BloodMoney/Game/Doors/ZOpeningBase.h>

#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/ZSTL/ZRTStringObject.h>

namespace Hitman
{

    enum class EDoorState : int32_t { Open = 0, Closed = 1, Opening = 2, Closing = 3 };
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

    struct SDoorUserInfo
    {
        Glacier::ZREF m_rUser;
        int32_t m_lDirection;
        bool m_bKeepDoorOpen;
        RE_ADD_PADDING(3);
    };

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
