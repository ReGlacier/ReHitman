#pragma once

#include <Glacier/IK/ZLnkAction.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3Actor;

    class ZHM3ActorBite : public Glacier::ZLnkAction
    {
    public:
        explicit ZHM3ActorBite(ZHM3Actor* pActor);
        ZHM3ActorBite(ZHM3Actor* pActor, Glacier::Animation::Header* pAnimBite, float fDamage,
            float fCallbackFrame, const Glacier::ZVector3& vPos, const Glacier::ZMat3x3& mMat);

        bool Execute() override;
        bool CallBack() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;

        Glacier::ZLNKWHANDS* m_pActor;
        Glacier::Animation::Header* m_pAnimBite;
        float m_fDamage;
        float m_fCallbackFrame;
        Glacier::ZVector3 m_vPos;
        Glacier::ZMat3x3 m_mMat;
    };

    RE_VERIFY_SIZE(ZHM3ActorBite, 0x48);
    RE_VERIFY_OFFSET(ZHM3ActorBite, m_pActor, 0x08);
    RE_VERIFY_OFFSET(ZHM3ActorBite, m_vPos, 0x18);
    RE_VERIFY_OFFSET(ZHM3ActorBite, m_mMat, 0x24);
}
