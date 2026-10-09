#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/ZSTL/TIMETYPE.h>

namespace Glacier
{
    class CHUNKFILE;
    struct ISerializerStream;

    struct SKey
    {
        int32_t lFrameNo;
    };
    RE_VERIFY_SIZE(SKey, 0x4);

    struct SFloatKey : SKey
    {
        float fVal;
    };
    RE_VERIFY_SIZE(SFloatKey, 0x8);

    struct SParamAnim
    {
        int32_t m_lKeySize;
        int32_t m_lId;
        SKey* m_pFirstKey;
        SKey* m_pLastKey;
        SKey* m_pZero;
        SKey* m_pOne;
    };
    RE_VERIFY_SIZE(SParamAnim, 0x18);

    struct SParamAnimFloat : SParamAnim
    {
        float fValue;
    };
    RE_VERIFY_SIZE(SParamAnimFloat, 0x1C);

    class ZRunParamAnim
    {
    public:
        ZRunParamAnim();
        virtual ~ZRunParamAnim();

        virtual bool Create(CHUNKFILE* pChunkFile, bool bLoop, float fFps);
        virtual void CreateAnims(CHUNKFILE* pChunkFile);
        virtual float Run(TIMETYPE time);
        virtual bool Key(int32_t id, float& value);

        bool LoadSave(ISerializerStream& stream, bool bSaving, CHUNKFILE* pChunkFile);
        float Length() const;

    protected:
        void CreateAnim(CHUNKFILE* pChunkFile, uint32_t childKind);
        void GetKeys(SParamAnim* pAnim);

    public:
        int32_t m_lStartFrameNo; // +0x04
        int32_t m_lEndFrameNo;   // +0x08
        REFTAB32 m_rtParamTab;   // +0x0C
        float m_fFps;            // +0xB8
        bool m_bLoop;            // +0xBC
        RE_ADD_PADDING(3);
        float m_fFrameNr;        // +0xC0
    };

    RE_VERIFY_SIZE(ZRunParamAnim, 0xC4);
    RE_VERIFY_OFFSET(ZRunParamAnim, m_lStartFrameNo, 0x04);
    RE_VERIFY_OFFSET(ZRunParamAnim, m_lEndFrameNo, 0x08);
    RE_VERIFY_OFFSET(ZRunParamAnim, m_rtParamTab, 0x0C);
    RE_VERIFY_OFFSET(ZRunParamAnim, m_fFps, 0xB8);
    RE_VERIFY_OFFSET(ZRunParamAnim, m_bLoop, 0xBC);
    RE_VERIFY_OFFSET(ZRunParamAnim, m_fFrameNr, 0xC0);
}
