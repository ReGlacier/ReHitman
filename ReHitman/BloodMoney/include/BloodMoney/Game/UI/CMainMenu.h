#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class IView;
}

namespace Hitman
{
    class CMainMenu : public Glacier::CBaseEvent<Glacier::ZGROUP>
    {
    public:
        // RTTI
        DECLARE_ROUT_CLASS(CMainMenu, ZGROUP, MainMenu, 16, 0);

        // vtbl
        ~CMainMenu() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        // methods
        CMainMenu();
        int GetCurrentLevelNum();
        void SetCurrentLevel(int levelIndex, bool updateMusic);
        void OnProfileLoaded();
        bool SetDebugCamera(int cameraIndex);

        // data
        Glacier::ZCAMERA* m_pAnimCamera{nullptr};
        Glacier::ZCAMERA* m_pOverlayCamera{nullptr};
        Glacier::ZCAMERA* m_pLogoCamera{nullptr};
        Glacier::IView* m_pView1 {nullptr};
        Glacier::IView* m_pView2{nullptr};
        Glacier::IView* m_pView3{nullptr};
        Glacier::REFTAB m_rtCameras;
        Glacier::ZREF m_rScopeCamera {};
        Glacier::ZREF m_rScopeGroup {};
        Glacier::REFTAB m_rtTargets;
        Glacier::REFTAB m_rtOverlays;
        Glacier::ZREF m_rLogoCamera {};
        Glacier::ZREF m_rLogoGroup{};
    };
    RE_VERIFY_SIZE(CMainMenu, 0xAC); // verified PC allocation
    RE_VERIFY_OFFSET(CMainMenu, m_pAnimCamera, 0x30);
    RE_VERIFY_OFFSET(CMainMenu, m_rtCameras, 0x48);
    RE_VERIFY_OFFSET(CMainMenu, m_rScopeCamera, 0x64);
    RE_VERIFY_OFFSET(CMainMenu, m_rtTargets, 0x6C);
    RE_VERIFY_OFFSET(CMainMenu, m_rtOverlays, 0x88);
    RE_VERIFY_OFFSET(CMainMenu, m_rLogoCamera, 0xA4);
    RE_VERIFY_OFFSET(CMainMenu, m_rLogoGroup, 0xA8);
}
