#pragma once

#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/ReGlacier.h>
#include <cstdint>


namespace Glacier
{
    class IOptionsInterface;
}

namespace Hitman
{
    class IHM3SaveInterface;
    class ZHM3MenuFactory;
    class ZHM3Options;

    struct SCurrentDetailedWeapon
    {
        uint32_t m_Data[3];
    };

    class ZHM3MenuElements : public Glacier::ZMenuElements
    {
    public:
        ZHM3MenuElements();
        ~ZHM3MenuElements() override;

        void Init() override;
        void ReadXML() override;
        void WindowClosed(const char* pszWindowName) override;
        Glacier::IOptionsInterface* GetOptionsInterface() override;
        int GetActivatedBy(int lWhat) override;

        ZHM3MenuFactory* m_pHM3MenuFactory; // +0x2024
        IHM3SaveInterface* m_pSaveInterface; // +0x2028
        SCurrentDetailedWeapon m_CurrentDetailedWeapon; // +0x202C
        ZHM3Options* m_pHM3Options; // +0x2038
    };

    RE_VERIFY_SIZE(SCurrentDetailedWeapon, 0xC);
    RE_VERIFY_SIZE(ZHM3MenuElements, 0x203C);
    RE_VERIFY_OFFSET(ZHM3MenuElements, m_pHM3MenuFactory, 0x2024);
    RE_VERIFY_OFFSET(ZHM3MenuElements, m_pSaveInterface, 0x2028);
    RE_VERIFY_OFFSET(ZHM3MenuElements, m_CurrentDetailedWeapon, 0x202C);
    RE_VERIFY_OFFSET(ZHM3MenuElements, m_pHM3Options, 0x2038);
}
