#include <SI/SI_Osd.h>

#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    void Osd__Addinfo(const char* localeFile, const char* localeKey)
    {
        if (auto* osd = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD)
            osd->AddInfo(g_pEngineData->m_pLocaleResources->GetResourceText(localeFile, localeKey), true);
    }

    void Osd__Addtickoffmark()
    {
        if (auto* osd = static_cast<Hitman::ZHM3GameData*>(g_pGameData)->m_OSD)
            osd->AddTickoffMark();
    }
}
