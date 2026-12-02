#pragma once

#include <Glacier/EventBase/CCutSequenceEvent.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/ZSTL/ZRTStringObject.h>

namespace Glacier
{
    class CCutSequenceCommand : public CCutSequenceEvent
    {
    public:
        DECLARE_ROUT_CLASS(CCutSequenceCommand);
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Run(REFTAB* objects, REFTAB* secondaryObjects) override;

        ZMsg m_Command;
        ZGEOMREF m_rObject;
        ZRTString m_sObject;
        ZRTString m_sSceneVariable;
        int32_t m_iData;
    };
    RE_VERIFY_SIZE(CCutSequenceCommand, 0x4C);
    RE_VERIFY_OFFSET(CCutSequenceCommand, m_Command, 0x38);
    RE_VERIFY_OFFSET(CCutSequenceCommand, m_rObject, 0x3C);
    RE_VERIFY_OFFSET(CCutSequenceCommand, m_sObject, 0x40);
    RE_VERIFY_OFFSET(CCutSequenceCommand, m_sSceneVariable, 0x44);
    RE_VERIFY_OFFSET(CCutSequenceCommand, m_iData, 0x48);

    class CExternCutSequenceCommand : public CCutSequenceCommand
    {
    public:
        DECLARE_ROUT_CLASS(CExternCutSequenceCommand);
        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Init2() override;

        ZGEOMREF m_rCutSequenceList;
    };
    RE_VERIFY_SIZE(CExternCutSequenceCommand, 0x50);
    RE_VERIFY_OFFSET(CExternCutSequenceCommand, m_rCutSequenceList, 0x4C);

    class CCutSequenceShowHide : public CCutSequenceEvent
    {
    public:
        DECLARE_ROUT_CLASS(CCutSequenceShowHide);
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Run(REFTAB* objects, REFTAB* secondaryObjects) override;

        ZGEOMREF m_rObject;
        bool m_bHide;
        ZRTString m_sObject;
    };
    RE_VERIFY_SIZE(CCutSequenceShowHide, 0x44);
    RE_VERIFY_OFFSET(CCutSequenceShowHide, m_rObject, 0x38);
    RE_VERIFY_OFFSET(CCutSequenceShowHide, m_bHide, 0x3C);
    RE_VERIFY_OFFSET(CCutSequenceShowHide, m_sObject, 0x40);

    class CCutsequenceShowSubtitle : public CCutSequenceEvent
    {
    public:
        DECLARE_ROUT_CLASS(CCutsequenceShowSubtitle);
        const RTP::ZPropertyInfo& GetProperties() const override;
        void Run(REFTAB* objects, REFTAB* secondaryObjects) override;

        ZRTString m_sSubtitle;
        int32_t m_iDuration;
    };
    RE_VERIFY_SIZE(CCutsequenceShowSubtitle, 0x40);
    RE_VERIFY_OFFSET(CCutsequenceShowSubtitle, m_sSubtitle, 0x38);
    RE_VERIFY_OFFSET(CCutsequenceShowSubtitle, m_iDuration, 0x3C);

    class ZCutSeqDeleteObj : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZCutSeqDeleteObj);
        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        int Command(ZMSGID command, ZDATA data) override;

        ZMSGID m_msgDeleteObject;
        bool m_bDeleteObject;
    };
    RE_VERIFY_SIZE(ZCutSeqDeleteObj, 0x34);
    RE_VERIFY_OFFSET(ZCutSeqDeleteObj, m_msgDeleteObject, 0x30);
    RE_VERIFY_OFFSET(ZCutSeqDeleteObj, m_bDeleteObject, 0x32);

    class ZCutSeqBlood : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZCutSeqBlood);
        const RTP::ZPropertyInfo& GetProperties() const override;
    };
    RE_VERIFY_SIZE(ZCutSeqBlood, 0x30);

    class ZCutPushSceneOnKeyStart : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZCutPushSceneOnKeyStart);
        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        void FrameUpdate() override;

        ZRTString m_sScene;
    };
    RE_VERIFY_SIZE(ZCutPushSceneOnKeyStart, 0x34);
    RE_VERIFY_OFFSET(ZCutPushSceneOnKeyStart, m_sScene, 0x30);
}
