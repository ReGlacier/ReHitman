#include <Glacier/GUI/XMLInterface/System/ZOpenMenu.h>

#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Glacier
{
    namespace OpenMenuProperties
    {
        static RTP::ZDataProperty<ZMsg> OpenMessage{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = CLASS_PROPERTY(ZOpenMenu, m_msgOpen)};

        static RTP::ZDataProperty<ZSDOwner> SoundDef{
            .m_Node = {.m_Next = OpenMessage, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZSDOwner,
            .m_Offset = CLASS_PROPERTY(ZOpenMenu, m_SoundDef)};

        static RTP::ZDataProperty<bool> OpenMessageReceived{
            .m_Node = {.m_Next = SoundDef, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZOpenMenu, m_bOpenMessageReceived)};

        static RTP::ZVirtualProperty<ZRTString> MenuName{
            .m_Node = {.m_Next = OpenMessageReceived, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZRTString,
            .m_Get = &ZOpenMenu::GetMenuName,
            .m_Set = &ZOpenMenu::SetMenuName};
    }

    DEFINE_ROUT_CLASS_NAMED(ZOpenMenu, ZGROUP, ZOpenMenu, 48, 1,
        0x8122EC, OpenMenuProperties::MenuName, ZEventBase, nullptr);

    ZOpenMenu::ZOpenMenu() : m_SoundDef(), m_msgOpen{}, m_OpenTime()
    {
        m_szMenuName[0] = '\0';
    }

    ZOpenMenu::~ZOpenMenu() = default;

    const RTP::ZPropertyInfo& ZOpenMenu::GetProperties() const
    {
        return Info;
    }

    void ZOpenMenu::Init2()
    {
        if (m_msgOpen.m_Value)
            DeactivateFrameUpdate();
        else
            CreateViews();
    }

    void ZOpenMenu::CreateViews()
    {
        ZEngineDataBase* pEngineData = g_pSysInterface->m_pEngineData;
        const ZMSGID msgCreateViews = pEngineData->RegisterZMsg("CreateViews", 0, __FILE__, __LINE__);
        int rMenu = 0;
        pEngineData->GetSceneCom()->GetVal("rMenu", &rMenu);
        ZGEOM* pMenu = ZGEOM::RefToPtr(static_cast<ZREF>(rMenu));
        bool bCreateViews = true;
        if (pMenu)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->SendCommand(pMenu, msgCreateViews, &bCreateViews);
        }
        g_pGameData->SetAudioOSDInterface(&m_SoundDef);
    }

    void ZOpenMenu::FrameUpdate()
    {
        ZXMLGUISystem* pGui = g_pGameData->m_pMenuElements->m_pXMLGUISystem;
        if ((pGui->m_iNumOfWindows > 0 && pGui->m_eCurrentLayer == ZXMLGUISystem::ETRC)
            || !m_szMenuName[0])
            return;

        // PC uses a signed comparison after the wrapping 32-bit tick addition.
        if (m_OpenTime.secs != 0
            && static_cast<int32_t>(static_cast<uint32_t>(m_OpenTime.secs) + 307u)
                >= g_pSysInterface->FrameTime.secs)
            return;

        pGui->ActivateMenu(m_szMenuName, true);
        m_OpenTime.secs = 0;
        DeactivateFrameUpdate();
    }

    int ZOpenMenu::Command(ZMSGID command, ZDATA)
    {
        if (command == m_msgOpen.m_Value)
        {
            m_OpenTime = g_pSysInterface->FrameTime;
            CreateViews();
            ActivateFrameUpdate(false);
        }
        return 0;
    }

    void ZOpenMenu::GetMenuName(ZRTString&)
    {
        ZASSERT(false);
    }

    void ZOpenMenu::SetMenuName(const ZRTString& menuName)
    {
        const char* pszMenuName = menuName;
        if (pszMenuName && std::strlen(pszMenuName) < sizeof(m_szMenuName))
            std::strcpy(m_szMenuName, pszMenuName);
    }
}
