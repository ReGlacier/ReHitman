#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZMessageResolver.h>


namespace Hitman
{
    class CElevatorButton : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(CElevatorButton, ZGEOM, ElevatorButton, 32, 0);

        STATIC_CLASS_VAR(CElevatorButton, Glacier::ZMessageResolver, s_msgPushButton);
        STATIC_CLASS_VAR(CElevatorButton, Glacier::ZMessageResolver, s_msgRegisterElevator);
        STATIC_CLASS_VAR(CElevatorButton, Glacier::ZMessageResolver, s_msgRegisterKeycardReader);
        STATIC_CLASS_VAR(CElevatorButton, Glacier::ZMessageResolver, s_msgRequestElevatorInfo);

        CElevatorButton();
        ~CElevatorButton() override = default;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void PostInit2() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        Glacier::ZMsg m_dwCallMsg;
        RE_ADD_PADDING(2);
        Glacier::ZAUDIOREF m_rSound;
        Glacier::ZREF m_rTarget;
        Glacier::ZREF m_rElevatorHouse;
        const char* m_pszActionName;
        Glacier::ZREF m_rKeyCardReader;
        Glacier::ZAction* m_pAction;
    };

    RE_VERIFY_SIZE(CElevatorButton, 0x4C);
    RE_VERIFY_OFFSET(CElevatorButton, m_dwCallMsg, 0x30);
    RE_VERIFY_OFFSET(CElevatorButton, m_rSound, 0x34);
    RE_VERIFY_OFFSET(CElevatorButton, m_rTarget, 0x38);
    RE_VERIFY_OFFSET(CElevatorButton, m_rElevatorHouse, 0x3C);
    RE_VERIFY_OFFSET(CElevatorButton, m_pszActionName, 0x40);
    RE_VERIFY_OFFSET(CElevatorButton, m_rKeyCardReader, 0x44);
    RE_VERIFY_OFFSET(CElevatorButton, m_pAction, 0x48);
}
