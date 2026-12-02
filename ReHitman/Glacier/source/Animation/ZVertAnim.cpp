#include <Glacier/Animation/ZVertAnim.h>

#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>

namespace Glacier
{
    ZVertAnim::ZVertAnim()
        : m_msgActivate(),
          m_fFrameNr(0.0f),
          m_lFrameStart(0),
          m_lFrameEnd(0),
          m_fStartTime(),
          m_fFPS(25.0f),
          m_bRunOffScreen(false),
          m_bForceUpdate(false),
          m_bDelete(true),
          m_bDeleteEmptyParent(false),
          m_bDeactivate(false),
          m_bLoop(true),
          m_bAutoStart(false),
          m_Phase(eNeutral)
    {
    }

    const RTP::ZPropertyInfo& ZVertAnim::GetProperties() const
    {
        return Info;
    }

    ZEventBase::EEventPriority ZVertAnim::GetEventPriority()
    {
        return PRIORITY_VeryHigh;
    }

    // PC 0x542750.
    void ZVertAnim::Init()
    {
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->CreateExData();
        m_pBaseGeom->m_pExData->_lControl |= ZCEXMOVINGOBJ;
        if (!m_bAutoStart)
            DeactivateFrameUpdate();

        m_fStartTime = g_pSysInterface->FrameTime;
        uint32_t frameStart = 0;
        uint32_t frameStep = 0;
        uint32_t keyCount = 0;
        if (!g_pRenderDll->m_pPrimControl->GetPrimVertAnim(
                m_pBaseGeom->BaseGeom()->m_lPrim, &frameStart, &frameStep, &keyCount))
        {
            Remove();
            return;
        }

        m_fFrameNr = static_cast<float>(frameStart);
        m_pBaseGeom->CameraMessages(true);
        if (!m_bRunOffScreen)
            DeactivateFrameUpdate();

        float phase = 0.0f;
        if (m_Phase == eRandom)
            phase = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
        else if (m_Phase == eSiblingSharedRandom)
        {
            const int oldSeed = g_pSysInterface->Rand(const_cast<char*>(__FILE__), __LINE__);
            ZGROUP* pParent = m_pBaseGeom->BaseGeom()->ParentGroup();
            g_pSysInterface->SRand(pParent ? static_cast<int>(pParent->GetRef()) : 0, __FILE__, __LINE__);
            phase = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
            g_pSysInterface->SRand(oldSeed, __FILE__, __LINE__);
        }

        if (m_fFPS != 0.0f && keyCount > 0)
        {
            m_fStartTime.secs -= static_cast<int32_t>(
                static_cast<float>(keyCount - 1) / m_fFPS * static_cast<float>(frameStep)
                * phase * 1024.0f);
        }
    }

    // PC 0x5429C0.
    void ZVertAnim::CopyData(const ZEventBase* source)
    {
        const auto* pSource = static_cast<const ZVertAnim*>(source);
        m_bLoop = pSource->m_bLoop;
        m_bDelete = pSource->m_bDelete;
        m_bDeleteEmptyParent = pSource->m_bDeleteEmptyParent;
        m_bForceUpdate = pSource->m_bForceUpdate;
        m_msgActivate = pSource->m_msgActivate;
        m_fFPS = pSource->m_fFPS;
        m_bRunOffScreen = pSource->m_bRunOffScreen;
        m_bDeactivate = pSource->m_bDeactivate;
        m_lFrameStart = pSource->m_lFrameStart;
        m_lFrameEnd = pSource->m_lFrameEnd;
        m_bAutoStart = pSource->m_bAutoStart;
        m_Phase = pSource->m_Phase;
        Init();
    }

    // PC 0x542AE0.
    void ZVertAnim::FrameUpdate()
    {
        ZASSERT(m_pBaseGeom);
        uint32_t frameStart = 0;
        uint32_t frameStep = 0;
        uint32_t keyCount = 0;
        if (!g_pRenderDll->m_pPrimControl->GetPrimVertAnim(
                m_pBaseGeom->BaseGeom()->m_lPrim, &frameStart, &frameStep, &keyCount))
        {
            Remove();
            return;
        }
        if (keyCount <= 1 || frameStep == 0)
            return;

        const int64_t elapsed = static_cast<int64_t>(g_pSysInterface->FrameTime.secs - m_fStartTime.secs);
        const int64_t frameTicks = (static_cast<int64_t>(frameStart) << 10)
            + static_cast<int64_t>(m_fFPS) * elapsed;
        const int64_t endTicks = static_cast<int64_t>(frameStart + frameStep * (keyCount - 1)) << 10;
        if (!m_bLoop && frameTicks > endTicks)
        {
            if (m_bDelete)
            {
                ZGROUP* pParent = m_pBaseGeom->BaseGeom()->ParentGroup();
                if (m_bDeleteEmptyParent && pParent && pParent->m_NrAttachGeom == 1)
                    pParent->Delete();
                else
                    m_pBaseGeom->Delete();
            }
            else if (m_bDeactivate)
                m_pBaseGeom->MakeInactive();
            else
                DeactivateFrameUpdate();
            return;
        }

        const float cycle = static_cast<float>(frameStep * (keyCount - 1));
        const float relative = static_cast<float>(frameTicks - (static_cast<int64_t>(frameStart) << 10)) / 1024.0f;
        m_fFrameNr = static_cast<float>(frameStart) + std::fmod(relative + static_cast<float>(m_lFrameStart), cycle);
        g_pRenderDll->m_pPrimControl->SetPrimFrameNr(m_pBaseGeom->BaseGeom(), m_fFrameNr);
    }

    // PC 0x542900.
    int ZVertAnim::Command(ZMSGID command, ZDATA)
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
            ZASSERT(m_pBaseGeom);
            g_pRenderDll->m_pPrimControl->SetPrimFrameNr(m_pBaseGeom->BaseGeom(), m_fFrameNr);
        }
        else if (command == m_msgActivate.m_Value)
        {
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->MakeActive();
            ActivateFrameUpdate(false);
            m_fStartTime = g_pSysInterface->FrameTime;
            m_fFrameNr = 0.0f;
            FrameUpdate();
        }
        return 0;
    }

    namespace cProperties
    {
        static ZEnumEntry PhaseEntries[] = {
            {nullptr, ZVertAnim::eNeutral, "eNeutral"},
            {&PhaseEntries[0], ZVertAnim::eRandom, "eRandom"},
            {&PhaseEntries[1], ZVertAnim::eSiblingSharedRandom, "eSiblingSharedRandom"}};
        static ZEnumInfo PhaseInfo{&PhaseEntries[2], "ZVertAnim::EPhase", sizeof(ZVertAnim::EPhase)};

        static RTP::ZEnumProperty Phase{{nullptr, "m_Phase", 1}, &RTP::VirtualTables::Enum, CLASS_PROPERTY(ZVertAnim, m_Phase), &PhaseInfo};
        static RTP::ZDataProperty<bool> AutoStart{{Phase, "m_bAutoStart", 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(ZVertAnim, m_bAutoStart)};
        static RTP::ZDataProperty<bool> Loop{{AutoStart, "m_bLoop", 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(ZVertAnim, m_bLoop)};
        static RTP::ZDataProperty<bool> Deactivate{{Loop, "m_bDeactivate", 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(ZVertAnim, m_bDeactivate)};
        static RTP::ZDataProperty<bool> DeleteEmptyParent{{Deactivate, "m_bDeleteEmptyParent", 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(ZVertAnim, m_bDeleteEmptyParent)};
        static RTP::ZDataProperty<bool> Delete{{DeleteEmptyParent, "m_bDelete", 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(ZVertAnim, m_bDelete)};
        static RTP::ZDataProperty<bool> ForceUpdate{{Delete, "m_bForceUpdate", 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(ZVertAnim, m_bForceUpdate)};
        static RTP::ZDataProperty<bool> RunOffScreen{{ForceUpdate, "m_bRunOffScreen", 1}, &RTP::VirtualTables::Data_bool, CLASS_PROPERTY(ZVertAnim, m_bRunOffScreen)};
        static RTP::ZDataProperty<float> FPS{{RunOffScreen, "m_fFPS", 1}, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZVertAnim, m_fFPS)};
        static RTP::ZDataProperty<uint> FrameEnd{{FPS, "m_lFrameEnd", 1}, &RTP::VirtualTables::Data_uint, CLASS_PROPERTY(ZVertAnim, m_lFrameEnd)};
        static RTP::ZDataProperty<uint> FrameStart{{FrameEnd, "m_lFrameStart", 1}, &RTP::VirtualTables::Data_uint, CLASS_PROPERTY(ZVertAnim, m_lFrameStart)};
        static RTP::ZDataProperty<float> FrameNr{{FrameStart, "m_fFrameNr", 2}, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZVertAnim, m_fFrameNr)};
        static RTP::ZDataProperty<ZMsg> Activate{{FrameNr, "m_msgActivate", 1}, &RTP::VirtualTables::Data_ZMsg, CLASS_PROPERTY(ZVertAnim, m_msgActivate)};
    }

    DEFINE_ROUT_CLASS(ZVertAnim, ZSTDOBJ, VertAnim, 100, 48, 0x00811AE0, cProperties::Activate, ZEventBase);
}
