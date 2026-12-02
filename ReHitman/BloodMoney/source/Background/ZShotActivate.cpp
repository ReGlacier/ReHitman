#include <BloodMoney/Background/ZShotActivate.h>

#include <BloodMoney/Background/ZAffectedByLightSwitch.h>
#include <BloodMoney/Background/ZLightSwitch.h>
#include <BloodMoney/Background/ZRoomShotActivateList.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZAllocMany.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Physics/SHitInfo.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <Glacier/ZUniMemory.h>

namespace Glacier
{
    namespace ShotActivateProperties
    {
        static RTP::ZDataProperty<float> DamageThreshold{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_fDamageThreshold", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZShotActivate, m_fDamageThreshold)};
        static RTP::ZDataProperty<float> Hitpoints{
            .m_Node = {.m_Next = DamageThreshold, .m_Name = "m_fHitpoints", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZShotActivate, m_fHitpoints)};
        static RTP::ZVirtualProperty<REFTAB32> DeleteRefs{
            .m_Node = {.m_Next = Hitpoints, .m_Name = "rtDelete", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_REFTAB32,
            .m_Get = &ZShotActivate::GetrtDelete,
            .m_Set = &ZShotActivate::SetrtDelete};
        static RTP::ZVirtualProperty<REFTAB32> ActivateRefs{
            .m_Node = {.m_Next = DeleteRefs, .m_Name = "rtActivate", .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Virtual_REFTAB32,
            .m_Get = &ZShotActivate::GetrtActivate,
            .m_Set = &ZShotActivate::SetrtActivate};
        static RTP::ZDataProperty<uint8_t> Delayed{
            .m_Node = {.m_Next = ActivateRefs, .m_Name = "m_iExplosionSplashDelayed", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_uchar,
            .m_Offset = CLASS_PROPERTY(ZShotActivate, m_iExplosionSplashDelayed)};
        static RTP::ZDataProperty<ZGEOMREF> NotifyDuplicate{
            .m_Node = {.m_Next = Delayed, .m_Name = "m_rNotifyDuplicateGeom", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZShotActivate, m_rNotifyDuplicateGeom))};
        static RTP::ZDataProperty<bool> DoneOnce{
            .m_Node = {.m_Next = NotifyDuplicate, .m_Name = "m_bDoneOnce", .m_Filter = 3},
            .m_VirtualTable = &RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZShotActivate, m_bDoneOnce)};
    }

    namespace
    {
        struct SExplosionSplashData
        {
            uint8_t m_Data[12];
            float m_Damage;
        };

        void CopyRefs(const REFTAB32& refs, ZREF*& destination, int32_t& count)
        {
            if (destination)
                ZUniMemory::Free(destination);
            destination = nullptr;
            count = refs.Count();
            if (count <= 0)
                return;
            destination = static_cast<ZREF*>(ZUniMemory::Allocate(sizeof(ZREF) * count));
            RefRun run;
            const_cast<REFTAB32&>(refs).RunInitNxtRef(&run);
            int32_t index = 0;
            for (ZREF ref = const_cast<REFTAB32&>(refs).RunNxtRef(&run); run;
                 ref = const_cast<REFTAB32&>(refs).RunNxtRef(&run))
                destination[index++] = ref;
        }
    }

    ZShotActivate::ZShotActivate()
        : m_pActivate(nullptr)
        , m_pDelete(nullptr)
    {
    }

    const RTP::ZPropertyInfo& ZShotActivate::GetProperties() const
    {
        return Info;
    }

    void ZShotActivate::Init()
    {
        m_bDoneOnce = false;
        m_rNotifyDuplicateGeom = 0;
        m_iExplosionSplashDelayed = 0;
    }

    void ZShotActivate::PostInit()
    {
        RegisterObjectWithRoom(false);
    }

    void ZShotActivate::FrameUpdate()
    {
        if (m_iExplosionSplashDelayed-- == 1)
        {
            DeactivateFrameUpdate();
            SExplosionSplashData data{};
            data.m_Damage = 10.0f;
            Command(s_msgExplosionSplash, &data);
        }
    }

    int ZShotActivate::Command(ZMSGID command, ZDATA data)
    {
        if (command == s_msgCanPenetrate)
        {
            ZASSERT(m_pBaseGeom);
            const ZREF ownRef = m_pBaseGeom->GetRef();
            for (int32_t i = 0; i < m_iNumDelete; ++i)
            {
                if (m_pDelete[i] == ownRef)
                {
                    static_cast<uint8_t*>(data)[8] = true;
                    break;
                }
            }
            return 0;
        }
        if (command == s_msgExplosionSplashDelayed)
        {
            m_iExplosionSplashDelayed = 2;
            ActivateFrameUpdate(false);
            return 0;
        }
        if (command == s_msgNotifyDuplicateGeom)
        {
            m_rNotifyDuplicateGeom = static_cast<ZREF>(reinterpret_cast<uintptr_t>(data));
            return 0;
        }
        if ((command != s_msgProjectileHit && command != s_msgExplosionSplash) || m_bDoneOnce)
            return 0;

        float damage = 1.0f;
        ZBaseGeom* sourceBase = nullptr;
        if (command == s_msgProjectileHit)
        {
            auto* hit = static_cast<SHitInfo*>(data);
            ZASSERT(hit && hit->pColi);
            sourceBase = ZGeomBuffer::Instance().GeomRefToBasePtr(hit->pColi->ColiRef);
            ZGEOM* weaponGeom = ZGEOM::RefToPtr(hit->rWeapon);
            if (weaponGeom && weaponGeom->IsDerivedFrom<ZItemWeapon>())
            {
                auto* weapon = static_cast<ZItemWeapon*>(weaponGeom);
                damage = static_cast<float>(weapon->GetWeaponTemplate()->CalcDamage(weapon, hit->fRange));
            }
        }
        else
        {
            damage = static_cast<SExplosionSplashData*>(data)->m_Damage;
            ZASSERT(m_pBaseGeom);
            sourceBase = m_pBaseGeom->BaseGeom();
        }

        if (damage > m_fDamageThreshold)
            m_fHitpoints -= damage;
        if (m_fHitpoints > 0.0f)
            return 0;

        m_bDoneOnce = true;
        float adjustSound = 1.0f;
        ZASSERT(m_pBaseGeom);
        m_pBaseGeom->SendCommandRecursive(s_msgAdjustSoundGraph, &adjustSound, nullptr);
        if (!sourceBase)
        {
            Delete();
            return 0;
        }

        ZEventBase* lightFlicker = m_pBaseGeom->FindEvent("LightFlicker");
        if (!lightFlicker && m_pBaseGeom->Parent())
            lightFlicker = m_pBaseGeom->Parent()->FindEvent("LightFlicker");
        if (lightFlicker)
            lightFlicker->Delete();

        ZEventBase* affectedEvent = m_pBaseGeom->FindEvent("AffectedByLightSwitch");
        if (!affectedEvent && m_pBaseGeom->Parent() && !m_pBaseGeom->Parent()->IsDerivedFrom<ZROOM>())
            affectedEvent = m_pBaseGeom->Parent()->FindEvent("AffectedByLightSwitch");
        if (affectedEvent)
        {
            auto* affected = static_cast<Hitman::ZAffectedByLightSwitch*>(affectedEvent);
            ZROOM* ownerRoom = affected->GetGeom()->BaseGeom()->GetOwnerRoom();
            const ZREF switchRef = ownerRoom->m_LightSwitches.GetRefNr(0);
            affected->Delete();
            if (ZGEOM* switchGeom = ZGEOM::RefToPtr(switchRef))
                if (auto* lightSwitch = static_cast<Hitman::ZLightSwitch*>(switchGeom->FindEvent("LightSwitch")))
                    lightSwitch->CheckIfAllBroken();
        }

        OnActivate();
        RegisterObjectWithRoom(true);

        ZMat3x3 sourceMatrix;
        ZVector3 sourcePosition;
        sourceBase->GetMatPos(sourceMatrix, sourcePosition);
        ZGROUP* sourceParent = sourceBase->m_pParent ? static_cast<ZGROUP*>(sourceBase->m_pParent->GetGeom()) : ZROOT;

        for (int32_t i = 0; i < m_iNumActivate; ++i)
        {
            ZGEOM* activated = ZGEOM::RefToPtr(m_pActivate[i]);
            if (!activated)
                continue;
            const bool allocatedMany = activated->IsDerivedFrom<ZAllocMany>();
            if (allocatedMany)
            {
                activated = activated->DuplicateInit(sourceParent, &sourceMatrix, &sourcePosition, nullptr, true);
                if (!activated)
                    continue;
            }

            if (ZGEOM* notify = ZGEOM::RefToPtr(m_rNotifyDuplicateGeom))
            {
                const ZMSGID notifyMessage = g_pEngineData->RegisterZMsg(
                    "MSG_NOTIFYZSHOTACTIVCATEGEOM", 0, __FILE__, __LINE__);
                const ZREF activatedRef = activated->GetRef();
                m_pBaseGeom->SendCommand(notify, notifyMessage, reinterpret_cast<void*>(activatedRef));
            }

            REFTAB32 bases;
            if (activated->IsDerivedFrom<ZGROUP>())
            {
                ZBaseGeom* base = activated->BaseGeom();
                while (base)
                {
                    if ((base->Control() & (ZCDYNAMIC | ZCROOMASSIGN)) == (ZCDYNAMIC | ZCROOMASSIGN))
                        bases.Add(base->GetRef());
                    activated->RecurGetNext(&base);
                }
            }
            else if ((activated->BaseGeom()->Control() & (ZCDYNAMIC | ZCROOMASSIGN)) == (ZCDYNAMIC | ZCROOMASSIGN))
            {
                bases.Add(activated->BaseGeom()->GetRef());
            }

            RefRun run;
            bases.RunInitNxtRef(&run);
            for (ZREF ref = bases.RunNxtRef(&run); run; ref = bases.RunNxtRef(&run))
            {
                ZBaseGeom* base = ZGeomBuffer::Instance().GeomRefToBasePtr(ref);
                if (!base)
                    continue;
                ZMat3x3 rootMatrix;
                ZVector3 rootPosition;
                base->GetRootTM(rootMatrix, rootPosition);
                ZROOT->AttachGeom(base, true);
                base->SetRootTM(rootMatrix, rootPosition);
                if (base != activated->BaseGeom())
                {
                    if (!allocatedMany && base->GetGeom())
                        base->GetGeom()->DoInit();
                    base->MakeActive();
                    base->SendCommandRecursive(s_msgActivate, nullptr, nullptr);
                }
                const ZMSGID setPosition = g_pEngineData->RegisterZMsg("SetPosition", 0, __FILE__, __LINE__);
                base->SendCommand(setPosition, &rootPosition, nullptr);
            }

            if (!allocatedMany)
                activated->DoInit();
            activated->MakeActive();
            activated->SendCommandRecursive(s_msgActivate, nullptr, nullptr);
            if (command == s_msgExplosionSplash)
                activated->SendCommandRecursive(s_msgExplosionSplashDelayed, data, nullptr);
        }

        bool deleteAttached = false;
        for (int32_t i = 0; i < m_iNumDelete; ++i)
        {
            ZGEOM* geom = ZGEOM::RefToPtr(m_pDelete[i]);
            if (!geom)
                continue;
            if (geom == m_pBaseGeom)
                deleteAttached = true;
            else
                geom->Delete();
        }
        if (deleteAttached)
            m_pBaseGeom->Delete();
        else
            Delete();
        return 0;
    }

    void ZShotActivate::End()
    {
        if (m_pActivate)
        {
            ZUniMemory::Free(m_pActivate);
            m_pActivate = nullptr;
        }
        if (m_pDelete)
        {
            ZUniMemory::Free(m_pDelete);
            m_pDelete = nullptr;
        }
        RegisterObjectWithRoom(true);
    }

    void ZShotActivate::OnActivate()
    {
    }

    void ZShotActivate::RegisterObjectWithRoom(bool remove)
    {
        ZASSERT(m_pBaseGeom);
        ZGROUP* parent = m_pBaseGeom->Parent();
        while (parent && !parent->IsDerivedFrom<ZROOM>())
            parent = parent->Parent();
        if (!parent || parent == ZROOT)
            return;
        auto* list = static_cast<ZRoomShotActivateList*>(parent->FindEvent("RoomShotActivateList"));
        if (!list && !remove)
            list = static_cast<ZRoomShotActivateList*>(parent->AddEvent("ZROOM_RoomShotActivateList"));
        if (!list)
            return;
        if (remove)
            list->m_List.RemoveIfExists(m_pBaseGeom->GetRef());
        else
            list->m_List.AddUnique(m_pBaseGeom->GetRef());
    }

    void ZShotActivate::GetrtActivate(REFTAB32&)
    {
    }

    void ZShotActivate::SetrtActivate(const REFTAB32& refs)
    {
        CopyRefs(refs, m_pActivate, m_iNumActivate);
    }

    void ZShotActivate::GetrtDelete(REFTAB32&)
    {
    }

    void ZShotActivate::SetrtDelete(const REFTAB32& refs)
    {
        CopyRefs(refs, m_pDelete, m_iNumDelete);
    }

    DEFINE_ROUT_CLASS(ZShotActivate, ZSTDOBJ, ShotActivate, 0, 0,
        0x008139C8, ShotActivateProperties::DoneOnce, ZEventBase);

    STATIC_CLASS_VAR_IMPL(ZShotActivate, ZMessageResolver, s_msgProjectileHit, 0x009A15A8, {"ProjectileHit"});
    STATIC_CLASS_VAR_IMPL(ZShotActivate, ZMessageResolver, s_msgCanPenetrate, 0x009A15B4, {"CanPenetrate"});
    STATIC_CLASS_VAR_IMPL(ZShotActivate, ZMessageResolver, s_msgAdjustSoundGraph, 0x009A15C0, {"MsgAdjustSoundGraph"});
    STATIC_CLASS_VAR_IMPL(ZShotActivate, ZMessageResolver, s_msgNotifyDuplicateGeom, 0x009A15CC, {"MSG_NOTIFYDUPLICATEGEOM"});
    STATIC_CLASS_VAR_IMPL(ZShotActivate, ZMessageResolver, s_msgActivate, 0x009A15D8, {"Activate"});
    STATIC_CLASS_VAR_IMPL(ZShotActivate, ZMessageResolver, s_msgExplosionSplash, 0x009A15E4, {"ExplosionSplash"});
    STATIC_CLASS_VAR_IMPL(ZShotActivate, ZMessageResolver, s_msgExplosionSplashDelayed, 0x009A15F0, {"ExplosionSplashDelayed"});
}
