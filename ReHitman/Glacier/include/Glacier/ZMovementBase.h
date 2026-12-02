#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/RTP/Base.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/Animation/Fwd.h>
#include <Glacier/Animation/ZAnimVariationHandle.h>
#include <Glacier/ZSTL/TIMETYPE.h>

namespace Glacier
{
    struct ZPlayer;
    struct ZSphereImpact;
    class ZCollisionBox;

    struct ZAnimVariationDefs
    {
        void SetAnimProperties();

        float m_fSpeed;
        int32_t m_lFrames;
        ZVector3 m_vMovement;
        ZAnimVariationHandle m_hAnim;
        RE_ADD_PADDING(2);
        Animation::Header* m_pHeader;
        uint32_t m_lFlags;
    };
    RE_VERIFY_SIZE(ZAnimVariationDefs, 0x20);

    struct ZMovementBase : public RTP::cBase
    {
        ZMovementBase(ZPlayer* pPlayer, uint32_t lType);
        ~ZMovementBase() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        static const RTP::ZPropertyInfo& Properties() { return Info; }
        uint32_t GetType() const { return m_lType; }

        virtual void ClassInit2();
        virtual bool TerminateControl(bool bAbort);
        virtual bool WantControl(const float* pMat, const float* pPos, const float* pSpeed);
        virtual void GotControl();
        virtual void RemoveControl();
        virtual void Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed);
        virtual void FrameUpdate();
        virtual void AnimEnd(Animation::ActiveAnimation* pAnimation);
        virtual void GetAnims();
        virtual float GetActiveAnim(Animation::Header** ppHeader, const float* pMat, const float* pPos,
            const float* pNewMat, const float* pNewPos, int& lMode);
        virtual bool DisableUpperBody();
        virtual bool DisableHeadDirection();
        virtual float BlendInSpeed(const Animation::Header* pHeader);
        virtual Animation::Header* GetCurrentUBAnim(uint32_t* pMode);
        virtual void CalcNewSpeed(const float* pMat, const float* pSpeed, float* pWantedSpeed, float* pTurnSpeed);
        virtual void CalcNewPosAndSpeed(const float* pMat, const float* pPos, float* pNewMat,
            float* pNewPos, float* pNewSpeed);
        virtual void AddGravityToSpeed(float* pSpeed, float fScale);
        virtual void CheckGroundContact(float fOldAnimPrc, float fNewAnimPrc);
        virtual bool CheckCollision(const float* pMat, const float* pPos, float* pNewMat,
            float* pNewPos, float* pNewSpeed) const;
        virtual bool CheckMovingSphereCollision(ZSphereImpact* pImpact, const float* pMat, const float* pPos,
            float* pNewMat, float* pNewPos, float* pNewSpeed) const;
        virtual bool GetActiveAnimMovement(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos) const;
        virtual Animation::Header* GetAnimHeaderFromVariation(ZAnimVariationHandle handle);
        virtual void InitAnimGroundMovement(Animation::Header* pHeader, float fFrame);
        virtual void GetAnimGroundMovement(Animation::Header* pHeader, float fFrame, const float* pMat,
            const float* pPos, float* pNewMat, float* pNewPos, float* pMovement, bool bLocal);
        virtual bool ChangeDimensions(float* pMat, float* pPos, const float* pOldSize, const float* pNewSize) const;

        ZAnimVariationHandle FindAnimHandle(const char* pszName) const;
        float FrameDelta() const;
        float DeltaTime() const { return FrameDelta(); }
        float FrameScale() const;

        // Movement states are RTP objects, not geometry or rout-event factory classes.
        STATIC_CLASS_VAR(ZMovementBase, RTP::ZPropertyInfo, Info);
        static int32_t m_lContactSoundProperty;

        ZMat3x3 m_mGroundMovement;
        ZVector3 m_vGroundMovement;
        float m_fGroundMovementLastFrame;
        ZPlayer* m_pPlayer;
        ZCollisionBox* m_pCollisionData;
        float m_fAnimPrc;
        uint32_t m_lType;
        float m_fFrameTime;
        float m_fDeltaFrameTime;
        bool m_bPushOut;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZMovementBase, 0x54);
    RE_VERIFY_OFFSET(ZMovementBase, m_mGroundMovement, 0x04);
    RE_VERIFY_OFFSET(ZMovementBase, m_vGroundMovement, 0x28);
    RE_VERIFY_OFFSET(ZMovementBase, m_fGroundMovementLastFrame, 0x34);
    RE_VERIFY_OFFSET(ZMovementBase, m_pPlayer, 0x38);
    RE_VERIFY_OFFSET(ZMovementBase, m_pCollisionData, 0x3C);
    RE_VERIFY_OFFSET(ZMovementBase, m_fAnimPrc, 0x40);
    RE_VERIFY_OFFSET(ZMovementBase, m_lType, 0x44);
    RE_VERIFY_OFFSET(ZMovementBase, m_fFrameTime, 0x48);
    RE_VERIFY_OFFSET(ZMovementBase, m_fDeltaFrameTime, 0x4C);
    RE_VERIFY_OFFSET(ZMovementBase, m_bPushOut, 0x50);
}
