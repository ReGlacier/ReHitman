#include <BloodMoney/Network/NetStatusMonitor_Menu_t.h>
#include <Glacier/Network/ZNetPlatform_t.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/StringUtils.h>
#include <Glacier/ZUniMemory.h>

namespace Hitman
{
    NetStatusMonitor_Menu_t::NetStatusMonitor_Menu_t() : m_bState08(false)
    {
        SceneChanged();
    }
    bool NetStatusMonitor_Menu_t::IsUpdateSuppressed()
    {
        return Glacier::g_pSysInterface->m_bMoviePlaying ||
               Glacier::g_pSysInterface->m_pEngineData->m_lDontDrawFrame > 0;
    }
    void NetStatusMonitor_Menu_t::CableConnected(bool connected)
    {
        Glacier::g_pSysInterface->m_bEthernetCableConnected = connected;
    }
    void NetStatusMonitor_Menu_t::SetPaused(bool paused)
    {
        Glacier::g_pSysInterface->m_pEngineData->m_bPause = paused;
    }
    void NetStatusMonitor_Menu_t::SceneChanged()
    {
        m_iSceneSuppressed = -1;
    }
    bool NetStatusMonitor_Menu_t::IsSceneSuppressed()
    {
        if (m_iSceneSuppressed == -1)
        {
            const auto* scene = Glacier::g_pSysInterface->m_pEngineData->GetSceneName();
            const char* excluded[] = {"M00_Intro.gms", "M01_Intro.gms", "M06_Intro.gms",
                                      "M13_Intro.gms", "attractmode.gms", "M00_Albino.gms"};
            m_iSceneSuppressed = 0;
            for (const auto* name : excluded)
                if (Glacier::cstrcmp(scene, name)) m_iSceneSuppressed = 1;
        }
        return m_iSceneSuppressed == 1;
    }
    void EnsureMenuNetworkStatus()
    {
        if (Glacier::g_pNetwork && !Glacier::g_pNetwork->m_pStatus)
        {
            auto* status = ZUniMemory::New<NetStatusMonitor_Menu_t>();
            Glacier::g_pNetwork->ReplaceStatus(status);
        }
    }
}
