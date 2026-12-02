#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3Objectives : public Glacier::ZOpenWindow
    {
    public:
        ZHM3Objectives();
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;

        Glacier::ZWINGROUP* m_pObjectives[6]; // +0xB8
        Glacier::ZWINGROUP* m_pStatus[6]; // +0xD0
        Glacier::ZWINGROUP* m_pArrows[6]; // +0xE8
        Glacier::ZWINGROUP* m_pParent; // +0x100
        Glacier::ZResourceManager* m_pResources; // +0x104
        Glacier::ZVector2 m_vPosition; // +0x108
    };
    RE_VERIFY_SIZE(ZHM3Objectives, 0x110);
    RE_VERIFY_OFFSET(ZHM3Objectives, m_pObjectives, 0xB8);
    RE_VERIFY_OFFSET(ZHM3Objectives, m_pStatus, 0xD0);
    RE_VERIFY_OFFSET(ZHM3Objectives, m_pArrows, 0xE8);
    RE_VERIFY_OFFSET(ZHM3Objectives, m_pParent, 0x100);
    RE_VERIFY_OFFSET(ZHM3Objectives, m_pResources, 0x104);
    RE_VERIFY_OFFSET(ZHM3Objectives, m_vPosition, 0x108);
}
