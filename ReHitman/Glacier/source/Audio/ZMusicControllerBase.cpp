#include <Glacier/Audio/ZMusicControllerBase.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    ZMusicControllerBase::ZMusicControllerBase()
    {
        // PC 0x4CD650 registers the base subobject before derived construction.
        if (g_pSysInterface->m_pSoundDll)
            static_cast<ZSoundDllBase*>(g_pSysInterface->m_pSoundDll)->SetMusicController(this);
    }
    void ZMusicControllerBase::SetLocation(ZREF, bool) {}
}
