#include <Glacier/EventBase/CCutSequenceObjects.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    DEFINE_ROUT_CLASS_NAMED(CCutSequenceObjects, ZLIST, CutSequenceObjects, 32, 0,
        0x814808, nullptr, ZEventBase, nullptr);

    const RTP::ZPropertyInfo& CCutSequenceObjects::GetProperties() const { return Info; }
    void CCutSequenceObjects::Init() { RegisterObjects(); }
    void CCutSequenceObjects::RegisterObjects()
    {
        auto* scene = g_pSysInterface->m_pEngineData->GetSceneCom();
        scene->SetVal("rCutSequenceObjects", static_cast<int>(GetGeom()->GetRef()));
    }
}
