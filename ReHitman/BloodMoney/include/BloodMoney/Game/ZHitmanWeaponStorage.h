#pragma once
#include <Glacier/CBaseEvent.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/Runtime/Macro.h>

namespace Hitman
{
    class ZHM3ItemWeapon;
    class ZLevelLinking;
    struct sStorageGrid
    {
        int32_t m_aLayers[2];
        Glacier::ZVector3 m_vSlotSize;
        void ResetStorage();
        void InitializeSlotSize(const Glacier::ZVector3& size);
        void CalculateLocalSlotCenterPosition(Glacier::ZVector3& position, int layer, int slot, int count) const;
        void FindConsecutiveFreeSlots(int count, int& layer, int& slot) const;
        void OccupySlots(int layer, int slot, int count);
    };
    RE_VERIFY_SIZE(sStorageGrid, 0x14);

    class ZHitmanWeaponStorage : public Glacier::CBaseEvent<Glacier::ZGEOM>
    {
    public:
        DECLARE_ROUT_CLASS(ZHitmanWeaponStorage);

        enum eBoxType : int32_t { NORMAL = 0, SMUGGLE = 1 };

        ZHitmanWeaponStorage();
        ~ZHitmanWeaponStorage() override = default;
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void Init() override;
        void Init2() override;
        void EmptyStorage(ZLevelLinking* linking);
        int GetCustomWeaponCount() const;
        bool IsNormalStorage() const;
        void PlaceWeaponInStorage(ZHM3ItemWeapon* weapon);
        void UpdateStorage();
        bool AddWeapon(ZHM3ItemWeapon* weapon);
        bool RemoveWeapon(ZHM3ItemWeapon* weapon);
        bool IsRifle(ZHM3ItemWeapon* weapon) const;
        void RepositionWeapons();

        sStorageGrid m_Storage;
        eBoxType m_eType;
        Glacier::ZMat3x3 m_mMat;
        Glacier::ZVector3 m_vPos;
        Glacier::ZVector3 m_vSize;
        int m_iNrOfRiflesInBox;
        int m_iNrOfPistolsInBox;
        ZHM3ItemWeapon* m_aWeapons[28];
        float m_fAllowUpdateStorageTime;
    };
    RE_VERIFY_SIZE(ZHitmanWeaponStorage, 0x100);
    RE_VERIFY_OFFSET(ZHitmanWeaponStorage, m_Storage, 0x30);
    RE_VERIFY_OFFSET(ZHitmanWeaponStorage, m_eType, 0x44);
    RE_VERIFY_OFFSET(ZHitmanWeaponStorage, m_mMat, 0x48);
    RE_VERIFY_OFFSET(ZHitmanWeaponStorage, m_iNrOfRiflesInBox, 0x84);
    RE_VERIFY_OFFSET(ZHitmanWeaponStorage, m_iNrOfPistolsInBox, 0x88);
    RE_VERIFY_OFFSET(ZHitmanWeaponStorage, m_aWeapons, 0x8C);
    RE_VERIFY_OFFSET(ZHitmanWeaponStorage, m_fAllowUpdateStorageTime, 0xFC);
}
