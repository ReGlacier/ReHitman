#pragma once

#include <Glacier/IK/ZLnkAction.h>

namespace Hitman
{
    class ZHM3Actor;

    class ZHM3ActorPunch : public Glacier::ZLnkAction
    {
    public:
        explicit ZHM3ActorPunch(ZHM3Actor* pActor);
        ZHM3ActorPunch(ZHM3Actor* pActor, bool bIsRight, Glacier::Animation::Header* pAnimPunch, int32_t iCallBackFrame);

        bool Execute() override;
        bool CallBack() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;

        virtual int BiteAttack(Glacier::ZGEOM* pTarget, int value);

        Glacier::Animation::Header* m_pAnimPunch;
        ZHM3Actor* m_pActor;
        bool m_bIsRight;
        RE_ADD_PADDING(3);
        int32_t m_iCallBackFrame;
    };

    RE_VERIFY_SIZE(ZHM3ActorPunch, 0x18);
    RE_VERIFY_OFFSET(ZHM3ActorPunch, m_pAnimPunch, 0x08);
    RE_VERIFY_OFFSET(ZHM3ActorPunch, m_pActor, 0x0C);
    RE_VERIFY_OFFSET(ZHM3ActorPunch, m_bIsRight, 0x10);
    RE_VERIFY_OFFSET(ZHM3ActorPunch, m_iCallBackFrame, 0x14);
}
