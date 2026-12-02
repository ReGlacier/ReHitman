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

        void CalculateHeadCamera(Glacier::ZVector3& position, Glacier::ZVector3& focus); // PC 0x640A80
        void CalculateFeetCamera(Glacier::ZVector3& position, Glacier::ZVector3& focus); // PC 0x640AE0
        void GetElevatorCamera(Glacier::ZVector3& position, Glacier::ZVector3& focus);   // PC 0x640CD0
        bool StoreSmallItem(Glacier::ZItem* item, bool rightHand);                    // PC 0x6425A0
        void DropHeldItem(Glacier::ZItem* item, bool rightHand);                     // PC 0x642270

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
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_pHeadAnim, 0x0C);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_pFeetAnim, 0x10);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_nCounter, 0x14);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_fTimer, 0x18);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_vFrom, 0x1C);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_vTo, 0x28);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_vLHItemPos, 0x34);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_vRHItemPos, 0x40);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_mLHItemMat, 0x4C);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_mRHItemMat, 0x70);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_pLHItem, 0x94);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_pRHItem, 0x98);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_pGroup, 0x9C);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_bItemsDropped, 0xA0);
    RE_VERIFY_OFFSET(ZHM3ActorStrangleInElevator, m_pHatch, 0xA4);
}
