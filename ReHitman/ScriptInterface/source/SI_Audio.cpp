#include <SI/SI_Audio.h>

#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Glacier
{
    int Audio__Playsound2D(int soundId)
    {
        if (!g_pSysInterface->m_pSoundDll)
            return 0;

        return g_pEngineData->m_pRoot->AddSound2d(soundId);
    }

    int Audio__Playsound3D(int soundId, ZREF object)
    {
        if (!g_pSysInterface->m_pSoundDll)
            return 0;

        auto* geom = ZGEOM::RefToPtr(object);
        if (!geom)
            return 0;

        auto* baseGeom = geom->BaseGeom();
        return baseGeom->ParentGroup()->AddSound3d(baseGeom->m_mMat.data, baseGeom->m_vPos.Get(), soundId, 0, 0, 0);
    }

    int Audio__Playlocaleresource2D(const char* name)
    {
        Resource resource;
        g_pEngineData->m_pLocaleResources->GetResource(name, &resource);
        return g_pEngineData->m_pRoot->AddSound2d(resource.GetSoundResourceId());
    }

    int Audio__Getlocaleresource(const char* name)
    {
        Resource resource;
        g_pEngineData->m_pLocaleResources->GetResource(name, &resource);
        return resource.GetSoundResourceId();
    }

    void Audio__Setnotifytarget(ZREF target, int soundObject)
    {
        if (auto* sound = g_pEngineData->SRefToPtr(soundObject))
            sound->AddNotifyTarget(target);
    }

    float Audio__Gettimeplayed(ZREF soundObject)
    {
        if (!g_pSysInterface->m_pSoundDll)
            return 0.0f;

        auto* sound = g_pEngineData->SRefToPtr(soundObject);
        if (!sound)
            return 0.0f;

        // PC 0x4FAAC0 wraps elapsed fixed-point ticks before converting to seconds.
        const auto* wave = sound->GetWave();
        const float duration = wave ? wave->m_fDuration : 0.0f;
        const auto latencyTicks = static_cast<uint32_t>(static_cast<int64_t>(sound->m_fLatency * 1024.0f));
        const auto elapsedTicks = static_cast<int32_t>(static_cast<uint32_t>(g_pSysInterface->m_fRealTime.secs)
            - latencyTicks - static_cast<uint32_t>(sound->m_fCreateTime.secs));
        return static_cast<float>(std::fmod(static_cast<double>(elapsedTicks) / 1024.0 + sound->m_fStartOffset, duration));
    }

    float Audio__Gettimeleft(ZREF soundObject)
    {
        if (!g_pSysInterface->m_pSoundDll)
            return 0.0f;

        auto* sound = g_pEngineData->SRefToPtr(soundObject);
        return sound ? sound->GetTimeLeft() : 0.0f;
    }

    void Audio__Stopsound(ZREF soundObject)
    {
        ZSoundObject::DestroyAndRelease(g_pEngineData->SRefToPtr(soundObject));
    }

    void Audio__Setvolume(ZREF soundObject, float volume)
    {
        if (auto* sound = g_pEngineData->SRefToPtr(soundObject))
        {
            // Native SetAbsVolume narrows to a signed byte before clamping.
            const auto value = static_cast<int8_t>(static_cast<int64_t>(volume));
            sound->m_iVolume = value > 100 ? 100 : (value < 0 ? 0 : value);
        }
    }

    ZREF Audio__Getsndobjsoundobjectref(ZREF object)
    {
        auto* soundGeom = ref_cast<ZSNDOBJ>(object);
        return soundGeom ? soundGeom->m_rZSoundRef : 0;
    }

    void Audio__Setsoundobjectautodelete(ZREF soundObject, bool autoDelete)
    {
        if (auto* sound = g_pEngineData->SRefToPtr(soundObject))
            sound->SetAutoDelete(autoDelete);
    }
}
