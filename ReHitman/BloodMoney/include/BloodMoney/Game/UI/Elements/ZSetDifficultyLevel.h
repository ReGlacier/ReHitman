#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>
#include <Glacier/ZSTL/zstring.h>

namespace Hitman
{
    class ZSetDifficultyLevel : public Glacier::ZOpenWindow
    {
    public:
        ZSetDifficultyLevel();

        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;
        void Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI) override;
        const char* GetWindow() override;

        int32_t m_iDifficultyLevel; // +0xB8
        Glacier::zstring m_sDifficultyInfoWindow; // +0xBC
    };

    RE_VERIFY_SIZE(ZSetDifficultyLevel, 0xC8);
    RE_VERIFY_OFFSET(ZSetDifficultyLevel, m_iDifficultyLevel, 0xB8);
    RE_VERIFY_OFFSET(ZSetDifficultyLevel, m_sDifficultyInfoWindow, 0xBC);
}
