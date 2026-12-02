#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZSTL/TIMETYPE.h>

namespace Hitman
{
    class ZHM3LevelControlM13;

    class ZPodiumController
    {
    public:
        ZPodiumController();
        void Init(ZHM3LevelControlM13* pLevelControl, Glacier::ZREF rPodium, Glacier::ZREF rTrapDoor);
        void PodiumIntoOven(float fStart, float fEnd);
        void FrameUpdate();
        void LoadSave(Glacier::ISerializerStream& stream);

        Glacier::ZGEOM* m_pPodium;
        ZHM3LevelControlM13* m_pLevelControl;
        bool m_bMoving;
        bool m_bHitmanOnTable;
        RE_ADD_PADDING(2);
        Glacier::TIMETYPE m_fMoveEndTime;
        Glacier::ZGROUP* m_pTrapDoor;
        bool m_bTrapDoorClosed;
        RE_ADD_PADDING(3);
        Glacier::ZVector3 m_vCameraTargetPos;
        Glacier::ZVector3 m_vCameraFocusPos;
    };
    RE_VERIFY_SIZE(ZPodiumController, 0x30); // Verified
    RE_VERIFY_OFFSET(ZPodiumController, m_pPodium, 0x00);
    RE_VERIFY_OFFSET(ZPodiumController, m_pLevelControl, 0x04);
    RE_VERIFY_OFFSET(ZPodiumController, m_bMoving, 0x08);
    RE_VERIFY_OFFSET(ZPodiumController, m_bHitmanOnTable, 0x09);
    RE_VERIFY_OFFSET(ZPodiumController, m_fMoveEndTime, 0x0C);
    RE_VERIFY_OFFSET(ZPodiumController, m_pTrapDoor, 0x10);
    RE_VERIFY_OFFSET(ZPodiumController, m_bTrapDoorClosed, 0x14);
    RE_VERIFY_OFFSET(ZPodiumController, m_vCameraTargetPos, 0x18);
    RE_VERIFY_OFFSET(ZPodiumController, m_vCameraFocusPos, 0x24);
}