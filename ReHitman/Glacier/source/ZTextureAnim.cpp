#include <Glacier/ZTextureAnim.h>

#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Glacier
{
    ZTextureAnim::ZTextureAnim()
        : m_fFrameNr(0.0f)
    {
    }

    // PC 0x542550.
    const RTP::ZPropertyInfo& ZTextureAnim::GetProperties() const
    {
        return Info;
    }

    // PC 0x542740.
    ZEventBase::EEventPriority ZTextureAnim::GetEventPriority()
    {
        return PRIORITY_VeryHigh;
    }

    // PC 0x542560.
    void ZTextureAnim::Init()
    {
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->CameraMessages(true);
    }

    // PC 0x5425C0.
    void ZTextureAnim::FrameUpdate()
    {
        ZASSERT(m_pBaseGeom);

        uint32_t lFrameCount;
        if (!g_pRenderDll->m_pPrimControl->GetPrimTextureAnimData(
                m_pBaseGeom->BaseGeom()->m_lPrim, &lFrameCount))
        {
            Remove();
            return;
        }

        m_fFrameNr = std::fmod(
            g_pSysInterface->DeltaFrameTime * m_fFPS + m_fFrameNr,
            static_cast<float>(lFrameCount));

        ZASSERT(m_pBaseGeom);
        g_pRenderDll->m_pPrimControl->SetPrimTextureFrameNr(
            m_pBaseGeom->BaseGeom(), m_fFrameNr);
    }

    // PC 0x542580. 0x806 is the camera-visible notification registered by
    // CameraMessages(true); refresh the render entry with the current frame.
    int ZTextureAnim::Command(ZMSGID command, ZDATA)
    {
        if (command == 0x806)
        {
            ZASSERT(m_pBaseGeom);
            g_pRenderDll->m_pPrimControl->SetPrimTextureFrameNr(
                m_pBaseGeom->BaseGeom(), m_fFrameNr);
        }

        return 0;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        static RTP::ZDataProperty<float> FPS{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_fFPS", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZTextureAnim, m_fFPS)};

        static RTP::ZDataProperty<float> FrameNr{
            .m_Node = {.m_Next = FPS, .m_Name = "m_fFrameNr", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZTextureAnim, m_fFrameNr)};
    }

    DEFINE_ROUT_CLASS(
        ZTextureAnim,
        ZSTDOBJ,
        TextureAnim,
        100,
        48,
        0x00809980,
        cProperties::FrameNr,
        ZEventBase
    );
#   pragma endregion
}
