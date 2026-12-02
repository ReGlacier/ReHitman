#include <BloodMoney/Background/ZAffectedByLightSwitch.h>

#include <BloodMoney/Background/ZLightFlicker.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZENVIRONMENT.h>
#include <Glacier/Geom/ZLIGHT.h>
#include <Glacier/Geom/ZParticleEmitter.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace AffectedProperties
    {
        static Glacier::RTP::ZDataProperty<bool> Active{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_bActive", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZAffectedByLightSwitch, m_bActive)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> OffGeoms{
            .m_Node = {.m_Next = Active, .m_Name = "m_OffGeoms", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZAffectedByLightSwitch, m_OffGeoms)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> OnGeoms{
            .m_Node = {.m_Next = OffGeoms, .m_Name = "m_OnGeoms", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZAffectedByLightSwitch, m_OnGeoms)};
    }

    ZAffectedByLightSwitch::ZAffectedByLightSwitch()
        : m_OnGeoms(1, 0)
        , m_OffGeoms(1, 0)
        , m_bActive(true)
        , m_bRegisteredWithSwitch(false)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZAffectedByLightSwitch::GetProperties() const
    {
        return Info;
    }

    void ZAffectedByLightSwitch::Init()
    {
        if (m_OnGeoms.Count() == 0 && m_OffGeoms.Count() == 0)
        {
            ZASSERT(m_pBaseGeom);
            if (m_pBaseGeom->IsDerivedFrom<Glacier::ZROOM>())
            {
                Remove();
                return;
            }
            m_OnGeoms.Add(m_pBaseGeom->GetRef());
        }

        auto prune = [](Glacier::REFTAB& refs) {
            Glacier::RefRun run;
            refs.RunInitNxtRef(&run);
            for (Glacier::ZREF ref = refs.RunNxtRef(&run); run; ref = refs.RunNxtRef(&run))
            {
                if (ref == 0 || Glacier::ZGEOM::RefToPtr(ref) == nullptr)
                    refs.RunDelRef(&run);
            }
        };
        prune(m_OnGeoms);
        prune(m_OffGeoms);
        m_bActive = true;
    }

    void ZAffectedByLightSwitch::PostInit()
    {
        SetActiveAll(m_bActive);
    }

    int ZAffectedByLightSwitch::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        ZASSERT(s_msgSetActive.m_MessageID != 0);
        ZASSERT(s_msgActivate.m_MessageID != 0);
        ZASSERT(s_msgDeactivate.m_MessageID != 0);

        if (command == s_msgSetActive)
            SetActive(data != nullptr);
        else if (command == s_msgActivate)
            SetActive(true);
        else if (command == s_msgDeactivate)
            SetActive(false);
        return 0;
    }

    void ZAffectedByLightSwitch::SetActive(bool active)
    {
        m_bActive = active;
        SetActiveAll(active);

        if (!Glacier::g_pEngineData->m_LoadingGame)
        {
            ZASSERT(m_pBaseGeom);
            if (auto* event = m_pBaseGeom->FindEvent("LightFlicker"))
                static_cast<ZLightFlicker*>(event)->SetActive(active);
        }
    }

    void ZAffectedByLightSwitch::SetActiveAll(bool active)
    {
        auto apply = [this](Glacier::REFTAB& refs, bool state) {
            Glacier::RefRun run;
            refs.RunInitNxtRef(&run);
            for (Glacier::ZREF ref = refs.RunNxtRef(&run); run; ref = refs.RunNxtRef(&run))
            {
                if (auto* geom = Glacier::ZGEOM::RefToPtr(ref))
                    SetActive(geom, state);
            }
        };
        apply(m_OnGeoms, active);
        apply(m_OffGeoms, !active);
    }

    void ZAffectedByLightSwitch::SetActive(Glacier::ZGEOM* geom, bool active)
    {
        ZASSERT(geom);
        if (geom->IsDerivedFrom<Glacier::ZENVIRONMENT>())
        {
            static_cast<Glacier::ZENVIRONMENT*>(geom)->ToggleColor(active);
            if (Glacier::g_pSysInterface->m_lFrameCount > 2 && Glacier::g_pSysInterface->WindowFirst)
                Glacier::g_pSysInterface->WindowFirst->InvalidateDraw();
            return;
        }

        if (geom->IsDerivedFrom<Glacier::ZParticleEmitter>())
        {
            if (!active)
            {
                geom->MakeInactive();
                return;
            }
            const Glacier::ZMSGID message = Glacier::g_pEngineData->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
            geom->SendCommand(message, nullptr, nullptr);
            geom->MakeActive();
            return;
        }

        if (geom->IsDerivedFrom<Glacier::ZLIGHT>())
            static_cast<Glacier::ZLIGHT*>(geom)->Activate(active);

        if (active)
            geom->MakeActive();
        else
            geom->MakeInactive();
    }

    DEFINE_ROUT_CLASS(ZAffectedByLightSwitch, ZGROUP, AffectedByLightSwitch, 0, 0,
        0x00812E7C, AffectedProperties::OnGeoms, Glacier::ZEventBase);

    STATIC_CLASS_VAR_IMPL(ZAffectedByLightSwitch, Glacier::ZMessageResolver, s_msgSetActive,
        0x009AF838, {"SetActive"});
    STATIC_CLASS_VAR_IMPL(ZAffectedByLightSwitch, Glacier::ZMessageResolver, s_msgActivate,
        0x009AF844, {"Activate"});
    STATIC_CLASS_VAR_IMPL(ZAffectedByLightSwitch, Glacier::ZMessageResolver, s_msgDeactivate,
        0x009AF850, {"Deactivate"});
}
