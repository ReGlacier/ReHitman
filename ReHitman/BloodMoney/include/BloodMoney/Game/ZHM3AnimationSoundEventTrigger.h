#pragma once
#include <Glacier/ZSTL/ZStackArray.h>
#include <Glacier/IK/ZLNKWHANDS.h>

namespace Hitman
{
    struct ZHM3AnimationSoundEventTrigger
    {
        struct SSoundEvent
        {
            uint32_t m_eAudioType;
            uint32_t m_eAudioEvent;
            Glacier::ZLNKWHANDS* m_pCharacter;
        };
        void AddSoundEvent(float phase, Glacier::ZLNKWHANDS* character, uint32_t type, uint32_t event)
        {
            SSoundEvent sound{type, event, character};
            m_SoundEvents.Add(&sound, phase);
        }
        void Clear() { m_SoundEvents.Clear(); }
        void TriggerSoundEvent(const SSoundEvent& sound)
        { sound.m_pCharacter->PlaySpeech(sound.m_eAudioType, sound.m_eAudioEvent, true); }
        void Update(float phase)
        {
            if (m_SoundEvents.Count() && phase >= m_SoundEvents.GetSortValue(m_SoundEvents.Count() - 1))
                TriggerSoundEvent(m_SoundEvents.Pop());
        }
        Glacier::ZStackArrayInsert<5, SSoundEvent, float> m_SoundEvents;
    };
    RE_VERIFY_SIZE(ZHM3AnimationSoundEventTrigger::SSoundEvent, 0xC);
    RE_VERIFY_SIZE(ZHM3AnimationSoundEventTrigger, 0x54);
}
