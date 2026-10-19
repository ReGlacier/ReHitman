#pragma once

#include <Glacier/CBaseEvent.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ScriptEngine/Common.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class ZBoxPrimitive;
}

namespace Hitman
{
    class ZWeaponStorage;

    class ZGuardQuarterController : public Glacier::CBaseEvent<Glacier::ZBoxPrimitive>
    {
    public:
        DECLARE_ROUT_CLASS(ZGuardQuarterController, ZBoxPrimitive, ZGuardQuarterController, 0, 0);

        ZGuardQuarterController();
        ~ZGuardQuarterController() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;

        void RegisterActor(Glacier::ZREF actorRef);
        void DelegateTask(Glacier::sGQCTask task);
        void AcceptTask(Glacier::sGQCTask task);
        void TaskDone(Glacier::ZREF actorRef);
        void ActorNotAvailable(Glacier::ZREF actorRef);
        bool CanAddWeaponToStorage(Glacier::ZREF weaponRef);
        void GetStoragePosDirRef(Glacier::ZVector3& position, Glacier::ZVector3& direction, Glacier::ZREF& storageRef);
        bool IsWeaponInStorage(Glacier::ZREF weaponTemplateRef);
        Glacier::ZREF GetWeaponRefFromStorage(Glacier::ZREF weaponTemplateRef);
        Glacier::ZREF GetClosestBodyBagBox(Glacier::ZGEOM* geom);
        void DecreaseBodyBagBoxCapacity(Glacier::ZREF bodyBagBoxRef);
        void PlaceWeaponInStorage(Glacier::ZREF weaponRef);
        void RemoveWeaponFromStorage(Glacier::ZREF weaponRef);
        void InitializeWeaponStorage(Glacier::ZREF weaponTemplateRef);

        Glacier::REFTAB32 m_Actors;
        char m_cAvailableActors;
        char m_cActorCount;
        bool m_bTaskAccepted;
        Glacier::ZREF m_rWeaponStorage;
        ZWeaponStorage* m_pWeaponStorage;

        // Public instance controlled by the external patch, not by native construction.
        static ZGuardQuarterController* g_pCurrentLevelGuardControl;
    };
    RE_VERIFY_SIZE(ZGuardQuarterController, 0xE8);
    RE_VERIFY_OFFSET(ZGuardQuarterController, m_Actors, 0x30);
    RE_VERIFY_OFFSET(ZGuardQuarterController, m_cAvailableActors, 0xDC);
    RE_VERIFY_OFFSET(ZGuardQuarterController, m_cActorCount, 0xDD);
    RE_VERIFY_OFFSET(ZGuardQuarterController, m_bTaskAccepted, 0xDE);
    RE_VERIFY_OFFSET(ZGuardQuarterController, m_rWeaponStorage, 0xE0);
    RE_VERIFY_OFFSET(ZGuardQuarterController, m_pWeaponStorage, 0xE4);
}
