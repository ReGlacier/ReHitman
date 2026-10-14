#include <Glacier/Audio/ZGroupControlledUpdater.h>
#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>

#include <cstring>

namespace Glacier::SoundObject
{
    // PC 0x5A8010 copies the factory's bound owner/controller/sound after base registration.
    ZGroupControlledUpdater::ZGroupControlledUpdater(const ZValues& values)
    {
        m_Type = Type;
        m_Values = values;
    }

    // PC deleting destructor 0x5A8350 only invokes base cleanup 0x5A7EB0, then frees storage.
    ZGroupControlledUpdater::~ZGroupControlledUpdater() = default;

    // PC 0x5A9F90: playing flag gates release; state PLAYING independently gates registration.
    void ZGroupControlledUpdater::PreInit()
    {
        auto* soundDll = g_pSysInterface ? g_pSysInterface->GetSoundDll() : nullptr;
        auto* sound = m_Values.m_pSoundObject;
        if (!soundDll || !sound || !m_Values.m_pPackedController)
            return;

        ZPacked packed;
        memcpy(&packed, m_Values.m_pPackedController, sizeof(packed));
        const uint32_t offset = packed.m_lGroupOffset;
        auto* dll = static_cast<ZDllSound*>(soundDll);
        if (!dll->m_pPackedData || offset == 0 || offset > dll->m_lPackedDataSize
            || sizeof(SSoundGroup) > dll->m_lPackedDataSize - offset)
            return;

        auto* group = reinterpret_cast<SSoundGroup*>(dll->m_pPackedData + offset);
        if (group == sound->m_pGroup)
            return;

        if (sound->m_pGroup && sound->IsPlaying())
            dll->ReleaseGroupChannel(*sound->m_pGroup, sound->m_lKey);
        if (sound->m_eState == STATE_PLAYING)
        {
            const SREF reference = sound->m_lKey;
            dll->RegisterGroupSound(*group, *sound);
            // Channel rejection may already have released an auto-delete source and this updater.
            if (dll->SRefToPtr(reference) != sound)
                return;
        }
        sound->m_pGroup = group;
    }

    ZUpdater* CreateSupportedControllerUpdater(int32_t type, const ZUpdater::ZValues& values)
    {
        if (type == ZGroupControlledUpdater::Type)
            return ZUniMemory::New<ZGroupControlledUpdater>(values); // PC factory 0x5A7FB0.

        // TODO: Finish me after remaining concrete PC controller factories reversed
        return nullptr;
    }
}
