#include <BloodMoney/Game/UI/CMainMenu.h>

#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Render/View/IView.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>
#include <cstring>


namespace Hitman
{
    namespace
    {
        constexpr int g_iCameraActivationList[]{0, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 6};

        void StopSound(const char* pszComName)
        {
            int soundRef = 0;
            Glacier::g_pEngineData->GetSceneCom()->GetVal(pszComName, &soundRef);
            auto* pSoundGeom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(soundRef));
            if (!pSoundGeom)
                return;

            Glacier::ZSoundObject* pSoundObject = static_cast<Glacier::ZSNDOBJ*>(pSoundGeom)->GetSoundObject();
            if (pSoundObject)
                ZUniMemory::Delete(pSoundObject);
        }
    }

    namespace cProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> LogoGroup{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_rLogoGroup", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CMainMenu, m_rLogoGroup))};

        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> LogoCamera{
            .m_Node = {.m_Next = LogoGroup, .m_Name = "m_rLogoCamera", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CMainMenu, m_rLogoCamera))};

        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> Overlays{
            .m_Node = {.m_Next = LogoCamera, .m_Name = "m_rtOverlays", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CMainMenu, m_rtOverlays)};

        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> Targets{
            .m_Node = {.m_Next = Overlays, .m_Name = "m_rtTargets", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CMainMenu, m_rtTargets)};

        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> ScopeGroup{
            .m_Node = {.m_Next = Targets, .m_Name = "m_rScopeGroup", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CMainMenu, m_rScopeGroup))};

        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> ScopeCamera{
            .m_Node = {.m_Next = ScopeGroup, .m_Name = "m_rScopeCamera", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CMainMenu, m_rScopeCamera))};

        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> Cameras{
            .m_Node = {.m_Next = ScopeCamera, .m_Name = "m_rtCameras", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CMainMenu, m_rtCameras)};
    }

    CMainMenu::CMainMenu()
        : m_pAnimCamera(nullptr)
        , m_rtCameras(16, 0)
        , m_rtTargets(16, 0)
        , m_rtOverlays(16, 0)
    {
    }

    CMainMenu::~CMainMenu() = default;

    const Glacier::RTP::ZPropertyInfo& CMainMenu::GetProperties() const
    {
        return CMainMenu::Info;
    }

    void CMainMenu::Init()
    {
    }

    int CMainMenu::GetCurrentLevelNum()
    {
        auto& levelLinking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        int levelIndex = 0;
        while (levelIndex < 13 && levelLinking.IsCompleted(levelIndex))
            ++levelIndex;
        return levelIndex;
    }

    void CMainMenu::SetCurrentLevel(int levelIndex, bool updateMusic)
    {
        ZASSERT(static_cast<uint32_t>(levelIndex) <= 13);
        const int cameraIndex = g_iCameraActivationList[levelIndex];

        if (m_pAnimCamera)
        {
            Glacier::g_pSysInterface->WindowFirst->RemoveCamera(m_pAnimCamera, 0);
            while (m_pView1->IsCameraInView(m_pAnimCamera->BaseGeom()))
                m_pView1->RemoveCamera(m_pAnimCamera);
        }

        m_pAnimCamera = static_cast<Glacier::ZCAMERA*>(
            Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(m_rtCameras.GetRefNr(cameraIndex))));
        ZASSERT(m_pAnimCamera && m_pAnimCamera->IsDerivedFrom<Glacier::ZCAMERA>());
        m_pAnimCamera->CameraCon |= 0x400000;
        m_pView1->AddCamera(m_pAnimCamera);

        bool bOpenMessageReceived = false;
        Glacier::ZEngineDataBase::GetGlobalCom()->GetVal(
            "bHM3OpenMenuOpenMessageReceived", &bOpenMessageReceived);
        if (bOpenMessageReceived)
            m_pAnimCamera->ActivateCam();

        Glacier::RefRun run;
        m_rtOverlays.RunInitNxtRef(&run);
        int overlayIndex = 0;
        for (uint32_t overlayRef = m_rtOverlays.RunNxtRef(&run); run;
             overlayRef = m_rtOverlays.RunNxtRef(&run), ++overlayIndex)
        {
            Glacier::ZGEOM* pOverlay = Glacier::ZGEOM::RefToPtr(overlayRef);
            ZASSERT(pOverlay);
            pOverlay->Hide(overlayIndex != cameraIndex);
        }

        auto& levelLinking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        m_rtTargets.RunInitNxtRef(&run);
        for (uint32_t targetRef = m_rtTargets.RunNxtRef(&run); run;
             targetRef = m_rtTargets.RunNxtRef(&run))
        {
            Glacier::ZGEOM* pTarget = Glacier::ZGEOM::RefToPtr(targetRef);
            ZASSERT(pTarget && pTarget->BaseGeom());
            const char* pszName = pTarget->BaseGeom()->m_Name;
            if (!pszName)
                pszName = "<NONAME>";
            const char* pszSeparator = std::strchr(pszName, '!');
            const char* pszLevelName = pszSeparator ? pszSeparator + 1 : pszName;
            pTarget->Hide(levelLinking.LevelNameToNum(pszLevelName) <= levelIndex);
        }

        if (!updateMusic)
            return;

        Glacier::CCom* pSceneCom = Glacier::g_pEngineData->GetSceneCom();
        if (cameraIndex != 0)
        {
            StopSound("MariaMusic");
            return;
        }

        StopSound("TitleMusic");
        int mariaMusicRef = 0;
        pSceneCom->GetVal("MariaMusic", &mariaMusicRef);
        pSceneCom->SetVal("TitleMusic", mariaMusicRef, Glacier::CCOM_TYPE_REF);
        auto* pMariaGeom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(mariaMusicRef));
        if (pMariaGeom)
        {
            if (Glacier::ZSoundObject* pMariaSound =
                    static_cast<Glacier::ZSNDOBJ*>(pMariaGeom)->GetSoundObject())
            {
                pMariaSound->SetLooping(true);
            }
        }
    }

    void CMainMenu::OnProfileLoaded()
    {
        auto& levelLinking = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking;
        levelLinking.ClearSuitcase();
        SetCurrentLevel(GetCurrentLevelNum(), false);
    }

    void CMainMenu::Init2()
    {
        Glacier::CCom* pSceneCom = Glacier::g_pEngineData->GetSceneCom();
        ZASSERT(m_pBaseGeom);
        pSceneCom->SetVal(
            "rLoadProfileMonitor", static_cast<uint32_t>(m_pBaseGeom->GetRef()), Glacier::CCOM_TYPE_REF);

        Glacier::RefRun run;
        m_rtCameras.RunInitNxtRef(&run);
        for (uint32_t cameraRef = m_rtCameras.RunNxtRef(&run); run;
             cameraRef = m_rtCameras.RunNxtRef(&run))
        {
            Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(cameraRef);
            ZASSERT(pGeom && pGeom->IsDerivedFrom<Glacier::ZCAMERA>());
            pGeom->CalcCenSize();
        }

        pSceneCom->SetVal("3dBackgroundCamExists", true);
        Glacier::ZRender* pRender = Glacier::g_pSysInterface->WindowFirst;
        m_pView1 = pRender->CreateView(0, Glacier::ZDrawSurface::SCREEN);
        m_pView2 = pRender->CreateView(1, Glacier::ZDrawSurface::SCREEN);
        m_pView3 = pRender->CreateView(2, Glacier::ZDrawSurface::SCREEN);
        m_pView1->EnablePostfilter();

        m_pOverlayCamera = static_cast<Glacier::ZCAMERA*>(Glacier::ZGEOM::RefToPtr(m_rScopeCamera));
        Glacier::ZGEOM* pScopeGroup = Glacier::ZGEOM::RefToPtr(m_rScopeGroup);
        ZASSERT(m_pOverlayCamera && m_pOverlayCamera->IsDerivedFrom<Glacier::ZCAMERA>());
        ZASSERT(pScopeGroup && pScopeGroup->IsDerivedFrom<Glacier::ZGROUP>());
        m_pOverlayCamera->CameraListPri = 1000;
        m_pOverlayCamera->SetCameraRoot(m_rScopeGroup);
        m_pOverlayCamera->DeactivateCam();
        m_pOverlayCamera->CameraCon |= 0x298000;
        m_pView2->AddCamera(m_pOverlayCamera);

        m_pLogoCamera = static_cast<Glacier::ZCAMERA*>(Glacier::ZGEOM::RefToPtr(m_rLogoCamera));
        Glacier::ZGEOM* pLogoGroup = Glacier::ZGEOM::RefToPtr(m_rLogoGroup);
        ZASSERT(m_pLogoCamera && m_pLogoCamera->IsDerivedFrom<Glacier::ZCAMERA>());
        ZASSERT(pLogoGroup && pLogoGroup->IsDerivedFrom<Glacier::ZGROUP>());
        m_pLogoCamera->CameraListPri = 1000;
        m_pLogoCamera->SetCameraRoot(m_rLogoGroup);
        m_pLogoCamera->DeactivateCam();
        m_pLogoCamera->CameraType = 5;
        m_pLogoCamera->CameraCon |= 0x290000;
        m_pView3->AddCamera(m_pLogoCamera);

        SetCurrentLevel(GetCurrentLevelNum(), true);
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_LevelLinking.ClearSuitcase();

        if (pRender->m_bWideScreen)
        {
            Glacier::ZVector4 viewport;
            m_pLogoCamera->GetViewport(&viewport);
            const float bottomMargin = 1.0f - (viewport.y + viewport.w);
            viewport.y *= 0.5625f;
            viewport.w = 1.0f - bottomMargin * 0.5625f - viewport.y;
            m_pLogoCamera->SetViewport(&viewport);
        }
    }

    void CMainMenu::FrameUpdate()
    {
        bool bOpenMessageReceived = false;
        Glacier::ZEngineDataBase::GetGlobalCom()->GetVal(
            "bHM3OpenMenuOpenMessageReceived", &bOpenMessageReceived);
        if (bOpenMessageReceived)
        {
            m_pAnimCamera->ActivateCam();
            m_pOverlayCamera->ActivateCam();
            m_pLogoCamera->ActivateCam();
            DeactivateFrameUpdate();
        }
    }

    int CMainMenu::Command(Glacier::ZMSGID command, Glacier::ZDATA)
    {
        const Glacier::ZMSGID msgProfileLoaded =
            Glacier::g_pEngineData->RegisterZMsg("ProfileLoaded", 0, __FILE__, __LINE__);
        if (command == msgProfileLoaded)
            OnProfileLoaded();
        return 0;
    }

#   pragma region " --- RTTI --- "
    DEFINE_ROUT_CLASS(
        CMainMenu,
        ZGROUP,
        MainMenu,
        16,
        0,
        0x0080E6F8,
        cProperties::Cameras,
        Glacier::ZEventBase);
#   pragma endregion
}
