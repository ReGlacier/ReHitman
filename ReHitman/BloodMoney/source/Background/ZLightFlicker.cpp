#include <BloodMoney/Background/ZLightFlicker.h>

#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZENVIRONMENT.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZLIGHT.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

#include <cstring>

namespace Hitman
{
    namespace LightFlickerProperties
    {
        static Glacier::RTP::ZDataProperty<float> TimeCounter{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_fTimeCounter", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZLightFlicker, m_fTimeCounter)};
        static Glacier::RTP::ZDataProperty<float> Delay{
            .m_Node = {.m_Next = TimeCounter, .m_Name = "m_fDelay", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZLightFlicker, m_fDelay)};
        static Glacier::RTP::ZDataProperty<bool> State{
            .m_Node = {.m_Next = Delay, .m_Name = "m_bState", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZLightFlicker, m_bState)};
        static Glacier::RTP::ZDataProperty<uint8_t> FlickerTime{
            .m_Node = {.m_Next = State, .m_Name = "m_iFlickerTime", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uchar,
            .m_Offset = CLASS_PROPERTY(ZLightFlicker, m_iFlickerTime)};
        static Glacier::RTP::ZDataProperty<float> OffTime{
            .m_Node = {.m_Next = FlickerTime, .m_Name = "m_fOffTime", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZLightFlicker, m_fOffTime)};
        static Glacier::RTP::ZDataProperty<float> OnTime{
            .m_Node = {.m_Next = OffTime, .m_Name = "m_fOnTime", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZLightFlicker, m_fOnTime)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> OffGeoms{
            .m_Node = {.m_Next = OnTime, .m_Name = "m_OffGeoms", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZLightFlicker, m_OffGeoms)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> OnGeoms{
            .m_Node = {.m_Next = OffGeoms, .m_Name = "m_OnGeoms", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZLightFlicker, m_OnGeoms)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> Sound{
            .m_Node = {.m_Next = OnGeoms, .m_Name = "m_rSound", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = CLASS_PROPERTY(ZLightFlicker, m_rSound)};
    }

    ZLightFlicker::ZLightFlicker()
        : m_OnGeoms(1, 0)
        , m_OffGeoms(1, 0)
        , m_pAffectedByLightSwitch(nullptr)
        , m_bState(true)
        , m_fDelay(0.0f)
    {
        const uint32_t sentinel = 0x7E958599;
        std::memcpy(&m_fTimeCounter, &sentinel, sizeof(sentinel));
    }

    const Glacier::RTP::ZPropertyInfo& ZLightFlicker::GetProperties() const
    {
        return Info;
    }

    void ZLightFlicker::Init()
    {
        ZASSERT(m_pBaseGeom);
        m_pAffectedByLightSwitch = static_cast<ZAffectedByLightSwitch*>(m_pBaseGeom->FindEvent("AffectedByLightSwitch"));
        if (!m_pAffectedByLightSwitch)
            ActivateFrameUpdate(false);
    }

    void ZLightFlicker::FrameUpdate()
    {
        if (m_pAffectedByLightSwitch && !m_pAffectedByLightSwitch->m_bActive)
            return;

        if (m_iFlickerTime != 0)
        {
            if (static_cast<float>(m_iFlickerTime) < m_fTimeCounter && m_bState)
            {
                DeactivateFrameUpdate();
                return;
            }
            m_fTimeCounter += Glacier::g_pSysInterface->m_fActualTimeDelta;
        }

        if (m_fDelay > 0.0f)
        {
            m_fDelay -= Glacier::g_pSysInterface->m_fActualTimeDelta;
            return;
        }

        m_bState = !m_bState;
        Toggle();
        const float scale = static_cast<float>(Glacier::g_pSysInterface->Rand(const_cast<char*>(__FILE__), __LINE__) % 101) * 0.01f;
        m_fDelay = scale * (m_bState ? m_fOnTime : m_fOffTime);
    }

    void ZLightFlicker::SetActive(bool active)
    {
        if (!active || m_fOffTime == 0.0f)
            DeactivateFrameUpdate();
        else if (!m_pAffectedByLightSwitch || Glacier::g_pSysInterface->m_lFrameCount > 2)
        {
            m_fTimeCounter = 0.0f;
            ActivateFrameUpdate(false);
        }
    }

    void ZLightFlicker::SetActive(Glacier::ZGEOM* geom, bool active)
    {
        ZASSERT(geom);
        if (geom->IsDerivedFrom<Glacier::ZLIGHT>())
        {
            if ((geom->BaseGeom()->Control() & Glacier::ZCINACTIVE) == 0)
                static_cast<Glacier::ZLIGHT*>(geom)->SetMultiplier(active ? 1.0f : 0.0f);
            return;
        }
        if (geom->IsDerivedFrom<Glacier::ZENVIRONMENT>())
        {
            static_cast<Glacier::ZENVIRONMENT*>(geom)->ToggleColor(active);
            if (Glacier::g_pSysInterface->m_lFrameCount > 2 && Glacier::g_pSysInterface->WindowFirst)
                Glacier::g_pSysInterface->WindowFirst->InvalidateDraw();
            return;
        }
        if ((geom->BaseGeom()->Control() & Glacier::ZCINACTIVE) == 0)
            geom->Hide(!active);
    }

    void ZLightFlicker::Toggle()
    {
        if (m_pAffectedByLightSwitch)
        {
            m_pAffectedByLightSwitch->SetActiveAll(m_bState);
        }
        else if (m_OnGeoms.Count() != 0 || m_OffGeoms.Count() != 0)
        {
            Glacier::RefRun run;
            m_OnGeoms.RunInitNxtRef(&run);
            for (Glacier::ZREF ref = m_OnGeoms.RunNxtRef(&run); run; ref = m_OnGeoms.RunNxtRef(&run))
                SetActive(Glacier::ZGEOM::RefToPtr(ref), m_bState);
            m_OffGeoms.RunInitNxtRef(&run);
            for (Glacier::ZREF ref = m_OffGeoms.RunNxtRef(&run); run; ref = m_OffGeoms.RunNxtRef(&run))
                SetActive(Glacier::ZGEOM::RefToPtr(ref), !m_bState);
        }
        else
        {
            SetActive(m_pBaseGeom, m_bState);
        }
        PlaySound();
    }

    void ZLightFlicker::PlaySound()
    {
        if (m_rSound == 0)
            return;
        ZASSERT(m_pBaseGeom);
        Glacier::ZVector3 position;
        m_pBaseGeom->GetPos(position);
        Glacier::ZGROUP* group = m_pBaseGeom->Parent();
        if (!group)
            return;
        float direction[3] = {0.0f, -1.0f, 0.0f};
        const Glacier::SREF ref = group->AddSound3d(direction, &position.x, m_rSound, 0, 0, 0);
        if (auto* sound = Glacier::g_pEngineData->SRefToPtr(ref))
        {
            sound->m_fInnerConeAngle = 120.0f;
            sound->m_fOuterConeAngle = 170.0f;
            sound->m_fLPCutOffFreq = 0.0f;
            sound->m_OuterConeVolume = -60;
        }
    }

    DEFINE_ROUT_CLASS(ZLightFlicker, ZGEOM, LightFlicker, 0, 0,
        0x0080B8F8, LightFlickerProperties::Sound, Glacier::ZEventBase);
}
