#include <Glacier/EventBase/PostFilter.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Render/Draw/IDraw.h>
#include <Glacier/Render/PostFilter/ZPostFilter.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace Glacier
{
    namespace
    {
        constexpr uint32_t kPaletteCount = 37;
        constexpr uint32_t kPaletteSize = 256;
        constexpr uint16_t kNoPalette = 0xFFFF;

        struct PaletteCacheEntry
        {
            float m_fWeight;
            uint16_t m_lUseCount;
            uint16_t m_lSourcePalette;
        };
        RE_VERIFY_SIZE(PaletteCacheEntry, 8);

        PaletteCacheEntry g_PaletteCache[kPaletteCount]{};
        uint8_t g_PaletteData[kPaletteCount][kPaletteSize]{};

        ZMessageResolver g_msgUpdatePostFilter{"UpdatePostFilter"};
        ZMessageResolver g_msgPause{"Pause"};
        ZMessageResolver g_msgSetBlendValue{"SetBlendValue"};
        ZMessageResolver g_msgSetPriorityBlendValue{"SetPriorityBlendValue"};
        ZMessageResolver g_msgStopPostFilterAnim{"StopPostFilterAnim"};
        ZMessageResolver g_msgForceUpdatePostFilter{"ForceUpdatePostFilter"};

        bool PostFiltersEnabled()
        {
            return (g_pGameData && g_pGameData->IsFrontEnd()) || (g_pRenderDll && g_pRenderDll->m_fPostFilterLOD != 0.0f);
        }

        void SendPostFilterUpdate(ZREF rTarget, ZPostFilterInfo& info)
        {
            if (ZGEOM* pTarget = ZGEOM::RefToPtr(rTarget))
            {
                ZASSERT(g_msgUpdatePostFilter);
                pTarget->SendCommand(static_cast<ZMSGID>(g_msgUpdatePostFilter), &info, nullptr);
            }
        }

        ZEnumEntry g_PostFilterPriorityEntries[] = {
            {nullptr, SCENE, "SCENE"},
            {&g_PostFilterPriorityEntries[0], SCENEEFFECT, "SCENEEFFECT"},
            {&g_PostFilterPriorityEntries[1], CAMERA, "CAMERA"},
            {&g_PostFilterPriorityEntries[2], CAMERAEFFECT, "CAMERAEFFECT"},
        };
        ZEnumInfo g_PostFilterPriorityInfo{&g_PostFilterPriorityEntries[3], "ZPostFilterPriority", sizeof(ZPostFilterPriority)};

        void LoadFrameInfoProperty(
            RTP::ZDataProperty<ZPostFilterAnimEvent::FrameInfo>* pProperty,
            ISerializerStream& stream,
            ZSerializableBase& object)
        {
            const uintptr_t offset = reinterpret_cast<uintptr_t>(pProperty->m_Offset);
            auto& value = *reinterpret_cast<ZPostFilterAnimEvent::FrameInfo*>(reinterpret_cast<uint8_t*>(&object) + offset);
            stream.Exchange("m_tStartFrame", value.m_tStartFrame);
            stream.Exchange("m_iFrame", value.m_iFrame);
            stream.Exchange("m_iLastFrame", value.m_iLastFrame);
            stream.Exchange("m_fCurFrame", value.m_fCurFrame);
            stream.Exchange("m_bLooped", value.m_bLooped);
        }

        void SaveFrameInfoProperty(
            RTP::ZDataProperty<ZPostFilterAnimEvent::FrameInfo>* pProperty,
            ISerializerStream& stream,
            ZSerializableBase& object)
        {
            LoadFrameInfoProperty(pProperty, stream, object);
        }

        RTP::tVirtualTable<RTP::ZDataProperty<ZPostFilterAnimEvent::FrameInfo>> g_FrameInfoVirtualTable{
            &LoadFrameInfoProperty,
            &SaveFrameInfoProperty,
        };

        void LoadPostFilterPriority(
            RTP::ZVirtualEnumProperty<ZPostFilterPriority>* pProperty,
            ISerializerStream& stream,
            ZSerializableBase& object)
        {
            ZPostFilterPriority value{};
            stream.ExchangeEnum(pProperty->m_Node.m_Name, &value, 1, *pProperty->m_Info);

            uintptr_t address = 0;
            std::memcpy(&address, &pProperty->m_Set.__pfn, sizeof(address));
            using Setter = void(__thiscall*)(void*, const ZPostFilterPriority&);
            reinterpret_cast<Setter>(address)(
                reinterpret_cast<uint8_t*>(&object) + pProperty->m_Set.__delta, value);
        }

        void SavePostFilterPriority(
            RTP::ZVirtualEnumProperty<ZPostFilterPriority>* pProperty,
            ISerializerStream& stream,
            ZSerializableBase& object)
        {
            ZPostFilterPriority value{};

            uintptr_t address = 0;
            std::memcpy(&address, &pProperty->m_Get.__pfn, sizeof(address));
            using Getter = void(__thiscall*)(void*, ZPostFilterPriority&);
            reinterpret_cast<Getter>(address)(
                reinterpret_cast<uint8_t*>(&object) + pProperty->m_Get.__delta, value);
            stream.ExchangeEnum(pProperty->m_Node.m_Name, &value, 1, *pProperty->m_Info);
        }

        namespace Properties
        {
            // PC 0x8174A0, ZPostFilterEvent::Info.First. This virtual uint is the
            // sole serialized property of ZCAMERA_PostFilter.
            RTP::ZVirtualProperty<uint32_t> PostFilterPrim{
                .m_Node = {.m_Next = nullptr, .m_Name = "iPrim", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Virtual_uint,
                .m_Get = &ZPostFilterEvent::GetiPrim,
                .m_Set = &ZPostFilterEvent::SetiPrim,
            };

            RTP::ZVirtualProperty<int32_t> SetPrim{
                .m_Node = {.m_Next = nullptr, .m_Name = "iPrim", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Virtual_int,
                .m_Get = &ZPostFilterSetEvent::GetiPrim,
                .m_Set = &ZPostFilterSetEvent::SetiPrim,
            };
            RTP::ZVirtualProperty<float> SetPriorityBlend{
                .m_Node = {.m_Next = SetPrim, .m_Name = "fPriorityBlend", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
                .m_Get = &ZPostFilterSetEvent::GetfPriorityBlend,
                .m_Set = &ZPostFilterSetEvent::SetfPriorityBlend,
            };
            RTP::ZVirtualProperty<float> SetBlend{
                .m_Node = {.m_Next = SetPriorityBlend, .m_Name = "fBlend", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Virtual_float,
                .m_Get = &ZPostFilterSetEvent::GetfBlend,
                .m_Set = &ZPostFilterSetEvent::SetfBlend,
            };
            RTP::tVirtualTable<RTP::ZVirtualEnumProperty<ZPostFilterPriority>> SetPriorityTable{
                &LoadPostFilterPriority,
                &SavePostFilterPriority,
            };
            RTP::ZVirtualEnumProperty<ZPostFilterPriority> SetPriority{
                .m_Node = {.m_Next = SetBlend, .m_Name = "Priority", .m_Filter = 1},
                .m_VirtualTable = &SetPriorityTable,
                .m_Get = &ZPostFilterSetEvent::GetPriority,
                .m_Set = &ZPostFilterSetEvent::SetPriority,
                .m_Info = &g_PostFilterPriorityInfo,
            };
            // PC 0x80D808 is the head; its next pointer continues through
            // Priority -> fBlend -> fPriorityBlend -> iPrim.
            RTP::ZDataProperty<ZGEOMREF> SetPostFilter{
                .m_Node = {.m_Next = SetPriority, .m_Name = "m_rPostFilter", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
                .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPostFilterSetEvent, m_rPostFilter)),
            };

            RTP::ZDataProperty<int32_t> BoxDefaultPalette{
                .m_Node = {.m_Next = nullptr, .m_Name = "m_lDefaultPalette", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_int,
                .m_Offset = CLASS_PROPERTY(ZPostFilterBoxEvent, m_lDefaultPalette),
            };
            RTP::ZDataProperty<bool> BoxBloom{
                .m_Node = {.m_Next = BoxDefaultPalette, .m_Name = "m_bBloomEnabled", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = CLASS_PROPERTY(ZPostFilterBoxEvent, m_bBloomEnabled),
            };
            RTP::ZDataProperty<bool> BoxNoise{
                .m_Node = {.m_Next = BoxBloom, .m_Name = "m_bNoiseEnabled", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = CLASS_PROPERTY(ZPostFilterBoxEvent, m_bNoiseEnabled),
            };
            RTP::ZDataProperty<bool> BoxOffset{
                .m_Node = {.m_Next = BoxNoise, .m_Name = "m_bOffsetEnabled", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = CLASS_PROPERTY(ZPostFilterBoxEvent, m_bOffsetEnabled),
            };
            RTP::ZDataProperty<bool> BoxFinish{
                .m_Node = {.m_Next = BoxOffset, .m_Name = "m_bFinishEnabled", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = CLASS_PROPERTY(ZPostFilterBoxEvent, m_bFinishEnabled),
            };
            RTP::ZDataProperty<bool> BoxLast{
                .m_Node = {.m_Next = BoxFinish, .m_Name = "m_bLastEnabled", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = CLASS_PROPERTY(ZPostFilterBoxEvent, m_bLastEnabled),
            };
            RTP::ZDataProperty<bool> BoxZ{
                .m_Node = {.m_Next = BoxLast, .m_Name = "m_bZEnabled", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = CLASS_PROPERTY(ZPostFilterBoxEvent, m_bZEnabled),
            };
            RTP::ZDataProperty<bool> BoxBuffer2{
                .m_Node = {.m_Next = BoxZ, .m_Name = "m_bBuf2Enabled", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = CLASS_PROPERTY(ZPostFilterBoxEvent, m_bBuf2Enabled),
            };
            RTP::ZDataProperty<bool> BoxBuffer1{
                .m_Node = {.m_Next = BoxBuffer2, .m_Name = "m_bBuf1Enabled", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = CLASS_PROPERTY(ZPostFilterBoxEvent, m_bBuf1Enabled),
            };
            RTP::ZEnumProperty BoxPriority{
                .m_Node = {.m_Next = BoxBuffer1, .m_Name = "EPriority", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Enum,
                .m_Offset = CLASS_PROPERTY(ZPostFilterBoxEvent, m_ePriority),
                .m_Info = &g_PostFilterPriorityInfo,
            };
            RTP::ZDataProperty<ZRTString> BoxName{
                .m_Node = {.m_Next = BoxPriority, .m_Name = "m_rPostfilterName", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ZRTString,
                .m_Offset = CLASS_PROPERTY(ZPostFilterBoxEvent, m_rPostfilterName),
            };
            RTP::ZDataProperty<ZGEOMREF> BoxPostFilter{
                .m_Node = {.m_Next = BoxName, .m_Name = "m_rPostFilter", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
                .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPostFilterBoxEvent, m_rPostFilter)),
            };
            RTP::ZDataProperty<ZGEOMREF> BoxReference2{
                .m_Node = {.m_Next = BoxPostFilter, .m_Name = "m_rReferenceObject2", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
                .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPostFilterBoxEvent, m_rReferenceObject2)),
            };
            RTP::ZDataProperty<ZGEOMREF> BoxPostFilter2{
                .m_Node = {.m_Next = BoxReference2, .m_Name = "m_rPostFilter2", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
                .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPostFilterBoxEvent, m_rPostFilter2)),
            };

            RTP::ZDataProperty<ZPostFilterAnimEvent::FrameInfo> AnimBloom{
                .m_Node = {.m_Next = nullptr, .m_Name = "m_Bloom", .m_Filter = 2},
                .m_VirtualTable = &g_FrameInfoVirtualTable,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_Bloom),
            };
            RTP::ZDataProperty<ZPostFilterAnimEvent::FrameInfo> AnimNoise{
                .m_Node = {.m_Next = AnimBloom, .m_Name = "m_Noise", .m_Filter = 2},
                .m_VirtualTable = &g_FrameInfoVirtualTable,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_Noise),
            };
            RTP::ZDataProperty<ZPostFilterAnimEvent::FrameInfo> AnimColorOffsets{
                .m_Node = {.m_Next = AnimNoise, .m_Name = "m_ColorOffsets", .m_Filter = 2},
                .m_VirtualTable = &g_FrameInfoVirtualTable,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_ColorOffsets),
            };
            RTP::ZDataProperty<ZPostFilterAnimEvent::FrameInfo> AnimDepth{
                .m_Node = {.m_Next = AnimColorOffsets, .m_Name = "m_Depth", .m_Filter = 2},
                .m_VirtualTable = &g_FrameInfoVirtualTable,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_Depth),
            };
            RTP::ZDataProperty<ZPostFilterAnimEvent::FrameInfo> AnimFinish{
                .m_Node = {.m_Next = AnimDepth, .m_Name = "m_Finish", .m_Filter = 2},
                .m_VirtualTable = &g_FrameInfoVirtualTable,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_Finish),
            };
            RTP::ZDataProperty<ZPostFilterAnimEvent::FrameInfo> AnimLast{
                .m_Node = {.m_Next = AnimFinish, .m_Name = "m_Last", .m_Filter = 2},
                .m_VirtualTable = &g_FrameInfoVirtualTable,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_Last),
            };
            RTP::ZDataProperty<ZPostFilterAnimEvent::FrameInfo> AnimBuffer2{
                .m_Node = {.m_Next = AnimLast, .m_Name = "m_Buf2", .m_Filter = 2},
                .m_VirtualTable = &g_FrameInfoVirtualTable,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_Buf2),
            };
            RTP::ZDataProperty<ZPostFilterAnimEvent::FrameInfo> AnimBuffer1{
                .m_Node = {.m_Next = AnimBuffer2, .m_Name = "m_Buf1", .m_Filter = 2},
                .m_VirtualTable = &g_FrameInfoVirtualTable,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_Buf1),
            };
            RTP::ZDataProperty<uint32_t> AnimFilterFrames{
                .m_Node = {.m_Next = AnimBuffer1, .m_Name = "m_lFilterFrames", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_uint,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_lFilterFrames),
            };
            RTP::ZDataProperty<ZMsg> AnimActivate{
                .m_Node = {.m_Next = AnimFilterFrames, .m_Name = "m_msgActivate", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
                .m_Offset = reinterpret_cast<ZMsg*>(CLASS_PROPERTY(ZPostFilterAnimEvent, m_msgActivate)),
            };
            RTP::ZDataProperty<float> AnimFPS{
                .m_Node = {.m_Next = AnimActivate, .m_Name = "m_fFPS", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_float,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_fFPS),
            };
            RTP::ZDataProperty<bool> AnimDelete{
                .m_Node = {.m_Next = AnimFPS, .m_Name = "m_bDelete", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_bDelete),
            };
            RTP::ZDataProperty<bool> AnimLoop{
                .m_Node = {.m_Next = AnimDelete, .m_Name = "m_bLoop", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_bLoop),
            };
            RTP::ZDataProperty<bool> AnimAutoStart{
                .m_Node = {.m_Next = AnimLoop, .m_Name = "m_bAutoStart", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_bAutoStart),
            };
            RTP::ZEnumProperty AnimPriority{
                .m_Node = {.m_Next = AnimAutoStart, .m_Name = "m_ePriorityEd", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Enum,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_ePriorityEd),
                .m_Info = &g_PostFilterPriorityInfo,
            };
            RTP::ZDataProperty<ZRTString> AnimPostFilters{
                .m_Node = {.m_Next = AnimPriority, .m_Name = "m_szPostFilters", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ZRTString,
                .m_Offset = CLASS_PROPERTY(ZPostFilterAnimEvent, m_szPostFilters),
            };
            RTP::ZDataProperty<ZGEOMREF> AnimPostFilter{
                .m_Node = {.m_Next = AnimPostFilters, .m_Name = "m_rPostFilter", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
                .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPostFilterAnimEvent, m_rPostFilter)),
            };

            RTP::ZDataProperty<int32_t> CollectionPrimIndex{
                .m_Node = {.m_Next = nullptr, .m_Name = "m_PrimIndex", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_int,
                .m_Offset = CLASS_PROPERTY(ZPostFilterCollectionEvent, m_PrimIndex),
            };
            RTP::ZDataProperty<ZRTString> CollectionPostFilters{
                .m_Node = {.m_Next = CollectionPrimIndex, .m_Name = "m_szPostFilters", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ZRTString,
                .m_Offset = CLASS_PROPERTY(ZPostFilterCollectionEvent, m_szPostFilters),
            };
            RTP::ZDataProperty<ZGEOMREF> CollectionPostFilter{
                .m_Node = {.m_Next = CollectionPostFilters, .m_Name = "m_rPostFilter", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
                .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZPostFilterCollectionEvent, m_rPostFilter)),
            };

            RTP::ZDataProperty<bool> FrameLooped{
                .m_Node = {.m_Next = nullptr, .m_Name = "m_bLooped", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_bool,
                .m_Offset = reinterpret_cast<bool*>(offsetof(ZPostFilterAnimEvent::FrameInfo, m_bLooped)),
            };
            RTP::ZDataProperty<float> FrameCurrent{
                .m_Node = {.m_Next = FrameLooped, .m_Name = "m_fCurFrame", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_float,
                .m_Offset = reinterpret_cast<float*>(offsetof(ZPostFilterAnimEvent::FrameInfo, m_fCurFrame)),
            };
            RTP::ZDataProperty<uint16_t> FrameLast{
                .m_Node = {.m_Next = FrameCurrent, .m_Name = "m_iLastFrame", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ushort,
                .m_Offset = reinterpret_cast<uint16_t*>(offsetof(ZPostFilterAnimEvent::FrameInfo, m_iLastFrame)),
            };
            RTP::ZDataProperty<uint16_t> FrameIndex{
                .m_Node = {.m_Next = FrameLast, .m_Name = "m_iFrame", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_ushort,
                .m_Offset = reinterpret_cast<uint16_t*>(offsetof(ZPostFilterAnimEvent::FrameInfo, m_iFrame)),
            };
            RTP::ZDataProperty<TIMETYPE> FrameStart{
                .m_Node = {.m_Next = FrameIndex, .m_Name = "m_tStartFrame", .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_TIMETYPE,
                .m_Offset = reinterpret_cast<TIMETYPE*>(offsetof(ZPostFilterAnimEvent::FrameInfo, m_tStartFrame)),
            };

            RTP::ZDataProperty<int32_t> CutSequencePrimIndex{
                .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
                .m_VirtualTable = &RTP::VirtualTables::Data_int,
                .m_Offset = CLASS_PROPERTY(ZCutSequencePostFilterCollectionEvent, m_PrimIndex),
            };
        }
    }

    STATIC_CLASS_VAR_IMPL(ZPostFilterEvent, uint16_t*, m_pPostFilterPalettes, 0x009A0358, nullptr);
    STATIC_CLASS_VAR_IMPL(ZPostFilterEvent, uint16_t, m_lLowestPriority, 0x009A0360, kNoPalette);
    STATIC_CLASS_VAR_IMPL(ZPostFilterEvent, uint8_t*, m_pRevLookup, 0x009A0364, nullptr);
    STATIC_CLASS_VAR_IMPL(ZPostFilterAnimEvent::FrameInfo, RTP::ZPropertyInfo, Properties, 0,
        (RTP::ZPropertyInfo{.First = Properties::FrameStart, .Super = nullptr, .Name = "FrameInfo"}));

    ZPostFilterInfo::ZPostFilterInfo()
        : m_fValue(0.0f),
          m_Priority(SCENE),
          m_pData(nullptr)
    {
        SetBlendValue(1.0f);
    }

    void ZPostFilterInfo::SetBlendValue(float fBlend)
    {
        m_fBuf1Blend = fBlend;
        m_fBuf2Blend = fBlend;
        m_fLastBlend = fBlend;
        m_fFinishBlend = fBlend;
        m_fDepthBlend = fBlend;
        m_fColorOffsetsBlend = fBlend;
        m_fNoiseBlend = fBlend;
        m_fBloomBlend = fBlend;
    }

    ZPostFilterAnimEvent::FrameInfo::FrameInfo()
        : m_tStartFrame{},
          m_iFrame(0),
          m_iLastFrame(kNoPalette),
          m_fCurFrame(0.0f),
          m_bLooped(false)
    {
    }

    const RTP::ZPropertyInfo& ZPostFilterAnimEvent::FrameInfo::GetProperties() const
    {
        return Properties;
    }

    void ZPostFilterAnimEvent::FrameInfo::Seek(
        float fFrame,
        const PostFilterAnim_Data* pData,
        uint32_t lStride)
    {
        m_iFrame = 0;
        m_iLastFrame = kNoPalette;
        m_fCurFrame = std::max(fFrame, 0.0f);
        m_bLooped = false;
        if (!pData || !lStride)
            return;

        const uint8_t* pBytes = reinterpret_cast<const uint8_t*>(pData);
        while (reinterpret_cast<const PostFilterAnim_Data*>(pBytes + m_iFrame * lStride)->m_lFrames
            != std::numeric_limits<uint32_t>::max()
            && m_fCurFrame > static_cast<float>(reinterpret_cast<const PostFilterAnim_Data*>(pBytes + m_iFrame * lStride)->m_lFrames))
        {
            m_iLastFrame = m_iFrame++;
        }
    }

    void PostFilterAnim_BufferData::CopyToPostFilter(ZPostFilterData* pData, uint32_t lOffset) const
    {
        std::memcpy(&pData->m_PalettesUsed[lOffset], m_PalettesUsed, sizeof(m_PalettesUsed));
    }

    void PostFilterAnim_DepthData::CopyToPostFilter(ZPostFilterData* pData) const
    {
        pData->m_fDepthBlurriness = m_fDepthBlurriness;
        pData->m_PalettesUsed[36] = m_PaletteUsed;
    }

    void PostFilterAnim_LastData::CopyToPostFilter(ZPostFilterData* pData) const
    {
        pData->m_fLastBlendAmountLastBuffer = m_fLastBlendAmountLastBuffer;
        pData->m_fLastBlendAmountFrameBuffer = m_fLastBlendAmountFrameBuffer;
        pData->m_fLastBlurriness = m_fLastBlurriness;
        pData->m_fLastBlendAngleX = m_fLastBlendAngleX;
        pData->m_fLastBlendAngleY = m_fLastBlendAngleY;
        pData->m_fLastBlendZoomX = m_fLastBlendZoomX;
        pData->m_fLastBlendZoomY = m_fLastBlendZoomY;
        std::memcpy(&pData->m_PalettesUsed[18], m_PalettesUsed, sizeof(m_PalettesUsed));
    }

    void PostFilterAnim_FinishData::CopyToPostFilter(ZPostFilterData* pData) const
    {
        pData->m_fFinishBlendAmount = m_fFinishBlendAmount;
        pData->m_fFinishBlurriness = m_fFinishBlurriness;
        pData->m_fFinishSelectAmount = m_fFinishSelectAmount;
        std::memcpy(&pData->m_PalettesUsed[27], m_PalettesUsed, sizeof(m_PalettesUsed));
    }

    void PostFilterAnim_ColorOffsetData::CopyToPostFilter(ZPostFilterData* pData) const
    {
        std::memcpy(pData->m_fColorOffsets, m_fColorOffsets, sizeof(m_fColorOffsets));
    }

    void PostFilterAnim_NoiseData::CopyToPostFilter(ZPostFilterData* pData) const
    {
        pData->m_fNoiseScale = m_fNoiseScale;
        pData->m_fNoiseMin = m_fNoiseMin;
        pData->m_fNoiseMax = m_fNoiseMax;
        std::memcpy(pData->m_fNoiseColor, m_fNoiseColor, sizeof(m_fNoiseColor));
    }

    void PostFilterAnim_BloomData::CopyToPostFilter(ZPostFilterData* pData) const
    {
        pData->m_fBloomAmount = m_fBloomAmount;
        pData->m_fBloomBlurriness = m_fBloomBlurriness;
    }

    ZPostFilterEvent::ZPostFilterEvent()
        : m_pPostFilter(nullptr),
          m_pPostFilterData(nullptr)
    {
    }

    bool ZPostFilterEvent::PostLoad(ISerializerStream& stream)
    {
        const bool result = ZEventBase::PostLoad(stream);
        std::memset(g_PaletteData, 0, sizeof(g_PaletteData));

        const ZREF rPalettes = g_pEngineData->GetSceneVar("PostFilterPalettes");
        m_pPostFilterPalettes = rPalettes && g_pRenderDll && g_pRenderDll->m_pPrimControl
            ? static_cast<uint16_t*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(rPalettes)))
            : nullptr;
        ZASSERT(m_pPostFilterPalettes != nullptr);

        if (!m_pRevLookup)
        {
            m_pRevLookup = static_cast<uint8_t*>(ZUniMemory::Allocate(0x8000));
        }
        ZASSERT(m_pRevLookup != nullptr);

        if (m_pPostFilterPalettes && m_pRevLookup)
        {
            const uint32_t paletteCount = static_cast<uint16_t>(m_pPostFilterPalettes[0]) >> 1;
            std::memset(m_pRevLookup, 0xFF, paletteCount);
        }

        for (PaletteCacheEntry& entry : g_PaletteCache)
        {
            entry.m_lUseCount = 0;
            entry.m_lSourcePalette = 0;
            entry.m_fWeight = 0.0f;
        }

        m_pPostFilter = nullptr;
        return result;
    }

    const RTP::ZPropertyInfo& ZPostFilterEvent::GetProperties() const
    {
        return Info;
    }

    ZEventBase::EEventPriority ZPostFilterEvent::GetEventPriority()
    {
        return PRIORITY_PostFilterHigh;
    }

    void ZPostFilterEvent::PostInit()
    {
        if (PostFiltersEnabled())
        {
            ActivateFrameUpdate(true);
        }
    }

    void ZPostFilterEvent::SetLowestPriority()
    {
        m_lLowestPriority = kNoPalette;
        for (uint32_t i = 0; i < m_PostFiltersToMix.Count(); ++i)
        {
            const ZPostFilterInfo* pInfo = *m_PostFiltersToMix.Get(i);
            if (pInfo && pInfo->m_fValue != 0.0f)
            {
                m_lLowestPriority = std::min<uint16_t>(m_lLowestPriority, static_cast<uint16_t>(pInfo->m_Priority));
            }
        }
    }

    void ZPostFilterEvent::GetiPrim(uint32_t& value)
    {
        value = m_pPostFilterData && g_pRenderDll && g_pRenderDll->m_pPrimControl
            ? static_cast<int32_t>(g_pRenderDll->m_pPrimControl->GetPrimOffset(m_pPostFilterData))
            : 0;
    }

    void ZPostFilterEvent::SetiPrim(const uint32_t& value)
    {
        m_pPostFilterData = value && g_pRenderDll && g_pRenderDll->m_pPrimControl
            ? static_cast<ZPostFilterData*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(value)))
            : nullptr;
    }

    void ZPostFilterEvent::UnpackPalette(uint16_t lPalette, uint8_t* pOutput)
    {
        ZASSERT(m_pPostFilterPalettes != nullptr);
        if (!m_pPostFilterPalettes)
        {
            std::memset(pOutput, 0, kPaletteSize);
            return;
        }

        const uint8_t* pSource = reinterpret_cast<const uint8_t*>(m_pPostFilterPalettes)
            + m_pPostFilterPalettes[lPalette];
        uint32_t sourceOffset = 0;
        uint32_t outputOffset = 0;
        pOutput[0] = 0;

        for (;;)
        {
            const int8_t count = static_cast<int8_t>(pSource[sourceOffset++]);
            if (count == 0)
            {
                break;
            }

            if (count > 0)
            {
                for (int32_t i = 0; i < count && outputOffset < kPaletteSize; ++i)
                {
                    pOutput[outputOffset++] = pSource[sourceOffset++];
                }
            }
            else
            {
                const uint32_t distance = pSource[sourceOffset++];
                uint32_t copyOffset = outputOffset - distance;
                for (int32_t i = 0; i < -count && outputOffset < kPaletteSize; ++i)
                {
                    pOutput[outputOffset++] = pOutput[copyOffset++];
                }
            }
        }

        for (uint32_t i = 1; i < kPaletteSize; ++i)
        {
            pOutput[i] = static_cast<uint8_t>(pOutput[i] + pOutput[i - 1]);
        }
    }

    uint16_t ZPostFilterEvent::GetCachePalette(uint16_t lPalette)
    {
        ZASSERT(m_pRevLookup != nullptr);
        uint8_t cacheIndex = m_pRevLookup[lPalette];
        if (cacheIndex != 0xFF)
        {
            ZASSERT(cacheIndex < kPaletteCount);
            if (g_PaletteCache[cacheIndex].m_lUseCount != kNoPalette)
            {
                ++g_PaletteCache[cacheIndex].m_lUseCount;
            }
            return cacheIndex;
        }

        uint16_t bestIndex = 0;
        uint16_t bestUseCount = kNoPalette;
        for (uint16_t i = 0; i < kPaletteCount; ++i)
        {
            if (g_PaletteCache[i].m_fWeight == 0.0f && g_PaletteCache[i].m_lUseCount < bestUseCount)
            {
                bestIndex = i;
                bestUseCount = g_PaletteCache[i].m_lUseCount;
                if (bestUseCount == 0)
                {
                    break;
                }
            }
        }

        if (bestUseCount != 0)
        {
            m_pRevLookup[g_PaletteCache[bestIndex].m_lSourcePalette] = 0xFF;
        }

        m_pRevLookup[lPalette] = static_cast<uint8_t>(bestIndex);
        g_PaletteCache[bestIndex].m_lUseCount = 1;
        g_PaletteCache[bestIndex].m_lSourcePalette = lPalette;
        UnpackPalette(lPalette, g_PaletteData[bestIndex]);
        return bestIndex;
    }

    float ZPostFilterEvent::BlendPalettes(
        uint32_t lPriority,
        uint32_t lPaletteOffset,
        uint8_t* pOutput,
        uint32_t lBlendOffset)
    {
        ZPostFilterInfo* matches[32]{};
        uint32_t matchCount = 0;
        float totalValue = 0.0f;
        float totalBlend = 0.0f;

        for (uint32_t i = 0; i < m_PostFiltersToMix.Count(); ++i)
        {
            ZPostFilterInfo* pInfo = *m_PostFiltersToMix.Get(i);
            const float blend = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(pInfo) + lBlendOffset);
            if (pInfo->m_Priority == static_cast<ZPostFilterPriority>(lPriority)
                && pInfo->m_pData->m_PalettesUsed[lPaletteOffset] != kNoPalette)
            {
                matches[matchCount++] = pInfo;
                totalValue += pInfo->m_fValue;
                totalBlend += blend;
            }
        }

        if (matchCount == 0 || totalValue == 0.0f)
        {
            return 0.0f;
        }

        for (uint32_t channel = 0; channel < 9; ++channel)
        {
            for (PaletteCacheEntry& entry : g_PaletteCache)
            {
                entry.m_fWeight = 0.0f;
            }

            float channelBlend = 0.0f;
            for (uint32_t i = 0; i < matchCount; ++i)
            {
                ZPostFilterInfo* pInfo = matches[i];
                const float blend = *reinterpret_cast<float*>(reinterpret_cast<uint8_t*>(pInfo) + lBlendOffset);
                const uint16_t palette = pInfo->m_pData->m_PalettesUsed[lPaletteOffset + channel];
                const uint16_t cache = GetCachePalette(palette);
                g_PaletteCache[cache].m_fWeight += blend;
                channelBlend += blend;
            }

            for (uint32_t value = 0; value < kPaletteSize; ++value)
            {
                float mixed = 0.0f;
                if (channelBlend != 0.0f)
                {
                    for (uint32_t cache = 0; cache < kPaletteCount; ++cache)
                    {
                        mixed += g_PaletteCache[cache].m_fWeight * g_PaletteData[cache][value] / channelBlend;
                    }
                }
                pOutput[channel * kPaletteSize + value] = static_cast<uint8_t>(std::clamp(mixed, 0.0f, 255.0f));
            }
        }

        return std::min(totalValue, 1.0f);
    }

    float ZPostFilterEvent::BlendZPalette(uint32_t lPriority, uint8_t* pOutput, float& fValue)
    {
        fValue = 0.0f;
        for (PaletteCacheEntry& entry : g_PaletteCache)
        {
            entry.m_fWeight = 0.0f;
        }

        float weightedDepth = 0.0f;
        float totalDepthBlend = 0.0f;
        float totalValue = 0.0f;

        for (uint32_t i = 0; i < m_PostFiltersToMix.Count(); ++i)
        {
            ZPostFilterInfo* pInfo = *m_PostFiltersToMix.Get(i);
            if (pInfo->m_Priority != static_cast<ZPostFilterPriority>(lPriority)
                || pInfo->m_pData->m_PalettesUsed[36] == kNoPalette)
            {
                continue;
            }

            const float weight = pInfo->m_fDepthBlend * pInfo->m_fValue;
            const uint16_t cache = GetCachePalette(pInfo->m_pData->m_PalettesUsed[36]);
            g_PaletteCache[cache].m_fWeight += weight;
            totalDepthBlend += weight;
            totalValue += pInfo->m_fValue;
            weightedDepth += weight * pInfo->m_pData->m_fDepthBlurriness;
        }

        if (totalDepthBlend == 0.0f)
        {
            return -1.0f;
        }

        // PC 0x536CA0 normalizes each cached contribution to Q8 before accumulation.
        uint16_t mixed[kPaletteSize]{};
        for (uint32_t cache = 0; cache < kPaletteCount; ++cache)
        {
            if (g_PaletteCache[cache].m_fWeight == 0.0f)
                continue;
            const uint32_t weight = static_cast<uint32_t>(
                static_cast<double>(g_PaletteCache[cache].m_fWeight) / totalDepthBlend * 256.0);
            for (uint32_t value = 0; value < kPaletteSize; ++value)
                mixed[value] = static_cast<uint16_t>(mixed[value] + weight * g_PaletteData[cache][value]);
        }
        for (uint32_t value = 0; value < kPaletteSize; ++value)
            pOutput[value] = static_cast<uint8_t>(mixed[value] >> 8);

        fValue = std::min(totalValue, 1.0f);
        return weightedDepth / totalDepthBlend;
    }

    void ZPostFilterEvent::MixPalettes()
    {
        if (!m_pPostFilter || !m_pPostFilterData)
        {
            return;
        }

        uint8_t palettes[4][9][kPaletteSize]{};
        for (uint32_t buffer = 0; buffer < 4; ++buffer)
        {
            float remaining = 1.0f;
            bool initialized = false;
            for (int32_t priority = CAMERAEFFECT; priority >= SCENE && remaining > 1.0f / 8192.0f; --priority)
            {
                uint8_t mixed[9][kPaletteSize]{};
                const float value = BlendPalettes(
                    static_cast<uint32_t>(priority),
                    buffer * 9,
                    &mixed[0][0],
                    offsetof(ZPostFilterInfo, m_fBuf1Blend) + buffer * sizeof(float));
                if (value == 0.0f)
                {
                    continue;
                }

                const float contribution = remaining * value;
                for (uint32_t channel = 0; channel < 9; ++channel)
                {
                    for (uint32_t i = 0; i < kPaletteSize; ++i)
                    {
                        if (!initialized)
                        {
                            palettes[buffer][channel][i] = static_cast<uint8_t>(contribution * mixed[channel][i]);
                        }
                        else
                        {
                            palettes[buffer][channel][i] = static_cast<uint8_t>(std::min(
                                255.0f,
                                palettes[buffer][channel][i] + contribution * mixed[channel][i]));
                        }
                    }
                }
                initialized = true;
                remaining -= contribution;
            }

            for (uint32_t channel = 0; channel < 9; ++channel)
            {
                const uint16_t palette = m_pPostFilterData->m_PalettesUsed[buffer * 9 + channel];
                if (palette == kNoPalette)
                {
                    for (uint32_t i = 0; i < kPaletteSize; ++i)
                    {
                        palettes[buffer][channel][i] = static_cast<uint8_t>(
                            palettes[buffer][channel][i] + remaining * static_cast<float>(i));
                    }
                }
                else
                {
                    const uint16_t cache = GetCachePalette(palette);
                    for (uint32_t i = 0; i < kPaletteSize; ++i)
                    {
                        palettes[buffer][channel][i] = static_cast<uint8_t>(
                            palettes[buffer][channel][i] + remaining * g_PaletteData[cache][i]);
                    }
                }
            }
        }

        // PC 0x536F00 separates keyframe interpolation from priority coverage.
        const auto hasLast = [](const ZPostFilterData& data) { return data.m_PalettesUsed[18] != kNoPalette; };
        const auto hasFinish = [](const ZPostFilterData& data) { return data.m_PalettesUsed[27] != kNoPalette; };
        const auto hasOffsets = [](const ZPostFilterData& data) { return data.m_fColorOffsets[0][0] != -1.0f; };
        const auto hasNoise = [](const ZPostFilterData& data) { return data.m_fNoiseScale != -1.0f; };
        const auto hasBloom = [](const ZPostFilterData& data) { return data.m_fBloomAmount != -1.0f; };
        auto blendScalar = [this](float ZPostFilterInfo::*pBlend, float ZPostFilterData::*pValue, auto enabled)
        {
            float result = m_pPostFilterData->*pValue;
            for (int32_t priority = SCENE; priority <= CAMERAEFFECT; ++priority)
            {
                float sum = 0.0f;
                float weight = 0.0f;
                float coverage = 0.0f;
                for (uint32_t i = 0; i < m_PostFiltersToMix.Count(); ++i)
                {
                    const ZPostFilterInfo* pInfo = *m_PostFiltersToMix.Get(i);
                    if (pInfo->m_Priority != priority || !pInfo->m_pData
                        || !enabled(*pInfo->m_pData) || pInfo->*pBlend == 0.0f)
                        continue;
                    const float blend = pInfo->*pBlend;
                    sum += (pInfo->m_pData->*pValue) * blend;
                    weight += blend;
                    coverage += pInfo->m_fValue;
                }
                coverage = std::min(coverage, 1.0f);
                if (weight != 0.0f)
                    result = sum / weight * coverage + result * (1.0f - coverage);
            }
            return result;
        };
        auto averageScalar = [this](float ZPostFilterInfo::*pBlend, auto value, auto enabled, float fallback)
        {
            float sum = 0.0f;
            float weight = 0.0f;
            for (uint32_t i = 0; i < m_PostFiltersToMix.Count(); ++i)
            {
                const ZPostFilterInfo* pInfo = *m_PostFiltersToMix.Get(i);
                if (!pInfo->m_pData || !enabled(*pInfo->m_pData) || pInfo->m_fValue == 0.0f)
                    continue;
                const float blend = pInfo->m_fValue * (pInfo->*pBlend);
                if (blend != 0.0f)
                {
                    sum += value(*pInfo->m_pData) * blend;
                    weight += blend;
                }
            }
            return weight != 0.0f ? sum / weight : fallback;
        };
        auto averageLast = [&](float ZPostFilterData::*pValue)
        {
            return averageScalar(&ZPostFilterInfo::m_fLastBlend,
                [pValue](const ZPostFilterData& data) { return data.*pValue; },
                hasLast, m_pPostFilterData->*pValue);
        };
        const auto threshold = [](float value) { return value < 1.0f / 8192.0f ? 0.0f : value; };

        m_pPostFilter->m_fLastBlendAmountLastBuffer = threshold(blendScalar(
            &ZPostFilterInfo::m_fLastBlend, &ZPostFilterData::m_fLastBlendAmountLastBuffer, hasLast));
        m_pPostFilter->m_fLastBlendAmountFrameBuffer = blendScalar(
            &ZPostFilterInfo::m_fLastBlend, &ZPostFilterData::m_fLastBlendAmountFrameBuffer, hasLast);
        m_pPostFilter->m_fLastBlur = threshold(blendScalar(
            &ZPostFilterInfo::m_fLastBlend, &ZPostFilterData::m_fLastBlurriness, hasLast));
        m_pPostFilter->m_fLastBlendAngleX = averageLast(&ZPostFilterData::m_fLastBlendAngleX);
        m_pPostFilter->m_fLastBlendAngleY = averageLast(&ZPostFilterData::m_fLastBlendAngleY);
        m_pPostFilter->m_fLastBlendZoomX = averageLast(&ZPostFilterData::m_fLastBlendZoomX);
        m_pPostFilter->m_fLastBlendZoomY = averageLast(&ZPostFilterData::m_fLastBlendZoomY);
        m_pPostFilter->m_fFinishBlendAmount = threshold(blendScalar(
            &ZPostFilterInfo::m_fFinishBlend, &ZPostFilterData::m_fFinishBlendAmount, hasFinish));
        m_pPostFilter->m_fFinishBlur = threshold(blendScalar(
            &ZPostFilterInfo::m_fFinishBlend, &ZPostFilterData::m_fFinishBlurriness, hasFinish));
        m_pPostFilter->m_fFinishSelectAmount = blendScalar(
            &ZPostFilterInfo::m_fFinishBlend, &ZPostFilterData::m_fFinishSelectAmount, hasFinish);
        auto averageNoise = [&](float ZPostFilterData::*pValue, float fallback)
        {
            return averageScalar(&ZPostFilterInfo::m_fNoiseBlend,
                [pValue](const ZPostFilterData& data) { return data.*pValue; }, hasNoise, fallback);
        };
        const bool baseNoise = hasNoise(*m_pPostFilterData);
        m_pPostFilter->m_fNoiseScale = averageNoise(&ZPostFilterData::m_fNoiseScale,
            baseNoise ? m_pPostFilterData->m_fNoiseScale : 1.0f);
        m_pPostFilter->m_fNoiseMin = threshold(averageNoise(&ZPostFilterData::m_fNoiseMin,
            baseNoise ? m_pPostFilterData->m_fNoiseMin : 0.0f));
        m_pPostFilter->m_fNoiseMax = threshold(averageNoise(&ZPostFilterData::m_fNoiseMax,
            baseNoise ? m_pPostFilterData->m_fNoiseMax : 0.0f));
        m_pPostFilter->m_fBloomAmount = threshold(blendScalar(
            &ZPostFilterInfo::m_fBloomBlend, &ZPostFilterData::m_fBloomAmount, hasBloom));
        m_pPostFilter->m_fBloomBlurriness = threshold(blendScalar(
            &ZPostFilterInfo::m_fBloomBlend, &ZPostFilterData::m_fBloomBlurriness, hasBloom));

        for (uint32_t i = 0; i < 3; ++i)
        {
            m_pPostFilter->m_fNoiseColor[i] = averageScalar(&ZPostFilterInfo::m_fNoiseBlend,
                [i](const ZPostFilterData& data) { return data.m_fNoiseColor[i]; },
                hasNoise, baseNoise ? m_pPostFilterData->m_fNoiseColor[i] : 0.0f);
            for (uint32_t j = 0; j < 2; ++j)
            {
                m_pPostFilter->m_fOffset[i][j] = averageScalar(&ZPostFilterInfo::m_fColorOffsetsBlend,
                    [i, j](const ZPostFilterData& data) { return data.m_fColorOffsets[i][j]; },
                    hasOffsets, 0.0f);
            }
        }

        uint8_t depthPalette[kPaletteSize]{};
        const uint16_t baseDepthPalette = m_pPostFilterData->m_PalettesUsed[36];
        if (baseDepthPalette != kNoPalette)
            std::memcpy(depthPalette, g_PaletteData[GetCachePalette(baseDepthPalette)], kPaletteSize);
        float depthBlur = m_pPostFilterData->m_fDepthBlurriness;
        for (int32_t priority = SCENE; priority <= CAMERAEFFECT; ++priority)
        {
            uint8_t mixed[kPaletteSize]{};
            float coverage = 0.0f;
            const float blur = BlendZPalette(static_cast<uint32_t>(priority), mixed, coverage);
            if (blur < 0.0f)
                continue;
            // PC takes maxima of coverage-scaled depth contributions, not full-strength averages.
            depthBlur = std::max(depthBlur, blur * coverage);
            const uint32_t weight = static_cast<uint32_t>(static_cast<double>(coverage) * 65536.0);
            for (uint32_t i = 0; i < kPaletteSize; ++i)
                depthPalette[i] = static_cast<uint8_t>(std::max<uint32_t>(depthPalette[i], (weight * mixed[i]) >> 16));
        }
        m_pPostFilter->SetDepthBlurriness(depthBlur);

        for (uint32_t buffer = 0; buffer < 4; ++buffer)
        {
            uint32_t* pRed = m_pPostFilter->GetRedPalette(buffer);
            uint32_t* pGreen = m_pPostFilter->GetGreenPalette(buffer);
            uint32_t* pBlue = m_pPostFilter->GetBluePalette(buffer);
            if (pRed && pGreen && pBlue)
            {
                for (uint32_t i = 0; i < kPaletteSize; ++i)
                {
                    pRed[i] = (palettes[buffer][0][i] << 16) | (palettes[buffer][3][i] << 8) | palettes[buffer][6][i];
                    pGreen[i] = (palettes[buffer][1][i] << 16) | (palettes[buffer][4][i] << 8) | palettes[buffer][7][i];
                    pBlue[i] = (palettes[buffer][2][i] << 16) | (palettes[buffer][5][i] << 8) | palettes[buffer][8][i];
                }
                m_pPostFilter->UnlockRedPalette(buffer);
                m_pPostFilter->UnlockGreenPalette(buffer);
                m_pPostFilter->UnlockBluePalette(buffer);
            }
        }

        if (uint8_t* pDepth = m_pPostFilter->GetZBufferPalette())
        {
            std::memcpy(pDepth, depthPalette, kPaletteSize);
            m_pPostFilter->UnlockZBufferPalette();
        }
        m_pPostFilter->UpdateCurvePalettes();
    }

    void ZPostFilterEvent::FrameUpdate()
    {
        if (!PostFiltersEnabled() || !g_pSysInterface->m_bPostFiltersAvailable)
        {
            return;
        }

        ZASSERT(m_pBaseGeom != nullptr);
        if (!m_pBaseGeom)
        {
            return;
        }

        if (!m_pPostFilter)
        {
            m_pPostFilter = IDraw::Instance()->FindPostFilterForCamera(m_pBaseGeom->BaseGeom());
        }

        if (m_pBaseGeom->Active() && m_pPostFilter && !m_pPostFilter->m_bCurveMenuOverride && m_pPostFilterData)
        {
            if (m_pPostFilterPalettes)
            {
                MixPalettes();
            }
        }
    }

    int ZPostFilterEvent::Command(ZMSGID command, ZDATA data)
    {
        if (g_msgUpdatePostFilter == command)
        {
            auto* pInfo = static_cast<ZPostFilterInfo*>(data);
            int32_t index = m_PostFiltersToMix.Find(&pInfo);
            if (index < 0)
            {
                if (pInfo->m_fValue != 0.0f)
                {
                    ZASSERT(pInfo->m_pData != nullptr);
                    m_PostFiltersToMix.Push(pInfo);
                }
            }
            else if (pInfo->m_fValue == 0.0f)
            {
                m_PostFiltersToMix.Remove(static_cast<uint32_t>(index));
            }
        }
        else if (g_msgForceUpdatePostFilter == command)
        {
            FrameUpdate();
        }
        SetLowestPriority();
        return 0;
    }

    void ZPostFilterEvent::End()
    {
        if (m_pRevLookup)
        {
            ZUniMemory::Free(m_pRevLookup);
            m_pRevLookup = nullptr;
        }
    }

    ZPostFilterSetEvent::ZPostFilterSetEvent()
        : m_iPrim(0),
          m_PostFilterInfo{},
          m_rPostFilter(0)
    {
    }

    void ZPostFilterSetEvent::PostSave(ISerializerStream& stream)
    {
        stream.Exchange("fValue", m_PostFilterInfo.m_fValue);
        stream.Exchange("fBlend", m_PostFilterInfo.m_fBuf1Blend);
    }

    bool ZPostFilterSetEvent::PostLoad(ISerializerStream& stream)
    {
        const bool result = ZEventBase::PostLoad(stream);
        if (stream.m_Content == ISerializerStream::CONTENT_SavedGame)
        {
            float blend = 0.0f;
            stream.Exchange("fValue", m_PostFilterInfo.m_fValue);
            stream.Exchange("fBlend", blend);
            m_PostFilterInfo.m_fBuf1Blend = blend;
            m_PostFilterInfo.m_fBuf2Blend = blend;
            m_PostFilterInfo.m_fLastBlend = blend;
            m_PostFilterInfo.m_fFinishBlend = blend;
            m_PostFilterInfo.m_fDepthBlend = blend;
            m_PostFilterInfo.m_fColorOffsetsBlend = blend;
            m_PostFilterInfo.m_fNoiseBlend = blend;
            m_PostFilterInfo.m_fBloomBlend = blend;
        }
        else if (!m_rPostFilter)
        {
            m_rPostFilter = g_pEngineData->GetREFByName("DefaultPostFilterCamera");
        }
        return result;
    }

    const RTP::ZPropertyInfo& ZPostFilterSetEvent::GetProperties() const
    {
        return Info;
    }

    ZEventBase::EEventPriority ZPostFilterSetEvent::GetEventPriority()
    {
        return PRIORITY_PostFilter;
    }

    void ZPostFilterSetEvent::PostInit()
    {
        if (g_pGameData)
        {
            g_pGameData->IsFrontEnd();
        }
    }

    void ZPostFilterSetEvent::SendUpdate()
    {
        SendPostFilterUpdate(m_rPostFilter, m_PostFilterInfo);
    }

    int ZPostFilterSetEvent::Command(ZMSGID command, ZDATA data)
    {
        if (g_msgSetBlendValue == command)
        {
            const float value = *static_cast<float*>(data);
            m_PostFilterInfo.m_fBuf1Blend = value;
            m_PostFilterInfo.m_fBuf2Blend = value;
            m_PostFilterInfo.m_fLastBlend = value;
            m_PostFilterInfo.m_fFinishBlend = value;
            m_PostFilterInfo.m_fDepthBlend = value;
            m_PostFilterInfo.m_fColorOffsetsBlend = value;
            m_PostFilterInfo.m_fNoiseBlend = value;
            m_PostFilterInfo.m_fBloomBlend = value;
            SendUpdate();
        }
        else if (g_msgSetPriorityBlendValue == command)
        {
            m_PostFilterInfo.m_fValue = *static_cast<float*>(data);
            SendUpdate();
        }
        return 0;
    }

    void ZPostFilterSetEvent::End()
    {
        if (ZGEOM::RefToPtr(m_rPostFilter))
        {
            m_PostFilterInfo.m_fValue = 0.0f;
            SendUpdate();
        }
    }

    void ZPostFilterSetEvent::GetPriority(ZPostFilterPriority& value) { value = m_PostFilterInfo.m_Priority; }
    void ZPostFilterSetEvent::SetPriority(const ZPostFilterPriority& value) { m_PostFilterInfo.m_Priority = value; }
    void ZPostFilterSetEvent::GetfPriorityBlend(float& value) { value = m_PostFilterInfo.m_fValue; }
    void ZPostFilterSetEvent::SetfPriorityBlend(const float& value)
    {
        m_PostFilterInfo.m_fValue = value;
        SendUpdate();
    }
    void ZPostFilterSetEvent::GetiPrim(int32_t& value) { value = m_iPrim; }
    void ZPostFilterSetEvent::SetiPrim(const int32_t& value)
    {
        m_iPrim = value;
        // PC 0x538060 retains the borrowed data while primitive zero marks the set idle.
        if (value)
        {
            m_PostFilterInfo.m_pData = g_pRenderDll && g_pRenderDll->m_pPrimControl
                ? static_cast<ZPostFilterData*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(value)))
                : nullptr;
            if (!m_PostFilterInfo.m_pData)
                Remove();
        }
    }
    void ZPostFilterSetEvent::GetfBlend(float& value) { value = m_PostFilterInfo.m_fBuf1Blend; }
    void ZPostFilterSetEvent::SetfBlend(const float& value)
    {
        m_PostFilterInfo.SetBlendValue(value);
        SendUpdate();
    }

    ZPostFilterCollectionEvent::ZPostFilterCollectionEvent()
        : m_PostfilterIndices(),
          m_rPostFilter(0),
          m_szPostFilters(),
          m_PrimIndex(0)
    {
    }

    bool ZPostFilterCollectionEvent::PostLoad(ISerializerStream& stream)
    {
        ZEventBase::PostLoad(stream);
        if (m_PrimIndex && g_pRenderDll && g_pRenderDll->m_pPrimControl)
        {
            const auto* pData = static_cast<const uint32_t*>(g_pRenderDll->m_pPrimControl->GetPrimData(m_PrimIndex));
            if (pData)
            {
                const int32_t count = static_cast<int32_t>(pData[0]);
                for (int32_t i = 0; i < count; ++i)
                {
                    m_PostfilterIndices.Add(pData[i + 1]);
                }
            }
        }
        return true;
    }

    const RTP::ZPropertyInfo& ZPostFilterCollectionEvent::GetProperties() const { return Info; }
    ZEventBase::EEventPriority ZPostFilterCollectionEvent::GetEventPriority() { return PRIORITY_PostFilterHigh; }

    uint32_t ZPostFilterCollectionEvent::GetPostfilterIndex(int32_t index) const
    {
        return index >= 0 && index < m_PostfilterIndices.Count() ? m_PostfilterIndices[index] : 0;
    }

    ZPostFilterBoxEvent::ZPostFilterBoxEvent()
        : m_pPostFilterBoxes(nullptr),
          m_ActiveBoxes{},
          m_PostFilterInfo{},
          m_rCutSeqReference(0),
          m_rPostFilter2(0),
          m_rReferenceObject2(0),
          m_rPostFilter(0),
          m_rReferenceObject(0),
          m_rLookAtObject(0),
          m_rPostfilterName(),
          m_ePriority(SCENE),
          m_bBuf1Enabled(false),
          m_bBuf2Enabled(false),
          m_bZEnabled(false),
          m_bLastEnabled(false),
          m_bFinishEnabled(false),
          m_bOffsetEnabled(false),
          m_bNoiseEnabled(false),
          m_bBloomEnabled(false),
          m_lDefaultPalette(0)
    {
        InitPostFilterInfos();
    }

    void ZPostFilterBoxEvent::PostSave(ISerializerStream& stream)
    {
        if (!m_pPostFilterBoxes)
        {
            return;
        }

        ZPostFilterBoxEntry* pEntry = m_pPostFilterBoxes;
        do
        {
            stream.Exchange("m_rGeom", pEntry->m_rGeom);
            stream.ExchangeArray("m_vSize", &pEntry->m_vSize.x, 3);
            stream.ExchangeArray("m_vInnerSize", &pEntry->m_vInnerSize.x, 3);
            stream.ExchangeArray("m_vOuterSize", &pEntry->m_vOuterSize.x, 3);
        }
        while (!(pEntry++)->m_bEndMarker);
    }

    bool ZPostFilterBoxEvent::PostLoad(ISerializerStream& stream)
    {
        const bool result = ZEventBase::PostLoad(stream);
        if (stream.m_Content == ISerializerStream::CONTENT_SavedGame)
        {
            InitBoxes();
            PostSave(stream);
            return result;
        }

        if (m_lDefaultPalette == -1)
        {
            Remove();
            return result;
        }

        Reset();
        if (!m_rCutSeqReference)
            m_rCutSeqReference = g_pEngineData->GetREFByName("DefaultPostFilterCutSeqReference");
        if (!m_rPostFilter2)
            m_rPostFilter2 = g_pEngineData->GetREFByName("DefaultPostFilterCamera");
        if (!m_rReferenceObject2)
            m_rReferenceObject2 = g_pEngineData->GetREFByName("DefaultPostFilterReference");

        const ZREF rBoxes = g_pEngineData->GetREFByName("PostFilterBoxes");
        m_pPostFilterBoxes = rBoxes && g_pRenderDll && g_pRenderDll->m_pPrimControl
            ? static_cast<ZPostFilterBoxEntry*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(rBoxes)))
            : nullptr;
        if (!m_pPostFilterBoxes)
        {
            return false;
        }

        ZVector3 size{};
        m_pBaseGeom->GetSize(size);
        ZPostFilterBoxEntry& entry = m_pPostFilterBoxes[m_lDefaultPalette];
        entry.m_vSize = size;
        entry.m_vOuterSize = entry.m_vSize - entry.m_vInnerSize;
        entry.m_rGeom = m_pBaseGeom->GetRef();
        entry.m_rPostFilter = m_rPostFilter2;
        entry.m_rReference = m_rReferenceObject2;
        return result;
    }

    const RTP::ZPropertyInfo& ZPostFilterBoxEvent::GetProperties() const { return Info; }
    ZEventBase::EEventPriority ZPostFilterBoxEvent::GetEventPriority() { return PRIORITY_PostFilter; }

    void ZPostFilterBoxEvent::PostInit()
    {
        if (PostFiltersEnabled() && !m_lDefaultPalette && m_pPostFilterBoxes)
        {
            InitBoxes();
            ActivateFrameUpdate(false);
        }
    }

    void ZPostFilterBoxEvent::Reset()
    {
        InitPostFilterInfos();
    }

    void ZPostFilterBoxEvent::InitPostFilterInfos()
    {
        for (ZPostFilterInfo& info : m_PostFilterInfo)
        {
            info = {};
            info.m_fBuf1Blend = 1.0f;
            info.m_fBuf2Blend = 1.0f;
            info.m_fLastBlend = 1.0f;
            info.m_fFinishBlend = 1.0f;
            info.m_fDepthBlend = 1.0f;
            info.m_fColorOffsetsBlend = 1.0f;
            info.m_fNoiseBlend = 1.0f;
            info.m_fBloomBlend = 1.0f;
        }
    }

    void ZPostFilterBoxEvent::InitBoxes()
    {
        if (!m_pPostFilterBoxes)
        {
            return;
        }

        ZPostFilterBoxEntry* pEntry = m_pPostFilterBoxes;
        do
        {
            if (!pEntry->m_rPostFilter)
                pEntry->m_rPostFilter = g_pEngineData->GetREFByName("DefaultPostFilterCamera");
            if (!pEntry->m_rReference)
            {
                pEntry->m_rReference = g_pEngineData->GetREFByName("DefaultPostFilterReference");
                if (!pEntry->m_rReference)
                    pEntry->m_rReference = pEntry->m_rPostFilter;
            }
            pEntry->m_pData = pEntry->m_rPrim && g_pRenderDll && g_pRenderDll->m_pPrimControl
                ? static_cast<ZPostFilterData*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(pEntry->m_rPrim)))
                : nullptr;
            ZASSERT(pEntry->m_pData != nullptr);
        }
        while (!(pEntry++)->m_bEndMarker);
    }

    bool ZPostFilterBoxEvent::UpdateBox(
        ZGEOM* pPostFilter,
        uint32_t lPass,
        ZVector3& vPosition,
        ZPostFilterBoxEntry* pEntry)
    {
        const float dx = vPosition.x - pEntry->m_vOldReference.x;
        const float dy = vPosition.y - pEntry->m_vOldReference.y;
        const float dz = vPosition.z - pEntry->m_vOldReference.z;
        if (dx * dx + dy * dy + dz * dz < 1.0f / 8192.0f)
        {
            return false;
        }

        pEntry->m_vOldReference = vPosition;
        vPosition -= pEntry->m_vInnerSize;
        vPosition.x = std::max(vPosition.x, 0.0f);
        vPosition.y = std::max(vPosition.y, 0.0f);
        vPosition.z = std::max(vPosition.z, 0.0f);

        const float x = pEntry->m_vOuterSize.x != 0.0f ? vPosition.x / pEntry->m_vOuterSize.x : vPosition.x;
        const float y = pEntry->m_vOuterSize.y != 0.0f ? vPosition.y / pEntry->m_vOuterSize.y : vPosition.y;
        const float z = pEntry->m_vOuterSize.z != 0.0f ? vPosition.z / pEntry->m_vOuterSize.z : vPosition.z;
        const float target = std::clamp((1.0f - x) * (1.0f - y) * (1.0f - z), 0.0f, 1.0f);

        ZPostFilterInfo& info = m_PostFilterInfo[lPass];
        const float delta = std::clamp(target - info.m_fBuf1Blend, -0.1f, 0.11f);
        const float blend = info.m_fBuf1Blend + delta;
        info.m_fBuf1Blend = blend;
        info.m_fBuf2Blend = blend;
        info.m_fLastBlend = blend;
        info.m_fFinishBlend = blend;
        info.m_fDepthBlend = blend;
        info.m_fColorOffsetsBlend = blend;
        info.m_fNoiseBlend = blend;
        info.m_fBloomBlend = blend;
        info.m_fValue = blend;
        info.m_Priority = static_cast<ZPostFilterPriority>(pEntry->m_Priority);
        info.m_pData = pEntry->m_pData;

        ZASSERT(g_msgUpdatePostFilter);
        pPostFilter->SendCommand(static_cast<ZMSGID>(g_msgUpdatePostFilter), &info, nullptr);
        return pEntry->m_bDeleted && blend == 0.0f;
    }

    void ZPostFilterBoxEvent::FrameUpdate()
    {
        if (!PostFiltersEnabled() || !m_pPostFilterBoxes)
        {
            return;
        }

        uint32_t freeSlots[4]{};
        uint32_t freeCount = 0;
        for (uint32_t slot = 0; slot < 4; ++slot)
        {
            ZPostFilterBoxEntry* pEntry = m_ActiveBoxes[slot];
            if (pEntry)
            {
                ZGEOM* pPostFilter = ZGEOM::RefToPtr(pEntry->m_rPostFilter);
                ZGEOM* pReference = ZGEOM::RefToPtr(pEntry->m_rReference);
                ZGEOM* pGeom = ZGEOM::RefToPtr(pEntry->m_rGeom);
                if (pPostFilter && pReference && pGeom)
                {
                    ZVector3 position{};
                    pReference->GetRootPoint(position);
                    pGeom->GetLocalPoint(position);
                    position.x = std::fabs(position.x);
                    position.y = std::fabs(position.y);
                    position.z = std::fabs(position.z);
                    pEntry->m_bDeleted = position.x > pEntry->m_vSize.x
                        || position.y > pEntry->m_vSize.y
                        || position.z > pEntry->m_vSize.z;
                    if (!UpdateBox(pPostFilter, slot, position, pEntry))
                    {
                        continue;
                    }
                }
                pEntry->m_bActive = 0;
                m_ActiveBoxes[slot] = nullptr;
            }
            freeSlots[freeCount++] = slot;
        }

        ZPostFilterBoxEntry* pEntry = m_pPostFilterBoxes;
        do
        {
            if (!pEntry->m_bActive && freeCount)
            {
                ZGEOM* pPostFilter = ZGEOM::RefToPtr(pEntry->m_rPostFilter);
                ZGEOM* pReference = ZGEOM::RefToPtr(pEntry->m_rReference);
                ZGEOM* pGeom = ZGEOM::RefToPtr(pEntry->m_rGeom);
                if (pPostFilter && pReference && pGeom)
                {
                    ZVector3 position{};
                    pReference->GetRootPoint(position);
                    pGeom->GetLocalPoint(position);
                    position.x = std::fabs(position.x);
                    position.y = std::fabs(position.y);
                    position.z = std::fabs(position.z);
                    if (position.x <= pEntry->m_vSize.x
                        && position.y <= pEntry->m_vSize.y
                        && position.z <= pEntry->m_vSize.z)
                    {
                        const uint32_t slot = freeSlots[--freeCount];
                        pEntry->m_bActive = 1;
                        m_ActiveBoxes[slot] = pEntry;
                        m_PostFilterInfo[slot].m_pData = pEntry->m_pData;
                        pEntry->m_vOldReference = {-position.x, -position.y, -position.z};
                        UpdateBox(pPostFilter, slot, position, pEntry);
                    }
                }
            }
        }
        while (!(pEntry++)->m_bEndMarker);
    }

    void ZPostFilterBoxEvent::End()
    {
        for (uint32_t slot = 0; slot < 4; ++slot)
        {
            ZPostFilterBoxEntry* pEntry = m_ActiveBoxes[slot];
            if (!pEntry)
                continue;
            if (ZGEOM* pPostFilter = ZGEOM::RefToPtr(pEntry->m_rPostFilter))
            {
                m_PostFilterInfo[slot].m_fValue = 0.0f;
                pPostFilter->SendCommand(static_cast<ZMSGID>(g_msgUpdatePostFilter), &m_PostFilterInfo[slot], nullptr);
            }
            m_ActiveBoxes[slot] = nullptr;
        }
    }

    ZPostFilterAnimEvent::ZPostFilterAnimEvent()
        : m_PostFilterInfo{},
          m_rPostFilter(0),
          m_PostFilterFrames{},
          m_szPostFilters(),
          m_ePriorityEd(SCENE),
          m_bAutoStart(false),
          m_bLoop(false),
          m_bDelete(false),
          m_fFPS(0.0f),
          m_msgActivate(0),
          m_lFilterFrames(0),
          m_ePriority(SCENE),
          m_Buf1{},
          m_Buf2{},
          m_Last{},
          m_Finish{},
          m_Depth{},
          m_ColorOffsets{},
          m_Noise{},
          m_Bloom{},
          m_PostFilterData{}
    {
        FrameInfo* frames[] = {&m_Buf1, &m_Buf2, &m_Last, &m_Finish, &m_Depth, &m_ColorOffsets, &m_Noise, &m_Bloom};
        for (FrameInfo* pFrame : frames)
        {
            pFrame->m_iFrame = 0;
            pFrame->m_iLastFrame = kNoPalette;
        }
    }

    bool ZPostFilterAnimEvent::PostLoad(ISerializerStream& stream)
    {
        const bool result = ZEventBase::PostLoad(stream);
        if (stream.m_Content != ISerializerStream::CONTENT_SavedGame)
        {
            if (!m_rPostFilter)
                m_rPostFilter = g_pEngineData->GetREFByName("DefaultPostFilterCamera");
            m_ePriority = m_ePriorityEd;

            const auto* pPrims = m_lFilterFrames && g_pRenderDll && g_pRenderDll->m_pPrimControl
                ? static_cast<const PostFilterAnim_FilterFrames*>(g_pRenderDll->m_pPrimControl->GetPrimData(m_lFilterFrames))
                : nullptr;
            if (!pPrims)
            {
                Remove();
                return result;
            }

            m_PostFilterFrames.pBuffer1 = static_cast<PostFilterAnim_BufferData*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(pPrims->lPrimBuffer1)));
            m_PostFilterFrames.pBuffer2 = static_cast<PostFilterAnim_BufferData*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(pPrims->lPrimBuffer2)));
            m_PostFilterFrames.pDepth = static_cast<PostFilterAnim_DepthData*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(pPrims->lPrimDepth)));
            m_PostFilterFrames.pLast = static_cast<PostFilterAnim_LastData*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(pPrims->lPrimLast)));
            m_PostFilterFrames.pFinish = static_cast<PostFilterAnim_FinishData*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(pPrims->lPrimFinish)));
            m_PostFilterFrames.pColorOffsets = static_cast<PostFilterAnim_ColorOffsetData*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(pPrims->lPrimColorOffsets)));
            m_PostFilterFrames.pNoise = static_cast<PostFilterAnim_NoiseData*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(pPrims->lPrimNoise)));
            m_PostFilterFrames.pBloom = static_cast<PostFilterAnim_BloomData*>(const_cast<void*>(g_pRenderDll->m_pPrimControl->GetPrimData(pPrims->lPrimBloom)));

            std::memset(m_PostFilterInfo, 0, sizeof(m_PostFilterInfo));
            m_PostFilterInfo[0].m_pData = &m_PostFilterData[0];
            m_PostFilterInfo[1].m_pData = &m_PostFilterData[1];
        }
        return result;
    }

    const RTP::ZPropertyInfo& ZPostFilterAnimEvent::GetProperties() const { return Info; }
    ZEventBase::EEventPriority ZPostFilterAnimEvent::GetEventPriority() { return PRIORITY_PostFilter; }

    void ZPostFilterAnimEvent::Init()
    {
    }

    void ZPostFilterAnimEvent::PostInit()
    {
        std::memset(&m_Buf1, 0, sizeof(FrameInfo) * 8);
        FrameInfo* frames[] = {&m_Buf1, &m_Buf2, &m_Last, &m_Finish, &m_Depth, &m_ColorOffsets, &m_Noise, &m_Bloom};
        for (FrameInfo* pFrame : frames)
        {
            pFrame->m_iLastFrame = kNoPalette;
        }
        if (PostFiltersEnabled() && m_bAutoStart)
        {
            ActivatePostFilterAnim();
        }
    }

    bool ZPostFilterAnimEvent::MoveForward(
        FrameInfo& info,
        const PostFilterAnim_Data* pData,
        uint32_t lStride)
    {
        if (!pData || !lStride)
            return true;

        const uint8_t* pBytes = reinterpret_cast<const uint8_t*>(pData);
        auto frameAt = [pBytes, lStride](uint16_t index)
        {
            return reinterpret_cast<const PostFilterAnim_Data*>(pBytes + index * lStride);
        };

        if (!info.m_bLooped && pData->m_lFrames == std::numeric_limits<uint32_t>::max())
            info.m_bLooped = true;

        // PC 0x536110 multiplies Q10 FPS by elapsed ticks, then truncates to Q10 frames.
        const int32_t fpsTicks = static_cast<int32_t>(static_cast<double>(m_fFPS) * 1024.0);
        const int32_t elapsedTicks = g_pSysInterface->FrameTime.secs - info.m_tStartFrame.secs;
        const int32_t frameTicks = static_cast<int32_t>((static_cast<int64_t>(fpsTicks) * elapsedTicks) >> 10);
        info.m_fCurFrame = static_cast<float>(static_cast<double>(frameTicks) / 1024.0);
        while (info.m_fCurFrame > static_cast<float>(frameAt(info.m_iFrame)->m_lFrames))
        {
            info.m_iLastFrame = info.m_iFrame++;
            if (frameAt(info.m_iFrame)->m_lFrames == std::numeric_limits<uint32_t>::max())
            {
                info.m_fCurFrame = 0.0f;
                info.m_iFrame = 0;
                info.m_tStartFrame = g_pSysInterface->FrameTime;
                info.m_bLooped = true;
                break;
            }
        }
        return info.m_bLooped;
    }

    template <typename T, typename Copier>
    void InterpolateFrames(
        ZPostFilterAnimEvent::FrameInfo& frame,
        const T* pFrames,
        ZPostFilterData (&data)[2],
        float& currentBlend,
        float& previousBlend,
        Copier copy)
    {
        if (!pFrames || pFrames[frame.m_iFrame].m_lFrames == std::numeric_limits<uint32_t>::max())
        {
            return;
        }

        copy(pFrames[frame.m_iFrame], data[0]);
        if (frame.m_iLastFrame == kNoPalette)
        {
            currentBlend = 1.0f;
            previousBlend = 0.0f;
            return;
        }

        const float first = static_cast<float>(pFrames[frame.m_iLastFrame].m_lFrames);
        const float last = static_cast<float>(pFrames[frame.m_iFrame].m_lFrames);
        currentBlend = last == first ? 0.0f : 2.0f * (frame.m_fCurFrame - first) / (last - first);
        previousBlend = 2.0f - currentBlend;
        copy(pFrames[frame.m_iLastFrame], data[1]);
    }

    void ZPostFilterAnimEvent::FrameUpdate()
    {
        if (!PostFiltersEnabled())
        {
            return;
        }

        ZGEOM* pPostFilter = ZGEOM::RefToPtr(m_rPostFilter);
        if (!pPostFilter)
        {
            DeactivateFrameUpdate();
            return;
        }

        bool looped = MoveForward(m_Buf1, m_PostFilterFrames.pBuffer1, sizeof(PostFilterAnim_BufferData));
        looped = MoveForward(m_Buf2, m_PostFilterFrames.pBuffer2, sizeof(PostFilterAnim_BufferData)) && looped;
        looped = MoveForward(m_Last, m_PostFilterFrames.pLast, sizeof(PostFilterAnim_LastData)) && looped;
        looped = MoveForward(m_Finish, m_PostFilterFrames.pFinish, sizeof(PostFilterAnim_FinishData)) && looped;
        looped = MoveForward(m_Depth, m_PostFilterFrames.pDepth, sizeof(PostFilterAnim_DepthData)) && looped;
        looped = MoveForward(m_ColorOffsets, m_PostFilterFrames.pColorOffsets, sizeof(PostFilterAnim_ColorOffsetData)) && looped;
        looped = MoveForward(m_Noise, m_PostFilterFrames.pNoise, sizeof(PostFilterAnim_NoiseData)) && looped;
        looped = MoveForward(m_Bloom, m_PostFilterFrames.pBloom, sizeof(PostFilterAnim_BloomData)) && looped;

        if (!m_bLoop && looped)
        {
            StopPostFilterAnim();
            if (m_bDelete)
                Remove();
            return;
        }

        InterpolateFrames(m_Buf1, m_PostFilterFrames.pBuffer1, m_PostFilterData,
            m_PostFilterInfo[0].m_fBuf1Blend, m_PostFilterInfo[1].m_fBuf1Blend,
            [](const PostFilterAnim_BufferData& value, ZPostFilterData& target) { value.CopyToPostFilter(&target, 0); });
        InterpolateFrames(m_Buf2, m_PostFilterFrames.pBuffer2, m_PostFilterData,
            m_PostFilterInfo[0].m_fBuf2Blend, m_PostFilterInfo[1].m_fBuf2Blend,
            [](const PostFilterAnim_BufferData& value, ZPostFilterData& target) { value.CopyToPostFilter(&target, 9); });
        InterpolateFrames(m_Last, m_PostFilterFrames.pLast, m_PostFilterData,
            m_PostFilterInfo[0].m_fLastBlend, m_PostFilterInfo[1].m_fLastBlend,
            [](const PostFilterAnim_LastData& value, ZPostFilterData& target) { value.CopyToPostFilter(&target); });
        InterpolateFrames(m_Finish, m_PostFilterFrames.pFinish, m_PostFilterData,
            m_PostFilterInfo[0].m_fFinishBlend, m_PostFilterInfo[1].m_fFinishBlend,
            [](const PostFilterAnim_FinishData& value, ZPostFilterData& target) { value.CopyToPostFilter(&target); });
        InterpolateFrames(m_Depth, m_PostFilterFrames.pDepth, m_PostFilterData,
            m_PostFilterInfo[0].m_fDepthBlend, m_PostFilterInfo[1].m_fDepthBlend,
            [](const PostFilterAnim_DepthData& value, ZPostFilterData& target) { value.CopyToPostFilter(&target); });
        InterpolateFrames(m_ColorOffsets, m_PostFilterFrames.pColorOffsets, m_PostFilterData,
            m_PostFilterInfo[0].m_fColorOffsetsBlend, m_PostFilterInfo[1].m_fColorOffsetsBlend,
            [](const PostFilterAnim_ColorOffsetData& value, ZPostFilterData& target) { value.CopyToPostFilter(&target); });
        InterpolateFrames(m_Noise, m_PostFilterFrames.pNoise, m_PostFilterData,
            m_PostFilterInfo[0].m_fNoiseBlend, m_PostFilterInfo[1].m_fNoiseBlend,
            [](const PostFilterAnim_NoiseData& value, ZPostFilterData& target) { value.CopyToPostFilter(&target); });
        InterpolateFrames(m_Bloom, m_PostFilterFrames.pBloom, m_PostFilterData,
            m_PostFilterInfo[0].m_fBloomBlend, m_PostFilterInfo[1].m_fBloomBlend,
            [](const PostFilterAnim_BloomData& value, ZPostFilterData& target) { value.CopyToPostFilter(&target); });

        const float value = std::min(m_Buf1.m_fCurFrame * 0.02f, 1.0f);
        m_PostFilterInfo[0].m_fValue = value;
        m_PostFilterInfo[1].m_fValue = m_Buf1.m_iLastFrame == kNoPalette ? 0.0f : value;
        m_PostFilterInfo[0].m_Priority = m_ePriority;
        m_PostFilterInfo[1].m_Priority = m_ePriority;
        pPostFilter->SendCommand(static_cast<ZMSGID>(g_msgUpdatePostFilter), &m_PostFilterInfo[0], nullptr);
        pPostFilter->SendCommand(static_cast<ZMSGID>(g_msgUpdatePostFilter), &m_PostFilterInfo[1], nullptr);
    }

    void ZPostFilterAnimEvent::Seek(float fPosition)
    {
        const float frame = std::clamp(fPosition, 0.0f, 1.0f) * static_cast<float>(FindLength());
        m_Buf1.Seek(frame, m_PostFilterFrames.pBuffer1, sizeof(PostFilterAnim_BufferData));
        m_Buf2.Seek(frame, m_PostFilterFrames.pBuffer2, sizeof(PostFilterAnim_BufferData));
        m_Last.Seek(frame, m_PostFilterFrames.pLast, sizeof(PostFilterAnim_LastData));
        m_Finish.Seek(frame, m_PostFilterFrames.pFinish, sizeof(PostFilterAnim_FinishData));
        m_Depth.Seek(frame, m_PostFilterFrames.pDepth, sizeof(PostFilterAnim_DepthData));
        m_ColorOffsets.Seek(frame, m_PostFilterFrames.pColorOffsets, sizeof(PostFilterAnim_ColorOffsetData));
        m_Noise.Seek(frame, m_PostFilterFrames.pNoise, sizeof(PostFilterAnim_NoiseData));
        m_Bloom.Seek(frame, m_PostFilterFrames.pBloom, sizeof(PostFilterAnim_BloomData));

        if (m_fFPS > 0.0f)
        {
            const int32_t elapsed = static_cast<int32_t>(frame * TIMETYPE::kTicksPerSecond / m_fFPS);
            FrameInfo* frames[] = {&m_Buf1, &m_Buf2, &m_Last, &m_Finish, &m_Depth, &m_ColorOffsets, &m_Noise, &m_Bloom};
            for (FrameInfo* pFrame : frames)
                pFrame->m_tStartFrame.secs = g_pSysInterface->FrameTime.secs - elapsed;
        }
    }

    float ZPostFilterAnimEvent::GetPosition() const
    {
        const float length = FindLength();
        return length > 0.0f ? std::clamp(m_Buf1.m_fCurFrame / length, 0.0f, 1.0f) : 0.0f;
    }

    void ZPostFilterAnimEvent::ActivatePostFilterAnim()
    {
        FrameInfo* frames[] = {&m_Buf1, &m_Buf2, &m_Last, &m_Finish, &m_Depth, &m_ColorOffsets, &m_Noise, &m_Bloom};
        for (FrameInfo* pFrame : frames)
            pFrame->m_tStartFrame = g_pSysInterface->FrameTime;
        ActivateFrameUpdate(false);
    }

    void ZPostFilterAnimEvent::PausePostFilterAnim()
    {
        DeactivateFrameUpdate();
    }

    float ZPostFilterAnimEvent::FindLength(const PostFilterAnim_Data* pData, uint32_t lStride) const
    {
        if (!pData || !lStride)
            return 0;

        uint32_t length = 0;
        const uint8_t* pBytes = reinterpret_cast<const uint8_t*>(pData);
        for (uint32_t index = 0;; ++index)
        {
            const auto* pFrame = reinterpret_cast<const PostFilterAnim_Data*>(pBytes + index * lStride);
            if (pFrame->m_lFrames >= 0x7FFFFFFFu)
                return static_cast<float>(length);
            length = std::max(length, pFrame->m_lFrames);
        }
    }

    float ZPostFilterAnimEvent::FindLength() const
    {
        float length = 0.0f;
        length = std::max(length, FindLength(m_PostFilterFrames.pBuffer1, sizeof(PostFilterAnim_BufferData)));
        length = std::max(length, FindLength(m_PostFilterFrames.pBuffer2, sizeof(PostFilterAnim_BufferData)));
        length = std::max(length, FindLength(m_PostFilterFrames.pLast, sizeof(PostFilterAnim_LastData)));
        length = std::max(length, FindLength(m_PostFilterFrames.pFinish, sizeof(PostFilterAnim_FinishData)));
        length = std::max(length, FindLength(m_PostFilterFrames.pDepth, sizeof(PostFilterAnim_DepthData)));
        length = std::max(length, FindLength(m_PostFilterFrames.pColorOffsets, sizeof(PostFilterAnim_ColorOffsetData)));
        length = std::max(length, FindLength(m_PostFilterFrames.pNoise, sizeof(PostFilterAnim_NoiseData)));
        length = std::max(length, FindLength(m_PostFilterFrames.pBloom, sizeof(PostFilterAnim_BloomData)));
        return length;
    }

    void ZPostFilterAnimEvent::SetFramesPerSecond(float fFramesPerSecond)
    {
        m_fFPS = fFramesPerSecond;
    }

    float ZPostFilterAnimEvent::GetFramesPerSecond() const
    {
        return m_fFPS;
    }

    void ZPostFilterAnimEvent::ActivateAnim()
    {
        ActivatePostFilterAnim();
    }

    void ZPostFilterAnimEvent::StopPostFilterAnim()
    {
        if (ZGEOM* pPostFilter = ZGEOM::RefToPtr(m_rPostFilter))
        {
            m_PostFilterInfo[0].m_fValue = 0.0f;
            m_PostFilterInfo[1].m_fValue = 0.0f;
            pPostFilter->SendCommand(static_cast<ZMSGID>(g_msgUpdatePostFilter), &m_PostFilterInfo[0], nullptr);
            pPostFilter->SendCommand(static_cast<ZMSGID>(g_msgUpdatePostFilter), &m_PostFilterInfo[1], nullptr);
        }
        DeactivateFrameUpdate();
    }

    void ZPostFilterAnimEvent::End()
    {
        StopPostFilterAnim();
    }

    void ZPostFilterAnimEvent::ForceUpdatePostFilter(ZMSGID command)
    {
        if (ZGEOM* pPostFilter = ZGEOM::RefToPtr(m_rPostFilter))
        {
            pPostFilter->SendCommand(command, nullptr, nullptr);
        }
    }

    int ZPostFilterAnimEvent::Command(ZMSGID command, ZDATA)
    {
        if (command == m_msgActivate)
        {
            ActivatePostFilterAnim();
            FrameUpdate();
        }
        else if (g_msgPause == command)
        {
            PausePostFilterAnim();
        }
        else if (g_msgStopPostFilterAnim == command)
        {
            StopPostFilterAnim();
        }
        else if (g_msgForceUpdatePostFilter == command)
        {
            ForceUpdatePostFilter(command);
        }
        return 0;
    }

    ZCutSequencePostFilterCollectionEvent::ZCutSequencePostFilterCollectionEvent()
        : m_PostfilterIndices()
    {
    }

    bool ZCutSequencePostFilterCollectionEvent::PostLoad(ISerializerStream& stream)
    {
        ZEventBase::PostLoad(stream);
        if (m_PrimIndex)
        {
            const auto* data = static_cast<const int32_t*>(g_pRenderDll->m_pPrimControl->GetPrimData(m_PrimIndex));
            for (int32_t i = 0; i < data[0]; ++i)
                m_PostfilterIndices.Add(static_cast<uint32_t>(data[i + 1]));
        }
        return true;
    }

    const RTP::ZPropertyInfo& ZCutSequencePostFilterCollectionEvent::GetProperties() const { return Info; }

    uint32_t ZCutSequencePostFilterCollectionEvent::GetPostfilterIndex(int32_t index) const
    {
        return m_PostfilterIndices.GetRefNr(index);
    }

    DEFINE_ROUT_CLASS(ZPostFilterEvent, ZCAMERA, PostFilter, 0x220, 0,
        0x0080D7FC, Properties::PostFilterPrim, ZEventBase);
    DEFINE_ROUT_CLASS(ZPostFilterSetEvent, ZGEOM, PostFilterSet, 32, -1,
        0x0080D81C, Properties::SetPostFilter, ZEventBase);
    DEFINE_ROUT_CLASS(ZPostFilterBoxEvent, ZGEOM, PostFilterBox, 16, -1,
        0x0080D980, Properties::BoxPostFilter2, ZEventBase);
    DEFINE_ROUT_CLASS(ZPostFilterAnimEvent, ZGEOM, PostFilterAnim, 32, -1,
        0x0080DB20, Properties::AnimPostFilter, ZEventBase);
    DEFINE_ROUT_CLASS(ZPostFilterCollectionEvent, ZGEOM, PostFilterCollection, 0, 0,
        0x0080DBD8, Properties::CollectionPostFilter, ZEventBase);
    DEFINE_ROUT_CLASS_NAMED(ZCutSequencePostFilterCollectionEvent, ZCAMERA, CutSequencePostFilterCollection, 0, 0,
        0x0080DBF8, Properties::CutSequencePrimIndex, ZEventBase, nullptr);
}
