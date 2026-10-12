#pragma once

#include <Glacier/GameBase/Movement/ZMovementBaseMove.h>

namespace Glacier
{
    struct ZGEOM;

    struct ZMovementGuide : public ZMovementBaseMove
    {
        ZMovementGuide(ZPlayer* pPlayer, uint32_t lType);
        ~ZMovementGuide() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        void ClassInit2() override;
        void TerminateControl(bool bAbort) override;
        void WantControl(const float* pMat, const float* pPos, const float* pSpeed) override;
        void GotControl() override;
        void Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        void GetAnims() override;
        float GetActiveAnim(Animation::Header** ppHeader, const float* pMat, const float* pPos,
            const float* pSpeed, const float* pWantedSpeed, int& lMode) override;
        void DisableUpperBody() override;
        void DisableHeadDirection() override;
        void CalcNewSpeed(const float* pMat, const float* pSpeed, float* pWantedSpeed, float* pTurnSpeed) override;

        static RTP::ZPropertyInfo Info;

        float m_fGuideParameter;
        ZGEOM* m_pGuideGeom;
        ZGEOM* m_pGuideList;
        uint8_t m_GuideData[0x18];
        ZAnimVariationDefs m_ClimbLadder;
        float m_fGuideSide;
        bool m_bGuiding;
        bool m_bGuideLeft;
        bool m_bGuideRight;
        bool m_bGuideReserved;
        ZVector3 m_vGuideOffset;
        bool m_bWallLeft;
        bool m_bWallRight;
        bool m_bGuideReverse;
        bool m_bGuideAligned;
    };
    RE_VERIFY_SIZE(ZMovementGuide, 0x530);
}
