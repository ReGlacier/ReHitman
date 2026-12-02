#pragma once

#include <Glacier/Audio/ZSDOwner.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/TIMETYPE.h>

namespace Glacier
{
    class ZOpenMenu : public CBaseEvent<ZGROUP>
    {
    public:
        DECLARE_ROUT_CLASS(ZOpenMenu, ZGROUP, ZOpenMenu, 48, 1);

        ZOpenMenu();
        ~ZOpenMenu() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;

        void GetMenuName(ZRTString& menuName);
        void SetMenuName(const ZRTString& menuName);

        char m_szMenuName[128]; // +0x30
        // Legacy HM3 counterpart name; PC ZOpenMenu only serializes this byte.
        bool m_bOpenMessageReceived; // +0xB0, not constructor-initialized
        RE_ADD_PADDING(3);
        ZSDOwner m_SoundDef; // +0xB4
        ZMsg m_msgOpen; // +0xC4
        RE_ADD_PADDING(2);
        TIMETYPE m_OpenTime; // +0xC8

    private:
        void CreateViews();
    };

    RE_VERIFY_SIZE(ZOpenMenu, 0xCC);
    RE_VERIFY_OFFSET(ZOpenMenu, m_szMenuName, 0x30);
    RE_VERIFY_OFFSET(ZOpenMenu, m_bOpenMessageReceived, 0xB0);
    RE_VERIFY_OFFSET(ZOpenMenu, m_SoundDef, 0xB4);
    RE_VERIFY_OFFSET(ZOpenMenu, m_msgOpen, 0xC4);
    RE_VERIFY_OFFSET(ZOpenMenu, m_OpenTime, 0xC8);
}
