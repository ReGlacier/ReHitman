#pragma once

#include <BloodMoney/Game/Actions/ZHitmanAction.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHitmanActionThrowItem : public ZHitmanAction
    {
    public:
        static constexpr uint32_t ActionId = 0x10000004u;
        explicit ZHitmanActionThrowItem(ZHitman3* hitman);
        bool Execute() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        virtual void Throw(float force); // PC slot 18, 0x60EE60
        bool CheckEarlyThrowCollision(); // 0x606720
        bool CheckElevatorCollision();   // 0x6067F0

        ZHitman3* m_pThrowHitman;                  // 0x10
        Glacier::ZItem* m_pItem;                   // 0x14
        Glacier::Animation::Header* m_pAnimation; // 0x18
        Glacier::Animation::Header* m_pThrow;     // 0x1C
        Glacier::Animation::Header* m_pThrowLow;  // 0x20
        Glacier::Animation::Header* m_pTighten;   // 0x24
        uint32_t m_nFrames;                       // 0x28
        float m_fProgress;                        // 0x2C
        float m_fReleaseStart;                    // 0x30
        float m_fReleaseEnd;                      // 0x34
        float m_fStartTime;                       // 0x38
        float m_fLastTime;                        // 0x3C
        float m_fReleaseTime;                     // 0x40
        bool m_bReleased;                         // 0x44
        bool m_bThrown;                           // 0x45
        bool m_bLeft;                             // 0x46
        bool m_bEarlyTestDone;                    // 0x47
        float m_fCharge;                          // 0x48
        Glacier::ZMat3x3 m_mHand;                 // 0x4C
        bool m_bSlipped;                          // 0x70
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZHitmanActionThrowItem, 0x74);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_pThrowHitman, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_pItem, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_pAnimation, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_pThrow, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_pThrowLow, 0x20);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_pTighten, 0x24);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_nFrames, 0x28);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_fProgress, 0x2C);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_fReleaseStart, 0x30);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_fReleaseEnd, 0x34);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_fStartTime, 0x38);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_fLastTime, 0x3C);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_fReleaseTime, 0x40);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_bReleased, 0x44);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_bThrown, 0x45);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_bLeft, 0x46);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_bEarlyTestDone, 0x47);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_fCharge, 0x48);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_mHand, 0x4C);
    RE_VERIFY_OFFSET(ZHitmanActionThrowItem, m_bSlipped, 0x70);
}
