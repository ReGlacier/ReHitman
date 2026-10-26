#pragma once

#include <BloodMoney/Game/Elevator/CRequestElevatorManager.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZREF.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZSTL/ZStackArray.h>

namespace Glacier
{
    class ZAction;
    class ZGEOM;
    class ZELEVATORBOUND;
}

namespace Hitman
{
    enum EElevatorType : int32_t
    {
        E_NORMAL = 0,
        E_FOODELEVATOR = 1,
    };

    enum EELEVATORSTATE : int32_t
    {
        ES_STOPPED = 0,
        ES_MOVING_UP = 1,
        ES_MOVING_DOWN = 2,
        ES_WAITING = 3,
        ES_PAUSED = 4,
        ES_ARRIVED = 5,
        ES_NOTINIT = 6,
        ES_INITFOOD = 7,
    };

    struct sElevCell : Glacier::ZStructureBase
    {
        STATIC_CLASS_VAR(sElevCell, Glacier::RTP::ZPropertyInfo, Info);
        STATIC_CLASS_VAR(sElevCell, const char*, FactoryName);

        sElevCell();

        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const;
        bool IsPointInside(const float* pPoint) const;
        bool operator==(const sElevCell& other) const;

        Glacier::ZVector3 vCenter;
        bool bReserved;
        bool bOccupied;
        RE_ADD_PADDING(2);
    };
    RE_VERIFY_SIZE(sElevCell, 0x10);

    struct sElevatorInfo
    {
        EELEVATORSTATE eState;
        bool bDoorsClosed;
        RE_ADD_PADDING(3);
        Glacier::REFTAB* pDoors;
        EElevatorType eType;
    };

    struct sFloorDefRequest
    {
        Glacier::ZVector3 vPos;
        Glacier::ZREF rTarget;
    };
    RE_VERIFY_SIZE(sFloorDefRequest, 0x10);

    struct sElevCellRequest
    {
        Glacier::ZVector3 vPos;
        int32_t nCellIdx;
    };
    RE_VERIFY_SIZE(sElevCellRequest, 0x10);

    class CElevatorHouse : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(CElevatorHouse);

        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgAddObserver);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgRemoveObserver);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgElevatorLocation);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgElevatorMoving);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgCanMove);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgRegisterElevator);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgActive);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgRequestElevatorInfo);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgElevatorStarted);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgElevatorStoped);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgRequestFloorDef);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgActorRequestElevator);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgRequestDeltaY);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgSetIgnoreBlockingProperty);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetHatchCameraGeom);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetBodyPosGeom);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgPauseElevator);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgUnpauseElevator);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetHatchGeom);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgRegisterPanel);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetActionForFloor);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgReqCell);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgUnReserveCell);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetPivotDelta);
        STATIC_CLASS_VAR(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetElevBound);

        CElevatorHouse();
        ~CElevatorHouse() override = default;

        static const Glacier::RTP::ZPropertyInfo& Properties();
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        Glacier::ZEventBase::EEventPriority GetEventPriority() override;
        void Init() override;
        void Init2() override;
        void PostInit2() override;
        void FrameUpdate() override;
        int32_t Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;


        void InitShaftController();
        bool ActorsEnteringExitingElevator();

    private:
        void NotifyObservers(Glacier::ZMSGID message);
        void NotifyButtons(Glacier::ZMSGID message);
        void OnReqMoveTo(Glacier::ZGEOM* pTarget);
        void OnReqStop(void* pData);
        void CloseDoors();
        void OpenDoors();
        bool DoorsOpen();
        bool DoorsClosed();
        Glacier::ZREF ReqFloorDefFromPos(float* pPos);
        Glacier::SREF AddSound(uint32_t sound);
        void ElevatorStoppedAtFloor(uint32_t rFloor);
        void SetDoorsIgnoreBlockingObject();
        void CreateLinkDoors();
        Glacier::ZREF LookForNamedGeom(const char* pName);
        void ClearDoorWay();
        void CreateClimbHatchAction();
        void InitCells();
        sElevCell* GetFreeCell(int& index);
        void ResetCellsOccupiedFlag();
        void StartSparks();
        void StopSparks();
        void InitElevatorBound();
        void InitPivotDelta();

    public:
        float m_fSpeed;                              // +0x030
        int32_t m_iShortDistance;                    // +0x034
        Glacier::REFTAB m_Doors;                     // +0x038
        Glacier::REFTAB m_Buttons;                   // +0x054
        Glacier::ZMsg m_dwMoveToMsg;                 // +0x070
        Glacier::ZMsg m_dwStopMsg;                   // +0x072
        Glacier::ZAUDIOREF m_iStartSound;             // +0x074
        Glacier::ZAUDIOREF m_iMovingSound;            // +0x078
        Glacier::ZAUDIOREF m_iStopSound;              // +0x07C
        Glacier::ZREF m_rSoundEmitter;                // +0x080
        EElevatorType m_eElevatorType;                // +0x084
        float m_fWaitTime;                            // +0x088
        Glacier::SREF m_rMovingSound;                 // +0x08C
        Glacier::REFTAB m_rtObservers;                // +0x090
        Glacier::ZREF m_rPanel;                       // +0x0AC
        Glacier::ZREF m_rHiddenPanelAction;           // +0x0B0
        Glacier::ZREF m_rMoveToLocation;              // +0x0B4
        Glacier::ZVector3 m_vDestination;             // +0x0B8
        Glacier::ZAction* m_pAction;                  // +0x0C4
        CRequestElevatorManager m_ReqManager;         // +0x0C8
        sRequest m_CurrentRequest;                    // +0x338
        Glacier::TIMETYPE m_tWaitStart;               // +0x344
        Glacier::ZStackArray<64, sElevCell> m_sCells; // +0x348
        int32_t m_nHatchCellIdx;                      // +0x74C
        float m_fPivotDelta;                         // +0x750
        bool m_bMovementStarted;                     // +0x754
        RE_ADD_PADDING(3);
        Glacier::ZELEVATORBOUND* m_pElevatorBound;    // +0x758
        Glacier::ZREF rActorRequester;                // +0x75C
        Glacier::ZREF rRequestedFloor;                // +0x760
        float m_fDeltaY;                              // +0x764
        Glacier::ZREF m_rMainDoor;                    // +0x768
        EELEVATORSTATE m_eState;                      // +0x76C
        EELEVATORSTATE m_eTmpState;                   // +0x770
        bool m_bActive;                               // +0x774
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(CElevatorHouse, 0x778);
    RE_VERIFY_OFFSET(CElevatorHouse, m_fSpeed, 0x030);
    RE_VERIFY_OFFSET(CElevatorHouse, m_ReqManager, 0x0C8);
    RE_VERIFY_OFFSET(CElevatorHouse, m_CurrentRequest, 0x338);
    RE_VERIFY_OFFSET(CElevatorHouse, m_sCells, 0x348);
    RE_VERIFY_OFFSET(CElevatorHouse, m_nHatchCellIdx, 0x74C);
    RE_VERIFY_OFFSET(CElevatorHouse, m_fPivotDelta, 0x750);
    RE_VERIFY_OFFSET(CElevatorHouse, m_bMovementStarted, 0x754);
    RE_VERIFY_OFFSET(CElevatorHouse, m_pElevatorBound, 0x758);
    RE_VERIFY_OFFSET(CElevatorHouse, rActorRequester, 0x75C);
    RE_VERIFY_OFFSET(CElevatorHouse, rRequestedFloor, 0x760);
    RE_VERIFY_OFFSET(CElevatorHouse, m_fDeltaY, 0x764);
    RE_VERIFY_OFFSET(CElevatorHouse, m_rMainDoor, 0x768);
    RE_VERIFY_OFFSET(CElevatorHouse, m_eState, 0x76C);
    RE_VERIFY_OFFSET(CElevatorHouse, m_eTmpState, 0x770);
    RE_VERIFY_OFFSET(CElevatorHouse, m_bActive, 0x774);
}
