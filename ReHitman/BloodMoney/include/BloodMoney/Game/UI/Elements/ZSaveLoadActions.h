#pragma once

#include <BloodMoney/Game/UI/Elements/ZLoadSaveStateMachine.h>
#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>

namespace Hitman
{
    class ZGUISaveGame : public ZLoadSaveStateMachine
    {
    public:
        ZGUISaveGame();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        Glacier::zstring m_sSaveErrorMenu; // +0xF8
    protected:
        bool ProcessState(int state, bool perform) override;
        void Complete() override;
    private:
        static bool m_bDefaultProfileCreated;
    };
    RE_VERIFY_SIZE(ZGUISaveGame, 0x104);
    RE_VERIFY_OFFSET(ZGUISaveGame, m_sSaveErrorMenu, 0xF8);

    class ZGUILoadGame : public ZLoadSaveStateMachine
    {
    public:
        ZGUILoadGame();
    protected:
        bool ProcessState(int state, bool perform) override;
    };
    RE_VERIFY_SIZE(ZGUILoadGame, 0xF8);

    class ZDeleteProfile : public ZLoadSaveStateMachine
    {
    public:
        ZDeleteProfile();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        Glacier::zstring m_sDeleteErrorMenu; // +0xF8
    protected:
        bool ProcessState(int state, bool perform) override;
    };
    RE_VERIFY_SIZE(ZDeleteProfile, 0x104);
    RE_VERIFY_OFFSET(ZDeleteProfile, m_sDeleteErrorMenu, 0xF8);

    class ZFormatMC : public ZLoadSaveStateMachine
    {
    public:
        ZFormatMC();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        Glacier::zstring m_sFormatSuccessMenu; // +0xF8
        Glacier::zstring m_sFormatFailureMenu; // +0x104
        bool m_bFormatSucceeded; // +0x110
    protected:
        bool ProcessState(int state, bool perform) override;
    };
    RE_VERIFY_SIZE(ZFormatMC, 0x114);
    RE_VERIFY_OFFSET(ZFormatMC, m_sFormatSuccessMenu, 0xF8);
    RE_VERIFY_OFFSET(ZFormatMC, m_sFormatFailureMenu, 0x104);
    RE_VERIFY_OFFSET(ZFormatMC, m_bFormatSucceeded, 0x110);

    class ZLoadGameCheck : public ZLoadSaveStateMachine
    {
    public:
        ZLoadGameCheck();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        Glacier::zstring m_sMCNotAvailableMenu; // +0xF8
        Glacier::zstring m_sNoProfileMenu; // +0x104
        Glacier::zstring m_sMCUnformattedMenu; // +0x110
        Glacier::zstring m_sDataCorruptMenu; // +0x11C
        Glacier::zstring m_sNoSaveDataPresetMenu; // +0x128
    protected:
        bool ProcessState(int state, bool perform) override;
        void OnStart() override;
    private:
        bool HandleStatus(int status);
    };
    RE_VERIFY_SIZE(ZLoadGameCheck, 0x134);
    RE_VERIFY_OFFSET(ZLoadGameCheck, m_sMCNotAvailableMenu, 0xF8);
    RE_VERIFY_OFFSET(ZLoadGameCheck, m_sNoProfileMenu, 0x104);
    RE_VERIFY_OFFSET(ZLoadGameCheck, m_sMCUnformattedMenu, 0x110);
    RE_VERIFY_OFFSET(ZLoadGameCheck, m_sDataCorruptMenu, 0x11C);
    RE_VERIFY_OFFSET(ZLoadGameCheck, m_sNoSaveDataPresetMenu, 0x128);

    class ZOnMCChange : public Glacier::ZOpenWindow
    {
    public:
        ZOnMCChange();
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Update(bool active) override;
        Glacier::ZGUIElementLink Setup(float* position, Glacier::ZResourceManager* resources,
            Glacier::ZWINGROUP* parent) override;
        bool m_bOnRemoval; // +0xB8
        Glacier::zstring m_sRecheckMenu; // +0xBC
    };
    RE_VERIFY_SIZE(ZOnMCChange, 0xC8);
    RE_VERIFY_OFFSET(ZOnMCChange, m_bOnRemoval, 0xB8);
    RE_VERIFY_OFFSET(ZOnMCChange, m_sRecheckMenu, 0xBC);
}
