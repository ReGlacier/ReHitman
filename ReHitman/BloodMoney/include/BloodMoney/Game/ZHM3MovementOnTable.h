#pragma once
#include <BloodMoney/Game/ZHM3Movement.h>

namespace Hitman
{
    struct ZHM3MovementOnTable : ZHM3MovementBaseMove
    {
        ZHM3MovementOnTable(ZHitman3* hitman, uint32_t type);
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool WantControl(const float*, const float*, const float*) override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
        void GetAnims() override;
        float GetActiveAnim(Glacier::Animation::Header** header, const float* mat, const float* pos,
            const float* newMat, const float* newPos, int& mode) override;
        void SetBed(Glacier::ZGEOM* bed) { m_pBed = bed; }
        void StartGetUp();
        bool IsPriestInPositionForHumanShield();
        STATIC_CLASS_VAR(ZHM3MovementOnTable, Glacier::RTP::ZPropertyInfo, Info);
        ZHitman3* m_pHitman;
        Glacier::ZGEOM* m_pBed;
        int32_t m_iCurrentLevel;
        Glacier::Animation::Header* m_pDeadAnim;
        bool m_bDone;
        bool m_bGettingUp;
        bool m_bMadeVisible;
        bool m_bHumanShieldGetup;
    };
    RE_VERIFY_SIZE(ZHM3MovementOnTable, 0x4E8);
    RE_VERIFY_OFFSET(ZHM3MovementOnTable, m_pHitman, 0x4D4);
    RE_VERIFY_OFFSET(ZHM3MovementOnTable, m_pBed, 0x4D8);
    RE_VERIFY_OFFSET(ZHM3MovementOnTable, m_iCurrentLevel, 0x4DC);
    RE_VERIFY_OFFSET(ZHM3MovementOnTable, m_pDeadAnim, 0x4E0);
    RE_VERIFY_OFFSET(ZHM3MovementOnTable, m_bDone, 0x4E4);
}
