#include <Glacier/Vehicle/BaseMover.h>
#include <Glacier/Vehicle/ZVehicle.h>
#include <Glacier/Audio/ZSoundObject.h>

namespace Glacier
{
    // PC 0x5980F0 (shared tail reached by PathMover::Continue_).
    void ZBaseMoverAudio::PlaySound_Running()
    {
        if (m_pAudio_IsRunnin)
            return;

        if (m_pAudio_Running)
            m_pAudio_Running->Start();
        else
            m_pAudio_Running = m_pVehicle->m_SoundDef.PlaySoundNow(1, m_pVehicle, nullptr);

        if (m_pAudio_Running)
        {
            m_pAudio_Running->SetFadeIn(0.2f, 0.0f, 1.0f);
            m_pAudio_IsRunnin = true;
        }
    }

    // PC 0x5981A0.
    void ZBaseMoverAudio::PlaySound_Stop()
    {
        if (m_pAudio_IsRunnin)
        {
            if (m_pAudio_Running->IsPlaying())
                m_pAudio_Running->SetFadeOut(0.3f, 0.0f, 0.0f);
            m_pAudio_IsRunnin = false;
        }
        m_pVehicle->m_SoundDef.PlaySoundNow(2, m_pVehicle, nullptr);
    }
}
