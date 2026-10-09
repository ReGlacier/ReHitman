#include <Glacier/ZParamAnim.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/CHUNKFILE.h>
#include <Glacier/ZUniAssert.h>

namespace Glacier
{
    namespace
    {
        void CallParamSetter(ZGEOM* pGeom, size_t slot, float value)
        {
            using Setter = void(__thiscall*)(ZGEOM*, float);
            void** vtable = *reinterpret_cast<void***>(pGeom);
            reinterpret_cast<Setter>(vtable[slot])(pGeom, value);
        }
    }

    ZParamAnim::ZParamAnim()
        : m_bDelete(false),
          m_dPauseTime(),
          m_dStartTime(),
          m_fStartFrameTime(0.0f),
          m_fEndFrameTime(-1.0f),
          m_msgPause(),
          m_msgUnPause(),
          m_msgActivate(),
          m_bRunOffScreen(false),
          m_bLoop(false),
          m_fFPS(0.0f),
          m_Phase(eNeutral)
    {
    }

    const RTP::ZPropertyInfo& ZParamAnim::Properties()
    {
        return Info;
    }

    // PC 0x53E460.
    const RTP::ZPropertyInfo& ZParamAnim::GetProperties() const
    {
        return Info;
    }

    ZEventBase::EEventPriority ZParamAnim::GetEventPriority()
    {
        return PRIORITY_VeryHigh;
    }

    // PC 0x53E4F0.
    bool ZParamAnim::PostLoad(ISerializerStream& stream)
    {
        ZEventBase::PostLoad(stream);
        if (m_fFPS == 0.0f)
            m_fFPS = 25.0f;
        m_fStartFrameTime /= m_fFPS;
        m_fEndFrameTime /= m_fFPS;
        return true;
    }

    // PC 0x53E390.
    void ZParamAnim::RegisterMessages()
    {
        m_msgPause.m_Value = g_pEngineData->RegisterZMsg("Pause", 0, __FILE__, __LINE__);
        m_msgUnPause.m_Value = g_pEngineData->RegisterZMsg("UnPause", 0, __FILE__, __LINE__);
    }

    // PC 0x53E550.
    void ZParamAnim::Init()
    {
        ZASSERT(m_pBaseGeom);
        if (!m_pBaseGeom->BaseGeom()->m_lPrim && m_pBaseGeom->GetObjectId() != ZCAMERA::m_Id)
        {
            ZASSERT(false);
            Remove();
            return;
        }

        m_dStartTime = TIMETYPE();
        m_dPauseTime = TIMETYPE();
        RegisterMessages();
        CHUNKFILE* pChunk = m_pBaseGeom->GetChunkData(0x80004);
        if (!pChunk || !m_RunParamAnim.Create(pChunk, m_bLoop, m_fFPS))
        {
            Remove();
            return;
        }

        if (!m_bRunOffScreen)
        {
            m_pBaseGeom->CameraMessages(true);
            DeactivateFrameUpdate();
        }
    }

    // PC 0x53E800.
    float ZParamAnim::PhasedFrameTime()
    {
        float phase = 0.0f;
        if (m_Phase == eRandom)
        {
            phase = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        }
        else if (m_Phase == eSiblingSharedRandom)
        {
            const int oldSeed = g_pSysInterface->Rand(const_cast<char*>(__FILE__), __LINE__);
            ZGROUP* pParent = m_pBaseGeom ? m_pBaseGeom->BaseGeom()->ParentGroup() : nullptr;
            g_pSysInterface->SRand(pParent ? static_cast<int>(pParent->GetRef()) : 0, __FILE__, __LINE__);
            phase = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
            g_pSysInterface->SRand(oldSeed, __FILE__, __LINE__);
        }

        const float phaseSeconds = m_RunParamAnim.m_fFps != 0.0f
            ? static_cast<float>(m_RunParamAnim.m_lEndFrameNo - m_RunParamAnim.m_lStartFrameNo)
                / m_RunParamAnim.m_fFps * phase
            : 0.0f;
        return static_cast<float>(g_pSysInterface->FrameTime.secs) / 1024.0f - phaseSeconds;
    }

    // PC 0x53E9B0.
    void ZParamAnim::FrameUpdate()
    {
        if (m_dStartTime.secs == 0)
            m_dStartTime.secs = static_cast<int32_t>(PhasedFrameTime() * 1024.0f);

        TIMETYPE elapsed;
        elapsed.secs = g_pSysInterface->FrameTime.secs
            + static_cast<int32_t>(m_fStartFrameTime * 1024.0f)
            - m_dStartTime.secs;

        if (m_RunParamAnim.Run(elapsed) < 0.0f
            || (m_fEndFrameTime > 0.0f
                && elapsed.secs > static_cast<int32_t>(m_fEndFrameTime * 1024.0f)))
        {
            ZASSERT(m_pBaseGeom);
            if (m_bDelete)
                m_pBaseGeom->Delete();
            else
                m_pBaseGeom->MakeInactive();
            return;
        }

        float value = 0.0f;
        if (m_RunParamAnim.Key(0x100001, value))
            CallParamSetter(m_pBaseGeom, 122, value * 57.295776f);
        if (m_RunParamAnim.Key(0x100002, value))
            CallParamSetter(m_pBaseGeom, 120, value);
    }

    // PC 0x53EAE0.
    int ZParamAnim::Command(ZMSGID command, ZDATA data)
    {
        if (command == 0x805)
        {
            if (!m_bRunOffScreen)
                DeactivateFrameUpdate();
        }
        else if (command == 0x806)
        {
            if (!m_bRunOffScreen)
                ActivateFrameUpdate(false);
        }
        else if (command == 0x80A && data)
        {
            m_fStartFrameTime = static_cast<float>(*static_cast<int32_t*>(data)) * 0.04f;
        }
        else if (command == 0x80B && data)
        {
            m_fEndFrameTime = static_cast<float>(*static_cast<int32_t*>(data)) * 0.04f;
        }
        else if (command == m_msgActivate.m_Value)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->MakeActive();
            ActivateFrameUpdate(false);
            m_dStartTime.secs = static_cast<int32_t>(PhasedFrameTime() * 1024.0f);
            FrameUpdate();
        }
        else if (command == m_msgPause.m_Value)
        {
            m_dPauseTime = g_pSysInterface->FrameTime;
        }
        else if (command == m_msgUnPause.m_Value)
        {
            m_dStartTime.secs += g_pSysInterface->FrameTime.secs - m_dPauseTime.secs;
        }
        return 0;
    }

    // PC 0x53E6B0.
    void ZParamAnim::CopyData(const ZEventBase* source)
    {
        const auto* pSource = static_cast<const ZParamAnim*>(source);
        m_dPauseTime = TIMETYPE();
        m_dStartTime = TIMETYPE();
        m_fStartFrameTime = 0.0f;
        m_fEndFrameTime = -1.0f;
        RegisterMessages();

        ZASSERT(m_pBaseGeom);
        CHUNKFILE* pChunk = m_pBaseGeom->GetChunkData(0x80004);
        if (!pChunk)
        {
            Remove();
            return;
        }

        m_bRunOffScreen = pSource->m_bRunOffScreen;
        m_bDelete = pSource->m_bDelete;
        m_msgActivate = pSource->m_msgActivate;
        m_fStartFrameTime = pSource->m_fStartFrameTime;
        m_fEndFrameTime = pSource->m_fEndFrameTime;
        m_fFPS = pSource->m_fFPS;
        m_bLoop = pSource->m_bLoop;
        m_Phase = pSource->m_Phase;
        if (!m_RunParamAnim.Create(pChunk, true, m_fFPS))
            Remove();

        if (!m_bRunOffScreen)
        {
            m_pBaseGeom->CameraMessages(true);
            DeactivateFrameUpdate();
        }
    }

    namespace cProperties
    {
        static ZEnumEntry PhaseEntries[] = {
            {nullptr, ZParamAnim::eNeutral, "eNeutral"},
            {&PhaseEntries[0], ZParamAnim::eRandom, "eRandom"},
            {&PhaseEntries[1], ZParamAnim::eSiblingSharedRandom, "eSiblingSharedRandom"},
        };
        static ZEnumInfo PhaseInfo{&PhaseEntries[2], "ZParamAnim::EPhase", sizeof(ZParamAnim::EPhase)};

        static RTP::ZDataProperty<bool> Delete{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_bDelete", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZParamAnim, m_bDelete)};
        static RTP::ZDataProperty<TIMETYPE> PauseTime{
            .m_Node = {.m_Next = Delete, .m_Name = "m_dPauseTime", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_TIMETYPE,
            .m_Offset = CLASS_PROPERTY(ZParamAnim, m_dPauseTime)};
        static RTP::ZDataProperty<TIMETYPE> StartTime{
            .m_Node = {.m_Next = PauseTime, .m_Name = "m_dStartTime", .m_Filter = 2},
            .m_VirtualTable = &RTP::VirtualTables::Data_TIMETYPE,
            .m_Offset = CLASS_PROPERTY(ZParamAnim, m_dStartTime)};
        static RTP::ZDataProperty<float> StartFrameTime{
            .m_Node = {.m_Next = StartTime, .m_Name = "m_fStartFrameTime", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZParamAnim, m_fStartFrameTime)};
        static RTP::ZDataProperty<float> EndFrameTime{
            .m_Node = {.m_Next = StartFrameTime, .m_Name = "m_fEndFrameTime", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZParamAnim, m_fEndFrameTime)};
        static RTP::ZDataProperty<ZMsg> Activate{
            .m_Node = {.m_Next = EndFrameTime, .m_Name = "m_msgActivate", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZMsg,
            .m_Offset = CLASS_PROPERTY(ZParamAnim, m_msgActivate)};
        static RTP::ZDataProperty<bool> RunOffScreen{
            .m_Node = {.m_Next = Activate, .m_Name = "m_bRunOffScreen", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZParamAnim, m_bRunOffScreen)};
        static RTP::ZDataProperty<bool> Loop{
            .m_Node = {.m_Next = RunOffScreen, .m_Name = "m_bLoop", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZParamAnim, m_bLoop)};
        static RTP::ZDataProperty<float> FPS{
            .m_Node = {.m_Next = Loop, .m_Name = "m_fFPS", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZParamAnim, m_fFPS)};
        static RTP::ZEnumProperty Phase{
            .m_Node = {.m_Next = FPS, .m_Name = "m_Phase", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZParamAnim, m_Phase),
            .m_Info = &PhaseInfo};
    }

    DEFINE_ROUT_CLASS(ZParamAnim, ZGEOM, ParamAnim, 100, 16, 0x00814B78, cProperties::Phase, ZEventBase);
}
