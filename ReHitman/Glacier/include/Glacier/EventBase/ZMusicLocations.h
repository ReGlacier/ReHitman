#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB32.h>

namespace Glacier
{
    class ZMusicLocations : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZMusicLocations);

        ZMusicLocations();
        ~ZMusicLocations() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void PostInit() override;
        void FrameUpdate() override;

        // Returns whether to stop this frame's native volume traversal.
        bool UpdateLocation(ZGEOM* volume);

        REFTAB32 m_Objects;
        uint32_t m_lMusicId;
        REFTAB* m_pVolumes;
        bool m_bInside;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZMusicLocations, 0xE8);
    RE_VERIFY_OFFSET(ZMusicLocations, m_Objects, 0x30);
    RE_VERIFY_OFFSET(ZMusicLocations, m_lMusicId, 0xDC);
    RE_VERIFY_OFFSET(ZMusicLocations, m_pVolumes, 0xE0);
    RE_VERIFY_OFFSET(ZMusicLocations, m_bInside, 0xE4);
}
