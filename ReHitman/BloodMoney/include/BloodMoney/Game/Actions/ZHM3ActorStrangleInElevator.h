#pragma once

#include <Glacier/IK/ZLnkAction.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier { class ZItem; class ZGROUP; }
namespace Hitman
{
    class ZHM3Actor;

    class ZHM3ActorStrangleInElevator : public Glacier::ZLnkAction
    {
    public:
        explicit ZHM3ActorStrangleInElevator(ZHM3Actor* pActor);

        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        bool SupportsLoadSave() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;

        ZHM3Actor* m_pActor;
        Glacier::Animation::Header* m_pHeadAnim;
        Glacier::Animation::Header* m_pFeetAnim;
        int32_t m_nCounter;
        float m_fTimer;
        Glacier::ZVector3 m_vFrom;
        Glacier::ZVector3 m_vTo;
        Glacier::ZVector3 m_vLHItemPos;
        Glacier::ZVector3 m_vRHItemPos;
        Glacier::ZMat3x3 m_mLHItemMat;
        Glacier::ZMat3x3 m_mRHItemMat;
        Glacier::ZItem* m_pLHItem;
        Glacier::ZItem* m_pRHItem;
        Glacier::ZGROUP* m_pGroup;
        bool m_bItemsDropped;
        RE_ADD_PADDING(3);
        Glacier::ZGEOM* m_pHatch;
    };

    RE_VERIFY_SIZE(ZHM3ActorStrangleInElevator, 0xA8);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_pActor, 0x08);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_mLHItemMat, 0x4C);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_pHatch, 0xA4);
}
