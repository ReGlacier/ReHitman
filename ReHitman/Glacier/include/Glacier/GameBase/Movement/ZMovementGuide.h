#pragma once

#include <Glacier/GameBase/Movement/ZMovementBaseMove.h>

namespace Glacier
{
    class ZGEOM;
    class ZLIST;
    class ZSHAPE;

    struct ZMovementGuide : public ZMovementBaseMove
    {
        ZMovementGuide(ZPlayer* pPlayer, uint32_t lType);
        ~ZMovementGuide() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        void ClassInit2() override;
        bool TerminateControl(bool bAbort) override;
        bool WantControl(const float* pMat, const float* pPos, const float* pSpeed) override;
        void GotControl() override;
        void Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        void GetAnims() override;
        float GetActiveAnim(Animation::Header** ppHeader, const float* pMat, const float* pPos,
            const float* pSpeed, const float* pWantedSpeed, int& lMode) override;
        bool DisableUpperBody() override;
        bool DisableHeadDirection() override;
        void CalcNewSpeed(const float* pMat, const float* pSpeed, float* pWantedSpeed, float* pTurnSpeed) override;

        STATIC_CLASS_VAR(ZMovementGuide, RTP::ZPropertyInfo, Info);

        float m_fGuideParameter;
        ZSHAPE* m_pGuideGeom;
        ZLIST* m_pGuideList;
        ZVector3 m_vLadderTop;
        ZVector3 m_vGuideTransition;
        ZAnimVariationDefs m_ClimbLadder;
        float m_fGuideSide;
        bool m_bGuiding;
        bool m_bGuideLeft;
        RE_ADD_PADDING(2);
        ZVector3 m_vGuideOffset;
        bool m_bWallLeft;
        bool m_bWallRight;
        bool m_bGuideReverse;
        bool m_bGuideAligned;
    };
    RE_VERIFY_SIZE(ZMovementGuide, 0x530);
}
