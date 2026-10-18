#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>

namespace Hitman
{
    class ZHM3ObjectivesBrief : public Glacier::ZOpenWindow
    {
    public:
        ZHM3ObjectivesBrief();
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;

        Glacier::ZWINGROUP* m_pObjectives[6]; // +0xB8
        Glacier::ZWINGROUP* m_pParent; // +0xD0
        Glacier::ZResourceManager* m_pResources; // +0xD4
        RE_ADD_PADDING(8);
    };
    RE_VERIFY_SIZE(ZHM3ObjectivesBrief, 0xE0);
    RE_VERIFY_OFFSET(ZHM3ObjectivesBrief, m_pObjectives, 0xB8);
    RE_VERIFY_OFFSET(ZHM3ObjectivesBrief, m_pParent, 0xD0);
    RE_VERIFY_OFFSET(ZHM3ObjectivesBrief, m_pResources, 0xD4);
}
