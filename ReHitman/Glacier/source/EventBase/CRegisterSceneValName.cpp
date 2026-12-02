#include <Glacier/EventBase/CRegisterSceneValName.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace RegisterSceneValNameProperties
    {
        static RTP::ZVirtualProperty<ZRTString> SceneValName{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_ZRTString,
            .m_Get = &CRegisterSceneValName::GetSceneValName,
            .m_Set = &CRegisterSceneValName::SetSceneValName};
    }

    DEFINE_ROUT_CLASS_NAMED(CRegisterSceneValName, ZGEOM, RegisterSceneValName, 0, 0,
        0x814D34, RegisterSceneValNameProperties::SceneValName, ZEventBase, nullptr);

    // User-provided: factory placement construction must not zero event-arena metadata.
    CRegisterSceneValName::CRegisterSceneValName() {}

    const RTP::ZPropertyInfo& CRegisterSceneValName::GetProperties() const
    {
        return Info;
    }

    void CRegisterSceneValName::Init()
    {
        Remove();
    }

    void CRegisterSceneValName::GetSceneValName(ZRTString&)
    {
        // PC 0x4636F0 is an intentional write-only-property assertion, not a missing getter.
        ZASSERT(false);
    }

    void CRegisterSceneValName::SetSceneValName(const ZRTString& name)
    {
        auto* sceneCom = g_pSysInterface->m_pEngineData->GetSceneCom();
        ZASSERT(m_pBaseGeom);
        // PC 0x53B430 explicitly uses integer type 2, irrespective of the name prefix.
        sceneCom->SetVal(name.c_str(), m_pBaseGeom->GetRef(), CCOM_TYPE_INT32);
    }
}
