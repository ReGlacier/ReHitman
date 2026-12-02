#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/LINKSORTREFTAB.h>

namespace Hitman
{
    class CElevatorPanel : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(CElevatorPanel, ZGEOM, ElevatorPanel, 32, 0);

        STATIC_CLASS_VAR(CElevatorPanel, Glacier::ZMessageResolver, s_msgOpenElevatorDoor);
        STATIC_CLASS_VAR(CElevatorPanel, Glacier::ZMessageResolver, s_msgRegisterPanel);
        STATIC_CLASS_VAR(CElevatorPanel, Glacier::ZMessageResolver, s_msgGetActionForFloor);

        CElevatorPanel();
        ~CElevatorPanel() override = default;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void GetTargets(Glacier::ZGEOMREF& reference);
        void SetTargets(const Glacier::ZGEOMREF& reference);
        void Init2() override;
        void PostInit2() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

    private:
        void InitTargets(Glacier::ZLIST* pTargetList);
        bool IsActionExist(Glacier::ZMSGID message, const char* pActionName) const;

    public:
        Glacier::ZAUDIOREF m_rSound;
        Glacier::ZLIST* m_pTargetList;
        Glacier::LINKSORTREFTAB m_Targets;
        Glacier::ZREF m_rElevatorHouse;
        Glacier::ZMsg m_dwCallMsg;
        RE_ADD_PADDING(2);
    };

    RE_VERIFY_SIZE(CElevatorPanel, 0x6C);
    RE_VERIFY_OFFSET(CElevatorPanel, m_rSound, 0x30);
    RE_VERIFY_OFFSET(CElevatorPanel, m_pTargetList, 0x34);
    RE_VERIFY_OFFSET(CElevatorPanel, m_Targets, 0x38);
    RE_VERIFY_OFFSET(CElevatorPanel, m_rElevatorHouse, 0x64);
    RE_VERIFY_OFFSET(CElevatorPanel, m_dwCallMsg, 0x68);
}
