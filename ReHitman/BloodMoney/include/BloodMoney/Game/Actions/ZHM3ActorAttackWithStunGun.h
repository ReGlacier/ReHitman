#pragma once

#include <Glacier/IK/ZLnkAction.h>

namespace Hitman
{
    class ZHM3Actor;

    class ZHM3ActorAttackWithStunGun : public Glacier::ZLnkAction
    {
    public:
        explicit ZHM3ActorAttackWithStunGun(ZHM3Actor* pActor);

        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;

        virtual int BiteAttack(Glacier::ZGEOM* pTarget, int value);

        Glacier::Animation::Header* m_pAnim;
        ZHM3Actor* m_pActor;
        bool m_bHitHitman;
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(ZHM3ActorAttackWithStunGun, 0x14);
    RE_VERIFY_OFFSET(ZHM3ActorAttackWithStunGun, m_pAnim, 0x08);
    RE_VERIFY_OFFSET(ZHM3ActorAttackWithStunGun, m_pActor, 0x0C);
    RE_VERIFY_OFFSET(ZHM3ActorAttackWithStunGun, m_bHitHitman, 0x10);
}
