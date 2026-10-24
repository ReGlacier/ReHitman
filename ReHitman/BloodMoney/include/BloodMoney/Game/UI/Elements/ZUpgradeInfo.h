#pragma once

#include <Glacier/GUI/XMLInterface/Elements/IGUIElement.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier { struct ZMenu3DCam; class ZGROUP; }
namespace Hitman
{
    class ZUpgradeSelector;

    class ZUpgradeInfo : public Glacier::IGUIElement
    {
    public:
        ZUpgradeInfo();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Update(bool active) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;
        void SetupTextGraphic();

        Glacier::ZWINGROUP* m_apText[10]; // +0x68
        int32_t m_iFocus; // +0x90
        int32_t m_iUpgradeState; // +0x94
        Glacier::ZWINGROUP* m_pSmallIcon; // +0x98
        Glacier::ZWINGROUP* m_pTierGraphic; // +0x9C
        Glacier::ZResourceManager* m_pResources; // +0xA0
        Glacier::ZWINGROUP* m_pParent; // +0xA4
        Glacier::ZColorSet* m_pHeaderColors; // +0xA8
        Glacier::ZColorSet* m_pBuyableColors; // +0xAC
        Glacier::ZColorSet* m_pNonBuyableColors; // +0xB0
        Glacier::ZColorSet* m_pTierColors; // +0xB4
        Glacier::ZMenu3DCam* m_pCamera; // +0xB8
        Glacier::ZGROUP* m_pModels; // +0xBC
        float m_fRotation; // +0xC0
        ZUpgradeSelector* m_pSelector; // +0xC4
        int32_t m_iUpgradeInfoOffset; // +0xC8
        Glacier::ZVector2 m_vViewportSize; // +0xCC
        Glacier::ZVector2 m_vViewportPos; // +0xD4
        bool m_bShowViewSpace; // +0xDC
        Glacier::ZVector3 m_vSavedCameraPosition; // +0xE0
        Glacier::ZMat3x3 m_mSavedCameraTransform; // +0xEC
    };
    RE_VERIFY_SIZE(ZUpgradeInfo, 0x110);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_apText, 0x68);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_iFocus, 0x90);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_iUpgradeState, 0x94);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_pSmallIcon, 0x98);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_pResources, 0xA0);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_pHeaderColors, 0xA8);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_pCamera, 0xB8);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_pModels, 0xBC);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_fRotation, 0xC0);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_pSelector, 0xC4);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_iUpgradeInfoOffset, 0xC8);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_vViewportSize, 0xCC);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_vViewportPos, 0xD4);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_bShowViewSpace, 0xDC);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_vSavedCameraPosition, 0xE0);
    RE_VERIFY_OFFSET(ZUpgradeInfo, m_mSavedCameraTransform, 0xEC);
}
