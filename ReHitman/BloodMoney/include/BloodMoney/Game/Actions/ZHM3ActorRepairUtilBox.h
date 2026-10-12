#pragma once

#include <Glacier/Animation/ZRunMatPosAnim.h>
#include <Glacier/IK/ZLnkAction.h>

namespace Hitman
{
    class ZHM3Actor;

    class ZHM3ActorRepairUtilBox : public Glacier::ZLnkAction
    {
    public:
        explicit ZHM3ActorRepairUtilBox(ZHM3Actor* pActor);

        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;

        ZHM3Actor* m_pActor;
        Glacier::Animation::Header* m_pAnim;
        Glacier::ZGEOM* m_pUtilBox;
        Glacier::Animation::ActiveAnimation* m_pActiveAnim;
        Glacier::ZRunMatPosAnim m_RunMatPosAnim;
        Glacier::ZGEOM* m_pUtilBoxLid;
        bool m_bAntennaBox;
        RE_ADD_PADDING(3);
        int32_t m_nCounter;
        float m_fAnimTime;
        float m_fOpenLidTime;
        float m_fCloseLidTime;
        bool m_bLidOpen;
        bool m_bEffectShot;
        RE_ADD_PADDING(2);
        int32_t m_AnimId;
    };

    RE_VERIFY_SIZE(ZHM3ActorRepairUtilBox, 0x54);
    RE_VERIFY_OFFSET(ZHM3ActorRepairUtilBox, m_RunMatPosAnim, 0x18);
    RE_VERIFY_OFFSET(ZHM3ActorRepairUtilBox, m_pUtilBoxLid, 0x34);
    RE_VERIFY_OFFSET(ZHM3ActorRepairUtilBox, m_AnimId, 0x50);
}
