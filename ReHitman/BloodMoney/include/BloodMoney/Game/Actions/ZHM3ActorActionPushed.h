#pragma once

#include <Glacier/IK/ZLnkAction.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3Actor;

    class ZHM3ActorActionPushed : public Glacier::ZLnkAction
    {
    public:
        ZHM3ActorActionPushed(ZHM3Actor* pActor, Glacier::Animation::Header* pAnimPushed);

        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;

        Glacier::Animation::Header* m_pAnimPushed;
        bool m_bSpecialAnim;
        bool m_bUseMirroredAnim;
        bool m_bPushedFromHSMode;
        RE_ADD_PADDING(1);
        ZHM3Actor* m_pActor;
        Glacier::Animation::ActiveAnimation* m_pActiveAnim;
        int32_t m_iNrOfFrames;
        bool m_bUnconsciousOnExit;
        RE_ADD_PADDING(3);
        int32_t m_AnimId;
        int32_t m_iPushDirection;
        float m_fAssailantAngle;
        bool m_bFallFar;
        bool m_bHitRail;
        bool m_bStopCheckingForCollision;
        RE_ADD_PADDING(1);
        Glacier::Animation::Header* m_pPushOverRailAnim;
        Glacier::ZMat3x3 m_mPushOverRailMat;
        Glacier::ZVector3 m_vPushOverRailPos;
        Glacier::ZMat3x3 m_mColiBoxMat;
        Glacier::ZVector3 m_vColiBoxPos;
        Glacier::ZVector3 m_vColiBoxSize;
        uint32_t m_iColiBoxStripCount;
        uint8_t m_aColiData[0x2400];
    };

    RE_VERIFY_SIZE(ZHM3ActorActionPushed, 0x24A4);
    RE_VERIFY_OFFSET(ZHM3ActorActionPushed, m_pActor, 0x10);
    RE_VERIFY_OFFSET(ZHM3ActorActionPushed, m_iNrOfFrames, 0x18);
    RE_VERIFY_OFFSET(ZHM3ActorActionPushed, m_iPushDirection, 0x24);
    RE_VERIFY_OFFSET(ZHM3ActorActionPushed, m_mPushOverRailMat, 0x34);
    RE_VERIFY_OFFSET(ZHM3ActorActionPushed, m_mColiBoxMat, 0x64);
    RE_VERIFY_OFFSET(ZHM3ActorActionPushed, m_aColiData, 0xA4);
}
