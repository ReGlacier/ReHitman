#pragma once

#include <Glacier/Audio/ZAudioType.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/STLport.h>


namespace Glacier
{
    class ZSoundObject;
    struct ZPackedAudioController; // Opaque PC IAudioControllerType::ZPacked; no layout is invented here.
}

namespace Glacier::SoundObject
{
    // PC IAudioControllerType::ZUpdater ABI, base vtable 0x7864CC.
    struct ZUpdater
    {
        struct ZValues
        {
            void* m_pPacked;
            ZPackedAudioController* m_pPackedController;
            ZSoundObject* m_pSoundObject;
        };
        RE_VERIFY_SIZE(ZValues, 0xC);

        ZUpdater();
        virtual ~ZUpdater();
        virtual void PreInit();
        virtual void Init();
        virtual void Update();
        virtual void End();

        ZUpdater(const ZUpdater&) = delete;
        ZUpdater& operator=(const ZUpdater&) = delete;
        void SetEnabled(bool enabled);
        static int32_t EnabledCount();

        ZValues m_Values;
        int32_t m_Type; // PC numeric ZAudioControllerTypes::EType, 0 in base construction.
        bool m_Enabled;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_OFFSET(ZUpdater, m_Values, 0x4);
    RE_VERIFY_OFFSET(ZUpdater, m_Type, 0x10);
    RE_VERIFY_OFFSET(ZUpdater, m_Enabled, 0x14);
    RE_VERIFY_SIZE(ZUpdater, 0x18);

    struct ZControllerOwner
    {
        ZAudioTypeBase::ZPackedBase* m_pPackedAudioObject;
        stlp::vector<ZUpdater*> m_Controllers;
    };

    class ZControllers
    {
    public:
        ZControllers();
        ~ZControllers();
        void Clear();
        void EndEnabled();
        void CallEvent(void (ZUpdater::*event)());
        void Add(ZAudioTypeBase::ZPackedBase& packed, ZUpdater* updater);
        void CollectRemoved();
        void RemoveExcept(const ZAudioTypeBase::ZPackedBase& packed);
        bool Exists(ZAudioTypeBase::ZPackedBase& _packed) const;

        stlp::vector<ZControllerOwner*> m_Controllers;
        stlp::vector<ZControllerOwner*> m_RemoveThese;
    };

    RE_VERIFY_SIZE(ZControllerOwner, 0x10);
    RE_VERIFY_SIZE(ZControllers, 0x18);
}
