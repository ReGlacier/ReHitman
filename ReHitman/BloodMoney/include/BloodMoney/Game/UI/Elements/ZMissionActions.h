#pragma once

#include <BloodMoney/Game/UI/Elements/ZStartMission.h>
#include <Glacier/GUI/XMLInterface/Elements/ZGraphic.h>
#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>

namespace Hitman
{
    class ZMissionCompleted : public Glacier::ZNavigator
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZMissionCompleted, 0x98);

    class ZCompleteMission : public Glacier::ZNavigator
    {
    public:
        ZCompleteMission();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Update(bool active) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        float m_fFadeUpTime; // +0x98
        float m_fFadeTime; // +0x9C
    };
    RE_VERIFY_SIZE(ZCompleteMission, 0xA0);
    RE_VERIFY_OFFSET(ZCompleteMission, m_fFadeUpTime, 0x98);
    RE_VERIFY_OFFSET(ZCompleteMission, m_fFadeTime, 0x9C);

    class ZEnterGame : public Glacier::ZOpenWindow
    {
    public:
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        Glacier::zstring m_sRequiresProfileMenu; // +0xB8
    };
    RE_VERIFY_SIZE(ZEnterGame, 0xC4);
    RE_VERIFY_OFFSET(ZEnterGame, m_sRequiresProfileMenu, 0xB8);

    class ZGraphicTier : public Glacier::ZGraphic
    {
    public:
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        Glacier::zstring m_asTiers[5]; // +0x84
    };
    RE_VERIFY_SIZE(ZGraphicTier, 0xC0);
    RE_VERIFY_OFFSET(ZGraphicTier, m_asTiers, 0x84);

    class ZPressStart : public Glacier::ZOpenWindow
    {
    public:
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
    };
    RE_VERIFY_SIZE(ZPressStart, 0xB8);

    class ZSelectController : public Glacier::ZNavigator
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZSelectController, 0x98);

    class ZDefaultButton : public Glacier::ZNavigator
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZDefaultButton, 0x98);

    class ZResetActiveController : public Glacier::ZOpenWindow
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZResetActiveController, 0xB8);

    class ZDemoStartTraining : public Glacier::ZNavigator
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZDemoStartTraining, 0x98);

    class ZLevelCompletedBeforeLoadNextScene : public Glacier::ZOpenWindow
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZLevelCompletedBeforeLoadNextScene, 0xB8);

    class ZCheckForNonConcealableWeapons : public ZStartMission
    {
    public:
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
        Glacier::zstring m_sWindow; // +0xA4
    };
    RE_VERIFY_SIZE(ZCheckForNonConcealableWeapons, 0xB0);
    RE_VERIFY_OFFSET(ZCheckForNonConcealableWeapons, m_sWindow, 0xA4);

    class ZResetRenderDefault : public Glacier::ZNavigator
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZResetRenderDefault, 0x98);
}
