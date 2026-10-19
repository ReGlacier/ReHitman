#include <BloodMoney/Game/ZGuardQuarterController.h>

#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/ZBodyBagBox.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZWeaponStorage.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    // PC 0x6572B0: the remaining own fields are established by serialization/Init.
    ZGuardQuarterController::ZGuardQuarterController() : m_pWeaponStorage(nullptr)
    {
    }

    ZGuardQuarterController::~ZGuardQuarterController() = default;

    const Glacier::RTP::ZPropertyInfo& ZGuardQuarterController::GetProperties() const
    {
        return Info;
    }

    void ZGuardQuarterController::Init()
    {
        m_cActorCount = 0;
        m_cAvailableActors = 0;
        if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rWeaponStorage))
            m_pWeaponStorage = static_cast<ZWeaponStorage*>(geom->FindEvent("ZWeaponStorage"));
    }

    void ZGuardQuarterController::RegisterActor(Glacier::ZREF actorRef)
    {
        if (m_cActorCount == 32)
            return;
        m_cAvailableActors = static_cast<char>(m_cAvailableActors | (1u << m_cActorCount));
        m_Actors.Add(actorRef);
        ++m_cActorCount;
    }

    void ZGuardQuarterController::DelegateTask(Glacier::sGQCTask task)
    {
        m_bTaskAccepted = false;
        for (int i = 0; i < m_cActorCount; ++i)
        {
            // PC sign-extends the byte mask before testing the 32-bit actor bit.
            if ((static_cast<uint32_t>(static_cast<int32_t>(m_cAvailableActors)) & (1u << i)) == 0)
                continue;
            auto* actor = Glacier::ZGEOM::RefToPtr(m_Actors.GetRefNr(i));
            Glacier::sGQCTask dispatchedTask = task;
            actor->SendCommand(0x801, &dispatchedTask, nullptr);
            if (m_bTaskAccepted)
            {
                m_cAvailableActors = static_cast<char>(m_cAvailableActors & ~(1u << i));
                return;
            }
        }
    }

    void ZGuardQuarterController::AcceptTask(Glacier::sGQCTask /*task*/)
    {
        m_bTaskAccepted = true;
    }

    void ZGuardQuarterController::TaskDone(Glacier::ZREF actorRef)
    {
        int i = 0;
        while (m_Actors.GetRefNr(i) != actorRef)
            ++i;
        m_cAvailableActors = static_cast<char>(m_cAvailableActors | (1u << i));
    }

    void ZGuardQuarterController::ActorNotAvailable(Glacier::ZREF actorRef)
    {
        int i = 0;
        while (m_Actors.GetRefNr(i) != actorRef)
            ++i;
        m_cAvailableActors = static_cast<char>(m_cAvailableActors & ~(1u << i));
    }

    bool ZGuardQuarterController::CanAddWeaponToStorage(Glacier::ZREF weaponRef)
    {
        auto* weapon = static_cast<ZHM3ItemWeapon*>(Glacier::ZGEOM::RefToPtr(weaponRef));
        if (!weapon || !m_pWeaponStorage)
            return false;
        if (!weapon->GetWeaponTemplate()->CanFireProjectiles())
            return false;
        if (m_pWeaponStorage->m_iNrOfRiflesInBox + m_pWeaponStorage->m_iNrOfPistolsInBox >= 28)
            return false;
        const int type = weapon->GetWeaponTemplate()->GetWeaponType();
        if (type >= 2 && type <= 6 && m_pWeaponStorage->m_iNrOfRiflesInBox >= 14)
            return false;
        return m_pWeaponStorage->m_iNrOfPistolsInBox < 14;
    }

    void ZGuardQuarterController::GetStoragePosDirRef(
        Glacier::ZVector3& position, Glacier::ZVector3& direction, Glacier::ZREF& storageRef)
    {
        storageRef = m_rWeaponStorage;
        Glacier::ZMat3x3 matrix;
        GetGeom()->GetRootTM(matrix, position);
        direction = Glacier::ZVector3(matrix.data);
        if (m_pWeaponStorage)
            m_pWeaponStorage->GetStoragePosDir(position, direction);
    }

    bool ZGuardQuarterController::IsWeaponInStorage(Glacier::ZREF weaponTemplateRef)
    {
        auto* weaponTemplate = static_cast<ZHM3ItemTemplateWeapon*>(Glacier::ZGEOM::RefToPtr(weaponTemplateRef));
        if (!weaponTemplate)
            return false;
        const auto type = weaponTemplate->GetHM3ItemType();
        return m_pWeaponStorage && m_pWeaponStorage->IsWeaponInStorage(type);
    }

    Glacier::ZREF ZGuardQuarterController::GetWeaponRefFromStorage(Glacier::ZREF weaponTemplateRef)
    {
        auto* weaponTemplate = static_cast<ZHM3ItemTemplateWeapon*>(Glacier::ZGEOM::RefToPtr(weaponTemplateRef));
        if (!weaponTemplate)
            return 0;
        const auto type = weaponTemplate->GetHM3ItemType();
        return m_pWeaponStorage ? m_pWeaponStorage->GetWeaponRefFromStorage(type) : 0;
    }

    Glacier::ZREF ZGuardQuarterController::GetClosestBodyBagBox(Glacier::ZGEOM* geom)
    {
        Glacier::ZVector3 position(0.0f);
        geom->GetRootPoint(position);
        const int type = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_iPFBodyBagBoxTypeId;
        auto* engine = Glacier::g_pSysInterface->m_pEngineData;
        Glacier::PF4::ZLocation location;
        engine->m_pPathfinder4Data->MapLocation(position, location);
        Glacier::PF4::ZInterface::ZResult results[20];
        const int count = engine->m_pEntityTracker->GetClosest(location, results, 20, 7000.0f, type);
        int best = -1;
        double bestDistance = 7000.0;
        for (int i = 0; i < count; ++i)
        {
            if (results[i].pNode->m_Type == type &&
                results[i].pNode->GetOwner<ZBodyBagBox>()->m_iCapacity > 0 &&
                bestDistance > results[i].fDistance)
            {
                best = i;
                bestDistance = results[i].fDistance;
            }
        }
        return best == -1 ? m_pBaseGeom->GetRef() : results[best].pNode->GetOwner<ZBodyBagBox>()->GetRef();
    }

    void ZGuardQuarterController::DecreaseBodyBagBoxCapacity(Glacier::ZREF bodyBagBoxRef)
    {
        auto* geom = Glacier::ZGEOM::RefToPtr(bodyBagBoxRef);
        if (!geom || !geom->IsDerivedFrom<ZBodyBagBox>())
            return;
        auto* box = static_cast<ZBodyBagBox*>(geom);
        ZASSERT(box->m_iCapacity > 0);
        --box->m_iCapacity;
    }

    void ZGuardQuarterController::PlaceWeaponInStorage(Glacier::ZREF weaponRef)
    {
        auto* weapon = static_cast<ZHM3ItemWeapon*>(Glacier::ZGEOM::RefToPtr(weaponRef));
        if (weapon && m_pWeaponStorage)
            m_pWeaponStorage->PlaceWeaponInStorage(weapon);
    }

    void ZGuardQuarterController::RemoveWeaponFromStorage(Glacier::ZREF weaponRef)
    {
        auto* weapon = static_cast<ZHM3ItemWeapon*>(Glacier::ZGEOM::RefToPtr(weaponRef));
        if (weapon && m_pWeaponStorage)
        {
            m_pWeaponStorage->UpdateStorage();
            if (m_pWeaponStorage->RemoveWeapon(weapon))
                m_pWeaponStorage->RepositionWeapons();
        }
    }

    void ZGuardQuarterController::InitializeWeaponStorage(Glacier::ZREF weaponTemplateRef)
    {
        auto* weaponTemplate = static_cast<ZHM3ItemTemplateWeapon*>(Glacier::ZGEOM::RefToPtr(weaponTemplateRef));
        if (weaponTemplate && m_pWeaponStorage)
            m_pWeaponStorage->InitializeStorageWithWeapon(weaponTemplate, 2);
    }

    namespace GuardQuarterProperties
    {
        using namespace Glacier;
        using namespace Glacier::RTP;

        void ExchangeStorage(ZDataProperty<ZWeaponStorage*>* property, ISerializerStream& stream, ZSerializableBase& object)
        {
            auto& storage = static_cast<ZGuardQuarterController&>(object).m_pWeaponStorage;
            ZREF ref = stream.IsSaving() && storage ? storage->GetRef() : 0;
            stream.Exchange(property->m_Node.m_Name, ref);
            if (stream.IsLoading())
            {
                // PC 0x4614E0 reserves event REF zero for null.
                storage = ref ? static_cast<ZWeaponStorage*>(ZEventBase::RefToPtr(ref)) : nullptr;
            }
        }

        static tVirtualTable<ZDataProperty<ZWeaponStorage*>> StorageTable{ExchangeStorage, ExchangeStorage};
        static ZDataProperty<ZWeaponStorage*> Storage{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &StorageTable,
            .m_Offset = CLASS_PROPERTY(ZGuardQuarterController, m_pWeaponStorage)};
        static ZDataProperty<ZGEOMREF> StorageRef{
            .m_Node = {.m_Next = Storage, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZGuardQuarterController, m_rWeaponStorage))};
        static ZDataProperty<bool> TaskAccepted{
            .m_Node = {.m_Next = StorageRef, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(ZGuardQuarterController, m_bTaskAccepted)};
        static ZDataProperty<char> ActorCount{
            .m_Node = {.m_Next = TaskAccepted, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_char,
            .m_Offset = CLASS_PROPERTY(ZGuardQuarterController, m_cActorCount)};
        static ZDataProperty<char> AvailableActors{
            .m_Node = {.m_Next = ActorCount, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_char,
            .m_Offset = CLASS_PROPERTY(ZGuardQuarterController, m_cAvailableActors)};
        static ZDataProperty<REFTAB32> Actors{
            .m_Node = {.m_Next = AvailableActors, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_REFTAB32,
            .m_Offset = CLASS_PROPERTY(ZGuardQuarterController, m_Actors)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZGuardQuarterController, ZBoxPrimitive, ZGuardQuarterController, 0, 0,
        0x008138C0, GuardQuarterProperties::Actors, Glacier::ZEventBase, nullptr);

    ZGuardQuarterController* ZGuardQuarterController::g_pCurrentLevelGuardControl = nullptr;
}
