#pragma once

#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZRTStringObject.h>
#include <Glacier/ZSTL/zstring.h>


namespace Hitman
{
    class ZHM3OpenMenu : public Glacier::CBaseEvent<Glacier::ZGROUP>
    {
    public:
        // RTTI
        DECLARE_ROUT_CLASS(ZHM3OpenMenu, ZGROUP, ZHM3OpenMenu, 48, 1);

        // vtbl
        ~ZHM3OpenMenu() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        // methods
        ZHM3OpenMenu();
        void ActivateMenu(const char* pszMenuName, bool bOpenLevelList);
        void GetMenuName(Glacier::ZRTString& menuName);
        void SetMenuName(const Glacier::ZRTString& menuName);

        // members
        Glacier::zstring m_sPendingMenuName; // +0x30
        char m_szMenuName[128]; // +0x3C
        bool m_bOpenMessageReceived; // +0xBC
        RE_ADD_PADDING(3);
        Glacier::ZSDOwner m_SoundDef; // +0xC0
        Glacier::ZMsg m_msgOpen; // +0xD0
        RE_ADD_PADDING(2);
        Glacier::ZGEOMREF m_rCutSequence; // +0xD4
        bool m_bMenuActivationPending; // +0xD8
        RE_ADD_PADDING(3);

    private:
        void CreateViews();
    };

    RE_VERIFY_SIZE(ZHM3OpenMenu, 0xDC);
    RE_VERIFY_OFFSET(ZHM3OpenMenu, m_sPendingMenuName, 0x30);
    RE_VERIFY_OFFSET(ZHM3OpenMenu, m_szMenuName, 0x3C);
    RE_VERIFY_OFFSET(ZHM3OpenMenu, m_bOpenMessageReceived, 0xBC);
    RE_VERIFY_OFFSET(ZHM3OpenMenu, m_SoundDef, 0xC0);
    RE_VERIFY_OFFSET(ZHM3OpenMenu, m_msgOpen, 0xD0);
    RE_VERIFY_OFFSET(ZHM3OpenMenu, m_rCutSequence, 0xD4);
    RE_VERIFY_OFFSET(ZHM3OpenMenu, m_bMenuActivationPending, 0xD8);
}
