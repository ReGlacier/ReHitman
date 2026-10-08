#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/REFTAB.h>

namespace Hitman
{
    class ZHM3Actor;

    class ZLightSwitch : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        struct SActorSwitchDist
        {
            Glacier::ZREF m_rActor;
            Glacier::ZREF m_rLightSwitch;
            float m_fDistance;
        };

        DECLARE_ROUT_CLASS(ZLightSwitch, ZGEOM, LightSwitch, 32, 0);

        STATIC_CLASS_VAR(ZLightSwitch, Glacier::ZMessageResolver, s_msgToggleOn);
        STATIC_CLASS_VAR(ZLightSwitch, Glacier::ZMessageResolver, s_msgToggleOff);
        STATIC_CLASS_VAR(ZLightSwitch, Glacier::ZMessageResolver, s_msgToggleOnAsFriends);
        STATIC_CLASS_VAR(ZLightSwitch, Glacier::ZMessageResolver, s_msgToggleOffAsFriends);
        STATIC_CLASS_VAR(ZLightSwitch, Glacier::ZMessageResolver, s_msgActionMessage);
        STATIC_CLASS_VAR(ZLightSwitch, Glacier::ZMessageResolver, s_msgActivateDelayed);
        STATIC_CLASS_VAR(ZLightSwitch, Glacier::ZMessageResolver, s_msgDeactivateDelayed);
        STATIC_CLASS_VAR(ZLightSwitch, Glacier::ZMessageResolver, s_msgMainPowerOn);
        STATIC_CLASS_VAR(ZLightSwitch, Glacier::ZMessageResolver, s_msgMainPowerOff);

        ZLightSwitch();
        ~ZLightSwitch() override = default;

        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void PostInit() override;
        void FrameUpdate() override;
        int Command(Glacier::ZMSGID command, Glacier::ZDATA data) override;

        bool IsSubscribed(const ZHM3Actor* actor) const;
        void AddAffectedRooms(Glacier::REFTAB* rooms);
        void RemoveBrokenLights();
        void PopulateOnOffLists();
        void SendMessageToFriendSwitches(Glacier::ZMSGID command, bool translate);
        void PlaySwitchSound();
        void SetLightStateInAffectedRooms(uint32_t state);
        void AddOnGeoms(Glacier::REFTAB* geoms);
        void AddOffGeoms(Glacier::REFTAB* geoms);
        void Toggle(bool oneOnly, bool ignoreMainPower);
        uint32_t FindActors(SActorSwitchDist* actors, uint32_t maxCount) const;
        void NotifyLevelControl(bool force);
        void CheckIfAllBroken();

        Glacier::ZAUDIOREF m_rSwitchSound;
        Glacier::REFTAB m_AffectedRooms;
        bool m_bInitiallyOn;
        RE_ADD_PADDING(3);
        Glacier::REFTAB m_OnGeoms;
        Glacier::REFTAB m_OffGeoms;
        Glacier::REFTAB m_FriendSwitches;
        Glacier::ZGEOM* m_pParentSwitch;
        Glacier::REFTAB m_List;
        bool m_bState;
        bool m_bAllBroken;
        bool m_bMainPower;
        RE_ADD_PADDING(1);
        Glacier::REFTAB m_Subscribers;
        float m_fDelay;
    };

    RE_VERIFY_SIZE(ZLightSwitch::SActorSwitchDist, 0xC);
    RE_VERIFY_SIZE(ZLightSwitch, 0xEC);
    RE_VERIFY_OFFSET(ZLightSwitch, m_rSwitchSound, 0x30);
    RE_VERIFY_OFFSET(ZLightSwitch, m_AffectedRooms, 0x34);
    RE_VERIFY_OFFSET(ZLightSwitch, m_bInitiallyOn, 0x50);
    RE_VERIFY_OFFSET(ZLightSwitch, m_OnGeoms, 0x54);
    RE_VERIFY_OFFSET(ZLightSwitch, m_OffGeoms, 0x70);
    RE_VERIFY_OFFSET(ZLightSwitch, m_FriendSwitches, 0x8C);
    RE_VERIFY_OFFSET(ZLightSwitch, m_pParentSwitch, 0xA8);
    RE_VERIFY_OFFSET(ZLightSwitch, m_List, 0xAC);
    RE_VERIFY_OFFSET(ZLightSwitch, m_bState, 0xC8);
    RE_VERIFY_OFFSET(ZLightSwitch, m_bAllBroken, 0xC9);
    RE_VERIFY_OFFSET(ZLightSwitch, m_bMainPower, 0xCA);
    RE_VERIFY_OFFSET(ZLightSwitch, m_Subscribers, 0xCC);
    RE_VERIFY_OFFSET(ZLightSwitch, m_fDelay, 0xE8);
}
