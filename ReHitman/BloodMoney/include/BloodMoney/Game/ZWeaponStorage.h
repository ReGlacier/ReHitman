#pragma once

#include <BloodMoney/Game/Items/EHM3ItemType.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/Runtime/Macro.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3ItemTemplateWeapon;
    class ZHM3ItemWeapon;

    class ZWeaponStorage : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZWeaponStorage, ZGEOM, ZWeaponStorage, 0, 0);

        ZWeaponStorage();
        ~ZWeaponStorage() override = default;

        bool PostLoad(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;

        void RepositionWeapons();
        bool RemoveWeapon(ZHM3ItemWeapon* weapon);
        void GetStoragePosDir(Glacier::ZVector3& position, Glacier::ZVector3& direction);
        int NrOfWeaponInStorage(EHM3ItemType type);
        bool IsWeaponInStorage(EHM3ItemType type);
        Glacier::ZREF GetWeaponRefFromStorage(EHM3ItemType type);
        void UpdateStorage();
        void PlaceWeaponInStorage(ZHM3ItemWeapon* weapon);
        void InitializeStorageWithWeapon(ZHM3ItemTemplateWeapon* weaponTemplate, int count);

        Glacier::ZMat3x3 m_mMat;
        Glacier::ZVector3 m_vPos;
        Glacier::ZVector3 m_vSize;
        int m_iNrOfRiflesInBox;
        int m_iNrOfPistolsInBox;
        ZHM3ItemWeapon* m_aWeapons[28];
        Glacier::ZREF m_rStoragePosDir;
    };

    RE_VERIFY_SIZE(ZWeaponStorage, 0xE8);
    RE_VERIFY_OFFSET(ZWeaponStorage, m_mMat, 0x30);
    RE_VERIFY_OFFSET(ZWeaponStorage, m_vPos, 0x54);
    RE_VERIFY_OFFSET(ZWeaponStorage, m_vSize, 0x60);
    RE_VERIFY_OFFSET(ZWeaponStorage, m_iNrOfRiflesInBox, 0x6C);
    RE_VERIFY_OFFSET(ZWeaponStorage, m_iNrOfPistolsInBox, 0x70);
    RE_VERIFY_OFFSET(ZWeaponStorage, m_aWeapons, 0x74);
    RE_VERIFY_OFFSET(ZWeaponStorage, m_rStoragePosDir, 0xE4);
}
