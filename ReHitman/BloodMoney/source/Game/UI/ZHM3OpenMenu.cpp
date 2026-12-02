#include <BloodMoney/Game/UI/ZHM3OpenMenu.h>

#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>


namespace Hitman
{
    namespace cProperties
    {
        static Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> CutSequence{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_rCutSequence", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = CLASS_PROPERTY(ZHM3OpenMenu, m_rCutSequence)};

        static Glacier::RTP::ZDataProperty<Glacier::ZMsg> OpenMessage{
            .m_Node = {.m_Next = CutSequence, .m_Name = "m_msgOpen", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZMsg,
            .m_Offset = CLASS_PROPERTY(ZHM3OpenMenu, m_msgOpen)};

        static Glacier::RTP::ZDataProperty<Glacier::ZSDOwner> SoundDef{
            .m_Node = {.m_Next = OpenMessage, .m_Name = "m_SoundDef", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZSDOwner,
            .m_Offset = CLASS_PROPERTY(ZHM3OpenMenu, m_SoundDef)};

        static Glacier::RTP::ZDataProperty<bool> OpenMessageReceived{
            .m_Node = {.m_Next = SoundDef, .m_Name = "m_bOpenMessageReceived", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZHM3OpenMenu, m_bOpenMessageReceived)};

        static Glacier::RTP::ZVirtualProperty<Glacier::ZRTString> MenuName{
            .m_Node = {.m_Next = OpenMessageReceived, .m_Name = "MenuName", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Virtual_ZRTString,
            .m_Get = &ZHM3OpenMenu::GetMenuName,
            .m_Set = &ZHM3OpenMenu::SetMenuName};
    }

    ZHM3OpenMenu::ZHM3OpenMenu()
        : m_sPendingMenuName()
        , m_bOpenMessageReceived(false)
        , m_SoundDef()
        , m_msgOpen{}
        , m_bMenuActivationPending(false)
    {
        m_szMenuName[0] = '\0';
    }

    ZHM3OpenMenu::~ZHM3OpenMenu() = default;

    const Glacier::RTP::ZPropertyInfo& ZHM3OpenMenu::GetProperties() const
    {
        return ZHM3OpenMenu::Info;
    }

    void ZHM3OpenMenu::CreateViews()
    {
        const Glacier::ZMSGID msgCreateViews =
            Glacier::g_pEngineData->RegisterZMsg("CreateViews", 0, __FILE__, __LINE__);

        int rMenu = 0;
        Glacier::g_pEngineData->GetSceneCom()->GetVal("rMenu", &rMenu);
        Glacier::ZGEOM* pMenu = Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(rMenu));
        bool bCreateViews = true;
        if (pMenu)
        {
            ZASSERT(m_pBaseGeom);
            if (m_pBaseGeom)
                m_pBaseGeom->SendCommand(pMenu, msgCreateViews, &bCreateViews);
        }

        Glacier::g_pGameData->SetAudioOSDInterface(&m_SoundDef);
    }

    void ZHM3OpenMenu::ActivateMenu(const char* pszMenuName, bool bOpenLevelList)
    {
        Glacier::ZMenuElements* pMenuElements = Glacier::g_pGameData->m_pMenuElements;
        ZASSERT(pMenuElements && pMenuElements->m_pXMLGUISystem);
        if (!pMenuElements || !pMenuElements->m_pXMLGUISystem)
            return;

        Glacier::ZXMLGUISystem* pGui = pMenuElements->m_pXMLGUISystem;
        if (pGui->m_iNumOfWindows > 0 && pGui->m_eCurrentLayer == Glacier::ZXMLGUISystem::ETRC)
        {
            m_sPendingMenuName = Glacier::zstring(pszMenuName);
            m_bMenuActivationPending = true;
            return;
        }

        bool bShouldOpenLevelList = false;
        Glacier::CGlobalCom* pGlobalCom = Glacier::ZEngineDataBase::GetGlobalCom();
        if (bOpenLevelList && pGlobalCom)
            pGlobalCom->GetVal("bOpenLevelList", &bShouldOpenLevelList);

        if (bShouldOpenLevelList)
        {
            pGlobalCom->SetVal("bOpenLevelList", false);
            pGui->ActivateMenu(pszMenuName, true);
            pGui->OpenWindow("DifficultySelectMenu", true, false);
            pGui->OpenWindow("SelectMissionMenu", true, false);
            return;
        }

        pGui->ActivateMenu(pszMenuName, true);
        m_bMenuActivationPending = false;
    }

    void ZHM3OpenMenu::FrameUpdate()
    {
        if (m_bMenuActivationPending)
        {
            ActivateMenu(m_sPendingMenuName.c_str(), false);
            if (!m_bMenuActivationPending)
                DeactivateFrameUpdate();
            return;
        }

        if (!m_szMenuName[0])
        {
            DeactivateFrameUpdate();
            return;
        }

        Glacier::CGlobalCom* pGlobalCom = Glacier::ZEngineDataBase::GetGlobalCom();
        bool bLoadGameFailed = false;
        if (pGlobalCom)
            pGlobalCom->GetVal("bLoadGameFailed", &bLoadGameFailed);
        if (bLoadGameFailed)
        {
            CreateViews();
            pGlobalCom->SetVal("bLoadGameFailed", false);
            ActivateMenu("LoadGameFailedMenu", false);
        }
        else
        {
            bool bFromAttractMode = false;
            if (pGlobalCom)
                pGlobalCom->GetVal("FromAttractMode", &bFromAttractMode);
            if (bFromAttractMode)
            {
                pGlobalCom->SetVal("FromAttractMode", false);
                CreateViews();
                ActivateMenu("PressStartMenu", false);
            }
            else
            {
                auto* pGameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
                if (pGameData->m_LevelLinking.IsProfileValid())
                {
                    CreateViews();
                    pGameData->m_LevelLinking.GetNextSceneHideout(true);
                    ActivateMenu("MainMenu", true);
                }
                else
                {
                    bool bGlobalOpenMessageReceived = false;
                    if (pGlobalCom)
                        pGlobalCom->GetVal("bHM3OpenMenuOpenMessageReceived", &bGlobalOpenMessageReceived);
                    m_bOpenMessageReceived = m_bOpenMessageReceived || bGlobalOpenMessageReceived;

                    if (m_bOpenMessageReceived || m_msgOpen.m_Value == 0)
                    {
                        if (!m_bOpenMessageReceived)
                        {
                            m_bOpenMessageReceived = true;
                            if (pGlobalCom)
                                pGlobalCom->SetVal("bHM3OpenMenuOpenMessageReceived", true);
                        }
                        CreateViews();
                        ActivateMenu(m_szMenuName, false);
                    }
                    else
                    {
                        DeactivateFrameUpdate();
                        if (m_rCutSequence.m_Value)
                        {
                            const Glacier::ZMSGID msgStart = Glacier::g_pEngineData->RegisterZMsg(
                                "CutSequence_Start", 0, __FILE__, __LINE__);
                            if (Glacier::ZGEOM* pCutSequence =
                                    Glacier::ZGEOM::RefToPtr(m_rCutSequence.GetRef()))
                            {
                                pCutSequence->SendCommand(msgStart, nullptr, nullptr);
                            }
                        }
                        return;
                    }
                }
            }
        }

        if (!m_bMenuActivationPending)
            DeactivateFrameUpdate();
    }

    int ZHM3OpenMenu::Command(Glacier::ZMSGID command, Glacier::ZDATA)
    {
        if (command == m_msgOpen.m_Value)
        {
            m_bOpenMessageReceived = true;
            if (Glacier::CGlobalCom* pGlobalCom = Glacier::ZEngineDataBase::GetGlobalCom())
                pGlobalCom->SetVal("bHM3OpenMenuOpenMessageReceived", true);
            ActivateFrameUpdate(false);
        }
        return 0;
    }

    void ZHM3OpenMenu::GetMenuName(Glacier::ZRTString& menuName)
    {
        (void)menuName;
    }

    void ZHM3OpenMenu::SetMenuName(const Glacier::ZRTString& menuName)
    {
        const char* pszMenuName = menuName;
        if (pszMenuName && std::strlen(pszMenuName) <= 127)
            std::strcpy(m_szMenuName, pszMenuName);
    }

#   pragma region " --- RTTI --- "
    DEFINE_ROUT_CLASS(
        ZHM3OpenMenu,
        ZGROUP,
        ZHM3OpenMenu,
        48,
        1,
        0x0080B954,
        cProperties::MenuName,
        Glacier::ZEventBase);
#   pragma endregion
}
