#include <Glacier/Audio/ZSoundVolumetricSource.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/System/ZSysInterface.h>

#include <cmath>

namespace Glacier
{
    namespace
    {
        // PC 0x546D80: the breakpoints and slopes are stored as single-precision constants.
        double VolumetricPanCurve(float angle)
        {
            const double value = angle;
            double result = 0.0;
            if (value >= 1.5707999f && value < 1.7454f)
                result = (value - 1.5707999f) * 11.454753f;
            if (value >= 1.7454f && value < 2.0943999f)
                result = (value - 1.7454f) * 17.191978f + 2.0;
            if (value >= 2.0943999f && value <= 3.1415999f)
                result = (value - 2.0943999f) * 1.9098549f + 8.0;
            if (value < 1.5707999f && value > 1.3961999f)
                result = (1.5707999f - value) * -11.454753f;
            if (value <= 1.3961999f && value > 1.0470999f)
                result = -((1.3961999f - value) * 17.187054f + 2.0);
            if (value <= 1.0470999f && value >= 0.0)
                return -((1.0470999f - value) * 1.9100374f + 8.0);
            return result;
        }

        // PC 0x4368C0 rounds the cosine to float before its range checks, without a zero-length guard.
        double VolumetricVectorAngle(const ZVector3& first, const ZVector3& second)
        {
            const double firstX = first.x;
            const double firstY = first.y;
            const double firstZ = first.z;
            const double secondX = second.x;
            const double secondY = second.y;
            const double secondZ = second.z;
            const float cosine = static_cast<float>(
                (firstY * secondY + secondZ * firstZ + firstX * secondX)
                / (std::sqrt(secondY * secondY + secondZ * secondZ + secondX * secondX)
                    * std::sqrt(firstY * firstY + firstZ * firstZ + firstX * firstX)));
            if (cosine > 1.0f)
                return 0.0;
            if (cosine >= -1.0f)
                return std::acos(static_cast<double>(cosine));
            return 3.1415927f;
        }
    }

    void ZSoundVolumetricSource::FrameUpdate()
    {
        auto* soundDll = g_pSysInterface->GetSoundDll();
        if (!soundDll)
            return;

        auto* sound = static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject();
        if (!sound)
            return;

        m_bWriteAttenuation = sound->GetVolumeAttenuation() >= m_fTargetAttenuation || !sound->IsPlaying();
        if (!m_bImmediate)
            UpdateFade();

        ZGEOM* listener;
        if (!soundDll->GetPlayerListener() || soundDll->IsListenerFreeCam(soundDll->GetCameraListener()))
            listener = soundDll->GetCameraListener();
        else
            listener = soundDll->GetPlayerListener();
        if (!listener)
            return;

        m_eSourceType = sound->GetSourceType();
        if (m_eSourceType == ZSoundObject::SOURCE_3D)
            GetGeom()->SetRootTM(m_mRoot, m_vRootPosition);

        ZMat3x3 listenerMatrix;
        ZVector3 listenerPosition{};
        listener->GetRootTM(listenerMatrix, listenerPosition);
        GetGeom()->GetLocalMatPos(listenerMatrix, listenerPosition);

        const float referenceDistance = static_cast<float>(static_cast<double>(m_fReferenceDistance) * 100.0f);
        const float maxDistance = static_cast<float>(static_cast<double>(m_fMaxDistance) * 100.0f);
        const ZVector3 listenerForward{listenerMatrix.data[6], listenerMatrix.data[7], listenerMatrix.data[8]};
        const ZVector3 listenerRight{listenerMatrix.data[0], listenerMatrix.data[1], listenerMatrix.data[2]};
        const bool insideX = !(std::fabs(listenerPosition.x) > m_vHalfSize.x);
        const bool insideY = !(std::fabs(listenerPosition.y) > m_vHalfSize.y);
        const bool insideZ = !(std::fabs(listenerPosition.z) > m_vHalfSize.z);
        ZVector3 closestPoint{};

        if (!insideX || !insideY || !insideZ)
        {
            m_lOutside = 1;
            closestPoint.x = insideX ? listenerPosition.x : (listenerPosition.x >= 0.0f ? 1.0f : -1.0f) * m_vHalfSize.x;
            closestPoint.y = insideY ? listenerPosition.y : (listenerPosition.y >= 0.0f ? 1.0f : -1.0f) * m_vHalfSize.y;
            closestPoint.z = insideZ ? listenerPosition.z : (listenerPosition.z >= 0.0f ? 1.0f : -1.0f) * m_vHalfSize.z;

            if (m_eSourceType == ZSoundObject::SOURCE_3D)
            {
                m_fTargetAttenuation = 1.0f;
            }
            else
            {
                const ZVector3 offset = listenerPosition - closestPoint;
                const double deltaX = offset.x;
                const double deltaY = offset.y;
                const double deltaZ = offset.z;
                const double unroundedDistance = std::sqrt(deltaZ * deltaZ + deltaY * deltaY + deltaX * deltaX);
                const float distance = static_cast<float>(unroundedDistance);
                if (!(unroundedDistance <= 0.0))
                {
                    if (maxDistance == 0.0f || distance < maxDistance)
                    {
                        const float angle = static_cast<float>(VolumetricVectorAngle(offset, listenerForward));
                        (void)VolumetricVectorAngle(offset, listenerRight);
                        const float secondDistance = static_cast<float>(static_cast<double>(m_fSecondExtent) * 0.31830987f);
                        double attenuationDb = 0.0;
                        float pan = 0.0f;
                        if (distance <= secondDistance)
                        {
                            const double logarithm = std::log10(
                                (static_cast<double>(referenceDistance) + distance) / referenceDistance);
                            pan = static_cast<float>(VolumetricPanCurve(angle)
                                * (logarithm * 3.321928f) * m_fPanFactor);
                        }
                        if (distance > secondDistance && static_cast<double>(m_fMaxExtent) * 0.31830987f >= distance)
                        {
                            const double logarithm = std::log10(
                                (static_cast<double>(referenceDistance) + distance - secondDistance) / referenceDistance) * 3.321928f;
                            const float roundedLogarithm = static_cast<float>(logarithm);
                            attenuationDb = logarithm * m_fDistanceFactor * 3.0f;
                            pan = static_cast<float>(VolumetricPanCurve(angle)
                                * (static_cast<double>(roundedLogarithm) + m_fSecondLog) * m_fPanFactor);
                        }
                        const double maxExtentDistance = static_cast<double>(m_fMaxExtent) * 0.31830987f;
                        if (distance > maxExtentDistance)
                        {
                            const float logarithm = static_cast<float>(std::log10(
                                (static_cast<double>(referenceDistance) + distance - maxExtentDistance) / referenceDistance) * 3.321928f);
                            attenuationDb = static_cast<double>(m_fDistanceFactor) * 6.0f * logarithm
                                + static_cast<double>(m_fDistanceFactor) * m_fMaxLog * 3.0f;
                            pan = static_cast<float>(VolumetricPanCurve(angle)
                                * (static_cast<double>(logarithm) + m_fSecondLog + m_fMaxLog) * m_fPanFactor);
                        }
                        // PC stores this intermediate before clamping and converting from decibels.
                        float roundedAttenuationDb = static_cast<float>(attenuationDb);
                        if (roundedAttenuationDb > 100.0f)
                            roundedAttenuationDb = 100.0f;
                        const double attenuation = 1.0 / std::pow(10.0,
                            static_cast<double>(roundedAttenuationDb) * 0.050000001f);
                        m_fTargetAttenuation = static_cast<float>(attenuation);
                        if (maxDistance != 0.0f)
                        {
                            const double taper = distance < maxDistance
                                ? std::cos(static_cast<double>(distance) * 1.5707964f / maxDistance) : 0.0;
                            m_fTargetAttenuation = static_cast<float>(attenuation * taper);
                        }
                        m_fTargetPan = static_cast<float>(static_cast<double>(pan) * 100.0f);
                    }
                    else
                    {
                        m_fTargetAttenuation = 0.0f;
                        m_fTargetPan = 0.0f;
                    }
                }
            }
        }
        else
        {
            m_lOutside = 0;
            closestPoint = listenerPosition;
            if (m_bInsideEnabled)
            {
                m_fTargetAttenuation = static_cast<float>(std::pow(10.0,
                    static_cast<double>(m_fInsideAttenuationDb) * -0.050000001f));
                m_fTargetPan = 0.0f;
            }
            else
            {
                m_fTargetAttenuation = 0.0f;
                m_fTargetPan = 0.0f;
            }
        }

        if (!m_bImmediate && m_eSourceType != ZSoundObject::SOURCE_3D)
            return;
        if (m_eSourceType != ZSoundObject::SOURCE_3D)
        {
            ApplySound(m_fTargetAttenuation, m_fTargetPan);
        }
        else if (m_lOutside)
        {
            sound->m_lSoundFlags &= ~0x200u;
            GetGeom()->GetRootPoint(closestPoint);
            GetGeom()->SetPos(closestPoint);
        }
        else
        {
            sound->m_lSoundFlags |= 0x200u;
            GetGeom()->SetPos(ZVector3{});
        }
    }
}
