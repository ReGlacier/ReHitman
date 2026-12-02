#include <Glacier/Audio/ZAudio_PlaySound.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace PlaySoundProperties
    {
        static RTP::ZDataProperty<uint> SoundRef{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZAudio_PlaySound, m_rSound)};
        static RTP::ZDataProperty<ZMsg> Deactivate{
            .m_Node = {.m_Next = SoundRef, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZAudio_PlaySound, m_msgDeactivate))};
        static RTP::ZDataProperty<ZMsg> Activate{
            .m_Node = {.m_Next = Deactivate, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZAudio_PlaySound, m_msgActivate))};
        static RTP::ZDataProperty<uint> SoundIndex{
            .m_Node = {.m_Next = Activate, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(ZAudio_PlaySound, m_lSoundIndex)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZAudio_PlaySound, ZGEOM, Audio_PlaySound, 32, 0,
        0x8075DC, PlaySoundProperties::SoundIndex, ZEventBase, nullptr);

    ZAudio_PlaySound::ZAudio_PlaySound() : m_lSoundIndex(0), m_rSound(0)
    {
        m_msgActivate = g_pSysInterface->m_pEngineData->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
        m_msgDeactivate = g_pSysInterface->m_pEngineData->RegisterZMsg("Deactivate", 0, __FILE__, __LINE__);
    }

    ZAudio_PlaySound::~ZAudio_PlaySound()
    {
        StopSound();
    }

    const RTP::ZPropertyInfo& ZAudio_PlaySound::GetProperties() const
    {
        return Info;
    }

    void ZAudio_PlaySound::CopyData(const ZEventBase* source)
    {
        const auto* sound = static_cast<const ZAudio_PlaySound*>(source);
        m_lSoundIndex = sound->m_lSoundIndex;
        m_msgActivate = sound->m_msgActivate;
        m_msgDeactivate = sound->m_msgDeactivate;
        m_rSound = 0;
    }

    void ZAudio_PlaySound::StopSound()
    {
        if (g_pSysInterface->m_pSoundDll && m_rSound)
        {
            if (auto* sound = g_pEngineData->SRefToPtr(m_rSound))
            {
                sound->SetAutoDelete(true);
                sound->SetFadeOut(0.2f, 0.0f, 0.0f);
            }
        }
        m_rSound = 0;
    }

    void ZAudio_PlaySound::PlaySound()
    {
        StopSound();
        if (!g_pSysInterface->m_pSoundDll || !m_lSoundIndex)
            return;

        auto* geom = GetGeom()->BaseGeom();
        m_rSound = geom->ParentGroup()->AddSound3d(geom->m_mMat.data, geom->m_vPos.Get(),
            static_cast<int>(m_lSoundIndex), 0, 0, 0);
        if (auto* sound = g_pEngineData->SRefToPtr(m_rSound))
            sound->SetAutoDelete(false);
    }

    int ZAudio_PlaySound::Command(ZMSGID command, ZDATA)
    {
        if (command == m_msgActivate)
            PlaySound();
        else if (command == m_msgDeactivate)
            StopSound();
        return 0;
    }
}
