#pragma once

#include <BloodMoney/Game/UI/Elements/ZHM3GuiElementContainingTextSlider.h>
#include <Glacier/ZSTL/zstring.h>

namespace Hitman
{
    class ZHM3BriefingDetail : public ZHM3GuiElementContainingTextSlider
    {
    public:
        ZHM3BriefingDetail();
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent) override;
        void ReleaseResources(Glacier::ZResourceManager* resources) override;

        static Glacier::zstring GetObjectiveAttribute(const char* objective, const char* attribute);

        Glacier::ZWINGROUP* m_pWhoOrWhat; // +0x70
        Glacier::ZWINGROUP* m_pPicture; // +0x74
        Glacier::ZWINGROUP* m_pAttributes; // +0x78
    };
    RE_VERIFY_SIZE(ZHM3BriefingDetail, 0x7C);
    RE_VERIFY_OFFSET(ZHM3BriefingDetail, m_pWhoOrWhat, 0x70);
    RE_VERIFY_OFFSET(ZHM3BriefingDetail, m_pPicture, 0x74);
    RE_VERIFY_OFFSET(ZHM3BriefingDetail, m_pAttributes, 0x78);
}
