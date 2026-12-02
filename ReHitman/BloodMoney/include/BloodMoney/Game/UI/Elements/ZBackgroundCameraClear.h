#pragma once

#include <Glacier/GUI/XMLInterface/Elements/IGUIElement.h>

namespace Hitman
{
    class ZBackgroundCameraClear : public Glacier::IGUIElement
    {
    public:
        ZBackgroundCameraClear();

        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;
        bool Use() override;
        Glacier::ZGUIElementLink Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager,
            Glacier::ZWINGROUP* pGroup) override;
        void ReleaseResources(Glacier::ZResourceManager* pResourceManager) override;

        bool m_bUseAlways; // +0x68
        bool m_bClear; // +0x69
        bool m_bRestore; // +0x6A
        bool m_bPreviousClear; // +0x6B
    };

    RE_VERIFY_SIZE(ZBackgroundCameraClear, 0x6C);
    RE_VERIFY_OFFSET(ZBackgroundCameraClear, m_bUseAlways, 0x68);
    RE_VERIFY_OFFSET(ZBackgroundCameraClear, m_bClear, 0x69);
    RE_VERIFY_OFFSET(ZBackgroundCameraClear, m_bRestore, 0x6A);
    RE_VERIFY_OFFSET(ZBackgroundCameraClear, m_bPreviousClear, 0x6B);
}
