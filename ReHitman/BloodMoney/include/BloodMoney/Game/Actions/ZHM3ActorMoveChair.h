#pragma once

#include <Glacier/IK/ZLnkAction.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3Actor;

    class ZHM3ActorMoveChair : public Glacier::ZLnkAction
    {
    public:
        explicit ZHM3ActorMoveChair(ZHM3Actor* pActor);

        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;

        ZHM3Actor* m_pActor;
        Glacier::Animation::Header* m_pAnim;
        Glacier::ZGEOM* m_pChair;
        bool m_bReset;
        RE_ADD_PADDING(3);
        Glacier::ZVector3 m_vChairResetPos;
        Glacier::ZVector3 m_vPosOffset;
    };

    RE_VERIFY_SIZE(ZHM3ActorMoveChair, 0x30);
    RE_VERIFY_OFFSET(ZHM3ActorMoveChair, m_pActor, 0x08);
    RE_VERIFY_OFFSET(ZHM3ActorMoveChair, m_vChairResetPos, 0x18);
    RE_VERIFY_OFFSET(ZHM3ActorMoveChair, m_vPosOffset, 0x24);
}
