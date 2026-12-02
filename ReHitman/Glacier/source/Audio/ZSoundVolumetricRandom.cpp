#include <Glacier/Audio/ZSoundVolumetricRandom.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    namespace SoundVolumetricRandomProperties
    {
        static RTP::ZVirtualProperty<float> ScaleZ{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZSoundVolumetricRandom::GetScaleZ,
            .m_Set = &ZSoundVolumetricRandom::SetScaleZ};
        static RTP::ZVirtualProperty<float> ScaleY{
            .m_Node = {.m_Next = ScaleZ, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZSoundVolumetricRandom::GetScaleY,
            .m_Set = &ZSoundVolumetricRandom::SetScaleY};
        static RTP::ZVirtualProperty<float> ScaleX{
            .m_Node = {.m_Next = ScaleY, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
            .m_Get = &ZSoundVolumetricRandom::GetScaleX,
            .m_Set = &ZSoundVolumetricRandom::SetScaleX};
    }

    DEFINE_ROUT_CLASS_NAMED(ZSoundVolumetricRandom, ZSNDOBJ, SoundVolumetricRandom, 16, 0,
        0x80DDCC, SoundVolumetricRandomProperties::ScaleX, ZEventBase, nullptr);

    ZSoundVolumetricRandom::ZSoundVolumetricRandom()
    {
    }

    const RTP::ZPropertyInfo& ZSoundVolumetricRandom::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x547DC0
        return Info;
    }

    void ZSoundVolumetricRandom::Init()
    {
        // VERIFIED WITH PC AT 0x547C80
        GetGeom()->GetRootTM(m_mMat, m_vPos);
        m_bPending = true;
    }

    void ZSoundVolumetricRandom::FrameUpdate()
    {
        if (!g_pSysInterface->m_pSoundDll)
            return;

        auto* sound = static_cast<ZSNDOBJ*>(GetGeom())->GetSoundObject();
        if (sound && !(sound->m_lSoundFlags & 0x40u) && sound->m_eState == STATE_PLAYING)
        {
            m_bPending = true;
        }
        else if (m_bPending)
        {
            ZVector3 position = m_vPos;
            position.x = static_cast<float>(static_cast<double>(g_pSysInterface->FRand(nullptr, 0))
                * m_fScaleX + position.x - static_cast<double>(m_fScaleX) * 0.5);
            position.y = static_cast<float>(static_cast<double>(g_pSysInterface->FRand(nullptr, 0))
                * m_fScaleY + position.y - static_cast<double>(m_fScaleY) * 0.5);
            position.z = static_cast<float>(static_cast<double>(g_pSysInterface->FRand(nullptr, 0))
                * m_fScaleZ + position.z - static_cast<double>(m_fScaleZ) * 0.5);
            GetGeom()->SetMatPos(m_mMat, position);
            m_bPending = false;
        }
    }

    void ZSoundVolumetricRandom::GetScaleX(float& value)
    {
        // VERIFIED WITH PC AT 0x69FE60
        value = m_fScaleX;
    }

    void ZSoundVolumetricRandom::SetScaleX(const float& value)
    {
        // VERIFIED WITH PC AT 0x69FDB0
        m_fScaleX = value;
    }

    void ZSoundVolumetricRandom::GetScaleY(float& value)
    {
        // VERIFIED WITH PC AT 0x69FDC0
        value = m_fScaleY;
    }

    void ZSoundVolumetricRandom::SetScaleY(const float& value)
    {
        // VERIFIED WITH PC AT 0x69FDD0
        m_fScaleY = value;
    }

    void ZSoundVolumetricRandom::GetScaleZ(float& value)
    {
        // VERIFIED WITH PC AT 0x69FDE0
        value = m_fScaleZ;
    }

    void ZSoundVolumetricRandom::SetScaleZ(const float& value)
    {
        // VERIFIED WITH PC AT 0x69FDF0
        m_fScaleZ = value;
    }
}
