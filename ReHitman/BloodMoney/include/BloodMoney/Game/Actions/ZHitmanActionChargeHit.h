#pragma once
#include <BloodMoney/Game/Actions/ZHitmanAction.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3Actor;
    class ZHM3ItemWeapon;
    // The eleven PC charge-hit variants share this 0x9C state and 46-slot ABI.
    // Variant policies are selected by the original action id; no extra state or slots.
    class ZHitmanActionChargeHit : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionChargeHit(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        // PC slots 18..45.
        // MSVC emits each overload group in reverse declaration order: pairs precede singles.
        virtual void SetTighten(Glacier::Animation::Header*);
        virtual void SetTighten(Glacier::Animation::Header*, Glacier::Animation::Header*);
        virtual void SetHit(Glacier::Animation::Header*);
        virtual void SetHit(Glacier::Animation::Header*, Glacier::Animation::Header*);
        virtual void SetHold(Glacier::Animation::Header*);
        virtual void SetHold(Glacier::Animation::Header*, Glacier::Animation::Header*);
        virtual int GetDamageType() const;
        virtual float GetStrength() const;
        virtual void GetCheckPoints(Glacier::ZVector3&, Glacier::ZVector3&, float&) const;
        virtual bool CanPlayHit() const;
        virtual bool CanPlayMiss() const;
        virtual bool AllowSittingKill() const;
        virtual bool ActivateKill(ZHM3Actor*);
        virtual void AdjustPointsForOwner(ZHitman3*, Glacier::ZVector3&, Glacier::ZVector3&, float&) const;
        virtual void AdjustPoints(Glacier::ZVector3&, Glacier::ZVector3&, float&) const;
        virtual float GetHitCallbackFrame() const;
        virtual void PlayHitSound(uint32_t bone, float frame);
        virtual void BeforeAttack();
        virtual Glacier::Animation::Header* GetChargeAnimation() const;
        virtual Glacier::Animation::Header* GetHitAnimation() const;
        virtual Glacier::Animation::Header* GetMissAnimation() const;
        virtual Glacier::Animation::Header* GetKillChargeAnimation() const;
        virtual void KillDamage();
        virtual void MoveVictimGroup(const Glacier::ZVector3&);
        virtual bool CanUseKill(ZHM3Actor*);
        virtual float GetFacingThreshold() const;
        virtual void UpdateKillCharge();
        virtual uint32_t GetReserved() const;

        bool CheckVictimCollision(Glacier::COLI& coli);
        bool IsOccluded(const Glacier::ZVector3&, const Glacier::ZVector3&, ZHM3Actor*) const;
        bool IsBehind(ZHM3Actor*) const;
        ZHM3Actor* Sweep(const Glacier::ZVector3&, const Glacier::ZVector3&, float);
        void PushCrowd(float range);
        void PlayMiss();

        ZHitman3* m_pOwner;
        ZHM3Actor* m_pTarget;
        float m_fHitFraction;
        float m_fKillChargeFraction;
        float m_fKillChargeEnd;
        Glacier::TIMETYPE m_StartTime;
        Glacier::Animation::Header* m_Tighten[2];
        Glacier::Animation::Header* m_Hit[2];
        Glacier::Animation::Header* m_Hold[2];
        uint32_t m_lReserved40;
        int32_t m_iLastFrame;
        Glacier::Animation::ActiveAnimation* m_pHitAnim;
        bool m_bHasAnimation;
        bool m_bTerminating;
        bool m_bKillReady;
        RE_ADD_PADDING(1);
        uint32_t m_iState;
        Glacier::ZVector3 m_vFrom;
        Glacier::ZVector3 m_vTo;
        Glacier::ZVector3 m_vContact;
        Glacier::ZVector3 m_vDirection;
        uint32_t m_lBodyPart;
        ZHM3ItemWeapon* m_pWeapon;
        Glacier::ZVector3 m_vPreviousPosition;
        Glacier::ZREF m_rCrowd;
    };
    RE_VERIFY_SIZE(ZHitmanActionChargeHit, 0x9C);
    RE_VERIFY_OFFSET(ZHitmanActionChargeHit, m_pOwner, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionChargeHit, m_iState, 0x50);
    RE_VERIFY_OFFSET(ZHitmanActionChargeHit, m_pWeapon, 0x88);
}
