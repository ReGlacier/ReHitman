#pragma once

#include <Glacier/Audio/ZAudioType.h>
#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/STLport.h>


namespace Glacier
{
    enum EAudioOptions
    {
        GroupVolume = 0,
        Channels = 1,
        Last = 2,
    };

    class IAudioOptionParameters
    {
    };

    template <EAudioOptions Option>
    class TAudioOptionParameters;

    template <>
    class TAudioOptionParameters<GroupVolume> : public IAudioOptionParameters
    {
    public:
        TAudioOptionParameters();

        SSoundGroup* FindGroup(const char* pszName) const;
        void SetGroupVolume(const char* pszName, float fVolume);

    private:
        void FindAudioGroups();
        void CalculateValues(SSoundGroup* pGroup);
        void CalculateValuesRecursive(SSoundGroup* pGroup);
        SSoundGroup* ResolveGroup(uint32_t lOffset) const;
        const char* GetGroupName(const SSoundGroup* pGroup) const;

        stlp::vector<SSoundGroup*> m_pAudioGroups;
    };

    template <>
    class TAudioOptionParameters<Channels> : public IAudioOptionParameters
    {
    };

    class IAudioUserOptions
    {
    public:
        IAudioUserOptions();
        virtual ~IAudioUserOptions();

        TAudioOptionParameters<GroupVolume>& GetGroupVolumeParameters();
        void SetGroupVolume(const char* pszName, float fVolume);

    private:
        IAudioOptionParameters* m_OptionParameters[Last];
    };

    RE_VERIFY_SIZE(IAudioOptionParameters, 0x1);
    RE_VERIFY_SIZE(TAudioOptionParameters<GroupVolume>, 0xC);
    RE_VERIFY_SIZE(TAudioOptionParameters<Channels>, 0x1);
    RE_VERIFY_SIZE(IAudioUserOptions, 0xC);
}
