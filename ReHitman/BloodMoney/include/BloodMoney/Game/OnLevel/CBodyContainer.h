#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Animation/ZRunMatPosAnim.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Runtime/Macro.h>


namespace Hitman
{
    enum eBCState
    {
        STATE_OPEN = 0,
        STATE_CLOSE = 1,
        STATE_OPENING = 2,
        STATE_CLOSING = 3,
    };

    enum eBCType
    {
        BC_CRATE = 0,
        BC_DUMPSTER = 1,
        BC_GARBAGETRUCK = 2,
    };

    // used in "ContainerState" ZMSG (via SendCommand("ContainerState", &state))
    struct sBodyContainerState
    {
        int      m_iNumBodies;
        eBCState m_eState;
    };

    class CBodyContainer : public Glacier::CBaseEvent<Glacier::ZGROUP>
    {
    public:
        DECLARE_ROUT_CLASS(CBodyContainer, ZGEOM, BodyContainer, 32, 0);

        CBodyContainer();
        ~CBodyContainer() override = default;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;
        void PostInit2() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;
        void EditorCommand(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        bool Open();                         // PC 0x5C7630
        bool Close();                        // PC 0x5C7690
        void SetInitialDoorPosition();       // PC 0x5C7300
        Glacier::SREF PlaySound(Glacier::ZAUDIOREF sound); // PC 0x5C7380

        // data
        Glacier::ZGEOM* m_pDoor;
        Glacier::ZGEOM* m_pOperatePoint;
        eBCState m_eState;
        eBCType m_eType;
        Glacier::ZAction* m_pAction;
        Glacier::ZREF m_rContainedBody;
        Glacier::ZAUDIOREF m_sndOpen;
        Glacier::ZAUDIOREF m_sndOpened;
        Glacier::ZAUDIOREF m_sndClose;
        Glacier::ZAUDIOREF m_sndClosed;
        Glacier::ZREF m_rDoor;
        Glacier::ZREF m_rOperatePoint;
        float m_fAnimTime;
        eBCState m_eInitialState;
        bool m_bRemoveBodies;
        Glacier::ZRunMatPosAnim m_Animation;
        Glacier::ZGEOM* m_pEndPosGeom;
        Glacier::ZMat3x3 m_mActorEndMat;
        Glacier::ZVector3 m_vActorEndPos;
        float m_fOpenTime;
    }; // Size 0xC0
    RE_VERIFY_SIZE(CBodyContainer, 0xC0);
    RE_VERIFY_OFFSET(CBodyContainer, m_pDoor, 0x30);
    RE_VERIFY_OFFSET(CBodyContainer, m_pOperatePoint, 0x34);
    RE_VERIFY_OFFSET(CBodyContainer, m_eState, 0x38);
    RE_VERIFY_OFFSET(CBodyContainer, m_eType, 0x3C);
    RE_VERIFY_OFFSET(CBodyContainer, m_pAction, 0x40);
    RE_VERIFY_OFFSET(CBodyContainer, m_rContainedBody, 0x44);
    RE_VERIFY_OFFSET(CBodyContainer, m_sndOpen, 0x48);
    RE_VERIFY_OFFSET(CBodyContainer, m_sndOpened, 0x4C);
    RE_VERIFY_OFFSET(CBodyContainer, m_sndClose, 0x50);
    RE_VERIFY_OFFSET(CBodyContainer, m_sndClosed, 0x54);
    RE_VERIFY_OFFSET(CBodyContainer, m_rDoor, 0x58);
    RE_VERIFY_OFFSET(CBodyContainer, m_rOperatePoint, 0x5C);
    RE_VERIFY_OFFSET(CBodyContainer, m_fAnimTime, 0x60);
    RE_VERIFY_OFFSET(CBodyContainer, m_eInitialState, 0x64);
    RE_VERIFY_OFFSET(CBodyContainer, m_bRemoveBodies, 0x68);
    RE_VERIFY_OFFSET(CBodyContainer, m_Animation, 0x6C);
    RE_VERIFY_OFFSET(CBodyContainer, m_pEndPosGeom, 0x88);
    RE_VERIFY_OFFSET(CBodyContainer, m_mActorEndMat, 0x8C);
    RE_VERIFY_OFFSET(CBodyContainer, m_vActorEndPos, 0xB0);
    RE_VERIFY_OFFSET(CBodyContainer, m_fOpenTime, 0xBC);
}
