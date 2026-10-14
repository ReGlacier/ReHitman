#include <Glacier/Audio/ZAudio_Definitions.h>

#include <Glacier/Data/ZGameData.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Glacier
{
    namespace
    {
        RTP::ZDataProperty<ZSDOwner> g_OSD{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZSDOwner,
            .m_Offset = CLASS_PROPERTY(ZAudio_Definitions, m_OSD)};

        RTP::ZDataProperty<ZSDOwner> g_Effects{
            .m_Node = {.m_Next = g_OSD, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZSDOwner,
            .m_Offset = CLASS_PROPERTY(ZAudio_Definitions, m_Effects)};
    }

    ZAudio_Definitions::ZAudio_Definitions() = default;
    ZAudio_Definitions::~ZAudio_Definitions() = default;

    const RTP::ZPropertyInfo& ZAudio_Definitions::GetProperties() const
    {
        return ZAudio_Definitions::Info;
    }

    void ZAudio_Definitions::Init()
    {
        if (!g_pGameData->m_pSoundDef_Effects)
            g_pGameData->SetAudioEffectsInterface(&m_Effects);
        if (!g_pGameData->m_pSoundDef_OSD)
            g_pGameData->SetAudioOSDInterface(&m_OSD);
    }

    DEFINE_ROUT_CLASS_NAMED(ZAudio_Definitions, ZGEOM, Audio_Definitions, 32, 0,
        0x00810378, g_Effects, ZEventBase, nullptr);
}
