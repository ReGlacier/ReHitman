#pragma once

#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZSNDOBJ;

    class ZSoundVolumetricSource : public CBaseEvent<ZSNDOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZSoundVolumetricSource);

        ZSoundVolumetricSource();
        ~ZSoundVolumetricSource() override = default;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void PostInit() override;
        void FrameUpdate() override;

        void GetScaleX(float& value);
        void SetScaleX(const float& value);
        void GetScaleY(float& value);
        void SetScaleY(const float& value);
        void GetScaleZ(float& value);
        void SetScaleZ(const float& value);
        void UpdateFade();
        void ApplySound(float attenuation, float pan);

        int32_t m_lOutside;                       // +30
        int32_t m_lPreviousOutside;               // +34
        ZMat3x3 m_mRoot;                          // +38
        ZVector3 m_vRootPosition;                 // +5C
        float m_fFadeStart;                       // +68
        float m_fFadeDelta;                       // +6C
        float m_fUpdateInterval;                  // +70
        float m_fLastUpdate;                      // +74
        ZSoundObject::ESourceType m_eSourceType;   // +78
        bool m_bImmediate;                       // +7C
        RE_ADD_PADDING(3);
        int32_t m_lFadeStep;                      // +80
        float m_fSecondExtent;                    // +84
        float m_fMaxExtent;                       // +88
        RE_ADD_PADDING(4);
        float m_fSecondLog;                       // +90
        float m_fMaxLog;                          // +94
        bool m_bWriteAttenuation;                // +98
        RE_ADD_PADDING(3);
        float m_fTargetPan;                       // +9C
        float m_fTargetAttenuation;               // +A0
        ZVector3 m_vHalfSize;                     // +A4
        bool m_bInsideEnabled;                   // +B0
        RE_ADD_PADDING(3);
        float m_fInsideAttenuationDb;             // +B4
        float m_fFadeDuration;                    // +B8
        float m_fReferenceDistance;               // +BC
        float m_fDistanceFactor;                  // +C0
        float m_fPanFactor;                       // +C4
        float m_fMaxDistance;                     // +C8
        bool m_bUnusedFlag;                      // +CC, serialized; no runtime read observed
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZSoundVolumetricSource, 0xD0);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_lOutside, 0x30);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_mRoot, 0x38);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_vRootPosition, 0x5C);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_fFadeStart, 0x68);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_eSourceType, 0x78);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_lFadeStep, 0x80);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_fSecondLog, 0x90);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_bWriteAttenuation, 0x98);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_fTargetAttenuation, 0xA0);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_vHalfSize, 0xA4);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_bInsideEnabled, 0xB0);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_fInsideAttenuationDb, 0xB4);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_fFadeDuration, 0xB8);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_fReferenceDistance, 0xBC);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_fDistanceFactor, 0xC0);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_fPanFactor, 0xC4);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_fMaxDistance, 0xC8);
    RE_VERIFY_OFFSET(ZSoundVolumetricSource, m_bUnusedFlag, 0xCC);
}
