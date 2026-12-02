#include <Glacier/Animation/ZMatPosAnim.h>

#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/CHUNKFILE.h>

namespace Glacier
{
    namespace
    {
        constexpr int MATPOS_CHUNK = 1262836051;
    }

    ZMatPosAnim::ZMatPosAnim()
        : CBaseEvent<ZGEOM>()
        , m_RunMatPosAnim()
        , m_msgActivate(0)
        , m_vOffset()
        , m_vRelativeOffset()
        , m_mOffset()
        , m_bDelete(true)
        , m_bDeactivate(false)
        , m_bDeleteEmptyParent(false)
        , m_bRunOffScreen(false)
        , m_bRotFix(false)
        , m_bLoop(true)
        , m_bGetMatPos(false)
        , m_bRelative(true)
        , m_bAutoStart(true)
        , m_bActive(true)
        , m_mRotMat()
        , m_fStopTime()
        , m_fElapsedTime(0.0f)
        , m_fMaxKeyDistOnCam(0.0f)
        , m_fFPS(25.0f)
        , m_lFrameStart(0)
        , m_lFrameEnd(0)
        , m_Phase(eNeutral)
    {
        mreset(m_mRotMat);
    }

    void ZMatPosAnim::LoadObject(IInputSerializerStream& stream)
    {
        RTP::cBase::LoadObject(stream);
        ZASSERT(m_pBaseGeom);
        m_RunMatPosAnim.SetChunkFile(m_pBaseGeom->GetChunkData(MATPOS_CHUNK));
        if (stream.m_Content == ISerializerStream::CONTENT_SavedGame)
            m_RunMatPosAnim.LoadObject(stream);
    }

    void ZMatPosAnim::SaveObject(IOutputSerializerStream& stream)
    {
        RTP::cBase::SaveObject(stream);
        if (stream.m_Content == ISerializerStream::CONTENT_SavedGame)
            m_RunMatPosAnim.SaveObject(stream);
    }

    const RTP::ZPropertyInfo& ZMatPosAnim::GetProperties() const
    {
        return Info;
    }

    ZEventBase::EEventPriority ZMatPosAnim::GetEventPriority()
    {
        return PRIORITY_VeryHigh;
    }

    void ZMatPosAnim::Init()
    {
        ZASSERT(m_pBaseGeom);
        CHUNKFILE* pChunk = m_pBaseGeom->GetChunkData(MATPOS_CHUNK);
        if (!pChunk)
        {
            Remove();
            return;
        }

        m_RunMatPosAnim.Create(pChunk, g_pSysInterface->FrameTime, m_bLoop, m_fFPS);
        mreset(m_mOffset);

        if (m_bRelative)
        {
            m_pBaseGeom->GetRootTM(m_mOffset, m_vOffset);
            ZASSERT(m_pBaseGeom->BaseGeom()->ParentGroup());
            m_pBaseGeom->BaseGeom()->ParentGroup()->GetLocalMatPos(m_mOffset, m_vOffset);

            ZMat3x3 animMat;
            ZVector3 animPos;
            m_RunMatPosAnim.Run(g_pSysInterface->FrameTime, animMat.data, animPos, -1.0f);
            TransformRootVector(animPos, m_mRotMat);
            m_vOffset -= animPos;
            ZMat3x3 combined;
            mmtmul(combined, m_mOffset, animMat);
            m_mOffset = combined;
        }

        if (m_bRotFix)
        {
            m_vRelativeOffset.Reset();
            ZMat3x3 animMat;
            ZVector3 animPos;
            m_RunMatPosAnim.Run(g_pSysInterface->FrameTime, animMat.data, animPos, -1.0f);
            m_vRelativeOffset -= animPos;
        }

        if (m_lFrameStart)
            m_RunMatPosAnim.SetFrameStart(m_lFrameStart);
        if (m_lFrameEnd)
            m_RunMatPosAnim.SetFrameEnd(m_lFrameEnd);

        if (m_bGetMatPos)
        {
            ZMat3x3 animMat;
            ZVector3 animPos;
            m_RunMatPosAnim.Run(g_pSysInterface->FrameTime, animMat.data, animPos, -1.0f);
            animPos += m_vOffset;
            m_pBaseGeom->SetMatPos(animMat, animPos);
        }

        if (!m_bAutoStart)
        {
            m_bRunOffScreen = true;
            DeactivateFrameUpdate();
            m_bActive = false;
        }

        m_pBaseGeom->CreateExData();
        ZASSERT(m_pBaseGeom->m_pExData);
        m_pBaseGeom->m_pExData->_lControl |= ZCEXMOVINGOBJ;

        if (!m_bRunOffScreen)
        {
            m_pBaseGeom->CameraMessages(true);
            DeactivateFrameUpdate();
        }

        float phase = 0.0f;
        if (m_Phase == eRandom)
        {
            phase = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        }
        else if (m_Phase == eSiblingSharedRandom)
        {
            const int oldSeed = g_pSysInterface->Rand(const_cast<char*>(__FILE__), __LINE__);
            const auto seed = static_cast<int>(reinterpret_cast<intptr_t>(m_pBaseGeom->BaseGeom()->ParentGroup()));
            g_pSysInterface->SRand(seed, const_cast<char*>(__FILE__), __LINE__);
            phase = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
            g_pSysInterface->SRand(oldSeed, const_cast<char*>(__FILE__), __LINE__);
        }

        m_fElapsedTime -= (m_RunMatPosAnim.GetEnd() - m_RunMatPosAnim.GetStart()) * phase;
    }

    void ZMatPosAnim::CopyData(const ZEventBase* pSource)
    {
        const auto* pAnimation = static_cast<const ZMatPosAnim*>(pSource);
        m_msgActivate = pAnimation->m_msgActivate;
        m_vOffset = pAnimation->m_vOffset;
        m_mOffset = pAnimation->m_mOffset;
        m_bDelete = pAnimation->m_bDelete;
        m_bDeactivate = pAnimation->m_bDeactivate;
        m_bDeleteEmptyParent = pAnimation->m_bDeleteEmptyParent;
        m_bRunOffScreen = pAnimation->m_bRunOffScreen;
        m_mRotMat = pAnimation->m_mRotMat;
        m_fStopTime = pAnimation->m_fStopTime;
        m_fElapsedTime = pAnimation->m_fElapsedTime;
        m_bActive = pAnimation->m_bActive;
        m_fMaxKeyDistOnCam = pAnimation->m_fMaxKeyDistOnCam;
        m_bLoop = pAnimation->m_bLoop;
        m_bGetMatPos = pAnimation->m_bGetMatPos;
        m_bRelative = pAnimation->m_bRelative;
        m_fFPS = pAnimation->m_fFPS;
        m_bAutoStart = pAnimation->m_bAutoStart;
        m_lFrameStart = pAnimation->m_lFrameStart;
        m_lFrameEnd = pAnimation->m_lFrameEnd;
    }

    void ZMatPosAnim::SetOffset(const float* pOffset)
    {
        m_vOffset = pOffset;
    }

    void ZMatPosAnim::RunOffscreen(bool bRunOffscreen)
    {
        if (bRunOffscreen)
            ActivateFrameUpdate(false);
        m_bRunOffScreen = bRunOffscreen;
    }

    float ZMatPosAnim::SetAnimFrameTime(float fFrameTime)
    {
        ZMat3x3 animMat;
        ZVector3 animPos;
        const float result = m_RunMatPosAnim.Run(TIMETYPE(fFrameTime), animMat.data, animPos, m_fMaxKeyDistOnCam);
        TransformRootVector(animPos, m_mRotMat);

        if (m_bRotFix)
        {
            animPos += m_vRelativeOffset;
            TransformRootVector(animPos, m_mOffset);
            animPos -= m_vRelativeOffset;
        }

        ZMat3x3 resultMat = m_mOffset;
        mmmul(resultMat, animMat);
        animPos += m_vOffset;
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->SetMatPos(resultMat, animPos);
        return result;
    }

    void ZMatPosAnim::FrameUpdate()
    {
        const float frameTime = static_cast<float>(g_pSysInterface->FrameTime.secs
            - static_cast<int32_t>(m_fElapsedTime * 1024.0f)) * (1.0f / 1024.0f);
        if (SetAnimFrameTime(frameTime) >= 0.0f)
            return;

        if (m_bDelete)
        {
            ZASSERT(m_pBaseGeom);
            ZGROUP* pParent = m_pBaseGeom->BaseGeom()->ParentGroup();
            if (m_bDeleteEmptyParent && pParent && pParent->m_NrAttachGeom == 1)
                pParent->Delete();
            else
                m_pBaseGeom->Delete();
        }
        else if (m_bDeactivate)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->MakeInactive();
        }
        else
        {
            DeactivateFrameUpdate();
            m_bActive = false;
        }
    }

    int ZMatPosAnim::Command(ZMSGID command, ZDATA data)
    {
        if (command == 0x805)
        {
            if (!m_bRunOffScreen && m_bActive)
                DeactivateFrameUpdate();
            return 0;
        }
        if (command == 0x806)
        {
            if (!m_bRunOffScreen && m_bActive)
                ActivateFrameUpdate(false);
            return 0;
        }
        if (command == 0x80A)
        {
            if (data)
                m_RunMatPosAnim.SetFrameStart(*static_cast<int*>(data));
            return 0;
        }
        if (command == 0x80B)
        {
            if (data)
                m_RunMatPosAnim.SetFrameEnd(*static_cast<int*>(data));
            return 0;
        }

        if (command == static_cast<ZMSGID>(s_msgStopAnim)
            && m_fStopTime.secs >= -1023 && m_fStopTime.secs <= 1023)
        {
            m_fStopTime = g_pSysInterface->FrameTime;
            DeactivateFrameUpdate();
            m_bActive = false;
        }
        else if (command == static_cast<ZMSGID>(s_msgForceStopAnim))
        {
            DeactivateFrameUpdate();
        }
        else if (command == static_cast<ZMSGID>(s_msgContinueAnim)
            && (m_fStopTime.secs < -1023 || m_fStopTime.secs > 1023))
        {
            m_fStopTime.secs = 0;
            ActivateFrameUpdate(false);
            m_bActive = true;
        }
        else if (command == m_msgActivate)
        {
            m_bActive = true;
            m_RunMatPosAnim.SetStartTime(g_pSysInterface->FrameTime);
            ActivateFrameUpdate(false);
            if (m_fElapsedTime == 0.0f)
                FrameUpdate();
        }
        else if (command == static_cast<ZMSGID>(s_msgGetFrameNr))
        {
            if (data)
            {
                if (m_lRoutCases & 0x10)
                {
                    ZMat3x3 mat;
                    ZVector3 pos;
                    *static_cast<float*>(data) = m_RunMatPosAnim.Run(
                        g_pSysInterface->FrameTime, mat.data, pos, -1.0f);
                }
                else
                {
                    *static_cast<float*>(data) = -1.0f;
                }
            }
        }
        else if (command == static_cast<ZMSGID>(s_msgRunOffScreen))
        {
            RunOffscreen(data != nullptr);
        }
        else if (command == static_cast<ZMSGID>(s_msgFrameCurrent))
        {
            SetAnimFrameTime(static_cast<float>(reinterpret_cast<intptr_t>(data)) / m_RunMatPosAnim.FPS());
        }
        else if (command == static_cast<ZMSGID>(s_msgReloadRelativePos))
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->GetRootTM(m_mOffset, m_vOffset);
            ZGROUP* pParent = m_pBaseGeom->BaseGeom()->ParentGroup();
            ZASSERT(pParent);
            pParent->GetLocalMatPos(m_mOffset, m_vOffset);

            ZMat3x3 animMat;
            ZVector3 animPos;
            m_RunMatPosAnim.Run(m_RunMatPosAnim.m_fStTime, animMat.data, animPos, -1.0f);
            TransformRootVector(animPos, m_mRotMat);
            m_vOffset -= animPos;
            ZMat3x3 combined;
            mmtmul(combined, m_mOffset, animMat);
            m_mOffset = combined;
        }
        return 0;
    }

    void ZMatPosAnim::SetRotMat(float* pRotMat)
    {
        m_mRotMat = pRotMat;
    }

#   pragma region " --- RTTI --- "
    namespace cProperties
    {
        static ZEnumEntry PhaseEntries[] = {
            {nullptr, ZMatPosAnim::eNeutral, "eNeutral"},
            {&PhaseEntries[0], ZMatPosAnim::eRandom, "eRandom"},
            {&PhaseEntries[1], ZMatPosAnim::eSiblingSharedRandom, "eSiblingSharedRandom"}};
        static ZEnumInfo PhaseInfo{&PhaseEntries[2], "EPhase", sizeof(ZMatPosAnim::EPhase)};

        using Float3 = float[3];
        using Float9 = float[9];

#       define MATPOS_PROPERTY(Type, Name, Next, Table, Filter) \
            static RTP::ZDataProperty<Type> Name{ \
                .m_Node = {.m_Next = Next, .m_Name = #Name, .m_Filter = Filter}, \
                .m_VirtualTable = &RTP::VirtualTables::Table, \
                .m_Offset = reinterpret_cast<Type*>(CLASS_PROPERTY(ZMatPosAnim, Name))}

        static RTP::ZEnumProperty m_Phase{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_Phase", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZMatPosAnim, m_Phase),
            .m_Info = &PhaseInfo};
        MATPOS_PROPERTY(int, m_lFrameEnd, m_Phase, Data_int, 3);
        MATPOS_PROPERTY(int, m_lFrameStart, m_lFrameEnd, Data_int, 3);
        MATPOS_PROPERTY(float, m_fFPS, m_lFrameStart, Data_float, 1);
        MATPOS_PROPERTY(float, m_fMaxKeyDistOnCam, m_fFPS, Data_float, 1);
        MATPOS_PROPERTY(float, m_fElapsedTime, m_fMaxKeyDistOnCam, Data_float, 2);
        MATPOS_PROPERTY(TIMETYPE, m_fStopTime, m_fElapsedTime, Data_TIMETYPE, 2);
        MATPOS_PROPERTY(Float9, m_mRotMat, m_fStopTime, Data_float_9, 2);
        MATPOS_PROPERTY(bool, m_bActive, m_mRotMat, Data_bool, 2);
        MATPOS_PROPERTY(bool, m_bAutoStart, m_bActive, Data_bool, 1);
        MATPOS_PROPERTY(bool, m_bRelative, m_bAutoStart, Data_bool, 1);
        MATPOS_PROPERTY(bool, m_bGetMatPos, m_bRelative, Data_bool, 1);
        MATPOS_PROPERTY(bool, m_bLoop, m_bGetMatPos, Data_bool, 1);
        MATPOS_PROPERTY(bool, m_bRotFix, m_bLoop, Data_bool, 1);
        MATPOS_PROPERTY(bool, m_bRunOffScreen, m_bRotFix, Data_bool, 1);
        MATPOS_PROPERTY(bool, m_bDeleteEmptyParent, m_bRunOffScreen, Data_bool, 1);
        MATPOS_PROPERTY(bool, m_bDeactivate, m_bDeleteEmptyParent, Data_bool, 1);
        MATPOS_PROPERTY(bool, m_bDelete, m_bDeactivate, Data_bool, 1);
        MATPOS_PROPERTY(Float9, m_mOffset, m_bDelete, Data_float_9, 2);
        MATPOS_PROPERTY(Float3, m_vRelativeOffset, m_mOffset, Data_float_3, 2);
        MATPOS_PROPERTY(Float3, m_vOffset, m_vRelativeOffset, Data_float_3, 1);
        MATPOS_PROPERTY(ZMsg, m_msgActivate, m_vOffset, Data_ZMsg, 1);
#       undef MATPOS_PROPERTY
    }

    DEFINE_ROUT_CLASS(ZMatPosAnim, ZGEOM, MatPosAnim, 48, 0, 0x0080D43C,
        cProperties::m_msgActivate, ZEventBase);
#   pragma endregion

    STATIC_CLASS_VAR_IMPL(ZMatPosAnim, ZMessageResolver, s_msgGetFrameNr, 0x009A1180, {"GetFrameNr"});
    STATIC_CLASS_VAR_IMPL(ZMatPosAnim, ZMessageResolver, s_msgStopAnim, 0x009A118C, {"StopAnim"});
    STATIC_CLASS_VAR_IMPL(ZMatPosAnim, ZMessageResolver, s_msgForceStopAnim, 0x009A1198, {"ForceStopAnim"});
    STATIC_CLASS_VAR_IMPL(ZMatPosAnim, ZMessageResolver, s_msgRunOffScreen, 0x009A11A4, {"RunOffScreen"});
    STATIC_CLASS_VAR_IMPL(ZMatPosAnim, ZMessageResolver, s_msgContinueAnim, 0x009A11B0, {"ContinueAnim"});
    STATIC_CLASS_VAR_IMPL(ZMatPosAnim, ZMessageResolver, s_msgFrameCurrent, 0x009A11BC, {"FrameCurrent"});
    STATIC_CLASS_VAR_IMPL(ZMatPosAnim, ZMessageResolver, s_msgReloadRelativePos, 0x009A11C8, {"ReloadRelativePos"});
}
