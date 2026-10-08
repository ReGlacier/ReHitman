#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <Glacier/ZSTL/ZRTStringObject.h>
#include <Glacier/ZSTL/ZStackArray.h>
#include <Glacier/ZMessageResolver.h>
#include <cstdint>

namespace Glacier
{
    class ZPostFilter;

    enum ZPostFilterPriority : int32_t
    {
        SCENE = 0,
        SCENEEFFECT = 1,
        CAMERA = 2,
        CAMERAEFFECT = 3,
    };

    struct ZPostFilterData
    {
        float m_fLastBlendAmountLastBuffer;
        float m_fLastBlendAmountFrameBuffer;
        float m_fLastBlurriness;
        float m_fDepthBlurriness;
        float m_fLastBlendAngleX;
        float m_fLastBlendAngleY;
        float m_fLastBlendZoomX;
        float m_fLastBlendZoomY;
        float m_fFinishBlendAmount;
        float m_fFinishBlurriness;
        float m_fFinishSelectAmount;
        float m_fColorOffsets[3][2];
        float m_fNoiseScale;
        float m_fNoiseMin;
        float m_fNoiseMax;
        float m_fNoiseColor[3];
        float m_fBloomAmount;
        float m_fBloomBlurriness;
        uint16_t m_PalettesUsed[37];
        uint16_t m_Align32;
    };
    RE_VERIFY_SIZE(ZPostFilterData, 0xB0);

    struct ZPostFilterInfo
    {
        float m_fValue;
        float m_fBuf1Blend;
        float m_fBuf2Blend;
        float m_fLastBlend;
        float m_fFinishBlend;
        float m_fDepthBlend;
        float m_fColorOffsetsBlend;
        float m_fNoiseBlend;
        float m_fBloomBlend;
        ZPostFilterPriority m_Priority;
        ZPostFilterData* m_pData;

        ZPostFilterInfo();
        void SetBlendValue(float fBlend);
    };
    RE_VERIFY_SIZE(ZPostFilterInfo, 0x2C);

    struct ZPostFilterBoxEntry
    {
        ZREF m_rPostFilter;
        ZREF m_rReference;
        ZREF m_rGeom;
        ZVector3 m_vSize;
        ZVector3 m_vInnerSize;
        ZVector3 m_vOuterSize;
        uint32_t m_rPrim;
        ZPostFilterData* m_pData;
        uint8_t m_Priority;
        uint8_t m_bEndMarker;
        uint8_t m_bActive;
        uint8_t m_bDeleted;
        ZVector3 m_vOldReference;
    };
    RE_VERIFY_SIZE(ZPostFilterBoxEntry, 0x48);

    struct PostFilterAnim_Data
    {
        uint32_t m_lFrames;
    };
    RE_VERIFY_SIZE(PostFilterAnim_Data, 0x4);

    struct PostFilterAnim_BufferData : PostFilterAnim_Data
    {
        uint16_t m_PalettesUsed[9];
        uint16_t m_Dummy;

        void CopyToPostFilter(ZPostFilterData* pData, uint32_t lOffset) const;
    };
    RE_VERIFY_SIZE(PostFilterAnim_BufferData, 0x18);

    struct PostFilterAnim_DepthData : PostFilterAnim_Data
    {
        float m_fDepthBlurriness;
        uint16_t m_PaletteUsed;
        uint16_t m_Dummy;

        void CopyToPostFilter(ZPostFilterData* pData) const;
    };
    RE_VERIFY_SIZE(PostFilterAnim_DepthData, 0xC);

    struct PostFilterAnim_LastData : PostFilterAnim_Data
    {
        float m_fLastBlendAmountLastBuffer;
        float m_fLastBlendAmountFrameBuffer;
        float m_fLastBlurriness;
        float m_fLastBlendAngleX;
        float m_fLastBlendAngleY;
        float m_fLastBlendZoomX;
        float m_fLastBlendZoomY;
        uint16_t m_PalettesUsed[9];
        uint16_t m_Dummy;

        void CopyToPostFilter(ZPostFilterData* pData) const;
    };
    RE_VERIFY_SIZE(PostFilterAnim_LastData, 0x34);

    struct PostFilterAnim_FinishData : PostFilterAnim_Data
    {
        float m_fFinishBlendAmount;
        float m_fFinishBlurriness;
        float m_fFinishSelectAmount;
        uint16_t m_PalettesUsed[9];
        uint16_t m_Dummy;

        void CopyToPostFilter(ZPostFilterData* pData) const;
    };
    RE_VERIFY_SIZE(PostFilterAnim_FinishData, 0x24);

    struct PostFilterAnim_ColorOffsetData : PostFilterAnim_Data
    {
        float m_fColorOffsets[3][2];

        void CopyToPostFilter(ZPostFilterData* pData) const;
    };
    RE_VERIFY_SIZE(PostFilterAnim_ColorOffsetData, 0x1C);

    struct PostFilterAnim_NoiseData : PostFilterAnim_Data
    {
        float m_fNoiseScale;
        float m_fNoiseMin;
        float m_fNoiseMax;
        float m_fNoiseColor[3];

        void CopyToPostFilter(ZPostFilterData* pData) const;
    };
    RE_VERIFY_SIZE(PostFilterAnim_NoiseData, 0x1C);

    struct PostFilterAnim_BloomData : PostFilterAnim_Data
    {
        float m_fBloomAmount;
        float m_fBloomBlurriness;

        void CopyToPostFilter(ZPostFilterData* pData) const;
    };
    RE_VERIFY_SIZE(PostFilterAnim_BloomData, 0xC);

    struct PostFilterAnim_FilterFrames
    {
        uint32_t lPrimBuffer1;
        uint32_t lPrimBuffer2;
        uint32_t lPrimDepth;
        uint32_t lPrimLast;
        uint32_t lPrimFinish;
        uint32_t lPrimColorOffsets;
        uint32_t lPrimNoise;
        uint32_t lPrimBloom;
    };
    RE_VERIFY_SIZE(PostFilterAnim_FilterFrames, 0x20);

    class ZPostFilterEvent : public CBaseEvent<ZCAMERA>
    {
    public:
        DECLARE_ROUT_CLASS(ZPostFilterEvent, ZCAMERA, PostFilter, 0x220, 0);

        STATIC_CLASS_VAR(ZPostFilterEvent, uint16_t*, m_pPostFilterPalettes);
        STATIC_CLASS_VAR(ZPostFilterEvent, uint16_t, m_lLowestPriority);
        STATIC_CLASS_VAR(ZPostFilterEvent, uint8_t*, m_pRevLookup);

        ZPostFilterEvent();
        ~ZPostFilterEvent() override = default;

        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void PostInit() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;
        void End() override;

    public:
        static void UnpackPalette(uint16_t lPalette, uint8_t* pOutput);
        static uint16_t GetCachePalette(uint16_t lPalette);
        float BlendPalettes(uint32_t lPriority, uint32_t lPaletteOffset, uint8_t* pOutput, uint32_t lBlendOffset);
        float BlendZPalette(uint32_t lPriority, uint8_t* pOutput, float& fValue);
        void MixPalettes();
        void SetLowestPriority();
        void GetiPrim(uint32_t& value);
        void SetiPrim(const uint32_t& value);

        ZPostFilter* m_pPostFilter;
        ZPostFilterData* m_pPostFilterData;
        ZStackArray<32, ZPostFilterInfo*> m_PostFiltersToMix;
    };
    RE_VERIFY_SIZE(ZPostFilterEvent, 0xBC);
    RE_VERIFY_OFFSET(ZPostFilterEvent, m_pPostFilter, 0x30);
    RE_VERIFY_OFFSET(ZPostFilterEvent, m_pPostFilterData, 0x34);
    RE_VERIFY_OFFSET(ZPostFilterEvent, m_PostFiltersToMix, 0x38);

    class ZPostFilterSetEvent : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZPostFilterSetEvent, ZGEOM, PostFilterSet, 32, -1);

        ZPostFilterSetEvent();
        ~ZPostFilterSetEvent() override = default;

        void PostSave(ISerializerStream& stream) override;
        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void PostInit() override;
        int Command(ZMSGID command, ZDATA data) override;
        void End() override;

        void GetPriority(ZPostFilterPriority& value);
        void SetPriority(const ZPostFilterPriority& value);
        void GetfPriorityBlend(float& value);
        void SetfPriorityBlend(const float& value);
        void GetiPrim(int32_t& value);
        void SetiPrim(const int32_t& value);
        void GetfBlend(float& value);
        void SetfBlend(const float& value);

    public:
        void SendUpdate();

        int32_t m_iPrim;
        ZPostFilterInfo m_PostFilterInfo;
        ZREF m_rPostFilter;
    };
    RE_VERIFY_SIZE(ZPostFilterSetEvent, 0x64);
    RE_VERIFY_OFFSET(ZPostFilterSetEvent, m_iPrim, 0x30);
    RE_VERIFY_OFFSET(ZPostFilterSetEvent, m_PostFilterInfo, 0x34);
    RE_VERIFY_OFFSET(ZPostFilterSetEvent, m_rPostFilter, 0x60);

    class ZPostFilterCollectionEvent : public CBaseEvent<ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZPostFilterCollectionEvent, ZGEOM, PostFilterCollection, 0, 0);

        ZPostFilterCollectionEvent();
        ~ZPostFilterCollectionEvent() override = default;

        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;

        uint32_t GetPostfilterIndex(int32_t index) const;

    public:
        REFTAB32 m_PostfilterIndices;
        ZREF m_rPostFilter;
        ZRTString m_szPostFilters;
        int32_t m_PrimIndex;
    };
    RE_VERIFY_SIZE(ZPostFilterCollectionEvent, 0xE8);
    RE_VERIFY_OFFSET(ZPostFilterCollectionEvent, m_PostfilterIndices, 0x30);
    RE_VERIFY_OFFSET(ZPostFilterCollectionEvent, m_rPostFilter, 0xDC);
    RE_VERIFY_OFFSET(ZPostFilterCollectionEvent, m_szPostFilters, 0xE0);
    RE_VERIFY_OFFSET(ZPostFilterCollectionEvent, m_PrimIndex, 0xE4);

    class ZPostFilterBoxEvent : public CBaseEvent<ZGEOM>
    {
    public:
        using EPriority = ZPostFilterPriority;

        DECLARE_ROUT_CLASS(ZPostFilterBoxEvent, ZGEOM, PostFilterBox, 16, -1);

        ZPostFilterBoxEvent();
        ~ZPostFilterBoxEvent() override = default;

        void PostSave(ISerializerStream& stream) override;
        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void PostInit() override;
        void Reset() override;
        void FrameUpdate() override;
        void End() override;

    public:
        void InitPostFilterInfos();
        void InitBoxes();
        bool UpdateBox(ZGEOM* pPostFilter, uint32_t lPass, ZVector3& vPosition, ZPostFilterBoxEntry* pEntry);

        ZPostFilterBoxEntry* m_pPostFilterBoxes;
        ZPostFilterBoxEntry* m_ActiveBoxes[4];
        ZPostFilterInfo m_PostFilterInfo[4];
        ZREF m_rCutSeqReference;
        ZREF m_rPostFilter2;
        ZREF m_rReferenceObject2;
        ZREF m_rPostFilter;
        ZREF m_rReferenceObject;
        ZREF m_rLookAtObject;
        ZRTString m_rPostfilterName;
        EPriority m_ePriority;
        bool m_bBuf1Enabled;
        bool m_bBuf2Enabled;
        bool m_bZEnabled;
        bool m_bLastEnabled;
        bool m_bFinishEnabled;
        bool m_bOffsetEnabled;
        bool m_bNoiseEnabled;
        bool m_bBloomEnabled;
        int32_t m_lDefaultPalette;
    };
    RE_VERIFY_SIZE(ZPostFilterBoxEvent, 0x120);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_pPostFilterBoxes, 0x30);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_ActiveBoxes, 0x34);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_PostFilterInfo, 0x44);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_rCutSeqReference, 0xF4);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_rPostFilter2, 0xF8);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_rReferenceObject2, 0xFC);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_rPostFilter, 0x100);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_rReferenceObject, 0x104);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_rLookAtObject, 0x108);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_rPostfilterName, 0x10C);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_ePriority, 0x110);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_bBuf1Enabled, 0x114);
    RE_VERIFY_OFFSET(ZPostFilterBoxEvent, m_lDefaultPalette, 0x11C);

    class ZPostFilterAnimEvent : public CBaseEvent<ZGEOM>
    {
    public:
        using EPriority = ZPostFilterPriority;

        struct FrameInfo
        {
            STATIC_CLASS_VAR(FrameInfo, RTP::ZPropertyInfo, Properties);

            FrameInfo();
            const RTP::ZPropertyInfo& GetProperties() const;
            void Seek(float fFrame, const PostFilterAnim_Data* pData, uint32_t lStride);

            TIMETYPE m_tStartFrame;
            uint16_t m_iFrame;
            uint16_t m_iLastFrame;
            float m_fCurFrame;
            bool m_bLooped;
            RE_ADD_PADDING(3);
        };
        RE_VERIFY_SIZE(FrameInfo, 0x10);

        struct FilterFrames
        {
            PostFilterAnim_BufferData* pBuffer1;
            PostFilterAnim_BufferData* pBuffer2;
            PostFilterAnim_DepthData* pDepth;
            PostFilterAnim_LastData* pLast;
            PostFilterAnim_FinishData* pFinish;
            PostFilterAnim_ColorOffsetData* pColorOffsets;
            PostFilterAnim_NoiseData* pNoise;
            PostFilterAnim_BloomData* pBloom;
        };
        RE_VERIFY_SIZE(FilterFrames, 0x20);

        DECLARE_ROUT_CLASS(ZPostFilterAnimEvent, ZGEOM, PostFilterAnim, 32, -1);

        ZPostFilterAnimEvent();
        ~ZPostFilterAnimEvent() override = default;

        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        EEventPriority GetEventPriority() override;
        void Init() override;
        void PostInit() override;
        void FrameUpdate() override;
        int Command(ZMSGID command, ZDATA data) override;
        void End() override;

        void Seek(float fPosition);
        float GetPosition() const;
        void ActivatePostFilterAnim();
        void PausePostFilterAnim();
        void StopPostFilterAnim();
        float FindLength() const;
        float FindLength(const PostFilterAnim_Data* pData, uint32_t lStride) const;
        void SetFramesPerSecond(float fFramesPerSecond);
        float GetFramesPerSecond() const;
        void ActivateAnim();
        bool MoveForward(FrameInfo& info, const PostFilterAnim_Data* pData, uint32_t lStride);

    public:
        void ForceUpdatePostFilter(ZMSGID command);

        ZPostFilterInfo m_PostFilterInfo[2];
        ZREF m_rPostFilter;
        FilterFrames m_PostFilterFrames;
        ZRTString m_szPostFilters;
        EPriority m_ePriorityEd;
        bool m_bAutoStart;
        bool m_bLoop;
        bool m_bDelete;
        RE_ADD_PADDING(1);
        float m_fFPS;
        ZMSGID m_msgActivate;
        RE_ADD_PADDING(2);
        uint32_t m_lFilterFrames;
        ZPostFilterPriority m_ePriority;
        FrameInfo m_Buf1;
        FrameInfo m_Buf2;
        FrameInfo m_Last;
        FrameInfo m_Finish;
        FrameInfo m_Depth;
        FrameInfo m_ColorOffsets;
        FrameInfo m_Noise;
        FrameInfo m_Bloom;
        ZPostFilterData m_PostFilterData[2];
    };
    RE_VERIFY_SIZE(ZPostFilterAnimEvent, 0x2A8);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_PostFilterInfo, 0x30);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_rPostFilter, 0x88);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_PostFilterFrames, 0x8C);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_szPostFilters, 0xAC);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_ePriorityEd, 0xB0);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_bAutoStart, 0xB4);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_fFPS, 0xB8);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_msgActivate, 0xBC);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_lFilterFrames, 0xC0);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_ePriority, 0xC4);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_Buf1, 0xC8);
    RE_VERIFY_OFFSET(ZPostFilterAnimEvent, m_PostFilterData, 0x148);

    class ZCutSequencePostFilterCollectionEvent : public CBaseEvent<ZCAMERA>
    {
    public:
        DECLARE_ROUT_CLASS(ZCutSequencePostFilterCollectionEvent, ZCAMERA, CutSequencePostFilterCollection, 0, 0);

        ZCutSequencePostFilterCollectionEvent();
        ~ZCutSequencePostFilterCollectionEvent() override = default;

        bool PostLoad(ISerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;

        uint32_t GetPostfilterIndex(int32_t index) const;

    public:
        REFTAB32 m_PostfilterIndices;
        int32_t m_PrimIndex;
    };
    RE_VERIFY_SIZE(ZCutSequencePostFilterCollectionEvent, 0xE0);
    RE_VERIFY_OFFSET(ZCutSequencePostFilterCollectionEvent, m_PostfilterIndices, 0x30);
    RE_VERIFY_OFFSET(ZCutSequencePostFilterCollectionEvent, m_PrimIndex, 0xDC);
}
