#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/Runtime/Macro.h>

namespace Glacier
{
    class ZSoundVolumetricRandom : public CBaseEvent<ZSNDOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZSoundVolumetricRandom);

        ZSoundVolumetricRandom();
        ~ZSoundVolumetricRandom() override = default;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void FrameUpdate() override;

        void GetScaleX(float& value);
        void SetScaleX(const float& value);
        void GetScaleY(float& value);
        void SetScaleY(const float& value);
        void GetScaleZ(float& value);
        void SetScaleZ(const float& value);

        ZMat3x3 m_mMat;
        ZVector3 m_vPos;
        bool m_bPending;
        RE_ADD_PADDING(3);
        float m_fScaleX;
        float m_fScaleY;
        float m_fScaleZ;
    };
    RE_VERIFY_SIZE(ZSoundVolumetricRandom, 0x70);
    RE_VERIFY_OFFSET(ZSoundVolumetricRandom, m_mMat, 0x30);
    RE_VERIFY_OFFSET(ZSoundVolumetricRandom, m_vPos, 0x54);
    RE_VERIFY_OFFSET(ZSoundVolumetricRandom, m_bPending, 0x60);
    RE_VERIFY_OFFSET(ZSoundVolumetricRandom, m_fScaleX, 0x64);
    RE_VERIFY_OFFSET(ZSoundVolumetricRandom, m_fScaleY, 0x68);
    RE_VERIFY_OFFSET(ZSoundVolumetricRandom, m_fScaleZ, 0x6C);
}
