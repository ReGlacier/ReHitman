#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3InfoList : public Glacier::ZOpenWindow
    {
    public:
        ZHM3InfoList();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;
        void SetText() override;

        Glacier::ZWINGROUP* m_apInfoText[20]; // +0xB8
        Glacier::ZResourceManager* m_pResourceManager; // +0x108, unused by PC methods
        Glacier::ZVector2 m_v2DefaultPos; // +0x10C, unused by PC methods
        bool m_bShortList; // +0x114
    };
    RE_VERIFY_SIZE(ZHM3InfoList, 0x118);
    RE_VERIFY_OFFSET(ZHM3InfoList, m_apInfoText, 0xB8);
    RE_VERIFY_OFFSET(ZHM3InfoList, m_pResourceManager, 0x108);
    RE_VERIFY_OFFSET(ZHM3InfoList, m_v2DefaultPos, 0x10C);
    RE_VERIFY_OFFSET(ZHM3InfoList, m_bShortList, 0x114);
}
