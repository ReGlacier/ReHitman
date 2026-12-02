#include <BloodMoney/Game/ZHitmanWeaponStorage.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/CIngameMap.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZAction.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Data/ZEngineDataBase.h>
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
    namespace HitmanWeaponStorageProperties
    {
        using namespace Glacier;
        using namespace Glacier::RTP;
        using Weapons = ZHM3ItemWeapon*[28];

        void ExchangeWeapons(ZDataProperty<Weapons>* property, ISerializerStream& stream, ZSerializableBase& object)
        {
            stream.BeginArray(stream.GetToken(property->m_Node.m_Name), 28);
            for (auto& weapon : static_cast<ZHitmanWeaponStorage&>(object).m_aWeapons)
                stream.Exchange(property->m_Node.m_Name, weapon);
            stream.EndArray();
        }

        static ZEnumEntry BoxTypes[] = {
            {nullptr, ZHitmanWeaponStorage::NORMAL, "NORMAL"},
            {&BoxTypes[0], ZHitmanWeaponStorage::SMUGGLE, "SMUGGLE"}};
        static ZEnumInfo BoxTypeInfo{&BoxTypes[1], "eBoxType", sizeof(ZHitmanWeaponStorage::eBoxType)};
        static ZDataProperty<float> AllowUpdateTime{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(ZHitmanWeaponStorage, m_fAllowUpdateStorageTime)};
        static tVirtualTable<ZDataProperty<Weapons>> WeaponsTable{ExchangeWeapons, ExchangeWeapons};
        static ZDataProperty<Weapons> WeaponArray{
            .m_Node = {.m_Next = AllowUpdateTime, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &WeaponsTable,
            .m_Offset = CLASS_PROPERTY(ZHitmanWeaponStorage, m_aWeapons)};
        static ZDataProperty<int> Pistols{
            .m_Node = {.m_Next = WeaponArray, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHitmanWeaponStorage, m_iNrOfPistolsInBox)};
        static ZDataProperty<int> Rifles{
            .m_Node = {.m_Next = Pistols, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(ZHitmanWeaponStorage, m_iNrOfRiflesInBox)};
        static ZEnumProperty BoxType{
            .m_Node = {.m_Next = Rifles, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZHitmanWeaponStorage, m_eType),
            .m_Info = &BoxTypeInfo};
    }

    DEFINE_ROUT_CLASS_NAMED(ZHitmanWeaponStorage, ZGEOM, ZHitmanWeaponStorage, 0, 0,
        0x81383C, HitmanWeaponStorageProperties::BoxType, Glacier::ZEventBase, nullptr);

    ZHitmanWeaponStorage::ZHitmanWeaponStorage()
        : m_iNrOfRiflesInBox(0), m_iNrOfPistolsInBox(0), m_fAllowUpdateStorageTime(0.0f)
    {
        m_Storage.ResetStorage();
    }

    const Glacier::RTP::ZPropertyInfo& ZHitmanWeaponStorage::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x657860
        return Info;
    }

    void ZHitmanWeaponStorage::Init()
    {
        // VERIFIED WITH PC AT 0x657870
        for (auto& weapon : m_aWeapons)
            weapon = nullptr;
        GetGeom()->GetRootTM(m_mMat, m_vPos);
        m_vSize = {68.0f, 15.0f, 25.0f};
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        if (game->m_LevelControl)
            game->m_LevelControl->SetHitmanWeaponStorage(this);
    }

    void ZHitmanWeaponStorage::Init2()
    {
        auto* action = static_cast<Glacier::ZAction*>(GetGeom()->AddEvent("ZGEOM_Action"));
        auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData);
        const char* option = Glacier::g_pSysInterface->m_pEngineData->m_pLocaleResources->GetResourceText(
            "/AllLevels/Actions/UseHMWeaponStorage");
        action->Initialize("", option, Glacier::AT_HMUSEWEAPONSTORAGE, 0, game->m_rPlayer, 100, 0, 0);
        if (game->m_IngameMap && (game->GetDifficulty() <= 1 || m_eType == NORMAL))
        {
            SIconInstance icon;
            icon.rGeomObj = GetGeom()->GetRef();
            icon.bVisible = true;
            icon.iIconIndex = m_eType != NORMAL ? 2 : 26;
            game->m_IngameMap->AddIcon(&icon, false);
        }
        m_Storage.InitializeSlotSize(m_vSize);
    }

    bool ZHitmanWeaponStorage::PostLoad(Glacier::ISerializerStream& stream)
    {
        const bool result = Glacier::ZEventBase::PostLoad(stream);
        GetGeom()->GetRootTM(m_mMat, m_vPos);
        m_vSize = {68.0f, 15.0f, 25.0f};
        RepositionWeapons();
        return result;
    }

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
        m_vSlotSize.x = static_cast<float>((static_cast<double>(size.x) - 4.0) * 0.125);
        m_vSlotSize.y = size.y * 0.5f;
        m_vSlotSize.z = static_cast<float>((static_cast<double>(size.z) - 6.5) * 0.25);
    }
    void sStorageGrid::CalculateLocalSlotCenterPosition(Glacier::ZVector3& position, int layer, int slot, int count) const
    {
        const double x = m_vSlotSize.x;
        const double y = m_vSlotSize.y;
        const double z = m_vSlotSize.z;
        position.x = static_cast<float>((x + x) * static_cast<double>(slot % 8) +
                                        static_cast<double>(count) * x + static_cast<float>(x * -8.0));
        position.y = static_cast<float>((y + y) * static_cast<double>(layer) + y);
        const int row = slot / 8;
        position.z = static_cast<float>(z * 8.0 + 2.5 -
                                        (static_cast<double>(row) * (z + z) + z) + z * -4.0);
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
        // VERIFIED WITH PC AT 0x657060
        const int count = m_iNrOfRiflesInBox + m_iNrOfPistolsInBox;
        if (count >= 28) return false;
        m_aWeapons[count] = weapon;
        if (IsRifle(weapon)) ++m_iNrOfRiflesInBox;
        else ++m_iNrOfPistolsInBox;
        return true;
    }
    bool ZHitmanWeaponStorage::RemoveWeapon(ZHM3ItemWeapon* weapon)
    {
        // VERIFIED WITH PC AT 0x6570C0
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
        // VERIFIED WITH PC AT 0x6571C0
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
            const auto control = weapon->BaseGeom()->m_lControl;
            bool remove = weapon->GetItemOwner() != nullptr || (control & 0x800u);
            if (!remove)
            {
                Glacier::ZVector3 center;
                weapon->GetCen(center);
                weapon->GetRootPoint(center);
                ZASSERT(m_pBaseGeom);
                m_pBaseGeom->GetLocalPoint(center);
                remove = !(static_cast<double>(m_vSize.x) + 1.0 >= std::fabs(center.x) &&
                           static_cast<double>(m_vSize.z) + 1.0 >= std::fabs(center.z));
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
            const double slots = static_cast<double>(extent) / m_Storage.m_vSlotSize.x + 0.9;
            const int count = (std::min)(static_cast<int>(slots), 8);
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
