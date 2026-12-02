#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/ZSTL/REFTAB32.h>

namespace Glacier
{
    struct SCutSequenceObjectData
    {
        const char* GetAnimationName(unsigned int index) const;
        ZREF GetPosition(unsigned int index) const;

        const char* m_Name;
        bool m_HasPosition;
        ZREF m_Position;
        ZREF m_HandObject;
        const char* m_AnimationNames;
        float m_StartFrame;
        float m_EndFrame;
        bool m_KeepEndPosition;
        bool m_HasFrameRange;
        bool m_InstantDeath;
        bool m_HideItems;
        bool m_HasAnimation;
        REFTAB32 m_Positions;
        uint8_t m_AnimationIndex;
        float m_AnimationEndFrame;
    };
    RE_VERIFY_SIZE(SCutSequenceObjectData, 0xD8);
    RE_VERIFY_OFFSET(SCutSequenceObjectData, m_Positions, 0x24);
    RE_VERIFY_OFFSET(SCutSequenceObjectData, m_AnimationIndex, 0xD0);
    RE_VERIFY_OFFSET(SCutSequenceObjectData, m_AnimationEndFrame, 0xD4);

    struct SCutSequenceInfoRequest
    {
        const char* m_Name;
        SCutSequenceObjectData* m_Data;
    };
    RE_VERIFY_SIZE(SCutSequenceInfoRequest, 8);

    class CCutSequenceInfo : public CBaseEvent<ZLIST>
    {
    public:
        DECLARE_ROUT_CLASS(CCutSequenceInfo);
        CCutSequenceInfo();
        const RTP::ZPropertyInfo& GetProperties() const override;
        bool PostLoad(ISerializerStream& stream) override;
        void Init() override;
        int Command(ZMSGID command, ZDATA data) override;
        void RefreshData();

        SCutSequenceObjectData m_Data;
        ZMSGID m_msgRequestInfo;
        ZFILENAME m_Name;
        ZGEOMREF m_Position;
        REFTAB32 m_Positions;
        ZFILENAME m_AnimationNames;
        float m_StartFrame;
        float m_EndFrame;
        ZGEOMREF m_HandObject;
        bool m_InstantDeath;
        bool m_KeepEndPosition;
        bool m_HideItems;
    };
    RE_VERIFY_SIZE(CCutSequenceInfo, 0x1D4);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_Data, 0x30);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_msgRequestInfo, 0x108);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_Name, 0x10C);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_Position, 0x110);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_Positions, 0x114);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_AnimationNames, 0x1C0);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_StartFrame, 0x1C4);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_EndFrame, 0x1C8);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_HandObject, 0x1CC);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_InstantDeath, 0x1D0);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_KeepEndPosition, 0x1D1);
    RE_VERIFY_OFFSET(CCutSequenceInfo, m_HideItems, 0x1D2);
}
