#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/ZHM3GameData.h>

#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZHM3Options.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/PC/ZSavePC.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GUI/XMLInterface/System/IOptionsInterface.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniMemory.h>
#include <cstring>


namespace Hitman
{
    ZHM3MenuElements::ZHM3MenuElements()
        : m_pHM3MenuFactory(ZUniMemory::New<ZHM3MenuFactory>())
        , m_pSaveInterface(nullptr)
        , m_CurrentDetailedWeapon{}
        , m_pHM3Options(nullptr)
    {
        if (m_pHM3MenuFactory)
            AddFactory(m_pHM3MenuFactory);
        AddFactory(ZUniMemory::New<ZOnlineElements>());

        m_pSaveInterface = ZUniMemory::New<ZSavePC>();
        m_pHM3Options = ZUniMemory::New<ZHM3Options>();
    }

    ZHM3MenuElements::~ZHM3MenuElements()
    {
        ZUniMemory::Delete(m_pHM3MenuFactory);
        m_pHM3MenuFactory = nullptr;

        ZUniMemory::Delete(m_pHM3Options);
        m_pHM3Options = nullptr;

        ZUniMemory::Delete(static_cast<ZSavePC*>(m_pSaveInterface));
        m_pSaveInterface = nullptr;
    }

    void ZHM3MenuElements::Init()
    {
        Glacier::ZMenuElements::Init();
        m_pHM3Options->ReadGamerDefaults();
    }

    void ZHM3MenuElements::ReadXML()
    {
        const char* pszSceneName = Glacier::g_pEngineData->GetSceneName();
        const char* apszFiles[8] = {"default.xml"};
        int iFileCount = 1;

        if (Glacier::striwcmp(pszSceneName, "*postmission*") == 0)
            apszFiles[iFileCount++] = "postmiss.xml";
        else if (Glacier::striwcmp(pszSceneName, "*bootmenu*") == 0)
            apszFiles[iFileCount++] = "boot.xml";
        else if (Glacier::striwcmp(pszSceneName, "*hitmanbloodmoney.*") == 0)
            apszFiles[iFileCount++] = "frontend.xml";
        else if (Glacier::striwcmp(pszSceneName, "*premission*") == 0)
        {
            apszFiles[iFileCount++] = "premiss.xml";
            apszFiles[iFileCount++] = "briefing.xml";
        }
        else if (Glacier::striwcmp(pszSceneName, "*saveandcontinue*") == 0)
            apszFiles[iFileCount++] = "saveandc.xml";
        else
        {
            apszFiles[iFileCount++] = "briefing.xml";
            apszFiles[iFileCount++] = "inventor.xml";
            apszFiles[iFileCount++] = "ingame.xml";
        }

        // DronCode: Here we have a pretty hack from IOI, but I'll keep this for some time
        //           Replace string to "online.xml" after all online widgets will be done.
        apszFiles[iFileCount++] = "_nline.xml";
        ZASSERT(iFileCount < static_cast<int>(sizeof(apszFiles) / sizeof(apszFiles[0])));
        apszFiles[iFileCount] = nullptr;
        ReadFiles(apszFiles);
    }

    void ZHM3MenuElements::WindowClosed(const char* pszWindowName)
    {
        if (!pszWindowName)
            return;

        auto* gui = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Gui;
        if (std::strcmp(pszWindowName, "MissionBriefing") == 0 ||
            std::strcmp(pszWindowName, "TrainingBriefing") == 0)
            gui->MenuOpened(false, Briefing);
        if (std::strcmp(pszWindowName, "IngameMenu") == 0)
            gui->MenuOpened(false, InGameMenu);
        if (std::strcmp(pszWindowName, "TutorialMenu") == 0)
            gui->MenuOpened(false, TutorialMenu);
        if (std::strcmp(pszWindowName, "InventoryMenu") == 0)
            gui->MenuOpened(false, InventoryMenu);
        if (std::strcmp(pszWindowName, "LoadSuccessMenu") == 0 ||
            std::strcmp(pszWindowName, "LoadErrorMenu") == 0)
            gui->MenuOpened(false, LoadResultMenu);
    }

    Glacier::IOptionsInterface* ZHM3MenuElements::GetOptionsInterface()
    {
        return m_pHM3Options;
    }

    int ZHM3MenuElements::GetActivatedBy(int lWhat)
    {
        int rWindows = 0;
        Glacier::g_pEngineData->GetSceneCom()->GetVal("rWindows", &rWindows);
        Glacier::ZGEOM* pGeom = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(rWindows));
        ZASSERT(pGeom && pGeom->IsDerivedFrom<Glacier::ZWINDOWS>());
        return pGeom ? static_cast<Glacier::ZWINDOWS*>(pGeom)->GetActivateBy(lWhat) : 0;
    }
}
