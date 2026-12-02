#pragma once
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/PF4/ZLocation.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/ZMessageResolver.h>

namespace Hitman
{
    class ZTriggerLine : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZTriggerLine, ZGEOM, TriggerLine, 48, 0);
        STATIC_CLASS_VAR(ZTriggerLine, Glacier::ZMessageResolver, m_RemoveMessage);
        ZTriggerLine();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID, Glacier::ZDATA) override;
        void SetLine(const Glacier::ZVector3& start, const Glacier::ZVector3& direction);
        int Side(Glacier::ZGEOM* actor) const;
        void AddActor(Glacier::ZGEOM* actor, int side);
        void RemoveActor(Glacier::ZGEOM* actor);
        void PollActors();

        Glacier::ZGEOMREF m_rTarget;
        Glacier::ZMSGID m_Message;
        RE_ADD_PADDING(2);
        float m_fLength;
        Glacier::ZVector3 m_vStart;
        Glacier::ZVector3 m_vDirection;
        Glacier::ZMat3x3 m_mBox;
        Glacier::ZVector3 m_vCenter;
        Glacier::ZVector3 m_vSize;
        float m_fArmTime;
        bool m_bArmed;
        RE_ADD_PADDING(3);
        Glacier::PF4::ZLocation m_Location;
        struct SActor { Glacier::ZGEOM* Actor; int Side; };
        SActor m_Actors[10];
        uint32_t m_lActorCount;
        uint32_t m_lActorIndex;
        int32_t m_lActorType;
        int32_t m_lHeroType;
    };
    RE_VERIFY_SIZE(ZTriggerLine, 0x10C);
    RE_VERIFY_SIZE(ZTriggerLine::SActor, 0x8);
    RE_VERIFY_OFFSET(ZTriggerLine::SActor, Actor, 0x0);
    RE_VERIFY_OFFSET(ZTriggerLine::SActor, Side, 0x4);
    RE_VERIFY_OFFSET(ZTriggerLine, m_rTarget, 0x30);
    RE_VERIFY_OFFSET(ZTriggerLine, m_Message, 0x34);
    RE_VERIFY_OFFSET(ZTriggerLine, m_fLength, 0x38);
    RE_VERIFY_OFFSET(ZTriggerLine, m_vStart, 0x3C);
    RE_VERIFY_OFFSET(ZTriggerLine, m_vDirection, 0x48);
    RE_VERIFY_OFFSET(ZTriggerLine, m_mBox, 0x54);
    RE_VERIFY_OFFSET(ZTriggerLine, m_vCenter, 0x78);
    RE_VERIFY_OFFSET(ZTriggerLine, m_vSize, 0x84);
    RE_VERIFY_OFFSET(ZTriggerLine, m_fArmTime, 0x90);
    RE_VERIFY_OFFSET(ZTriggerLine, m_bArmed, 0x94);
    RE_VERIFY_OFFSET(ZTriggerLine, m_Location, 0x98);
    RE_VERIFY_OFFSET(ZTriggerLine, m_Actors, 0xAC);
    RE_VERIFY_OFFSET(ZTriggerLine, m_lActorCount, 0xFC);
    RE_VERIFY_OFFSET(ZTriggerLine, m_lActorIndex, 0x100);
    RE_VERIFY_OFFSET(ZTriggerLine, m_lActorType, 0x104);
    RE_VERIFY_OFFSET(ZTriggerLine, m_lHeroType, 0x108);
}
