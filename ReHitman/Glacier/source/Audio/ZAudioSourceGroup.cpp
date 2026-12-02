#include <Glacier/Audio/ZAudioSourceGroup.h>
#include <Glacier/Audio/ZDllSound.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/REFTAB32.h>

namespace Glacier
{
    namespace SourceGroupProperties
    {
        static RTP::ZDataProperty<REFTAB> SourceGeoms{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZAudioSourceGroup, m_SourceGeoms)};

        static RTP::ZDataProperty<bool> GroupSources{
            .m_Node = {.m_Next = SourceGeoms, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZAudioSourceGroup, m_bGroupSources)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZAudioSourceGroup, ZSNDOBJ, Audio_GroupSources, 0, 0,
        0x8068F0, SourceGroupProperties::GroupSources, ZEventBase, nullptr);

    ZAudioSourceGroup::ZAudioSourceGroup() : m_SourceGeoms(10, 0)
    {
    }

    ZAudioSourceGroup::~ZAudioSourceGroup()
    {
        // VERIFIED WITH PC AT 0x549370
    }

    const RTP::ZPropertyInfo& ZAudioSourceGroup::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x5493D0
        return Info;
    }

    void ZAudioSourceGroup::CopyData(const ZEventBase* source)
    {
        // VERIFIED WITH PC AT 0x5493E0
        m_bGroupSources = static_cast<const ZAudioSourceGroup*>(source)->m_bGroupSources;
    }

    void ZAudioSourceGroup::Init()
    {
        // VERIFIED WITH PC AT 0x5493F0
        if (!g_pSysInterface->m_pSoundDll)
            return;

        REFTAB32 soundRefs;
        RefRun run;
        m_SourceGeoms.RunInitNxtRef(&run);
        for (auto reference = m_SourceGeoms.RunNxtRef(&run); run; reference = m_SourceGeoms.RunNxtRef(&run))
        {
            auto* geom = static_cast<ZSNDOBJ*>(ZGEOM::RefToPtr(reference));
            auto* sound = geom->GetSoundObject();
            const auto soundRef = g_pSysInterface->m_pSoundDll
                ? static_cast<ZSoundDllBase*>(g_pSysInterface->m_pSoundDll)->SPtrToRef(sound)
                : 0;
            soundRefs.Add(soundRef);
        }
        static_cast<ZDllSound*>(g_pSysInterface->m_pSoundDll)->GroupSounds(&soundRefs);
    }
}
