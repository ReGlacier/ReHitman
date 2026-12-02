#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Glacier
{
    class ZSNDOBJ;

    class ZAudioSourceGroup : public CBaseEvent<ZSNDOBJ>
    {
    public:
        DECLARE_ROUT_CLASS(ZAudioSourceGroup);

        ZAudioSourceGroup();
        ~ZAudioSourceGroup() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void CopyData(const ZEventBase* source) override;

        // PC serializes/copies this flag but neither initializes it nor gates Init on it.
        bool m_bGroupSources;
        RE_ADD_PADDING(3);
        REFTAB m_SourceGeoms;
    };
    RE_VERIFY_SIZE(ZAudioSourceGroup, 0x50);
    RE_VERIFY_OFFSET(ZAudioSourceGroup, m_bGroupSources, 0x30);
    RE_VERIFY_OFFSET(ZAudioSourceGroup, m_SourceGeoms, 0x34);
}
