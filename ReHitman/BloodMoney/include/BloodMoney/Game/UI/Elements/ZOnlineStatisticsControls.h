#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>
#include <Glacier/GUI/XMLInterface/Elements/ZTextBlock.h>

namespace Hitman
{
    class ZTextBlockGeneric : public Glacier::ZTextBlock
    {
    public:
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Update(bool active) override;
        void SetText() override;
        Glacier::zstring m_sID; // +0x80
    };
    RE_VERIFY_SIZE(ZTextBlockGeneric, 0x8C);
    RE_VERIFY_OFFSET(ZTextBlockGeneric, m_sID, 0x80);

    class ZDownLoadStatsErrorString : public Glacier::ZTextBlock
    {
    public:
        void Update(bool active) override;
    };
    RE_VERIFY_SIZE(ZDownLoadStatsErrorString, 0x80);

    class ZOnlineWindow712Overwrite : public Glacier::ZNavigator
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZOnlineWindow712Overwrite, 0x98);

    class ZOnlineStat : public Glacier::ZTextBlock
    {
    public:
        ZOnlineStat();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        void SetText() override;
        int32_t m_iID; // +0x80
    };
    RE_VERIFY_SIZE(ZOnlineStat, 0x84);
    RE_VERIFY_OFFSET(ZOnlineStat, m_iID, 0x80);

    class ZToggleStats : public Glacier::ZNavigator
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZToggleStats, 0x98);
}
