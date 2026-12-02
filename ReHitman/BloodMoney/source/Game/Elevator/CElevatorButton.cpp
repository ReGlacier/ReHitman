#include <BloodMoney/Game/Elevator/CElevatorButton.h>

#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>
#include <cstdio>

namespace Hitman
{
    namespace
    {
        void PlayButtonSound(Glacier::ZGEOM* pGeom, Glacier::ZAUDIOREF sound)
        {
            if (!pGeom || !sound || !Glacier::g_pSysInterface->m_pSoundDll)
                return;

            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            pGeom->GetMatPos(matrix, position);
            pGeom->GetCen(position);
            pGeom->GetRootPoint(position);

            Glacier::ZGROUP* pParent = pGeom->Parent();
            if (pParent)
                pParent->AddSound3d(matrix.data, &position.x, sound, 0, 0, 0);
        }
    }

    namespace ElevatorButtonProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZAction*> Action{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAction_ptr,
            .m_Offset = CLASS_PROPERTY(CElevatorButton, m_pAction)};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> ElevatorHouse{
            .m_Node = {.m_Next = Action, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CElevatorButton, m_rElevatorHouse))};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Target{
            .m_Node = {.m_Next = ElevatorHouse, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CElevatorButton, m_rTarget))};
        static Glacier::RTP::ZDataProperty<uint32_t> Sound{
            .m_Node = {.m_Next = Target, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(CElevatorButton, m_rSound)};
        static Glacier::RTP::ZDataProperty<Glacier::ZMsg> CallMsg{
            .m_Node = {.m_Next = Sound, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZMsg,
            .m_Offset = CLASS_PROPERTY(CElevatorButton, m_dwCallMsg)};
    }

    CElevatorButton::CElevatorButton()
        : m_rKeyCardReader(0)
        , m_pAction(nullptr)
    {
    }

    const Glacier::RTP::ZPropertyInfo& CElevatorButton::GetProperties() const
    {
        return Info;
    }

    void CElevatorButton::Init()
    {
        m_pszActionName = "AllLevels/Actions/CallElevator";
    }

    void CElevatorButton::PostInit2()
    {
        if (m_pAction)
            return;

        ZASSERT(m_pBaseGeom);
        ZASSERT(static_cast<Glacier::ZMSGID>(s_msgPushButton) != Glacier::AT_PICKUP);
        m_pAction = Glacier::ZAction::AddAction(
            m_pBaseGeom,
            m_pszActionName,
            m_pszActionName,
            Glacier::AT_ELEVATORBUTTON,
            static_cast<Glacier::ZMSGID>(s_msgPushButton),
            m_pBaseGeom->GetRef(),
            100,
            50);
    }

    int CElevatorButton::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        const Glacier::ZMSGID pushButton = static_cast<Glacier::ZMSGID>(s_msgPushButton);
        if (command == pushButton)
        {
            if (!m_rElevatorHouse)
            {
                std::printf("ElevatorButton: Error!! no ElevatorHouse registered\n");
                return 0;
            }

            if (Glacier::ZGEOM::RefToPtr(m_rTarget))
            {
                ZASSERT(m_pBaseGeom);
                m_pBaseGeom->SendCommand(
                    m_rElevatorHouse,
                    m_dwCallMsg.m_Value,
                    reinterpret_cast<void*>(m_rTarget));

                if (!m_rKeyCardReader)
                    PlayButtonSound(m_pBaseGeom, m_rSound);
            }
        }
        else if (command == static_cast<Glacier::ZMSGID>(s_msgRegisterElevator))
        {
            m_rElevatorHouse = static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data));
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->GetRef();
        }
        else if (command == static_cast<Glacier::ZMSGID>(s_msgRegisterKeycardReader))
        {
            ZASSERT(!m_rKeyCardReader);
            m_rKeyCardReader = static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data));
            if (m_pAction)
                m_pAction->Hide();
        }
        else if (command == static_cast<Glacier::ZMSGID>(s_msgRequestElevatorInfo) && m_rElevatorHouse)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(m_rElevatorHouse, command, data);

            Glacier::ZGEOM* pElevator = Glacier::ZGEOM::RefToPtr(m_rElevatorHouse);
            Glacier::ZGEOM* pTarget = Glacier::ZGEOM::RefToPtr(m_rTarget);
            ZASSERT(pElevator);
            ZASSERT(pTarget);
            if (data && pElevator && pTarget)
            {
                Glacier::ZVector3 elevatorPosition;
                Glacier::ZVector3 targetPosition;
                pElevator->GetPos(elevatorPosition);
                pTarget->GetPos(targetPosition);

                auto* pQuery = static_cast<uint8_t*>(data);
                pQuery[5] = std::fabs(elevatorPosition.y - targetPosition.y) < 30.0f;
                *reinterpret_cast<Glacier::ZREF*>(pQuery + 8) = m_rElevatorHouse;
            }
        }
        return 0;
    }

    DEFINE_ROUT_CLASS_NAMED(CElevatorButton, ZGEOM, ElevatorButton, 32, 0,
        0x008088B8, ElevatorButtonProperties::CallMsg, Glacier::ZEventBase, nullptr);

    STATIC_CLASS_VAR_IMPL(CElevatorButton, Glacier::ZMessageResolver, s_msgPushButton,
        0x009AE938, {"PushButton"});
    STATIC_CLASS_VAR_IMPL(CElevatorButton, Glacier::ZMessageResolver, s_msgRegisterElevator,
        0x009AE944, {"RegisterElevator"});
    STATIC_CLASS_VAR_IMPL(CElevatorButton, Glacier::ZMessageResolver, s_msgRegisterKeycardReader,
        0x009AE950, {"MSG_REGISTERKEYCARDREADER"});
    STATIC_CLASS_VAR_IMPL(CElevatorButton, Glacier::ZMessageResolver, s_msgRequestElevatorInfo,
        0x009AE95C, {"RequestElevatorInfo"});
}
