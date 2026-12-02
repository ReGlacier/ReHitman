#include <Glacier/Audio/ZSoundVolumetricSource.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

#include <bit>
#include <cmath>
#include <limits>

namespace Glacier
{
    namespace
    {
        int32_t TruncateLowWord(double value)
        {
            const int64_t integer = std::isfinite(value) && value >= -0x1p63 && value < 0x1p63
                ? static_cast<int64_t>(value) : std::numeric_limits<int64_t>::min();
            return std::bit_cast<int32_t>(static_cast<uint32_t>(integer));
        }

        int32_t AddWrapping(int32_t value, uint32_t delta)
        {
            return std::bit_cast<int32_t>(static_cast<uint32_t>(value) + delta);
        }
    }

    namespace VolumetricSourceProperties
    {
        static RTP::ZDataProperty<bool> Flag{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSoundVolumetricSource, m_bUnusedFlag)};
        static RTP::ZDataProperty<float> MaxDistance{
            .m_Node = {.m_Next = Flag, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundVolumetricSource, m_fMaxDistance)};
        static RTP::ZDataProperty<float> PanFactor{
            .m_Node = {.m_Next = MaxDistance, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundVolumetricSource, m_fPanFactor)};
        static RTP::ZDataProperty<float> DistanceFactor{
            .m_Node = {.m_Next = PanFactor, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundVolumetricSource, m_fDistanceFactor)};
        static RTP::ZDataProperty<float> ReferenceDistance{
            .m_Node = {.m_Next = DistanceFactor, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundVolumetricSource, m_fReferenceDistance)};
        static RTP::ZDataProperty<float> FadeDuration{
            .m_Node = {.m_Next = ReferenceDistance, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundVolumetricSource, m_fFadeDuration)};
        static RTP::ZDataProperty<float> InsideAttenuation{
            .m_Node = {.m_Next = FadeDuration, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundVolumetricSource, m_fInsideAttenuationDb)};
        static RTP::ZDataProperty<bool> InsideEnabled{
            .m_Node = {.m_Next = InsideAttenuation, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZSoundVolumetricSource, m_bInsideEnabled)};
        static RTP::ZVirtualProperty<float> ScaleZ{
            .m_Node = {.m_Next = InsideEnabled, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZSoundVolumetricSource::GetScaleZ,
            .m_Set = &ZSoundVolumetricSource::SetScaleZ};
        static RTP::ZVirtualProperty<float> ScaleY{
            .m_Node = {.m_Next = ScaleZ, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZSoundVolumetricSource::GetScaleY,
            .m_Set = &ZSoundVolumetricSource::SetScaleY};
        static RTP::ZVirtualProperty<float> ScaleX{
            .m_Node = {.m_Next = ScaleY, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZSoundVolumetricSource::GetScaleX,
            .m_Set = &ZSoundVolumetricSource::SetScaleX};
    }

    DEFINE_ROUT_CLASS_NAMED(ZSoundVolumetricSource, ZSNDOBJ, SoundVolumetricSource, 16, 0,
        0x81367C, VolumetricSourceProperties::ScaleX, ZEventBase, nullptr);

    ZSoundVolumetricSource::ZSoundVolumetricSource()
    {
    }

    const RTP::ZPropertyInfo& ZSoundVolumetricSource::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x546F50
        return Info;
    }

    void ZSoundVolumetricSource::GetScaleX(float& value)
    {
        // VERIFIED WITH PC AT 0x69FC10
        value = m_vHalfSize.x;
    }

    void ZSoundVolumetricSource::SetScaleX(const float& value)
    {
        // VERIFIED WITH PC AT 0x69FC20
        m_vHalfSize.x = value;
    }

    void ZSoundVolumetricSource::GetScaleY(float& value)
    {
        // VERIFIED WITH PC AT 0x69FC30
        value = m_vHalfSize.y;
    }

    void ZSoundVolumetricSource::SetScaleY(const float& value)
    {
        // VERIFIED WITH PC AT 0x69FC40
        m_vHalfSize.y = value;
    }

    void ZSoundVolumetricSource::GetScaleZ(float& value)
    {
        // VERIFIED WITH PC AT 0x69FC50
        value = m_vHalfSize.z;
    }

    void ZSoundVolumetricSource::SetScaleZ(const float& value)
    {
        // VERIFIED WITH PC AT 0x69FC60
        m_vHalfSize.z = value;
    }

    void ZSoundVolumetricSource::PostInit()
    {
        auto* sound = static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject();
        if (m_vHalfSize.x < 10.0)
            m_vHalfSize.x = 10.0f;
        if (m_vHalfSize.y < 10.0)
            m_vHalfSize.y = 10.0f;
        if (m_vHalfSize.z < 10.0)
            m_vHalfSize.z = 10.0f;
        if (m_fReferenceDistance == 0.0f)
            m_fReferenceDistance = 1.0f;
        if (m_fDistanceFactor < 0.0f)
            m_fDistanceFactor = -m_fDistanceFactor;
        if (m_fPanFactor < 0.0f)
            m_fPanFactor = -m_fPanFactor;
        if (m_fFadeDuration < 0.1)
            m_fFadeDuration = 0.1f;
        if (m_fInsideAttenuationDb < 0.0f)
            m_fInsideAttenuationDb = -m_fInsideAttenuationDb;

        m_eSourceType = sound ? sound->GetSourceType() : ZSoundObject::SOURCE_2D;
        m_lOutside = 1;
        m_lPreviousOutside = 1;
        m_fTargetAttenuation = 0.0f;
        m_fTargetPan = 0.0f;
        m_fUpdateInterval = 0.04f;
        m_bImmediate = m_bInsideEnabled && m_fInsideAttenuationDb == 0.0f;
        if (!m_bImmediate)
            m_lFadeStep = TruncateLowWord(static_cast<double>(m_fFadeDuration) * 25.0 + 1.0);

        m_fMaxExtent = 0.0f;
        m_fSecondExtent = 0.0f;
        int largestAxis = 0;
        if (m_vHalfSize.x > 0.0f)
            m_fMaxExtent = m_vHalfSize.x;
        if (m_vHalfSize.y > m_fMaxExtent)
        {
            m_fMaxExtent = m_vHalfSize.y;
            largestAxis = 1;
        }
        if (m_vHalfSize.z > m_fMaxExtent)
        {
            m_fMaxExtent = m_vHalfSize.z;
            largestAxis = 2;
        }
        if (largestAxis != 0 && m_vHalfSize.x > 0.0f)
            m_fSecondExtent = m_vHalfSize.x;
        if (largestAxis != 1 && m_vHalfSize.y > m_fSecondExtent)
            m_fSecondExtent = m_vHalfSize.y;
        if (largestAxis != 2 && m_vHalfSize.z > m_fSecondExtent)
            m_fSecondExtent = m_vHalfSize.z;

        const double distance = static_cast<double>(m_fReferenceDistance) * 100.0;
        m_bWriteAttenuation = true;
        m_fLastUpdate = 0.0f;
        m_fSecondLog = static_cast<float>(std::log10(
            (static_cast<double>(m_fSecondExtent) * 0.31830987f + distance) / distance) * 3.321928f);
        m_fMaxLog = static_cast<float>(std::log10(
            (static_cast<double>(m_fMaxExtent) * 0.31830987f + distance) / distance) * 3.321928f);
        if (m_eSourceType != ZSoundObject::SOURCE_3D && static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject())
        {
            if (m_bWriteAttenuation)
                static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->m_fVolumeAttenuation[0] = 0.0f;
            static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->SetPan(0);
        }
        m_fTargetAttenuation = sound ? sound->GetVolumeAttenuation() : 0.0f;
        GetGeom()->GetRootTM(m_mRoot, m_vRootPosition);
    }

    void ZSoundVolumetricSource::ApplySound(float attenuation, float pan)
    {
        if (static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject())
        {
            if (m_bWriteAttenuation)
                static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->SetVolumeAttenuation(attenuation);
            static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->SetPan(TruncateLowWord(pan));
        }
    }

    void ZSoundVolumetricSource::UpdateFade()
    {
        if (!g_pSysInterface->m_pSoundDll)
            return;
        const int32_t elapsedTicks = std::bit_cast<int32_t>(
            static_cast<uint32_t>(g_pSysInterface->FrameTime.secs)
            - static_cast<uint32_t>(TruncateLowWord(static_cast<double>(m_fLastUpdate) * 1024.0)));
        const double elapsed = static_cast<double>(elapsedTicks) * 0.0009765625;
        const float elapsedStep = static_cast<float>(elapsed);
        if (elapsed <= m_fUpdateInterval)
            return;
        m_fLastUpdate = static_cast<float>(static_cast<double>(g_pSysInterface->FrameTime.secs) * 0.0009765625);

        if ((m_lOutside == 1 && m_lPreviousOutside == 0)
            || (m_lOutside == 0 && m_lPreviousOutside == 1))
        {
            m_lPreviousOutside = m_lOutside;
            const double attenuation = static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->GetVolumeAttenuation();
            m_fFadeStart = static_cast<float>(attenuation);
            m_lFadeStep = 0;
            m_fFadeDelta = static_cast<float>(static_cast<double>(m_fTargetAttenuation) - attenuation);
        }
        const double progress = static_cast<double>(m_lFadeStep) * elapsedStep;
        if (progress <= m_fFadeDuration)
        {
            const float attenuation = static_cast<float>(
                static_cast<double>(m_fFadeDelta) / m_fFadeDuration * progress + m_fFadeStart);
            if (m_lOutside == 0 || m_lOutside == 1)
            {
                if (m_lOutside == 1 && m_fTargetAttenuation <= attenuation)
                {
                    m_lFadeStep = AddWrapping(TruncateLowWord(static_cast<double>(m_fFadeDuration) / elapsedStep + 1.0), 1);
                    return;
                }
                ApplySound(attenuation, m_fTargetPan);
            }
            m_lFadeStep = AddWrapping(m_lFadeStep, 1);
        }
        else
        {
            ApplySound(m_fTargetAttenuation, m_eSourceType != ZSoundObject::SOURCE_3D ? m_fTargetPan : 0.0f);
        }
    }
}
