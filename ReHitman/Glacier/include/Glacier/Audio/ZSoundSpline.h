#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class ZSNDOBJ;

    class ZSoundSpline : public CBaseEvent<ZSNDOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZSoundSpline);

        ZSoundSpline();
        ~ZSoundSpline() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void PostInit() override;
        void PostInit2() override;
        void FrameUpdate() override;

        float m_fRadius;                  // +0x30: half the sample spacing, in world units
        float m_fLogFactor;               // +0x34
        bool m_bApplyVolume;              // +0x38
        RE_ADD_PADDING(3);
        float m_fVolume;                  // +0x3C
        float m_fPan;                     // +0x40
        uint32_t m_ZeroedStorage[4];       // +0x44: cleared by PC ctor; otherwise unused by this class
        ZVector3* m_pSamples;              // +0x54
        uint32_t m_lSampleCount;           // +0x58
        REFTAB m_Splines;                  // +0x5C
        float m_fSampleSpacing;           // +0x78: authored metres
        float m_fAttenuationFactor;       // +0x7C
        float m_fPanFactor;               // +0x80
        float m_fMaxDistance;             // +0x84: authored metres; zero uses the sound's maximum

    private:
        void SampleSplines();
        void ApplySound(float volume, float pan);
    };

    RE_VERIFY_SIZE(ZSoundSpline, 0x88);
    RE_VERIFY_OFFSET(ZSoundSpline, m_fRadius, 0x30);
    RE_VERIFY_OFFSET(ZSoundSpline, m_fLogFactor, 0x34);
    RE_VERIFY_OFFSET(ZSoundSpline, m_bApplyVolume, 0x38);
    RE_VERIFY_OFFSET(ZSoundSpline, m_fVolume, 0x3C);
    RE_VERIFY_OFFSET(ZSoundSpline, m_fPan, 0x40);
    RE_VERIFY_OFFSET(ZSoundSpline, m_ZeroedStorage, 0x44);
    RE_VERIFY_OFFSET(ZSoundSpline, m_pSamples, 0x54);
    RE_VERIFY_OFFSET(ZSoundSpline, m_lSampleCount, 0x58);
    RE_VERIFY_OFFSET(ZSoundSpline, m_Splines, 0x5C);
    RE_VERIFY_OFFSET(ZSoundSpline, m_fSampleSpacing, 0x78);
    RE_VERIFY_OFFSET(ZSoundSpline, m_fAttenuationFactor, 0x7C);
    RE_VERIFY_OFFSET(ZSoundSpline, m_fPanFactor, 0x80);
    RE_VERIFY_OFFSET(ZSoundSpline, m_fMaxDistance, 0x84);
}
