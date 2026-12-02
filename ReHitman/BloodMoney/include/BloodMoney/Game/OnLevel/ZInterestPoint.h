#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/PF4/ZLocation.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman
{
    class ZInterestPoint : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        enum class eStartActivated : int { False = 0, True = 1 };
        enum class eInterestType : int { FOOD = 0, DRINK = 1, TOILET = 2, INTERESTING = 3 };
        enum class eInterestLevel : int
        {
            IL_Neutral = 0,
            IL_Interesting = 1,
            IL_Strange = 2,
            IL_Suspicious = 3,
        };

        DECLARE_ROUT_CLASS(ZInterestPoint);
        ZInterestPoint();
        ~ZInterestPoint() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void CopyData(const Glacier::ZEventBase* source) override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        void UpdateLocation();

        Glacier::PF4::ZLocation m_Location;
        bool m_bOwnerIsActor;
        RE_ADD_PADDING(3);
        float m_fRadius;
        float m_fProbability;
        Glacier::ZVector3 m_vPosition;
        Glacier::ZREF m_rSource;
        eInterestLevel m_eInterestLevel;
        eInterestType m_eInterestType;
        uint32_t m_lUpdateInterval;
        uint32_t m_lFrameOffset;
        eStartActivated m_eActivationState;
    };
    RE_VERIFY_SIZE(ZInterestPoint, 0x74);
    RE_VERIFY_OFFSET(ZInterestPoint, m_Location, 0x30);
    RE_VERIFY_OFFSET(ZInterestPoint, m_bOwnerIsActor, 0x44);
    RE_VERIFY_OFFSET(ZInterestPoint, m_fRadius, 0x48);
    RE_VERIFY_OFFSET(ZInterestPoint, m_fProbability, 0x4C);
    RE_VERIFY_OFFSET(ZInterestPoint, m_vPosition, 0x50);
    RE_VERIFY_OFFSET(ZInterestPoint, m_rSource, 0x5C);
    RE_VERIFY_OFFSET(ZInterestPoint, m_eInterestLevel, 0x60);
    RE_VERIFY_OFFSET(ZInterestPoint, m_eInterestType, 0x64);
    RE_VERIFY_OFFSET(ZInterestPoint, m_lUpdateInterval, 0x68);
    RE_VERIFY_OFFSET(ZInterestPoint, m_lFrameOffset, 0x6C);
    RE_VERIFY_OFFSET(ZInterestPoint, m_eActivationState, 0x70);
}
