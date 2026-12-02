#include <BloodMoney/Background/ZLightSwitch.h>

#include <BloodMoney/Background/ZAffectedByLightSwitch.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace LightSwitchProperties
    {
        static Glacier::RTP::ZDataProperty<float> Delay{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_fDelay", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZLightSwitch, m_fDelay)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> Subscribers{
            .m_Node = {.m_Next = Delay, .m_Name = "m_Subscribers", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZLightSwitch, m_Subscribers)};
        static Glacier::RTP::ZDataProperty<bool> MainPower{
            .m_Node = {.m_Next = Subscribers, .m_Name = "m_bMainPower", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZLightSwitch, m_bMainPower)};
        static Glacier::RTP::ZDataProperty<bool> AllBroken{
            .m_Node = {.m_Next = MainPower, .m_Name = "m_bAllBroken", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZLightSwitch, m_bAllBroken)};
        static Glacier::RTP::ZDataProperty<bool> State{
            .m_Node = {.m_Next = AllBroken, .m_Name = "m_bState", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZLightSwitch, m_bState)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> OffGeoms{
            .m_Node = {.m_Next = State, .m_Name = "m_OffGeoms", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZLightSwitch, m_OffGeoms)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> OnGeoms{
            .m_Node = {.m_Next = OffGeoms, .m_Name = "m_OnGeoms", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZLightSwitch, m_OnGeoms)};
        static Glacier::RTP::ZDataProperty<bool> InitiallyOn{
            .m_Node = {.m_Next = OnGeoms, .m_Name = "m_bInitiallyOn", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZLightSwitch, m_bInitiallyOn)};
        static Glacier::RTP::ZDataProperty<Glacier::REFTAB> AffectedRooms{
            .m_Node = {.m_Next = InitiallyOn, .m_Name = "m_AffectedRooms", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(ZLightSwitch, m_AffectedRooms)};
        static Glacier::RTP::ZDataProperty<Glacier::ZAUDIOREF> SwitchSound{
            .m_Node = {.m_Next = AffectedRooms, .m_Name = "m_rSwitchSound", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAUDIOREF,
            .m_Offset = CLASS_PROPERTY(ZLightSwitch, m_rSwitchSound)};
    }

    namespace
    {
        constexpr Glacier::ZMSGID kSubscribe = 0x85C;
        constexpr Glacier::ZMSGID kNotifyLevelControl = 0x857;

        ZAffectedByLightSwitch* GetAffected(Glacier::ZGEOM* geom)
        {
            return geom ? static_cast<ZAffectedByLightSwitch*>(geom->FindEvent("AffectedByLightSwitch")) : nullptr;
        }
    }

    ZLightSwitch::ZLightSwitch()
        : m_AffectedRooms(5, 0)
        , m_OnGeoms(1, 0)
        , m_OffGeoms(1, 0)
        , m_FriendSwitches(2, 0)
        , m_pParentSwitch(nullptr)
        , m_List(5, 0)
        , m_bState(true)
        , m_bAllBroken(false)
        , m_bMainPower(true)
        , m_Subscribers(1, 0)
        , m_fDelay(0.1f)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZLightSwitch::GetProperties() const
    {
        return Info;
    }

    void ZLightSwitch::Init()
    {
        ZASSERT(m_pBaseGeom);
        Glacier::ZROOM* ownerRoom = m_pBaseGeom->BaseGeom()->GetOwnerRoom();
        ZASSERT(ownerRoom);

        if (m_pParentSwitch)
        {
            auto* parent = static_cast<ZLightSwitch*>(m_pParentSwitch->FindEvent("LightSwitch"));
            ZASSERT(parent);
            if (!m_bInitiallyOn)
                parent->m_bInitiallyOn = false;
            parent->AddAffectedRooms(&m_AffectedRooms);
            parent->AddOnGeoms(&m_OnGeoms);
            parent->AddOffGeoms(&m_OffGeoms);
            m_AffectedRooms.Clear();
            m_OnGeoms.Clear();
            m_OffGeoms.Clear();
            return;
        }

        if (ownerRoom != Glacier::g_pSysInterface->m_pEngineData->m_pRoot)
            m_AffectedRooms.AddUnique(ownerRoom->GetRef());

        if (Glacier::ZGROUP* parentGroup = m_pBaseGeom->Parent())
        {
            Glacier::ZBaseGeom* base = parentGroup->BaseGeom();
            while (base)
            {
                Glacier::ZGEOM* geom = base->GetGeom();
                if (geom && geom != m_pBaseGeom && !geom->IsDerivedFrom<Glacier::ZGROUP>())
                {
                    if (auto* event = static_cast<ZLightSwitch*>(geom->FindEvent("LightSwitch")))
                    {
                        m_FriendSwitches.AddUnique(geom->GetRef());
                        event->m_pParentSwitch = m_pBaseGeom;
                    }
                }
                parentGroup->RecurGetNext(&base);
            }
        }

        if (m_OnGeoms.Count() > 0)
            AddOnGeoms(&m_OnGeoms);
        if (m_OffGeoms.Count() > 0)
            AddOffGeoms(&m_OffGeoms);
    }

    void ZLightSwitch::Init2()
    {
        if (!m_pParentSwitch)
        {
            PopulateOnOffLists();
            m_bState = m_bInitiallyOn;
        }

        ZASSERT(m_pBaseGeom);
        Glacier::ZROOM* room = m_pBaseGeom->BaseGeom()->GetOwnerRoom();
        if (room && room != Glacier::g_pSysInterface->m_pEngineData->m_pRoot)
        {
            Glacier::ZAction* action = Glacier::ZAction::AddAction(
                m_pBaseGeom, "AllLevels/Actions/ToggleLight", "ToggleLight",
                Glacier::AT_USELIGHTSWITCH, s_msgActionMessage, m_pBaseGeom->GetRef(), 100, 50);
            ZASSERT(action);
            if (action)
                action->Show();
        }
    }

    void ZLightSwitch::PostInit()
    {
        if (m_pParentSwitch)
            return;
        if (!m_bAllBroken && m_bMainPower)
            Toggle(false, false);
        SendMessageToFriendSwitches(m_bState ? s_msgToggleOn : s_msgToggleOff, true);
    }

    void ZLightSwitch::FrameUpdate()
    {
        if (m_fDelay > 0.0f)
        {
            m_fDelay -= Glacier::g_pSysInterface->m_fActualTimeDelta;
            return;
        }
        m_fDelay = 0.1f;
        if (m_List.Count() == 0)
            DeactivateFrameUpdate();
        if (m_bAllBroken || !m_bMainPower)
            return;
        RemoveBrokenLights();
        Toggle(true, false);
    }

    int ZLightSwitch::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        if (m_pParentSwitch)
        {
            if (command == s_msgActivateDelayed || command == s_msgDeactivateDelayed ||
                command == s_msgMainPowerOn || command == s_msgMainPowerOff)
            {
                m_pParentSwitch->SendCommand(command, data, nullptr);
            }
            else if (command == s_msgActionMessage || command == s_msgToggleOn || command == s_msgToggleOff)
            {
                PlaySwitchSound();
                SendMessageToFriendSwitches(command, false);
            }
            else if (command == s_msgToggleOnAsFriends)
            {
                m_bState = true;
            }
            else if (command == s_msgToggleOffAsFriends)
            {
                m_bState = false;
            }
            return 0;
        }

        if (command == kSubscribe)
        {
            if (data && *static_cast<Glacier::ZREF*>(data) != 0)
                m_Subscribers.AddUnique(*static_cast<Glacier::ZREF*>(data));
            return 0;
        }
        if (command == s_msgActivateDelayed)
        {
            m_bState = false;
            ActivateFrameUpdate(false);
            return 0;
        }
        if (command == s_msgDeactivateDelayed)
        {
            m_bState = true;
            ActivateFrameUpdate(false);
            return 0;
        }
        if (command == s_msgToggleOn || command == s_msgToggleOff)
        {
            PlaySwitchSound();
            const bool requested = command == s_msgToggleOn;
            if (m_bState == requested)
                return 0;
            m_bState = requested;
            Toggle(false, false);
            NotifyLevelControl(false);
            SendMessageToFriendSwitches(command, true);
            return 0;
        }
        if (command == s_msgActionMessage)
        {
            PlaySwitchSound();
            m_bState = !m_bState;
            Toggle(false, false);
            NotifyLevelControl(false);
            SendMessageToFriendSwitches(m_bState ? s_msgToggleOn : s_msgToggleOff, true);
            return 0;
        }
        if (command == s_msgMainPowerOn && !m_bMainPower)
        {
            m_bMainPower = true;
            if (m_bState && !m_bAllBroken)
            {
                Toggle(false, false);
                NotifyLevelControl(false);
            }
        }
        else if (command == s_msgMainPowerOff && m_bMainPower)
        {
            m_bMainPower = false;
            if (m_bState && !m_bAllBroken)
            {
                Toggle(false, true);
                NotifyLevelControl(true);
            }
            SetLightStateInAffectedRooms(2);
        }
        return 0;
    }

    bool ZLightSwitch::IsSubscribed(const ZHM3Actor* actor) const
    {
        if (!actor)
            return false;
        return m_Subscribers.Count() == 0 || m_Subscribers.Exists(actor->GetRef());
    }

    void ZLightSwitch::AddAffectedRooms(Glacier::REFTAB* rooms)
    {
        ZASSERT(!m_pParentSwitch);
        if (!rooms)
            return;
        Glacier::RefRun run;
        rooms->RunInitNxtRef(&run);
        for (Glacier::ZREF ref = rooms->RunNxtRef(&run); run; ref = rooms->RunNxtRef(&run))
            m_AffectedRooms.AddUnique(ref);
    }

    void ZLightSwitch::RemoveBrokenLights()
    {
        Glacier::RefRun run;
        m_List.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_List.RunNxtRef(&run); run; ref = m_List.RunNxtRef(&run))
        {
            Glacier::ZGEOM* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (!geom || !geom->FindEvent("AffectedByLightSwitch"))
                m_List.RunDelRef(&run);
        }
    }

    void ZLightSwitch::PopulateOnOffLists()
    {
        m_List.Clear();
        Glacier::RefRun roomRun;
        m_AffectedRooms.RunInitNxtRef(&roomRun);
        for (Glacier::ZREF roomRef = m_AffectedRooms.RunNxtRef(&roomRun); roomRun; roomRef = m_AffectedRooms.RunNxtRef(&roomRun))
        {
            auto* room = static_cast<Glacier::ZROOM*>(Glacier::ZGEOM::RefToPtr(roomRef));
            if (!room || !room->IsDerivedFrom<Glacier::ZROOM>())
                continue;
            room->m_LightSwitches.AddUnique(m_pBaseGeom->GetRef());
            Glacier::RefRun friendRun;
            m_FriendSwitches.RunInitNxtRef(&friendRun);
            for (Glacier::ZREF ref = m_FriendSwitches.RunNxtRef(&friendRun); friendRun; ref = m_FriendSwitches.RunNxtRef(&friendRun))
                room->m_LightSwitches.AddUnique(ref);

            Glacier::ZBaseGeom* base = room->BaseGeom();
            while (base)
            {
                Glacier::ZGEOM* geom = base->GetGeom();
                if (auto* affected = GetAffected(geom); affected && !affected->m_bRegisteredWithSwitch)
                {
                    m_List.AddUnique(geom->GetRef());
                    affected->m_bRegisteredWithSwitch = true;
                }
                room->RecurGetNext(&base);
            }
        }
    }

    void ZLightSwitch::SendMessageToFriendSwitches(Glacier::ZMSGID command, bool translate)
    {
        if (translate)
        {
            if (command == s_msgToggleOn)
                command = s_msgToggleOnAsFriends;
            else if (command == s_msgToggleOff)
                command = s_msgToggleOffAsFriends;
        }
        if (m_pParentSwitch)
        {
            m_pParentSwitch->SendCommand(command, nullptr, nullptr);
            return;
        }
        Glacier::RefRun run;
        m_FriendSwitches.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_FriendSwitches.RunNxtRef(&run); run; ref = m_FriendSwitches.RunNxtRef(&run))
            if (auto* geom = Glacier::ZGEOM::RefToPtr(ref))
                geom->SendCommand(command, nullptr, nullptr);
    }

    void ZLightSwitch::PlaySwitchSound()
    {
        if (m_rSwitchSound == 0 || !m_pBaseGeom)
            return;
        Glacier::ZGROUP* group = m_pBaseGeom->Parent();
        if (!group)
            return;
        Glacier::ZVector3 position;
        m_pBaseGeom->GetPos(position);
        float direction[3] = {0.0f, -1.0f, 0.0f};
        group->AddSound3d(direction, &position.x, m_rSwitchSound, 0, 0, 0);
    }

    void ZLightSwitch::SetLightStateInAffectedRooms(uint32_t state)
    {
        Glacier::RefRun run;
        m_AffectedRooms.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_AffectedRooms.RunNxtRef(&run); run; ref = m_AffectedRooms.RunNxtRef(&run))
        {
            Glacier::ZGEOM* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (geom && geom->IsDerivedFrom<Glacier::ZROOM>())
                static_cast<Glacier::ZROOM*>(geom)->m_iLightState = state;
        }
    }

    void ZLightSwitch::AddOnGeoms(Glacier::REFTAB* geoms)
    {
        ZASSERT(!m_pParentSwitch);
        if (!geoms)
            return;
        Glacier::RefRun run;
        geoms->RunInitNxtRef(&run);
        for (Glacier::ZREF ref = geoms->RunNxtRef(&run); run; ref = geoms->RunNxtRef(&run))
        {
            Glacier::ZGEOM* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (!geom)
            {
                geoms->RunDelRef(&run);
                continue;
            }
            m_OnGeoms.AddUnique(ref);
            if (auto* affected = GetAffected(geom))
            {
                ZASSERT(!affected->m_bRegisteredWithSwitch);
                affected->m_bRegisteredWithSwitch = true;
            }
        }
    }

    void ZLightSwitch::AddOffGeoms(Glacier::REFTAB* geoms)
    {
        ZASSERT(!m_pParentSwitch);
        if (!geoms)
            return;
        Glacier::RefRun run;
        geoms->RunInitNxtRef(&run);
        for (Glacier::ZREF ref = geoms->RunNxtRef(&run); run; ref = geoms->RunNxtRef(&run))
        {
            Glacier::ZGEOM* geom = Glacier::ZGEOM::RefToPtr(ref);
            if (!geom)
            {
                geoms->RunDelRef(&run);
                continue;
            }
            m_OffGeoms.AddUnique(ref);
            if (auto* affected = GetAffected(geom))
            {
                ZASSERT(!affected->m_bRegisteredWithSwitch);
                affected->m_bRegisteredWithSwitch = true;
            }
        }
    }

    void ZLightSwitch::Toggle(bool oneOnly, bool ignoreMainPower)
    {
        if (m_bAllBroken || (!m_bMainPower && !ignoreMainPower))
            return;
        RemoveBrokenLights();
        const bool state = m_bMainPower ? m_bState : false;

        auto apply = [oneOnly](Glacier::REFTAB& refs, bool active, bool affectedOnly) {
            Glacier::RefRun run;
            refs.RunInitNxtRef(&run);
            for (Glacier::ZREF ref = refs.RunNxtRef(&run); run; ref = refs.RunNxtRef(&run))
            {
                Glacier::ZGEOM* geom = Glacier::ZGEOM::RefToPtr(ref);
                if (geom)
                {
                    if (auto* affected = GetAffected(geom))
                        affected->SetActive(active);
                    else if (!affectedOnly)
                    {
                        if (active) geom->MakeActive(); else geom->MakeInactive();
                    }
                }
                if (oneOnly)
                {
                    refs.RunDelRef(&run);
                    break;
                }
            }
        };
        apply(m_List, state, true);
        apply(m_OnGeoms, state, false);
        apply(m_OffGeoms, !state, false);
        SetLightStateInAffectedRooms(m_bState ? 1u : 0u);
    }

    uint32_t ZLightSwitch::FindActors(SActorSwitchDist* actors, uint32_t maxCount) const
    {
        if (!actors || maxCount == 0)
            return 0;
        uint32_t count = 0;
        Glacier::RefRun roomRun;
        const_cast<Glacier::REFTAB&>(m_AffectedRooms).RunInitNxtRef(&roomRun);
        for (Glacier::ZREF roomRef = const_cast<Glacier::REFTAB&>(m_AffectedRooms).RunNxtRef(&roomRun);
             roomRun; roomRef = const_cast<Glacier::REFTAB&>(m_AffectedRooms).RunNxtRef(&roomRun))
        {
            Glacier::ZGEOM* roomGeom = Glacier::ZGEOM::RefToPtr(roomRef);
            if (!roomGeom || !roomGeom->IsDerivedFrom<Glacier::ZROOM>())
                continue;
            auto* room = static_cast<Glacier::ZROOM*>(roomGeom);
            Glacier::ZBaseGeom* base = room->BaseGeom();
            while (base)
            {
                Glacier::ZGEOM* geom = base->GetGeom();
                if (geom && geom->IsDerivedFrom<ZHM3Actor>())
                {
                    auto* actor = static_cast<ZHM3Actor*>(geom);
                    float distance = actor->GetDistanceToObject(m_pBaseGeom);
                    if (distance <= 2000.0f && IsSubscribed(actor))
                    {
                        Glacier::ZREF nearest = m_pBaseGeom->GetRef();
                        Glacier::RefRun friendRun;
                        const_cast<Glacier::REFTAB&>(m_FriendSwitches).RunInitNxtRef(&friendRun);
                        for (Glacier::ZREF ref = const_cast<Glacier::REFTAB&>(m_FriendSwitches).RunNxtRef(&friendRun);
                             friendRun; ref = const_cast<Glacier::REFTAB&>(m_FriendSwitches).RunNxtRef(&friendRun))
                        {
                            if (auto* friendGeom = Glacier::ZGEOM::RefToPtr(ref))
                            {
                                const float friendDistance = actor->GetDistanceToObject(friendGeom);
                                if (friendDistance < distance)
                                {
                                    distance = friendDistance;
                                    nearest = ref;
                                }
                            }
                        }
                        uint32_t insert = count < maxCount ? count++ : maxCount - 1;
                        if (count == maxCount && actors[insert].m_fDistance != 0.0f && distance >= actors[insert].m_fDistance)
                        {
                            room->RecurGetNext(&base);
                            continue;
                        }
                        actors[insert] = {actor->GetRef(), nearest, distance};
                        while (insert > 0 && actors[insert].m_fDistance < actors[insert - 1].m_fDistance)
                        {
                            const SActorSwitchDist temp = actors[insert - 1];
                            actors[insert - 1] = actors[insert];
                            actors[insert] = temp;
                            --insert;
                        }
                    }
                }
                room->RecurGetNext(&base);
            }
        }
        return count;
    }

    void ZLightSwitch::NotifyLevelControl(bool force)
    {
        if (m_pParentSwitch || ((!m_bState || m_bAllBroken || !m_bMainPower) && !force))
            return;
        SActorSwitchDist actors[8]{};
        const uint32_t count = FindActors(actors, 8);
        struct Payload
        {
            Glacier::ZREF actorRefs[8];
            Glacier::ZREF switchRefs[8];
            int32_t state;
        } payload{};
        for (uint32_t i = 0; i < count; ++i)
        {
            payload.actorRefs[i] = actors[i].m_rActor;
            payload.switchRefs[i] = actors[i].m_rLightSwitch;
        }
        payload.state = (m_bAllBroken || !m_bMainPower) ? 2 : static_cast<int32_t>(m_bState);
        auto* gameData = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (gameData && gameData->m_LevelControl)
            gameData->m_LevelControl->Command(kNotifyLevelControl, &payload);
    }

    void ZLightSwitch::CheckIfAllBroken()
    {
        ZLightSwitch* root = this;
        while (root->m_pParentSwitch)
        {
            root = static_cast<ZLightSwitch*>(root->m_pParentSwitch->FindEvent("LightSwitch"));
            ZASSERT(root);
        }
        root->RemoveBrokenLights();
        if (root->m_List.Count() > 0 || !root->m_bState)
            return;
        if (root->m_bMainPower)
        {
            root->m_bState = false;
            root->Toggle(false, false);
            root->SetLightStateInAffectedRooms(2);
        }
        root->m_bAllBroken = true;
        if (root->m_bMainPower)
            root->NotifyLevelControl(true);
    }

    DEFINE_ROUT_CLASS(ZLightSwitch, ZGEOM, LightSwitch, 32, 0,
        0x00807E04, LightSwitchProperties::SwitchSound, Glacier::ZEventBase);

    STATIC_CLASS_VAR_IMPL(ZLightSwitch, Glacier::ZMessageResolver, s_msgToggleOn, 0x009AF710, {"ToggleOn"});
    STATIC_CLASS_VAR_IMPL(ZLightSwitch, Glacier::ZMessageResolver, s_msgToggleOff, 0x009AF71C, {"ToggleOff"});
    STATIC_CLASS_VAR_IMPL(ZLightSwitch, Glacier::ZMessageResolver, s_msgToggleOnAsFriends, 0x009AF728, {"ToggleOnAsFriends"});
    STATIC_CLASS_VAR_IMPL(ZLightSwitch, Glacier::ZMessageResolver, s_msgToggleOffAsFriends, 0x009AF734, {"ToggleOffAsFriends"});
    STATIC_CLASS_VAR_IMPL(ZLightSwitch, Glacier::ZMessageResolver, s_msgActionMessage, 0x009AF740, {"ToggleLight"});
    STATIC_CLASS_VAR_IMPL(ZLightSwitch, Glacier::ZMessageResolver, s_msgActivateDelayed, 0x009AF74C, {"ActivateDelayed"});
    STATIC_CLASS_VAR_IMPL(ZLightSwitch, Glacier::ZMessageResolver, s_msgDeactivateDelayed, 0x009AF758, {"DeactivateDelayed"});
    STATIC_CLASS_VAR_IMPL(ZLightSwitch, Glacier::ZMessageResolver, s_msgMainPowerOn, 0x009AF764, {"MainPowerOn"});
    STATIC_CLASS_VAR_IMPL(ZLightSwitch, Glacier::ZMessageResolver, s_msgMainPowerOff, 0x009AF770, {"MainPowerOff"});
}
