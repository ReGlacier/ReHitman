#include <BloodMoney/Game/UI/Elements/ZTextSliderGeneric.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Hitman
{
    void ZTextSliderGeneric::readParams(const char** params, Glacier::ZMenuElements* elements)
    {
        ZTextSlider::readParams(params, elements);
        char id[256];
        Glacier::ZGUI::ReadText(id, "ID", params);
        m_sID = Glacier::zstring(id);
        if (std::strcmp(m_sID.c_str(), "MessageFrom") == 0)
            m_sText = Glacier::zstring("");
    }

    Glacier::ZGUIElementLink ZTextSliderGeneric::Setup(float* position,
        Glacier::ZResourceManager* resources, Glacier::ZWINGROUP* parent)
    {
        auto link = ZTextSlider::Setup(position, resources, parent);
        SetText(Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
            "AllLevels/Interface/Online", "pleaseWaitDownloading"));
        return link;
    }
}
