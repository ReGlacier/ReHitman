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
#include <Glacier/Debug/ZDebugInt.h>
#include <Glacier/Debug/ZDebugCommand.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>


namespace Hitman
{
    using namespace Glacier;

    namespace
    {
        constexpr int g_iCameraActivationList[]{0, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 6};

        ZGEOM* ResolveMenuGeom(ZREF ref)
        {
            auto* buffer = ZGeomBuffer::m_Instance;
            if (!ref || !buffer || !buffer->m_BaseGeomMemoryManager)
                return nullptr;
            auto* memory = buffer->m_BaseGeomMemoryManager;
            if (!memory->GetCapacity() || !memory->GetBufferPtr() || !memory->m_ID)
                return nullptr;
            if (ref & 0x40000000u)
            {
                const uint32_t offset = ref & 0x3FFFFFFFu;
                if (offset % sizeof(ZBaseGeom) || offset / sizeof(ZBaseGeom) >= memory->GetCapacity())
                    return nullptr;
            }
            auto* base = buffer->GeomRefToBasePtr(ref);
            return base && memory->IsAllocated(base) ? base->GetGeom() : nullptr;
        }

        CMainMenu* FindDebugMainMenu()
        {
            auto* engine = g_pSysInterface ? g_pSysInterface->m_pEngineData : nullptr;
            if (!engine || !engine->m_pScene || !engine->m_pRoot || !engine->m_pGeomBuffer ||
                engine->m_pGeomBuffer != ZGeomBuffer::m_Instance)
                return nullptr;

            // Look up the current scene every time; no debug COM ref survives scene unloading.
            auto* root = engine->m_pRoot;
            for (auto* base = root->BaseGeom(); base; root->RecurGetNext(&base))
            {
                auto* geom = base->GetGeom();
                if (!geom || !base->Name() || std::strcmp(base->Name(), "MainMenu_CameraSetup"))
                    continue;
                auto* event = geom->FindEvent("MainMenu");
                if (event && event->m_pBaseGeom == geom && &event->GetProperties() == &CMainMenu::Info)
                    return static_cast<CMainMenu*>(event);
            }
            return nullptr;
        }

        void StopSound(const char* pszComName)
        {
            int soundRef = 0;
            g_pEngineData->GetSceneCom()->GetVal(pszComName, &soundRef);
            auto* pSoundGeom = ZGEOM::RefToPtr(static_cast<ZREF>(soundRef));
            if (!pSoundGeom)
                return;

            ZSoundObject* pSoundObject = static_cast<ZSNDOBJ*>(pSoundGeom)->GetSoundObject();
            if (pSoundObject)
                ZSoundObject::DestroyAndRelease(pSoundObject);
        }
    }

    class CMainMenuCameraCommand final : public ZDebugCommand
    {
    public:
        CMainMenuCameraCommand()
            : ZDebugCommand("MainMenuCamera", "Lists menu cameras or activates a loaded zero-based camera index")
        {
        }

        void Execute(uint32_t argc, const char** argv) override
        {
            if (!argc || !argv || !argv[0])
                return;
            int cameraIndex = -1;
            if (argc != 1)
            {
                char* end = nullptr;
                errno = 0;
                const long value = argc == 2 && argv[1] ? std::strtol(argv[1], &end, 10) : -1;
                if (argc != 2 || !argv[1] || end == argv[1] || !end || *end ||
                    errno == ERANGE || value < 0 || value > INT_MAX)
                {
                    printf("Usage: MainMenuCamera [index] (zero-based, loaded menu cameras only)\n");
                    return;
                }
                cameraIndex = static_cast<int>(value);
            }

            auto* menu = FindDebugMainMenu();
            if (!menu)
            {
                printf("MainMenuCamera: MainMenu_CameraSetup with a MainMenu event is not loaded\n");
                return;
            }
            if (argc == 1)
            {
                printf("MainMenuCamera: %d entries (zero-based)\n", menu->m_rtCameras.Count());
                for (int i = 0; i < menu->m_rtCameras.Count(); ++i)
                {
                    auto* camera = geom_cast<ZCAMERA>(ResolveMenuGeom(menu->m_rtCameras.GetRefNr(i)));
                    printf("  %d: %s%s\n", i, camera ? camera->Name() : "<unavailable>",
                        camera && camera == menu->m_pAnimCamera ? " (selected)" : "");
                }
                printf("Usage: MainMenuCamera [index]\n");
            }
            else if (menu->SetDebugCamera(cameraIndex))
                printf("MainMenuCamera: activated index %d\n", cameraIndex);
        }
    };
    RE_VERIFY_SIZE(CMainMenuCameraCommand, 0x24);
    static CMainMenuCameraCommand g_MainMenuCameraCommand;

    namespace cProperties
    {
        static RTP::ZDataProperty<ZGEOMREF> LogoGroup{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_rLogoGroup", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(CMainMenu, m_rLogoGroup))};

        static RTP::ZDataProperty<ZGEOMREF> LogoCamera{
            .m_Node = {.m_Next = LogoGroup, .m_Name = "m_rLogoCamera", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(CMainMenu, m_rLogoCamera))};

        static RTP::ZDataProperty<REFTAB> Overlays{
            .m_Node = {.m_Next = LogoCamera, .m_Name = "m_rtOverlays", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CMainMenu, m_rtOverlays)};

        static RTP::ZDataProperty<REFTAB> Targets{
            .m_Node = {.m_Next = Overlays, .m_Name = "m_rtTargets", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CMainMenu, m_rtTargets)};

        static RTP::ZDataProperty<ZGEOMREF> ScopeGroup{
            .m_Node = {.m_Next = Targets, .m_Name = "m_rScopeGroup", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(CMainMenu, m_rScopeGroup))};

        static RTP::ZDataProperty<ZGEOMREF> ScopeCamera{
            .m_Node = {.m_Next = ScopeGroup, .m_Name = "m_rScopeCamera", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(CMainMenu, m_rScopeCamera))};

        static RTP::ZDataProperty<REFTAB> Cameras{
            .m_Node = {.m_Next = ScopeCamera, .m_Name = "m_rtCameras", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB,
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

    const RTP::ZPropertyInfo& CMainMenu::GetProperties() const
    {
        return CMainMenu::Info;
    }

    void CMainMenu::Init()
    {
    }

    int CMainMenu::GetCurrentLevelNum()
    {
        auto& levelLinking = static_cast<ZHM3GameData*>(g_pGameData)->m_LevelLinking;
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
            g_pSysInterface->WindowFirst->RemoveCamera(m_pAnimCamera, 0);
            while (m_pView1->IsCameraInView(m_pAnimCamera->BaseGeom()))
                m_pView1->RemoveCamera(m_pAnimCamera);
        }

        m_pAnimCamera = static_cast<ZCAMERA*>(
            ZGEOM::RefToPtr(static_cast<ZREF>(m_rtCameras.GetRefNr(cameraIndex))));
        ZASSERT(m_pAnimCamera && m_pAnimCamera->IsDerivedFrom<ZCAMERA>());
        m_pAnimCamera->CameraCon |= 0x400000;
        m_pView1->AddCamera(m_pAnimCamera);

        bool bOpenMessageReceived = false;
        ZEngineDataBase::GetGlobalCom()->GetVal(
            "bHM3OpenMenuOpenMessageReceived", &bOpenMessageReceived);
        if (bOpenMessageReceived)
            m_pAnimCamera->ActivateCam();

        RefRun run;
        m_rtOverlays.RunInitNxtRef(&run);
        int overlayIndex = 0;
        for (uint32_t overlayRef = m_rtOverlays.RunNxtRef(&run); run;
             overlayRef = m_rtOverlays.RunNxtRef(&run), ++overlayIndex)
        {
            ZGEOM* pOverlay = ZGEOM::RefToPtr(overlayRef);
            ZASSERT(pOverlay);
            pOverlay->Hide(overlayIndex != cameraIndex);
        }

        auto& levelLinking = static_cast<ZHM3GameData*>(g_pGameData)->m_LevelLinking;
        m_rtTargets.RunInitNxtRef(&run);
        for (uint32_t targetRef = m_rtTargets.RunNxtRef(&run); run; targetRef = m_rtTargets.RunNxtRef(&run))
        {
            ZGEOM* pTarget = ZGEOM::RefToPtr(targetRef);
            ZASSERT(pTarget && pTarget->BaseGeom());
            const char* pszName = pTarget->BaseGeom()->Name();
            const char* pszSeparator = std::strchr(pszName, '!');
            const char* pszLevelName = pszSeparator ? pszSeparator + 1 : pszName;
            pTarget->Hide(levelLinking.LevelNameToNum(pszLevelName) <= levelIndex);
        }

        if (!updateMusic)
            return;

        CCom* pSceneCom = g_pEngineData->GetSceneCom();
        if (cameraIndex != 0)
        {
            StopSound("MariaMusic");
            return;
        }

        StopSound("TitleMusic");
        int mariaMusicRef = 0;
        pSceneCom->GetVal("MariaMusic", &mariaMusicRef);
        pSceneCom->SetVal("TitleMusic", mariaMusicRef, CCOM_TYPE_INT32);
    }

    bool CMainMenu::SetDebugCamera(int cameraIndex)
    {
        if (cameraIndex < 0 || cameraIndex >= m_rtCameras.Count())
        {
            printf("MainMenuCamera: index %d is outside the loaded list (%d entries)\n",
                cameraIndex, m_rtCameras.Count());
            return false;
        }
        auto* engine = g_pSysInterface ? g_pSysInterface->m_pEngineData : nullptr;
        auto* render = g_pSysInterface ? g_pSysInterface->WindowFirst : nullptr;
        if (!engine || !engine->m_pScene || !engine->m_pRoot || !engine->m_pGeomBuffer ||
            engine->m_pGeomBuffer != ZGeomBuffer::m_Instance ||
            !render || !m_pView1)
        {
            printf("MainMenuCamera: menu renderer or first view is unavailable\n");
            return false;
        }
        auto* selected = geom_cast<ZCAMERA>(ResolveMenuGeom(m_rtCameras.GetRefNr(cameraIndex)));
        if (!selected)
        {
            printf("MainMenuCamera: index %d has no live camera\n", cameraIndex);
            return false;
        }

        // Force only this menu's animation-camera list; scope/logo views and mission state stay intact.
        for (int i = 0; i < m_rtCameras.Count(); ++i)
        {
            auto* camera = geom_cast<ZCAMERA>(ResolveMenuGeom(m_rtCameras.GetRefNr(i)));
            if (!camera || camera == selected)
                continue;
            camera->DeactivateCam();
            // Registered cameras need not belong to any view; RemoveCamera assumes they do.
            render->GetCameraList()->Remove(camera->GetRef());
            while (m_pView1->IsCameraInView(camera->BaseGeom()))
                m_pView1->RemoveCamera(camera);
        }
        m_pAnimCamera = selected;
        selected->CameraCon |= 0x400000;
        if (!m_pView1->IsCameraInView(selected->BaseGeom()))
            m_pView1->AddCamera(selected);
        selected->ActivateCam();

        for (int i = 0; i < m_rtOverlays.Count(); ++i)
        {
            if (auto* overlay = ResolveMenuGeom(m_rtOverlays.GetRefNr(i)))
                overlay->Hide(i != cameraIndex);
        }
        return true;
    }

    void CMainMenu::OnProfileLoaded()
    {
        auto& levelLinking = static_cast<ZHM3GameData*>(g_pGameData)->m_LevelLinking;
        levelLinking.ClearSuitcase();
        SetCurrentLevel(GetCurrentLevelNum(), false);
    }

    void CMainMenu::Init2()
    {
        CCom* pSceneCom = g_pEngineData->GetSceneCom();
        ZASSERT(m_pBaseGeom);
        pSceneCom->SetVal("rLoadProfileMonitor", static_cast<uint32_t>(m_pBaseGeom->GetRef()), CCOM_TYPE_REF);
        int loadProfileMonitorRef = 0;
        pSceneCom->GetVal("rLoadProfileMonitor", &loadProfileMonitorRef);

        RefRun run;
        m_rtCameras.RunInitNxtRef(&run);
        for (uint32_t cameraRef = m_rtCameras.RunNxtRef(&run); run; cameraRef = m_rtCameras.RunNxtRef(&run))
        {
            ZGEOM* pGeom = ZGEOM::RefToPtr(cameraRef);
            ZASSERT(pGeom && pGeom->IsDerivedFrom<ZCAMERA>());
            static_cast<ZCAMERA*>(pGeom)->DeactivateCam();
        }

        pSceneCom->SetVal("3dBackgroundCamExists", true);
        ZRender* pRender = g_pSysInterface->WindowFirst;
        m_pView1 = pRender->CreateView(0, ZDrawSurface::SCREEN);
        m_pView2 = pRender->CreateView(1, ZDrawSurface::SCREEN);
        m_pView3 = pRender->CreateView(2, ZDrawSurface::SCREEN);
        m_pView1->EnablePostfilter();

        m_pOverlayCamera = static_cast<ZCAMERA*>(ZGEOM::RefToPtr(m_rScopeCamera));
        ZGEOM* pScopeGroup = ZGEOM::RefToPtr(m_rScopeGroup);
        ZASSERT(m_pOverlayCamera && m_pOverlayCamera->IsDerivedFrom<ZCAMERA>());
        ZASSERT(pScopeGroup && pScopeGroup->IsDerivedFrom<ZGROUP>());
        m_pOverlayCamera->CameraListPri = 1000;
        m_pOverlayCamera->SetCameraRoot(m_rScopeGroup);
        m_pOverlayCamera->DeactivateCam();
        m_pOverlayCamera->CameraCon |= 0x298000;
        m_pView2->AddCamera(m_pOverlayCamera);

        m_pLogoCamera = static_cast<ZCAMERA*>(ZGEOM::RefToPtr(m_rLogoCamera));
        ZGEOM* pLogoGroup = ZGEOM::RefToPtr(m_rLogoGroup);
        ZASSERT(m_pLogoCamera && m_pLogoCamera->IsDerivedFrom<ZCAMERA>());
        ZASSERT(pLogoGroup && pLogoGroup->IsDerivedFrom<ZGROUP>());
        m_pLogoCamera->CameraListPri = 1000;
        m_pLogoCamera->SetCameraRoot(m_rLogoGroup);
        m_pLogoCamera->DeactivateCam();
        m_pLogoCamera->CameraType = 5;
        m_pLogoCamera->CameraCon |= 0x290000;
        m_pView3->AddCamera(m_pLogoCamera);

        SetCurrentLevel(GetCurrentLevelNum(), true);
        static_cast<ZHM3GameData*>(g_pGameData)->m_LevelLinking.ClearSuitcase();

        if (pRender->m_bWideScreen)
        {
            ZVector4 viewport;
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
        ZEngineDataBase::GetGlobalCom()->GetVal("bHM3OpenMenuOpenMessageReceived", &bOpenMessageReceived);
        if (bOpenMessageReceived)
        {
            m_pAnimCamera->ActivateCam();
            m_pOverlayCamera->ActivateCam();
            m_pLogoCamera->ActivateCam();
            DeactivateFrameUpdate();
        }
    }

    int CMainMenu::Command(ZMSGID command, ZDATA)
    {
        const ZMSGID msgProfileLoaded = g_pEngineData->RegisterZMsg("ProfileLoaded", 0, __FILE__, __LINE__);

        if (command == msgProfileLoaded)
        {
            ZINFO("CMainMenu::Command: profile loaded!\n");
            OnProfileLoaded();
        }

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
        ZEventBase);
#   pragma endregion
}
