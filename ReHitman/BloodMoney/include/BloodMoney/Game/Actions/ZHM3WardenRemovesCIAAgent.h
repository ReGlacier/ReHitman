#pragma once

#include <Glacier/IK/ZLnkAction.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier::PF4 { struct ZDynamicObstacle; }

namespace Hitman
{
    class ZHM3Actor;

    class ZHM3WardenRemovesCIAAgent : public Glacier::ZLnkAction
    {
    public:
        explicit ZHM3WardenRemovesCIAAgent(ZHM3Actor* pCIAActor);

        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;

        ZHM3Actor* m_pWarden;
        ZHM3Actor* m_pCIAActor;
        Glacier::ZGEOM* m_pBed;
        Glacier::ZGEOM* m_pCellDoor;
        Glacier::ZGEOM* m_pElevatorDoor;
        Glacier::ZGEOM* m_pEvCamPos1;
        Glacier::ZGEOM* m_pEvCamPos2;
        int32_t m_nEvCamId;
        Glacier::PF4::ZDynamicObstacle* m_pBedObstacle;
        Glacier::Animation::Header* m_pRemoveAgent1;
        Glacier::Animation::Header* m_pRemoveAgent2;
        Glacier::Animation::Header* m_pCIAAnim1;
        Glacier::Animation::Header* m_pCIAAnim2;
        Glacier::ZVector3 m_vPosWarden1;
        Glacier::ZVector3 m_vPosWarden2;
        Glacier::ZVector3 m_vPosCIA1;
        Glacier::ZVector3 m_vPosCIA2;
        int32_t m_nCounter;
    };

    RE_VERIFY_SIZE(ZHM3WardenRemovesCIAAgent, 0x70);
    RE_VERIFY_OFFSET(ZHM3WardenRemovesCIAAgent, m_pWarden, 0x08);
    RE_VERIFY_OFFSET(ZHM3WardenRemovesCIAAgent, m_pBedObstacle, 0x28);
    RE_VERIFY_OFFSET(ZHM3WardenRemovesCIAAgent, m_pRemoveAgent1, 0x2C);
    RE_VERIFY_OFFSET(ZHM3WardenRemovesCIAAgent, m_nCounter, 0x6C);
}
