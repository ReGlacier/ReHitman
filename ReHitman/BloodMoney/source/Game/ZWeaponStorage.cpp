#include <BloodMoney/Game/ZWeaponStorage.h>

#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    namespace
    {
        bool IsRifle(ZHM3ItemWeapon* weapon)
        {
            const int type = weapon->GetWeaponTemplate()->GetWeaponType();
            return type >= 2 && type <= 6;
        }
    }

    ZWeaponStorage::ZWeaponStorage()
        : m_iNrOfRiflesInBox(0), m_iNrOfPistolsInBox(0)
    {
    }

    const Glacier::RTP::ZPropertyInfo& ZWeaponStorage::GetProperties() const
    {
        return Info;
    }

    void ZWeaponStorage::Init()
    {
        for (auto& weapon : m_aWeapons)
            weapon = nullptr;
        GetGeom()->GetRootTM(m_mMat, m_vPos);
        m_vSize = Glacier::ZVector3(50.0f, 20.0f, 25.0f);
    }

    bool ZWeaponStorage::PostLoad(Glacier::ISerializerStream& stream)
    {
        const bool result = Glacier::ZEventBase::PostLoad(stream);
        GetGeom()->GetRootTM(m_mMat, m_vPos);
        m_vSize = Glacier::ZVector3(50.0f, 20.0f, 25.0f);
        return result;
    }

    void ZWeaponStorage::RepositionWeapons()
    {
        int rifleSlot = 0;
        int pistolSlot = 0;
        const float spacing = static_cast<float>(
            (static_cast<double>(m_vSize.x) * 2.0 - 20.0) * 0.07692308f);
        for (int i = 0; i < m_iNrOfRiflesInBox + m_iNrOfPistolsInBox; ++i)
        {
            auto* weapon = m_aWeapons[i];
            Glacier::ZVector3 size;
            weapon->GetSize(size);
            const bool rifle = IsRifle(weapon);
            const int slot = rifle ? rifleSlot++ : pistolSlot++;
            const float lateral = static_cast<float>(
                static_cast<double>(slot) * spacing - m_vSize.x + 10.0);
            const Glacier::ZVector3 forward(m_mMat.data);
            const Glacier::ZVector3 side(m_mMat.data + 6);
            Glacier::ZVector3 position = m_vPos + forward * (rifle ? 1.0f : 17.0f);
            position = position + side * lateral;
            if (rifle)
                position.y += 20.0f;

            Glacier::ZMat3x3 orientation;
            orientation.SetRow(0, side * -1.0f);
            orientation.SetRow(1, forward * -1.0f);
            orientation.SetRow(2, Glacier::ZVector3(m_mMat.data + 3));
            weapon->Place(orientation, position);
        }
    }

    bool ZWeaponStorage::RemoveWeapon(ZHM3ItemWeapon* weapon)
    {
        int index = 0;
        for (; index < 28; ++index)
            if (m_aWeapons[index] == weapon)
                break;
        if (index == 28)
            return false;

        const int count = m_iNrOfRiflesInBox + m_iNrOfPistolsInBox;
        if (count <= 1)
            m_aWeapons[index] = nullptr;
        else
        {
            m_aWeapons[index] = m_aWeapons[count - 1];
            m_aWeapons[count - 1] = nullptr;
        }
        if (IsRifle(weapon))
            --m_iNrOfRiflesInBox;
        else
            --m_iNrOfPistolsInBox;
        return true;
    }

    void ZWeaponStorage::GetStoragePosDir(Glacier::ZVector3& position, Glacier::ZVector3& direction)
    {
        if (auto* geom = Glacier::ZGEOM::RefToPtr(m_rStoragePosDir))
        {
            Glacier::ZMat3x3 matrix;
            geom->GetRootTM(matrix, position);
            direction = Glacier::ZVector3(-matrix.data[0], -matrix.data[1], -matrix.data[2]);
        }
    }

    int ZWeaponStorage::NrOfWeaponInStorage(EHM3ItemType type)
    {
        int count = 0;
        for (int i = 0; i < m_iNrOfRiflesInBox + m_iNrOfPistolsInBox; ++i)
            if (m_aWeapons[i]->GetHM3ItemType() == type)
                ++count;
        return count;
    }

    bool ZWeaponStorage::IsWeaponInStorage(EHM3ItemType type)
    {
        for (int i = 0; i < m_iNrOfRiflesInBox + m_iNrOfPistolsInBox; ++i)
            if (m_aWeapons[i]->GetHM3ItemType() == type)
                return true;
        return false;
    }

    Glacier::ZREF ZWeaponStorage::GetWeaponRefFromStorage(EHM3ItemType type)
    {
        for (int i = 0; i < m_iNrOfRiflesInBox + m_iNrOfPistolsInBox; ++i)
            if (m_aWeapons[i]->GetHM3ItemType() == type)
                return m_aWeapons[i]->GetRef();
        return 0;
    }

    void ZWeaponStorage::UpdateStorage()
    {
        bool changed = false;
        for (int i = 0; i < m_iNrOfRiflesInBox + m_iNrOfPistolsInBox; ++i)
        {
            auto* weapon = m_aWeapons[i];
            bool remove = weapon->GetItemOwner() != nullptr;
            if (!remove)
            {
                Glacier::ZVector3 position(0.0f);
                weapon->GetRootPoint(position);
                GetGeom()->GetLocalPoint(position);
                remove = m_vSize.x + 1.0f < std::fabs(position.x) ||
                         m_vSize.z + 1.0f < std::fabs(position.z);
            }
            if (remove)
            {
                // PC advances the loop after swap-removal; the replacement is not rechecked.
                RemoveWeapon(weapon);
                changed = true;
            }
        }
        if (changed)
            RepositionWeapons();
    }

    void ZWeaponStorage::PlaceWeaponInStorage(ZHM3ItemWeapon* weapon)
    {
        UpdateStorage();
        const int count = m_iNrOfRiflesInBox + m_iNrOfPistolsInBox;
        if (count >= 28)
            return;
        m_aWeapons[count] = weapon;
        if (IsRifle(weapon))
            ++m_iNrOfRiflesInBox;
        else
            ++m_iNrOfPistolsInBox;
        RepositionWeapons();
    }

    void ZWeaponStorage::InitializeStorageWithWeapon(ZHM3ItemTemplateWeapon* weaponTemplate, int count)
    {
        if (NrOfWeaponInStorage(weaponTemplate->GetHM3ItemType()) < count)
        {
            if (auto* weapon = weaponTemplate->CreateItem(
                    Glacier::g_pSysInterface->m_pEngineData->m_pRoot,
                    Glacier::ZItemTemplate::kItemGroupId, false, false))
                PlaceWeaponInStorage(static_cast<ZHM3ItemWeapon*>(weapon));
        }
    }

    namespace WeaponStorageProperties
    {
        using namespace Glacier;
        using namespace Glacier::RTP;
        using Weapons = ZHM3ItemWeapon*[28];

        void ExchangeWeapons(ZDataProperty<Weapons>* property, ISerializerStream& stream, ZSerializableBase& object)
        {
            stream.BeginArray(stream.GetToken(property->m_Node.m_Name), 28);
            for (auto& weapon : static_cast<ZWeaponStorage&>(object).m_aWeapons)
                stream.Exchange(property->m_Node.m_Name, weapon);
            stream.EndArray();
        }

        static ZDataProperty<ZGEOMREF> StoragePosDir{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZWeaponStorage, m_rStoragePosDir))};
        static tVirtualTable<ZDataProperty<Weapons>> WeaponsTable{ExchangeWeapons, ExchangeWeapons};
        static ZDataProperty<Weapons> WeaponArray{
            .m_Node = {.m_Next = StoragePosDir, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &WeaponsTable,
            .m_Offset = CLASS_PROPERTY(ZWeaponStorage, m_aWeapons)};
        static ZDataProperty<int> Pistols{
            .m_Node = {.m_Next = WeaponArray, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZWeaponStorage, m_iNrOfPistolsInBox)};
        static ZDataProperty<int> Rifles{
            .m_Node = {.m_Next = Pistols, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZWeaponStorage, m_iNrOfRiflesInBox)};
    }

    DEFINE_ROUT_CLASS_NAMED(ZWeaponStorage, ZGEOM, ZWeaponStorage, 0, 0, 0x008137A4,
        WeaponStorageProperties::Rifles, Glacier::ZEventBase, nullptr);
}
