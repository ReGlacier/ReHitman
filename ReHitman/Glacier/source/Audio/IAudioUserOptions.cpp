#include <Glacier/Audio/IAudioUserOptions.h>

#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>
#include <cstring>


namespace Glacier
{
    namespace
    {
        ZDllSound* GetSoundDll()
        {
            return g_pSysInterface && g_pSysInterface->m_pSoundDll
                ? static_cast<ZDllSound*>(g_pSysInterface->m_pSoundDll)
                : nullptr;
        }
    }

    TAudioOptionParameters<GroupVolume>::TAudioOptionParameters()
    {
        FindAudioGroups();
    }

    SSoundGroup* TAudioOptionParameters<GroupVolume>::FindGroup(const char* pszName) const
    {
        for (SSoundGroup* pGroup : m_pAudioGroups)
        {
            if (std::strcmp(GetGroupName(pGroup), pszName) == 0)
                return pGroup;
        }
        return nullptr;
    }

    void TAudioOptionParameters<GroupVolume>::SetGroupVolume(const char* pszName, float fVolume)
    {
        SSoundGroup* pGroup = FindGroup(pszName);
        if (!pGroup)
            return;

        SSoundGroup::ZValues values = pGroup->m_Values;
        values.m_fVolumeAttenuation = fVolume;
        pGroup->m_Values = values;
        CalculateValues(pGroup);

        ZDllSound* pSoundDll = GetSoundDll();
        if (!pSoundDll || !pSoundDll->m_pPackedData)
            return;

        const uint32_t* pChildren = pGroup->m_Childs.m_lEntryOffset
            ? reinterpret_cast<const uint32_t*>(pSoundDll->m_pPackedData + pGroup->m_Childs.m_lEntryOffset)
            : nullptr;
        for (uint16_t i = 0; i < pGroup->m_Childs.m_lEntryCount; ++i)
            CalculateValuesRecursive(ResolveGroup(pChildren[i]));
    }

    void TAudioOptionParameters<GroupVolume>::FindAudioGroups()
    {
        ZDllSound* pSoundDll = GetSoundDll();
        if (!pSoundDll || !pSoundDll->m_pPackedData)
            return;

        const char* pData = pSoundDll->m_pPackedData;
        const uint32_t lTableOffset = *reinterpret_cast<const uint32_t*>(pData);
        const uint32_t lType = static_cast<uint32_t>(ZAudioTypes::Group);
        const uint32_t lCount = *reinterpret_cast<const uint32_t*>(pData + lTableOffset + 4 * (lType + 3));
        const uint32_t lEntriesOffset = *reinterpret_cast<const uint32_t*>(pData + lTableOffset + 112 + 4 * lType);
        const uint32_t* pEntries = reinterpret_cast<const uint32_t*>(pData + lEntriesOffset);

        for (uint32_t i = 0; i < lCount; ++i)
        {
            SSoundGroup* pGroup = ResolveGroup(pEntries[i]);
            if (pGroup && pGroup->m_bExposeToUser)
                m_pAudioGroups.push_back(pGroup);
        }
    }

    void TAudioOptionParameters<GroupVolume>::CalculateValues(SSoundGroup* pGroup)
    {
        if (!pGroup)
            return;

        pGroup->m_CalculatedValues = pGroup->m_Values;
        float fVolume = 1.0f;
        for (SSoundGroup* pCurrent = pGroup; pCurrent; pCurrent = ResolveGroup(pCurrent->m_MasterOffset))
            fVolume *= pCurrent->m_Values.m_fVolumeAttenuation;
        if (fVolume > 1.0f)
            fVolume = 1.0f;
        pGroup->m_CalculatedValues.m_fVolumeAttenuation = fVolume;

        if (pGroup->m_bUseMasterPitch)
        {
            float fPitch = 0.0f;
            for (SSoundGroup* pCurrent = pGroup; pCurrent; pCurrent = ResolveGroup(pCurrent->m_MasterOffset))
                fPitch += pCurrent->m_Values.m_fPitch;
            pGroup->m_CalculatedValues.m_fPitch = fPitch;
        }
    }

    void TAudioOptionParameters<GroupVolume>::CalculateValuesRecursive(SSoundGroup* pGroup)
    {
        if (!pGroup)
            return;

        CalculateValues(pGroup);
        ZDllSound* pSoundDll = GetSoundDll();
        if (!pSoundDll || !pSoundDll->m_pPackedData || !pGroup->m_Childs.m_lEntryOffset)
            return;

        const uint32_t* pChildren = reinterpret_cast<const uint32_t*>(
            pSoundDll->m_pPackedData + pGroup->m_Childs.m_lEntryOffset);
        for (uint16_t i = 0; i < pGroup->m_Childs.m_lEntryCount; ++i)
            CalculateValuesRecursive(ResolveGroup(pChildren[i]));
    }

    SSoundGroup* TAudioOptionParameters<GroupVolume>::ResolveGroup(uint32_t lOffset) const
    {
        ZDllSound* pSoundDll = GetSoundDll();
        if (!pSoundDll || !pSoundDll->m_pPackedData || !lOffset
            || lOffset + sizeof(SSoundGroup) > pSoundDll->m_lPackedDataSize)
            return nullptr;

        auto* pGroup = reinterpret_cast<SSoundGroup*>(pSoundDll->m_pPackedData + lOffset);
        return pGroup->m_Type == ZAudioTypes::Group ? pGroup : nullptr;
    }

    const char* TAudioOptionParameters<GroupVolume>::GetGroupName(const SSoundGroup* pGroup) const
    {
        ZDllSound* pSoundDll = GetSoundDll();
        return pSoundDll && pSoundDll->m_pPackedData && pGroup
            ? pSoundDll->m_pPackedData + pGroup->m_NameOffset
            : "";
    }

    IAudioUserOptions::IAudioUserOptions()
        : m_OptionParameters{
            ZUniMemory::New<TAudioOptionParameters<GroupVolume>>(),
            ZUniMemory::New<TAudioOptionParameters<Channels>>()
        }
    {
    }

    IAudioUserOptions::~IAudioUserOptions()
    {
        ZUniMemory::Delete(static_cast<TAudioOptionParameters<GroupVolume>*>(m_OptionParameters[GroupVolume]));
        ZUniMemory::Delete(static_cast<TAudioOptionParameters<Channels>*>(m_OptionParameters[Channels]));
    }

    TAudioOptionParameters<GroupVolume>& IAudioUserOptions::GetGroupVolumeParameters()
    {
        return *static_cast<TAudioOptionParameters<GroupVolume>*>(m_OptionParameters[GroupVolume]);
    }

    void IAudioUserOptions::SetGroupVolume(const char* pszName, float fVolume)
    {
        GetGroupVolumeParameters().SetGroupVolume(pszName, fVolume);
    }
}
