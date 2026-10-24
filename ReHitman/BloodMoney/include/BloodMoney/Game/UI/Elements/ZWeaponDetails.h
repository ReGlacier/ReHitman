#pragma once

#include <Glacier/Action/ActionInterface.h>
#include <Glacier/GUI/XMLInterface/Elements/IGUIElement.h>
#include <BloodMoney/Game/Items/EHM3ItemType.h>
#include <BloodMoney/Game/Items/EUpgradeType.h>

namespace Glacier { struct ZMenu3DCam; class ZGROUP; class ZItem; class ZItemTemplate; }
namespace Hitman
{
    class ZHM3MenuElements;

    class ZWeaponDetails : public Glacier::IGUIElement
    {
    public:
        ZWeaponDetails();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Update(bool active) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;

        Glacier::ZMenu3DCam* m_pCamera; // +0x68
        Glacier::ZGROUP* m_pModelParent; // +0x6C
        ZHM3MenuElements* m_pMenuElements; // +0x70
        Glacier::ZItem* m_pItem; // +0x74
        float m_afViewportSize[2]; // +0x78
        bool m_bShowViewSpace; // +0x80
        float m_fRotationY; // +0x84
        float m_fRotationX; // +0x88
        float m_fMaxZoomZ; // +0x8C
        Glacier::ZVector3 m_vHalfSize; // +0x90
        Glacier::ZVector3 m_vRotatedHalfSize; // +0x9C
        Glacier::Action::ZHandle m_Pan; // +0xA8
        Glacier::Action::ZHandle m_Rotate; // +0xB4
        Glacier::Action::ZHandle m_PanX; // +0xC0
        Glacier::Action::ZHandle m_PanY; // +0xCC
        Glacier::Action::ZHandle m_RotateX; // +0xD8
        Glacier::Action::ZHandle m_RotateY; // +0xE4
        Glacier::Action::ZHandle m_ZoomIn; // +0xF0
        Glacier::Action::ZHandle m_ZoomOut; // +0xFC
        float m_fIdleTime; // +0x108
        float m_fIdleThreshold; // +0x10C

    private:
        void ResetView();
        void LimitNearPlane(Glacier::ZVector3& position, const Glacier::ZMat3x3& transform);
        void ApplySelectedUpgrades(EHM3ItemType type, EUpgradeType upgrade);
        static Glacier::ZItemTemplate* FindTemplate(EHM3ItemType type);
    };
    RE_VERIFY_SIZE(ZWeaponDetails, 0x110);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_pCamera, 0x68);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_pModelParent, 0x6C);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_pMenuElements, 0x70);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_pItem, 0x74);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_afViewportSize, 0x78);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_bShowViewSpace, 0x80);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_fRotationY, 0x84);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_fMaxZoomZ, 0x8C);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_vHalfSize, 0x90);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_vRotatedHalfSize, 0x9C);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_Pan, 0xA8);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_ZoomOut, 0xFC);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_fIdleTime, 0x108);
    RE_VERIFY_OFFSET(ZWeaponDetails, m_fIdleThreshold, 0x10C);
}
