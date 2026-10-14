#include <BloodMoney/Game/ZHitmanWeaponStorage.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemTool.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Items/ZItemTemplateWeapon.h>
#include <Glacier/Render/Prim/SPrimObjectHeader.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/Prim/ZPrimHandle.h>
#include <Glacier/ZUniAssert.h>
#include <algorithm>
#include <cmath>

namespace Hitman
{
    namespace
    {
        uint32_t Mask(int count)
        {
            return count > 1 ? (1u << count) - 1u : 1u;
        }
        void ItemBounds(ZHM3ItemWeapon* item, Glacier::ZVector3& center, Glacier::ZVector3& size, bool root)
        {
            auto* base = item->GetMain()->BaseGeom();
            auto* primitives = Glacier::ZPrimControlBase::Instance();
            const auto* data = static_cast<const Glacier::SPrimObjectHeader*>(primitives->GetPrimData(base->m_lPrim));
            ZASSERT(data);
            const auto type = data->lType;
            const Glacier::SPrimObjectHeader* bounds = data;
            if (type <= 1)
            {
                Glacier::ZPrimHandle handle{{base->m_lPrim}};
                const auto* object = handle.Get<Glacier::SPrimObjectHeader>();
                bounds = static_cast<const Glacier::SPrimObjectHeader*>(primitives->GetPrimData(object->lObjectTable));
            }
            else ZASSERT(type == 7);
            center = (bounds->vMin + bounds->vMax) * 0.5f;
            size = type <= 1 ? (bounds->vMin - bounds->vMax) * 0.5f : (bounds->vMax - bounds->vMin) * 0.5f;
            if (root)
            {
                base->GetRootPoint(center);
                base->GetRootVect(size);
            }
            else
            {
                size.x = std::fabs(size.x);
                size.y = std::fabs(size.y);
                size.z = std::fabs(size.z);
            }
        }
    }

    void sStorageGrid::ResetStorage() { m_aLayers[0] = m_aLayers[1] = 0; }
    void sStorageGrid::InitializeSlotSize(const Glacier::ZVector3& size)
    {
        m_vSlotSize.x = (size.x - 4.0f) * 0.125f;
        m_vSlotSize.y = size.y * 0.5f;
        m_vSlotSize.z = (size.z - 6.5f) * 0.25f;
    }
    void sStorageGrid::CalculateLocalSlotCenterPosition(Glacier::ZVector3& position, int layer, int slot, int count) const
    {
        position.x = m_vSlotSize.x * -8.0f + m_vSlotSize.x * static_cast<float>(count) +
                     static_cast<float>(slot % 8) * (m_vSlotSize.x + m_vSlotSize.x);
        position.y = m_vSlotSize.y + static_cast<float>(layer) * (m_vSlotSize.y + m_vSlotSize.y);
        const int row = slot / 8;
        position.z = m_vSlotSize.z * -4.0f + m_vSlotSize.z * 8.0f + 2.5f -
                     (static_cast<float>(row) * (m_vSlotSize.z + m_vSlotSize.z) + m_vSlotSize.z);
    }
    void sStorageGrid::FindConsecutiveFreeSlots(int count, int& layer, int& slot) const
    {
        layer = slot = -1;
        const uint32_t mask = Mask(count);
        for (int l = 0; l < 2; ++l)
            for (int row = 0; row < 4; ++row)
                for (int column = 0; column < 9 - count; ++column)
                    if (!(static_cast<uint32_t>(m_aLayers[l]) & (mask << (row * 8 + column))))
                    {
                        layer = l;
                        slot = row * 8 + column;
                        return;
                    }
    }
    void sStorageGrid::OccupySlots(int layer, int slot, int count)
    {
        m_aLayers[layer] |= static_cast<int32_t>(Mask(count) << slot);
    }

    bool ZHitmanWeaponStorage::IsNormalStorage() const { return m_eType == NORMAL; }
    bool ZHitmanWeaponStorage::IsRifle(ZHM3ItemWeapon* weapon) const
    {
        const int type = weapon->GetWeaponTemplate()->GetWeaponType();
        return type >= 2 && type <= 6;
    }
    bool ZHitmanWeaponStorage::AddWeapon(ZHM3ItemWeapon* weapon)
    {
        const int count = m_iNrOfRiflesInBox + m_iNrOfPistolsInBox;
        if (count >= 28) return false;
        m_aWeapons[count] = weapon;
        if (IsRifle(weapon)) ++m_iNrOfRiflesInBox;
        else ++m_iNrOfPistolsInBox;
        return true;
    }
    bool ZHitmanWeaponStorage::RemoveWeapon(ZHM3ItemWeapon* weapon)
    {
        int index = 0;
        for (; index < 28; ++index) if (m_aWeapons[index] == weapon) break;
        if (index == 28) return false;
        const int count = m_iNrOfRiflesInBox + m_iNrOfPistolsInBox;
        if (count <= 1) m_aWeapons[index] = nullptr;
        else
        {
            m_aWeapons[index] = m_aWeapons[count - 1];
            m_aWeapons[count - 1] = nullptr;
        }
        if (IsRifle(weapon)) --m_iNrOfRiflesInBox;
        else --m_iNrOfPistolsInBox;
        return true;
    }
    int ZHitmanWeaponStorage::GetCustomWeaponCount() const
    {
        int count = 0;
        for (int i = 0; i < m_iNrOfRiflesInBox + m_iNrOfPistolsInBox; ++i)
        {
            const int type = static_cast<int>(m_aWeapons[i]->GetHM3ItemType());
            if (type >= 2 && type <= 7) ++count;
        }
        return count;
    }
    void ZHitmanWeaponStorage::EmptyStorage(ZLevelLinking* linking)
    {
        for (int i = 0; i < m_iNrOfRiflesInBox + m_iNrOfPistolsInBox; ++i)
        {
            // PC 0x6B11B0's -1 is the low upgrade-mask word at +8, not ammo.
            sSuitcaseItem item{};
            item.m_eItemType = static_cast<int>(ZHM3ItemTool::GetHM3Type(m_aWeapons[i]));
            item.m_lUpgradeMask = 0xFFFFFFFFu;
            linking->AddAvailableItem(item, false);
        }
    }
    void ZHitmanWeaponStorage::UpdateStorage()
    {
        bool changed = false;
        for (int i = 0; i < m_iNrOfRiflesInBox + m_iNrOfPistolsInBox; ++i)
        {
            auto* weapon = m_aWeapons[i];
            bool remove = weapon->GetItemOwner() != nullptr || (weapon->BaseGeom()->m_lControl & 0x800u);
            if (!remove)
            {
                Glacier::ZVector3 center;
                weapon->GetCen(center);
                weapon->GetRootPoint(center);
                ZASSERT(m_pBaseGeom);
                m_pBaseGeom->GetLocalPoint(center);
                remove = m_vSize.x + 1.0f < std::fabs(center.x) || m_vSize.z + 1.0f < std::fabs(center.z);
            }
            if (remove) { RemoveWeapon(weapon); changed = true; }
        }
        if (changed) RepositionWeapons();
    }
    void ZHitmanWeaponStorage::PlaceWeaponInStorage(ZHM3ItemWeapon* weapon)
    {
        Glacier::ZCheckVisible::m_pCheckVisible->RemoveSeeableItem(weapon);
        UpdateStorage();
        if (AddWeapon(weapon)) RepositionWeapons();
    }
    void ZHitmanWeaponStorage::RepositionWeapons()
    {
        m_Storage.ResetStorage();
        Glacier::ZMat3x3 orientation = m_mMat;
        for (int i = 0; i < 3; ++i) std::swap(orientation.data[i], orientation.data[i + 3]);
        for (auto& value : orientation.data) value = -value;
        Glacier::ZMat3x3 rotation;
        Glacier::mrotaxis(rotation.data, -120.0f, m_mMat.data[6], m_mMat.data[7], m_mMat.data[8]);
        Glacier::mmmul(orientation.data, rotation.data);
        for (int i = 0; i < m_iNrOfRiflesInBox + m_iNrOfPistolsInBox; ++i)
        {
            auto* weapon = m_aWeapons[i];
            Glacier::ZVector3 center, size;
            ItemBounds(weapon, center, size, true);
            const float extent = (std::max)({std::fabs(size.x), std::fabs(size.y), std::fabs(size.z)});
            const int count = (std::min)(static_cast<int>(extent / m_Storage.m_vSlotSize.x + 0.9f), 8);
            int layer, slot;
            m_Storage.FindConsecutiveFreeSlots(count, layer, slot);
            if (slot == -1) continue;
            Glacier::ZVector3 position;
            m_Storage.CalculateLocalSlotCenterPosition(position, layer, slot, count);
            m_Storage.OccupySlots(layer, slot, count);
            ZASSERT(m_pBaseGeom);
            m_pBaseGeom->GetRootPoint(position);
            weapon->Place(orientation, position);
            ItemBounds(weapon, center, size, false);
            Glacier::ZMat3x3 mainMatrix;
            Glacier::ZVector3 mainPosition;
            weapon->GetMain()->GetMatPos(mainMatrix, mainPosition);
            Glacier::vmmul(center, mainMatrix.data);
            center = center + mainPosition;
            weapon->GetRootPoint(center);
            position = position + (position - center);
            weapon->Place(orientation, position);
        }
    }
}
