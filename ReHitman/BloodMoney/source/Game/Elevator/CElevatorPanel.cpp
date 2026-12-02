#include <BloodMoney/Game/Elevator/CElevatorPanel.h>

#include <BloodMoney/Game/Elevator/CElevatorHouse.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>
#include <cstdio>

namespace Hitman
{
    namespace
    {
        Glacier::ZREF FindPanelAction(
            Glacier::ZGEOM* pGeom,
            Glacier::ZMSGID message,
            const char* pActionName)
        {
            if (!pGeom || !pActionName || !pGeom->m_pExData ||
                reinterpret_cast<intptr_t>(pGeom->m_pExData) == -2 ||
                !pGeom->m_pExData->_Events.ChkEvents())
            {
                return 0;
            }

            Glacier::ZGeomEventListBuffers::ValueRun run{};
            pGeom->m_pExData->_Events.InitValueRun(run);
            for (Glacier::ZREF eventRef = pGeom->m_pExData->_Events.GetValueFromValueRun(run);
                 eventRef != 1;
                 pGeom->m_pExData->_Events.NextValueRun(run),
                     eventRef = pGeom->m_pExData->_Events.GetValueFromValueRun(run))
            {
                Glacier::ZEventBase* pEvent = Glacier::ZEventBase::RefToPtr(eventRef);
                const char* pEventName = pEvent ? pEvent->EventName() : nullptr;
                if (!pEventName || Glacier::striwcmp(pEventName, "Action") != 0)
                    continue;

                auto* pAction = static_cast<Glacier::ZAction*>(pEvent);
                const char* pOriginalName = pAction->m_szOriginalString.c_str();
                if (pAction->m_eType == Glacier::AT_ELEVATORBUTTON &&
                    (!message || pAction->m_msgMessage == message) &&
                    pOriginalName && Glacier::strcasecmp(pOriginalName, pActionName) == 0)
                {
                    return eventRef;
                }
            }
            return 0;
        }

        void PlayPanelSound(Glacier::ZGEOM* pGeom, Glacier::ZAUDIOREF sound)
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

    namespace ElevatorPanelProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZMsg> CallMsg{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZMsg,
            .m_Offset = CLASS_PROPERTY(CElevatorPanel, m_dwCallMsg)};
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> ElevatorHouse{
            .m_Node = {.m_Next = CallMsg, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CElevatorPanel, m_rElevatorHouse))};
        static Glacier::RTP::ZVirtualProperty<Glacier::ZGEOMREF> Targets{
            .m_Node = {.m_Next = ElevatorHouse, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_ZGEOMREF,
            .m_Get = &CElevatorPanel::GetTargets,
            .m_Set = &CElevatorPanel::SetTargets};
        static Glacier::RTP::ZDataProperty<uint32_t> Sound{
            .m_Node = {.m_Next = Targets, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(CElevatorPanel, m_rSound)};
    }

    CElevatorPanel::CElevatorPanel()
        : m_Targets(8, 2)
    {
    }

    const Glacier::RTP::ZPropertyInfo& CElevatorPanel::GetProperties() const
    {
        return Info;
    }

    void CElevatorPanel::GetTargets(Glacier::ZGEOMREF&)
    {
        // PC 0x4636F0: the scene target list is a write-only property.
        ZASSERT(false);
    }

    void CElevatorPanel::SetTargets(const Glacier::ZGEOMREF& reference)
    {
        // VERIFIED WITH PC AT 0x5C1B10
        m_pTargetList = static_cast<Glacier::ZLIST*>(Glacier::ZGEOM::RefToPtr(reference.GetRef()));
    }

    void CElevatorPanel::Init2()
    {
        if (!m_rElevatorHouse)
            return;

        ZASSERT(s_msgRegisterPanel.m_MessageID != 0);
        m_pBaseGeom->SendCommand(
            m_rElevatorHouse,
            static_cast<Glacier::ZMSGID>(s_msgRegisterPanel),
            reinterpret_cast<void*>(m_pBaseGeom->GetRef()));
    }

    void CElevatorPanel::PostInit2()
    {
        if (m_pTargetList)
            InitTargets(m_pTargetList);
    }

    void CElevatorPanel::InitTargets(Glacier::ZLIST* pTargetList)
    {
        ZASSERT(m_pBaseGeom);

        sElevatorInfo elevatorInfo{};
        elevatorInfo.eState = ES_NOTINIT;
        const Glacier::ZMSGID requestElevatorInfo =
            Glacier::g_pEngineData->RegisterZMsg("RequestElevatorInfo", 0, __FILE__, __LINE__);
        m_pBaseGeom->SendCommand(m_rElevatorHouse, requestElevatorInfo, &elevatorInfo);

        static const char* openDoorAction = "AllLevels/Actions/OpenDoor";
        if (elevatorInfo.pDoors && elevatorInfo.pDoors->Count() && elevatorInfo.eType == E_NORMAL)
        {
            const Glacier::ZREF actionName =
                static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(openDoorAction));
            uint32_t* pEntry = m_Targets.AddSort(actionName, -100000.0f, 0);
            pEntry[1] = 0;
            pEntry[2] = actionName;
        }

        const Glacier::ZMSGID getName =
            Glacier::g_pEngineData->RegisterZMsg("GetName", 0, __FILE__, __LINE__);
        if (pTargetList && pTargetList->m_pZList)
        {
            Glacier::RefRun run;
            pTargetList->m_pZList->RunInitNxtRef(&run);
            for (Glacier::ZREF targetRef = pTargetList->m_pZList->RunNxtRef(&run);
                 run;
                 targetRef = pTargetList->m_pZList->RunNxtRef(&run))
            {
                Glacier::ZGEOM* pTarget = Glacier::ZGEOM::RefToPtr(targetRef);
                if (!pTarget)
                    continue;

                const char* pActionName = nullptr;
                m_pBaseGeom->SendCommand(pTarget, getName, &pActionName);
                if (!pActionName)
                    continue;

                Glacier::ZVector3 position{};
                pTarget->GetRootPoint(position);
                const Glacier::ZREF actionName =
                    static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(pActionName));
                uint32_t* pEntry = m_Targets.AddSort(actionName, -position.y, 0);
                pEntry[1] = targetRef;
                pEntry[2] = actionName;
            }
        }

        int priority = 100;
        int activationIndex = 0;
        Glacier::RefRun run;
        m_Targets.RunInitNxtRef(&run);
        for (uint32_t* pEntry = m_Targets.RunNxtRefPtr(&run);
             run;
             pEntry = m_Targets.RunNxtRefPtr(&run), priority -= 5)
        {
            const char* pActionName = reinterpret_cast<const char*>(pEntry[2]);
            Glacier::ZMSGID message;
            if (Glacier::strcasecmp(pActionName, openDoorAction) == 0)
            {
                message = static_cast<Glacier::ZMSGID>(s_msgOpenElevatorDoor);
            }
            else
            {
                char messageName[100];
                std::snprintf(messageName, sizeof(messageName),
                    "ElevatorPanelActivate%03d", activationIndex++);
                message = Glacier::g_pEngineData->RegisterZMsg(messageName, 0, __FILE__, __LINE__);
            }

            pEntry[2] = message;
            if (!IsActionExist(message, pActionName))
            {
                Glacier::ZAction::AddAction(
                    m_pBaseGeom,
                    pActionName,
                    pActionName,
                    Glacier::AT_ELEVATORBUTTON,
                    message,
                    m_pBaseGeom->GetRef(),
                    priority,
                    50);
            }
        }
    }

    bool CElevatorPanel::IsActionExist(
        Glacier::ZMSGID message,
        const char* pActionName) const
    {
        return FindPanelAction(m_pBaseGeom, message, pActionName) != 0;
    }

    int CElevatorPanel::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        if (command == static_cast<Glacier::ZMSGID>(s_msgGetActionForFloor))
        {
            if (!data)
                return 0;

            auto* pRequest = static_cast<Glacier::ZREF*>(data);
            pRequest[1] = 0;

            const Glacier::ZMSGID getName =
                Glacier::g_pEngineData->RegisterZMsg("GetName", 0, __FILE__, __LINE__);
            const char* pActionName = nullptr;
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(pRequest[0], getName, &pActionName);
            pRequest[1] = FindPanelAction(m_pBaseGeom, 0, pActionName);
            return 0;
        }

        Glacier::RefRun run;
        m_Targets.RunInitNxtRef(&run);
        for (uint32_t* pEntry = m_Targets.RunNxtRefPtr(&run);
             run;
             pEntry = m_Targets.RunNxtRefPtr(&run))
        {
            if (command != static_cast<Glacier::ZMSGID>(pEntry[2]))
                continue;

            Glacier::ZGEOM* pElevator = Glacier::ZGEOM::RefToPtr(m_rElevatorHouse);
            ZASSERT(pElevator);
            if (!pElevator)
                return 0;

            Glacier::ZGEOM* pTarget = nullptr;
            if (command == static_cast<Glacier::ZMSGID>(s_msgOpenElevatorDoor))
            {
                float deltaY = 0.0f;
                const Glacier::ZMSGID requestDeltaY =
                    Glacier::g_pEngineData->RegisterZMsg("RequestDeltaY", 0, __FILE__, __LINE__);
                pElevator->SendCommand(requestDeltaY, &deltaY, nullptr);
                if (std::fabs(deltaY) > 0.0f)
                    return 0;

                sFloorDefRequest floorRequest{};
                pElevator->GetRootPoint(floorRequest.vPos);
                const Glacier::ZMSGID requestFloorDef =
                    Glacier::g_pEngineData->RegisterZMsg("RequestFloorDef", 0, __FILE__, __LINE__);
                pElevator->SendCommand(requestFloorDef, &floorRequest, nullptr);
                pTarget = Glacier::ZGEOM::RefToPtr(floorRequest.rTarget);
            }
            else
            {
                pTarget = Glacier::ZGEOM::RefToPtr(pEntry[1]);
            }

            if (pTarget)
            {
                pElevator->SendCommand(
                    m_dwCallMsg.m_Value,
                    reinterpret_cast<void*>(pTarget->GetRef()),
                    nullptr);
                PlayPanelSound(m_pBaseGeom, m_rSound);
            }
            return 0;
        }
        return 0;
    }

    DEFINE_ROUT_CLASS_NAMED(CElevatorPanel, ZGEOM, ElevatorPanel, 32, 0,
        0x00808900, ElevatorPanelProperties::Sound, Glacier::ZEventBase, nullptr);

    STATIC_CLASS_VAR_IMPL(CElevatorPanel, Glacier::ZMessageResolver, s_msgOpenElevatorDoor,
        0x009AEA20, {"OPENELEVATORDOOR"});
    STATIC_CLASS_VAR_IMPL(CElevatorPanel, Glacier::ZMessageResolver, s_msgRegisterPanel,
        0x009AEA2C, {"REGISTERPANEL"});
    STATIC_CLASS_VAR_IMPL(CElevatorPanel, Glacier::ZMessageResolver, s_msgGetActionForFloor,
        0x009AEA38, {"GETACTIONFORFLOOR"});
}
