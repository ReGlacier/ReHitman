#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/ZSTL/ZStackArray.h>
#include <Glacier/ZMessageResolver.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>

namespace Hitman
{
    using ZStackArrayItemWeaponMetaKeyEvents = Glacier::ZStackArrayInsert<5, int, float>;
    RE_VERIFY_SIZE(ZStackArrayItemWeaponMetaKeyEvents, 0x2C);

    class ZHM3ItemWeapon : public Glacier::ZItemWeapon
    {
    public:
        DECLARE_GEOM_CLASS(ZHM3ItemWeapon, 0x10042Bu);
        STATIC_CLASS_VAR(ZHM3ItemWeapon, Glacier::ZMessageResolver, s_msgActivatePianoWire);
        STATIC_CLASS_VAR(ZHM3ItemWeapon, Glacier::ZMessageResolver, s_msgDeactivatePianoWire);

        ZHM3ItemWeapon(const char* psName, Glacier::ZBaseGeom* pBaseGeom);
        ~ZHM3ItemWeapon() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        int AnimCallBackToId(ActiveAnimCB callback) override;
        ActiveAnimCB AnimCallBackFromId(int id) override;
        bool WantViewPrimHide(uint8_t lLODControl, bool bFirstPersonCamera) const override;
        void ClassInit2() override;
        void PostClassInit() override;
        void PostClassInit2() override;
        void ClassFrameUpdate() override;
        int32_t ClassCommand(Glacier::ZMSGID message, void* data) override;
        void CopyData(const Glacier::ZGEOM* source) override;
        void CreateFromTemplate() override;
        bool GetTarget(Glacier::ZVector3* targetPos) override;
        void* Target() override;
        void ReloadStart() override;
        void ReloadEnd() override;
        void ReloadStartActivateAnimation() override;
        void FireRound() override;
        void EmptyFire() override;
        void FireRoundActivateAnimation() override;

        // Own PC slots [206, 218), in their original order.
        virtual EHM3ItemType GetHM3ItemType();
        virtual void ChamberActivateAnimation();
        virtual void UseItemActivateAnimation();
        virtual const char* GetAnimNameActorReload(int nNumOfReloads = 0);
        virtual const char* GetAnimNameActorChamber();
        virtual int GetClipBoneNr();
        virtual void InitializeMetaKeyEvents(Glacier::Animation::Header* pAnim);
        virtual void UpdateMetaKeyEvents();
        virtual void UpdateReloadShellAnim();
        virtual void UpdateReloadShellAnimMetaKeys();
        virtual bool FireAnimCallback(Glacier::Animation::ActiveAnimation*, float, float, uint32_t lBoneNr);
        virtual bool IsDetectable();

        Glacier::ZItem* GetBloodyVersionOfWeapon();
        Glacier::SREF PlayWeaponSound(uint8_t enumIndex, int soundEvent);
        void StartReloadSound(float startOffset);
        void ActivateReloadAnimSegment(float fromFrame);
        bool ReloadSoundCallback(Glacier::Animation::ActiveAnimation*, float, float, uint32_t);
        bool FireShellCallback(Glacier::Animation::ActiveAnimation*, float, float, uint32_t);
        bool IsSyringeOrFiberWire();
        void UpdateRecoil();
        void GetRecoil(Glacier::ZVector2& recoil);

        float m_fRecoilValues[5];
        float m_fRecoilDamping;
        float m_fRecoilShotImpact;
        float m_fRecoilMasterValue;
        Glacier::Animation::Header* m_pAnimReload;
        Glacier::Animation::Header* m_pAnimFire;
        Glacier::Animation::Header* m_pAnimChamber;
        Glacier::Animation::Header* m_pAnimUse;
        int32_t m_iClipBoneNr;
        int32_t m_nCurFrame;
        Glacier::ZVector3 m_vClipPosOld;
        bool m_bDualWeapon;
        bool m_bBeingReloaded;
        bool m_bSixShooter;
        RE_ADD_PADDING(1);
        Glacier::ZLNKOBJ* m_pGround;
        Glacier::ZREF m_rCurrentSound;
        Glacier::Animation::ActiveAnimation* m_pBoneAnim;
        ZStackArrayItemWeaponMetaKeyEvents m_MetaKeyEvents;
    };
    RE_VERIFY_SIZE(ZHM3ItemWeapon, 0x15C);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_fRecoilValues, 0xDC);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_fRecoilDamping, 0xF0);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_fRecoilMasterValue, 0xF8);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_pAnimReload, 0xFC);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_iClipBoneNr, 0x10C);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_vClipPosOld, 0x114);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_bDualWeapon, 0x120);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_bBeingReloaded, 0x121);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_bSixShooter, 0x122);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_pGround, 0x124);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_rCurrentSound, 0x128);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_pBoneAnim, 0x12C);
    RE_VERIFY_OFFSET(ZHM3ItemWeapon, m_MetaKeyEvents, 0x130);
}
