#pragma once

#include <BloodMoney/Game/Actions/ZHitmanAction.h>

namespace Hitman
{
    class ZHM3ItemContainer;
    class ZHM3ItemWeapon;

    class ZHitmanActionPackUnpackSuitcase : public ZHitmanAction
    {
    public:
        static constexpr uint32_t ActionId = 0x1000001Au;
        explicit ZHitmanActionPackUnpackSuitcase(uint32_t actionId = ActionId);
        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;

        void FindCameras();
        void PositionSuitcase();
        void ActivateScene();
        void ReleaseRifle();
        void ReleaseSuitcase();
        bool PackStep(int step);
        bool UnpackStep(int step);

        ZHitman3* m_pPackHitman;                         // 0x10
        ZHM3ItemContainer* m_pSuitcase;                 // 0x14
        ZHM3ItemWeapon* m_pRifle;                       // 0x18
        Glacier::Animation::Header* m_pAnimation;       // 0x1C
        bool m_bPack;                                  // 0x20
        RE_ADD_PADDING(3);
        Glacier::Animation::ActiveAnimation* m_pActionAnim; // 0x24
        int32_t m_iStep;                                // 0x28
        bool m_bRunning;                               // 0x2C
        RE_ADD_PADDING(3);
        Glacier::ZGROUP* m_pScene;                      // 0x30
        Glacier::ZGEOM* m_pCamera1;                     // 0x34
        Glacier::ZGEOM* m_pCamera2;                     // 0x38
        Glacier::ZGEOM* m_pCamera3;                     // 0x3C
        Glacier::ZGEOM* m_pTarget1;                     // 0x40
        Glacier::ZGEOM* m_pTarget2;                     // 0x44
        Glacier::ZGEOM* m_pTarget3;                     // 0x48
    };
    RE_VERIFY_SIZE(ZHitmanActionPackUnpackSuitcase, 0x4C);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pPackHitman, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pSuitcase, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pRifle, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pAnimation, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_bPack, 0x20);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pActionAnim, 0x24);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_iStep, 0x28);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_bRunning, 0x2C);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pScene, 0x30);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pCamera1, 0x34);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pCamera2, 0x38);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pCamera3, 0x3C);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pTarget1, 0x40);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pTarget2, 0x44);
    RE_VERIFY_OFFSET(ZHitmanActionPackUnpackSuitcase, m_pTarget3, 0x48);
}
