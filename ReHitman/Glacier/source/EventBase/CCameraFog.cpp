#include <Glacier/EventBase/CCameraFog.h>

#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZPICOBJ.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace CameraFogProperties
    {
        static RTP::ZDataProperty<ZGEOMREF> SamplePosition{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(CCameraFog, m_rSamplePosition))};
    }

    DEFINE_ROUT_CLASS_NAMED(CCameraFog, ZPICOBJ, CameraFog, 16, 0,
        0x814D54, CameraFogProperties::SamplePosition, ZEventBase, nullptr);

    // Preserve the event arena's allocation header; PC does not initialize the own REF.
    CCameraFog::CCameraFog() {}

    const RTP::ZPropertyInfo& CCameraFog::GetProperties() const
    {
        return Info;
    }

    void CCameraFog::FrameUpdate()
    {
        auto* sampleGeom = ZGEOM::RefToPtr(m_rSamplePosition);
        if (!sampleGeom)
            return;

        ZVector3 samplePosition{};
        sampleGeom->GetRootPoint(samplePosition);
        ZASSERT(m_pBaseGeom);
        const auto color = static_cast<uint32_t>(static_cast<ZPICOBJ*>(m_pBaseGeom)->ReadGlobalPixel(samplePosition.Get(), nullptr));
        constexpr double ByteToUnit = static_cast<double>(0.0039215689f);
        const float fogBegin = static_cast<float>(static_cast<double>((color >> 16) & 0xFFu) * ByteToUnit);
        g_pSysInterface->m_pEngineData->GetSceneCom()->SetVal("CameraFogBegin", fogBegin, CCOM_TYPE_FLOAT);
        const float fogFull = static_cast<float>(static_cast<double>(color & 0xFFu) * ByteToUnit);
        g_pSysInterface->m_pEngineData->GetSceneCom()->SetVal("CameraFogFull", fogFull, CCOM_TYPE_FLOAT);
    }
}
