#include <Glacier/Audio/ZSoundSpline.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Geom/ZEditorSpline.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/SSplineMover.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>

#include <bit>
#include <cmath>

namespace Glacier
{
    namespace SoundSplineProperties
    {
        // PC 0x811524..0x811574: offsets are relative to ZSerializableBase (+4 on PC).
        static RTP::ZDataProperty<float> MaxDistance{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundSpline, m_fMaxDistance)};
        static RTP::ZDataProperty<float> PanFactor{
            .m_Node = {.m_Next = MaxDistance, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundSpline, m_fPanFactor)};
        static RTP::ZDataProperty<float> AttenuationFactor{
            .m_Node = {.m_Next = PanFactor, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundSpline, m_fAttenuationFactor)};
        static RTP::ZDataProperty<float> SampleSpacing{
            .m_Node = {.m_Next = AttenuationFactor, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZSoundSpline, m_fSampleSpacing)};
        static RTP::ZDataProperty<REFTAB> Splines{
            .m_Node = {.m_Next = SampleSpacing, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZSoundSpline, m_Splines)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZSoundSpline, ZSNDOBJ, SoundSpline, 16, 0,
        0x811588, SoundSplineProperties::Splines, ZEventBase, nullptr);

    namespace
    {
        // Exact float values of PC 0x77B6C8, not a recomputed logarithmic curve.
        constexpr float AttenuationTable[] = {
            3.0103f, 2.9115f, 2.8149f, 2.7207f, 2.6287f, 2.5390f, 2.4516f, 2.3665f,
            2.2836f, 2.2029f, 2.1244f, 2.0481f, 1.9740f, 1.9020f, 1.8322f, 1.7643f};
        constexpr float InvPi = 0.31830987f;
        constexpr float Log2Of10 = 3.321928f;

        float CombineAttenuation(float accumulated, double incoming)
        {
            // The two native branches deliberately differ at exactly 15 dB.
            if (accumulated <= incoming)
            {
                const double difference = incoming - accumulated;
                if (difference < 15.0)
                    return accumulated - AttenuationTable[static_cast<uint32_t>(difference)];
                return accumulated;
            }
            const double difference = accumulated - incoming;
            if (difference <= 15.0)
                return static_cast<float>(incoming - AttenuationTable[static_cast<uint32_t>(difference)]);
            return static_cast<float>(incoming);
        }

        double AngleBetween(const ZVector3& first, const ZVector3& second)
        {
            // PC 0x4368C0 rounds the normalized dot product before testing it.
            const double firstLength = std::sqrt(static_cast<double>(first.y) * first.y
                + static_cast<double>(first.z) * first.z + static_cast<double>(first.x) * first.x);
            const double secondLength = std::sqrt(static_cast<double>(second.y) * second.y
                + static_cast<double>(second.z) * second.z + static_cast<double>(second.x) * second.x);
            const float cosine = static_cast<float>((static_cast<double>(first.y) * second.y
                + static_cast<double>(second.z) * first.z + static_cast<double>(first.x) * second.x)
                / (secondLength * firstLength));
            if (cosine > 1.0f)
                return 0.0;
            if (cosine < -1.0f)
                return static_cast<double>(3.1415927f);
            return std::acos(static_cast<double>(cosine));
        }

        double PanFromAngle(float angle)
        {
            // PC 0x546D80: six independently tested ranges, including their endpoint asymmetry.
            double result = 0.0;
            if (angle >= 1.5707999f && angle < 1.7454f)
                result = (static_cast<double>(angle) - 1.5707999f) * 11.454753f;
            if (angle >= 1.7454f && angle < 2.0943999f)
                result = (static_cast<double>(angle) - 1.7454f) * 17.191978f + 2.0;
            if (angle >= 2.0943999f && angle <= 3.1415999f)
                result = (static_cast<double>(angle) - 2.0943999f) * 1.9098549f + 8.0;
            if (angle < 1.5707999f && angle > 1.3961999f)
                result = (1.5707999f - static_cast<double>(angle)) * -11.454753f;
            if (angle <= 1.3961999f && angle > 1.0470999f)
                result = -((1.3961999f - static_cast<double>(angle)) * 17.187054f + 2.0);
            if (angle <= 1.0470999f && angle >= 0.0f)
                return -((1.0470999f - static_cast<double>(angle)) * 1.9100374f + 8.0);
            return result;
        }
    }

    ZSoundSpline::ZSoundSpline()
        : m_bApplyVolume(true), m_fVolume(0.0f), m_fPan(0.0f),
          m_ZeroedStorage{}, m_pSamples(nullptr), m_Splines(1, 0)
    {
        // PC 0x545B60 leaves the authored floats, derived radius/log and sample count untouched.
    }

    ZSoundSpline::~ZSoundSpline()
    {
        if (m_pSamples)
            ZUniMemory::Free(m_pSamples);
    }

    const RTP::ZPropertyInfo& ZSoundSpline::GetProperties() const
    {
        return Info;
    }

    void ZSoundSpline::PostInit()
    {
        if (!g_pSysInterface->m_pSoundDll)
            return;
        if (m_fSampleSpacing <= 0.0f)
            m_fSampleSpacing = 1.0f;
        if (m_fAttenuationFactor <= 0.0f)
            m_fAttenuationFactor = 1.0f;
        if (m_fPanFactor < 0.0f)
            m_fPanFactor = -m_fPanFactor;
        const double spacing = static_cast<double>(m_fSampleSpacing) * 100.0;
        m_fRadius = static_cast<float>(spacing * 0.5);
        m_fLogFactor = static_cast<float>(std::log10(spacing * InvPi / (spacing * 0.5)) * Log2Of10);
        auto* sound = static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject();
        if (sound->GetSourceType() == ZSoundObject::SOURCE_3D)
            static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->SetSourceType(ZSoundObject::SOURCE_2D_PURE);
    }

    void ZSoundSpline::PostInit2()
    {
        if (!g_pSysInterface->m_pSoundDll)
            return;
        ApplySound(0.0f, 0.0f);
        m_fVolume = static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->GetVolumeAttenuation();
        RefRun run;
        m_Splines.RunInitNxtRef(&run);
        const ZREF reference = m_Splines.RunNxtRef(&run);
        if (run)
        {
            auto* geom = ZGEOM::RefToPtr(reference);
            if (geom && geom->IsDerivedFrom<ZEditorSpline>())
            {
                auto* spline = static_cast<ZEditorSpline*>(geom);
                ZVector3 position{0.0f, 0.0f, 0.0f};
                ZMat3x3 matrix;
                spline->GetRootTM(matrix, position);
                SSplineMover mover;
                spline->ResetMover(&mover);
                spline->GetPos(&mover, position);
                GetGeom()->SetRootTM(matrix, position);
                static_cast<ZSNDOBJ*>(GetGeom())->AttachToDefaultRoom(true);
            }
        }
        SampleSplines();
    }

    void ZSoundSpline::SampleSplines()
    {
        const float spacing = static_cast<float>(static_cast<double>(m_fSampleSpacing) * 100.0);
        m_lSampleCount = 0;
        RefRun run;
        m_Splines.RunInitNxtRef(&run);
        for (ZREF reference = m_Splines.RunNxtRef(&run); run; reference = m_Splines.RunNxtRef(&run))
        {
            auto* geom = ZGEOM::RefToPtr(reference);
            if (!geom || !geom->IsDerivedFrom<ZEditorSpline>())
                break;
            auto* spline = static_cast<ZEditorSpline*>(geom);
            SSplineMover mover;
            spline->ResetMover(&mover);
            if (spline->MoveForward(&mover, spacing * 0.5f) <= 0.0f)
                break;
            while (spline->MoveForward(&mover, spacing) > 0.0f)
                ++m_lSampleCount;
        }
        if (!m_lSampleCount)
            return;
        m_pSamples = static_cast<ZVector3*>(ZUniMemory::Allocate(sizeof(ZVector3) * m_lSampleCount));
        uint32_t index = 0;
        m_Splines.RunInitNxtRef(&run);
        for (ZREF reference = m_Splines.RunNxtRef(&run); run; reference = m_Splines.RunNxtRef(&run))
        {
            auto* geom = ZGEOM::RefToPtr(reference);
            if (!geom || !geom->IsDerivedFrom<ZEditorSpline>())
                break;
            auto* spline = static_cast<ZEditorSpline*>(geom);
            SSplineMover mover;
            spline->ResetMover(&mover);
            if (spline->MoveForward(&mover, spacing * 0.5f) <= 0.0f)
                break;
            while (spline->MoveForward(&mover, spacing) > 0.0f)
            {
                ZVector3 position{0.0f, 0.0f, 0.0f};
                spline->GetPos(&mover, position);
                spline->GetRootPoint(position);
                m_pSamples[index++] = position;
            }
        }
    }

    void ZSoundSpline::ApplySound(float volume, float pan)
    {
        if (m_bApplyVolume)
            static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->SetVolumeAttenuation(volume);
        // PC uses __ftol2 and stores its low DWORD, including zero on an invalid conversion.
        uint32_t converted = 0;
        if (static_cast<double>(pan) >= -9223372036854775808.0
            && static_cast<double>(pan) < 9223372036854775808.0)
            converted = static_cast<uint32_t>(static_cast<int64_t>(pan));
        static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->SetPan(std::bit_cast<int32_t>(converted));
    }

    void ZSoundSpline::FrameUpdate()
    {
        if (!g_pSysInterface->m_pSoundDll)
            return;
        auto* dll = static_cast<ZSoundDllBase*>(g_pSysInterface->m_pSoundDll);
        ZGEOM* listener;
        if (!dll->GetPlayerListener() || dll->IsListenerFreeCam(dll->GetCameraListener()))
            listener = dll->GetCameraListener();
        else
            listener = dll->GetPlayerListener();
        if (!listener)
            return;
        m_bApplyVolume = true;
        if (static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->GetVolumeAttenuation() < m_fVolume)
            m_bApplyVolume = !static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->IsPlaying();

        const float spacing = static_cast<float>(static_cast<double>(m_fSampleSpacing) * 100.0);
        const float maximum = static_cast<float>(static_cast<double>(m_fMaxDistance) * 100.0);
        float left = 100.0f;
        float right = 100.0f;
        float totalDistance = 0.0f;
        ZVector3 position{0.0f, 0.0f, 0.0f};
        ZMat3x3 matrix;
        listener->GetRootTM(matrix, position);
        const ZVector3 axis{matrix.data[6], matrix.data[7], matrix.data[8]};
        // PC 0x5462B6..0x5463BC never copies a sample into this zeroed vector.
        const ZVector3 panOrigin{0.0f, 0.0f, 0.0f};
        uint32_t count = 0;
        while (count < m_lSampleCount)
        {
            const float distance = vdist(position, m_pSamples[count]);
            ++count;
            totalDistance += distance;
            if (!((maximum == 0.0f
                    && distance < static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject()->GetMaxDistance())
                || distance < maximum))
                continue;

            const ZVector3 direction = position - panOrigin;
            const float angle = static_cast<float>(AngleBetween(direction, axis));
            float attenuation = 0.0f;
            double pan = 0.0;
            const double offset = static_cast<double>(spacing) * InvPi;
            if (distance > m_fRadius && offset + m_fRadius >= distance)
            {
                const double logarithm = std::log10(static_cast<double>(distance) / m_fRadius) * Log2Of10;
                const float logRatio = static_cast<float>(logarithm);
                attenuation = static_cast<float>(logarithm * m_fAttenuationFactor * 3.0);
                pan = PanFromAngle(angle) * m_fPanFactor * logRatio;
            }
            else if (offset + m_fRadius < distance)
            {
                const double logarithm = std::log10((distance - offset) / m_fRadius) * Log2Of10;
                const float logRatio = static_cast<float>(logarithm);
                attenuation = static_cast<float>(logarithm * m_fAttenuationFactor * 6.0
                    - static_cast<double>(m_fLogFactor) * m_fAttenuationFactor * 3.0);
                pan = PanFromAngle(angle) * m_fPanFactor * logRatio;
            }
            if (pan > 0.0)
            {
                left = CombineAttenuation(left, attenuation);
                right = CombineAttenuation(right, attenuation + pan);
            }
            else
            {
                right = CombineAttenuation(right, attenuation);
                left = CombineAttenuation(left, attenuation - pan);
            }
            if (left < 0.0f)
                left = 0.0f;
            if (right < 0.0f)
                right = 0.0f;
        }
        float attenuation = right < left ? right : left;
        if (attenuation < 0.0f)
            attenuation = 0.0f;
        if (attenuation >= 100.0f || !count)
        {
            ApplySound(0.0f, 0.0f);
            return;
        }
        const double volume = 1.0 / std::pow(10.0, static_cast<double>(attenuation) * 0.05f);
        m_fVolume = static_cast<float>(volume);
        m_fPan = static_cast<float>((static_cast<double>(right) - left) * 100.0);
        if (maximum != 0.0f)
        {
            const float average = static_cast<float>(static_cast<double>(totalDistance) / count);
            double fade = 0.0;
            if (average < maximum)
                fade = std::cos(static_cast<double>(average) * 1.5707964f / maximum);
            m_fVolume = static_cast<float>(volume * fade);
        }
        ApplySound(m_fVolume, m_fPan);
    }
}
