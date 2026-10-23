#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/PF4/ZLocation.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier {
    class ZGEOM;

    class ZActorHeroCheckInside : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        //consts
        static constexpr Glacier::ZMSGID kActivateFrameUpdateMsg = 0x83A;         // Routes to ZEventBase::ActivateFrameUpdate
        static constexpr Glacier::ZMSGID kActorHeroCheckInsideEnterMsg = 0x839;   // PC 0x5D4DF0 notification

        //static
        DECLARE_ROUT_CLASS(ZActorHeroCheckInside);

        //vftable (overrides only; the class adds no new slots)
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        //api
        ZActorHeroCheckInside();
        bool IsInside(Glacier::ZGEOM* pGeom);
        void GetNearbyActors();
        void CheckNearbyActors();

        //data (total size is 0x15C, base size is 0x30)
        Glacier::ZREF m_rReceiver;
        float m_fCheckDist;
        PF4::ZLocation m_MapLocation;
        PF4::ZInterface::ZResult m_aResults[32];
        uint32_t m_iNumberOfResults;
        uint32_t m_iCurrentCheckIndex;
        uint32_t m_iActorType;
        uint32_t m_iHitmanType;
    };
    RE_VERIFY_SIZE(ZActorHeroCheckInside, 0x15C);
    RE_VERIFY_OFFSET(ZActorHeroCheckInside, m_rReceiver, 0x30);
    RE_VERIFY_OFFSET(ZActorHeroCheckInside, m_fCheckDist, 0x34);
    RE_VERIFY_OFFSET(ZActorHeroCheckInside, m_MapLocation, 0x38);
    RE_VERIFY_OFFSET(ZActorHeroCheckInside, m_aResults, 0x4C);
    RE_VERIFY_OFFSET(ZActorHeroCheckInside, m_iNumberOfResults, 0x14C);
    RE_VERIFY_OFFSET(ZActorHeroCheckInside, m_iCurrentCheckIndex, 0x150);
    RE_VERIFY_OFFSET(ZActorHeroCheckInside, m_iActorType, 0x154);
    RE_VERIFY_OFFSET(ZActorHeroCheckInside, m_iHitmanType, 0x158);
}