#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Glacier
{
    class ZLIST;

    class CCutSequenceEvent : public CBaseEvent<ZLIST>
    {
    public:
        STATIC_CLASS_VAR(CCutSequenceEvent, RTP::ZPropertyInfo, Info);

        void Init2() override;
        EEventPriority GetEventPriority() override;
        virtual int32_t GetTime();
        virtual void SetTime(int32_t time);
        virtual void Run(REFTAB* objects, REFTAB* secondaryObjects) = 0;
        virtual ZBaseGeom* FindObjectByName(REFTAB* objects, REFTAB* secondaryObjects, const char* name);
        virtual ZBaseGeom* FindObjectByRef(REFTAB* objects, ZREF reference);

        int32_t m_iTime;
        ZLIST* m_pCutSequenceObjects;
    };
    RE_VERIFY_SIZE(CCutSequenceEvent, 0x38);
    RE_VERIFY_OFFSET(CCutSequenceEvent, m_iTime, 0x30);
    RE_VERIFY_OFFSET(CCutSequenceEvent, m_pCutSequenceObjects, 0x34);
}
